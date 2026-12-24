// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The membership a store build sells through the store (the Play build: app/StoreBilling.h; core/StoreMembership.h decides).
// Help > Membership, the top bar's heart and Preferences > Membership open its window. A members-only build
// (SCULPTFORGE_STORE_GATE) also has the gate: while it is closed, a screen in front of everything explains the free trial,
// the price and how to cancel, sells the plans, restores purchases and keeps the person's own files at hand (open, save a
// copy, export), and every input goes to that screen only (App::storeGateEvent). It names only the store's own prices and
// pages: never the website's membership, a price of ours or a way to pay outside the store (Support.h kSiteMembershipShown).
// The members' APK has no store: member sign-in (PanelMemberSignin.cpp) is its only way in, and the same gate, screen and
// rules apply; the Play build has both (a signed-in member counts like a store member).
// Every other build has none of it: membershipBuild() is false and each function here returns at once.
// With SCULPTFORGE_STORE_OWN (storebilling::ownOffered: what the store scripts build) the app has its own 7-day trial and is
// owned with one purchase. No plans are sold there. Yearly members keep the app, also after the plan ended: they
// sign in with their code; a monthly one tries or buys it like anyone (owner 12-20). The functions named ...Own... and the `own` branches draw that.
#include "app/App.h"
#include "app/Demo.h"
#include "app/I18n.h"
#include "app/LabelWrap.h"
#include "app/MemberSignin.h"
#include "app/NativeDialog.h"
#include "app/StoreBilling.h"
#include "app/Support.h"
#include "app/Theme.h"
#include "app/Ui.h"

#include <imgui.h>
#include <imgui_impl_sdl3.h>
#include <imgui_internal.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string_view>
#include <vector>
#include <string>

