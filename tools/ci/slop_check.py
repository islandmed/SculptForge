#!/usr/bin/env python3
# SculptForge - open source digital sculpting
# SPDX-License-Identifier: GPL-3.0-or-later
"""Slop check: does this branch leave the code harder for the next agent? ADDED lines only (tools/ci/t0.sh runs it).

    tools/ci/slop_check.py [--base REV] [--tip REV] [--enforce RULE,RULE] [--tsv FILE]
    tools/ci/slop_check.py --self-test

The branch is TIP (default HEAD) against its merge base with origin/main ($SF_READY_BASE when set: a branch that rides a release
branch). A t0-ci overlay or "t0-ci: ... merged with ..." commit on top is looked through, so only the branch's own lines count.
Every file is read from TIP's tree with git (no checkout needed, so old merges can be re-judged). No build, about 10 s on the repo.
Six rules, each a hit with file:line and one line of why:
  long-function     a function that gains lines in this diff and is now > 150 lines (C++ brace matcher, Python ast)
  copy-paste        an added block of >= 10 normalised lines (whitespace and comments stripped) that already exists elsewhere in
                    src/ or tools/ (rolling hash over 10-line windows; windows with no substance are skipped)
  duplicate-helper  a new function whose normalised body equals another function's (bodies of >= 3 lines and 60 characters)
  todo              a new TODO / FIXME / XXX without `#<issue>` or a queue id (Q-12, queue:12)
  untested-file     a new src/ file that no tests/areas.map [paths] line names (a catch-all `dir/*` does not count) and no file
                    under tests/ names (its name, CamelCase or snake_case)
  dead-switch       a new `constexpr bool k...`, CMake option() or environment variable that appears nowhere else in the repo
Report-only until ENFORCE names rules: then a hit of that rule exits 1. Output goes to stdout; in CI (GITHUB_STEP_SUMMARY) also the
run summary as a table, locally (no CI) one row per hit is appended to ~/Work/.sf/stats/slop.tsv (--tsv FILE, SF_SLOP_TSV).
No escape comment: a false positive is fixed in the rule. Exit 0 report-only or clean, 1 an enforced rule hit, 2 usage or git error.
"""
import ast
import hashlib
import importlib.util
import os
import re
import subprocess
import sys
import tempfile
import time

ENFORCE = set()  # cto flips this once the survivors are checked by hand: {"long-function", "copy-paste", ...}
RULES = ("long-function", "copy-paste", "duplicate-helper", "todo", "untested-file", "dead-switch")

LONG_FUNCTION = 150
WINDOW = 10              # normalised lines of a copy-paste block
WINDOW_MIN_CHARS = 160   # a window of braces and short lines is no copy
WINDOW_MIN_DISTINCT = 6
HELPER_MIN_LINES = 3
HELPER_MIN_CHARS = 60

CPP_EXT = (".cpp", ".cc", ".c", ".h", ".hpp", ".mm", ".inc")
SCOPE = ("src/", "tools/")  # copy-paste, helpers and long functions look here
# Generated or data-like files: translation tables, vendored trees, the brush gallery checkout.
SKIP = re.compile(r"^(src/app/I18n\w*\.cpp|tools/brush-gallery/repo/|tools/i18n/|third_party/)")
# Files that define the words the rules look for.
TODO_EXEMPT = ("tools/ci/slop_check.py", "tests/slop_check_test.py")
TODO_SCAN = CPP_EXT + (".py", ".sh", ".cmake", ".txt", ".sfui", ".yml", ".yaml", ".ps1", ".mjs", ".js")
TODO_RE = re.compile(r"\b(TODO|FIXME|XXX)\b")
TODO_REF = re.compile(r"#\d+|\bQ-?\d+\b|\bqueue[:#]\s*\w+", re.I)


class GitError(Exception):
    pass


def git(*args, cwd=None, data=None, check=True):
    p = subprocess.run(["git", *args], cwd=cwd, input=data, capture_output=True)
    if check and p.returncode != 0:
        raise GitError(f"git {' '.join(args)}: {p.stderr.decode(errors='replace').strip()[:200]}")
    return p.stdout.decode("utf-8", errors="replace")


