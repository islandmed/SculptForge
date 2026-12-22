#!/usr/bin/env python3
"""Fails when a third-party sculpting-app trademark appears anywhere in the repository (docs/legal/trademarks.md).

Every git-tracked file and path is scanned, case-insensitively, for the patterns listed in docs/legal/trademarks.md,
the one file allowed to spell them (this script doesn't). No other exceptions. A space in a pattern also matches a
hyphen, underscore, dot or several spaces, and words joined by - _ . are also read squashed ("a-b_c" as "abc"), so
spelling variants hit too. Binary files: zip archives member by member (names and contents, zlib-compressed ones
unpacked first) and the strings in SculptForge's own formats; images, video and fonts are not read.
discord.py (the coordinator's posts) uses marks_in() from here, so the two can't disagree.

  check_marks.py            check the repository (ctest: marks; CI job "Trademarks")
  check_marks.py --cache F  also remember the files found clean in F (by git blob id): the next run reads only what changed
  check_marks.py --count    print matches per pattern and per top-level folder
  check_marks.py --dir D    check every file under D instead (generated output that isn't committed, e.g. the guide pages
                            build_site.py --out writes: retro 45, 11-30, table cells that were apart in docs/guide met in
                            the generated search index)
  check_marks.py --self-test
"""
import hashlib
import io
import json
import os
import re
import subprocess
import sys
import zipfile
import zlib
from bisect import bisect_right
from collections import Counter
from itertools import accumulate
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
TRADEMARKS = "docs/legal/trademarks.md"
SKIP_PREFIXES = ("third_party/",)  # vendored code, as its authors wrote it
# Files that may spell a borrowed brush name (the borrowed block of docs/legal/trademarks.md) because Blender's own API
# does: its brush identifier in the add-on's key table, the keymap reader and the keymap export that test it. The trademark
# patterns apply to them as everywhere.
BORROWED_ALLOWED = (
    "addons/blender/sculptforge_bridge/classic_keys.py",
    "src/app/BlenderKeymap.cpp",
    "tests/data/blender_keymap_export.py",
)
SEPARATOR = r"(?:[ \t]+|[-_.])"  # what a space in a pattern stands for
# Binary files of SculptForge's own formats, read as their printable strings (zip archives are read whatever the name).
OWN_BINARY = (".sfproj", ".sfbrush", ".sfmaterial", ".sfpack", ".sfmacro", ".bridge", ".z", ".bin", ".json")
MIN_STRING = 4  # shortest printable run read from a binary file
SKIPPED = 77  # exit code when git can't list the files (ctest SKIP_RETURN_CODE: reported as skipped, not passed)


def load_marks(text=None, borrowed=True):
    """The patterns between <!-- marks:begin --> and <!-- marks:end --> (and labels:begin / labels:end, and the
    whole-labels block: words refused only as an entire UI string or bold guide term) in docs/legal/trademarks.md."""
    if text is None:
        text = (ROOT / TRADEMARKS).read_text(encoding="utf-8")
    marks = []
    for name in ("marks", "labels"):  # the marks, then their interface's exact labels (#117)
        if f"<!-- {name}:begin -->" in text:
            block = text.split(f"<!-- {name}:begin -->", 1)[1].split(f"<!-- {name}:end -->", 1)[0]
            lines = [line.strip() for line in block.splitlines() if line.strip()]
            # A mark's space also stands for - _ . or several spaces; a label's stays a space (ids like draw_size).
            marks += [m.replace(" ", SEPARATOR) for m in lines] if name == "marks" else lines
    if borrowed and "<!-- borrowed:begin -->" in text:  # brush names borrowed from other apps (Blender interop allowed)
        block = text.split("<!-- borrowed:begin -->", 1)[1].split("<!-- borrowed:end -->", 1)[0]
        marks += [m.strip().replace(" ", SEPARATOR) for m in block.splitlines() if m.strip()]
    if "<!-- whole-labels:begin -->" in text:  # competitor palette words refused only as a whole label, case as written
        block = text.split("<!-- whole-labels:begin -->", 1)[1].split("<!-- whole-labels:end -->", 1)[0]
        words = "|".join(line.strip() for line in block.splitlines() if line.strip())
        if words:
            marks.append(f'(?-i:"(?:{words})(?:##[^"]*)?"|\\*\\*(?:{words})\\*\\*|<strong>(?:{words})</strong>)')
    if not marks:
        raise SystemExit(f"check_marks: no patterns in {TRADEMARKS}")
    return re.compile("|".join(f"(?:{m})" for m in marks), re.IGNORECASE)


