#!/usr/bin/env python3
# SculptForge - open source digital sculpting
# SPDX-License-Identifier: GPL-3.0-or-later
"""Checks that what a release says up front names only what the release carries (release.sh steps stage and check).

    tools/release/notes_names.py X.Y.Z [--launch FILE] [--highlights FILE] [--close close-on-release.tsv]
    tools/release/notes_names.py --self-test

The release's own notes are the truth: its CHANGELOG.md section and its docs/guide/whats-new.md section. The launch
headline (state/launch/X.Y.Z.json "line": the GitHub release's first line), the README's "New in X.Y.Z" line and the
HIGHLIGHTS lines (update feed, Discord) may only name an issue (#123) or a capitalised product word (Voxel Remesh, Tube,
PBR) that those notes name too. 0.13.1: a fix pulled after the headline was written still led the release and the
README. Exit 1 lists each one, so a pulled fix stops the release instead of being announced.
The launch kit's line, tagline, post and post_x also name only **bold features** and platforms (Android, iPad ...) that the
CHANGELOG section carries (0.16.5: Target Quads down to 16 was announced, its note had no `added:`).
"""
import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
# Capitalised words any line may use: the product, sentence starts the regex can't see, and plain English.
ALLOWED = {"SculptForge", "I", "Members", "Android", "Windows", "Linux", "macOS"}


def section(text, start, stop):
    """The lines from START (a regex for the section heading) to the next STOP heading."""
    m = re.search(start, text, re.M)
    if not m:
        return ""
    rest = text[m.end():]
    n = re.search(stop, rest, re.M)
    return rest[: n.start()] if n else rest


def truth(version, root=ROOT):
    v = re.escape(version)
    cl = (root / "CHANGELOG.md").read_text(encoding="utf-8")
    wn = (root / "docs/guide/whats-new.md").read_text(encoding="utf-8")
    return section(cl, rf"^## \[{v}\]", r"^## \[") + "\n" + section(wn, rf"^## Version {v}\s*$", r"^## Version ")


def readme_line(version, root=ROOT):
    p = root / "README.md"
    if not p.exists():
        return ""
    m = re.search(rf"New in {re.escape(version)}:</strong>(.*)", p.read_text(encoding="utf-8"))
    return re.sub(r"<[^>]+>|\(.*?\)", " ", m.group(1)) if m else ""


def names(text):
    """Issue refs and capitalised words, but for the one word that starts the text or a sentence. Only that first word:
    "Voxel Remesh keeps..." still names Remesh, and a name after a colon counts (0.13.2: a stale headline that began
    "Voxel Remesh ...: Clay strokes ..." passed the first version of this check)."""
    refs = set(re.findall(r"#\d+", text))
    words = set()
    for m in re.finditer(r"(?<![A-Za-z0-9])[A-Z][A-Za-z0-9+]*(?:[- ][A-Z][A-Za-z0-9+]*)*", text):
        before = text[: m.start()].rstrip()
        parts = [w for w in re.split(r"[- ]", m.group(0)) if w]
        if not before or before[-1] in ".!?*\"(":
            parts = parts[1:]
        words.update(w for w in parts if w not in ALLOWED)
    return refs, words


def problems(version, texts, root=ROOT):
    t = truth(version, root)
    if not t.strip():
        return []  # no notes yet (before the bump): nothing to hold the lines to
    out = []
    for where, text in texts:
        refs, words = names(text)
        for r in sorted(refs):
            if not re.search(re.escape(r) + r"\b", t):
                out.append(f"{where} names {r}, which the {version} notes don't")
        for w in sorted(words):
            if not re.search(rf"\b{re.escape(w)}\b", t):
                out.append(f"{where} names \"{w}\", which the {version} notes don't")
    return out


# Platforms a launch text may claim beyond the desktop trio (Windows, Mac, Linux: every release ships there).
LAUNCH_PLATFORMS = ("Android", "iPad", "iPhone", "iOS", "tablet", "phone")
LAUNCH_FIELDS = ("line", "tagline", "post", "post_x")