# ---------------------------------------------------------------------------------------------------- the repository at TIP

class Repo:
    """TIP's tree, read with one `git cat-file --batch` per run."""

    def __init__(self, cwd, base, tip):
        self.cwd, self.base, self.tip = cwd, base, tip
        self.paths = [p for p in git("ls-tree", "-r", "--name-only", "-z", tip, cwd=cwd).split("\0") if p]
        self._text = {}

    def read_all(self, paths):
        want = [p for p in paths if p not in self._text]
        if want:
            req = "".join(f"{self.tip}:{p}\n" for p in want).encode()
            p = subprocess.run(["git", "cat-file", "--batch"], cwd=self.cwd, input=req, capture_output=True)
            buf, i = p.stdout, 0
            for path in want:
                nl = buf.index(b"\n", i)
                head = buf[i:nl].split()
                if len(head) == 3 and head[1] == b"blob":
                    n = int(head[2])
                    self._text[path] = buf[nl + 1:nl + 1 + n].decode("utf-8", errors="replace")
                    i = nl + 1 + n + 1
                else:
                    self._text[path] = ""
                    i = nl + 1
        return {p: self._text[p] for p in paths}

    def text(self, path):
        return self.read_all([path])[path]

    def text_at(self, ref, path):
        return git("show", f"{ref}:{path}", cwd=self.cwd, check=False)


def added_lines(cwd, base, tip):
    """-> ({path: set of added line numbers}, [new paths]) of base..tip (three-dot: the branch's own changes)."""
    out = git("diff", "-U0", "--no-color", "--no-renames", f"{base}...{tip}", cwd=cwd)
    added, path, line = {}, None, 0
    for raw in out.split("\n"):
        if raw.startswith("+++ "):
            path = raw[6:] if raw.startswith("+++ b/") else None
        elif raw.startswith("@@"):
            m = re.match(r"@@ -\d+(?:,\d+)? \+(\d+)", raw)
            line = int(m.group(1)) if m else 0
        elif raw.startswith("+") and path:
            added.setdefault(path, set()).add(line)
            line += 1
    new = [p for p in git("diff", "--diff-filter=A", "--name-only", "--no-renames", f"{base}...{tip}", cwd=cwd).split("\n") if p]
    return added, new


def resolve_range(cwd, base=None, tip=None):
    tip = tip or "HEAD"
    parents = None
    for _ in range(4):  # look through a t0-ci overlay and the t0-ci merge commit
        subj = git("log", "-1", "--format=%s", tip, cwd=cwd).strip()
        par = git("log", "-1", "--format=%P", tip, cwd=cwd).split()
        if subj.startswith("t0-ci overlay") and par:
            tip = par[0]
        elif subj.startswith("t0-ci: ") and " merged with " in subj and len(par) == 2:
            parents = par
            tip = par[0]
        else:
            break
    if base is None:
        ref = os.environ.get("SF_READY_BASE") or "origin/main"
        if parents:  # the merge's second parent is the base the branch was tested with
            ref = parents[1]
        try:
            base = git("merge-base", ref, tip, cwd=cwd).strip()
        except GitError:
            base = git("rev-list", "--max-parents=0", tip, cwd=cwd).split()[0]
    return base, tip


# ---------------------------------------------------------------------------------------------------- C++ text

_C_TOKEN = re.compile(r'//[^\n]*|/\*.*?\*/|R"(\w*)\(.*?\)\1"|"(?:\\.|[^"\\\n])*"|\'(?:\\.|[^\'\\\n])*\'', re.S)


def blank_cpp(text):
    """Comments, strings and character literals blanked with spaces (newlines kept): lines and columns stay."""
    def sub(m):
        s = m.group(0)
        if s.startswith(("//", "/*")):
            return re.sub(r"[^\n]", " ", s)
        return s[0] + re.sub(r"[^\n]", " ", s[1:-1]) + s[-1] if len(s) > 1 else s
    return _C_TOKEN.sub(sub, text)


