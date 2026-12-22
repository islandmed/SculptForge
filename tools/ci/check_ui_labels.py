#!/usr/bin/env python3
# SculptForge - open source digital sculpting
# SPDX-License-Identifier: GPL-3.0-or-later
"""A CMake test that opens the app's window or GL context carries the `ui` label (retro 98: texture_16k_frames_* was `bench;nightly`).

    tools/ci/check_ui_labels.py [--root DIR | --ref GITREF]
    tools/ci/check_ui_labels.py --self-test

Packages, ci.yml and nightly.yml run `ctest -LE ui` on runners without a GL display, so a test that runs `sculptforge --ui-test`
(or --ui-serve, --bench-view, --measure-*, --calibrate-quick) without LABELS ui ran headless there and went red on every platform
(run 48071396159). This reads every CMakeLists.txt / *.cmake (statically, no configure: seconds): add_test() commands that name one of
those flags, directly or through a variable such as ${args}, and the LABELS that set_tests_properties() / set_property(TEST) give them
(compared by the name as written, so `ui_${name}` matches `ui_${name}`). Reports file:line of each add_test with no `ui` label.
--ref reads the files from a git ref (a READY branch) instead of the work tree. Exit 0 ok, 1 refused, 2 usage error.
"""
import os
import re
import subprocess
import sys

# app flags that need a window or a GL context (src/main.cpp): the headless ones (--version, --*-selftest, --run alone) are not here
GL_FLAGS = ("--ui-test", "--ui-serve", "--bench-view", "--measure-idle", "--measure-stroke", "--measure-key-nav", "--calibrate-quick")


def strip_comments(text):
    """Drop `# ...` comments (not inside a quoted string); keeps newlines so line numbers hold."""
    out, i, n, q = [], 0, len(text), False
    while i < n:
        c = text[i]
        if q:
            if c == "\\" and i + 1 < n:
                out.append(text[i:i + 2]); i += 2; continue
            if c == '"':
                q = False
        elif c == '"':
            q = True
        elif c == "#":
            if text.startswith("#[[", i):  # bracket comment
                j = text.find("]]", i)
                j = n if j < 0 else j + 2
                out.append("\n" * text.count("\n", i, j)); i = j; continue
            while i < n and text[i] != "\n":
                i += 1
            continue
        out.append(c); i += 1
    return "".join(out)


def commands(text):
    """Yield (line, name, [argument tokens]) for each CMake command call."""
    text = strip_comments(text)
    for m in re.finditer(r"(?m)^[ \t]*([A-Za-z_]\w*)[ \t]*\(", text):
        i, depth, q, start = m.end(), 1, False, m.end()
        while i < len(text) and depth:
            c = text[i]
            if q:
                if c == "\\":
                    i += 1
                elif c == '"':
                    q = False
            elif c == '"':
                q = True
            elif c == "(":
                depth += 1
            elif c == ")":
                depth -= 1
            i += 1
        body = text[start:i - 1]
        toks = re.findall(r'"(?:\\.|[^"\\])*"|[^\s()]+|[()]', body)
        yield text.count("\n", 0, m.start()) + 1, m.group(1).lower(), [t.strip('"') for t in toks if t not in "()"]


def scan(files):
    """files: {path: text}. Returns [(path, line, test name)] for each GL test without the `ui` label."""
    gl_vars, tests, labels = set(), {}, {}
    cmds = [(p, ln, c, a) for p, t in sorted(files.items()) for ln, c, a in commands(t)]
    for _ in range(2):  # a variable can name another one
        for p, ln, c, a in cmds:
            if c == "set" and len(a) > 1:
                var, rest = a[0], a[1:]
            elif c == "list" and len(a) > 2 and a[0].upper() == "APPEND":
                var, rest = a[1], a[2:]
            else:
                continue
            if any(f in t for t in rest for f in GL_FLAGS) or any(f"${{{v}}}" in t for t in rest for v in gl_vars):
                gl_vars.add(var)
    for p, ln, c, a in cmds:
        if c == "add_test" and a and a[0] == "NAME" and "COMMAND" in a:
            cmd = a[a.index("COMMAND") + 1:]
            if any(f in t for t in cmd for f in GL_FLAGS) or any(f"${{{v}}}" in t for t in cmd for v in gl_vars):
                tests.setdefault(a[1], (p, ln))
        elif c == "set_tests_properties" and "PROPERTIES" in a:
            names, props = a[:a.index("PROPERTIES")], a[a.index("PROPERTIES") + 1:]
            for k in range(0, len(props) - 1, 2):
                if props[k] == "LABELS":
                    for n in names:
                        labels.setdefault(n, set()).update(props[k + 1].split(";"))
        elif c == "set_property" and a and a[0] == "TEST" and "PROPERTY" in a:
            i = a.index("PROPERTY")
            if a[i + 1:i + 2] == ["LABELS"]:
                for n in a[1:i]:
                    labels.setdefault(n, set()).update(";".join(a[i + 2:]).split(";"))
    return [(p, ln, n) for n, (p, ln) in sorted(tests.items(), key=lambda kv: kv[1]) if "ui" not in labels.get(n, ())]


