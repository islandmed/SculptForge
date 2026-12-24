#!/usr/bin/env python3
# SculptForge - open source digital sculpting
# SPDX-License-Identifier: GPL-3.0-or-later
"""The store changelog of one release: fastlane/metadata/android/en-US/changelogs/<versionCode>.txt.

  fastlane_changelog.py 0.15.5          write the file (version code as scripts/android-build.sh: 0.15.5 -> 15005)
  fastlane_changelog.py 0.15.5 --check  fail if the file is missing or differs from what would be written
  fastlane_changelog.py 0.15.5 --lint   fail if a note line (generated, and the committed file if any) is only a label (release.sh runs it)

The store shows at most 500 characters, and most of a release's CHANGELOG.md is desktop news, so the file holds the first
sentence of every entry that names Android (markdown removed, a leading "Android:" label dropped), then a line for the rest, so the
store never shows half a word.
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


LABEL = re.compile(r"^(?:Android|Google Play|Play)\s*:\s*", re.I)


def first_sentence(item):
    """The entry's first sentence. A leading "Android:" label is dropped, never the text after it (0.15.8: three bare "• Android" lines)."""
    item = LABEL.sub("", item)
    first = re.split(r"(?<=[.:!?])\s", item, maxsplit=1)[0].rstrip(":")
    return first[:1].upper() + first[1:]


def label_only(line):
    """A note line that says nothing: empty, or just a label such as "Android" or "Android:"."""
    return re.fullmatch(r"(?:Android|Google Play|Play|Everything|Fixed|Added|Changed)?\s*:?", line.removeprefix("•").strip(), re.I) is not None


def lint(text, name):
    bad = [l for l in text.splitlines() if label_only(l)]
    if bad:
        sys.exit(f"{name}: note line(s) with no text after the label: {bad}")


def changelog(version):
    chosen, used = [], 0
    for item in (i for i in plain(section(version)) if "Android" in i):
        line = "• " + first_sentence(item)
        if used + len(line) + 1 > LIMIT:
            break
        chosen.append(line)
        used += len(line) + 1
    chosen.append(f"• Everything in SculptForge {version}: the full list is at sculptforge.app/guide/whats-new.html")
    text = "\n".join(chosen) + "\n"
    lint(text, f"the notes for {version}")
    return text


def main(argv):
    if not argv or not re.fullmatch(r"\d+\.\d+\.\d+", argv[0]):
        sys.exit(__doc__)
    path = ROOT / "fastlane/metadata/android/en-US/changelogs" / f"{version_code(argv[0])}.txt"
    want = changelog(argv[0])  # (fails on a label-only line)
    if "--lint" in argv[1:]:
        if path.exists():
            lint(path.read_text(encoding="utf-8"), str(path.relative_to(ROOT)))
        return
    if "--check" in argv[1:]:
        if not path.exists() or path.read_text(encoding="utf-8") != want:
            sys.exit(f"{path.relative_to(ROOT)} is missing or out of date: run tools/android/fastlane_changelog.py {argv[0]}")
        return
    path.parent.mkdir(parents=True, exist_ok=True)
    with open(path, "w", encoding="utf-8", newline="\n") as f:  # (LF on Windows too: the store file and release.sh --check; Path.write_text(newline=) is 3.10+)
        f.write(want)
    print(path.relative_to(ROOT))


if __name__ == "__main__":
    main(sys.argv[1:])