namespace sf {

namespace {

const char* storeName() {
#ifdef __ANDROID__
    const char* name = "Google Play";
#elif defined(SF_IOS)
    const char* name = "the App Store";
#else
    const char* name = "the store"; // (the desktop stand-in: tests and screenshots)
#endif
    // (it goes into translated sentences as it is: the English article only into English ones)
    return language() != Language::English && std::strncmp(name, "the ", 4) == 0 ? name + 4 : name;
}

// Everything a person does with keys, pointer, fingers, pen or a controller (not window, quit or file-drop events).
bool inputEvent(Uint32 type) {
    return (type >= SDL_EVENT_KEY_DOWN && type <= SDL_EVENT_TEXT_EDITING_CANDIDATES) ||
           (type >= SDL_EVENT_MOUSE_MOTION && type <= SDL_EVENT_MOUSE_WHEEL) ||
           (type >= SDL_EVENT_JOYSTICK_AXIS_MOTION && type < SDL_EVENT_FINGER_DOWN) ||
           (type >= SDL_EVENT_FINGER_DOWN && type <= SDL_EVENT_FINGER_CANCELED) ||
           (type >= SDL_EVENT_PEN_PROXIMITY_IN && type <= SDL_EVENT_PEN_AXIS);
}

} // namespace

bool App::membershipBuild() const { return storebilling::enabled() || membersignin::enabled(); }
bool App::membershipGateOn() const { return storebilling::gateOn() || membersignin::signinOnly(); }

// The app is owned (the store's answer, else what this device remembers): the app opens, but it is no membership. Always
// false without SCULPTFORGE_STORE_OWN (tickStoreBilling drops those facts).
bool App::storeUnlocked() const {
    return storebilling::enabled() && store::isUnlocked(storeCache_, storeSnap_);
}

// Who sculpts without a trial. SCULPTFORGE_STORE_OWN: an owner (bought here, or a paid yearly membership, which the member
// code's answer says). Everywhere else: every member.
bool App::storeAppIncluded() const {
    if (!storebilling::ownOffered()) return storeMember();
    return storeUnlocked() || signinOwned();
}

store::Trial App::storeTrial() const {
    return storebilling::enabled() ? store::trialState(storeCache_, storeSnap_, memberClock()) : store::Trial::None;
}

bool App::storeMember() const {
    return (storebilling::enabled() && store::isMember(storeCache_, storeSnap_, memberClock())) || signinMember();
}

namespace {
// What the gate reads: the store's answer, or in a sign-in-only build the sign-in service's answers (each one counts).
store::Snapshot gateSnapshot(const store::Snapshot& storeSnap, const membertoken::Report& signin) {
    return membersignin::signinOnly() ? store::signinOnlySnapshot(signin.gen) : storeSnap;
}
} // namespace

void App::storeForeground(bool returned) {
    if (!membershipBuild()) return;
    // The service answers a code 30 times a day, all its devices together: someone signed in who switches apps a lot must not use that
    // up. Anyone whose app isn't open is asked for every time (they may have just renewed, or a monthly member gone yearly), and so is a
    // press of a button.
    const int64_t since = signinClock() - signinAnsweredAt_;
    const bool fresh = returned && signinAnsweredAt_ > 0 && since >= 0 && since < membertoken::kReturnSeconds && (signinMember() || signinOwned()) &&
                       storeGate_.state == store::Gate::Member;
    if (membersignin::enabled() && signinStarted_ && !fresh) {
        membersignin::check();
        signinNextCheck_ = signinClock() + membertoken::kRefreshSeconds;
    }
    if (storebilling::enabled() && storeStarted_) {
        storebilling::refresh();
        storeNextRefresh_ = memberClock() + store::kRefreshSeconds;
    }
    if (membershipGateOn() && (storeStarted_ || signinStarted_)) { // a decision point: the next answer may close the gate
        store::gateResume(storeGate_, gateSnapshot(storeSnap_, signinReport_).gen);
        storeDecideSince_ = ImGui::GetTime();
    }
}

// An answer is due: the start's or a return's decision, an open purchase window, a member code being checked.
bool App::storeAnswerDue(double t) const {
    return (membershipGateOn() && (storeGate_.state == store::Gate::Checking || t - storeDecideSince_ < store::kDecideWaitSeconds + 1.0)) ||
           (storebilling::enabled() && storeSnap_.flow == store::Flow::Open) || signinAwaiting_ || signinReport_.removing;
}

// An idle app draws no frame by itself, and a new window's first one is hidden while it sizes itself: the store's screen asks
// for frames until it stands as it will stay (also when its text changed its height, and while the dim behind it comes in).
void App::storeScreenSettle(bool gate) {
    const ImGuiWindow* window = ImGui::GetCurrentWindow();
    const ImVec4 is(window->Pos.x, window->Pos.y, window->Size.y, window->DC.CursorMaxPos.y - window->DC.CursorStartPos.y);
    const ImVec4 was = storeScreenAt_;
    storeScreenAt_ = is;
    const float moved = std::max({std::abs(is.x - was.x), std::abs(is.y - was.y), std::abs(is.z - was.z), std::abs(is.w - was.w)});
    if (!window->Hidden && moved < 0.5f && (!gate || GImGui->DimBgRatio >= 1.0f)) return;
    ++storeScreenAsked_;
    redrawIn(0.0);
}

void App::tickStoreMembership() {
    if (!membershipBuild()) return;
    tickMemberSignin();
    const int64_t now = memberClock();
    const double t = ImGui::GetTime();
    if (storebilling::enabled()) tickStoreBilling(now, t);
    if (storeAnswerDue(t)) redrawIn(0.25); // (answers are read on drawn frames: an idle app would leave it at "Checking")
    if (!membershipGateOn()) return;
    const bool waitedOut = t - storeDecideSince_ >= store::kDecideWaitSeconds;
    store::gateUpdate(storeGate_, gateSnapshot(storeSnap_, signinReport_), storeCache_, now, waitedOut,
                      signinOwned() || (!storebilling::ownOffered() && signinMember()));
    // The screen follows the latch, but never under a held stroke or drag: it closes once the hand is off.
    const bool closed = storeGate_.state != store::Gate::Member;
    if (closed != storeGateLocked_ && (!closed || drag_ == Drag::None)) {
        storeGateLocked_ = closed;
        if (closed) showStoreMembership_ = false; // (the gate screen has it all)
        redrawIn(0.0);
    }
}

void App::tickStoreBilling(int64_t now, double t) {
    if (!storeStarted_) {
        storeStarted_ = true;
        storebilling::start(); // (connects and asks for the products and the purchases)
        storeNextRefresh_ = now + store::kRefreshSeconds;
        storeDecideSince_ = ImGui::GetTime();
        storeNextPoll_ = 0.0;
    }
    if (storebilling::fakeEnded() && storeCache_.product.empty() && !storeCache_.ended) // (stand-in only: a past membership)
        storeCache_.product = store::kProductMonthly;
    // The trial's time moves on while the app runs, so a device clock that stands still or goes back gives nothing.
    const auto ticked = std::chrono::steady_clock::now();
    if (storeTickedAt_ == std::chrono::steady_clock::time_point{}) storeTickedAt_ = ticked;
    if (const auto ran = std::chrono::duration_cast<std::chrono::seconds>(ticked - storeTickedAt_).count(); ran > 0) {
        storeTickedAt_ += std::chrono::seconds(ran);
        if (store::tickTrial(storeCache_, now, ran)) {
            storebilling::noteTrialSeen(storeCache_.trialSeen);
            saveProjectPrefs();
        }
    }
    if (now >= storeNextRefresh_) {
        storebilling::refresh(); // (mid-session: it may open the gate, never close it)
        storeNextRefresh_ = now + store::kRefreshSeconds;
    }
    if (t >= storeNextPoll_) { // (twice a second: a small string from the Java side)
        storeNextPoll_ = t + 0.5;
        store::Snapshot s;
        if (store::parseSnapshot(storebilling::state(), s).empty()) {
            const bool own = storebilling::ownOffered();
            // (the one place: nothing below, the gate or a screen sees what this build doesn't sell)
            if (own) store::ownOnce(s);
            else store::membersOnly(s);
            const bool wasMember = storeMember(), wasUnlocked = storeUnlocked(), hadTrial = storeCache_.trialStart > 0;
            const int64_t seenBefore = storeCache_.trialSeen;
            storeSnap_ = std::move(s);
            if (store::observe(storeCache_, storeSnap_, now)) saveProjectPrefs();
            if (storeCache_.trialSeen / 600 != seenBefore / 600) storebilling::noteTrialSeen(storeCache_.trialSeen);
            // (with the app trial and unlock, a purchase window that is still open counts too: the App Store can list what
            // was bought a poll before it says "done")
            const bool bought = storeSnap_.flow == store::Flow::Done || (own && storeSnap_.flow == store::Flow::Open);
            if (!wasMember && storeMember() && bought) status_ = tr("Thank you for becoming a member!");
            else if (!wasUnlocked && storeUnlocked() && bought) {
                status_ = tr("Thank you! SculptForge is unlocked.");
                storeBought_ = StoreBought::App;
                storeBoughtScroll_ = true;
                redrawIn(0.0);
            } else if (!hadTrial && storeCache_.trialStart > 0 && bought) {
                status_ = tr("Your free 7-day trial has started.");
                storeTrialTold_ = true;
                storeBought_ = StoreBought::Trial;
                storeBoughtScroll_ = true;
                redrawIn(0.0);
            }
            if (!hadTrial && storeCache_.trialStart > 0) storeRestore_ = RestoreAsk::None; // (Restore found a running trial)
            // Once a run, while the trial is what lets the person in: how long is left.
            if (!storeTrialTold_ && !storeAppIncluded() && storeTrial() == store::Trial::Running) {
                storeTrialTold_ = true;
                char line[200];
                std::snprintf(line, sizeof line, tr("Free trial, days left: %d"), store::trialDaysLeft(storeCache_, storeSnap_, now));
                status_ = line;
            }
        }
    }
    settleStoreRestore();
}

namespace {
const char* unverifiedText() {
    return tr("%s lists your purchase, but this device couldn't verify it, so it doesn't count yet. Restart the device, then try "
              "Restore purchases again.");
}
// A line that names the store, also as its first word ("The App Store finished...").
std::string storeSentence(const char* text) {
    char line[600];
    std::snprintf(line, sizeof line, text, storeName());
    if (line[0] >= 'a' && line[0] <= 'z') line[0] = char(line[0] - 'a' + 'A');
    return line;
}
} // namespace

// The answer to Restore purchases: the first one newer than the press, once the App Store's sync is over. A membership or
// the app's purchase opens the screen by itself and a waiting payment has its own line; anything else is said under the button.
void App::settleStoreRestore() {
    if (storeAppIncluded()) storeRestore_ = RestoreAsk::None;
    if (storeRestore_ != RestoreAsk::Asking) return;
    const store::Snapshot& s = storeSnap_;
    if (s.restore == "asking") return; // (the App Store may be asking for the password)
    const bool answered = s.gen > storeRestoreGen_;
    if (!answered && ImGui::GetTime() - storeRestoreSince_ < 2.0 * store::kDecideWaitSeconds) return;
    if (s.restore == "cancelled") storeRestore_ = RestoreAsk::None; // (they closed the App Store's password window)
    else if (!answered || !s.restore.empty() || s.purchases != store::Query::Ok) storeRestore_ = RestoreAsk::Failed;
    else storeRestore_ = s.pending ? RestoreAsk::None : s.unverified ? RestoreAsk::Unverified : RestoreAsk::Nothing;
    storeRestoreScroll_ = true;
    redrawIn(0.0);
}

// While closed, and while the start's first answer is awaited (the gate screen says "Checking").
bool App::storeGateBlocking() const {
    return storeGateLocked_ || (membershipGateOn() && storeGate_.state == store::Gate::Checking);
}

bool App::storeSculptLocked() {
    if (!storeGateBlocking()) return false;
    if (storebilling::ownOffered())
        status_ = tr("Sculpting is locked: see the screen in front for your choices. Your files still open, save and export.");
    else
        status_ = tr("SculptForge on this device needs a membership: see the membership screen. Your files still open, save "
                     "and export.");
    return true;
}

bool App::storeGateEvent(const SDL_Event& e) {
    if (!storeGateBlocking() || !inputEvent(e.type)) return false;
    ImGui_ImplSDL3_ProcessEvent(&e); // (the gate screen is an ImGui window: it gets the input, nothing else does)
    return true;
}

// The plans, the trial line, Restore and the small print: the gate screen and the Membership window.
namespace {
// What the store screens draw, for UI tests: clipped_labels@StoreScreen.
struct StoreScope {
    StoreScope() { Demo::pushScope("StoreScreen"); }
    ~StoreScope() { Demo::popScope(); }
};

std::vector<std::string_view> storeLines(const char* label, float width) {
    const char* id = std::strstr(label, "##");
    return wrapLabel(std::string_view(label, id ? size_t(id - label) : std::strlen(label)),
                     width - 2.0f * ImGui::GetStyle().FramePadding.x,
                     [](std::string_view t) { return ImGui::CalcTextSize(t.data(), t.data() + t.size()).x; });
}

// How tall storeButton makes this label (two side by side take the taller height).
float storeButtonHeight(const char* label, float width) {
    return std::max(ui::TouchHit(ImGui::GetFrameHeight()),
                    float(storeLines(label, width).size()) * ImGui::GetTextLineHeight() + 2.0f * ImGui::GetStyle().FramePadding.y);
}

// The store screens' buttons: the whole label is always to be read. One too wide for its button goes onto more lines and the
// button grows downwards; it is never shrunk or cut off (a price cut off a buy button is a store-review fault, cto 12-13).
// The trial is the screen's main button (the accent fill) and "Own it" the second (an accent outline); all others stay quiet.
enum class StoreLook { Quiet, Main, Second };
bool storeButton(const char* label, const ImVec2& size, StoreLook look = StoreLook::Quiet) {
    int colors = 0;
    if (look == StoreLook::Main) {
        ImGui::PushStyleColor(ImGuiCol_Button, theme::accent);
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, theme::accentHover);
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, theme::accentHover);
        ImGui::PushStyleColor(ImGuiCol_Text, theme::textOnAccent);
        colors = 4;
    } else if (look == StoreLook::Second) {
        ImGui::PushStyleColor(ImGuiCol_Border, theme::accent);
        colors = 1;
    }
    ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, look == StoreLook::Second ? std::max(1.0f, 0.09f * ImGui::GetTextLineHeight())
                                                                                 : ImGui::GetStyle().FrameBorderSize);
    const std::vector<std::string_view> lines = storeLines(label, size.x);
    const float lineHeight = ImGui::GetTextLineHeight(), pad = ImGui::GetStyle().FramePadding.x;
    const ImVec2 at = ImGui::GetCursorScreenPos();
    const ImU32 ink = ImGui::GetColorU32(ImGuiCol_Text); // (with the disabled look, inside BeginDisabled)
    const bool wraps = lines.size() > 1;
    if (wraps) ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0, 0, 0, 0)); // (the same button and ID; its lines are drawn below)
    const bool hit = ImGui::Button(label, ImVec2(size.x, std::max(size.y, storeButtonHeight(label, size.x))));
    if (wraps) ImGui::PopStyleColor();
    ImGui::PopStyleVar();
    ImGui::PopStyleColor(colors);
    const ImVec2 made = ImGui::GetItemRectSize();
    float y = at.y + (made.y - float(lines.size()) * lineHeight) * 0.5f;
    bool cut = float(lines.size()) * lineHeight > made.y + 0.5f;
    for (const std::string_view line : lines) {
        const float w = ImGui::CalcTextSize(line.data(), line.data() + line.size()).x;
        cut = cut || w > made.x - 2.0f * pad + 0.5f;
        if (wraps) ImGui::GetWindowDrawList()->AddText(ImVec2(at.x + (made.x - w) * 0.5f, y), ink, line.data(), line.data() + line.size());
        y += lineHeight;
    }
    if (cut) Demo::noteClippedLabel(label);
    return hit;
}

