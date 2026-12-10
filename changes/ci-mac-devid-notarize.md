---
tour: none (CI only)
testers:
  - macOS, only after the signing secrets are in the release environment: download the release .dmg on a Mac that never ran SculptForge and open it from the browser download; no "unidentified developer" or "cannot verify" warning, and spctl -a -vvv -t install on the .dmg says "Notarized Developer ID".
---
Release workflow only (.github/workflows/release.yml job mac-sign, packaging/macos/entitlements.plist, tools/release/verify_staged.py --replace-dmg, check_workflows.py).
Dormant until the Developer ID secrets exist in the `release` environment, so there is deliberately no CHANGELOG line: the release that first runs with them adds it.
