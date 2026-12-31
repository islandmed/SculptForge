// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Supporting SculptForge: the supporters list (docs/supporters.txt) and the Founding Members (website/founding.json)
// parsed and sanitised for Help > About, when the membership cards and the launch appeal may show, and their fixed links.
#include "TestHarness.h"

#include "app/LaunchAppeal.h"
#include "app/Support.h"

#include <cctype>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

using namespace sf;

TEST(supporters_parse_skips_comments_and_blanks) {
    CHECK(parseSupporters("").empty());
    CHECK(parseSupporters("# one name per line\n\n   \n#Not a name\n").empty());
    const auto names = parseSupporters("# header\nAda Lovelace\r\n  Grace Hopper  \n\nLinus\n");
    CHECK(names.size() == 3);
    CHECK(names[0] == "Ada Lovelace" && names[1] == "Grace Hopper" && names[2] == "Linus");
    CHECK(std::string(kSupportUrl) == "https://sculptforge.app/support.html");
    CHECK(std::string(kDiscordUrl) == "https://discord.gg/gWrYkEmQhH");
}

TEST(appeal_card_is_once_per_version_and_never_for_members) {
    SupportCardPrefs p;
    p.starts = 2;
    const auto due = [&](const SupportCardPrefs& q, const char* v = "0.13.4", bool member = false, bool studio = false,
                         bool updatesOff = false, bool test = false) { return appealDue(q, v, member, studio, updatesOff, test); };
    CHECK(due(p));
    SupportCardPrefs first = p;
    first.starts = 1; // the first start belongs to the tour
    CHECK(!due(first));
    CHECK(!due(p, "0.13.4", true));                       // a signed-in member
    CHECK(!due(p, "0.13.4", false, true));                // a Studio build
    CHECK(!due(p, "0.13.4", false, false, true));         // update checks off (policy, package build, SF_NO_UPDATE_CHECK)
    CHECK(!due(p, "0.13.4", false, false, false, true));  // tests, renders, CI
    CHECK(!due(p, ""));
    SupportCardPrefs member = p;
    member.supporter = true;
    CHECK(!due(member));
    p.appealVersion = "0.13.4"; // shown in this version (Not now, the button or a crash): not again, but in the next
    CHECK(!due(p));
    CHECK(due(p, "0.13.5"));
}

TEST(whats_new_member_note_is_the_versions_one_ask_and_never_a_price_or_checkout) {
    // The footer line shows exactly when the appeal would be due (App::takeWhatsNewNote asks appealDue) and records the version.
    SupportCardPrefs p;
    p.starts = 2;
    const auto due = [&](const SupportCardPrefs& q, bool member = false, bool studio = false, bool updatesOff = false,
                         bool test = false) { return appealDue(q, "0.14.4", member, studio, updatesOff, test); };
    CHECK(due(p));
    CHECK(!due(p, true));                    // a signed-in member
    CHECK(!due(p, false, true));             // a Studio build
    CHECK(!due(p, false, false, true));      // update checks off (package managers, store builds)
    CHECK(!due(p, false, false, false, true)); // tests, renders, CI
    p.appealVersion = "0.14.4";              // shown once: the second time in the same version is no
    CHECK(!due(p));
    // Honest copy: no price, figure, countdown or urgency; the link is the membership page, tagged whats-new, never a checkout.
    for (const std::string text : {std::string(kWhatsNewMemberNote), std::string(kWhatsNewMemberLink)}) {
        CHECK(text.find('$') == std::string::npos);
        CHECK(text.find_first_of("0123456789") == std::string::npos);
        for (const char* word : {"limited", "only", "hurry", "last chance", "spots", "left", "Android", "Founding"})
            CHECK(text.find(word) == std::string::npos);
        CHECK(text.find("stripe") == std::string::npos && text.find("http") == std::string::npos);
    }
    const std::string url = supportPageUrl("whats-new");
    CHECK(url.rfind(kSupportUrl, 0) == 0 && url.find("buy.stripe.com") == std::string::npos);
    CHECK(url.find("utm_campaign=whats-new") != std::string::npos);
    CHECK(!supportLinkAllowed(url)); // (the checkout filter does not accept it either: it is the page, not a checkout)
}

TEST(update_card_owed_after_the_appeal_skips_the_week_gap) {
    SupportCardPrefs p;
    p.shownAt = 1000; // the appeal just showed
    const int64_t now = 1000 + 60;
    CHECK(!memberMomentAllowed(p, false, now, false, MemberMoment::Updated)); // normally the week gap holds it
    p.updateOwed = true;
    CHECK(memberMomentAllowed(p, false, now, false, MemberMoment::Updated));  // owed: it shows at the next start
    CHECK(!memberMomentAllowed(p, false, now, false, MemberMoment::Sculpted)); // only the update card
    CHECK(!memberMomentAllowed(p, true, now, false, MemberMoment::Updated));  // a member never
    CHECK(!memberMomentAllowed(p, false, now, true, MemberMoment::Updated));  // tests never
    p.supporter = true;
    CHECK(!memberMomentAllowed(p, false, now, false, MemberMoment::Updated));
}

TEST(support_page_url_carries_the_entry_point) {
    // The in-app asks tag the membership page so the funnel shows which one a visit came from (no new request: it is the
    // URL the browser opens).
    CHECK(supportPageUrl("help-menu") ==
          "https://sculptforge.app/support.html?utm_source=app&utm_medium=in-app&utm_campaign=help-menu");
    for (const char* src : {"help-menu", "topbar-heart", "update-banner", "support-card", "quick-tour", "whats-new", "about"}) {
        const std::string url = supportPageUrl(src);
        CHECK(url.rfind(kSupportUrl, 0) == 0);
        CHECK(url.find(std::string("utm_campaign=") + src) != std::string::npos);
        for (char c : std::string(src)) CHECK((c >= 'a' && c <= 'z') || c == '-'); // the funnel's tag shape
    }
}