def blank_hash_comments(text):
    """Shell, CMake and Python comments blanked (a # inside a quoted string is left alone)."""
    out = []
    for ln in text.split("\n"):
        i, q = 0, None
        while i < len(ln):
            c = ln[i]
            if q:
                if c == "\\":
                    i += 1
                elif c == q:
                    q = None
            elif c in "\"'":
                q = c
            elif c == "#" and (i == 0 or ln[i - 1] in " \t;"):
                ln = ln[:i]
                break
            i += 1
        out.append(ln)
    return "\n".join(out)


def norm_lines(path, text):
    """-> [(line number, normalised line)]: comments gone, all whitespace gone, blank lines dropped."""
    body = blank_cpp(text) if path.endswith(CPP_EXT) else blank_hash_comments(text)
    out = []
    for n, ln in enumerate(body.split("\n"), 1):
        s = re.sub(r"\s+", "", ln)
        if s:
            out.append((n, s))
    return out


_NOT_FUNCTION = {"namespace", "class", "struct", "enum", "union", "if", "for", "while", "switch", "else", "do", "try", "catch",
                 "extern", "using", "typedef", "return", "case", "default"}
_TRAIL = re.compile(r"(?:\b(?:const|noexcept|override|final|volatile|mutable|constexpr|try)\b|&&?|->\s*[\w:<>,\s&*]+?|noexcept\([^()]*\))\s*$")


def cpp_functions(text):
    """-> [(name, first line, line of '{', last line, body text)] of the function bodies at namespace or class level (a brace
    matcher over text with comments and strings blanked; the body text is blanked too)."""
    b = blank_cpp(text)
    # preprocessor lines would end a head early: blank them (a continued #define too)
    b = re.sub(r"(?m)^[ \t]*#(?:[^\n\\]|\\\n|\\.)*", lambda m: re.sub(r"[^\n]", " ", m.group(0)), b)
    line_of = _line_index(b)
    funcs, stack, head_start, fn_depth = [], [], 0, None
    for m in re.finditer(r"[{};]", b):
        c, pos = m.group(0), m.start()
        if c == ";":
            if not stack or fn_depth is None:
                head_start = pos + 1
        elif c == "{":
            func = None
            if fn_depth is None:
                head = b[head_start:pos]
                func = _function_head(head)
            stack.append((pos, head_start, func))
            if func and fn_depth is None:
                fn_depth = len(stack)
            head_start = pos + 1
        else:
            if not stack:
                head_start = pos + 1
                continue
            start, hs, func = stack.pop()
            if func and fn_depth == len(stack) + 1:
                fn_depth = None
                first = hs + (len(b[hs:start]) - len(b[hs:start].lstrip()))
                funcs.append((func, line_of(first), line_of(start), line_of(pos), b[start + 1:pos]))
            if fn_depth is None:
                head_start = pos + 1
    return funcs


def _line_index(b):
    nls = [m.start() for m in re.finditer("\n", b)]
    import bisect
    return lambda off: bisect.bisect_left(nls, off) + 1


def _function_head(head):
    """The function name when `head` (the text between the last ; { } and a '{') is a function signature, else None."""
    h = head.strip()
    h = re.sub(r"^(?:(?:public|private|protected)\s*:\s*)+", "", h).strip()
    if not h or "(" not in h:
        return None
    first = re.match(r"[A-Za-z_]\w*", h)
    if first and first.group(0) in _NOT_FUNCTION:
        return None
    if re.search(r"(?:=|\breturn\b|\bnew\b)\s*$", h) or "[" in h.split("(")[0] and h.split("(")[0].rstrip().endswith("]"):
        return None  # an initialiser, a lambda
    t = h
    for _ in range(6):
        t2 = _TRAIL.sub("", t).rstrip()
        if t2 == t:
            break
        t = t2
    if not t.endswith(")"):
        return None
    # the name: the identifier before the first '(' that is not a macro-like attribute
    m = re.search(r"([~\w:]+(?:\s*<[^<>]*>)?)\s*\(", re.sub(r"\b(?:alignas|__attribute__|SF_\w+)\s*\([^()]*\)", "", h))
    return m.group(1).strip() if m else "?"


