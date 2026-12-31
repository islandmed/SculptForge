// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Supporting SculptForge (memberships on the website; the app stays free and behaves the same for everyone). The
// app only ever opens the fixed links below in the browser (the membership page, its Stripe checkout pages and the
// community Discord invite, the shop and the launch appeal's share links): no payment code, no tracking, no licence checks. "I'm already a member" uses the member
// builds' GitHub sign-in (core/MemberBuilds.h), nothing of its own. Pure helpers, unit tested: the supporters list
// compiled in from docs/supporters.txt and the Founding Members from website/founding.json (plain text in Help >
// About), and when the membership cards and the launch appeal may show.
#pragma once

#include "core/Json.h"
#include "core/MemberKey.h"
#include "core/UpdateCheck.h"

#include <algorithm>
#include <cstdio>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace sf {

inline constexpr const char* kSupportUrl = "https://sculptforge.app/support.html";
// The official community Discord (a permanent invite; the same link as on the website and in the README).
// The membership page as an in-app ask opens it: ?utm_source=app&utm_medium=in-app&utm_campaign=<source> (lowercase letters,
// digits and dashes only; one source per entry point) so the funnel shows which ask a visit came from. Just the URL the
// browser opens: no request, no counter.
inline std::string supportPageUrl(std::string_view source) {
    return std::string(kSupportUrl) + "?utm_source=app&utm_medium=in-app&utm_campaign=" + std::string(source);
}
inline constexpr const char* kDiscordUrl = "https://discord.gg/gWrYkEmQhH";
// The community places the Welcome dialog's icon row opens (in this order, like the strip in assets/branding/social); the same
// accounts as the website's footer. Opened on a click only; the app makes no request to any of them.
struct SocialLink { const char* name; const char* url; };
inline constexpr SocialLink kSocialLinks[] = {
    {"Discord", kDiscordUrl},
    {"GitHub", "https://github.com/islandmed/SculptForge"},
    {"X", "https://x.com/SculptForgeApp?utm_source=app&utm_medium=welcome"},
    {"Bluesky", "https://bsky.app/profile/sculptforge.bsky.social?utm_source=app&utm_medium=welcome"},
    {"Instagram", "https://www.instagram.com/sculptforge.app?utm_source=app&utm_medium=welcome"},
    {"Facebook", "https://www.facebook.com/profile.php?id=61596196961617&utm_source=app&utm_medium=welcome"},
};
inline constexpr int kSocialCount = int(sizeof(kSocialLinks) / sizeof(kSocialLinks[0]));

// Two memberships: Member ($5 / month or $48 / year) and Studio (a personalized quote for the whole studio, any number
// of artists, owner 11-16; no Founding Studio price either: studios reach out). The same Stripe checkout links as website/support.html
// and studios.html (tests/test_support.cpp checks they match). An empty yearly link hides the yearly choice in the
// app and on the site. The card's Studio button opens the studio page (its own build is set up by email first).
// Each checkout link carries ?client_reference_id=app-card (kSupportSourceTag: lowercase letters, digits and dashes
// only, no personal data) so a membership started in the app is attributed to it; the site tags its links at runtime
// the same way (website/motion.js), so the tests compare the links without the query.
inline constexpr const char* kSupportSourceTag = "app-card";
inline constexpr const char* kSupportUrlMember = "https://buy.stripe.com/aFacN5h1t6L8cP14ad4F201?client_reference_id=app-card";   // $5 / month
inline constexpr const char* kSupportUrlMemberYearly = "https://buy.stripe.com/aFa5kD4eHfhE2an6il4F206?client_reference_id=app-card"; // $48 / year
inline constexpr const char* kStudioPageUrl = "https://sculptforge.app/studios.html#membership";
// The membership terms (refunds, cancelling): the page website/support.html and studios.html link to.
inline constexpr const char* kTermsUrl = "https://sculptforge.app/terms.html";
// The App Store membership's paywall (PanelStoreMembership.cpp: App Review wants both on it): our privacy policy and Apple's
// standard licensed-application terms (the Terms of Use of an auto-renewing subscription; none of ours differ from them).
inline constexpr const char* kPrivacyUrl = "https://sculptforge.app/privacy.html";
inline constexpr const char* kAppleTermsUrl = "https://www.apple.com/legal/internet-services/itunes/dev/stdeula/";
// The iPad build (SF_IOS) sells only through the App Store's in-app purchase (StoreKit, app/StoreBilling.h; docs/ipad.md) and
// has no other purchase path (App Store guideline 3.1.1; input 11-17): CMake builds it with
// SCULPTFORGE_EXTERNAL_PAYMENT_LINKS off (below), so no membership card, appeal or member card, no "Support SculptForge" or
// "Become a member" button, and no link to the membership page or a checkout (NativeDialog's openUrl refuses them, the
// embedded guide's links included). Members join on the website; their perks come with their account.

