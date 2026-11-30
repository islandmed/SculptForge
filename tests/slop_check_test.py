#!/usr/bin/env python3
# SculptForge - open source digital sculpting
# SPDX-License-Identifier: GPL-3.0-or-later
"""Fixtures for tools/ci/slop_check.py: every rule has a hit and a near miss, in a throw-away git repository.

    python3 -I tests/slop_check_test.py          (ctest slop_check; also `tools/ci/slop_check.py --self-test`)

A repository gets a base commit (origin/main) and a branch commit; the check then judges the branch's added lines. A rule that
stops firing, or starts firing on the near miss, fails here by name.
"""
import os
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "tools", "ci"))
import slop_check  # noqa: E402

AREAS = "[areas]\nsite | tools\n\n[paths]\nsrc/app/Special*   ui\nsrc/app/*   ui\nsrc/core/*   sculpt\ntests/*   site\n"


def body(n, tag="x"):
    """n distinct statements: a function body with some substance."""
    return "".join(f"    total += compute{tag}Step({i}, scale * {i + 1}.0f, offset - {i}.5f); // step {i}\n" for i in range(n))


def cpp_function(name, n, tag="x"):
    return f"int {name}(float scale, float offset) {{\n    int total = 0;\n{body(n - 3, tag)}    return total;\n}}\n"


def sh(cwd, *args):
    subprocess.run(args, cwd=cwd, check=True, capture_output=True, text=True,
                   env={**os.environ, "GIT_AUTHOR_NAME": "t", "GIT_AUTHOR_EMAIL": "t@t", "GIT_COMMITTER_NAME": "t", "GIT_COMMITTER_EMAIL": "t@t"})


def judge(base, tip, extra_tests=None):
    """-> set of (rule, path) hits of the branch that changes the base files into the tip files ({path: text or None to delete})."""
    with tempfile.TemporaryDirectory(prefix="slop-fixture-") as d:
        sh(d, "git", "init", "-q", "-b", "main")
        files = {"tests/areas.map": AREAS, **base}
        for p, t in files.items():
            os.makedirs(os.path.dirname(os.path.join(d, p)) or d, exist_ok=True)
            open(os.path.join(d, p), "w").write(t)
        sh(d, "git", "add", "-A")
        sh(d, "git", "commit", "-q", "-m", "base")
        sh(d, "git", "update-ref", "refs/remotes/origin/main", "HEAD")
        sh(d, "git", "checkout", "-q", "-b", "branch")
        for p, t in tip.items():
            fp = os.path.join(d, p)
            if t is None:
                os.remove(fp)
                continue
            os.makedirs(os.path.dirname(fp) or d, exist_ok=True)
            open(fp, "w").write(t)
        sh(d, "git", "add", "-A")
        sh(d, "git", "commit", "-q", "-m", "branch")
        hits, _ = slop_check.run(d)
        return {(h[2], h[0]) for h in hits}


def rules(hits):
    return {r for r, _ in hits}


CASES = []


def case(fn):
    CASES.append(fn)
    return fn


# ---- long function -------------------------------------------------------------------------------------------------

@case
def long_function_hit_new_cpp():
    return "long-function" in rules(judge({}, {"src/core/A.cpp": cpp_function("big", 160)}))


@case
def long_function_miss_short():
    return "long-function" not in rules(judge({}, {"src/core/A.cpp": cpp_function("small", 140)}))


@case
def long_function_hit_grown():
    old = cpp_function("big", 160)
    return "long-function" in rules(judge({"src/core/A.cpp": old}, {"src/core/A.cpp": old.replace("return total;", "total += 1;\n    return total;")}))


@case
def long_function_miss_edit_same_length():
    old = cpp_function("big", 160)
    return "long-function" not in rules(judge({"src/core/A.cpp": old}, {"src/core/A.cpp": old.replace("return total;", "return total + 1;")}))


@case
def long_function_miss_braces_in_strings_and_comments():
    # a matcher that counted the } in the string and the comment would join the two 100-line functions into one of 200
    a = cpp_function("first", 100).replace("int total = 0;", 'int total = 0; const char* s = "}}}}"; // }}}}\n    /* { { { */')
    b = cpp_function("second", 100)
    return "long-function" not in rules(judge({}, {"src/core/A.cpp": a + "\n" + b}))


@case
def long_function_hit_python():
    src = "def big(x):\n" + "".join(f"    x += {i}\n" for i in range(160)) + "    return x\n"
    return "long-function" in rules(judge({}, {"tools/big.py": src}))


@case
def long_function_miss_python_short():
    src = "def small(x):\n" + "".join(f"    x += {i}\n" for i in range(100)) + "    return x\n"
    return "long-function" not in rules(judge({}, {"tools/small.py": src}))


# ---- copy-paste ----------------------------------------------------------------------------------------------------

BLOCK = "".join(f"    result.push_back(makeEntry(\"item{i}\", values[{i}], weights[{i}] * factor));\n" for i in range(12))


def block_in(name, extra=""):
    return f"void {name}() {{\n    Vec result;\n{extra}{BLOCK}}}\n"