TEST(supporters_names_are_sanitised) {
    // Control characters, escapes and invisible formatting go; the rest stays as plain text.
    CHECK(sanitizeSupporterName("Bob\x1b[31m\x07") == "Bob[31m");
    CHECK(sanitizeSupporterName("A\tB\x7f" "C") == "ABC");
    CHECK(sanitizeSupporterName("\xe2\x80\xae" "evil\xe2\x80\xac") == "evil");        // bidi override (U+202E, U+202C)
    CHECK(sanitizeSupporterName("zero\xe2\x80\x8bwidth\xef\xbb\xbf") == "zerowidth"); // U+200B, BOM
    CHECK(sanitizeSupporterName("\xc2\x85" "next") == "next");                         // C1 control (U+0085)
    CHECK(sanitizeSupporterName("Ren\xc3\xa9 \xe5\xb1\xb1\xe7\x94\xb0") == "Ren\xc3\xa9 \xe5\xb1\xb1\xe7\x94\xb0"); // UTF-8 kept
    CHECK(sanitizeSupporterName("bad\xff\xc0\xafutf8\xed\xa0\x80") == "badutf8");     // invalid, overlong, surrogate
    CHECK(sanitizeSupporterName("%s%n{{markup}}") == "%s%n{{markup}}");               // shown as text, not interpreted
    // 40 characters at most, counted in characters, never cutting one in half.
    CHECK(sanitizeSupporterName(std::string(100, 'x')).size() == kSupporterNameMax);
    std::string accents;
    for (int i = 0; i < 50; ++i) accents += "\xc3\xa9";
    CHECK(sanitizeSupporterName(accents).size() == kSupporterNameMax * 2);
    CHECK(sanitizeSupporterName(" \x01 \x02 ").empty());
}

TEST(supporters_count_is_capped) {
    std::string text;
    for (int i = 0; i < 2500; ++i) text += "Name " + std::to_string(i) + "\n";
    const auto names = parseSupporters(text);
    CHECK(names.size() == kSupportersMax);
    CHECK(names.back() == "Name 1999");
}

TEST(member_card_sculpting_moment) {
    // Stroke time grows by frames spent in strokes, a stalled frame counting at most a quarter second.
    double t = 0.0;
    t = addSculptTime(t, 0.016);
    CHECK(t > 0.015 && t < 0.017);
    CHECK(addSculptTime(t, 3600.0) - t <= kSculptTimeMaxStep + 1e-9);
    CHECK(addSculptTime(t, -5.0) == t);
    CHECK(addSculptTime(-1.0, 0.1) <= 0.1 + 1e-9); // a damaged value starts again
    // About 20 minutes of active sculpting in this session (the maintainer, 11-05: an hour was too long), once per session.
    CHECK(kMemberCardSculptSeconds == 20.0 * 60.0);
    CHECK(!sculptMomentDue(kMemberCardSculptSeconds - 1.0, false));
    CHECK(sculptMomentDue(kMemberCardSculptSeconds, false));
    CHECK(!sculptMomentDue(kMemberCardSculptSeconds * 3.0, true));
}

TEST(member_card_weekly_until_member) {
    const int64_t day = 24 * 3600, now = 1'800'000'000;
    SupportCardPrefs p;
    CHECK(memberMomentAllowed(p, false, now, false)); // never shown: yes
    p.shownAt = now;
    CHECK(!memberMomentAllowed(p, false, now + 6 * day, false)); // at most once a week
    CHECK(memberMomentAllowed(p, false, now + 7 * day, false));
    CHECK(memberMomentAllowed(p, false, now + 70 * day, false)); // and weekly again, for as long as it takes
    CHECK(memberMomentAllowed(p, false, now - 30 * day, false)); // a clock set back can't hide it for good
    CHECK(!memberMomentAllowed(p, false, now - day, false));
    // Never in tests, renders or CI; never for a member signed in for member builds.
    CHECK(!memberMomentAllowed(p, false, now + 30 * day, true));
    CHECK(!memberMomentAllowed(p, true, now + 30 * day, false));
    // Never mid-stroke, during a background job or over another card: it waits.
    CHECK(memberCardMayOpen(false, false, false));
    CHECK(!memberCardMayOpen(true, false, false));
    CHECK(!memberCardMayOpen(false, true, false));
    CHECK(!memberCardMayOpen(false, false, true));
}

