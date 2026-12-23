#!/usr/bin/env python3
"""platform_filter.py: which of a change's files make a pull request a PLATFORM change (full Win/mac matrix)?

  platform_filter.py LIST FILES [--cmake-patch P] [--cmake-text T]
  platform_filter.py --self-test

LIST is tools/ci/platform_paths.txt. Its non-comment lines:
  REGEX     a path matching it is a platform path
  -REGEX    a path matching it is NOT one, unless CMake names it (below)  (third_party licence, notice, readme, text and json files)
  +REGEX    a path matching it counts again after a '-' line (CMakeLists.txt stays whole)
FILES: the changed paths, one per line. --cmake-text T: a file holding the base's CMakeLists.txt, then every other CMakeLists.txt and *.cmake of the tree, each after a line '@@@ <path>'; a '-' path that
that text names (the path itself, or relative to the CMake file's own folder, or a glob over its folder: dir/*, dir/**; a CMake file in a folder above that uses GLOB counts every file below it) still counts: CMake reads or packages it. Without
--cmake-text a '-' path counts (fail closed). --cmake-patch P: the diff hunks of CMakeLists.txt; when EVERY changed line is a test
registration (sculptforge_ui_test(, add_test(, set_tests_properties() or a '#' comment (or blank), CMakeLists.txt is not a platform
path for this change. So is a further line of an add_test( or set_tests_properties( call when the hunk shows that call from its first to its
last line and names no platform (whole_calls), and no if() open at that place in the base's CMakeLists.txt names one (--cmake-text; without it: kept); a cut call, a mixed hunk, a target_sources, option() or find_package line, or no patch at all keeps it.
Prints the platform files (first 3 per line of output are enough for a reason) and exits 0 = platform, 1 = none.
ci.yml (job Changes) fetches this file from the pull request's BASE, like the list, so a change can't narrow it for its own run;
~/Work/.sf/platform-paths.sh embeds the same rule (keep the two in step: both run --self-test).
"""
import os
import re
import sys

MARKER = "#filter-ok"  # the completion line the caller requires (and strips)
TEST_LINE = re.compile(r"^\s*((sculptforge_ui_test|add_test|set_tests_properties)\s*\(|#|$)", re.I)


def parse_list(text):
    inc, skip, keep = [], [], []
    for ln in text.splitlines():
        s = ln.rstrip()
        if not s.strip() or s.lstrip().startswith("#"):
            continue
        if s[0] == "-":
            skip.append(re.compile(s[1:]))
        elif s[0] == "+":
            keep.append(re.compile(s[1:]))
        else:
            inc.append(re.compile(s))
    return inc, skip, keep


def parse_cmake(text):
    """the base's CMake files as [(folder, text)]: a line '@@@ <path>' starts the next file (no marker: the top CMakeLists.txt)"""
    if text is None:
        return None
    parts, cur, buf = [], "", []
    for ln in text.splitlines():
        if ln.startswith("@@@ "):
            parts.append((cur, "\n".join(buf)))
            cur, buf = ln[4:].strip().rpartition("/")[0], []
        else:
            buf.append(ln)
    parts.append((cur, "\n".join(buf)))
    return parts


def referenced(path, parts):
    """some CMake file names the path (whole, or relative to its own folder), globs over a folder that holds it, or (a CMake file in
    a folder above it) globs at all: it reads or packages it"""
    for d, body in parts:
        if path in body:  # (any CMake file, from any folder: CMAKE_SOURCE_DIR-relative)
            return True
        if d and not path.startswith(d + "/"):
            continue
        rel = path[len(d) + 1:] if d else path
        if rel in body or (d and "GLOB" in body.upper()):
            return True
        segs = rel.split("/")
        for i in range(1, len(segs)):
            a = "/".join(segs[:i])
            if a + "/*" in body or a + "/**" in body:
                return True
    return False


CALL = re.compile(r"^\s*(add_test|set_tests_properties)\s*\(", re.I)
PLATFORM = re.compile(r"(?<![A-Za-z0-9])(win|win32|win64|windows|wince|msvc[0-9]*|mingw|cygwin|apple|darwin|mac|macosx?|osx|ios|iphoneos|ipados|android|linux|unix|bsd|posix"
                      r"|platform|system|powershell|pwsh)(?![A-Za-z0-9])", re.I)


