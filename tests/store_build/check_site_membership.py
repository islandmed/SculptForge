#!/usr/bin/env python3
# SculptForge - open source digital sculpting
# SPDX-License-Identifier: GPL-3.0-or-later
"""A store build never shows or names the website's membership (app/Support.h kSiteMembershipShown; Google Play's payments
policy: no way to pay outside the store, no mention of one). Every place in src/app that opens or shows it must be behind
kSiteMembershipShown (on the line or in the 12 lines above), or be listed in ALLOWED below with the reason it can't show in
a store build. A new call site without either fails (ctest store_site_membership).

    tests/store_build/check_site_membership.py [ROOT]
"""
import re
import sys
from pathlib import Path

ROOT = Path(sys.argv[1]) if len(sys.argv) > 1 else Path(__file__).resolve().parents[2]
# What opens or shows the website's membership.
PATTERN = re.compile(r'openSupportPage\(|drawSupportPrefs\(\)|drawMemberKeyField\(|\bkSupportUrl\b|supportPageUrl\(|shopUrl\(|'
                     r'kSupportUrlMember|kStudioPageUrl|help\.support|Members get early builds|See memberships|ever paywalled')
GUARD = "kSiteMembershipShown"
WINDOW = 12
# (file, text on the line): why it never shows in a store build.
ALLOWED = [
    ("PanelSupport.cpp", "Each only opens kSupportUrl", "a comment"),
    ("PanelSupport.cpp", "void App::openSupportPage(", "the definition: returns at once without external payment links"),
    ("PanelSupport.cpp", "supportPageUrl(source)", "inside openSupportPage, after that return"),
    ("PanelSupportCard.cpp", "void App::drawSupportPrefs()", "the definition; its only caller is guarded (Palettes.cpp)"),
    ("PanelSupportCard.cpp", "void App::drawMemberKeyField(", "the definition; called from drawSupportPrefs only"),
    ("PanelSupportCard.cpp", "drawMemberKeyField(\"prefs\")", "inside drawSupportPrefs"),
    ("PanelSupportCard.cpp", "kSupportUrlMemberYearly[0]", "the full card: showSupportCard refuses it in a store build"),
    ("PanelSupportCard.cpp", "supportPageUrl(kSupportSourceTag)", "the full card, as above"),
    ("PanelSupportCard.cpp", "openSupportPage(\"support-card\")", "the small card: pleaBlocked is always true there"),
    ("PanelSupportCard.cpp", "openSupportPage(\"in-app-appeal\")", "the appeal card: pleaBlocked, as above"),
    ("PanelSupportCard.cpp", "openSupportPage(\"topbar-heart\")", "drawSupportHeart's website branch (storeBuild false)"),
    ("PanelSupportCard.cpp", "\"Get a quote##card.studio\", kStudioPageUrl", "the full card's table: showSupportCard refuses it"),
    ("PanelSupportCard.cpp", "drawMemberKeyField(\"member_card\")", "the small member card: pleaBlocked is always true there"),
    ("WhatsNewPopup.cpp", "openSupportPage(\"whats-new\")", "set only inside the guarded member note"),
    ("PanelSupportCard.cpp", "nothing in the desktop app is ever paywalled", "the full card (drawSupportCard): showSupportCard refuses it in a store build"),
    ("PanelSupportCard.cpp", "Nothing in the desktop app is ever paywalled", "the small member card: memberMoment needs pleaBlocked false"),
    ("UserGuide.cpp", "app.openSupportPage(\"whats-new\")", "inside the guarded end of What's New, 14 lines up"),
]


# While a members-only store build's gate is closed, nothing from outside may change the scene (cto 12-06): each of these
# pollers runs only behind `outsideIn` (!storeGateBlocking()), in both of App.cpp's loops (interactive and --ui-test).
OUTSIDE_POLLERS = ["pollBrushRequest", "pollGenerator", "pollUnreal", "pollBridge", "pollBlender", "pollUsdWatch", "pollMaya",
                   "pollMax", "pollPhone", "pollAiLink"]


def check_pollers(problems):
    text = (ROOT / "src" / "app" / "App.cpp").read_text(encoding="utf-8")
    for name in OUTSIDE_POLLERS:
        calls = re.findall(r"^[ \t]*(.*)\b" + name + r"\(\);", text, re.M)
        if not calls:
            problems.append(f"App.cpp: {name}() is never called (update OUTSIDE_POLLERS)")
        for prefix in calls:
            if "outsideIn" not in prefix:
                problems.append(f"App.cpp: {name}() runs without `if (outsideIn)`: it could change the scene behind a closed gate")


# Overlays that take their taps in their own event handlers (after App::storeGateEvent) must wait while the gate blocks,
# or they show under it and can't be put away (the tier card on a Pixel 10, 12-05).
OVERLAY_WAITS = [("PanelHardwareTier.cpp", "bool App::tierCardCovered() const"),
                 ("WhatsNewPopup.cpp", "bool App::whatsNewEvent("), ("WhatsNewPopup.cpp", "void App::drawWhatsNew() {")]


def check_overlays(problems):
    for name, head in OVERLAY_WAITS:
        text = (ROOT / "src" / "app" / name).read_text(encoding="utf-8")
        at = text.find(head)
        body = text[at:at + 400] if at >= 0 else ""
        if "storeGateBlocking()" not in body:
            problems.append(f"{name}: {head} doesn't wait for a closed store gate (storeGateBlocking())")


def main():
    problems = []
    check_pollers(problems)
    check_overlays(problems)
    used = set()
    for path in sorted((ROOT / "src" / "app").glob("*.cpp")):
        if path.name.startswith("I18n"):
            continue
        lines = path.read_text(encoding="utf-8").splitlines()
        for i, line in enumerate(lines):
            if not PATTERN.search(line):
                continue
            if any(GUARD in l for l in lines[max(0, i - WINDOW):i + 1]):
                continue
            hit = next((k for k, a in enumerate(ALLOWED) if a[0] == path.name and a[1] in line), None)
            if hit is not None:
                used.add(hit)
                continue
            problems.append(f"{path.name}:{i + 1}: shows the website's membership without {GUARD}: {line.strip()}")
    for k, a in enumerate(ALLOWED):
        if k not in used:
            problems.append(f"ALLOWED entry no longer matches (remove it): {a[0]}: {a[1]}")
    for p in problems:
        print(p)
    if problems:
        return 1
    print("store builds: every website-membership call site is guarded or explained")
    return 0


if __name__ == "__main__":
    sys.exit(main())