TEST(member_card_choices) {
    const int64_t day = 24 * 3600, now = 1'800'000'000;
    // Not now: a week.
    SupportCardPrefs p;
    p.shownAt = now;
    applyMemberCardChoice(p, MemberCardChoice::NotNow, now);
    CHECK(!memberMomentAllowed(p, false, now + 6 * day, false));
    CHECK(memberMomentAllowed(p, false, now + 7 * day, false));
    CHECK(!p.supporter);
    // Become a member opens the checkout; the card comes back in a week unless they sign in.
    SupportCardPrefs b;
    applyMemberCardChoice(b, MemberCardChoice::Become, now);
    CHECK(!memberMomentAllowed(b, false, now + 6 * day, false));
    CHECK(memberMomentAllowed(b, false, now + 7 * day, false));
    // I'm already a member, signed in (GitHub, access to the member repository): gone for good.
    SupportCardPrefs ok;
    applyMemberCardChoice(ok, MemberCardChoice::SignedIn, now);
    CHECK(ok.supporter);
    for (int64_t d : {7, 30, 365, 3650}) CHECK(!memberMomentAllowed(ok, false, now + d * day, false));
    CHECK(supportCardDue(ok, true, false) == SupportCardReason::None);
    // I'm already a member, no sign-in (cancelled, declined, no access): 3 days, then weekly again (owner 11-29).
    SupportCardPrefs no;
    no.shownAt = now - 30 * day; // (the last card was long ago: only the snooze holds)
    applyMemberCardChoice(no, MemberCardChoice::NoSignIn, now);
    CHECK(!no.supporter);
    CHECK(!memberMomentAllowed(no, false, now + day, false));
    CHECK(!memberMomentAllowed(no, false, now + 2 * day, false));
    CHECK(memberMomentAllowed(no, false, now + 3 * day, false));
    CHECK(memberMomentAllowed(no, false, now + 4 * day, false));
    no.shownAt = now + 3 * day; // a card shown then: the week gap holds again
    CHECK(!memberMomentAllowed(no, false, now + 9 * day, false));
    CHECK(memberMomentAllowed(no, false, now + 10 * day, false));
    // ... and the launch appeal for the same 3 days.
    CHECK(kMemberCardNoSignInSeconds == 3 * day);
    CHECK(no.appealHiddenUntil == now + 3 * day);
    CHECK(launchAppealClaimed(no.appealHiddenUntil, now + 2 * day));
    CHECK(!launchAppealClaimed(no.appealHiddenUntil, now + 3 * day));
    CHECK(!launchAppealClaimed(now + 4 * day, now)); // (further off than any choice makes: damaged, hides nothing)
    CHECK(!launchAppealClaimed(0, now));
    // An install from before 11-29 carries a 30-day snooze (both fields): it ends within 3 days, not 30.
    SupportCardPrefs old;
    old.hiddenUntil = old.appealHiddenUntil = now + 30 * day;
    CHECK(!launchAppealClaimed(old.appealHiddenUntil, now));
    CHECK(!launchAppealClaimed(old.appealHiddenUntil, now + 20 * day));
    CHECK(memberMomentAllowed(old, false, now, false));
    // "Not now" and "Become a member" keep their own snoozes (a week, a month): not cut to 3 days by the clamp.
    SupportCardPrefs nn;
    applyMemberCardChoice(nn, MemberCardChoice::NotNow, now);
    CHECK(nn.hiddenUntil == now + 7 * day && nn.appealHiddenUntil == 0);
    CHECK(!memberMomentAllowed(nn, false, now + 5 * day, false));
    SupportCardPrefs mo;
    mo.notNow = kMemberCardMonthlyAfter;
    applyMemberCardChoice(mo, MemberCardChoice::Become, now);
    CHECK(!memberMomentAllowed(mo, false, now + 29 * day, false));
    CHECK(memberMomentAllowed(mo, false, now + 30 * day, false));
    LaunchAppealGate claimed;
    claimed.memberClaimed = true;
    CHECK(!launchAppealDue(claimed));
    // A snooze further off than any choice makes (a damaged value, a clock set back) doesn't hide it.
    SupportCardPrefs bad;
    bad.hiddenUntil = now + 400 * day;
    CHECK(memberMomentAllowed(bad, false, now, false));
}

TEST(founding_members_json) {
    const FoundingMembers none = parseFoundingMembers("");
    CHECK(none.limit == 100 && none.taken == 0 && none.open() && none.left() == 100 && none.names.empty());
    const FoundingMembers f = parseFoundingMembers(R"({"limit": 100, "taken": 37, "names": ["Ada", "\u202eevil", 5, ""]})");
    CHECK(f.taken == 37 && f.left() == 63 && f.open());
    CHECK(f.names.size() == 2 && f.names[0] == "Ada" && f.names[1] == "evil"); // sanitised, non-strings and blanks skipped
    const FoundingMembers full = parseFoundingMembers(R"({"limit": 100, "taken": 140})");
    CHECK(full.taken == 100 && !full.open() && full.left() == 0); // the founding note switches off at 100
    CHECK(parseFoundingMembers(R"({"limit": -3, "taken": -1})").limit == 100);
    CHECK(parseFoundingMembers(R"({"limit": -3, "taken": -1})").taken == 0);
    // The repository's file (compiled into the app, read by the website) parses as written.
    std::ifstream in(std::string(SF_TEST_DATA_DIR) + "/../../website/founding.json", std::ios::binary);
    CHECK(in.good());
    const std::string text{std::istreambuf_iterator<char>(in), {}};
    Json j;
    std::string error;
    CHECK(Json::parse(text, j, error) && j["limit"].isNumber() && j["taken"].isNumber() && j["names"].isArray());
}

TEST(social_links_are_the_websites_https_pages) {
    // The Welcome icon row opens the same accounts as the site's socials row, over https, and nothing else.
    std::ifstream f(std::string(SF_TEST_DATA_DIR) + "/../../website/index.html", std::ios::binary);
    CHECK(f.good());
    const std::string page{std::istreambuf_iterator<char>(f), {}};
    CHECK(kSocialCount == 6);
    for (const SocialLink& link : kSocialLinks) {
        const std::string url = link.url, base = url.substr(0, url.find('?'));
        CHECK(url.rfind("https://", 0) == 0);
        if (std::string(link.name) == "Facebook") { // the page the owner gave; the site gets the same link in its own branch
            CHECK(url.rfind("https://www.facebook.com/profile.php?id=61596196961617&", 0) == 0);
            continue;
        }
        if (page.find("href=\"" + base) == std::string::npos) std::printf("  not on the site: %s\n", link.url);
        CHECK(page.find("href=\"" + base) != std::string::npos);
    }
}

