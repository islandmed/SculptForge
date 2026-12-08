#!/usr/bin/env python3
# SculptForge - open source digital sculpting
# SPDX-License-Identifier: GPL-3.0-or-later
"""The store changelog of one release: fastlane/metadata/android/en-US/changelogs/<versionCode>.txt.

  fastlane_changelog.py 0.15.5          write the file (version code as scripts/android-build.sh: 0.15.5 -> 15005)
  fastlane_changelog.py 0.15.5 --check  fail if the file is missing or differs from what would be written

The store shows at most 500 characters, and most of a release's CHANGELOG.md is desktop news, so the file holds the first
sentence of every entry that names Android (markdown removed), then a line for the rest, so the store never shows half a word.
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
LIMIT = 500


def version_code(version):
    major, minor, patch = (int(p) for p in version.split("."))
    return major * 1000000 + minor * 1000 + patch


def section(version):
    text = (ROOT / "CHANGELOG.md").read_text(encoding="utf-8")
    m = re.search(rf"^## \[{re.escape(version)}\][^\n]*\n(.*?)(?=^## \[|\Z)", text, re.M | re.S)
    if not m:
        sys.exit(f"CHANGELOG.md has no section for {version}")
    return re.sub(r"\s*<!--.*?-->", "", m.group(1), flags=re.S)  # <!-- queue: ID --> tokens are for the release's ship-sync step


def plain(md):
    items, cur = [], None
    for line in md.splitlines():
        if line.startswith("- "):
            cur = [line[2:].strip()]
            items.append(cur)
        elif line.startswith("  ") and cur is not None:
            cur.append(line.strip())
    out = []
    for parts in items:
        s = " ".join(parts)
        s = re.sub(r"\*\*([^*]+)\*\*", r"\1", s)
        s = re.sub(r"`([^`]*)`", r"\1", s)
        s = re.sub(r"\[([^\]]*)\]\([^)]*\)", r"\1", s)
        s = s.replace(" > ", " - ").replace(">", " ").replace("<", " ")  # (Play refuses angle brackets in release notes)
        s = re.sub(r"\s*(Thanks|Reported by) @?\S+\.?$", "", s).strip()
        out.append(s)
    return out


def changelog(version):
    chosen, used = [], 0
    for item in (i for i in plain(section(version)) if "Android" in i):
        first = re.split(r"(?<=[.:!?])\s", item, maxsplit=1)[0].rstrip(":")
        line = "• " + first
        if used + len(line) + 1 > LIMIT:
            break
        chosen.append(line)
        used += len(line) + 1
    chosen.append(f"• Everything in SculptForge {version}: the full list is at sculptforge.app/guide/whats-new.html")
    return "\n".join(chosen) + "\n"


def main(argv):
    if not argv or not re.fullmatch(r"\d+\.\d+\.\d+", argv[0]):
        sys.exit(__doc__)
    path = ROOT / "fastlane/metadata/android/en-US/changelogs" / f"{version_code(argv[0])}.txt"
    want = changelog(argv[0])
    if "--check" in argv[1:]:
        if not path.exists() or path.read_text(encoding="utf-8") != want:
            sys.exit(f"{path.relative_to(ROOT)} is missing or out of date: run tools/android/fastlane_changelog.py {argv[0]}")
        return
    path.write_text(want, encoding="utf-8")
    print(path.relative_to(ROOT))


if __name__ == "__main__":
    main(sys.argv[1:])
