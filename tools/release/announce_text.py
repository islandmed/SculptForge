#!/usr/bin/env python3
# SculptForge - open source digital sculpting
# SPDX-License-Identifier: GPL-3.0-or-later
"""The text of a release's #announcements post: ONE place, used by the Discord workflow
(.github/workflows/discord-announce.yml) and by scripts/release.sh (the stage check and the promote's write).

Where the text comes from (a stable release X.Y.Z, in this order):
  1. .github/announcements/release-X.Y.Z.md, when it is on the default branch: the launch post the CMO wrote and the
     owner approved (~/Work/.sf/state/launch/X.Y.Z.json "post"). release.sh step prep re-reads that JSON at promote
     time and commits the file to main while the Release workflow builds, before this workflow checks main out.
     Posted exactly (a text over 2000 characters is split at paragraph, line, sentence or word boundaries).
  2. else the tag's CHANGELOG section (compose_release below), else the feed's highlights (compose).

  announce_text.py check X.Y.Z --launch F   stage check: FAIL when the post this tree would announce differs from F's "post"
  announce_text.py write X.Y.Z --launch F   promote: re-read F, write .github/announcements/release-X.Y.Z.md, verify it
"""
import argparse
import importlib.util
import json
import pathlib
import re
import sys

SITE = "https://sculptforge.app"
ANNOUNCE_DIR = ".github/announcements"
LIMIT = 2000


def compose(version, label, pre, url, highlights):
    """The Discord text: header, the headline (first highlight) in bold, the rest as short lines, masked links
    (angle brackets: no auto-embed). A stable release links the site and its What's new entry, a beta its release."""
    head = f"## SculptForge {label} is out for testing" if pre else f"## SculptForge {version}"
    lines = [head]
    if highlights:
        lines.append(f"**{highlights[0].rstrip('.')}.**")
        lines += [f"• {h}" for h in highlights[1:]]
    elif not pre:
        lines.append(f"SculptForge {version} is out.")
    if pre:
        lines += ["A beta of the next release: please try it on your own work before it goes stable.",
                  "Feedback: post in #bug-reports with your OS, the version (Help > About) and your hardware "
                  "(graphics card, tablet), plus what you did and what you saw. What works well is welcome too.",
                  "Want the next betas offered in the app? Preferences > Updates > Update channel: Preview.",
                  f"[Download the beta](<{url}>) (Windows, macOS, Linux)"]
    else:
        anchor = "version-" + version.replace(".", "")
        lines.append(f"[Download](<{SITE}>) · [What's new](<{SITE}/guide/whats-new.html#{anchor}>)")
    return "\n".join(lines)

def plain(s):
    """A changelog item as plain Discord text: no comments, links, code ticks or line breaks."""
    s = re.sub(r"<!--.*?-->", "", s)
    s = re.sub(r"\[([^\]]+)\]\([^)]*\)", r"\1", s)
    return re.sub(r"\s+", " ", s.replace("`", "")).strip()

def no_logins(s):
    """Credits to GitHub logins (@name) never go public in the post (Discord names are plain words)."""
    s = re.sub(r",?\s*(?:thanks|reported by|requested by|suggested by)\s+@[\w.-]+", "", s, flags=re.I)
    s = re.sub(r"\s*\((?:thanks|reported by|requested by|suggested by)[^)]*\)", "", s, flags=re.I)  # credited apart
    s = re.sub(r"\s*@[\w.-]+", "", s)
    return re.sub(r"\(\s*\)", "", s)

def credit(s):
    """The plain Discord name an item credits ("reported by X on Discord", "thanks X"), or ''."""
    m = (re.search(r"(?:reported|requested|suggested) by ([A-Za-z0-9_][\w.-]*) on Discord", s, re.I)
         or re.search(r"\bthanks (?!to\b|for\b)([A-Za-z0-9_][\w.-]*)", s, re.I))
    return m[1] if m else ""

