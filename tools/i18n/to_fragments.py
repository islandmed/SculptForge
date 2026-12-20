#!/usr/bin/env python3
# SculptForge - open source digital sculpting
# SPDX-License-Identifier: GPL-3.0-or-later
"""Moves a branch's translation edits from the old one-table-per-language layout (all entries in
src/app/I18n<Language>.cpp) into the fragments (src/app/i18n/<lang>/*.inc, README there).

A branch started before the split conflicts in every I18n<Language>.cpp when it merges main. Resolve with:

    git merge origin/main                               # conflicts in src/app/I18n*.cpp
    git checkout --theirs src/app/I18n[A-Z]*.cpp         # main's version: the array includes the fragments
    tools/i18n/to_fragments.py --name <feature>          # your edits, base..HEAD, into the fragments
    tools/i18n/coverage.py --check && git add -A src/app && git commit

Lines the branch added to a table go to src/app/i18n/<lang>/<feature>.inc (appended if it exists); lines it removed or
changed are taken out of the fragment that holds them now. --base and --tip default to the merge in progress
(merge-base of HEAD and MERGE_HEAD, and HEAD); give them to replay any range (a new branch from main: --base the old
branch's fork point, --tip the old branch); --repo when the script runs from a copy outside the checkout. Nothing is written if a removed block isn't found exactly once.
"""
import argparse
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
LANGS = {"es": "Spanish", "zh-TW": "TraditionalChinese", "zh-CN": "SimplifiedChinese", "ja": "Japanese", "it": "Italian",
         "pt-BR": "BrazilianPortuguese", "fr": "French", "de": "German", "ru": "Russian", "ko": "Korean"}
HUNK = re.compile(r"^@@ -(\d+)(?:,(\d+))? \+(\d+)(?:,(\d+))? @@")


def git(*args):
    return subprocess.run(["git", "-C", str(ROOT), *args], check=True, capture_output=True, text=True).stdout


def array_range(text):
    """First and last 1-based line numbers inside the table's `constexpr Entry k...[] = {` ... `};`, or None."""
    lines = text.splitlines()
    for i, line in enumerate(lines):
        if re.match(r"^constexpr Entry k\w+\[\] = \{$", line):
            for j in range(i + 1, len(lines)):
                if lines[j] == "};":
                    return i + 2, j
    return None


def blocks(base, tip, path):
    """The (removed, added) runs of table lines between two commits of an old-layout table file."""
    try:
        old = git("show", f"{base}:{path}")
        new = git("show", f"{tip}:{path}")
    except subprocess.CalledProcessError:
        return [], []
    old_in, new_in = array_range(old), array_range(new)
    if not old_in or not new_in:
        return [], []
    removed, added, outside = [], [], 0
    hunk_old = hunk_new = 0
    for line in git("diff", "-U0", "--no-color", base, tip, "--", path).splitlines():
        if m := HUNK.match(line):
            hunk_old, hunk_new = int(m.group(1)), int(m.group(3))
            removed.append([]), added.append([])
        elif line.startswith("-") and not line.startswith("---"):
            if old_in[0] <= hunk_old <= old_in[1]:
                removed[-1].append(line[1:] + "\n")
            else:
                outside += 1
            hunk_old += 1
        elif line.startswith("+") and not line.startswith("+++"):
            if new_in[0] <= hunk_new <= new_in[1]:
                added[-1].append(line[1:] + "\n")
            else:
                outside += 1
            hunk_new += 1
    if outside:
        print(f"{path}: {outside} changed line(s) outside the table (header comments?) not carried over", file=sys.stderr)
    return [b for b in removed if b], [b for b in added if b]


def entries(lines):
    """Table lines grouped into whole entries ({"english", "translated"}, on one line or several) and single other lines."""
    out, cur = [], ""
    for line in lines:
        if not cur and not line.lstrip().startswith("{"):
            out.append(line)
            continue
        cur += line
        if line.rstrip().endswith("},"):
            out.append(cur)
            cur = ""
    if cur:
        out.append(cur)
    return out


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--name", required=True, help="the new fragment's name, e.g. turntable-video (file <name>.inc)")
    ap.add_argument("--base", help="commit the branch started from (default: merge-base of HEAD and MERGE_HEAD)")
    ap.add_argument("--tip", default="HEAD", help="the branch's last old-layout commit (default HEAD)")
    ap.add_argument("--repo", help="the checkout to work in (default: the one this script is in; for a copy run from elsewhere)")
    args = ap.parse_args()
    if args.repo:
        global ROOT
        ROOT = Path(args.repo).resolve()
    if not re.fullmatch(r"[a-z0-9][a-z0-9-]*", args.name):
        sys.exit("--name: lower case letters, digits and dashes")
    base = args.base or git("merge-base", "HEAD", "MERGE_HEAD").strip()
    writes, problems = {}, []
    for code, lang in LANGS.items():
        removed, added = blocks(base, args.tip, f"src/app/I18n{lang}.cpp")
        if not removed and not added:
            continue
        folder = ROOT / "src" / "app" / "i18n" / code
        texts = {p: writes.get(p, p.read_text(encoding="utf-8")) for p in sorted(folder.glob("*.inc"))}
        for block in removed:
            run = "".join(block)
            homes = [p for p, t in texts.items() if run in t]
            if sum(t.count(run) for t in texts.values()) != 1:
                problems.append(f"{code}: removed lines not found exactly once in the fragments:\n{run}")
                continue
            texts[homes[0]] = texts[homes[0]].replace(run, "")
            writes[homes[0]] = texts[homes[0]]
        # An entry main already has, word for word (it landed by another branch), is not added twice.
        have = "".join(texts.values())
        new = [e for block in added for e in entries(block) if e.lstrip().startswith("//") or e not in have]
        if new:
            out = folder / f"{args.name}.inc"
            writes[out] = texts.get(out, "") + "".join(new)
        print(f"{code}: {len(new)} entr(ies) or comment(s) added, {sum(map(len, removed))} line(s) removed")
    if problems:
        print("\n".join(problems), file=sys.stderr)
        sys.exit("nothing written: fix those blocks by hand (or edit the fragments yourself)")
    for path, text in writes.items():
        path.write_text(text, encoding="utf-8")
    return 0


if __name__ == "__main__":
    sys.exit(main())