// External payment links (CMake SCULPTFORGE_EXTERNAL_PAYMENT_LINKS, a compile definition; ON for the desktop builds and our
// own sideloaded APK). OFF is for a build that must not send people to pay outside it (a Play or App Store build, which has
// to use the store's billing: proposals/store-membership.md): no membership ask of any kind shows (App::pleaBlocked), and
// supportLinkAllowed refuses every checkout, membership-page and shop link, wherever it is asked for (the Help menu, What's
// New, the cards, the appeal). Everything else stays: the terms, Discord, the share row.
// (No default: every target that compiles this header gets it from CMake, so a store build can never link an inline
// supportLinkAllowed compiled with the links on.)
#ifndef SF_EXTERNAL_PAYMENT_LINKS
#error "SF_EXTERNAL_PAYMENT_LINKS must come from CMake (SCULPTFORGE_EXTERNAL_PAYMENT_LINKS)"
#endif
inline constexpr bool kExternalPaymentLinks = SF_EXTERNAL_PAYMENT_LINKS != 0;
// The website's membership is never shown or named in such a build (the Help menu's Support SculptForge, Preferences >
// Support, the quick tour's last slide, What's New's line, the About and update-banner buttons, the top bar's heart): a store
// build sells the membership through the store only (PanelStoreMembership.cpp). tests/store_build checks the call sites.
inline constexpr bool kSiteMembershipShown = kExternalPaymentLinks;
// A link that leads to buying a membership: the membership and studio pages, a checkout, the old donate page.
inline bool membershipPurchaseLink(std::string_view url) {
    for (const char* part : {"sculptforge.app/support", "sculptforge.app/studios", "sculptforge.app/donate", "buy.stripe.com",
                             "checkout.stripe.com"})
        if (url.find(part) != std::string_view::npos) return true;
    return false;
}
// No membership ask of any kind (App::pleaBlocked): a member (verified, or signed in for member builds), a Studio build, or a
// build without external payment links.
inline bool pleaBlockedFor(bool supporter, bool memberSignedIn, bool studio) {
    return !kExternalPaymentLinks || supporter || memberSignedIn || studio;
}

// --- The launch appeal's links (PanelLaunchAppeal.cpp) ---
// Its copy variant's tag (a, b or c): the membership page's utm_campaign, which the site carries into the checkout as
// client_reference_id (website/motion.js), and the shop's utm_campaign. Lowercase letters, digits and dashes only.
inline constexpr const char* kLaunchAppealTags[] = {"app-launch-a", "app-launch-b", "app-launch-c"};
inline constexpr int kLaunchAppealVariants = int(sizeof(kLaunchAppealTags) / sizeof(kLaunchAppealTags[0]));
// The shop (Fourthwall), tagged like the membership page.
inline constexpr const char* kShopUrl = "https://sculptforge-shop.fourthwall.com/";
inline std::string shopUrl(std::string_view tag) {
    return std::string(kShopUrl) + "?utm_source=app&utm_medium=in-app&utm_campaign=" + std::string(tag);
}
// The share row: the home page tagged app-share (copied to the clipboard on a click, nothing else) and the X and Bluesky
// compose pages with one fixed English text (not translated, so each link is one exact string; the labels are translated).
// The browser opens them: no SDK, no request from the app. tests/test_support.cpp checks the percent-encoding.
inline constexpr const char* kShareLinkUrl = "https://sculptforge.app/?utm_source=app-share";
inline constexpr const char* kShareText = "SculptForge: free, open-source 3D sculpting for Windows, macOS and Linux.";
inline constexpr const char* kShareXUrl =
    "https://x.com/intent/tweet?text=SculptForge%3A%20free%2C%20open-source%203D%20sculpting%20for%20Windows%2C%20macOS%20and%20"
    "Linux.&url=https%3A%2F%2Fsculptforge.app%2F%3Futm_source%3Dapp-share";
inline constexpr const char* kShareBlueskyUrl =
    "https://bsky.app/intent/compose?text=SculptForge%3A%20free%2C%20open-source%203D%20sculpting%20for%20Windows%2C%20macOS%20"
    "and%20Linux.%20https%3A%2F%2Fsculptforge.app%2F%3Futm_source%3Dapp-share";