def first_sentence(s):
    return re.split(r"(?<=[.!?])\s+(?=[A-Z*])", s, maxsplit=1)[0]

def compact(s, cap):
    """s made to fit cap before any cut: a menu-path parenthesis keeps only its path ("(View > Silhouette view,
    the command, ...)" -> "(View > Silhouette view)"), then other asides in parentheses go, the rightmost first."""
    s = re.sub(r"\(([^()]*?>[^(),]*),[^()]*\)", r"(\1)", s)
    while len(s) > cap and (m := list(re.finditer(r"\s*\((?![^()]*[>#])[^()]*\)", s))):
        s = s[:m[-1].start()] + s[m[-1].end():]
    return s

def shorten(s, cap):
    """s cut to at most cap characters at a clause boundary outside parentheses (bold kept balanced, no dangling
    'the' or 'of'), ending in a period."""
    s = s.strip()
    if len(s) <= cap:
        return s
    depth, marks = 0, []  # marks: where a clause ends, outside any parentheses
    for i, c in enumerate(s[:cap + 1]):
        depth += (c == "(") - (c == ")")
        if depth == 0 and c in ";,:" and s[i + 1:i + 2] == " " and i > 24:
            marks.append(i)
        elif depth == 0 and c == " " and s[i + 1:i + 2] == "(" and i > 24:
            marks.append(i)
    cut = s[:marks[-1]] if marks else s[:max(s[:cap].rfind(" "), 1)]
    while cut.count("(") > cut.count(")"):
        cut = cut[:cut.rfind("(")]
    if cut.count("**") % 2:
        cut = cut[:cut.rfind("**")]
    cut = cut.rstrip(" ,;:(-")
    while (m := re.search(r"\s(?:the|a|an|of|to|for|and|or|with|in|on|at|that|by|as|than|its|their|your|from)$", cut)):
        cut = cut[:m.start()]
    return cut.rstrip(" ,;:(-") + "."

def item_line(raw, cap, dot=True, bullet="• ", whole=False):
    """One changelog item as one line: the first sentence (bold name, what it does, the menu path), at most cap
    characters, no GitHub logins, a Discord name credited as (thanks Name)."""
    who = credit(plain(raw))
    s = plain(raw)
    s = no_logins(s if whole else first_sentence(s))
    s = shorten(compact(s, cap), cap).rstrip(".")
    if who and who not in s:
        s += f" (thanks {who})"
    return bullet + s + ("." if dot else "")

def changelog_sections(text, version):
    """{'Added': [item, ...], 'Fixed': [...], 'Security': [...]} of the "## [version]" section: each item one
    string (its wrapped lines joined); {} when the section is not there."""
    m = re.search(rf"^## \[{re.escape(version)}\][^\n]*\n(.*?)(?=^## \[|\Z)", text, re.M | re.S)
    out, cur, open_item = {}, None, False
    for line in (m[1] if m else "").split("\n"):
        if h := re.fullmatch(r"### (\w[\w ]*?)\s*", line):
            cur, open_item = h[1], False
            out.setdefault(cur, [])
        elif cur is None:
            continue
        elif line.startswith("- "):
            out[cur].append(line[2:].strip()); open_item = True
        elif open_item and line.startswith(" ") and line.strip():
            out[cur][-1] += " " + line.strip()
        elif line.strip():
            open_item = False
    return {k: v for k, v in out.items() if v}

def security_line(raw):
    """A Security item for the one plain line: its first and last sentence (the change and the rule), no bold."""
    parts = re.split(r"(?<=[.!?])\s+(?=[A-Z*])", plain(no_logins(raw)).replace("**", ""))
    return " ".join(dict.fromkeys([parts[0], parts[-1]]))