def py_functions(text):
    """-> [(name, first line, last line, normalised body dump)] (ast; empty when the file does not parse)."""
    try:
        tree = ast.parse(text)
    except (SyntaxError, ValueError, RecursionError):
        return []
    out = []
    for node in ast.walk(tree):
        if isinstance(node, (ast.FunctionDef, ast.AsyncFunctionDef)):
            body = node.body
            if body and isinstance(body[0], ast.Expr) and isinstance(getattr(body[0], "value", None), ast.Constant) \
                    and isinstance(body[0].value.value, str):
                body = body[1:]
            dump = "|".join(ast.dump(s, annotate_fields=False, include_attributes=False) for s in body)
            first = min([node.lineno] + [d.lineno for d in node.decorator_list])
            out.append((node.name, first, node.end_lineno, dump, body[0].lineno if body else node.lineno))
    return out


def functions_of(path, text):
    """-> [{name, first, last, body: normalised body or None, body_lines}] for C++ and Python."""
    res = []
    if path.endswith(CPP_EXT):
        for name, first, brace_line, last, inner in cpp_functions(text):
            res.append({"name": name, "first": first, "last": last, "brace": brace_line, "inner": inner})
    elif path.endswith(".py"):
        for name, first, last, dump, _b in py_functions(text):
            res.append({"name": name, "first": first, "last": last, "brace": first, "dump": dump})
    return res


def body_key(path, text, f):
    """(hash, lines, chars) of a function's normalised body, or None for a body too small to be a helper."""
    if "dump" in f:
        d = f["dump"]
        return (hashlib.blake2b(d.encode(), digest_size=12).digest(), d.count("|") + 1, len(d)) if d else None
    lines = [re.sub(r"\s+", "", s) for s in f["inner"].split("\n")]
    lines = [s for s in lines if s]
    flat = "".join(lines)
    return (hashlib.blake2b(flat.encode(), digest_size=12).digest(), len(lines), len(flat))


# ---------------------------------------------------------------------------------------------------- the rules

def in_scope(path):
    return path.startswith(SCOPE) and path.endswith(CPP_EXT + (".py", ".sh")) and not SKIP.match(path)


def rule_long_function(repo, added):
    hits = []
    for path in sorted(added):
        if not path.startswith(SCOPE) or not path.endswith(CPP_EXT + (".py",)) or SKIP.match(path):
            continue
        funcs = functions_of(path, repo.text(path))
        old = None
        for f in funcs:
            n = f["last"] - f["first"] + 1
            gained = sorted(l for l in added[path] if f["first"] <= l <= f["last"])
            if n <= LONG_FUNCTION or not gained:
                continue
            if old is None:
                old = functions_of(path, repo.text_at(repo.base, path))
            same = [o["last"] - o["first"] + 1 for o in old if o["name"] == f["name"]]
            was = min(same, key=lambda w: abs(w - n)) if same else None
            if was is not None and n <= was:
                continue  # it did not grow: lines changed in a long function that was already there
            hits.append((path, gained[0], "long-function",
                         f"{f['name']} is {n} lines (limit {LONG_FUNCTION}), " + ("new" if was is None else f"was {was}") +
                         f", and this branch adds {len(gained)} line(s) to it: split it"))
    return hits


def _windows(lines):
    """Rolling hash over WINDOW consecutive normalised lines -> [(hash, index of the first line)] of windows with substance."""
    n = len(lines)
    if n < WINDOW:
        return []
    M, B = (1 << 61) - 1, 1000003
    h = [hash(s) & ((1 << 61) - 1) for _, s in lines]
    top = pow(B, WINDOW - 1, M)
    cur = 0
    for i in range(WINDOW):
        cur = (cur * B + h[i]) % M
    out = []
    for i in range(n - WINDOW + 1):
        if i:
            cur = ((cur - h[i - 1] * top) * B + h[i + WINDOW - 1]) % M
        out.append((cur, i))
    return out


_PLAIN = re.compile(r"^(#include|import|from\w|using)")