// The fixed links the membership cards and the appeal may open (App::openSupportLink refuses anything else). Exact strings
// only, built from fixed tags: no prefix or pattern matching.
inline bool supportLinkAllowed(std::string_view url) {
    for (const char* u : {kTermsUrl, kShareXUrl, kShareBlueskyUrl})
        if (url == u) return true;
    if (!kExternalPaymentLinks) return false; // (no checkout, membership page or shop)
    for (const char* u : {kSupportUrlMember, kSupportUrlMemberYearly, kStudioPageUrl})
        if (u[0] != '\0' && url == u) return true;
    if (url == supportPageUrl(kSupportSourceTag)) return true; // the card's button: the membership page, tagged
    for (const char* tag : kLaunchAppealTags)
        if (url == supportPageUrl(tag) || url == shopUrl(tag)) return true; // the appeal's two buttons
    return false;
}
// The promise next to members' early builds. Worded the same in the app, on the membership page and in the guide
// (tests/test_support.cpp checks the membership page).
inline constexpr const char* kFreeReleaseNote =
    "Every desktop release stays free for everyone; bug-fix and security releases go out to everyone the same day.";

inline constexpr size_t kSupporterNameMax = 40;   // characters (code points) per name; longer ones are cut
inline constexpr size_t kSupportersMax = 2000;    // names kept

// One line of docs/supporters.txt as it may be shown: valid UTF-8 only (invalid bytes dropped), no control or
// invisible formatting characters (C0, DEL, C1, zero-width, bidi overrides and isolates, BOM), spaces trimmed,
// at most kSupporterNameMax characters.
inline std::string sanitizeSupporterName(std::string_view line) {
    std::string out;
    size_t chars = 0;
    for (size_t i = 0; i < line.size() && chars < kSupporterNameMax;) {
        const auto b = static_cast<unsigned char>(line[i]);
        uint32_t cp = 0;
        size_t len = 0;
        if (b < 0x80) cp = b, len = 1;
        else if ((b & 0xE0) == 0xC0) cp = b & 0x1F, len = 2;
        else if ((b & 0xF0) == 0xE0) cp = b & 0x0F, len = 3;
        else if ((b & 0xF8) == 0xF0) cp = b & 0x07, len = 4;
        bool ok = len > 0 && i + len <= line.size();
        for (size_t k = 1; ok && k < len; ++k) {
            const auto c = static_cast<unsigned char>(line[i + k]);
            ok = (c & 0xC0) == 0x80;
            cp = (cp << 6) | (c & 0x3F);
        }
        // overlong forms, surrogates and values past U+10FFFF are invalid too
        static constexpr uint32_t kMinForLength[5] = {0, 0, 0x80, 0x800, 0x10000};
        ok = ok && cp >= kMinForLength[len] && cp <= 0x10FFFF && !(cp >= 0xD800 && cp <= 0xDFFF);
        if (!ok) {
            ++i; // drop one byte and resynchronise
            continue;
        }
        const bool hidden = cp < 0x20 || (cp >= 0x7F && cp <= 0x9F) || (cp >= 0x200B && cp <= 0x200F) ||
                            (cp >= 0x2028 && cp <= 0x202E) || (cp >= 0x2060 && cp <= 0x2069) || cp == 0xFEFF;
        if (!hidden) {
            out.append(line.substr(i, len));
            ++chars;
        }
        i += len;
    }
    const size_t first = out.find_first_not_of(' ');
    if (first == std::string::npos) return {};
    return out.substr(first, out.find_last_not_of(' ') - first + 1);
}

// docs/supporters.txt: one name per line; empty lines and lines starting with '#' are skipped. At most
// kSupportersMax names, each sanitised (sanitizeSupporterName); names that sanitise to nothing are skipped.
inline std::vector<std::string> parseSupporters(std::string_view text) {
    std::vector<std::string> names;
    size_t start = 0;
    while (start < text.size() && names.size() < kSupportersMax) {
        size_t end = text.find('\n', start);
        if (end == std::string_view::npos) end = text.size();
        const std::string_view line = text.substr(start, end - start);
        start = end + 1;
        const size_t first = line.find_first_not_of(" \t\r");
        if (first == std::string_view::npos || line[first] == '#') continue;
        std::string name = sanitizeSupporterName(line);
        if (!name.empty()) names.push_back(std::move(name));
    }
    return names;
}

// --- Founding Members (website/founding.json, compiled in; the coordinator updates it by hand) ---
// Founding Members are our first 100 yearly members (owner 12-08; the first 25 joined before that), for good: a badge (the Discord role), their name in the credits (Help >
// About) and on the website's members page, and their price locked for as long as they stay. The card and the
// website stop offering it once `taken` reaches `limit`.
struct FoundingMembers {
    int limit = 100;
    int taken = 0;
    std::vector<std::string> names; // sanitised (sanitizeSupporterName); some Founding Members choose not to be listed
    bool open() const { return taken < limit; }
    int left() const { return std::max(0, limit - taken); }
};