def compose_release(version, headline, sections, links, limit=2000, minimum=140):
    """The release post from its CHANGELOG sections: a list of messages, each at most `limit` characters.
    One message when it fits after trimming the longest lines first (never below `minimum` characters); else the
    untrimmed lines are split over several messages at line boundaries. No item is ever dropped."""
    head = [f"## SculptForge {version}"] + ([f"**{headline.rstrip('.')}.**"] if headline else [])
    rows = [{"text": t} for t in head]  # a row: {"text": fixed line} or {"raw", "cap", "dot", "bullet"}
    for title, key, cap, dot in (("**New**", "Added", 300, True), ("**Fixed**", "Fixed", 230, False)):
        if sections.get(key):
            rows += [{"text": ""}, {"text": title, "head": True}]
            rows += [{"raw": r, "cap": cap, "dot": dot, "bullet": "• "} for r in sections[key]]
    if sections.get("Security"):
        rows += [{"text": ""}, {"raw": " ".join(security_line(r) for r in sections["Security"]),
                                "cap": 330, "dot": True, "bullet": "**Security:** ", "whole": True}]
    rows += [{"text": ""}, {"text": links}]

    def render(row):
        return row["text"] if "text" in row else item_line(row["raw"], row["cap"], row["dot"], row["bullet"], row.get("whole", False))

    full = [render(r) for r in rows]
    base = [dict(r) for r in rows]
    while sum(len(render(r)) + 1 for r in rows) - 1 > limit:
        open_rows = [r for r in rows if "raw" in r and not r.get("locked") and len(render(r)) > minimum and r["cap"] > minimum]
        if not open_rows:
            break
        longest = max(open_rows, key=lambda r: len(render(r)))
        before = longest["cap"]
        longest["cap"] = max(minimum, min(before - 1, int(len(render(longest)) * 0.8)))
        if len(render(longest)) < minimum:  # a clause cut that short says too little: keep it as it was, stop trimming it
            longest["cap"], longest["locked"] = before, True
    lines = [render(r) for r in rows]
    if len("\n".join(lines)) <= limit:
        return ["\n".join(lines)]
    lines, rows = full, base  # still too long: the untrimmed lines, split over messages
    msgs, cur = [], []  # cur: (line, row) pairs of the message being filled
    for line, row in zip(lines, rows):
        if cur and len("\n".join(l for l, _ in cur) + "\n" + line) > limit:
            at = len(cur) - (1 if cur[-1][1].get("head") else 0)  # a section title never ends a message
            for i in range(len(cur) - 1, 0, -1):  # better: break between sections, when the rest still fits
                if not cur[i][0] and len("\n".join(l for l, _ in cur[i + 1:]) + "\n" + line) <= limit:
                    at = i; break
            msgs.append("\n".join(l for l, _ in cur[:at]).strip("\n")); cur = cur[at:]
        cur.append((line, row))
    msgs.append("\n".join(l for l, _ in cur).strip("\n"))
    return [m for m in msgs if m]


def post_path(version, root="."):
    """The file that carries a stable release's launch post on main."""
    return pathlib.Path(root) / ANNOUNCE_DIR / f"release-{version}.md"