TEST(support_card_links_match_the_website) {
    // The card opens the same Stripe checkout pages as the membership page and the studio page (never links of its own).
    auto read = [](const char* name) {
        std::ifstream f(std::string(SF_TEST_DATA_DIR) + "/../../website/" + name, std::ios::binary);
        CHECK(f.good());
        return std::string{std::istreambuf_iterator<char>(f), {}};
    };
    const std::string page = read("support.html"), studios = read("studios.html");
    // (the app's links carry the source tag; the site's are tagged at runtime by motion.js, so compare without the query)
    const auto bare = [](const char* url) { return std::string(url).substr(0, std::string(url).find('?')); };
    for (const char* url : {kSupportUrlMember}) {
        CHECK(std::string(url).rfind("https://buy.stripe.com/", 0) == 0);
        CHECK(page.find("href=\"" + bare(url) + "\"") != std::string::npos);
    }
    // The yearly Member checkout: the same on both, or empty on both (the yearly choice hidden until it exists).
    const std::string yearly(kSupportUrlMemberYearly);
    CHECK(yearly.empty() || yearly.rfind("https://buy.stripe.com/", 0) == 0);
    CHECK(page.find("data-yearly=\"" + bare(kSupportUrlMemberYearly) + "\"") != std::string::npos);
    // The same honest promise on both (the site words it in a longer sentence since the Play build is for members): the
    // desktop releases stay free, and the fixes reach everyone the same day.
    const std::string note(kFreeReleaseNote);
    CHECK(note.rfind("Every desktop release stays free", 0) == 0 && page.find("every desktop release stays free") != std::string::npos);
    CHECK(page.find(note.substr(note.find("; ") + 2)) != std::string::npos);
    CHECK(page.find(std::string("href=\"") + kDiscordUrl + "\"") != std::string::npos); // the same community invite
    // Retired: the Insider tier, one-time payments and the monthly pack, Studio's per-artist price and its $300 flat rate
    // (owner 11-16: Studio is a personalized quote, and Founding Studio is gone too); the old wording that contradicts it is gone.
    for (const std::string& p : {page, studios})
        for (const char* old : {"Insider", "One-time", "one-time", "$20", "monthly pack", "pack every month", "whole company",
                                "no seat count", "5 custom items", "10 artists", "$25", "$300", "Founding Studio", "$150"}) {
            if (p.find(old) != std::string::npos) std::printf("  retired wording on the site: \"%s\"\n", old);
            CHECK(p.find(old) == std::string::npos);
        }
    for (const std::string& p : {page, studios})
        for (const char* now : {"Personalized quote", "Get a quote", "3 custom items", "no outside connections", "any number of artists"}) {
            if (p.find(now) == std::string::npos) std::printf("  missing on the site: \"%s\"\n", now);
            CHECK(p.find(now) != std::string::npos);
        }
    CHECK(studios.find("GPL-3.0") != std::string::npos);
    CHECK(std::string(kStudioPageUrl) == "https://sculptforge.app/studios.html#membership");
    // Terms & refunds: the terms page exists, carries the refund wording and is linked from both pages.
    CHECK(std::string(kTermsUrl) == "https://sculptforge.app/terms.html");
    const std::string terms = read("terms.html");
    CHECK(terms.find("id=\"refunds\"") != std::string::npos && terms.find("Memberships aren't refundable.") != std::string::npos);
    CHECK(page.find("href=\"terms.html#refunds\"") != std::string::npos);
    CHECK(studios.find("href=\"terms.html") != std::string::npos);
    // Founding Members and Member Requests on the membership page; its counter reads founding.json.
    CHECK(page.find("Founding Member") != std::string::npos);
    CHECK(page.find("Member Requests") != std::string::npos);
    CHECK(page.find("founding.json") != std::string::npos);
}

// The iPad build (App Store guideline 3.1.1): no way to buy a membership from the app. Every link the cards, buttons or
// the guide could open towards one is a purchase link, and the build that sets SF_IOS has the memberships off.
TEST(support_ipad_has_no_purchase_path) {
    for (const char* url : {kSupportUrlMember, kSupportUrlMemberYearly, kStudioPageUrl, kSupportUrl, "https://checkout.stripe.com/c/pay"})
        CHECK(membershipPurchaseLink(url));
    CHECK(membershipPurchaseLink(supportPageUrl("help-menu")));
    for (const char* url : {kDiscordUrl, kTermsUrl, "https://sculptforge.app/privacy.html", "https://sculptforge.app/guide/"})
        CHECK(!membershipPurchaseLink(url));
#ifdef SF_IOS
    CHECK(!kSiteMembershipShown);
    for (const char* url : {kSupportUrlMember, kSupportUrlMemberYearly, kStudioPageUrl}) CHECK(!supportLinkAllowed(url));
#else
    CHECK(kSiteMembershipShown);
#endif
}

