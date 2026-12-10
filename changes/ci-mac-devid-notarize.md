---
tour: none (CI only)
changed: **macOS**: the release process can now sign the .dmg with a Developer ID certificate, have Apple notarize it and staple the result, so macOS opens it without the "unidentified developer" warning. It switches on with the next release made after the signing certificate is in place; until then the .dmg is signed ad-hoc as before.
---
Release workflow only (.github/workflows/release.yml job mac-sign, packaging/macos/entitlements.plist, tools/release/verify_staged.py --replace-dmg,
check_workflows.py). Dormant until the Developer ID secrets are added to the `release` environment: without MAC_DEVID_P12_B64 every step but the gate
is skipped and publish ships the packages exactly as before. Nothing for users until then; the release that first runs with the secrets adds the
public line (the macOS .dmg opens without the "unidentified developer" warning).