def whole_calls(side):
    """the indexes of a hunk side's lines that lie in an add_test( / set_tests_properties( call read from its first to its last line.
    Anything unclear covers nothing: a call the hunk cuts, text behind its ')', a quote that spans lines, a bracket string or comment,
    a line that names a platform in the call or above it in the hunk (an if(APPLE) around it; comments aside)"""
    code = []
    for ln in side:
        if ln.count('"') % 2 or "\\" in ln or re.search(r"\[=*\[|\]=*\]", ln):
            return set()
        code.append(re.sub(r'"[^"]*"', lambda m: re.sub(r"[()#]", "_", m.group(0)), ln).split("#")[0])
    covered, i = set(), 0
    while i < len(code):
        if not CALL.match(code[i]):
            i += 1
            continue
        depth = 0
        for j in range(i, len(code)):
            if j > i and re.match(r"\s*[A-Za-z_]\w*\s*\(", code[j]):
                return set()  # (another command before this one's ')')
            for k, ch in enumerate(code[j]):
                depth += (ch == "(") - (ch == ")")
                if ch == ")" and depth == 0:
                    if code[j][k + 1:].strip():
                        return set()
                    break
            if depth == 0:
                if any(PLATFORM.search(c) for c in code[:j + 1]):
                    return covered
                covered.update(range(i, j + 1))
                break
        else:
            return covered  # (the hunk ends inside this call: it covers nothing)
        i = j + 1
    return covered


def under_platform(old, base):
    """an if() that names a platform is open where the hunk's old lines sit in the base's CMakeLists.txt (every place they fit; none = yes)"""
    text, n = base.splitlines(), len(old)
    at = [i for i in range(len(text) - n + 1) if text[i:i + n] == old] if n else []
    stack, cond, depth = [], None, 0
    for i, ln in enumerate(text[:at[-1]] if at else []):
        if i in at and any(stack):
            return True
        code = re.sub(r'"[^"]*"', lambda m: re.sub(r"[()#]", "_", m.group(0)), ln).split("#")[0]
        m = re.match(r"\s*(if|elseif|endif)\s*\(", code, re.I) if cond is None else None
        if m and m.group(1).lower() == "endif":
            stack = stack[:-1]
        elif m:
            if m.group(1).lower() == "if":
                stack.append(False)
            cond = ""
        if cond is not None:  # (a condition may take several lines; else() keeps its if's answer)
            cond += code + "\n"
            depth += code.count("(") - code.count(")")
            if depth <= 0:
                if stack and PLATFORM.search(cond):
                    stack[-1] = True
                cond, depth = None, 0
    return not at or any(stack) or cond is not None


def cmake_tests_only(patch, base=None):
    """every +/- line of the CMakeLists.txt diff is a test registration, part of a whole one (whole_calls) or a comment (no patch = not provable)"""
    if not patch:
        return False
    hunks = []
    for ln in patch.splitlines():
        if ln.startswith("@@"):
            hunks.append([])
        elif hunks and not ln.startswith("\\"):  # (a git diff's file headers come before the first hunk; '\ No newline at end of file')
            hunks[-1].append(ln)
    changed = 0
    for h in hunks:
        for sign in "+-":
            side = [ln for ln in h if ln[:1] != ("-" if sign == "+" else "+")]
            covered = None
            for i, ln in enumerate(side):
                if ln[:1] != sign:
                    continue
                changed += 1
                if TEST_LINE.match(ln[1:]):
                    continue
                if covered is None:
                    old = [s[1:] for s in h if s[:1] != "+"]
                    covered = set() if base is None or under_platform(old, base) else whole_calls([s[1:] for s in side])
                if i not in covered:
                    return False
    return changed > 0


def classify(list_text, files, cmake_patch=None, cmake_text=None):
    inc, skip, keep = parse_list(list_text)
    parts = parse_cmake(cmake_text)
    hits = []
    for f in files:
        f = f.strip()
        if not f or not any(r.search(f) for r in inc):
            continue
        if f == "CMakeLists.txt" and cmake_tests_only(cmake_patch, parts[0][1] if parts else None):
            continue
        if any(r.search(f) for r in skip) and not any(r.search(f) for r in keep) \
                and parts is not None and not referenced(f, parts):
            continue
        hits.append(f)
    return hits