// --- The membership card at good moments (PanelSupportCard.cpp) ---
// (Off while the launch appeal is on, kLaunchAppeal below: the rules here are for switching back.)
// A small card along the bottom of the canvas, never a modal, at most once a week, until someone becomes a member.
// It waits for the moment: ~20 minutes of active sculpting in this session (stroke time, not idle time), a Save
// Render, the first start after an update, the monthly challenge's results (website/latest.json's `challenge`), or a
// milestone (the 10th start, 10 hours of sculpting, the 100th save: counted on this computer only, never sent).
// Never mid-stroke or while a background job runs, never in tests, renders, demos or CI, never for a member signed in
// for member builds (or verified once). Its buttons: Become a member, Not now (a week; after the 3rd a month; after
// the 6th only the first start after an update) and I'm already a member, which signs in with GitHub (Preferences >
// Updates > Member builds' sign-in): access to the member repository hides it for good and turns member builds on;
// no sign-in (cancelled, declined, no access) hides it, and the launch appeal, for 3 days.
// The full card at launch (the memberships side by side) shows on the first start only and from Help > Support.
inline constexpr double kMemberCardSculptSeconds = 20.0 * 60.0; // active stroke time in this session
inline constexpr double kSculptTimeMaxStep = 0.25; // one frame's share at most (a stall or a clock jump adds little)
inline constexpr int64_t kMemberCardIntervalSeconds = 7 * 24 * 3600; // at most once a week (and "Not now")
inline constexpr int64_t kMemberCardNoSignInSeconds = 3 * 24 * 3600; // "I'm already a member" without a sign-in (owner 11-29: a few days; was 30)
inline constexpr int64_t kMemberCardMonthlySeconds = 30 * 24 * 3600; // after the 3rd "Not now"
// The longest snooze any choice makes (the monthly one): a stored value further off than this is damaged.
inline constexpr int64_t kMemberCardMaxSnoozeSeconds = kMemberCardMonthlySeconds;
inline constexpr int kMemberCardMonthlyAfter = 3;  // "Not now"s before the card is monthly
inline constexpr int kMemberCardUpdatesOnlyAfter = 6; // "Not now"s before it only comes with an update
// The milestones (once each): the 10th start, 10 hours of sculpting (stroke time, every session), the 100th save.
inline constexpr int kMilestoneStarts = 10;
inline constexpr double kMilestoneSculptSeconds = 10.0 * 3600.0;
inline constexpr int kMilestoneSaves = 100;

// Adds one frame's `dt` seconds spent in a stroke to the sculpting time.
inline double addSculptTime(double total, double dt) {
    if (!(total >= 0.0) || total > 1e9) total = 0.0; // (a damaged value)
    if (!(dt > 0.0)) return total;
    return total + std::min(dt, kSculptTimeMaxStep);
}

struct SupportCardPrefs {
    bool supporter = false;      // a member: never again (a verified sign-in; or "I'm already a member" before 0.11.1)
    int64_t shownAt = 0;         // seconds since 1970 when a membership card last showed (0: never)
    int64_t hiddenUntil = 0;     // "Not now" or a sign-in that didn't happen: nothing before this (0: none)
    std::string challengeSeen;   // the last monthly challenge result the card knew of (latest.json's challenge.id)
    int notNow = 0;              // "Not now"s so far (the backoff)
    int shownCount = 0;          // small cards shown (which honest line comes next)
    // The milestones' counts, on this computer only (project.json; nothing is ever sent).
    int starts = 0;              // interactive starts
    double sculptSeconds = 0.0;  // stroke time, every session
    int saves = 0;               // project saves
    unsigned milestonesShown = 0; // bits: 1 starts, 2 sculpting hours, 4 saves
    std::string appealVersion;   // the app version the appeal card last showed in (once per version)
    int64_t appealHiddenUntil = 0; // "I'm already a member" without a sign-in: no launch appeal before this (0: none)
    int appealHero = -1;         // the launch appeal's picture last shown (nextAppealHero; -1: none yet)
    bool updateOwed = false;     // the appeal took the update card's place: that small card shows at the next start
    SupportFeed feed;            // the last update check's "support" block (the card's honest line)
    std::string memberKey;       // the pasted member key's text ("member_key"; kept as it is, re-verified at each start)
    std::string memberKeyCode;   // its member code once verified this run ("": no genuine key). Never saved, never sent.
};