def stem(w):
    w = w.lower()
    for suf in ("ing", "ed", "es", "s"):
        if w.endswith(suf) and len(w) - len(suf) >= 3:
            return w[: -len(suf)]
    return w


def launch_problems(version, launch, root=ROOT):
    """The launch kit (state/launch/X.Y.Z.json line, tagline, post, post_x) may only name what the version's CHANGELOG section
    carries: its **bold names** and the platforms it claims (Android, iPad ...). 0.16.5: the kit announced Target Quads down to 16,
    a change whose note had no `added:`, so the CHANGELOG never named it. No section yet (before the bump): no verdict."""
    cl = (root / "CHANGELOG.md").read_text(encoding="utf-8")
    sec = section(cl, rf"^## \[{re.escape(version)}\]", r"^## \[")
    if not sec.strip() or not isinstance(launch, dict):
        return []
    have = {stem(w) for w in re.findall(r"[A-Za-z0-9]+", sec)}
    out = []
    for field in LAUNCH_FIELDS:
        text = launch.get(field)
        if not isinstance(text, str):
            continue
        for name in re.findall(r"\*\*(.+?)\*\*", text):
            if not all(stem(w) in have for w in re.findall(r"[A-Za-z0-9]+", name)):
                out.append(f"the launch kit's {field} names \"{name}\", which the {version} CHANGELOG section doesn't")
        for plat in LAUNCH_PLATFORMS:
            if re.search(rf"\b{plat}\b", text, re.I) and not re.search(rf"\b{plat}\b", sec, re.I):
                out.append(f"the launch kit's {field} claims {plat}, which the {version} CHANGELOG section doesn't name")
    return out


def unnamed_closes(version, tsv, root=ROOT):
    """close-on-release rows for VERSION ("#N<TAB>X.Y.Z<TAB>branch") whose #N the version's CHANGELOG section doesn't name:
    the timer closes an issue only when the tag's CHANGELOG names it (0.13.5: #218's line had no "(#218)", so it stayed
    open). No CHANGELOG section yet (before the bump): no verdict."""
    cl = (root / "CHANGELOG.md").read_text(encoding="utf-8")
    sec = section(cl, rf"^## \[{re.escape(version)}\]", r"^## \[")
    if not sec.strip() or not Path(tsv).is_file():
        return []
    out = []
    for line in Path(tsv).read_text(encoding="utf-8").splitlines():
        cols = line.split("\t")
        if len(cols) >= 2 and cols[1].strip() == version and re.fullmatch(r"#\d+", cols[0].strip()):
            n = cols[0].strip()
            if not re.search(re.escape(n) + r"\b", sec):
                out.append(f"close-on-release closes {n} with {version} ({cols[2].strip() if len(cols) > 2 else '?'}), "
                           f"but the {version} CHANGELOG doesn't name {n}: add \"({n})\" to its line, or move the row on")
    return out


def main(argv):
    if argv[1:] == ["--self-test"]:
        return self_test()
    version = argv[1]
    launch = highlights = kit = None
    if "--launch" in argv:
        launch = argv[argv.index("--launch") + 1]
    if "--highlights" in argv:
        highlights = argv[argv.index("--highlights") + 1]
    texts = []
    if launch and Path(launch).is_file():
        try:
            kit = json.loads(Path(launch).read_text())
            texts.append(("the launch headline", str(kit["line"])))
        except (ValueError, KeyError, TypeError):
            kit = None
    r = readme_line(version)
    if r.strip():
        texts.append(("README's New in line", r))
    if highlights and Path(highlights).is_file():
        for i, line in enumerate(l for l in Path(highlights).read_text(encoding="utf-8").splitlines() if l.strip()):
            texts.append((f"HIGHLIGHTS line {i + 1}", line))
    out = problems(version, texts) + launch_problems(version, kit)
    if "--close" in argv:
        out += unnamed_closes(version, argv[argv.index("--close") + 1])
    for p in out:
        print(p)
    return 1 if out else 0