def _substantial(lines, i):
    win = [s for _, s in lines[i:i + WINDOW]]
    if sum(len(s) for s in win) < WINDOW_MIN_CHARS or len(set(win)) < WINDOW_MIN_DISTINCT:
        return False
    return not all(_PLAIN.match(s) for s in win)


def rule_copy_paste(repo, added):
    cand = {}  # window hash -> [(path, first index, lines)] for windows that are entirely added lines
    for path in sorted(added):
        if not in_scope(path):
            continue
        lines = norm_lines(path, repo.text(path))
        for hsh, i in _windows(lines):
            if all(lines[j][0] in added[path] for j in range(i, i + WINDOW)) and _substantial(lines, i):
                cand.setdefault(hsh, []).append((path, i, lines))
    if not cand:
        return []
    found = {}  # (path, index) of an added window -> (other path, other line)
    paths = [p for p in repo.paths if in_scope(p)]
    texts = repo.read_all(paths)
    for path in paths:
        lines = norm_lines(path, texts[path])
        for hsh, i in _windows(lines):
            for apath, ai, alines in cand.get(hsh, ()):
                if [s for _, s in lines[i:i + WINDOW]] != [s for _, s in alines[ai:ai + WINDOW]]:
                    continue  # a hash collision
                if path == apath and abs(i - ai) < WINDOW:
                    continue  # the same lines, or overlapping repetition in one block
                key = (apath, ai)
                prev = found.get(key)
                other = (path, lines[i][0])
                # an older copy elsewhere is the better pointer: prefer a file that is not itself new in this diff
                if prev is None or (path not in added and prev[0] in added):
                    found[key] = other
    res, run_end = [], {}  # one hit per run of consecutive windows: [path][-1] = [first index, last index, other]
    for (apath, ai), other in sorted(found.items()):
        cur = run_end.get(apath)
        if cur and ai <= cur[1] + 1:
            cur[1] = ai
        else:
            cur = [ai, ai, other]
            run_end.setdefault(apath, [])
            run_end[apath] = cur
            res.append((apath, cur))
    out = []
    for apath, (a, z, other) in res:
        first_line = norm_lines(apath, repo.text(apath))[a][0]
        out.append((apath, first_line, "copy-paste",
                    f"{z - a + WINDOW} added lines repeat {other[0]}:{other[1]}: call or share that code instead of copying it"))
    return out


def rule_duplicate_helper(repo, added):
    new = []  # (path, function) functions this branch adds: their first line is an added line
    for path in sorted(added):
        if not in_scope(path) or path.endswith(".sh"):
            continue
        text = repo.text(path)
        for f in functions_of(path, text):
            if f["first"] in added[path] or f["brace"] in added[path]:
                key = body_key(path, text, f)
                if key and key[1] >= HELPER_MIN_LINES and key[2] >= HELPER_MIN_CHARS:
                    new.append((path, f, key))
    if not new:
        return []
    want = {}
    for path, f, key in new:
        want.setdefault(key[0], []).append((path, f))
    paths = [p for p in repo.paths if in_scope(p) and not p.endswith(".sh")]
    texts = repo.read_all(paths)
    hits = []
    for path in paths:
        text = texts[path]
        for f in functions_of(path, text):
            key = body_key(path, text, f)
            if not key or key[0] not in want:
                continue
            for npath, nf in want[key[0]]:
                if (npath, nf["first"]) == (path, f["first"]):
                    continue
                hits.append((npath, nf["first"], "duplicate-helper",
                             f"{nf['name']} has the same body as {f['name']} at {path}:{f['first']}: use that one"))
    seen, out = set(), []
    for h in sorted(hits):  # one hit per new function: its first twin
        if (h[0], h[1]) not in seen:
            seen.add((h[0], h[1]))
            out.append(h)
    return out


