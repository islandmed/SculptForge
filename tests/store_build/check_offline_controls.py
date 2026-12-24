#!/usr/bin/env python3
# SculptForge - open source digital sculpting
# SPDX-License-Identifier: GPL-3.0-or-later
"""An Android store build has no INTERNET permission (android/app/src/store/AndroidManifest.xml), so no control may ask the
network. Its update check is off with it (SCULPTFORGE_ANDROID_UPDATE_CHECK=OFF, the same switch of scripts/android-build.sh
--store), and "Check for updates" must be gone from the Help menu and Preferences > Updates, not left to fail. This checks the
action is registered, and its button drawn, only `#if SF_UPDATE_CHECK || !defined(__ANDROID__)`.

    tests/store_build/check_offline_controls.py [ROOT]
"""
import sys
from pathlib import Path

ROOT = Path(sys.argv[1]) if len(sys.argv) > 1 else Path(__file__).resolve().parents[2]
GUARD = "#if SF_UPDATE_CHECK || !defined(__ANDROID__)"
SITES = [("src/app/Config.cpp", 'add("help.check_updates"'), ("src/app/PanelProject.cpp", 'ui::ActionButton(*this, "help.check_updates"')]
bad = []
for rel, text in SITES:
    lines = (ROOT / rel).read_text(encoding="utf-8").split("\n")
    hits = [i for i, l in enumerate(lines) if text in l]
    if not hits:
        bad.append(f"{rel}: '{text}' not found (update this check if it moved)")
    for i in hits:
        if not any(GUARD in l for l in lines[max(0, i - 3):i]):
            bad.append(f"{rel}:{i + 1}: '{text}' is not behind '{GUARD}' (an offline Android store build would show a control that can't work)")
manifest = (ROOT / "android/app/src/store/AndroidManifest.xml").read_text(encoding="utf-8")
if 'android.permission.INTERNET" tools:node="remove"' not in manifest:
    bad.append("android/app/src/store/AndroidManifest.xml no longer removes INTERNET: the store build's offline promise changed (an owner call)")
for b in bad:
    print("FAIL:", b)
sys.exit(1 if bad else 0)
