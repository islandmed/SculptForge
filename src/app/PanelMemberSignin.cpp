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
#include "app/StoreBilling.h"
#include "app/Theme.h"
#include "app/Ui.h"

#include <imgui.h>

#include <cstdio>
#include <algorithm>
#include <cstring>
#include <ctime>
#include <random>

namespace sf {

int64_t App::signinClock() const { return memberClock() + membersignin::clockShift(); }

bool App::signinMember() const {
    return membersignin::enabled() && signinRestored_ && membertoken::entitled(signinToken_, signinClock());
}

// Never without SCULPTFORGE_STORE_OWN: a members-only build opens for members alone.
bool App::signinOwned() const {
    return storebilling::ownOffered() && membersignin::enabled() && signinRestored_ &&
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
        if (signinAwaiting_ && !r.busy) { // the answer to the code just typed: it counts only if the service granted it
            signinAwaiting_ = false;
            membertoken::State trial;
            trial.highestSeen = signinToken_.highestSeen;
            const membertoken::Answer a = answered ? membertoken::accept(trial, r.body, keys, install, now) : membertoken::Answer::Offline;
            const bool held = !signinToken_.token.empty() || !signinToken_.own.empty();
            // "No membership, the app is theirs": only a build that offers the app as a purchase takes such a code.
            const bool owner = a == membertoken::Answer::Owned && storebilling::ownOffered();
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
                else if (r.net == membertoken::Net::Limited)
                    signinMessage_ = tr("Too many tries for now. Wait a few minutes, then try again.");
                else
                    signinMessage_ = tr("The membership service couldn't be reached. Check the connection and try again.");
            }
        } else if (!signinAwaiting_ && answered) { // the stored code's regular check
            const bool was = signinMember(), wasOwned = signinOwned();
            const membertoken::Answer a = membertoken::accept(signinToken_, r.body, keys, install, now);
            changed = changed || a == membertoken::Answer::Granted || a == membertoken::Answer::Revoked ||
                      a == membertoken::Answer::Owned;
            if (a == membertoken::Answer::Granted && !was) status_ = tr("Signed in. Thank you for being a member!");
            else if (!wasOwned && signinOwned() && !signinMember()) status_ = tr("Thank you! SculptForge is unlocked.");
        }
    }
    membertoken::observe(signinToken_, now);
    signinReport_ = r; // (after the answer is folded in: the gate counts it from here)
    if (changed) saveProjectPrefs();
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
        if (member && membertoken::noticeDue(signinToken_, now)) {
            ImGui::PushStyleColor(ImGuiCol_Text, theme::accent);
            ImGui::TextWrapped("%s", tr("Connect once to keep your membership active."));
            ImGui::PopStyleColor();
        } else if (member && !(signinToken_.flags & membertoken::kRenewing)) {
            const std::time_t end = std::time_t(signinToken_.exp - membersignin::clockShift());
            char day[32] = "";
            if (const std::tm* tm = std::localtime(&end)) std::strftime(day, sizeof day, "%Y-%m-%d", tm);
            ImGui::TextWrapped(tr("Your membership doesn't renew: it ends on %s."), day);
        }
        if (ImGui::Button(tr("Replace code##signin.replace"), ImVec2(w, ui::TouchHit(ImGui::GetFrameHeight())))) {
            signinReplacing_ = true;
            signinMessage_.clear();
        }
        ui::HelpText("Replace code", nullptr, "Sign in with another member code (a new one from the welcome mail or support).",
                     gate ? "Membership screen" : "Help > Membership");
        return;
    }
    if (storebilling::enabled())
        ImGui::TextWrapped("%s", tr("Already a member? Sign in with the member code from your welcome mail."));
    else if (!gate) // (the gate's own heading already says where the code is)
        ImGui::TextWrapped("%s", tr("Your member code is in your welcome mail."));
    if (st == membertoken::Status::ClockBehind) {
        ImGui::PushStyleColor(ImGuiCol_Text, theme::accent);
        ImGui::TextWrapped("%s", tr("This device's date and time look wrong. Set them right, then try again."));
        ImGui::PopStyleColor();
    }
    ImGui::SetNextItemWidth(w);
    // (a finger layout: the field is as tall as the buttons, at least 44 px: ui::TouchHit)
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding,
                        ImVec2(ImGui::GetStyle().FramePadding.x,
                               std::max(ImGui::GetStyle().FramePadding.y, (ui::TouchHit(ImGui::GetFrameHeight()) - ImGui::GetFontSize()) * 0.5f)));
    const bool enter = ImGui::InputTextWithHint("##signin.code", tr("XXXXX-XXXXX-XXXXX-XXXXX-XXXXXX"), signinCode_, sizeof signinCode_,
                                                ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_CharsUppercase);
    ImGui::PopStyleVar();
    ImGui::BeginDisabled(signinAwaiting_ || signinCode_[0] == '\0');
    const bool send = ImGui::Button(tr("Sign in##signin.send"), ImVec2(w, ui::TouchHit(ImGui::GetFrameHeight()))) || (enter && signinCode_[0] != '\0');
    ImGui::EndDisabled();
    if (send && !signinAwaiting_) {
        const std::string code = membertoken::normalizeCode(signinCode_);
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
    // The membership has its 3 devices: sign one out to use it here (nobody is signed out without asking).
    if (signinReport_.net == membertoken::Net::Devices && !signinReport_.devices.empty() && !signinAwaiting_) {
        ImGui::Spacing();
        ImGui::TextWrapped("%s", tr("Your membership is in use on 3 devices. Sign out one of them to use it here:"));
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