// The store screens' grey lines, wrapped to the window.
void storeNote(const char* text) {
    ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
    ImGui::TextWrapped("%s", text);
    ImGui::PopStyleColor();
    if (ImGui::GetItemRectSize().x > ImGui::GetContentRegionAvail().x + 0.5f) Demo::noteClippedLabel(text);
}
} // namespace

void App::drawStorePlans(bool gate) {
    const StoreScope scope;
    const store::Snapshot& s = storeSnap_;
    const float w = ImGui::GetContentRegionAvail().x;
    if (s.keyMissing || s.billing == store::Billing::Unavailable) {
        ImGui::PushStyleColor(ImGuiCol_Text, theme::accent);
        if (storebilling::ownOffered())
            ImGui::TextWrapped(tr("%s can't be reached right now. Check the connection and that you are signed in there, then try again."),
                               storeName());
        else
#ifdef SF_IOS
        ImGui::TextWrapped("%s", tr("The App Store can't be reached for the membership right now. Check the connection and that "
                                    "you are signed in to the App Store, then try again."));
#else
        ImGui::TextWrapped(tr("%s can't be reached for the membership on this device right now. Check the connection, and that "
                              "the %s app is installed, up to date and signed in, then try again."),
                           storeName(), storeName());
#endif
        ImGui::PopStyleColor();
#ifndef SF_IOS // (the App Store text above already says it: no second grey line with the same news)
        if (!s.error.empty()) storeNote(s.error.c_str());
#endif
        if (storeButton(tr("Try again##store.retry"), ImVec2(w, ui::TouchHit(ImGui::GetFrameHeight())))) {
            storeRestore_ = RestoreAsk::None;
            storeForeground();
        }
    } else if (s.pending) {
        ImGui::TextWrapped(tr("Your payment is waiting to be completed in %s. SculptForge opens as soon as it goes through."),
                           storeName());
    } else {
        // Offline with the store app there: its question fails. Say so, never an endless "Asking" or silent plans.
        const bool own = storebilling::ownOffered();
        const bool settled = own && storeAppIncluded(); // (theirs already: no price or answer to wait for)
        const bool noPrices = !settled && s.priceMonthly.empty() && s.priceYearly.empty() && s.priceUnlock.empty();
        const bool unreachable = !settled && (s.purchases == store::Query::Error || (noPrices && !s.error.empty()));
        if (unreachable && storeRestore_ == RestoreAsk::None) { // (a Restore answer on screen says it already)
            ImGui::PushStyleColor(ImGuiCol_Text, theme::accent);
            ImGui::TextWrapped(tr("Couldn't reach %s. Check the connection, then try again."), storeName());
            ImGui::PopStyleColor();
        }
        if (unreachable && (noPrices || own)) { // (own: the trial waits for the purchases answer, so prices alone are not enough)
            if (storeButton(tr("Try again##store.retry"), ImVec2(w, ui::TouchHit(ImGui::GetFrameHeight())))) {
                storeRestore_ = RestoreAsk::None;
                storeForeground();
            }
        } else if (noPrices) {
            char asking[256];
            std::snprintf(asking, sizeof asking, tr("Asking %s for the prices..."), storeName());
            storeNote(asking);
        }
        ImGui::BeginDisabled(s.flow == store::Flow::Open);
        if (own) drawStoreOwnChoices(); // (the trial and "Own it"; no plan has a price then)
        for (const bool yearly : {false, true}) {
            const std::string& price = yearly ? s.priceYearly : s.priceMonthly;
            if (price.empty()) continue;
            const std::string shown = unbrokenPrice(price); // (a price is never split over two lines)
            const int days = store::trialDays(yearly ? s.trialYearly : s.trialMonthly);
            char label[200];
            if (days > 0)
                std::snprintf(label, sizeof label, yearly ? tr("Start the free trial, then %s a year##store.yearly")
                                                          : tr("Start the free trial, then %s a month##store.monthly"),
                              shown.c_str());
            else
                std::snprintf(label, sizeof label, yearly ? tr("Yearly: %s a year##store.yearly") : tr("Monthly: %s a month##store.monthly"),
                              shown.c_str());
            if (storeButton(label, ImVec2(w, ui::TouchHit(ImGui::GetFrameHeight())))) {
                storeRestore_ = RestoreAsk::None;
                if (!storebilling::buy(yearly))
                    status_ = std::string(storeName()) + ": " + tr("the purchase window didn't open; try again in a moment");
            }
        }
        ImGui::EndDisabled();
        if (own) drawStoreOutcome(); // (not dimmed with the buttons while the store's window is open)
        if (!own && s.flow == store::Flow::Error && !s.error.empty()) storeNote(s.error.c_str());
    }
    if (storebilling::ownOffered()) storeGap();
    if (storeButton(tr("Restore purchases##store.restore"), ImVec2(w, ui::TouchHit(ImGui::GetFrameHeight())))) {
        store::Snapshot before; // (read now: the polled one may be half a second old)
        storeRestoreGen_ = store::parseSnapshot(storebilling::state(), before).empty() ? before.gen : storeSnap_.gen;
        storeRestore_ = RestoreAsk::Asking;
        storeAsked_ = StoreBought::None; // (its answer replaces the last window's)
        storeRestoreSince_ = ImGui::GetTime();
        storebilling::restore(); // (the App Store syncs with the account first)
        storeForeground(); // (also a decision point: what the store says now counts)
        status_ = std::string(storeName()) + ": " + tr("asking for your purchases again");
    }
    const char* where = gate ? "Membership screen" : "Help > Membership";
    if (storebilling::ownOffered())
        ui::HelpText("Restore purchases", nullptr,
                     "Bought the app on this store account (another device, a reinstall)? This asks the store again.",
                     gate ? "First screen" : "Help > Purchase and restore");
    else
        ui::HelpText("Restore purchases", nullptr,
                     "Already a member on this store account (another device, a reinstall)? This asks the store again.", where);
    drawStoreRestoreAnswer(w);
    drawStoreTerms();
}

