#!/usr/bin/env python3
# SculptForge - open source digital sculpting
# SPDX-License-Identifier: GPL-3.0-or-later
"""tools/android/fastlane_changelog.py: an "Android: ..." CHANGELOG entry keeps the text after its label (0.15.8 shipped three bare
"• Android" lines), and a note line that is only a label fails the check instead of reaching the store."""
import importlib.util
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
spec = importlib.util.spec_from_file_location("fastlane_changelog", ROOT / "tools" / "android" / "fastlane_changelog.py")
fc = importlib.util.module_from_spec(spec)
spec.loader.exec_module(fc)

CHANGELOG = """# Changelog

## [9.9.9] - 2026-12-08

- **Android: member sign-in**: members sign in with the code from their welcome mail. More detail here.
- **Android: Google Play only**: the site says Android is on Google Play for members.
- Booleans keep their quads again, and the Android build opens glTF with colour. Thanks @someone.
- Desktop only change.

## [9.9.8] - 2026-12-01

- Older.
"""


def main():
    fails = []

    def expect(name, ok):
        if not ok:
            fails.append(name)

    tmp = Path(tempfile.mkdtemp(prefix="fastlane-test."))
    (tmp / "CHANGELOG.md").write_text(CHANGELOG, encoding="utf-8")
    fc.ROOT = tmp
    text = fc.changelog("9.9.9")
    lines = text.splitlines()
    expect("label dropped, text kept", "• Member sign-in" in lines and "• Google Play only" in lines)
    expect("no bare Android line", "• Android" not in lines and not any(fc.label_only(l) for l in lines))
    expect("unlabelled entry kept", "• Booleans keep their quads again, and the Android build opens glTF with colour." in lines)
    expect("desktop entry left out", not any("Desktop only" in l for l in lines))
    expect("closing line", lines[-1].startswith("• Everything in SculptForge 9.9.9"))

    for bad in ("• Android", "• Android:", "•", "• ", "• Play:"):
        expect(f"label-only {bad!r}", fc.label_only(bad))
    for good in ("• Android build opens glTF", "• Member sign-in"):
        expect(f"text line {good!r}", not fc.label_only(good))

    try:
        fc.lint("• Android\n• Fine line\n", "x")
        expect("lint fails on a bare label", False)
    except SystemExit as e:
        expect("lint names the line", "• Android" in str(e))

    for f in fails:
        print("FAIL", f)
    print("android_fastlane_changelog: " + ("FAILED" if fails else "ok"))
    return 1 if fails else 0


if __name__ == "__main__":
    raise SystemExit(main())
