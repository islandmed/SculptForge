#!/usr/bin/env python3
"""platform_filter.py: which of a change's files make a pull request a PLATFORM change (full Win/mac matrix)?

  platform_filter.py LIST FILES [--cmake-patch P] [--cmake-text T]
  platform_filter.py --self-test

LIST is tools/ci/platform_paths.txt. Its non-comment lines:
  REGEX     a path matching it is a platform path
  -REGEX    a path matching it is NOT one, unless CMake names it (below)  (third_party licence, notice, readme, text and json files)
  +REGEX    a path matching it counts again after a '-' line (CMakeLists.txt stays whole)
FILES: the changed paths, one per line. --cmake-text T: a file holding the base's CMakeLists.txt and cmake/*.cmake; a '-' path that
that text names (the path itself, or a glob over its folder: dir/*, dir/**) still counts: CMake reads or packages it. Without
--cmake-text a '-' path counts (fail closed). --cmake-patch P: the diff hunks of CMakeLists.txt; when EVERY changed line is a test
registration (sculptforge_ui_test(, add_test(, set_tests_properties() or a '#' comment (or blank), CMakeLists.txt is not a platform
path for this change; a mixed hunk, a target_sources, option() or find_package line, or no patch at all keeps it.
Prints the platform files (first 3 per line of output are enough for a reason) and exits 0 = platform, 1 = none.
ci.yml (job Changes) fetches this file from the pull request's BASE, like the list, so a change can't narrow it for its own run;
~/Work/.sf/platform-paths.sh embeds the same rule (keep the two in step: both run --self-test).
"""
import os
import re
import sys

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


def referenced(path, cmake_text):
    """CMake names the path, or globs over a folder that holds it"""
    if path in cmake_text:
        return True
    parts = path.split("/")
    for i in range(1, len(parts)):
        d = "/".join(parts[:i])
        if d + "/*" in cmake_text or d + "/**" in cmake_text:
            return True
    return False


def cmake_tests_only(patch):
    """every +/- line of the CMakeLists.txt diff is a test registration or a comment (no patch = not provable)"""
    if not patch:
        return False
    lines = patch.splitlines()
    lines = lines[next((i for i, ln in enumerate(lines) if ln.startswith("@@")), len(lines)):]  # (a git diff's file headers come before it)
    changed = [ln[1:] for ln in lines if ln and ln[0] in "+-"]
    return bool(changed) and all(TEST_LINE.match(c) for c in changed)


def classify(list_text, files, cmake_patch=None, cmake_text=None):
    inc, skip, keep = parse_list(list_text)
    hits = []
    for f in files:
        f = f.strip()
        if not f or not any(r.search(f) for r in inc):
            continue
        if f == "CMakeLists.txt" and cmake_tests_only(cmake_patch):
            continue
        if any(r.search(f) for r in skip) and not any(r.search(f) for r in keep) \
                and cmake_text is not None and not referenced(f, cmake_text):
            continue
        hits.append(f)
    return hits


def selftest():
    lst = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "platform_paths.txt")).read()
    cm = "target_sources(x PRIVATE third_party/xatlas/xatlas.cpp)\ninstall(FILES third_party/wasmtime/CRATE_NOTICES.md DESTINATION d)\n" \
         "file(READ third_party/gnm/shapes.json S)\nfile(GLOB T third_party/pack/*)\n"
    fail = 0

    def ok(name, files, want, patch=None, text=cm):
        nonlocal fail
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
    ok("cmake/Foo.cmake with a test line: yes (only CMakeLists.txt is relaxed)", ["cmake/Foo.cmake"], True, hunk("+  add_test(NAME x COMMAND y)"))
    return fail


def main(argv):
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


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