// --- The offline member key (core/MemberKey.h): a member without a GitHub sign-in pastes the key from the welcome mail ---
// A genuine key makes this computer a member's for good (App::pleaBlocked), checked again at every start, so a stored key
// edited to anything else counts as no key. "" when `text` is a genuine key (stored in its canonical form), else why not;
// a refused key changes nothing.
// (`publicKey` null: the compiled-in key; UI tests and unit tests pass a throwaway one.)
inline std::string verifyMemberKey(std::string_view text, int today, const uint8_t* publicKey, memberkey::MemberKey& k) {
    return publicKey ? memberkey::verify(text, today, publicKey, k) : memberkey::verify(text, today, k);
}
inline std::string acceptMemberKey(SupportCardPrefs& p, std::string_view text, int today, const uint8_t* publicKey = nullptr) {
    memberkey::MemberKey k;
    if (std::string err = verifyMemberKey(text, today, publicKey, k); !err.empty()) return err;
    std::vector<uint8_t> bytes;
    memberkey::decodeText(text, bytes);
    p.memberKey = memberkey::encodeText(bytes);
    p.memberKeyCode = k.code;
    return "";
}
// The stored key at start: counts only when it still verifies. The text is kept either way (a computer whose date is
// wrong today keeps a genuine key for when it is right), up to the parser's limit.
inline void restoreMemberKey(SupportCardPrefs& p, std::string_view stored, int today, const uint8_t* publicKey = nullptr) {
    p.memberKey = stored.size() <= memberkey::kMemberKeyMaxText ? std::string(stored) : std::string();
    memberkey::MemberKey k;
    p.memberKeyCode = verifyMemberKey(p.memberKey, today, publicKey, k).empty() ? k.code : std::string();
}
// A member on this computer: a verified sign-in (supporter) or a genuine member key.
inline bool memberByPrefs(const SupportCardPrefs& p) { return p.supporter || !p.memberKeyCode.empty(); }

// The appeal card: one short note at startup, once per app version, from the second start on. Never for a member or a
// Studio build, with update checks off (a package manager's build, the policy, SF_NO_UPDATE_CHECK, an app-store build) or
// in tests and renders. After an update What's New's footer line (kWhatsNewMemberNote) takes its place for that version. Its version is recorded as it shows, so "Not now", the button or a crash all end it for that version.
inline constexpr int kAppealFromStart = 2;
inline bool appealDue(const SupportCardPrefs& p, std::string_view version, bool signedInMember, bool studio,
                      bool updateCheckOff, bool testMode) {
    if (testMode || studio || signedInMember || p.supporter || updateCheckOff || version.empty()) return false;
    return p.starts >= kAppealFromStart && p.appealVersion != version;
}

// --- The launch appeal (PanelLaunchAppeal.cpp) ---
// A large panel at every start for anyone who isn't a member: why SculptForge needs members, the price, Become a member,
// Visit the shop and Maybe later, and under them a share row. Once per launch, after the first-run boxes (welcome, What's
// New, the tour, the tier card), never mid-stroke or during a job. One click closes it (the x, Maybe later or Esc) and work
// is never blocked. Never for a member (App::pleaBlocked: verified, signed in for member builds, a Studio build, a build
// without external payment links), in tests, renders or CI, on a screen-less display, or within half an hour of a crash
// (recovery first). Nothing is counted or sent: the copy variant follows the starts this computer counts (its prefs).
// While it is on it replaces the first start's full card, the once-per-version appeal card and the small cards at good
// moments (one ask at a time); false brings those back as they were.
inline constexpr bool kLaunchAppeal = true;
inline constexpr int64_t kLaunchAppealAfterCrashSeconds = 30 * 60;

// The copy variant for this start: the starts counted on this computer, in turn (a, b, c).
inline int launchAppealVariant(int starts) {
    return ((starts % kLaunchAppealVariants) + kLaunchAppealVariants) % kLaunchAppealVariants;
}

// The last session ended without closing (crashlog::previousCrashed), `crashedAt` seconds since 1970 (its log's last
// write; 0: unknown) and it is `now`: too soon for an appeal. An unknown time or a clock set back counts as recent.
inline bool crashRestartRecent(bool previousCrashed, int64_t crashedAt, int64_t now) {
    if (!previousCrashed) return false;
    if (crashedAt <= 0 || now < crashedAt) return true;
    return now - crashedAt < kLaunchAppealAfterCrashSeconds;
}