def fnv1a64(word):
    """src/core/LegacyNames.h's hash: FNV-1a 64 of the lower-cased bytes."""
    h = 0xCBF29CE484222325
    for b in word.lower().encode():
        h = ((h ^ b) * 0x100000001B3) & 0xFFFFFFFFFFFFFFFF
    return h


def squash(word):
    """A name as LegacyNames.h and brush lookup compare it: lower case, no spaces, hyphens, underscores or dots."""
    return re.sub(r"[\s_.\-]+", "", word).lower()


def old_words(text=None, hashes=False):
    """(old, today) pairs from the table of old words in docs/legal/trademarks.md ((old, today, hash) with hashes)."""
    if text is None:
        text = (ROOT / TRADEMARKS).read_text(encoding="utf-8")
    rows = re.findall(r"^\| W\d+ \| `([^`]+)` \| `([^`]+)` \| `0x([0-9A-F]+)` \|", text, re.M)
    return [(o, t, int(h, 16)) for o, t, h in rows] if hashes else [(o, t) for o, t, _ in rows]


def tracked_files():
    """Tracked files, or None when git can't list them."""
    # safe.directory: CI containers check the repository out as another user ("dubious ownership").
    r = subprocess.run(["git", "-c", "safe.directory=*", "ls-files", "-z"], cwd=ROOT, capture_output=True)
    if r.returncode != 0:
        return None
    return [p for p in r.stdout.decode("utf-8").split("\0") if p and not p.startswith(SKIP_PREFIXES)]


def is_binary(data):
    return b"\0" in data[:8192]


def binary_strings(data):
    """The printable ASCII runs in binary data, one per line."""
    return "\n".join(m.decode("ascii") for m in re.findall(rb"[\x20-\x7e]{%d,}" % MIN_STRING, data))


def texts_in(name, data, depth=0):
    """(where, text) for what a file holds that a person or program could read as words: the text of a text file;
    for a zip archive each member's name and contents; for a zlib stream what it unpacks to; for SculptForge's
    other binary formats their strings. Media files give nothing."""
    if not is_binary(data):
        return [(name, data.decode("utf-8", errors="replace"))]
    if depth > 2:
        return []
    if data[:4] == b"PK\x03\x04":
        try:
            z = zipfile.ZipFile(io.BytesIO(data))
            out = [(name, "\n".join(z.namelist()))]
            for member in z.namelist():
                out += texts_in(f"{name}!{member}", z.read(member), depth + 1)
            return out
        except (zipfile.BadZipFile, OSError, RuntimeError, NotImplementedError, zlib.error):
            pass
    if data[:1] == b"\x78":
        try:
            return texts_in(name, zlib.decompress(data), depth + 1)
        except zlib.error:
            pass
    if name.lower().endswith(OWN_BINARY):
        return [(name, binary_strings(data))]
    return []


def read_data(path):
    try:
        return (ROOT / path).read_bytes()
    except OSError:
        return None  # deleted in the working tree


def read_texts(path):
    data = read_data(path)
    return [] if data is None else texts_in(path, data)


def blob_sha(data):
    """The git blob id of `data`: what `git ls-files -s` lists for an unchanged file, and what an edited one gets."""
    return hashlib.sha1(b"blob %d\0" % len(data) + data).hexdigest()


