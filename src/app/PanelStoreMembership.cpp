// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The membership a store build sells through the store (the Play build: app/StoreBilling.h; core/StoreMembership.h decides).
// Help > Membership, the top bar's heart and Preferences > Membership open it. It names only the store's own prices and
// pages: never the website's membership, a price of ours or a way to pay outside the store (Support.h kSiteMembershipShown).
// Every other build has none of it: storebilling::enabled() is false and each function here returns at once.
#include "app/App.h"
#include "app/I18n.h"
#include "app/StoreBilling.h"
#include "app/Theme.h"
#include "app/Ui.h"

#include <imgui.h>

#include <algorithm>
#include <cstdio>
#include <ctime>
#include <string>

namespace sf {

namespace {

const char* storeName() {
#ifdef __ANDROID__
    return "Google Play";
#else
    return "the store"; // (the desktop stand-in: tests and screenshots)
#endif
}

// "2027-03-01": the cut-over date as the build has it (UTC).
std::string isoDate(int64_t unixSeconds) {
    const std::time_t t = std::time_t(unixSeconds);
    std::tm tm{};
#ifdef _WIN32
    gmtime_s(&tm, &t);
#else
    gmtime_r(&t, &tm);
#endif
    char buf[16];
    std::strftime(buf, sizeof buf, "%Y-%m-%d", &tm);
    return buf;
}

} // namespace

bool App::storeMember() const {
    return storebilling::enabled() && store::isMember(storeCache_, storeSnap_, memberClock());
}

void App::storeForeground() {
    if (!storebilling::enabled() || !storeStarted_) return;
    storebilling::refresh();
    storeNextRefresh_ = memberClock() + store::kRefreshSeconds;
}

void App::tickStoreMembership() {
    if (!storebilling::enabled()) return;
    const int64_t now = memberClock();
    if (!storeStarted_) {
        storeStarted_ = true;
        storebilling::start(); // (connects and asks for the products and the purchases)
        storeNextRefresh_ = now + store::kRefreshSeconds;
    } else if (now >= storeNextRefresh_) {
        storebilling::refresh();
        storeNextRefresh_ = now + store::kRefreshSeconds;
    }
    const double t = ImGui::GetTime();
    if (t >= storeNextPoll_) { // (twice a second: a small string from the Java side)
        storeNextPoll_ = t + 0.5;
        store::Snapshot s;
        if (store::parseSnapshot(storebilling::state(), s).empty()) {
            const bool wasMember = storeMember();
            storeSnap_ = std::move(s);
            if (store::observe(storeCache_, storeSnap_, now)) saveProjectPrefs();
            if (!wasMember && storeMember() && storeSnap_.flow == store::Flow::Done) status_ = tr("Thank you for becoming a member!");
        }
    }
    // The cut-over notice: once a run, from 30 days before the date, until this is a member.
    if (!storeNoticeDone_ && !supportCardTestMode() &&
        store::cutoverNoticeDue(storebilling::cutoverAt(), storeMember(), storeCache_, now)) {
        storeNoticeDone_ = true;
        showStoreMembership_ = true;
    }
}

bool App::storeSculptLocked() {
    if (!storebilling::enabled()) return false;
    const int64_t now = memberClock();
    if (store::access(storebilling::cutoverAt(), storeMember(), storeCache_, now) != store::Access::Locked) return false;
    showStoreMembership_ = true;
    status_ = tr("Sculpting needs a membership now: Help > Membership. Your files still open, show and export.");
    return true;
}

// The plans, the restore button and the store's page: the window's body and Preferences > Membership.
void App::drawStoreMembershipPrefs() {
    const store::Snapshot& s = storeSnap_;
    const int64_t now = memberClock();
    const int64_t cutover = storebilling::cutoverAt();
    const float w = ImGui::GetContentRegionAvail().x;
    if (storeMember()) {
        ImGui::TextWrapped("%s", tr("Thank you for being a member! You keep SculptForge growing."));
        const bool yearly = (s.purchases == store::Query::Ok ? s.product : storeCache_.product) == store::kProductYearly;
        ImGui::TextDisabled("%s", yearly ? tr("Yearly membership") : tr("Monthly membership"));
        if (s.purchases == store::Query::Ok && !s.renewing)
            ImGui::TextWrapped("%s", tr("Cancelled: your membership stays on until the end of the period you paid for."));
        if (s.purchases != store::Query::Ok)
            ImGui::TextWrapped(tr("%s isn't answering right now; your membership is remembered on this device for a week."),
                               storeName());
        if (ImGui::Button(tr("Manage subscription##store.manage"), ImVec2(w, 0))) storebilling::manage();
        ui::HelpText("Manage subscription", nullptr, "Opens your subscriptions in the store: cancel, change the plan or the payment card.",
                     "Help > Membership");
        return;
    }
    ImGui::TextWrapped("%s", tr("A membership funds SculptForge's development: new tools, fixes and the apps on every device."));
    if (cutover >= 0 && store::cutoverNoticeDue(cutover, false, storeCache_, now)) {
        ImGui::Spacing();
        ImGui::PushStyleColor(ImGuiCol_Text, theme::accent);
        if (store::access(cutover, false, storeCache_, now) == store::Access::Locked)
            ImGui::TextWrapped("%s", tr("Sculpting in this app needs a membership now. Opening, viewing, saving and exporting "
                                        "your files stays free."));
        else
            ImGui::TextWrapped(tr("From %s, sculpting in this app needs a membership. Opening, viewing, saving and exporting "
                                  "your files stays free."),
                               isoDate(cutover).c_str());
        ImGui::PopStyleColor();
    }
    ImGui::Spacing();
    if (s.keyMissing || s.billing == store::Billing::Unavailable) {
        ImGui::TextWrapped(tr("%s's billing isn't available on this device right now."), storeName());
        if (!s.error.empty()) ImGui::TextDisabled("%s", s.error.c_str());
    } else if (s.pending) {
        ImGui::TextWrapped(tr("Your payment is waiting to be completed in %s."), storeName());
    } else if (s.priceMonthly.empty() && s.priceYearly.empty()) {
        ImGui::TextDisabled(tr("Asking %s for the prices..."), storeName());
    } else {
        const bool busy = s.flow == store::Flow::Open;
        ImGui::BeginDisabled(busy);
        for (const bool yearly : {false, true}) {
            const std::string& price = yearly ? s.priceYearly : s.priceMonthly;
            if (price.empty()) continue;
            char label[160];
            std::snprintf(label, sizeof label, yearly ? tr("Yearly: %s a year##store.yearly") : tr("Monthly: %s a month##store.monthly"),
                          price.c_str());
            if (ImGui::Button(label, ImVec2(w, 0)) && !storebilling::buy(yearly))
                status_ = std::string(storeName()) + ": " + tr("the purchase window didn't open; try again in a moment");
            if (const int days = store::trialDays(yearly ? s.trialYearly : s.trialMonthly); days > 0)
                ImGui::TextDisabled(tr("Free for the first %d days, then the price above."), days);
        }
        ImGui::EndDisabled();
        if (s.flow == store::Flow::Error && !s.error.empty()) ImGui::TextDisabled("%s", s.error.c_str());
    }
    ImGui::Spacing();
    if (ImGui::Button(tr("Restore purchases##store.restore"), ImVec2(w, 0))) {
        storebilling::refresh();
        status_ = std::string(storeName()) + ": " + tr("asking for your purchases again");
    }
    ui::HelpText("Restore purchases", nullptr,
                 "Already a member on this store account (another device, a reinstall)? This asks the store again.",
                 "Help > Membership");
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextDisabled(tr("Billed by %s to your account. It renews until you cancel it in %s; cancelling keeps it on until the "
                           "end of the period you paid for."),
                        storeName(), storeName());
    ImGui::PopTextWrapPos();
}

void App::drawStoreMembership() {
    if (!storebilling::enabled() || !showStoreMembership_) return;
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowSize(ImVec2(std::min(440.0f * uiScale_, vp->WorkSize.x - 16.0f * uiScale_), 0), ImGuiCond_Always);
    ImGui::SetNextWindowPos(vp->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
    if (ImGui::Begin(tr("Membership##store.window"), &showStoreMembership_,
                     ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings))
        drawStoreMembershipPrefs();
    ImGui::End();
}

} // namespace sf
