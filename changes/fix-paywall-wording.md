---
changed: The membership card and its small member card now say "nothing in the desktop app is ever paywalled" and "every desktop release stays free", in every language, so the wording is right for the iPad and phone apps coming soon for members.
testers:
  - Desktop, Help > Support SculptForge: the card text reads "nothing in the desktop app is ever paywalled"; no other line changes.
---
Wording only. PanelSupportCard.cpp (full card, phone sheet, small member card) and the ten I18n tables; the phone sheet's title no longer says "open source"; tests/store_build/check_site_membership.py follows the new text. Site, README and guide already said "desktop app".