class Verdicts:
    """Files already read and found clean for these marks, by blob id, kept in a JSON file (ctest: the build folder).
    The key is a hash of the marks and of this script, so a new mark or a changed check starts empty. Only clean blobs
    are kept: a file with a mark is read again and reported every run."""

    def __init__(self, path, key):
        self.path, self.key, self.clean = path, key, set()
        try:
            saved = json.loads(Path(path).read_text(encoding="utf-8")) if path else {}
            if saved.get("key") == key:
                self.clean = set(saved.get("clean", []))
        except (OSError, ValueError, AttributeError):
            pass

    def save(self, seen):
        """Keep the blobs of this tree only, so the file doesn't grow with every edit."""
        if not self.path or seen == self.clean:
            return
        try:
            tmp = f"{self.path}.{os.getpid()}.tmp"
            Path(tmp).write_text(json.dumps({"key": self.key, "clean": sorted(seen)}), encoding="utf-8")
            os.replace(tmp, self.path)  # atomic: parallel ctest runs never read half a file
        except OSError:
            pass  # a cache that can't be written is only a slower run


def verdicts_key():
    """What a verdict depends on: the marks file and this script."""
    h = hashlib.sha256()
    for p in (ROOT / TRADEMARKS, Path(__file__)):
        h.update(p.read_bytes())
    return h.hexdigest()


# Words joined by hyphens, underscores or dots, read squashed as well ("a-b_c" as "abc").
JOINED = re.compile(r"[A-Za-z0-9]+(?:[-_.][A-Za-z0-9]+)+")


def has_mark(line, mark_re):
    return bool(mark_re.search(line)) or any(mark_re.search(squash(m.group(0))) for m in JOINED.finditer(line))


# A string literal that goes on in the next one ("...Store "\n    "Config..."): C, C++ and Python join them.
LITERAL_BREAK = re.compile(r'"[ \t]*\r?\n[ \t]*"')


# The marks are looked for in two steps. Their patterns are case-insensitive with word boundaries, which Python's regex
# engine runs at about 1 MB/s over this repository. So a looser pattern first finds the lines worth reading: the same
# patterns without word boundaries and look-aheads, on the lower-cased text (every real match is also a loose one).
# Then the real patterns read just those lines, which gives what reading every line gives.
_LOOSE = {}


def split_top(pattern):
    """The alternatives of a pattern, split at its top-level |."""
    out, depth, cur, i, in_class = [], 0, "", 0, False
    while i < len(pattern):
        ch = pattern[i]
        if ch == "\\":
            cur += pattern[i:i + 2]
            i += 2
            continue
        if in_class:
            in_class = ch != "]"
        elif ch == "[":
            in_class = True
        elif ch in "()":
            depth += 1 if ch == "(" else -1
        elif ch == "|" and depth == 0:
            out.append(cur)
            cur, i = "", i + 1
            continue
        cur += ch
        i += 1
    return out + [cur]


def expand(alt):
    """An alternative as the list of alternatives with no group at their start: (?:ab) is ab, (?:a|b)c is ac and bc."""
    if alt.startswith("(?:"):
        depth, end = 0, None
        for k, ch in enumerate(alt):
            if alt[k - 1:k] != "\\" and ch in "()":
                depth += 1 if ch == "(" else -1
                if depth == 0:
                    end = k
                    break
        if end is not None and alt[end + 1:end + 2] not in ("?", "*", "+", "{"):  # (not a repeated group)
            inner, rest = alt[3:end], alt[end + 1:]
            if not rest:
                return [y for x in split_top(inner) for y in expand(x)]
            if not re.search(r"[()\[\\]", inner):
                return [y for x in inner.split("|") for y in expand(x + rest)]
    return [alt]


def by_first_char(pattern):
    """The same pattern with its alternatives grouped by the character they begin with, a(?:bc|d)|e(?:f): Python then
    skips at once the places in a text that no alternative can start at, and runs about ten times faster. The pattern
    itself when an alternative doesn't begin with a plain character."""
    groups = {}
    for alt in (y for x in split_top(pattern) for y in expand(x)):
        if len(alt) > 1 and alt[0] not in "\\([.^$*+?{|" and alt[1] not in "?*{":
            groups.setdefault(alt[0], []).append(alt[1:])
        elif alt[:1] == "\\" and len(alt) > 2 and alt[1] in ".*" and alt[2] not in "?*{":
            groups.setdefault(alt[:2], []).append(alt[2:])
        else:
            return pattern
    return "|".join((k if k[0] == "\\" else re.escape(k)) + "(?:" + "|".join(v) + ")" for k, v in groups.items())