def selftest():
    lst = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "platform_paths.txt")).read()
    cm = "target_sources(x PRIVATE third_party/xatlas/xatlas.cpp)\ninstall(FILES third_party/wasmtime/CRATE_NOTICES.md DESTINATION d)\n" \
         "file(READ third_party/gnm/shapes.json S)\nfile(GLOB T third_party/pack/*)\n" \
         "@@@ third_party/lib/CMakeLists.txt\ninstall(FILES data.json notes.md DESTINATION d)\n" \
         "@@@ third_party/g/CMakeLists.txt\nfile(GLOB X *.json)\n" \
         "@@@ cmake/Foo.cmake\nfile(READ ${CMAKE_SOURCE_DIR}/third_party/foo/table.json T)\n"
    fail = 0

    def ok(name, files, want, patch=None, text=cm):
        nonlocal fail
        if text is cm and patch:  # (the base holds the hunks' old lines, as a real one does)
            text = "".join(ln[1:] + "\n" for ln in patch.splitlines() if ln[:1] in " -") + cm
        got = bool(classify(lst, files, patch, text))
        if got != want:
            fail = 1
        print(("ok   " if got == want else "FAIL ") + name + ("" if got == want else " (want %s, got %s)" % (want, got)))

    ok("third_party/glr/LICENSE: no", ["third_party/glr/LICENSE"], False)
    ok("third_party/glr/metadata.json, unreferenced: no", ["third_party/glr/metadata.json"], False)
    ok("third_party/xatlas/xatlas.cpp: yes", ["third_party/xatlas/xatlas.cpp"], True)
    ok("third_party/gnm/SOURCE.txt: no", ["third_party/gnm/SOURCE.txt"], False)
    ok("third_party/README.md, COPYING, NOTICE: no", ["third_party/README.md", "third_party/a/COPYING.txt", "third_party/a/NOTICE"], False)
    ok("a .json CMake embeds: yes", ["third_party/gnm/shapes.json"], True)
    ok("a .md CMake installs: yes", ["third_party/wasmtime/CRATE_NOTICES.md"], True)
    ok("a file in a folder CMake globs: yes", ["third_party/pack/LICENSE"], True)
    ok("a header (third_party/stb/stb_image.h): yes", ["third_party/stb/stb_image.h"], True)
    ok("third_party/x/CMakeLists.txt: yes (kept whole)", ["third_party/x/CMakeLists.txt"], True)
    ok("licence + one source file: yes", ["third_party/glr/LICENSE", "third_party/glr/glr.cpp"], True)
    ok("no CMake text: a skipped path still counts (fail closed)", ["third_party/glr/LICENSE"], True, text=None)
    ok("third_party/lib/CMakeLists.txt install(FILES data.json): data.json is platform", ["third_party/lib/data.json"], True)
    ok("  and its notes.md", ["third_party/lib/notes.md"], True)
    ok("  but an unnamed file in that folder is not", ["third_party/lib/other.json"], False)
    ok("  nor a file of the same name in another folder", ["third_party/other/data.json"], False)
    ok("a sub-folder CMake with a GLOB: its folder's json is platform", ["third_party/g/deep/x.json"], True)
    ok("a cmake/*.cmake that file(READ)s a third_party json: platform", ["third_party/foo/table.json"], True)
    ok("packaging/x.txt: yes", ["packaging/x.txt"], True)
    ok("src/app/Tablet.cpp: yes", ["src/app/Tablet.cpp"], True)
    ok("lib file: no", ["src/core/Mesh.cpp"], False)
    hunk = lambda *ls: "@@ -1,3 +1,4 @@\n context\n" + "\n".join(ls) + "\n"
    ok("CMakeLists.txt, a ui_test line: no", ["CMakeLists.txt"], False, hunk("+    sculptforge_ui_test(a_b a_b --size 1x1)"))
    ok("CMakeLists.txt, add_test + set_tests_properties + comment: no", ["CMakeLists.txt"], False,
       hunk("+  add_test(NAME x COMMAND y)", "-  set_tests_properties(x PROPERTIES TIMEOUT 5)", "+  # why", "+"))
    ok("CMakeLists.txt, a target_sources line: yes", ["CMakeLists.txt"], True, hunk("+  target_sources(a PRIVATE b.cpp)"))
    ok("CMakeLists.txt, an option() line: yes", ["CMakeLists.txt"], True, hunk("+option(X \"y\" ON)"))
    ok("CMakeLists.txt, a find_package line: yes", ["CMakeLists.txt"], True, hunk("+find_package(Z REQUIRED)"))
    ok("CMakeLists.txt, a mixed hunk: yes", ["CMakeLists.txt"], True,
       hunk("+  sculptforge_ui_test(a a)", "+  target_sources(a PRIVATE b.cpp)"))
    ok("CMakeLists.txt, no patch (too big for the API): yes", ["CMakeLists.txt"], True, None)
    ok("CMakeLists.txt tests-only + a src/app/Win file: yes", ["CMakeLists.txt", "src/app/WinShell.cpp"], True, hunk("+  add_test(NAME x COMMAND y)"))
    # a call over several lines (12-23: 2 of 21 full matrices ran for a test's property on its second line)
    two = ["+  set_tests_properties(ui_a PROPERTIES", '+                       ENVIRONMENT "SF_A=1;SF_B=(2)") # why']
    ok("a whole set_tests_properties over two lines: no", ["CMakeLists.txt"], False, hunk(*two))
    ok("a whole add_test over three lines, its property removed: no", ["CMakeLists.txt"], False,
       hunk("+  add_test(NAME x COMMAND ${P} -I", "+    # why", "+    a.py)", "-  set_tests_properties(x PROPERTIES", "-    TIMEOUT 5)"))
    ok("one line changed in a call the hunk shows whole: no", ["CMakeLists.txt"], False, "@@ -1,3 +1,3 @@\n   add_test(NAME x\n-    COMMAND a\n+    COMMAND b\n     WORKING_DIRECTORY c)\n")
    ok("  the hunk starts inside the call: yes", ["CMakeLists.txt"], True, "@@ -2,3 +2,3 @@\n     NAME x\n-    COMMAND a\n+    COMMAND b\n     WORKING_DIRECTORY c)\n")
    ok("  the hunk ends inside the call: yes", ["CMakeLists.txt"], True, "@@ -1,3 +1,3 @@\n   add_test(NAME x\n-    COMMAND a\n+    COMMAND b\n     WORKING_DIRECTORY c\n")
    ok("  the call begins in another hunk: yes", ["CMakeLists.txt"], True, "@@ -1,1 +1,2 @@\n+  add_test(NAME x\n@@ -9,1 +10,2 @@\n+    COMMAND b)\n")
    for word in ("$<PLATFORM_ID:Windows>", "WIN32", "sf_mac", "${CMAKE_SYSTEM_NAME}", "APPLE", "MACOSX_BUNDLE", "IPHONEOS_DEPLOYMENT_TARGET"):
        ok("a line of the call names a platform (%s): yes" % word, ["CMakeLists.txt"], True, hunk(two[0], "+    TIMEOUT 5", "+    LABELS %s)" % word))
    ok("the call under an unchanged if(APPLE): yes", ["CMakeLists.txt"], True, "@@ -1,1 +1,3 @@\n if(APPLE)\n" + "\n".join(two) + "\n")
    ok("  an if(WIN32) below the call: no", ["CMakeLists.txt"], False, hunk(*two) + " if(WIN32)\n")
    ok("  an if(WIN32) between two calls: yes", ["CMakeLists.txt"], True, hunk(*two) + " if(WIN32)\n" + "\n".join(two) + "\n")
    # an if() further up than the hunk shows, read from the base's file
    far = lambda head, tail="endif()\n": head + "".join("set(v%d 1)\n" % i for i in range(9)) + " context\n" + tail
    p2 = "@@ -40,1 +40,3 @@\n  context\n" + "\n".join(two) + "\n"
    for head, want in (("if(APPLE)\n", True), ("if(X AND\n   NOT WIN32) # why\n", True), ("if(APPLE)\nelse()\n", True), ("if(X)\nelseif(MSVC)\n", True),
                       ("if(WIN32)\n  if(X)\n", True), ("if(BUILD_TESTING) # not on WIN32\n", False), ("if(APPLE)\n  set(a b)\nendif()\nif(X)\n", False)):
        ok("the base has %r above the hunk: %s" % (head, "yes" if want else "no"), ["CMakeLists.txt"], want, p2, far(head))
    ok("  the same lines twice in the base, once under if(APPLE): yes", ["CMakeLists.txt"], True, p2, far("if(X)\n") + far("if(APPLE)\n"))
    ok("  the hunk's lines are not in the base's text: yes", ["CMakeLists.txt"], True, p2, "set(a b)\n")
    ok("  no base text: yes", ["CMakeLists.txt"], True, p2, None)
    ok("a whole call, then a target_sources line: yes", ["CMakeLists.txt"], True, hunk(*two, "+  target_sources(a PRIVATE b.cpp)"))
    ok("a target_sources over two lines: yes", ["CMakeLists.txt"], True, hunk("+  target_sources(a PRIVATE", "+    b.cpp)"))
    ok("something behind the call's ')': yes", ["CMakeLists.txt"], True, hunk(two[0], "+    TIMEOUT 5) add_definitions(-DX)"))
    ok("another command before the call's ')': yes", ["CMakeLists.txt"], True, hunk(two[0], "+  option(X y ON)", "+    TIMEOUT 5)"))
    ok("a quote over two lines: yes", ["CMakeLists.txt"], True, hunk(two[0], '+    ENVIRONMENT "A=1', '+    B=2")'))
    ok("a bracket string: yes", ["CMakeLists.txt"], True, hunk(two[0], "+    LABELS [[a)", "+    b]])"))
    ok("a line of another call beside a whole one: yes", ["CMakeLists.txt"], True, hunk(*two, "+    src/x.cpp"))
    ok("cmake/Foo.cmake with a test line: yes (only CMakeLists.txt is relaxed)", ["cmake/Foo.cmake"], True, hunk("+  add_test(NAME x COMMAND y)"))
    # the CLI contract (reviewer-be 12-20): exit 2 and no marker on a crash; the marker last on a finished run
    import subprocess
    import tempfile
    me = os.path.abspath(__file__)
    r = subprocess.run([sys.executable, "-I", me, "/nonexistent/list", "/nonexistent/files"], capture_output=True, text=True)
    good = r.returncode == 2 and MARKER not in r.stdout
    print(("ok   " if good else "FAIL ") + "a crash (unreadable list): exit 2, no completion marker")
    fail |= not good
    with tempfile.TemporaryDirectory() as d:
        lp, fp = os.path.join(d, "l"), os.path.join(d, "f")
        open(lp, "w").write("^third_party/\n")
        for body, want in (("third_party/x.c\n", 0), ("src/a.c\n", 1)):
            open(fp, "w").write(body)
            r = subprocess.run([sys.executable, "-I", me, lp, fp], capture_output=True, text=True)
            good = r.returncode == want and r.stdout.rstrip("\n").endswith(MARKER)
            print(("ok   " if good else "FAIL ") + "a finished run (exit %d): the marker is the last line" % want)
            fail |= not good
    return fail