@case
def copy_paste_hit_with_other_whitespace_and_comments():
    base = {"src/core/A.cpp": block_in("original")}
    spaced = BLOCK.replace("    result", "\t\tresult").replace(");\n", "); // same thing\n")
    tip = {"src/core/B.cpp": f"void other() {{\n    Vec result;\n{spaced}}}\n"}
    return "copy-paste" in rules(judge(base, tip))


@case
def copy_paste_miss_nine_lines():
    base = {"src/core/A.cpp": block_in("original")}
    nine = "".join(BLOCK.splitlines(True)[:9])
    return "copy-paste" not in rules(judge(base, {"src/core/B.cpp": f"void other() {{\n{nine}}}\n"}))


@case
def copy_paste_miss_one_line_changed_in_the_window():
    base = {"src/core/A.cpp": block_in("original")}
    lines = BLOCK.splitlines(True)
    lines[5] = lines[5].replace("weights", "heights")
    lines[11] = lines[11].replace("weights", "heights")
    return "copy-paste" not in rules(judge(base, {"src/core/B.cpp": "void other() {\n" + "".join(lines) + "}\n"}))


@case
def copy_paste_miss_boilerplate_without_substance():
    base = {"src/core/A.cpp": "void a() {\n" + "    {\n        {\n            }\n        }\n" * 6 + "}\n"}
    tip = {"src/core/B.cpp": "void b() {\n" + "    {\n        {\n            }\n        }\n" * 6 + "}\n"}
    return "copy-paste" not in rules(judge(base, tip))


@case
def copy_paste_miss_copy_is_not_added_lines():
    # the block was already twice in the tree before the branch; the branch only touches another line of the file
    two = block_in("one") + block_in("two")
    return "copy-paste" not in rules(judge({"src/core/A.cpp": two}, {"src/core/A.cpp": two + "int unrelated = 1;\n"}))


# ---- duplicate helper ----------------------------------------------------------------------------------------------

HELPER = ("    const float x = a * scale + offset;\n    const float y = b * scale - offset;\n"
          "    return std::sqrt(x * x + y * y) + std::fabs(x - y);\n")


@case
def duplicate_helper_hit():
    base = {"src/core/A.cpp": f"float lengthOf(float a, float b, float scale, float offset) {{\n{HELPER}}}\n"}
    tip = {"src/core/B.cpp": f"static float magnitude(float a, float b, float scale, float offset)\n{{\n  // same maths\n{HELPER.replace('    ', '  ')}}}\n"}
    return "duplicate-helper" in rules(judge(base, tip))


@case
def duplicate_helper_miss_one_token_differs():
    base = {"src/core/A.cpp": f"float lengthOf(float a, float b, float scale, float offset) {{\n{HELPER}}}\n"}
    tip = {"src/core/B.cpp": f"float magnitude(float a, float b, float scale, float offset) {{\n{HELPER.replace('fabs', 'abs')}}}\n"}
    return "duplicate-helper" not in rules(judge(base, tip))


@case
def duplicate_helper_miss_tiny_body():
    base = {"src/core/A.cpp": "int one() {\n    return 1;\n}\n"}
    return "duplicate-helper" not in rules(judge(base, {"src/core/B.cpp": "int uno() {\n    return 1;\n}\n"}))


@case
def duplicate_helper_hit_python():
    fn = "def clamp_all(values, low, high):\n    out = []\n    for v in values:\n        out.append(min(high, max(low, v)))\n    return out\n"
    return "duplicate-helper" in rules(judge({"tools/a.py": fn}, {"tools/b.py": "# again\n" + fn.replace("clamp_all", "limit_each") + "\n"}))


# ---- TODO ----------------------------------------------------------------------------------------------------------

@case
def todo_hit():
    return "todo" in rules(judge({}, {"src/core/A.cpp": "int a = 1; // TODO: handle the empty mesh\n"}))


@case
def todo_hit_fixme_in_python():
    return "todo" in rules(judge({}, {"tools/a.py": "x = 1  # FIXME later\n"}))


@case
def todo_miss_with_issue_or_queue_id():
    return not rules(judge({}, {"src/core/A.cpp": "// TODO(#312): empty mesh\n// FIXME Q-17 sharp edge\nint a = 1;\n"})) & {"todo"}


@case
def todo_miss_old_todo_and_other_words():
    old = {"src/core/A.cpp": "// TODO: old one\nint a = 1;\n"}
    return "todo" not in rules(judge(old, {"src/core/A.cpp": "// TODO: old one\nint a = 1;\nint b = 2; // TODOS and XXXX are not it\n"}))


# ---- untested file -------------------------------------------------------------------------------------------------

@case
def untested_file_hit():
    return ("untested-file", "src/core/Lonely.cpp") in judge({}, {"src/core/Lonely.cpp": "int lonely() { return 1; }\n"})