def self_test():
    import tempfile
    with tempfile.TemporaryDirectory() as d:
        root = Path(d)
        (root / "docs/guide").mkdir(parents=True)
        (root / "CHANGELOG.md").write_text(
            "## [Unreleased]\n\n## [9.0.1] - 2026-01-01\n\n### Fixed\n- Moving Tube points (Fixes #215) closed the app.\n\n"
            "## [9.0.0] - 2025-12-01\n\n- **Voxel Remesh** keeps Clay smooth (#193).\n")
        (root / "docs/guide/whats-new.md").write_text(
            "## Version 9.0.1\n\ntagline: Long Tubes edit without crashing.\n\n## Version 9.0.0\n\n- Voxel Remesh.\n")
        # the 0.13.1 case: a pulled fix in the headline
        bad = problems("9.0.1", [("the launch headline",
                                  "Moving the points of a long Tube no longer closes the app, and Clay strokes stay smooth after a Voxel Remesh")], root)
        assert any('"Voxel"' in p for p in bad) and any('"Remesh"' in p for p in bad) and any('"Clay"' in p for p in bad), bad
        assert not any('"Tube"' in p for p in bad), bad
        assert problems("9.0.1", [("x", "Fixes #193 and the Tube crash")], root), "an issue of another version passed"
        assert not problems("9.0.1", [("x", "Moving the points of a long Tube no longer closes the app (#215)")], root)
        # sentence starts and the allowed words are not names
        assert not problems("9.0.1", [("x", "Long Tubes edit. Windows and SculptForge: moving points")], root)
        assert not problems("9.0.1", [("x", "Recommended 3D models and the Tube")], root), "a capital inside 3D counted"
        # the 0.13.2 case: a stale headline whose names start the line or follow a colon
        bad = problems("9.0.1", [("x", "Voxel Remesh keeps your sculpt smooth: Clay strokes no longer come out grainy")], root)
        assert any('"Remesh"' in p for p in bad) and any('"Clay"' in p for p in bad), bad
        # close-on-release rows: #215 is named in 9.0.1's notes, #218 is not; other versions don't count
        tsv = root / "close.tsv"
        tsv.write_text("#215\t9.0.1\tfix/tube\n#218\t9.0.1\tchore/blender\n#193\t9.0.0\tfix/remesh\n")
        miss = unnamed_closes("9.0.1", tsv, root)
        assert len(miss) == 1 and "#218" in miss[0] and "#215" not in miss[0], miss
        assert unnamed_closes("9.9.9", tsv, root) == [], "a version with no CHANGELOG section gave a verdict"
        # the 0.16.5 case: the kit announces a bold feature and a platform the CHANGELOG section never named
        kit = {"line": "Dissolve", "post": "9.0.1 is out: **Moving Tube points** no longer crash, and **Target Quads** goes down to 16.",
               "post_x": "9.0.1 on Android: fewer crashes", "tagline": "Long Tubes edit without crashing."}
        bad = launch_problems("9.0.1", kit, root)
        assert len(bad) == 2 and any("Target Quads" in p and "post " in p for p in bad) and any("Android" in p for p in bad), bad
        assert not any("Moving Tube points" in p for p in bad), bad
        good = {"post": "9.0.1 is out: **Moving Tube points** no longer crash, on Windows, Mac and Linux.", "post_x": "9.0.1: Tube crash fixed"}
        assert launch_problems("9.0.1", good, root) == []
        assert launch_problems("9.9.9", kit, root) == [], "a version with no CHANGELOG section gave a verdict"
        # no notes for the version yet: no verdict
        assert problems("9.9.9", [("x", "Voxel Remesh")], root) == []
    print("notes_names: ok")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