def loose_re(mark_re):
    """The looser pattern that finds lines to read (None when mark_re has a construct this doesn't know how to loosen)."""
    if mark_re.pattern not in _LOOSE:
        loose = mark_re.pattern.replace("(?-i:", "(?:").replace("\\b", "")
        loose = re.sub(r"\(\?![^()]*\)", "", loose).lower()  # (after \b is gone, lower() can't turn an escape into another)
        known = not re.search(r"\(\?[^:]|\\[^t*.\-\[\]\\\"&/<>#]|\$|(?<!\[)\^", loose)
        _LOOSE[mark_re.pattern] = (re.compile(by_first_char(loose)) if known and loose.isascii()
                                   and mark_re.flags & re.IGNORECASE else None)
    return _LOOSE[mark_re.pattern]


# What lower-casing gets wrong against re.IGNORECASE (dotless i, long s, dotted capital I read as ASCII letters), and
# line breaks that str.splitlines() makes but "\n" doesn't (the loose pattern's line numbers would be off): such a text
# is read line by line.
NOT_FAST = re.compile("[\u0130\u0131\u017f\x0b\x0c\x1c-\x1e\x85\u2028\u2029]|\r(?!\n)")
# A hyphen, underscore or dot between two letters or digits: what a joined word (JOINED) loses when squashed.
JOINERS = re.compile(r"(?<=[A-Za-z0-9])[-_.](?=[A-Za-z0-9])")


def hit_lines(low, loose):
    """The (0-based) numbers of the lines of the lower-cased text `low` where the loose pattern matches."""
    rows, prev, row = set(), 0, 0
    for m in loose.finditer(low):
        row += low.count("\n", prev, m.start())
        prev = m.start()
        rows.add(row)
    return rows


def flat_starts(flat, mark_re, rows):
    """Where the real patterns match in `flat`, as offsets: in its lines `rows` (all of it when rows is None)."""
    if rows is None:
        return [m.start() for m in mark_re.finditer(flat)]
    pieces = flat.split("\n")
    begins = list(accumulate((len(p) + 1 for p in pieces), initial=0))
    return [begins[k] + m.start() for k in sorted(rows) for m in mark_re.finditer(pieces[k])]


def problems_in(text, mark_re):
    """(line, snippet) for every line with a mark, and for a mark split across adjacent string literals."""
    loose = loose_re(mark_re)
    rows = flat_rows = None  # the lines to read, in the text and in the text with its string literals run together
    if loose is not None and not NOT_FAST.search(text):
        low = text.lower()
        rows = hit_lines(low, loose) | hit_lines(JOINERS.sub("", low), loose)
        flat_rows = hit_lines(LITERAL_BREAK.sub("", low), loose) if LITERAL_BREAK.search(low) else set()
        if not rows and not flat_rows:
            return []
    lines = text.splitlines()
    numbers = range(1, len(lines) + 1) if rows is None else sorted(r + 1 for r in rows if r < len(lines))
    found = [(n, lines[n - 1].strip()) for n in numbers if has_mark(lines[n - 1], mark_re)]
    joined, starts, pos = [], [], 0  # the text with the breaks taken out, and where each piece began
    for m in LITERAL_BREAK.finditer(text):
        joined.append(text[pos:m.start()])
        starts.append(pos)
        pos = m.end()
    if not starts:
        return found
    joined.append(text[pos:])
    starts.append(pos)
    flat, seen = "".join(joined), {n for n, _ in found}
    offsets = [0]
    for piece in joined[:-1]:
        offsets.append(offsets[-1] + len(piece))
    for start in flat_starts(flat, mark_re, flat_rows):
        k = bisect_right(offsets, start) - 1
        n = text.count("\n", 0, starts[k] + start - offsets[k]) + 1
        if n not in seen:
            seen.add(n)
            found.append((n, lines[n - 1].strip()))
    return sorted(found)