struct LaunchAppealGate {
    bool blocked = false;         // App::pleaBlocked: a member, a Studio build, no external payment links
    bool testMode = false;        // UI tests, renders, demos, benchmarks, CI (App::supportCardTestMode)
    bool noScreen = false;        // SDL's offscreen or dummy video driver
    bool crashRecent = false;     // crashRestartRecent
    bool shownThisLaunch = false; // once per launch
    bool repairUpdate = false;    // the first start after an update without a What's New chapter: no offer; the next start has it
    bool memberClaimed = false;   // "I'm already a member" without a sign-in, under 3 days ago (launchAppealClaimed)
};
inline bool launchAppealDue(const LaunchAppealGate& g) {
    return kLaunchAppeal && !g.blocked && !g.testMode && !g.noScreen && !g.crashRecent && !g.shownThisLaunch && !g.repairUpdate && !g.memberClaimed;
}
// "I'm already a member" without a sign-in (cancelled, declined, no access) hides the appeal for kMemberCardNoSignInSeconds.
// A value further off than that hides nothing: a clock set back, a damaged value, or an install from before 11-29,
// whose snooze ran up to 30 days.
inline bool launchAppealClaimed(int64_t appealHiddenUntil, int64_t now) {
    return appealHiddenUntil > now && appealHiddenUntil - now <= kMemberCardNoSignInSeconds;
}

// Its words: English tr() keys (cmo 11-28, owner's pick): one title, one sentence that takes turns per launch, three perks
// (the chips, with their Lucide icons in PanelLaunchAppeal.cpp) and the price under the button. Nothing else about money.
struct LaunchAppealCopy {
    const char* title;
    const char* sentence;
    const char* chips[3];
    const char* price;
};
inline const LaunchAppealCopy& launchAppealCopy(int variant) {
    static constexpr const char* kTitle = "Help keep SculptForge going";
    static constexpr const char* kChips[3] = {"Early builds", "Monthly feature vote", "Requests built first"};
    static constexpr const char* kPrice = "$5 a month or $48 a year";
    static const LaunchAppealCopy kCopy[kLaunchAppealVariants] = {
        {kTitle, "A small independent team builds it in the open. Members keep it going.", {kChips[0], kChips[1], kChips[2]}, kPrice},
        {kTitle, "Free for everyone, funded by the people who use it.", {kChips[0], kChips[1], kChips[2]}, kPrice},
        {kTitle, "Every release is free. Members make the next one possible.", {kChips[0], kChips[1], kChips[2]}, kPrice},
    };
    return kCopy[launchAppealVariant(variant)];
}
// The tooltip on Maybe later and the x (and on Not now of the cards it replaces, while it is on).
inline constexpr const char* kLaunchAppealCloseTip = "Closes this. It opens again the next time you start SculptForge.";
// The two pictures take turns, one per launch the appeal opens in: the last one shown is kept in the prefs (appeal_hero),
// never shown yet = the silver lion first (owner 11-29). 0: the silver lion (our render); 1: fxrtst's Cyclops, shown with
// their credit on it (their written consent covers this panel only: never the website or socials).
inline constexpr int kAppealHeroCount = 2;
inline int nextAppealHero(int lastShown) { return lastShown == 0 ? 1 : 0; }
inline constexpr const char* kCyclopsCaption = "Cyclops by fxrtst";
inline constexpr const char* kLaunchAppealShareLine = "Can't pay right now? Sharing helps too.";
inline constexpr double kShareCopiedSeconds = 2.0; // "Link copied" on the Copy button

// What a click on the appeal does: the link it opens (nullptr: none), and whether the panel closes or asks for the sign-in.
enum class LaunchAppealAction { None, Close, Become, Shop, AlreadyMember, Terms, CopyLink, ShareX, ShareBluesky };
struct LaunchAppealEffect {
    const char* url = nullptr; // (a fixed string from above, or one of the tagged ones in `tagged`)
    std::string tagged;        // the membership page or the shop for this variant
    bool close = false;
    bool verify = false;       // "I'm already a member": the member builds' sign-in (App::verifyMember)
    bool copy = false;         // kShareLinkUrl to the clipboard
};
inline LaunchAppealEffect launchAppealEffect(LaunchAppealAction a, int variant) {
    LaunchAppealEffect e;
    const char* tag = kLaunchAppealTags[launchAppealVariant(variant)];
    switch (a) {
    case LaunchAppealAction::None: break;
    case LaunchAppealAction::Close: e.close = true; break;
    case LaunchAppealAction::Become: e.tagged = supportPageUrl(tag), e.close = true; break;
    case LaunchAppealAction::Shop: e.tagged = shopUrl(tag), e.close = true; break;
    case LaunchAppealAction::AlreadyMember: e.verify = true, e.close = true; break;
    case LaunchAppealAction::Terms: e.url = kTermsUrl; break;
    case LaunchAppealAction::CopyLink: e.copy = true; break;
    case LaunchAppealAction::ShareX: e.url = kShareXUrl; break;
    case LaunchAppealAction::ShareBluesky: e.url = kShareBlueskyUrl; break;
    }
    return e;
}