// On the screen itself: the status bar is behind the gate (App Review presses this button on an account with nothing to restore).
void App::drawStoreRestoreAnswer(float width) {
    if (storeRestore_ == RestoreAsk::None) return;
    if (storeRestore_ == RestoreAsk::Asking) {
        char asking[256];
        std::snprintf(asking, sizeof asking, tr("Asking %s for your purchases..."), storeName());
        storeNote(asking);
        redrawIn(0.5);
        return;
    }
    const std::string text = storeSentence(
                  storeRestore_ == RestoreAsk::Unverified
                      ? unverifiedText()
                  : storeRestore_ == RestoreAsk::Nothing
                      ? tr("No purchases found. If you bought with another account, sign in to it in %s, then try again.")
                      : tr("Restore didn't work: couldn't reach %s. Check the connection and that you are signed in, then try again."));
    ImGui::PushStyleColor(ImGuiCol_Text, theme::accent);
    ImGui::TextWrapped("%s", text.c_str());
    ImGui::PopStyleColor();
    const bool ok = storeButton(tr("OK##store.restore_ok"), ImVec2(width, ui::TouchHit(ImGui::GetFrameHeight())));
    if (storeRestoreScroll_) { // (a sideways phone scrolls the screen: OK comes up whole; where all fits, nothing moves)
        ImGui::SetScrollHereY(1.0f);
        storeRestoreScroll_ = false;
        redrawIn(0.0);
    }
    if (ok) storeRestore_ = RestoreAsk::None;
}