def marks_in(text, mark_re=None):
    """(line, snippet) for every line of `text` with a mark: what this check and discord.py refuse."""
    return problems_in(text, mark_re or load_marks())


def scan(mark_re, cache_path=None):
    errors = []
    interop_re = load_marks(borrowed=False)
    verdicts = Verdicts(cache_path, verdicts_key())
    seen = set()  # the clean files of this tree
    for path in tracked_files():
        if path == TRADEMARKS:
            continue
        borrowed = path in BORROWED_ALLOWED
        file_re = interop_re if borrowed else mark_re
        if has_mark(path, file_re):
            errors.append(f"{path}: the file name has a mark")
        data = read_data(path)
        if data is None:
            continue
        # What is read from a file depends on its contents, on whether its name marks it as one of our binary formats,
        # and on which marks apply to it.
        key = f"{blob_sha(data)}:{path.lower().endswith(OWN_BINARY)}:{borrowed}"
        if key in verdicts.clean:
            seen.add(key)
            continue
        found = [f"{where}:{n}: {snippet[:160]}" for where, text in texts_in(path, data)
                 for n, snippet in problems_in(text, file_re)]
        errors += found
        if not found:
            seen.add(key)
    verdicts.save(seen)
    return errors


def scan_dir(mark_re, root):
    """The problems in every file under root (not git-tracked: generated output), with the paths relative to root."""
    errors = []
    root = Path(root)
    for p in sorted(root.rglob("*")):
        if not p.is_file():
            continue
        rel = p.relative_to(root).as_posix()
        if has_mark(rel, mark_re):
            errors.append(f"{rel}: the file name has a mark")
        errors += [f"{where}:{n}: {snippet[:160]}" for where, text in texts_in(rel, p.read_bytes())
                   for n, snippet in problems_in(text, mark_re)]
    return errors


def count(mark_re):
    per_mark, per_dir = Counter(), Counter()
    for path in tracked_files():
        if path == TRADEMARKS:
            continue
        for m in (m for _, text in read_texts(path) for m in mark_re.finditer(text)):
            per_mark[m.group(0).lower().replace(" ", "")] += 1
            per_dir[path.split("/", 1)[0] if "/" in path else "(root)"] += 1
    print(f"total {sum(per_mark.values())}")
    for k, v in per_dir.most_common():
        print(f"  {v:6} {k}/")
    for k, v in per_mark.most_common():
        print(f"  {v:6} {k}")