@case
def untested_file_miss_a_test_names_it():
    tip = {"src/core/Covered.cpp": "int covered() { return 1; }\n", "tests/test_covered.cpp": '#include "core/Covered.h"\nTEST(covered) {}\n'}
    return "untested-file" not in rules(judge({}, tip))


@case
def untested_file_miss_snake_case_name_in_a_ui_script():
    tip = {"src/core/MeshFold.cpp": "int fold() { return 1; }\n", "tests/ui/x.sfui": "# the mesh_fold path\nwait 1\n"}
    return "untested-file" not in rules(judge({}, tip))


@case
def untested_file_miss_named_by_areas_map():
    return "untested-file" not in rules(judge({}, {"src/app/SpecialPanel.cpp": "int panel() { return 1; }\n"}))


@case
def untested_file_miss_existing_file_edited():
    old = {"src/core/Old.cpp": "int old() { return 1; }\n"}
    return "untested-file" not in rules(judge(old, {"src/core/Old.cpp": "int old() { return 2; }\n"}))


# ---- dead switch ---------------------------------------------------------------------------------------------------

@case
def dead_switch_hit_constexpr_bool():
    return "dead-switch" in rules(judge({}, {"src/core/A.h": "constexpr bool kFancyPath = true;\n"}))


@case
def dead_switch_miss_constexpr_bool_read():
    tip = {"src/core/A.h": "constexpr bool kFancyPath = true;\n", "src/core/A.cpp": "int f() { return kFancyPath ? 1 : 2; }\n"}
    return "dead-switch" not in rules(judge({}, tip))


@case
def dead_switch_hit_env_var():
    return "dead-switch" in rules(judge({}, {"src/core/A.cpp": 'const char* v = std::getenv("SF_SECRET_KNOB");\n'}))


@case
def dead_switch_miss_env_var_documented_and_set_by_a_test():
    tip = {"src/core/A.cpp": 'const char* v = std::getenv("SF_SECRET_KNOB");\n', "tests/run.sh": "SF_SECRET_KNOB=1 ./sculptforge\n"}
    return "dead-switch" not in rules(judge({}, tip))


@case
def dead_switch_hit_cmake_option():
    return "dead-switch" in rules(judge({}, {"CMakeLists.txt": 'option(SCULPTFORGE_UNUSED_THING "nobody reads it" OFF)\n'}))


@case
def dead_switch_miss_cmake_option_used():
    tip = {"CMakeLists.txt": 'option(SCULPTFORGE_USED_THING "read below" OFF)\nif(SCULPTFORGE_USED_THING)\n  add_definitions(-DX)\nendif()\n'}
    return "dead-switch" not in rules(judge({}, tip))


# ---- report-only, enforce, ranges ----------------------------------------------------------------------------------

def run_cli(tip, *args):
    with tempfile.TemporaryDirectory(prefix="slop-fixture-") as d:
        sh(d, "git", "init", "-q", "-b", "main")
        os.makedirs(os.path.join(d, "tests"))
        open(os.path.join(d, "tests/areas.map"), "w").write(AREAS)
        sh(d, "git", "add", "-A")
        sh(d, "git", "commit", "-q", "-m", "base")
        sh(d, "git", "update-ref", "refs/remotes/origin/main", "HEAD")
        for p, t in tip.items():
            os.makedirs(os.path.dirname(os.path.join(d, p)), exist_ok=True)
            open(os.path.join(d, p), "w").write(t)
        sh(d, "git", "add", "-A")
        sh(d, "git", "commit", "-q", "-m", "branch")
        r = subprocess.run([sys.executable, "-I", os.path.join(HERE, "..", "tools", "ci", "slop_check.py"), "--tsv", os.path.join(d, "no/slop.tsv"), *args],
                           cwd=d, capture_output=True, text=True)
        return r.returncode, r.stdout


@case
def report_only_exits_zero_with_the_hit_listed():
    rc, out = run_cli({"src/core/A.cpp": "// TODO: x\nint a;\n"})
    return rc == 0 and "src/core/A.cpp:1: todo:" in out and "report-only" in out


@case
def enforced_rule_exits_one_and_other_rules_do_not():
    rc, _ = run_cli({"src/core/A.cpp": "// TODO: x\nint a;\n"}, "--enforce", "todo")
    rc2, _ = run_cli({"src/core/A.cpp": "// TODO: x\nint a;\n"}, "--enforce", "copy-paste")
    return rc == 1 and rc2 == 0


@case
def enforce_is_empty_as_shipped():
    return slop_check.ENFORCE == set()


@case
def clean_branch_is_clean():
    rc, out = run_cli({"tools/a.py": "x = 1\n"})
    return rc == 0 and "clean" in out


def main():
    failed = []
    for fn in CASES:
        try:
            ok = fn()
        except Exception as e:  # a crash in a rule is a failure with its reason
            ok = False
            print(f"  {fn.__name__}: {type(e).__name__}: {e}")
        if not ok:
            failed.append(fn.__name__)
    for name in failed:
        print(f"FAIL: {name}")
    print(f"slop_check_test: {len(CASES) - len(failed)}/{len(CASES)} fixtures ok")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