// Air between the trial, the purchase and the member part; a sideways phone has none to spare (its screen scrolls already).
void App::storeGap() const {
    const float s = uiScale_;
    if (safeRect().h < 520.0f * s) ImGui::Spacing();
    else ImGui::Dummy(ImVec2(0.0f, 8.0f * s));
}

// SCULPTFORGE_STORE_OWN: the app's free trial and "Own it".
void App::drawStoreOwnChoices() {
    const store::Snapshot& s = storeSnap_;
    const float w = ImGui::GetContentRegionAvail().x;
    const bool included = storeAppIncluded(); // (nothing to buy)
    const float tall = ui::TouchHit(ImGui::GetFrameHeight()) * 1.25f; // (the two ways to get the app lead)
    const auto pressed = [&](StoreBought what, bool opened) {
        storeAsked_ = opened ? what : StoreBought::None;
        storeRestore_ = RestoreAsk::None;
        storeNextPoll_ = 0.0; // (the last window's end is not this one's)
        if (!opened) status_ = std::string(storeName()) + ": " + tr("the purchase window didn't open; try again in a moment");
    };
    // The free trial (once). Before it starts it says how long, what stops and what owning costs (App Review 3.1.1), so it
    // waits for the store's price.
    if (!included && s.trialSold && s.purchases == store::Query::Ok && !s.priceUnlock.empty() &&
        storeTrial() == store::Trial::None) {
        char label[200];
        std::snprintf(label, sizeof label, tr("Try free for %d days##store.trial"), store::kTrialDays);
        if (storeButton(label, ImVec2(w, tall), StoreLook::Main)) pressed(StoreBought::Trial, storebilling::buyTrial());
        char text[400];
        std::snprintf(text, sizeof text,
                      tr("The whole app for %d days, nothing to pay. After that, sculpting stops until you own it (%s, one "
                         "time). Your files still open, save and export."),
                      store::kTrialDays, unbrokenPrice(s.priceUnlock).c_str());
        storeNote(text);
        storeGap();
    }
    // Own it: one payment, the app for good. Its price is the store's; shown only while the store sells it.
    if (!s.priceUnlock.empty() && !included) {
        char label[200];
        std::snprintf(label, sizeof label, tr("Own it, %s##store.unlock"), unbrokenPrice(s.priceUnlock).c_str()); // (never split over two lines)
        if (storeButton(label, ImVec2(w, tall), StoreLook::Second)) pressed(StoreBought::App, storebilling::buyUnlock());
        storeNote(tr("One payment, no subscription. The app is yours to keep."));
    }
}