def self_test():
    mark_re = load_marks()
    words = old_words()
    assert len(words) >= 12, "the table of old words in docs/legal/trademarks.md is missing"
    for old, today, h in old_words(hashes=True):
        assert mark_re.search(old) and mark_re.search("x." + old.upper() + " count"), old
        assert not has_mark(today, mark_re) and not has_mark(today.title(), mark_re), today
        assert fnv1a64(squash(old)) == h, f"{old}: the hash in the table isn't LegacyNames.h's"
    # Spelling variants of every multi-word mark: spaced, hyphenated, underscored, dotted, camelCase, upper case.
    # (pairs, as the labels below, because this file is scanned too)
    for a, b in (("cl", "ay buildup"), ("da", "m standard"), ("po", "ly paint"), ("su", "b tool"), ("li", "ght box"),
                 ("ma", "t cap"), ("z", " brush"), ("z", " remesher"), ("dy", "na mesh"), ("po", "ly group"),
                 ("z", " sphere"), ("fi", "ber mesh")):
        a, b = (a + b).split(" ")
        for v in (f"{a} {b}", f"{a}  {b}", f"{a}-{b}", f"{a}_{b}", f"{a}.{b}", a.title() + b.title(),
                  a + b.title(), f"{a.title()} {b.title()}", f"{a}-{b}".upper(), f"the {a.title()}-{b.title()} brush"):
            assert has_mark(v, mark_re), v
            assert marks_in("ok\n" + v, mark_re) == [(2, v)], v
    for a, b in (("pi", "xo-logic"), ("Scu", "lpt_Ris"), ("mu", "d.box"), ("na", "no-mesh"), ("spo", "t-light")):
        assert has_mark(a + b, mark_re), a + b  # one-word marks split anywhere
    # Squashing doesn't invent marks out of ordinary text.
    assert not has_mark("set max on the slider; go zone; lit-sphere, clay-block, sharp_crease, vertex.paint", mark_re)
    # Binary files: zip members (names and contents), zlib streams, strings of our formats; not media.
    zbuf = io.BytesIO()
    with zipfile.ZipFile(zbuf, "w") as z:
        z.writestr("manifest.json", '{"name": "Clay ' + 'Buildup"}')
        z.writestr("parts/0/positions.bin", b"\0\1\2")
    zipped = zbuf.getvalue()
    hits = lambda name, data: [w for w, t in texts_in(name, data) if problems_in(t, mark_re)]
    assert hits("a.sfproj", zipped) == ["a.sfproj!manifest.json"]
    assert hits("a.sfproj.z", zlib.compress(zipped)) == ["a.sfproj.z!manifest.json"]
    assert hits("a.Bridge", b"\0\0" + b"dam_" + b"standard\0\1") == ["a.Bridge"]
    assert hits("a.png", b"\0\0" + b"dam_" + b"standard\0\1") == []
    assert not mark_re.search("Lit Sphere, Part, Face group, Library, Vertex Paint, Bridge, Forge Spheres, Classic")
    assert not mark_re.search("immediate dimmed trimmed Gozo, format capability, parts_list, bridge_send")
    # their labels (#117), split here because this file is scanned too
    assert all(mark_re.search(a + b) for a, b in zip(("press Store", "the Focal", "Lower"), (" Config", " Shift slider", " Res")))
    assert not mark_re.search("drawSize focalShift_ RgbIntensity config.store subdiv_lower projectAll lower resolution")
    assert not mark_re.search("Save Layout, Size, Intensity, Colour intensity, Falloff, Lower Level, Lasso Mask")
    # competitor palette phrases (fix/ip-labels), split here because this file is scanned too
    for a, b in (("Modify", " Topology"), ("Mirror And", " Weld"), ("Reconstruct", " Subdiv"), ("Delete", " Lower"),
                 ("Close", " Holes"), ("SD", "iv 2"), ("S", "mt on"), ("Target", " Polygons 2000"),
                 ("Detect", " Edges"), ("Curves", " Strength")):
        assert mark_re.search(a + b), a + b
    for w in ("Div" + "ide",):
        assert mark_re.search(f'tr("{w}")') and mark_re.search(f'"{w}##x"') and mark_re.search(f"use **{w}**"), w
        assert not mark_re.search(f"{w.lower()} the mesh, {w} it, \"{w} more\", {w.lower()}_count"), w
    assert not mark_re.search("Make Symmetric, Rebuild Lower Levels, Remove Below, Add Level, Fill Holes, smt_, sdiv_levels, "
                              "close_holes, subdiv_delete_lower, Level 2 / 4, Target Quads, Keep Hard Edges, geometry.smt")
    # a borrowed brush name (split here because this file is scanned too): refused, in every spelling, except in Blender interop files
    for a, b in (("snake", "hook"), ("Snake", " Hook"), ("SNAKE", "_HOOK"), ("snake", "-hook")):
        assert mark_re.search(a + b), a + b
        assert not load_marks(borrowed=False).search(a + b), a + b
    assert not mark_re.search("Tendril, hooked, snakes, a hook for the snake")
    assert problems_in("a\n" + words[0][0] + " b\nc", mark_re) == [(2, words[0][0] + " b")]
    assert problems_in('x\n  "press Store "\n  "Config keeps it"', mark_re) == [(2, '"press Store "')]
    assert load_marks("x <!-- marks:begin -->\n  ab?c\n<!-- marks:end -->").search("AC")
    # The loose first pass reads the lines every-line reading would (CRLF, joined words, split literals, other cases).
    px, ps, cf, dv = "pi" + "xo-logic", "press St" + "ore ", "Con" + "fig", "Div" + "ide"  # (split: this file is scanned too)
    samples = [f'a\r\nx = "{ps}"\r\n  "{cf}"\r\nb {px} c\r\nplain\r\n', "x\nSCU" + "LPT_ris\nGoz\ngozo\n",
               f'tr("Di" \n"vide");\nx = "{dv}##t";\n_goz-x\n', "Pi" + "xo\u0131ogic\nok\x0b" + px + "\n", "clean\n" * 3]
    loose = loose_re(mark_re)
    assert loose is not None and loose.search("cla" + "y buildup") and not loose.search("go zone")
    for t in samples:
        _LOOSE[mark_re.pattern] = None  # every line, as before
        every_line = problems_in(t, mark_re)
        _LOOSE.pop(mark_re.pattern)
        assert problems_in(t, mark_re) == every_line, t
    assert problems_in(samples[0], mark_re) == [(2, f'x = "{ps}"'), (3, f'"{cf}"'), (4, f"b {px} c")]
    # Files found clean are remembered by blob id and read again when they change.
    import tempfile
    with tempfile.TemporaryDirectory() as d:
        v = Verdicts(f"{d}/c.json", "k1")
        v.save({"a", "b"})
        assert Verdicts(f"{d}/c.json", "k1").clean == {"a", "b"} and Verdicts(f"{d}/c.json", "k2").clean == set()
        assert blob_sha(b"hello\n") == "ce013625030ba8dba906f756967f9e9ca394464a"  # git hash-object
    # --dir: generated files that aren't tracked (retro 45: a search index joined two table cells into a mark)
    with tempfile.TemporaryDirectory() as d:
        Path(d, "guide").mkdir()
        Path(d, "guide", "ok.html").write_text("<p>Arrays: the axis and the copies</p>")
        Path(d, "guide", "search-index.js").write_text('const I = ["' + "cla" + 'y build' + 'up arrays"];')
        assert [e.split(":")[0] for e in scan_dir(mark_re, d)] == ["guide/search-index.js"], scan_dir(mark_re, d)
    print("check_marks self-test ok")