TEST(support_card_opens_only_its_fixed_links) {
    for (const char* url : {kSupportUrlMember, kSupportUrlMemberYearly, kStudioPageUrl, kTermsUrl})
        CHECK(url[0] == '\0' || supportLinkAllowed(url) == (kExternalPaymentLinks || url == std::string(kTermsUrl))); // (the iPad opens only the terms)
    // The card's button opens the membership page tagged with the source (what the funnel counts), nothing else on the site.
    CHECK(supportLinkAllowed(supportPageUrl(kSupportSourceTag)) == kExternalPaymentLinks);
    CHECK(!supportLinkAllowed(supportPageUrl("other")));
    CHECK(!supportLinkAllowed(std::string(kSupportUrl)));
    for (const char* url : {"", "https://sculptforge.app/terms.html.evil.example", "https://sculptforge.app/terms.htm",
                            "file:///etc/passwd", "https://buy.stripe.com/", "javascript:alert(1)"})
        CHECK(!supportLinkAllowed(url));
    // The checkout links carry exactly the source tag: accepted tagged, refused untagged or with anything else.
    const std::string tag = std::string("client_reference_id=") + kSupportSourceTag;
    CHECK(std::string(kSupportSourceTag).find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789-") == std::string::npos);
    CHECK(kSupportSourceTag[0] != '\0');
    for (const char* url : {kSupportUrlMember, kSupportUrlMemberYearly}) {
        const std::string u(url);
        CHECK(u.rfind("https://buy.stripe.com/", 0) == 0);
        CHECK(u.size() > tag.size() + 1 && u.compare(u.size() - tag.size() - 1, std::string::npos, "?" + tag) == 0); // the only query
        CHECK(u.find('?') == u.size() - tag.size() - 1 && u.find('&') == std::string::npos && u.find('#') == std::string::npos);
        const std::string base = u.substr(0, u.find('?'));
        CHECK(supportLinkAllowed(u) == kExternalPaymentLinks);
        CHECK(!supportLinkAllowed(base));                                 // untagged
        CHECK(!supportLinkAllowed(base + "?client_reference_id=other"));  // another tag
        CHECK(!supportLinkAllowed(base + "?client_reference_id=" + kSupportSourceTag + "&email=a@b.c")); // extra params
        CHECK(!supportLinkAllowed(base + "?prefilled_email=a@b.c&" + tag));
        CHECK(!supportLinkAllowed(u + "x"));
        CHECK(!supportLinkAllowed(u + "#frag"));
        CHECK(!supportLinkAllowed(base + "?utm_source=x"));
    }
}

TEST(support_card_timing) {
    // The full card: the first start only (Help > Support and the welcome open it by hand).
    SupportCardPrefs p;
    CHECK(supportCardDue(p, true, false) == SupportCardReason::FirstRun);
    CHECK(supportCardDue(p, false, false) == SupportCardReason::None);
    CHECK(supportCardDue(p, true, true) == SupportCardReason::None); // never in tests, renders or CI
    SupportCardPrefs member = p;
    member.supporter = true;
    CHECK(supportCardDue(member, true, false) == SupportCardReason::None);
}

TEST(member_card_backoff) {
    const int64_t day = 24 * 3600, now = 1'800'000'000;
    SupportCardPrefs p;
    // Weekly for the first two "Not now"s.
    for (int i = 1; i <= 2; ++i) {
        p.shownAt = now;
        applyMemberCardChoice(p, MemberCardChoice::NotNow, now);
        CHECK(p.notNow == i);
        CHECK(!memberMomentAllowed(p, false, now + 6 * day, false));
        CHECK(memberMomentAllowed(p, false, now + 7 * day, false));
    }
    // After the 3rd: monthly (the snooze and the gap between cards).
    applyMemberCardChoice(p, MemberCardChoice::NotNow, now);
    CHECK(p.notNow == 3);
    CHECK(!memberMomentAllowed(p, false, now + 29 * day, false));
    CHECK(memberMomentAllowed(p, false, now + 30 * day, false));
    p.hiddenUntil = 0;
    CHECK(!memberMomentAllowed(p, false, now + 8 * day, false)); // shown a week ago: not yet
    // Become a member snoozes as long without counting as a "Not now".
    SupportCardPrefs b = p;
    applyMemberCardChoice(b, MemberCardChoice::Become, now);
    CHECK(b.notNow == 3 && b.hiddenUntil == now + 30 * day);
    // After the 6th: only the first start after an update (still at most monthly).
    for (int i = 0; i < 3; ++i) applyMemberCardChoice(p, MemberCardChoice::NotNow, now);
    CHECK(p.notNow == 6);
    for (MemberMoment m : {MemberMoment::Sculpted, MemberMoment::SavedRender, MemberMoment::Challenge, MemberMoment::Starts,
                           MemberMoment::SculptHours, MemberMoment::Saves, MemberMoment::None})
        CHECK(!memberMomentAllowed(p, false, now + 60 * day, false, m));
    CHECK(!memberMomentAllowed(p, false, now + 29 * day, false, MemberMoment::Updated));
    CHECK(memberMomentAllowed(p, false, now + 60 * day, false, MemberMoment::Updated));
    // Members and tests: never, whatever the moment.
    CHECK(!memberMomentAllowed(p, true, now + 60 * day, false, MemberMoment::Updated));
    CHECK(!memberMomentAllowed(p, false, now + 60 * day, true, MemberMoment::Updated));
}

TEST(member_card_milestones) {
    SupportCardPrefs p;
    CHECK(milestoneDue(p) == MemberMoment::None);
    p.starts = kMilestoneStarts - 1;
    p.sculptSeconds = kMilestoneSculptSeconds - 1.0;
    p.saves = kMilestoneSaves - 1;
    CHECK(milestoneDue(p) == MemberMoment::None);
    // The 10th start, 10 hours of sculpting, the 100th save; each once, in that order when several are due.
    p.starts = 14;
    p.sculptSeconds = 12.7 * 3600.0;
    p.saves = 100;
    CHECK(milestoneDue(p) == MemberMoment::Starts);
    p.milestonesShown |= milestoneBit(MemberMoment::Starts);
    CHECK(milestoneDue(p) == MemberMoment::SculptHours);
    p.milestonesShown |= milestoneBit(MemberMoment::SculptHours);
    CHECK(milestoneDue(p) == MemberMoment::Saves);
    p.milestonesShown |= milestoneBit(MemberMoment::Saves);
    CHECK(milestoneDue(p) == MemberMoment::None);
    CHECK(milestoneBit(MemberMoment::Sculpted) == 0);
    // The words state the true number as it shows (hours whole, rounded down).
    auto words = [&](MemberMoment m) {
        const CardLine l = milestoneLine(m, p);
        return formatCardLine(l, l.format);
    };
    CHECK(words(MemberMoment::Starts) == "You've opened SculptForge 14 times. Members keep it free and growing.");
    CHECK(words(MemberMoment::SculptHours) == "You've sculpted 12 hours in SculptForge. Members keep it free and growing.");
    CHECK(words(MemberMoment::Saves) == "You've saved your work 100 times in SculptForge. Members keep it free and growing.");
    CHECK(words(MemberMoment::Updated).empty());
    // A milestone still counts against the weekly limit like any moment.
    const int64_t day = 24 * 3600, now = 1'800'000'000;
    SupportCardPrefs q;
    q.shownAt = now;
    CHECK(!memberMomentAllowed(q, false, now + 3 * day, false, MemberMoment::Starts));
    CHECK(memberMomentAllowed(q, false, now + 7 * day, false, MemberMoment::Starts));
}

TEST(member_card_feed_lines) {
    // No "support" block: no line (the card keeps its Founding Members words).
    SupportFeed none;
    CHECK(supportFeedLines(none).empty());
    CHECK(supportFeedLine(none, 3).format == nullptr);
    // The feed's block, parsed and checked (core/UpdateCheck.h).
    UpdateInfo u;
    std::string err;
    CHECK(parseUpdateFeed(R"({"version": "9.0.0", "download": "https://sculptforge.app/#download",
        "support": {"funded_this_month": ["Cloth brush", "Faster \u0007remesh", 7, "", "c", "d", "e", "f"],
                    "founding": {"taken": 2, "limit": 100}, "member_requests_this_release": 3}})",
                          u, err));
    CHECK(u.support.present);
    CHECK(u.support.funded.size() == 5 && u.support.funded[1] == "Faster remesh");
    CHECK(u.support.foundingTaken == 2 && u.support.foundingLimit == 100 && u.support.memberRequests == 3);
    const std::vector<CardLine> lines = supportFeedLines(u.support);
    CHECK(lines.size() == 3);
    auto words = [](const CardLine& l) { return formatCardLine(l, l.format); };
    CHECK(words(lines[0]) == "Members funded this month: Cloth brush, Faster remesh, c, d, e.");
    CHECK(words(lines[1]) ==
          "Founding Members so far: 2 of 100. A badge, your name in the credits and your price locked for good.");
    CHECK(words(lines[2]) == "3 changes in this release were members' requests.");
    // They take turns, card by card.
    CHECK(words(supportFeedLine(u.support, 0)) == words(lines[0]));
    CHECK(words(supportFeedLine(u.support, 4)) == words(lines[1]));
    // Odd values are left out, never guessed: a full founding list, taken over the limit, fractions, negatives.
    UpdateInfo odd;
    CHECK(parseUpdateFeed(R"({"version": "9.0.0", "download": "https://sculptforge.app/#download",
        "support": {"founding": {"taken": 120, "limit": 100}, "member_requests_this_release": 2.5}})",
                          odd, err));
    CHECK(odd.support.present && odd.support.foundingTaken == -1 && odd.support.memberRequests == -1);
    CHECK(supportFeedLines(odd.support).empty());
    SupportFeed full;
    full.foundingTaken = full.foundingLimit = 100;
    full.memberRequests = 1;
    const std::vector<CardLine> one = supportFeedLines(full); // (no founding line once they're all taken)
    CHECK(one.size() == 1 && words(one[0]) == "1 change in this release was a member's request.");
    // No block at all: not present.
    UpdateInfo plain;
    CHECK(parseUpdateFeed(R"({"version": "9.0.0", "download": "https://sculptforge.app/#download"})", plain, err));
    CHECK(!plain.support.present);
}

// --- The launch appeal (Support.h kLaunchAppeal, LaunchAppeal.h, PanelLaunchAppeal.cpp) ---

namespace {
// Percent-encoding as the share links use it: everything but A-Z a-z 0-9 - . _ ~ (RFC 3986 unreserved), uppercase hex.
std::string percentEncode(const std::string& s) {
    static const char* kHex = "0123456789ABCDEF";
    std::string out;
    for (const unsigned char c : s) {
        if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '.' || c == '_' || c == '~')
            out += char(c);
        else out += '%', out += kHex[c >> 4], out += kHex[c & 15];
    }
    return out;
}
} // namespace