// The one quiet line in What's New's footer, shown when appealDue() holds for this version (so never for a member, a Studio
// build, with update checks off or in tests) and then instead of the appeal card: one ask per update. Its link opens the
// membership page (supportPageUrl("whats-new")), never a checkout. No price, no figure, no countdown (tests/test_support.cpp).
inline constexpr const char* kWhatsNewMemberNote =
    "SculptForge is free and stays free. Members get a say in what we build, their requests built first, and their name in the credits.";
inline constexpr const char* kWhatsNewMemberLink = "Membership";

enum class SupportCardReason { None, FirstRun, Manual };

// The full card at launch: the first start after install only (Help > Support and the welcome open it by hand).
inline SupportCardReason supportCardDue(const SupportCardPrefs& p, bool firstRun, bool testMode) {
    if (testMode || p.supporter || !firstRun) return SupportCardReason::None;
    return SupportCardReason::FirstRun;
}

enum class MemberMoment { None, Sculpted, SavedRender, Updated, Challenge, Starts, SculptHours, Saves };

// How long between cards: a week; a month after the 3rd "Not now" (and from then on).
inline int64_t memberCardInterval(int notNow) {
    return notNow >= kMemberCardMonthlyAfter ? kMemberCardMonthlySeconds : kMemberCardIntervalSeconds;
}

// Whether a moment may bring the card at all (the weekly or monthly limit, the snooze, members; after the 6th "Not
// now", only an update's): checked when the moment happens; a moment that may not is dropped, not saved for later
// (a milestone stays due: it is checked again at the next start, save or sculpting minute).
inline bool memberMomentAllowed(const SupportCardPrefs& p, bool signedInMember, int64_t now, bool testMode,
                                MemberMoment m = MemberMoment::None) {
    if (testMode || p.supporter || signedInMember) return false;
    if (p.notNow >= kMemberCardUpdatesOnlyAfter && m != MemberMoment::Updated) return false;
    // (a clock set back past a snooze, or a snooze longer than it can be, ends it: a damaged value can't hide it for good)
    // ("I'm already a member" without a sign-in sets hiddenUntil and appealHiddenUntil alike: it keeps its own, shorter
    // limit, so a 30-day one saved before 11-29 ends within 3 days)
    const int64_t longest = p.hiddenUntil == p.appealHiddenUntil ? kMemberCardNoSignInSeconds : kMemberCardMaxSnoozeSeconds;
    if (p.hiddenUntil > now && p.hiddenUntil - now <= longest) return false;
    if (m == MemberMoment::Updated && p.updateOwed) return true; // (the appeal's own shownAt must not swallow it)
    const int64_t since = now - p.shownAt, interval = memberCardInterval(p.notNow);
    return p.shownAt <= 0 || since >= interval || since <= -interval;
}

inline unsigned milestoneBit(MemberMoment m) {
    return m == MemberMoment::Starts ? 1u : m == MemberMoment::SculptHours ? 2u : m == MemberMoment::Saves ? 4u : 0u;
}

// The milestone reached and not yet shown (starts first, then sculpting hours, then saves); None for none.
inline MemberMoment milestoneDue(const SupportCardPrefs& p) {
    const auto due = [&](MemberMoment m, bool reached) { return reached && !(p.milestonesShown & milestoneBit(m)); };
    if (due(MemberMoment::Starts, p.starts >= kMilestoneStarts)) return MemberMoment::Starts;
    if (due(MemberMoment::SculptHours, p.sculptSeconds >= kMilestoneSculptSeconds)) return MemberMoment::SculptHours;
    if (due(MemberMoment::Saves, p.saves >= kMilestoneSaves)) return MemberMoment::Saves;
    return MemberMoment::None;
}

// One line of the card, translatable: `format` (an English tr() key with at most one %d / %s pair) and its values.
struct CardLine {
    const char* format = nullptr; // nullptr: no line
    int a = 0, b = 0;
    std::string text;             // the %s value (a list of names)
    bool textFirst = false;       // the format takes %s before the numbers
};

// `format` is line.format or its translation (same placeholders, same order).
inline std::string formatCardLine(const CardLine& line, const char* format) {
    if (!line.format || !format) return {};
    char buf[512];
    if (line.textFirst) std::snprintf(buf, sizeof buf, format, line.text.c_str());
    else std::snprintf(buf, sizeof buf, format, line.a, line.b);
    return buf;
}

// The milestone's words, with the true number at the time it shows (the hours whole, rounded down).
inline CardLine milestoneLine(MemberMoment m, const SupportCardPrefs& p) {
    CardLine l;
    switch (m) {
    case MemberMoment::Starts:
        l.format = "You've opened SculptForge %d times. Members keep it free and growing.";
        l.a = p.starts;
        break;
    case MemberMoment::SculptHours:
        l.format = "You've sculpted %d hours in SculptForge. Members keep it free and growing.";
        l.a = int(std::min(p.sculptSeconds / 3600.0, 1e6));
        break;
    case MemberMoment::Saves:
        l.format = "You've saved your work %d times in SculptForge. Members keep it free and growing.";
        l.a = p.saves;
        break;
    default: break;
    }
    return l;
}