def split_text(text, limit=LIMIT):
    """text as messages of at most `limit` characters, cut at a paragraph break, else a line break, else the end of a
    sentence, else a space (never inside a word unless a single word is longer than the limit); nothing is dropped."""
    text, out = text.strip(), []
    while len(text) > limit:
        window = text[:limit + 1]
        cut = 0
        for pat in (r"\n\s*\n", r"\n", r"(?<=[.!?])\s", r"\s"):
            hits = [m for m in re.finditer(pat, window) if m.start() > limit // 4]
            if hits:
                cut = hits[-1].start(); break
        out.append(text[:cut or limit].rstrip())
        text = text[cut or limit:].lstrip()
    return out + [text] if text else out


def file_messages(version, root="."):
    """The launch post file's messages ([] when the file is absent or empty)."""
    p = post_path(version, root)
    return split_text(p.read_text(encoding="utf-8")) if p.is_file() else []


def release_messages(version, label, changelog, highlights, url, root=".", pending_post=""):
    """What the #announcements post of stable release `version` is for this tree: (messages, source). `pending_post`: the
    launch post the promote will write when the file is not on the tree yet (the stage check's view)."""
    if file_messages(version, root):
        return file_messages(version, root), "file"
    if pending_post.strip():
        return split_text(pending_post), "launch"
    sections = changelog_sections(changelog, version)
    if sections.get("Added") or sections.get("Fixed"):
        links = compose(version, label, False, url, []).split("\n")[-1]
        return compose_release(version, highlights[0] if highlights else "", sections, links), "changelog"
    text = ""
    while True:
        text = compose(version, label, False, url, highlights)
        if len(text) <= LIMIT or not highlights:
            return [text], "highlights"
        highlights = highlights[:-1]


def flat(s):
    return re.sub(r"\s+", " ", s).strip()


def launch_post(path):
    """The "post" of the launch JSON `path` ('' when the file, the key or the text is missing)."""
    try:
        d = json.loads(pathlib.Path(path).read_text(encoding="utf-8"))
    except (OSError, ValueError):
        return ""
    post = d.get("post") if isinstance(d, dict) else ""
    return post.strip() if isinstance(post, str) else ""


def marks_hits(text, root="."):
    """Line numbers of `text` that hold a mark of tools/check_marks.py (what the push guard refuses); never the marks."""
    spec = importlib.util.spec_from_file_location("check_marks", pathlib.Path(root) / "tools" / "check_marks.py")
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    marks = mod.load_marks((pathlib.Path(root) / "docs" / "legal" / "trademarks.md").read_text(encoding="utf-8"))
    return [n for n, _ in mod.marks_in(text, marks)]


def problems(version, launch, root="."):
    """Why the announcement of this tree would not be the launch post (a list of one-line reasons; [] = it would be)."""
    post = launch_post(launch)
    have = post_path(version, root)
    if not post:
        return [f"{have} exists but {launch} has no post (the file would be announced)"] if have.is_file() else []
    out = []
    msgs, src = release_messages(version, f"v{version}", "", [], "", root, post)
    if flat(" ".join(msgs)) != flat(post):
        out.append(f"the announcement would post {have} ({flat(' '.join(msgs))[:60]!r}...), not the launch post "
                   f"({flat(post)[:60]!r}...)")
    if any(len(m) > LIMIT for m in msgs):
        out.append(f"a message is over {LIMIT} characters")
    hits = marks_hits(post, root)
    if hits:
        out.append(f"the launch post names a restricted mark on line(s) {hits} (docs/legal/trademarks.md; not repeated here)")
    return out


def main(argv):
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("cmd", choices=("check", "write"))
    ap.add_argument("version")
    ap.add_argument("--launch", required=True, help="the launch JSON (state/launch/X.Y.Z.json)")
    ap.add_argument("--root", default=".")
    a = ap.parse_args(argv)
    bad = problems(a.version, a.launch, a.root)
    post = launch_post(a.launch)
    have = post_path(a.version, a.root)
    if a.cmd == "check":
        if bad:
            print("\n".join(bad)); return 1
        print(f"launch post: {len(post)} characters" if post else "no launch post: the announcement is composed from the CHANGELOG")
        return 0
    if not post:  # nothing to carry: the CHANGELOG composition stands (a stale file was a problem above)
        if bad:
            print("\n".join(bad)); return 1
        print("no launch post"); return 0
    bad = [b for b in bad if "would post" not in b]  # an older file is about to be replaced
    if bad:
        print("\n".join(bad)); return 1
    have.parent.mkdir(parents=True, exist_ok=True)
    have.write_text(post + "\n", encoding="utf-8")
    again = problems(a.version, a.launch, a.root)
    if again or have.read_text(encoding="utf-8").strip() != post:
        print("\n".join(again) or f"{have} differs from the launch post after writing"); return 1
    print(f"wrote {have} ({len(post)} characters)")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
