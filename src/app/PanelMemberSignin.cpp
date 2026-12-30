// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Member sign-in (docs/design/member-signin.md; app/MemberSignin.h, core/MemberToken.h): the code box in the Membership
// window and on the gate screen, and the twice-a-second look at what the platform side reports. A member types the member
// code from their welcome mail once; it is sent, stored encrypted on the device and never shown again ("Replace code"
// only). The token decides: valid for this install and not past its end. In the Play build this is "existing members sign
// in": no price, no link and no word about buying anywhere but the store (Play's payments policy). Every other build has
// none of it: membersignin::enabled() is false and each function here returns at once.
#include "app/App.h"
#include "app/I18n.h"
#include "app/MemberSignin.h"
#include "app/SoftKeyboard.h"
#include "app/StoreBilling.h"
#include "app/Theme.h"
#include "app/Ui.h"

#include <SDL3/SDL.h>
#include <imgui.h>
#include <imgui_internal.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <random>

namespace sf {

namespace {
// Check again, after the last request: the platform side asks the service at most once a minute (it allows one a minute per
// install and answers a faster one 429): a press before that would only be answered from memory. Counted from the press, and
// again from the request's end when that comes later (a slow request, up to its 10 s timeout, holds it that much longer).
constexpr double kSigninCheckHold = 60.0;
// After a 429: for an install the service knows, that is the code's day limit (30 requests a day, all its devices together), not
// the minute's, which the platform side never runs into: the button waits a quarter of an hour, so a few presses can't spend more.
constexpr double kSigninLimitedHold = 15.0 * 60.0;
// A 403: as a rule the service saw this install with another device key (a reinstall that kept the install id), and only a new
// code (support, by mail) signs it in again. But the platform side can't tell the service's 403 from an edge's or a proxy's, so it
// keeps Check again and says what to do if it stays.
const char* refusedLine() {
    return tr("The membership service didn't accept this device with your code. Check again in a minute. If it stays like this, "
              "reply to your welcome mail for a new code, then sign in with it under Replace code.");
}
// The same refusal for a code just typed (a first sign-in, or Replace code open): that screen has the code field and Sign in, not
// Check again or Replace code, so the line names only what is there.
const char* refusedTypedLine() {
    return tr("The membership service didn't accept this device with your code. Sign in again in a minute. If it stays like this, "
              "reply to your welcome mail for a new code, then sign in with it here.");
}
const char* limitedLine() { // (the service's wait after too many wrong codes; kSigninLimitedHold)
    return tr("Too many tries for now. Wait 15 minutes, then try again. Need help? Reply to your welcome mail.");
}
const char* failedLine() { return tr("The membership service couldn't answer just now. Try again in a minute."); }
} // namespace

int64_t App::signinClock() const { return memberClock() + membersignin::clockShift(); }

bool App::signinMember() const {
    return membersignin::enabled() && signinRestored_ && membertoken::entitled(signinToken_, signinClock());
}

// The app is theirs (a paid yearly membership, also after it ended; renewed at every check online). It opens a store build
// that sells the app, and the members' APK (Google Play's app has no member codes); a store build that sells plans opens for
// members alone.
bool App::signinOwned() const {
    return (storebilling::ownOffered() || !storebilling::enabled()) && membersignin::enabled() && signinRestored_ &&
           membertoken::appOwned(signinToken_, signinClock());
}

void App::tickMemberSignin() {
    if (!membersignin::enabled()) return;
    const int64_t now = signinClock();
    // Every 12 hours while it runs, jittered by up to half an hour so a fleet of devices doesn't ask at once.
    const auto nextCheck = [now] {
        static std::minstd_rand rng{std::random_device{}()};
        return now + membertoken::kRefreshSeconds + int64_t(rng() % 1800);
    };
    if (!signinStarted_) {
        signinStarted_ = true;
        membersignin::start(); // (asks the service when a code is stored; reports at once when none is)
        signinNextCheck_ = nextCheck();
        signinNextPoll_ = 0.0;
        if (membersignin::signinOnly()) storeDecideSince_ = ImGui::GetTime();
    }
    if (now >= signinNextCheck_) {
        membersignin::check(); // (mid-session: it may open the gate, never close it)
        signinNextCheck_ = nextCheck();
    }
    const double t = ImGui::GetTime();
    if (t < signinNextPoll_) return;
    signinNextPoll_ = t + 0.5;
    membertoken::Report r;
    if (!membertoken::parseReport(membersignin::state(), r).empty() || r.install.empty()) return;
    uint8_t install[32];
    membertoken::installHash(r.install, install);
    const membertoken::Keys keys = membersignin::keys();
    bool changed = false;
    if (!signinRestored_) { // the stored token counts only once it verifies for this install
        changed = membertoken::restore(signinToken_, keys, install);
        signinRestored_ = true;
    }
    if (r.gen != signinSeenGen_) {
        signinSeenGen_ = r.gen;
        const bool answered = r.net == membertoken::Net::Ok && !r.body.empty();
        if (answered) signinAnsweredAt_ = now, signinCheckFailed_ = membertoken::Net::None;
        if (r.net != membertoken::Net::Soon && r.net != membertoken::Net::None) signinAskedAt_ = std::max(signinAskedAt_, t);
        if (signinAwaiting_ && !r.busy) { // the answer to the code just typed: it counts only if the service granted it
            signinAwaiting_ = false;
            membertoken::State trial;
            trial.highestSeen = signinToken_.highestSeen;
            const membertoken::Answer a = answered ? membertoken::accept(trial, r.body, keys, install, now) : membertoken::Answer::Offline;
            const bool held = !signinToken_.token.empty() || !signinToken_.own.empty();
            // "No membership, the app is theirs": not for a store build that sells plans (signinOwned).
            const bool owner = a == membertoken::Answer::Owned && (storebilling::ownOffered() || !storebilling::enabled());
            // Folded into what is held, never put over it: a grant whose ownership couldn't be counted keeps what is here,
            // and another member's ownership code leaves a membership alone. (The same second as the held answer counts.)
            membertoken::State next = signinToken_;
            next.iat = std::min(next.iat, trial.iat - 1);
            const bool folded = (a == membertoken::Answer::Granted || owner) &&
                                membertoken::accept(next, r.body, keys, install, now) == a;
            if (r.net == membertoken::Net::Devices) {
                signinMessage_.clear(); // (the code stays pending: the list below signs one device out, then asks again)
            } else if (owner && !folded && signinMember()) {
                membersignin::commit(false);
                signinMessage_ = tr("That code has no membership, so your current one stays.");
            } else if ((a == membertoken::Answer::Granted || owner) && (!held || trial.iat >= signinToken_.iat)) {
                const bool was = signinMember(), wasOwned = signinOwned();
                signinToken_ = folded ? next : trial;
                changed = true;
                membersignin::commit(true);
                signinMessage_.clear();
                signinReplacing_ = false;
                if (!was && signinMember()) status_ = tr("Signed in. Thank you for being a member!");
                else if (!wasOwned && signinOwned() && !signinMember()) status_ = tr("Thank you! SculptForge is unlocked.");
            } else {
                membersignin::commit(false); // (the code that was stored, if any, stays: a typo signs nobody out)
                if (a == membertoken::Answer::Revoked || a == membertoken::Answer::Owned)
                    signinMessage_ = tr("That member code isn't active. Check it against your welcome mail; a code that was "
                                        "replaced stops working.");
                else if (r.net == membertoken::Net::NewDevices)
                    signinMessage_ = tr("This member code was used on 6 new devices in the last 90 days, so a new one can't sign in "
                                        "now. Devices signed in already keep working. Need help? Reply to your welcome mail.");
                else if (r.net == membertoken::Net::Limited)
                    signinMessage_ = limitedLine();
                else if (r.net == membertoken::Net::Refused)
                    signinMessage_ = refusedTypedLine();
                else if (r.net == membertoken::Net::Failed)
                    signinMessage_ = failedLine();
                else
                    signinMessage_ = tr("The membership service couldn't be reached. Check the connection and try again.");
            }
        } else if (!signinAwaiting_ && !answered) { // the stored code's regular check, unanswered: the screen says why (not "too soon": nothing new)
            if (r.net != membertoken::Net::Soon && r.net != membertoken::Net::None) signinCheckFailed_ = r.net;
        } else if (!signinAwaiting_) { // the stored code's regular check
            const bool was = signinMember(), wasOwned = signinOwned();
            const membertoken::Answer a = membertoken::accept(signinToken_, r.body, keys, install, now);
            changed = changed || a == membertoken::Answer::Granted || a == membertoken::Answer::Revoked ||
                      a == membertoken::Answer::Owned;
            if (a == membertoken::Answer::Granted && !was) status_ = tr("Signed in. Thank you for being a member!");
            else if (!wasOwned && signinOwned() && !signinMember()) status_ = tr("Thank you! SculptForge is unlocked.");
        }
    }
    // The time moves on while the app runs, so a clock that stands still keeps nothing open; saved, so a restart knows it.
    const auto ticked = std::chrono::steady_clock::now();
    if (signinTickedAt_ == std::chrono::steady_clock::time_point{}) signinTickedAt_ = ticked;
    const auto ran = std::chrono::duration_cast<std::chrono::seconds>(ticked - signinTickedAt_);
    signinTickedAt_ += ran;
    if (membertoken::observe(signinToken_, now, ran.count())) changed = true;
    signinReport_ = r; // (after the answer is folded in: the gate counts it from here)
    // Once a run, after this start's own check didn't renew it: the app is theirs, and it has to go online soon.
    if (!signinOwnTold_ && r.gen > 0 && !r.busy && signinOwned() && !signinMember() && membertoken::ownNoticeDue(signinToken_, now)) {
        signinOwnTold_ = true;
        status_ = tr("Go online once to keep SculptForge unlocked on this device.");
    }
    if (changed) saveProjectPrefs();
}

bool App::signinTyping() const { return ImGui::GetFrameCount() <= signinTypingFrame_ + 1; }

CanvasRect App::signinRoom(const CanvasRect& safe) {
    // Never while a press is down, or on the frame it lifts: a tap on Sign in or Paste takes the keyboard from the box, and
    // a screen that moved right then would slide the button from under the finger.
    if (!ImGui::IsMouseDown(ImGuiMouseButton_Left) && !ImGui::IsMouseReleased(ImGuiMouseButton_Left)) {
        const float top = signinTyping() ? softkb::keyboardTop(window_) : 0.0f;
        if (top != signinKeyboardTop_) {
            signinKeyboardTop_ = top;
            signinScroll_ = 3; // (the window takes its new size over a frame or two)
            redrawIn(0.0);
        }
    }
    CanvasRect room = safe;
    room.h = softkb::roomAbove(safe.y, safe.h, signinKeyboardTop_, 100.0f * uiScale_);
    return room;
}

void App::drawSigninCheckFailed(float w, bool button) {
    using membertoken::Net;
    const Net why = signinCheckFailed_;
    const char* line = why == Net::Offline   ? tr("The membership service couldn't be reached. Check the connection and try again.")
                       : why == Net::Limited ? limitedLine()
                       : why == Net::Refused ? refusedLine()
                       : why == Net::NewDevices ? tr("This member code was used on 6 new devices in the last 90 days, so a new one can't "
                                                     "sign in now. Devices signed in already keep working. Need help? Reply to your welcome mail.")
                       : why == Net::Failed ? failedLine()
                                            : nullptr; // (None: answered; Devices: the list of devices says it)
    if (!line) return;
    ImGui::PushStyleColor(ImGuiCol_Text, theme::accent);
    ImGui::TextWrapped("%s", line);
    ImGui::PopStyleColor();
    if (!button) return;
    const double wait = signinAskedAt_ + (why == Net::Limited ? kSigninLimitedHold : kSigninCheckHold) - ImGui::GetTime();
    char label[128];
    if (wait > 90.0) std::snprintf(label, sizeof label, tr("Check again (%d min)##signin.check"), int(std::ceil(wait / 60.0)));
    else if (wait > 0.0) std::snprintf(label, sizeof label, tr("Check again (%d s)##signin.check"), int(std::ceil(wait)));
    else std::snprintf(label, sizeof label, "%s", tr("Check again##signin.check"));
    ImGui::BeginDisabled(signinReport_.busy || wait > 0.0);
    if (ImGui::Button(label, ImVec2(w, ui::TouchHit(ImGui::GetFrameHeight())))) {
        membersignin::check();
        signinNextCheck_ = signinClock() + membertoken::kRefreshSeconds;
        signinAskedAt_ = ImGui::GetTime(); // (one try: held from the press, before the platform side says it's busy)
    }
    ImGui::EndDisabled();
    if (wait > 0.0) redrawIn(std::min(wait, 1.0)); // (the count goes down by itself)
    ui::HelpText("Check again", nullptr, "Ask the membership service now. It can be asked once a minute; after too many tries, once a "
                                         "quarter of an hour.");
}

// The code box (not signed in, or replacing the code), or who is signed in.
void App::drawMemberSignin(bool gate) {
    if (!membersignin::enabled()) return;
    const float w = ImGui::GetContentRegionAvail().x;
    const int64_t now = signinClock();
    const membertoken::Status st = membertoken::status(signinToken_, now);
    if ((signinMember() || signinOwned()) && !signinReplacing_) {
        const bool member = signinMember();
        ImGui::TextWrapped("%s", member ? tr("Signed in with your member code. Thank you for being a member!")
                                        : tr("Signed in with your member code."));
        // A store build that sells the app: who has it already, who still buys it. Nothing to say to someone who owns it by the
        // store's purchase (bought, or a redeemed code): the window says "You own SculptForge" above, and it needs no yearly membership.
        const bool bought = storeUnlocked();
        if (storebilling::ownOffered() && !bought)
            ImGui::TextWrapped("%s", signinOwned() ? tr("Your yearly membership includes this app, also after it ends, unless the "
                                                        "payment is refunded or disputed. Go online at least once every 90 days.")
                                   : (signinToken_.flags & membertoken::kNotOwned)
                                       ? tr("Your membership doesn't include this app: only a yearly membership paid at its full price "
                                            "does. Try it free or own it with one payment.")
                                       // (the answer is missing: the app can't know who is yearly, so it speaks to both)
                                       : tr("The membership service hasn't said yet whether your membership includes this app. A yearly "
                                            "membership paid at its full price does: the app asks again by itself. With any other "
                                            "membership, try it free or own it with one payment."));
        drawSigninCheckFailed(w, true);
        if (member && membertoken::noticeDue(signinToken_, now)) {
            ImGui::PushStyleColor(ImGuiCol_Text, theme::accent);
            ImGui::TextWrapped("%s", tr("Connect once to keep your membership active."));
            ImGui::PopStyleColor();
        } else if (member && !(signinToken_.flags & membertoken::kRenewing)) {
            const std::time_t end = std::time_t(signinToken_.exp - membersignin::clockShift());
            char day[32] = "";
            if (const std::tm* tm = std::localtime(&end)) std::strftime(day, sizeof day, "%Y-%m-%d", tm);
            ImGui::TextWrapped(tr("Your membership doesn't renew: it ends on %s."), day);
        } else if (!member && !bought && membertoken::ownNoticeDue(signinToken_, now)) {
            ImGui::PushStyleColor(ImGuiCol_Text, theme::accent);
            ImGui::TextWrapped("%s", tr("Go online once to keep SculptForge unlocked on this device."));
            ImGui::PopStyleColor();
        }
        if (ImGui::Button(tr("Replace code##signin.replace"), ImVec2(w, ui::TouchHit(ImGui::GetFrameHeight())))) {
            signinReplacing_ = true;
            signinMessage_.clear();
        }
        ui::HelpText("Replace code", nullptr, "Sign in with another member code (a new one from the welcome mail or support).",
                     gate ? "Membership screen" : "Help > Membership");
        return;
    }
    const membertoken::Status own = storebilling::ownOffered() || !storebilling::enabled() ? membertoken::ownStatus(signinToken_, now)
                                                                                           : membertoken::Status::None; // (signinOwned)
    const bool retry = own == membertoken::Status::Expired && !storeUnlocked();
    if (retry) { // theirs, but offline for 90 days: one check opens it again, no code to type
        if (!gate || !storebilling::ownOffered()) // (that screen says it at the top: drawStoreOwnGateText)
            ImGui::TextWrapped("%s", tr("Go online once to unlock SculptForge on this device again."));
        ImGui::BeginDisabled(signinReport_.busy);
        if (ImGui::Button(tr("Try again##signin.retry"), ImVec2(w, ui::TouchHit(ImGui::GetFrameHeight())))) storeForeground();
        ImGui::EndDisabled();
    }
    // A stored code whose check got no answer: why, and (unless Try again is just above) Check again. A code just typed says its own.
    if (signinReport_.hasCode && !signinAwaiting_ && signinMessage_.empty() && !signinReplacing_) drawSigninCheckFailed(w, !retry);
    if (storebilling::ownOffered())
        ImGui::TextWrapped("%s", tr("A yearly membership paid at its full price includes this app: sign in with the member code from your "
                                    "welcome mail."));
    else if (storebilling::enabled())
        ImGui::TextWrapped("%s", tr("Already a member? Sign in with the member code from your welcome mail."));
    else if (!gate) // (the gate's own heading already says where the code is)
        ImGui::TextWrapped("%s", tr("Your member code is in your welcome mail."));
    if (st == membertoken::Status::ClockBehind || own == membertoken::Status::ClockBehind) {
        ImGui::PushStyleColor(ImGuiCol_Text, theme::accent);
        ImGui::TextWrapped("%s", tr("This device's date and time look wrong. Set them right, then try again."));
        ImGui::PopStyleColor();
    }
    // Paste beside the box, or under it where the box would be too narrow to show a whole code. The clipboard is read on a
    // press only; what was copied may be the whole mail line.
    const float buttonHeight = ui::TouchHit(ImGui::GetFrameHeight());
    const char* paste = tr("Paste##signin.paste");
    const float pasteWidth = std::max(ImGui::CalcTextSize(paste, nullptr, true).x + 4.0f * ImGui::GetStyle().FramePadding.x, buttonHeight);
    const float boxWidth = w - pasteWidth - ImGui::GetStyle().ItemSpacing.x;
    const char* hint = tr("XXXXX-XXXXX-XXXXX-XXXXX-XXXXXX");
    const bool beside = boxWidth >= ImGui::CalcTextSize(hint).x + 2.0f * ImGui::GetStyle().FramePadding.x;
    // A whole code is to be read back after a paste: on a narrow phone the box's text is made smaller to show all of it.
    const float codeWidth = std::max(ImGui::CalcTextSize(hint).x,
                                     std::strlen(signinCode_) <= std::strlen(hint) ? ImGui::CalcTextSize(signinCode_).x : 0.0f);
    const float inner = (beside ? boxWidth : w) - 2.0f * ImGui::GetStyle().FramePadding.x;
    const float fontScale = ImGui::GetCurrentWindow()->FontWindowScale;
    ImGui::SetWindowFontScale(fontScale * std::clamp(inner / std::max(codeWidth, 1.0f), 0.7f, 1.0f));
    ImGui::SetNextItemWidth(beside ? boxWidth : w);
    // (a finger layout: the field is as tall as the buttons, at least 44 px: ui::TouchHit)
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding,
                        ImVec2(ImGui::GetStyle().FramePadding.x,
                               std::max(ImGui::GetStyle().FramePadding.y, (buttonHeight - ImGui::GetFontSize()) * 0.5f)));
    const bool enter = ImGui::InputTextWithHint("##signin.code", hint, signinCode_, sizeof signinCode_,
                                                ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_CharsUppercase);
    ImGui::PopStyleVar();
    ImGui::SetWindowFontScale(fontScale);
    const bool typing = ImGui::IsItemActive();
    const float boxTop = ImGui::GetItemRectMin().y;
    if (beside) ImGui::SameLine();
    ImGui::BeginDisabled(signinAwaiting_);
    if (ImGui::Button(paste, ImVec2(beside ? pasteWidth : w, buttonHeight))) {
        char* clip = SDL_GetClipboardText(); // (iPadOS asks the person first: "Allow Paste")
        const std::string code = membertoken::codeInText(clip ? clip : "");
        if (clip) std::memset(clip, 0, std::strlen(clip));
        SDL_free(clip);
        if (code.empty()) {
            signinMessage_ = tr("No member code in what you copied. Copy it from your welcome mail, then tap Paste.");
        } else {
            std::snprintf(signinCode_, sizeof signinCode_, "%.5s-%.5s-%.5s-%.5s-%.6s", code.c_str(), code.c_str() + 5,
                          code.c_str() + 10, code.c_str() + 15, code.c_str() + 20);
            signinMessage_.clear();
        }
    }
    ImGui::EndDisabled();
    ImGui::BeginDisabled(signinAwaiting_ || signinCode_[0] == '\0');
    const bool send = ImGui::Button(tr("Sign in##signin.send"), ImVec2(w, buttonHeight)) || (enter && signinCode_[0] != '\0');
    ImGui::EndDisabled();
    if (typing) { // the box and its button stay where they can be seen above the keyboard
        ImGuiWindow* window = ImGui::GetCurrentWindow();
        const float bottom = ImGui::GetItemRectMax().y;
        signinTypingFrame_ = ImGui::GetFrameCount();
        signinBoxBottom_ = bottom;
        signinBoxClipped_ = boxTop < window->InnerClipRect.Min.y - 0.5f || bottom > window->InnerClipRect.Max.y + 0.5f;
        if (signinScroll_ > 0 && signinKeyboardTop_ > 0.0f) {
            ImGui::ScrollToRect(window, ImRect(window->InnerClipRect.Min.x, boxTop, window->InnerClipRect.Min.x + 1.0f, bottom),
                                ImGuiScrollFlags_KeepVisibleEdgeY);
            --signinScroll_;
            redrawIn(0.0);
        }
    }
    if (send && !signinAwaiting_) {
        const std::string code = membertoken::codeInText(signinCode_);
        if (code.empty()) {
            signinMessage_ = tr("That isn't a member code: it has 26 letters and digits, as in your welcome mail.");
        } else if (membersignin::submit(code)) {
            std::memset(signinCode_, 0, sizeof signinCode_); // (the box forgets it at once; only the device's secure storage keeps it)
            signinAwaiting_ = true;
            signinMessage_ = tr("Checking your code...");
        } else {
            signinMessage_ = tr("The code couldn't be stored on this device. Try again.");
        }
    }
    if (signinReplacing_ && ImGui::Button(tr("Keep the current code##signin.keep"), ImVec2(w, ui::TouchHit(ImGui::GetFrameHeight())))) {
        signinReplacing_ = false;
        signinMessage_.clear();
        std::memset(signinCode_, 0, sizeof signinCode_);
    }
    // The membership has all its devices (the server's count, now 2): sign one out to use it here (nobody is signed out without asking).
    if (signinReport_.net == membertoken::Net::Devices && !signinReport_.devices.empty() && !signinAwaiting_) {
        ImGui::Spacing();
        ImGui::TextWrapped("%s", tr("Your membership is in use on 2 devices. Sign out one of them to use it here:"));
        const float button = ImGui::CalcTextSize(tr("Sign out")).x + ImGui::GetStyle().FramePadding.x * 4.0f;
        for (const membertoken::Device& d : signinReport_.devices) {
            ImGui::PushID(d.id.c_str());
            const std::time_t seen = std::time_t(d.lastSeen - membersignin::clockShift());
            char day[32] = "";
            if (const std::tm* tm = std::gmtime(&seen)) std::strftime(day, sizeof day, "%Y-%m-%d", tm);
            ImGui::AlignTextToFramePadding();
            ImGui::TextWrapped(tr("%s, last used %s"), d.name.empty() ? tr("A device") : d.name.c_str(), day);
            ImGui::SameLine(std::max(0.0f, w - button));
            ImGui::BeginDisabled(signinReport_.removing);
            if (ImGui::Button(tr("Sign out##signin.device"), ImVec2(button, ui::TouchHit(ImGui::GetFrameHeight())))) {
                membersignin::removeDevice(d.id); // (then the pending code is asked again: the answer comes as usual)
                signinAwaiting_ = true;
                signinMessage_ = tr("Signing that device out...");
            }
            ImGui::EndDisabled();
            ImGui::PopID();
        }
    }
    if (!signinMessage_.empty()) {
        ImGui::PushStyleColor(ImGuiCol_Text, theme::accent);
        ImGui::TextWrapped("%s", signinMessage_.c_str());
        ImGui::PopStyleColor();
        // A new outcome is brought into view (nothing moves when it already shows), never under a press.
        if (signinMessage_ != signinMessageSeen_ && !ImGui::IsMouseDown(ImGuiMouseButton_Left) &&
            !ImGui::IsMouseReleased(ImGuiMouseButton_Left)) {
            if (!typing) ImGui::ScrollToItem(ImGuiScrollFlags_KeepVisibleEdgeY);
            signinMessageSeen_ = signinMessage_;
            redrawIn(0.0);
        }
    } else {
        signinMessageSeen_.clear();
    }
    // The members' APK (a sideloaded build, no store): where the code comes from. The Play build says nothing more here.
    if (membersignin::signinOnly()) {
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextDisabled("%s", tr("Lost it? Reply to your welcome mail and we'll send a new one. Not a member yet? See "
                                     "sculptforge.app."));
        ImGui::PopTextWrapPos();
    }
}

} // namespace sf