// Every end of a purchase window is said on the screen (owner 12-21: paid, and nothing changed). A waiting payment has its own
// line in drawStorePlans; one that worked shows as owned or on trial.
void App::drawStoreOutcome() {
    const store::Snapshot& s = storeSnap_;
    if (storeAppIncluded()) return;
    const char* text = nullptr;
    if (s.unverified && storeRestore_ != RestoreAsk::Unverified)
        text = unverifiedText();
    else if (storeAsked_ == StoreBought::None || s.flow == store::Flow::Idle)
        return;
    else if (storeAsked_ == StoreBought::Trial && storeTrial() != store::Trial::None)
        return;
    else if (s.flow == store::Flow::Open)
        text = tr("Not finished yet: confirm it in the window of %s. Nothing is charged until you do.");
    else if (s.flow == store::Flow::Cancelled)
        text = tr("The purchase wasn't finished in the window of %s: nothing was charged. Press the button again to finish it.");
    else if (s.flow == store::Flow::Error)
        text = tr("%s didn't complete the purchase. Try again, or press Restore purchases if you were charged.");
    else
        text = tr("%s finished, but doesn't list the purchase yet. Wait a minute, then press Restore purchases.");
    if (!text) return;
    ImGui::PushStyleColor(ImGuiCol_Text, theme::accent);
    ImGui::TextWrapped("%s", storeSentence(text).c_str());
    ImGui::PopStyleColor();
}

// SCULPTFORGE_STORE_OWN: what the gate screen says above the choices.
void App::drawStoreOwnGateText(const std::function<void()>& underFirstLine) {
    const store::Trial trial = storeTrial();
    if (membersignin::enabled() && storebilling::ownOffered() && membertoken::ownStatus(signinToken_, signinClock()) == membertoken::Status::Expired) {
        ImGui::TextWrapped("%s", tr("Go online once to unlock SculptForge on this device again."));
        underFirstLine();
    } else if (storeCache_.ended || signinToken_.ended) {
        ImGui::TextWrapped("%s", tr("Your membership has ended."));
        underFirstLine();
        ImGui::TextWrapped("%s", tr("Own the app to keep sculpting. Your files are still here: open, save and export them below."));
    } else if (trial == store::Trial::Over) {
        ImGui::TextWrapped("%s", tr("Your free trial has ended."));
        underFirstLine();
        ImGui::TextWrapped("%s", tr("Own the app to keep sculpting. Your files are still here: open, save and export them below."));
    } else if (trial == store::Trial::ClockWrong) {
        ImGui::TextWrapped("%s", tr("This device's date is earlier than it was. Set today's date to go on with your free trial."));
        underFirstLine();
    } else {
        ImGui::TextWrapped("%s", tr("Sculpt on this device: try the whole app first, or own it with one payment."));
        underFirstLine();
    }
}

// The subscription's terms (App Review: price and period are on the buttons above; here auto-renewal, how to cancel, the
// free trial's end), the store's own subscription page, and the privacy policy and terms of use.
void App::drawStoreTerms() {
    const float w = ImGui::GetContentRegionAvail().x;
    const bool plans = !storebilling::ownOffered(); // (SCULPTFORGE_STORE_OWN sells no subscription: none of its terms)
    if (plans) {
    ImGui::PushTextWrapPos(0.0f);
#ifdef SF_IOS
    ImGui::TextDisabled("%s", tr("SculptForge Membership is an auto-renewing subscription, monthly or yearly at the price on its "
                                 "button. Payment is charged to your Apple Account when you confirm the purchase, or when a free "
                                 "trial ends. It renews automatically unless you cancel at least 24 hours before the end of the "
                                 "current period, and your account is charged for the next period within 24 hours before it ends. "
                                 "Cancelling keeps it on until the end of the period you paid for. Manage or cancel it in "
                                 "Settings > your name > Subscriptions, or with the button below."));
#else
    ImGui::TextDisabled(tr("Billed by %s to your account. It renews until you cancel it in %s (Subscriptions); cancelling keeps "
                           "it on until the end of the period you paid for."),
                        storeName(), storeName());
#endif
    ImGui::PopTextWrapPos();
    }
#ifdef SF_IOS
    if (plans && storeButton(tr("Manage subscription##store.manage_terms"), ImVec2(w, ui::TouchHit(ImGui::GetFrameHeight())))) storebilling::manage();
    const float half = (w - ImGui::GetStyle().ItemSpacing.x) * 0.5f;
    const char* privacy = tr("Privacy Policy##store.privacy");
    const char* terms = tr("Terms of Use##store.terms");
    const float height = std::max(storeButtonHeight(privacy, half), storeButtonHeight(terms, half));
    if (storeButton(privacy, ImVec2(half, height))) dialogs::openUrl(kPrivacyUrl);
    ImGui::SameLine();
    if (storeButton(terms, ImVec2(half, height))) dialogs::openUrl(kAppleTermsUrl);
    if (!storeSnap_.environment.empty() && storeSnap_.environment != "Production")
        ImGui::TextDisabled("%s", storeSnap_.environment.c_str()); // (testers: TestFlight and Xcode are the sandbox: "Sandbox")
#endif
}

// Said in the window itself, big and on top; right after the purchase with an OK button that closes the window.
void App::drawStoreThanks(const char* text) {
    if (storeBoughtScroll_) ImGui::SetScrollY(0.0f); // (a sideways phone or iPad may have scrolled down to the button)
    storeBoughtScroll_ = false;
    const float scale = ImGui::GetCurrentWindow()->FontWindowScale;
    ImGui::SetWindowFontScale(scale * 1.25f);
    ImGui::PushStyleColor(ImGuiCol_Text, theme::accent);
    ImGui::TextWrapped("%s", text);
    ImGui::PopStyleColor();
    ImGui::SetWindowFontScale(scale);
    if (storeBought_ == StoreBought::None) return;
    const ImVec2 size(ImGui::GetContentRegionAvail().x, ui::TouchHit(ImGui::GetFrameHeight()));
    if (storeButton(tr("OK##store.bought_ok"), size, StoreLook::Main)) showStoreMembership_ = false;
}