// The honest lines the feed's "support" block allows (none: the card keeps its usual Founding Members line). Only
// what the numbers say: no countdowns, no "only N left", nothing that isn't in the feed.
inline std::vector<CardLine> supportFeedLines(const SupportFeed& f) {
    std::vector<CardLine> out;
    if (!f.funded.empty()) {
        CardLine l;
        l.format = "Members funded this month: %s.";
        l.textFirst = true;
        for (size_t i = 0; i < f.funded.size(); ++i) {
            const std::string name = sanitizeSupporterName(f.funded[i]);
            if (name.empty()) continue;
            if (!l.text.empty()) l.text += ", ";
            l.text += name;
        }
        if (!l.text.empty()) out.push_back(std::move(l));
    }
    if (f.foundingLimit >= 1 && f.foundingTaken >= 0 && f.foundingTaken < f.foundingLimit) {
        CardLine l;
        l.format = "Founding Members so far: %d of %d. A badge, your name in the credits and your price locked for good.";
        l.a = f.foundingTaken, l.b = f.foundingLimit;
        out.push_back(std::move(l));
    }
    if (f.memberRequests > 0) {
        CardLine l;
        l.format = f.memberRequests == 1 ? "%d change in this release was a member's request."
                                         : "%d changes in this release were members' requests.";
        l.a = f.memberRequests;
        out.push_back(std::move(l));
    }
    return out;
}

// The line for the `shown`th card: the feed's lines in turn; no line (format nullptr) without them.
inline CardLine supportFeedLine(const SupportFeed& f, int shown) {
    const std::vector<CardLine> lines = supportFeedLines(f);
    if (lines.empty()) return {};
    return lines[size_t(std::max(0, shown)) % lines.size()];
}

// A moment allowed, the card waits for a calm frame: no stroke, no background job, no other card or dialog.
inline bool memberCardMayOpen(bool stroking, bool jobRunning, bool otherCardOpen) {
    return !stroking && !jobRunning && !otherCardOpen;
}

// The sculpting moment: this session's stroke time reached kMemberCardSculptSeconds (once per session).
inline bool sculptMomentDue(double sessionSculptSeconds, bool alreadyThisSession) {
    return !alreadyThisSession && sessionSculptSeconds >= kMemberCardSculptSeconds;
}

enum class MemberCardChoice { Become, NotNow, SignedIn, NoSignIn };

// What a choice on the card leaves in the preferences. Become a member opens the checkout and snoozes like "Not now"
// without counting as one (the card comes back in a week unless they sign in or say they're a member).
inline void applyMemberCardChoice(SupportCardPrefs& p, MemberCardChoice c, int64_t now) {
    switch (c) {
    case MemberCardChoice::Become: p.hiddenUntil = now + memberCardInterval(p.notNow); break;
    case MemberCardChoice::NotNow:
        p.notNow = std::min(p.notNow + 1, 1000);
        p.hiddenUntil = now + memberCardInterval(p.notNow);
        break;
    case MemberCardChoice::SignedIn: p.supporter = true; break;
    case MemberCardChoice::NoSignIn: p.hiddenUntil = p.appealHiddenUntil = now + kMemberCardNoSignInSeconds; break;
    }
}

// The compiled-in website/founding.json (PanelSupport.cpp).
const FoundingMembers& foundingMembers();

// website/founding.json: {"limit": 100, "taken": 37, "names": ["...", ...]}. Anything missing or odd keeps the
// defaults (100, 0, none); taken is clamped to 0..limit, names sanitised and capped like the supporters list.
inline FoundingMembers parseFoundingMembers(const std::string& json) {
    FoundingMembers f;
    Json j;
    std::string error;
    if (!Json::parse(json, j, error) || !j.isObject()) return f;
    const double limit = j["limit"].asNumber(100.0), taken = j["taken"].asNumber(0.0);
    if (limit >= 1.0 && limit <= 100000.0) f.limit = int(limit);
    if (taken >= 0.0) f.taken = int(std::min(taken, double(f.limit)));
    if (j["names"].isArray())
        for (const Json& n : j["names"].items()) {
            if (f.names.size() >= kSupportersMax) break;
            if (!n.isString()) continue;
            std::string name = sanitizeSupporterName(n.asString());
            if (!name.empty()) f.names.push_back(std::move(name));
        }
    return f;
}

} // namespace sf