def cache_path(argv):
    """--cache FILE (or SF_MARKS_CACHE): where the clean files are remembered between runs; none means no cache."""
    if "--cache" in argv:
        return argv[argv.index("--cache") + 1]
    return os.environ.get("SF_MARKS_CACHE") or None


def main(argv):
    if "--self-test" in argv:
        self_test()
        return 0
    mark_re = load_marks()
    if "--dir" in argv:
        i = argv.index("--dir")
        if i + 1 >= len(argv) or not Path(argv[i + 1]).is_dir():
            print("check_marks: --dir needs a folder", file=sys.stderr)
            return 2
        errors = scan_dir(mark_re, argv[i + 1])
        for e in errors:
            print(e)
        if errors:
            print(f"\n{len(errors)} trademark problem(s) in {argv[i + 1]}. Rename by function (docs/legal/trademarks.md).",
                  file=sys.stderr)
            return 1
        print(f"check_marks: no marks in {argv[i + 1]}")
        return 0
    if tracked_files() is None:
        # A tree without .git (pc.sh ships a tarball) is "not checked", never "clean" (11-07: the PC's marks test
        # passed in 0.04 s on a branch with a mark in a comment).
        print("check_marks: skipped, git can't list the tracked files here")
        return SKIPPED
    if "--count" in argv:
        count(mark_re)
        return 0
    errors = scan(mark_re, cache_path(argv))
    for e in errors:
        print(e)
    if errors:
        print(f"\n{len(errors)} trademark problem(s). Rename by function (docs/legal/trademarks.md); "
              "there are no exceptions outside that file.", file=sys.stderr)
        return 1
    print("check_marks: no marks outside docs/legal/trademarks.md")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