void App::drawStoreMembershipPrefs() {
    const store::Snapshot& s = storeSnap_;
    const float w = ImGui::GetContentRegionAvail().x;
    const bool viaStore = storebilling::enabled() && store::isMember(storeCache_, storeSnap_, memberClock());
    if (!viaStore && !storeUnlocked() && (signinOwned() || (signinMember() && !storebilling::ownOffered()))) {
        // Signed in with the member code (PanelMemberSignin.cpp): nothing to buy.
        if (!signinMember()) ImGui::TextWrapped("%s", tr("SculptForge is unlocked on this device. Thank you!"));
        drawMemberSignin(false);
        return;
    }
    if (viaStore) {
        ImGui::TextWrapped("%s", tr("Thank you for being a member! You keep SculptForge growing."));
        const bool yearly = store::isYearlyProduct(s.purchases == store::Query::Ok ? s.product : storeCache_.product);
        ImGui::TextDisabled("%s", yearly ? tr("Yearly membership") : tr("Monthly membership"));
        if (s.purchases == store::Query::Ok && !s.renewing)
            ImGui::TextWrapped("%s", tr("Cancelled: your membership stays on until the end of the period you paid for."));
        if (s.purchases != store::Query::Ok)
            ImGui::TextWrapped(tr("%s isn't answering right now; your membership is remembered on this device for two weeks."),
                               storeName());
        if (storeButton(tr("Manage subscription##store.manage"), ImVec2(w, ui::TouchHit(ImGui::GetFrameHeight())))) storebilling::manage();
        ui::HelpText("Manage subscription", nullptr, "Opens your subscriptions in the store: cancel, change the plan or the payment card.",
                     "Help > Membership");
        return;
    }
    if (!storebilling::ownOffered()) {
        ImGui::TextWrapped("%s", tr("A membership funds SculptForge's development: new tools, fixes and the apps on every device."));
        ImGui::Spacing();
    } else if (storeUnlocked()) { // owned
        drawStoreThanks(tr("You own SculptForge. Thank you!"));
        ImGui::Spacing();
    } else if (storeTrial() == store::Trial::Running) {
        if (storeBought_ == StoreBought::Trial) drawStoreThanks(tr("Your free 7-day trial has started."));
        ImGui::TextWrapped(tr("Free trial, days left: %d"), store::trialDaysLeft(storeCache_, storeSnap_, memberClock()));
        ImGui::Spacing();
    }
    if (storebilling::enabled()) drawStorePlans(false);
    if (storebilling::enabled() && storebilling::ownOffered()) storeGap();
    if (membersignin::enabled()) drawMemberSignin(false);
    // Our diagnosis builds, in the sandbox: what the App Store answered, to screenshot or copy.
    if (storebilling::factsShown() && !s.facts.empty() && !s.environment.empty() && s.environment != "Production") {
        ImGui::Spacing();
        storeNote(s.facts.c_str());
        if (storeButton(tr("Copy##store.copy_facts"), ImVec2(w, ui::TouchHit(ImGui::GetFrameHeight())))) ImGui::SetClipboardText(s.facts.c_str());
    }
}

void App::drawStoreMembership() {
    if (!membershipBuild()) return;
    if (storeGateBlocking()) {
        drawStoreGate();
        return;
    }
    if (!showStoreMembership_) {
        storeBought_ = StoreBought::None; // (said, or bought on the first screen, which closed by itself)
        if (storeSnap_.flow != store::Flow::Open) storeAsked_ = StoreBought::None; // (the store's window is still open: said again next time)
        return;
    }
    const CanvasRect safe = safeRect(); // (inside the safe area, and on a finger layout wider and with bigger text: FirstLoad.h)
    const float boost = firstLoadTextBoost(touchLayout(), uiScale_);
    const float w = firstLoadNoteWidth(touchLayout(), 440.0f * boost, uiScale_, safe.w, std::min(safe.w, safe.h), 8.0f * uiScale_);
    const CanvasRect room = signinRoom(safe); // (above the on-screen keyboard while the code box is typed in)
    ImGui::SetNextWindowSize(ImVec2(w, 0), ImGuiCond_Always);
    ImGui::SetNextWindowSizeConstraints(ImVec2(0, 0), ImVec2(FLT_MAX, std::max(room.h - 16.0f * uiScale_, 100.0f)));
    ImGui::SetNextWindowPos(ImVec2(room.x + room.w * 0.5f, room.y + room.h * 0.5f),
                            signinKeyboardTop_ > 0.0f ? ImGuiCond_Always : ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
    if (ImGui::Begin(storebilling::ownOffered() ? tr("Purchase and restore##store.window") : tr("Membership##store.window"), &showStoreMembership_,
                     ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings)) {
        keepWindowInView(safe);
        if (boost != 1.0f) ImGui::SetWindowFontScale(boost);
        drawStoreMembershipPrefs();
        if (ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) && ImGui::IsKeyPressed(ImGuiKey_Escape, false))
            showStoreMembership_ = false; // (Esc closes it, like the other small windows)
        storeScreenSettle(false);
    }
    ImGui::End();
}

