// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// app/Support.h in a build without external payment links (CMake SCULPTFORGE_EXTERNAL_PAYMENT_LINKS OFF: a Play or App
// Store build, which must use the store's billing). Built on its own with SF_EXTERNAL_PAYMENT_LINKS=0 whatever the
// build's option (CMakeLists.txt: the no_payment_links test): no membership ask, no checkout, membership-page or shop
// link; the terms and the share row stay.
#include "TestHarness.h"

#include "app/Support.h"

#include <string>

using namespace sf;

TEST(store_build_refuses_payment_links) {
    CHECK(!kExternalPaymentLinks);
    CHECK(!kSiteMembershipShown); // (every call site: tests/store_build/check_site_membership.py)
    for (const char* url : {kSupportUrlMember, kSupportUrlMemberYearly, kStudioPageUrl}) CHECK(!supportLinkAllowed(url));
    CHECK(!supportLinkAllowed(supportPageUrl(kSupportSourceTag)));
    for (const char* tag : kLaunchAppealTags) {
        CHECK(!supportLinkAllowed(supportPageUrl(tag)));
        CHECK(!supportLinkAllowed(shopUrl(tag)));
    }
    // What stays: the terms and the share row.
    CHECK(supportLinkAllowed(kTermsUrl));
    CHECK(supportLinkAllowed(kShareXUrl) && supportLinkAllowed(kShareBlueskyUrl));
}

TEST(store_build_blocks_every_membership_ask) {
    // No one sees a membership ask: not the cards, the appeal or What's New's line (App::pleaBlocked).
    CHECK(pleaBlockedFor(false, false, false));
    SupportCardPrefs p; // (no member key either: a junk one counts as none)
    restoreMemberKey(p, "SFMK-junk", 331);
    CHECK(!memberByPrefs(p) && pleaBlockedFor(memberByPrefs(p), false, false));
    LaunchAppealGate g;
    g.blocked = pleaBlockedFor(false, false, false);
    CHECK(!launchAppealDue(g));
}