def rule_todo(repo, added):
    hits = []
    for path in sorted(added):
        if path in TODO_EXEMPT or not path.endswith(TODO_SCAN) or path.startswith(("third_party/", "tests/data/", "website/")):
            continue
        text = repo.text(path).split("\n")
        for n in sorted(added[path]):
            s = text[n - 1] if n <= len(text) else ""
            m = TODO_RE.search(s)
            if m and not TODO_REF.search(s):
                hits.append((path, n, "todo", f"{m.group(1)} with no issue (#123) or queue id: file it and name it, or fix it now"))
    return hits


def _snake(stem):
    return re.sub(r"(?<=[a-z0-9])(?=[A-Z])", "_", stem).lower()


def rule_untested_file(repo, new):
    hits = []
    amap = load_areas(repo)
    for path in sorted(new):
        if not (path.startswith("src/") and path.endswith(CPP_EXT)):
            continue
        stem = os.path.splitext(os.path.basename(path))[0]
        if amap and any(g != "*" and not re.fullmatch(r"[\w/.-]+/\*", g) and glob_match(g, path) for g, _ in amap.get("paths", [])):
            continue
        pats = {stem, _snake(stem)} if len(stem) >= 4 else {stem}
        named = False
        for pat in pats:
            out = git("grep", "-l", "-w", "-F", "-e", pat, repo.tip, "--", "tests", cwd=repo.cwd, check=False)
            if out.strip():
                named = True
                break
        if not named:
            hits.append((path, 1, "untested-file", "no tests/areas.map [paths] line and no file under tests/ names it: add a test (or the area line)"))
    return hits


def glob_match(glob, s):
    return re.fullmatch(".*".join(re.escape(p) for p in glob.split("*")), s) is not None


def load_areas(repo):
    text = repo.text("tests/areas.map")
    sections, cur = {}, ""
    for raw in text.split("\n"):
        line = raw.split("#", 1)[0].strip()
        if not line:
            continue
        if line.startswith("["):
            cur = line.strip("[]")
            sections[cur] = []
        elif cur in ("tests", "units", "paths"):
            parts = line.split()
            if len(parts) == 2:
                sections[cur].append((parts[0], parts[1]))
    return sections


_SWITCH = (
    (re.compile(r"\bconstexpr\s+bool\s+(k\w+)"), "constexpr bool", True),
    (re.compile(r"^\s*option\s*\(\s*(\w+)", re.I), "CMake option", True),
    (re.compile(r"""(?:getenv|GetEnvironmentVariable\w*)\s*\(\s*(?:L?")([A-Z][A-Z0-9_]{3,})"|environ(?:\.get|\[)\s*\(?\s*["']([A-Z][A-Z0-9_]{3,})["']"""), "environment variable", False),
)


def rule_dead_switch(repo, added):
    hits = []
    for path in sorted(added):
        if path.startswith(("third_party/", "tests/data/")) or not path.endswith(CPP_EXT + (".py", ".cmake", ".txt", ".sh")):
            continue
        text = repo.text(path).split("\n")
        for n in sorted(added[path]):
            s = text[n - 1] if n <= len(text) else ""
            for rx, kind, code_only in _SWITCH:
                m = rx.search(s)
                if not m:
                    continue
                name = next(g for g in m.groups() if g)
                if kind == "CMake option" and not (path.endswith(".cmake") or os.path.basename(path) == "CMakeLists.txt"):
                    continue
                out = git("grep", "-n", "-w", "-F", "-e", name, repo.tip, "--", ":!changes", ":!CHANGELOG.md", cwd=repo.cwd, check=False)
                others = 0
                for ln in out.split("\n"):
                    mm = re.match(rf"^{re.escape(repo.tip)}:(.+?):(\d+):", ln)
                    if not mm or (mm.group(1) == path and int(mm.group(2)) == n):
                        continue
                    if code_only and mm.group(1).endswith(".md"):
                        continue
                    others += 1
                if not others:
                    why = {"constexpr bool": "is read nowhere: delete the switch or use it",
                           "CMake option": "is used nowhere else (no #if, no definition read): delete it",
                           "environment variable": "is named nowhere else in the repo (no test, no doc, no script sets it): a switch nobody can find"}[kind]
                    hits.append((path, n, "dead-switch", f"{kind} {name} {why}"))
    return hits