// The gate screen: a modal in front of everything while the gate is closed (and while the first answer is awaited at
// start), so no other window, menu or tray takes a click; the sculpt stays visible around it, and the app's own input
// handling gets nothing (storeGateEvent). The file buttons use the system's file dialogs, which a modal doesn't block.
void App::drawStoreGate() {
    if (gatePopupShowing()) return; // (the Welcome back card or the Save name sheet is in front)
    const bool own = storebilling::ownOffered();
    const char* id = own ? "SculptForge###store.gate" : tr("Membership##store.gate");
    if (!ImGui::IsPopupOpen(id)) ImGui::OpenPopup(id); // (again if something closed every pop-up)
    const float s = uiScale_;
    const CanvasRect safe = safeRect(); // (inside the safe area; a finger layout: wider and bigger text, FirstLoad.h)
    const bool cramped = safe.h < 520.0f * s; // (a sideways phone: no room for bigger text)
    const float boost = cramped ? 1.0f : firstLoadTextBoost(touchLayout(), s);
    const float width = firstLoadNoteWidth(touchLayout(), 480.0f * boost, s, safe.w, std::min(safe.w, safe.h), 8.0f * s);
    const CanvasRect room = signinRoom(safe); // (above the on-screen keyboard while the code box is typed in)
    ImGui::SetNextWindowSize(ImVec2(width, 0), ImGuiCond_Always);
    ImGui::SetNextWindowSizeConstraints(ImVec2(0, 0), ImVec2(FLT_MAX, std::max(room.h - 16.0f * s, 100.0f)));
    ImGui::SetNextWindowPos(ImVec2(room.x + room.w * 0.5f, room.y + room.h * 0.5f), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    const ImGuiWindowFlags flags = ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings;
    if (!ImGui::BeginPopupModal(id, nullptr, flags)) return;
    storeScreenFrame_ = ImGui::GetFrameCount();
    const StoreScope scope;
    if (boost != 1.0f) ImGui::SetWindowFontScale(boost);
    const float w = ImGui::GetContentRegionAvail().x;
    if (!storeGateLocked_) { // (the first answer at start, a few seconds at most)
        if (storebilling::enabled() && own)
            ImGui::TextWrapped(tr("Checking your purchases with %s..."), storeName());
        else if (storebilling::enabled())
            ImGui::TextWrapped(tr("Checking your membership with %s..."), storeName());
        else
            ImGui::TextWrapped("%s", tr("Checking your membership..."));
        storeScreenSettle(true);
        ImGui::EndPopup();
        return;
    }
    const store::Snapshot& snap = storeSnap_;
    const int days = std::max(store::trialDays(snap.trialMonthly), store::trialDays(snap.trialYearly));
    // Right under the first line, not at the foot: on a small phone held sideways the foot is below the fold (artist-qa 12-13).
    const auto recoverButton = [&] {
        if (recoveryLater_ && storeButton(tr("Your last autosave##store.recover"), ImVec2(w, ui::TouchHit(ImGui::GetFrameHeight()))))
            recoveryLater_ = false, offerRestore_ = true; // (the Welcome back card again)
    };
    if (own && storebilling::enabled()) {
        drawStoreOwnGateText(recoverButton);
    } else if (storeCache_.ended || (signinToken_.ended && !storebilling::enabled())) {
        ImGui::TextWrapped("%s", tr("Your membership has ended."));
        recoverButton();
        if (storebilling::enabled())
            ImGui::TextWrapped("%s", tr("Subscribe again to keep sculpting. Your files are still here: open, save and export them "
                                        "below."));
        else
            ImGui::TextWrapped("%s", tr("Renew it to keep sculpting, then connect once. Your files are still here: open, save and "
                                        "export them below."));
    } else if (!storebilling::enabled()) {
        ImGui::TextWrapped("%s", tr("SculptForge on this device is for members. Sign in with the member code from your welcome "
                                    "mail."));
        recoverButton();
    } else {
        ImGui::TextWrapped("%s", tr("SculptForge on this device is for members."));
        recoverButton();
        if (days > 0)
#ifdef SF_IOS
            ImGui::TextWrapped(tr("Try it free for %d days. After the trial the plan you pick renews at the price on its button. "
                                  "Cancel any time in Settings > your name > Subscriptions, at least 24 hours before the trial "
                                  "ends, and you pay nothing."),
                               days);
#else
            ImGui::TextWrapped(tr("Try it free for %d days. After the trial the plan you pick renews at the price on its button. "
                                  "Cancel any time in %s > Subscriptions before the trial ends and you pay nothing."),
                               days, storeName());
#endif
    }
    ImGui::Spacing();
    if (storebilling::enabled()) drawStorePlans(true);
    if (membersignin::enabled()) {
        if (storebilling::enabled()) {
            if (own) storeGap();
            ImGui::Separator();
            if (own) storeGap();
        }
        drawMemberSignin(true);
    }
    ImGui::Spacing();
    ImGui::Separator();
    ImGui::TextDisabled("%s", tr("Your files"));
    const float half = (w - ImGui::GetStyle().ItemSpacing.x) * 0.5f;
    const auto fileButton = [&](const char* label, const char* action, bool enabled, float height) {
        ImGui::BeginDisabled(!enabled);
        if (storeButton(label, ImVec2(half, height))) // (wrapped in full where it doesn't fit on one line)
            if (const Action* a = actions_.find(action); a && a->run) {
                gateAsking_ = true; // (a save it asks a name for stays in front of this screen)
                a->run();
                gateAsking_ = false;
            }
        ImGui::EndDisabled();
    };
    // Open replaces the scene: with unsaved changes it waits for Save As (the usual "save first?" question can't show here).
    const bool dirty = doc_.dirty();
    const auto pairHeight = [&](const char* left, const char* right) { return std::max(storeButtonHeight(left, half), storeButtonHeight(right, half)); };
    const char* open = tr("Open...##store.open");
    const char* saveAs = tr("Save As...##store.save_as");
    float height = pairHeight(open, saveAs);
    fileButton(open, "file.open", !dirty, height);
    ImGui::SameLine();
    fileButton(saveAs, "file.save_as", true, height);
    const char* obj = tr("Export OBJ...##store.export_obj");
    const char* glb = tr("Export GLB...##store.export_glb");
    height = pairHeight(obj, glb);
    fileButton(obj, "file.export_obj", true, height);
    ImGui::SameLine();
    fileButton(glb, "file.export_glb", true, height);
    if (dirty) storeNote(tr("Save your changes (Save As) before opening another file."));
    storeScreenSettle(true);
    ImGui::EndPopup();
}

} // namespace sf