def read_tree(root):
    out = {}
    for d, dirs, names in os.walk(root):
        dirs[:] = [x for x in dirs if not (x.startswith(("build", ".")) or x in ("third_party", "node_modules"))]
        for n in names:
            if n == "CMakeLists.txt" or n.endswith(".cmake"):
                path = os.path.join(d, n)
                with open(path, encoding="utf-8", errors="replace") as f:
                    out[os.path.relpath(path, root)] = f.read()
    return out


def read_ref(ref):
    names = subprocess.run(["git", "ls-tree", "-r", "--name-only", ref], capture_output=True, text=True, check=True).stdout.split("\n")
    out = {}
    for n in names:
        if (os.path.basename(n) == "CMakeLists.txt" or n.endswith(".cmake")) and not n.startswith(("third_party/", "build")):
            out[n] = subprocess.run(["git", "show", f"{ref}:{n}"], capture_output=True, text=True, check=True).stdout
    return out


def self_test():
    bad = """
    # add_test(NAME commented COMMAND sculptforge --ui-test x.sfui)
    add_test(NAME a_unlabelled COMMAND sculptforge --ui-test x.sfui)
    add_test(NAME b_labelled COMMAND sculptforge --ui-test x.sfui)
    set_tests_properties(b_labelled PROPERTIES LABELS ui TIMEOUT 9)
    foreach(size 2k 8k)
      add_test(NAME frames_${size} COMMAND sculptforge --ui-test f_${size}.sfui)
      set_tests_properties(frames_${size} PROPERTIES LABELS "bench;nightly" TIMEOUT 900)
    endforeach()
    function(helper name)
      set(args --ui-test ${name}.sfui ${ARGN})
      add_test(NAME ui_${name} COMMAND sculptforge ${args})
      add_test(NAME ui_warm_${name} COMMAND python3 warm.py client -- ${args})
      set_tests_properties(ui_${name} PROPERTIES LABELS ui)
    endfunction()
    add_test(NAME c_measure COMMAND sculptforge --run "new_sphere" --measure-stroke 1.5)
    set_property(TEST c_measure PROPERTY LABELS "ui;nightly")
    add_test(NAME d_headless COMMAND sculptforge --splash-selftest)
    add_test(NAME e_unit COMMAND sculptforge_tests --nightly x)
    set_tests_properties(d_headless PROPERTIES LABELS nightly)
    """
    got = sorted(n for _, _, n in scan({"CMakeLists.txt": bad}))
    want = ["a_unlabelled", "frames_${size}", "ui_warm_${name}"]
    ok = got == want
    ok &= scan({"CMakeLists.txt": bad.replace("a_unlabelled", "a_ok").replace("frames_", "fr_")
                .replace("bench;nightly", "ui;bench").replace("ui_warm_${name}", "w_${name}").replace(
                    "set_tests_properties(ui_${name} PROPERTIES LABELS ui)",
                    "set_tests_properties(ui_${name} w_${name} PROPERTIES LABELS ui)")
                .replace("add_test(NAME a_ok COMMAND sculptforge --ui-test x.sfui)",
                         "add_test(NAME a_ok COMMAND sculptforge --ui-test x.sfui)\n set_tests_properties(a_ok PROPERTIES LABELS ui)")}) == []
    print("self-test " + ("ok" if ok else f"FAILED: got {got}, want {want}"))
    return 0 if ok else 1


def main(argv):
    if argv == ["--self-test"]:
        return self_test()
    if argv and argv[0] == "--ref" and len(argv) == 2:
        files, where = read_ref(argv[1]), argv[1]
    elif argv and argv[0] == "--root" and len(argv) == 2:
        files, where = read_tree(argv[1]), argv[1]
    elif not argv:
        files, where = read_tree("."), "."
    else:
        print(__doc__); return 2
    if not any(c == "add_test" for t in files.values() for _, c, _ in commands(t)):
        print(f"check_ui_labels: no add_test found in {where}: wrong folder?"); return 2
    bad = scan(files)
    for p, ln, n in bad:
        print(f"{p}:{ln}: test {n} runs the app with a window/GL flag ({', '.join(GL_FLAGS)}) but has no `ui` label: "
              "`ctest -LE ui` (Packages, ci.yml, nightly.yml) runs it headless and it fails. Add ui to its LABELS.")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