# ---------------------------------------------------------------------------------------------------- run and report

def run(cwd, base=None, tip=None):
    """-> (hits [(path, line, rule, why)], info dict)."""
    base, tip = resolve_range(cwd, base, tip)
    t0 = time.time()
    repo = Repo(cwd, base, tip)
    added, new = added_lines(cwd, base, tip)
    hits = []
    hits += rule_long_function(repo, added)
    hits += rule_copy_paste(repo, added)
    hits += rule_duplicate_helper(repo, added)
    hits += rule_todo(repo, added)
    hits += rule_untested_file(repo, new)
    hits += rule_dead_switch(repo, added)
    hits.sort(key=lambda h: (RULES.index(h[2]), h[0], h[1]))
    info = {"base": base, "tip": tip, "files": len(added), "lines": sum(len(v) for v in added.values()), "s": time.time() - t0}
    return hits, info


def report(hits, info, enforce, out=sys.stdout):
    print(f"slop_check: {info['lines']} added line(s) in {info['files']} file(s), {info['base'][:9]}..{info['tip'][:9]}, {info['s']:.1f} s", file=out)
    for path, line, rule, why in hits:
        mark = "" if rule in enforce else " (report only)"
        print(f"{path}:{line}: {rule}: {why}{mark}", file=out)
    n = len(hits)
    print(f"slop_check: {n} hit(s)" + ("" if n else ", clean") + ("; enforced: " + ",".join(sorted(enforce)) if enforce else "; report-only"), file=out)


def write_summary(hits, info):
    f = os.environ.get("GITHUB_STEP_SUMMARY")
    if not f:
        return
    with open(f, "a", encoding="utf-8") as fh:
        fh.write(f"### slop_check (report-only)\n\n{info['lines']} added line(s) in {info['files']} file(s): {len(hits)} hit(s)\n\n")
        if hits:
            fh.write("| rule | where | why |\n|---|---|---|\n")
            for path, line, rule, why in hits:
                fh.write(f"| {rule} | `{path}:{line}` | {why.replace('|', '/')} |\n")


def append_tsv(hits, info, cwd, tsv):
    if not tsv or os.environ.get("GITHUB_ACTIONS"):
        return
    d = os.path.dirname(tsv)
    if not os.path.isdir(d):
        return
    branch = git("rev-parse", "--abbrev-ref", "HEAD", cwd=cwd, check=False).strip()
    sha = git("rev-parse", "--short", info["tip"], cwd=cwd, check=False).strip()
    day = time.strftime("%Y-%m-%d")
    rows = "".join(f"{day}\t{branch}\t{sha}\t{rule}\t{path}\t{line}\t{why}\n" for path, line, rule, why in hits)
    if rows:
        with open(tsv, "a", encoding="utf-8") as fh:
            fh.write(rows)


def main(argv):
    base = tip = None
    enforce = set(ENFORCE)
    tsv = os.environ.get("SF_SLOP_TSV", os.path.expanduser("~/Work/.sf/stats/slop.tsv"))
    a = argv[1:]
    if a[:1] == ["--self-test"]:
        sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "tests"))
        import slop_check_test
        return slop_check_test.main()
    while a:
        k = a.pop(0)
        if k == "--base" and a:
            base = a.pop(0)
        elif k == "--tip" and a:
            tip = a.pop(0)
        elif k == "--enforce" and a:
            enforce = {r for r in a.pop(0).split(",") if r}
        elif k == "--tsv" and a:
            tsv = a.pop(0)
        else:
            print(__doc__, file=sys.stderr)
            return 2
    bad = enforce - set(RULES)
    if bad:
        print(f"slop_check: unknown rule(s) {', '.join(sorted(bad))}", file=sys.stderr)
        return 2
    try:
        hits, info = run(os.getcwd(), base, tip)
    except (GitError, OSError) as e:
        print(f"slop_check: {e}", file=sys.stderr)
        return 2
    report(hits, info, enforce)
    write_summary(hits, info)
    append_tsv(hits, info, os.getcwd(), tsv)
    return 1 if any(h[2] in enforce for h in hits) else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