def run(argv):
    if "--self-test" in argv:
        rc = selftest()
        if rc == 0:
            print("platform_filter OK")
        return rc
    args = [a for a in argv if not a.startswith("--")]
    opt = {argv[i]: argv[i + 1] for i in range(len(argv) - 1) if argv[i] in ("--cmake-patch", "--cmake-text")}
    args = [a for a in args if a not in opt.values()]
    if len(args) != 2:
        print(__doc__)
        return 2
    rd = lambda p: open(p, encoding="utf-8", errors="replace").read()
    hits = classify(rd(args[0]), rd(args[1]).splitlines(),
                    rd(opt["--cmake-patch"]) if "--cmake-patch" in opt else None,
                    rd(opt["--cmake-text"]) if "--cmake-text" in opt else None)
    print("\n".join(hits))
    return 0 if hits else 1


def main(argv):
    """exit 0 = platform files printed, 1 = none, 2 = the filter itself failed. A run that finished prints MARKER as its last line:
    the caller trusts exit 0/1 only with it (a crash, a syntax error or a kill must never read as 'not platform': fail closed)"""
    try:
        rc = run(argv)
    except Exception as e:  # noqa: BLE001
        print("platform filter crashed: %r" % (e,), file=sys.stderr)
        return 2
    if "--self-test" not in argv and rc in (0, 1):
        print(MARKER)
    return rc


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