TEST(launch_appeal_links_are_exact_and_refuse_near_misses) {
    CHECK(kLaunchAppealVariants == 3);
    CHECK(std::string(kLaunchAppealTags[0]) == "app-launch-a" && std::string(kLaunchAppealTags[1]) == "app-launch-b" &&
          std::string(kLaunchAppealTags[2]) == "app-launch-c");
    for (const char* tag : kLaunchAppealTags) {
        const std::string t(tag);
        CHECK(t.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789-") == std::string::npos);
        const std::string page = "https://sculptforge.app/support.html?utm_source=app&utm_medium=in-app&utm_campaign=" + t;
        const std::string shop = "https://sculptforge-shop.fourthwall.com/?utm_source=app&utm_medium=in-app&utm_campaign=" + t;
        CHECK(supportPageUrl(tag) == page);
        CHECK(shopUrl(tag) == shop);
        CHECK(supportLinkAllowed(page) == kExternalPaymentLinks);
        CHECK(supportLinkAllowed(shop) == kExternalPaymentLinks);
        std::string upper = t;
        for (char& c : upper) c = char(std::toupper(static_cast<unsigned char>(c)));
        for (const std::string& near : {
                 page + "&x=1", page + "#top", page + "x", shop + "&utm_content=1", shop + "/", shop + "x",
                 supportPageUrl(upper), shopUrl(upper),                                       // an uppercase tag
                 "http://sculptforge-shop.fourthwall.com/?utm_source=app&utm_medium=in-app&utm_campaign=" + t, // not https
                 "https://sculptforge-shop.fourthwall.com.evil.example/?utm_source=app&utm_medium=in-app&utm_campaign=" + t,
                 "https://evil-shop.fourthwall.com/?utm_source=app&utm_medium=in-app&utm_campaign=" + t, // another host
                 "https://sculptforge-shop.fourthwall.com/?utm_source=app&utm_campaign=" + t,             // a param missing
                 "https://sculptforge-shop.fourthwall.com/?utm_medium=in-app&utm_source=app&utm_campaign=" + t, // reordered
                 "https://sculptforge-shop.fourthwall.com?utm_source=app&utm_medium=in-app&utm_campaign=" + t}) // no slash
            CHECK(!supportLinkAllowed(near));
    }
    for (const char* other : {"app-launch-d", "app-launch-", "app-launch", "app-launch-a ", " app-launch-a", "app-launch-ab"}) {
        CHECK(!supportLinkAllowed(supportPageUrl(other)));
        CHECK(!supportLinkAllowed(shopUrl(other)));
    }
    // The membership page's campaign reaches the checkout as client_reference_id: the site does that (website/motion.js).
    std::ifstream f(std::string(SF_TEST_DATA_DIR) + "/../../website/motion.js", std::ios::binary);
    const std::string motion((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    CHECK(motion.find("get(\"utm_campaign\")") != std::string::npos);
    CHECK(motion.find("url.searchParams.set(\"client_reference_id\", ref)") != std::string::npos);
}

TEST(launch_appeal_share_links_match_byte_for_byte) {
    CHECK(std::string(kShareLinkUrl) == "https://sculptforge.app/?utm_source=app-share");
    CHECK(std::string(kShareText) == "SculptForge: free, open-source 3D sculpting for Windows, macOS and Linux.");
    const std::string x = "https://x.com/intent/tweet?text=" + percentEncode(kShareText) + "&url=" + percentEncode(kShareLinkUrl);
    const std::string bsky = "https://bsky.app/intent/compose?text=" + percentEncode(std::string(kShareText) + " " + kShareLinkUrl);
    CHECK(x == kShareXUrl);
    CHECK(bsky == kShareBlueskyUrl);
    CHECK(x == "https://x.com/intent/tweet?text=SculptForge%3A%20free%2C%20open-source%203D%20sculpting%20for%20Windows%2C%20macOS%20"
               "and%20Linux.&url=https%3A%2F%2Fsculptforge.app%2F%3Futm_source%3Dapp-share");
    // The share row is no payment link: it stays in every build.
    CHECK(supportLinkAllowed(kShareXUrl) && supportLinkAllowed(kShareBlueskyUrl));
    CHECK(!supportLinkAllowed(kShareLinkUrl)); // (copied to the clipboard, never opened)
    for (const std::string& near : {x + "&via=a", x.substr(0, x.size() - 1), "https://twitter.com/intent/tweet?text=" + percentEncode(kShareText),
                                    "http://x.com/intent/tweet?text=" + x.substr(x.find("text=") + 5),
                                    "https://x.com/intent/tweet?text=" + std::string(kShareText) + "&url=" + kShareLinkUrl, // unencoded
                                    bsky + " ", "https://bsky.app/intent/compose?text=" + percentEncode(kShareText), // no link
                                    "https://bsky.app.evil.example/intent/compose?text=" + percentEncode(kShareText)}) {
        CHECK(!supportLinkAllowed(near));
    }
    // Lowercase hex would be the same link to a browser but not the same string: refused (exact strings only).
    std::string lower = kShareXUrl;
    lower.replace(lower.find("%3A"), 3, "%3a");
    CHECK(!supportLinkAllowed(lower));
}

TEST(launch_appeal_gate_variant_and_crash_skip) {
    CHECK(kLaunchAppeal);
    LaunchAppealGate g;
    CHECK(launchAppealDue(g));
    for (bool LaunchAppealGate::*field : {&LaunchAppealGate::blocked, &LaunchAppealGate::testMode, &LaunchAppealGate::noScreen,
                                           &LaunchAppealGate::crashRecent, &LaunchAppealGate::shownThisLaunch,
                                           &LaunchAppealGate::repairUpdate}) {
        LaunchAppealGate h;
        h.*field = true;
        CHECK(!launchAppealDue(h)); // a member, tests/CI, a screen-less run, after a crash, the second time in a launch, a repair update
    }
    // Members never: verified, signed in for member builds, a Studio build.
    CHECK(pleaBlockedFor(true, false, false) && pleaBlockedFor(false, true, false) && pleaBlockedFor(false, false, true));
    CHECK(pleaBlockedFor(false, false, false) == !kExternalPaymentLinks);
    // A member key verified this run counts as a member (memberByPrefs, App::pleaBlocked); a stored text alone doesn't.
    SupportCardPrefs keyed;
    keyed.memberKey = "SFMK-anything";
    CHECK(!memberByPrefs(keyed));
    keyed.memberKeyCode = "a-member";
    CHECK(memberByPrefs(keyed));
    LaunchAppealGate k;
    k.blocked = pleaBlockedFor(memberByPrefs(keyed), false, false);
    CHECK(!launchAppealDue(k));
    // The copy takes turns with the starts counted on this computer.
    CHECK(launchAppealVariant(0) == 0 && launchAppealVariant(1) == 1 && launchAppealVariant(2) == 2 && launchAppealVariant(3) == 0);
    CHECK(launchAppealVariant(-1) == 2 && launchAppealVariant(100000000) == 100000000 % 3);
    // Half an hour after a crash; an unknown time or a clock set back counts as recent; a clean exit never.
    const int64_t now = 1'800'000'000;
    CHECK(!crashRestartRecent(false, now - 60, now));
    CHECK(crashRestartRecent(true, now - 60, now));
    CHECK(crashRestartRecent(true, now - kLaunchAppealAfterCrashSeconds + 1, now));
    CHECK(!crashRestartRecent(true, now - kLaunchAppealAfterCrashSeconds, now));
    CHECK(crashRestartRecent(true, 0, now));
    CHECK(crashRestartRecent(true, now + 600, now));
    CHECK(kLaunchAppealAfterCrashSeconds == 30 * 60);
}

TEST(launch_appeal_clicks) {
    for (int v = 0; v < 3; ++v) {
        const LaunchAppealEffect close = launchAppealEffect(LaunchAppealAction::Close, v);
        CHECK(close.close && !close.url && close.tagged.empty() && !close.verify && !close.copy); // the x, Maybe later, Esc
        const LaunchAppealEffect become = launchAppealEffect(LaunchAppealAction::Become, v);
        CHECK(become.close && become.tagged == supportPageUrl(kLaunchAppealTags[v]));
        const LaunchAppealEffect shop = launchAppealEffect(LaunchAppealAction::Shop, v);
        CHECK(shop.close && shop.tagged == shopUrl(kLaunchAppealTags[v]));
        const LaunchAppealEffect member = launchAppealEffect(LaunchAppealAction::AlreadyMember, v);
        CHECK(member.close && member.verify && !member.url && member.tagged.empty());
        // Terms and the share row leave it open.
        const LaunchAppealEffect terms = launchAppealEffect(LaunchAppealAction::Terms, v);
        CHECK(!terms.close && terms.url == std::string(kTermsUrl));
        const LaunchAppealEffect copy = launchAppealEffect(LaunchAppealAction::CopyLink, v);
        CHECK(!copy.close && copy.copy && !copy.url);
        CHECK(launchAppealEffect(LaunchAppealAction::ShareX, v).url == std::string(kShareXUrl));
        CHECK(launchAppealEffect(LaunchAppealAction::ShareBluesky, v).url == std::string(kShareBlueskyUrl));
        CHECK(!launchAppealEffect(LaunchAppealAction::ShareX, v).close);
    }
}

TEST(launch_appeal_copy_is_honest) {
    // Three variants: one title, a sentence each, the same perks; no figure but the public prices, no urgency, no guilt.
    for (int v = 0; v < 3; ++v) {
        const LaunchAppealCopy& c = launchAppealCopy(v);
        CHECK(std::string(c.title) == "Help keep SculptForge going");
        CHECK(std::string(c.price) == "$5 a month or $48 a year");
        CHECK(std::string(c.chips[0]) == "Early builds" && std::string(c.chips[1]) == "Monthly feature vote" &&
              std::string(c.chips[2]) == "Requests built first");
        std::string all = std::string(c.title) + c.sentence + c.chips[0] + c.chips[1] + c.chips[2] + kLaunchAppealShareLine +
                          kLaunchAppealCloseTip;
        CHECK(all.find_first_of("0123456789$") == std::string::npos);
        for (const char* word : {"limited", "only", "hurry", "last chance", "left", "Studio", "%", "week", "month"})
            CHECK(all.find(word) == std::string::npos);
    }
    CHECK(std::string(launchAppealCopy(0).sentence) == "A small independent team builds it in the open. Members keep it going.");
    CHECK(std::string(launchAppealCopy(1).sentence) == "Free for everyone, funded by the people who use it.");
    CHECK(std::string(launchAppealCopy(2).sentence) == "Every release is free. Members make the next one possible.");
    CHECK(std::string(kLaunchAppealShareLine) == "Can't pay right now? Sharing helps too.");
}

TEST(launch_appeal_layout_and_hero_slot) {
    const AppealLayout& l = appealLayout();
    // No picture yet: the hero block shows nothing; the text blocks all show.
    CHECK(!appealShows(l, AppealBlock::Hero));
    for (AppealBlock b : {AppealBlock::Title, AppealBlock::Body, AppealBlock::Facts, AppealBlock::Buttons, AppealBlock::Share,
                          AppealBlock::Links})
        CHECK(appealShows(l, b));
    AppealLayout fewer = l;
    fewer.blocks[2] = AppealBlock::Facts, fewer.blockCount = 3; // (Hero, Title, Facts: a block dropped is one line)
    CHECK(!appealShows(fewer, AppealBlock::Body) && appealShows(fewer, AppealBlock::Facts));
    // The hero: a PNG of at most 300 KB.
    std::vector<unsigned char> png = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n', 0, 0, 0, 13};
    CHECK(appealHeroUsable(png.data(), png.size()));
    AppealLayout withHero = l;
    withHero.heroes[0].bytes = png.data(), withHero.heroes[0].size = png.size();
    CHECK(appealShows(withHero, AppealBlock::Hero, 0));
    CHECK(!appealShows(withHero, AppealBlock::Hero, 1)); // (each picture on its own: the other has none)
    png.resize(kAppealHeroMaxBytes + 1);
    CHECK(!appealHeroUsable(png.data(), png.size()));
    const unsigned char jpeg[] = {0xFF, 0xD8, 0xFF, 0xE0, 0, 0x10, 'J', 'F', 'I', 'F'};
    CHECK(!appealHeroUsable(jpeg, sizeof jpeg));
    CHECK(!appealHeroUsable(nullptr, 0));
    CHECK(kAppealHeroMaxBytes == 300 * 1024);
}

TEST(launch_appeal_heroes_take_turns_per_launch) {
    // The silver lion first (never shown yet), then the Cyclops, then the lion again: one flip per launch it opens in.
    CHECK(kAppealHeroCount == 2);
    CHECK(nextAppealHero(-1) == 0);
    CHECK(nextAppealHero(0) == 1);
    CHECK(nextAppealHero(1) == 0);
    CHECK(nextAppealHero(7) == 0 && nextAppealHero(-5) == 0); // (a damaged pref: the lion)
    int last = -1;
    for (int launch = 0; launch < 6; ++launch) {
        const int hero = nextAppealHero(last);
        CHECK(hero == launch % 2);
        last = hero;
    }
    // The credit is on fxrtst's picture only, word for word (their consent covers this panel).
    CHECK(std::string(kCyclopsCaption) == "Cyclops by fxrtst");
    const AppealLayout& l = appealLayout();
    CHECK(!l.heroes[0].caption && !l.heroes[1].caption); // (the app sets the pictures and the credit; tests see none)
}
