#!/usr/bin/env python3
# SculptForge - open source digital sculpting
# SPDX-License-Identifier: GPL-3.0-or-later
"""T0 of the test flow (docs/testing-flow.md): which ctest entries a change can break, as a `ctest -R` regex.

  tools/test/impacted.py [--build build] [--base origin/main] [-v]       changed files from git (base...HEAD + work tree)
  tools/test/impacted.py --build build --files a.cpp tests/ui/b.sfui     an explicit file list (pc.sh passes one)
  tools/test/impacted.py --self-test

Prints one line: the regex (`^(ui_bake|marks)$`), or `.` when the change touches the build itself (CMake files) and
everything must run. A CMakeLists.txt change that only registers or edits tests (add_test, set_tests_properties,
comments) runs just those tests (--cmake-diff, or git diff when there is a .git; 11-06: one new add_test line ran the
whole suite, 4-6 min of a T0). Nightly tests are never listed (T3 runs them). -v explains every pick on stderr.

How a file maps to tests, most exact first:
  1. the build graph (build.ninja plus `ninja -t deps`, so headers count): a source or header -> the object files that
     include it -> the libraries and programs linking them -> the tests that run those programs (a test's command or
     arguments name the program; sculptforge_tests is split into shards, all of them run);
  2. a test's own files: the script it runs, the files its command names, and their folder (tools/guide/*.py);
  3. UI scripts that name a changed data file (tests/ui/data/x.json -> scripts mentioning x.json);
  4. the hand map below for files no command names (docs, site, release scripts, fragments);
  5. when the app itself changed (src/app, src/render ...): UI tests whose name shares a word with the changed file
     (PanelMicro.cpp -> ui_micro_levels), UI tests changed together with it in the last 600 commits, and SMOKE.
T1 (the full suite on the PC) catches anything this misses; files that map to nothing are listed with -v.
"""
import argparse
import fnmatch
import json
import os
import re
import subprocess
import sys
from collections import Counter, defaultdict

# Files no test command names, and the tests that read them. Globs match the repo-relative path.
# Nightly tests T0 runs anyway when these files change: the real-model checks of an area whose regressions the per-push
# suite can't see (0.13.1: a Voxel Remesh change broke Keep masked on the lion; only the Packages nightly run caught it).
NIGHTLY_AREAS = [
    ("src/core/Voxel*", "sculptforge_tests_nightly_voxel sculptforge_tests_nightly_voxel_alone"), ("src/core/MemoryGuard*", "sculptforge_tests_nightly_voxel sculptforge_tests_nightly_voxel_alone"),
    ("src/core/*Remesh*", "sculptforge_tests_nightly_voxel sculptforge_tests_nightly_voxel_alone"),
    ("src/core/Dyntopo*", "sculptforge_tests_nightly_dyntopo"), ("src/core/Uv*", "sculptforge_tests_nightly_dyntopo"),
    ("src/core/AutoUv*", "sculptforge_tests_nightly_dyntopo"),
]
HAND_MAP = [
    ("CMakeLists.txt", "."), ("cmake/*", "."),
    ("docs/guide/*", "guide_site guide_menu_paths ui_user_guide ui_user_guide_1080 ui_whats_new ui_guide_shortcuts ui_quick_tour"),
    ("docs/guide/whats-new.md", "release_notes ui_whats_new"),
    ("docs/supporters.txt", "ui_support ui_support_card"),
    ("website/*", "guide_site public_email"),  # (public_email scans every page; the tests that read one file: site_readers)
    ("website/brushes.html", "website_brush_packs"), ("website/img/brush-packs/*", "website_brush_packs"),
    ("changes/*", "release_notes release_notes_fragments"),
    ("CHANGELOG.md", "release_notes"),
    ("scripts/release.sh", "release_script_beta"),
    ("scripts/merge-queue.sh", "ci_no_revert"),
    ("tests/ui/whats_new.sfui", "release_pin_whats_new release_script_beta"),
    ("tests/release_beta_test.sh", "release_script_beta"),
    ("tools/release/*", "release_notes release_notes_fragments release_script_beta release_pin_whats_new release_workflows"
                        " release_workflows_self_test release_paperwork release_staged_run release_verify_staged"
                        " release_install_assets release_install_assets_self_test release_notes_names"),
    (".github/workflows/*", "release_workflows release_script_beta release_install_assets"),
    ("install/*", "release_install_assets install_ps1_powershell install_ps1_pwsh"),
    ("tests/install_ps1_test.ps1", "install_ps1_powershell install_ps1_pwsh"),
    ("packaging/windows/*", "ui_windows_dpi_2560 ui_windows_dpi_2160 ui_ui_scale_900"),
    ("addons/blender/*", "blender_exchange blender_addon_package blender_addon"),
    ("integrations/maya/*", "maya_shelf_script ui_maya_bridge"),
    ("integrations/max/*", "max_script ui_max_bridge"),
    ("services/link-worker/*", "link_worker ui_phone_link"),
    ("tools/brush-gallery/*", "brush_gallery_index ui_brush_gallery"),
    ("tools/marks_*.txt", "marks"),
    # Space is read in App.cpp's key handler (the camera #43, the QuickMenu, the selection slide #214) and by these scripts: a change
    # to that handler or to the selection drag must run every test that presses Space (#210 and #214 both slipped past without them).
    ("src/app/App.cpp", "ui_space_camera ui_classic_feel ui_right_click_drag ui_right_click_menu ui_paint_intensity ui_selection_space"),
    ("src/app/Selection.cpp", "ui_selection_space ui_space_camera ui_mask_lasso ui_cut_tool"),
    ("src/app/SpaceCamera.h", "ui_space_camera ui_classic_feel ui_right_click_drag ui_right_click_menu ui_paint_intensity ui_selection_space"),
    ("src/app/*.cpp", "i18n_coverage"), ("src/*", "native_dialogs else_if_chains"),
    ("scripts/check_else_if_chains.py", "else_if_chains else_if_chains_self_test"), ("tools/i18n/*", "i18n_coverage"),
    ("tools/test/*", "test_impact test_affected test_areas"),
    ("tests/render_matrix/*", "ui_render_matrix ui_render_matrix_es30"),
    ("src/render/GL.*", "ui_render_matrix_es30"),
    ("tests/ui/data/*", ""),  # step 3 handles these
]
# Public text is checked for third-party marks on every change: cheap, and the one check nobody may skip. stale_tree
# (a branch on an old base reverting main's work, ~10 s) too: 11-11 qa-lean replay, 5 of its reds only ran because a
# CMake edit made the run full.
ALWAYS = ["marks", "stale_tree", "test_hook_guard", "test_hook_guard_self_test", "py39_syntax", "py39_syntax_self_test", "betas_paused", "betas_paused_self_test"]
# The app's own sanity set, whenever the app program changed.
SMOKE = ["ui_shell_layout", "ui_sculpt_basics", "ui_idle_redraw", "ui_release_smoke", "ui_render_matrix", "ui_render_matrix_es30",
         "ui_mode_matrix_0of8", "ui_mode_matrix_1of8", "ui_mode_matrix_2of8", "ui_mode_matrix_3of8", "ui_mode_matrix_4of8", "ui_mode_matrix_5of8", "ui_mode_matrix_6of8", "ui_mode_matrix_7of8", "ui_monkey"]  # (every mode can be left; seeded user-action fuzz: UiTestModes.cpp)
# The per-push tier's smoke (--tier push, docs/testing-flow.md "Tiers"): the app starts, opens a model and sculpts on the
# real frame loop, undo / redo, a project saved and opened. The mode matrix, the monkey and the co-changed tests wait for
# the READY T0 (the default tier), which runs SMOKE and the areas as before.
PUSH_SMOKE = ["ui_release_smoke", "ui_sculpt_basics", "ui_parts_files"]
# Sources whose change only matters to the app's UI (step 5); a core change reaches every test through the graph.
APP_DIRS = ("src/app/", "src/render/", "src/link/")
# Sources the unit tests (sculptforge_tests, all its shards) cover: a change here always runs the shards it reaches, and
# all of them when the graph reaches none (a build folder without `ninja -t deps` yet, a header only a PCH names).
UNIT_DIRS = ("src/core/", "src/io/")
STOP_WORDS = {"panel", "tool", "tools", "util", "utils", "test", "impl", "main", "app", "core", "data", "file", "ui"}


def sh(*cmd, cwd=None):
    try:
        return subprocess.run(cmd, cwd=cwd, capture_output=True, text=True, check=True).stdout
    except (OSError, subprocess.CalledProcessError):
        return ""


def changed_files(root, base):
    mb = sh("git", "merge-base", base, "HEAD", cwd=root).strip() or base
    out = sh("git", "diff", "--name-only", mb, cwd=root) + sh("git", "ls-files", "-o", "--exclude-standard", cwd=root)
    return sorted({f for f in out.split("\n") if f})


SITE_DIR = "website/"  # the pages the site lane pushes straight to main; app tests read some of them (retro 79)
TEST_SRC_SUFFIXES = (".cpp", ".h", ".sfui", ".sh", ".py")
SITE_READ_SKIP = {"tools/guide/build_site.py"}  # (the generator: guide_site is hand-mapped; tools/test/* name pages in their own text)
PREFIX_READ = re.compile(r"website/[\"']\s*\+")  # "<...>/website/" + name: the path is built at run time


def runnable_scripts(root):
    """The tools/ scripts CMakeLists.txt names (a build's ctest json says the same; --site-readers has no build)."""
    try:
        text = open(os.path.join(root, "CMakeLists.txt"), encoding="utf-8").read()
    except OSError:
        return []
    return sorted(set(re.findall(r"\b(tools/[A-Za-z0-9_./-]+\.(?:py|sh))", text)))


def site_readers(root, files, runnable=()):
    """Retro 79 (151b90d8 reworded website/support.html, tests/test_support.cpp pins it, main went red): test sources that
    read a changed website/ file -> {test source: why}. A source reads a file when it names website/<path>, the path
    itself or its file name as a whole token (not data/featured/latest.json for website/latest.json). A source that
    builds the path at run time (a prefix read: "website/" + url.substr(..)) also reads what the headers it includes
    name as sculptforge.app/<path> (the url lives in src/app/DiscordPresence.h). tools/ scripts count when a test runs them
    (runnable: the files test commands name)."""
    site = [f for f in files if f.startswith(SITE_DIR) and len(f) > len(SITE_DIR)]
    if not site:
        return {}
    srcs, headers = {}, defaultdict(list)
    for top in ("tests", "tools"):
        for d, dirs, fs in os.walk(os.path.join(root, top)):
            dirs[:] = [x for x in dirs if x not in ("data", "fixtures", "__pycache__")]
            for f in fs:
                rel = os.path.relpath(os.path.join(d, f), root).replace(os.sep, "/")
                if f.endswith(TEST_SRC_SUFFIXES) and rel not in SITE_READ_SKIP and not rel.startswith("tools/test/") and (top == "tests" or rel in runnable):
                    try:
                        srcs[rel] = open(os.path.join(root, rel), encoding="utf-8", errors="replace").read()
                    except OSError:
                        pass
    for d, dirs, fs in os.walk(os.path.join(root, "src")):
        for f in fs:
            if f.endswith(".h"):
                headers[f].append(os.path.join(d, f))
    out = {}
    for rel in site:
        sub = rel[len(SITE_DIR):]
        base = os.path.basename(sub)
        # (the bare file name only for a top-level file: website/guide/index.html is not index.html)
        pat = re.compile(r"website/" + re.escape(sub) + r"(?![\w-])|(?<![\w/.-])(?:" + re.escape(sub)
                         + ("" if sub != base else "|" + re.escape(base)) + r")(?![\w-])")
        url = re.compile(r"sculptforge\.app/" + re.escape(sub) + r"(?![\w-])")
        for name, text in sorted(srcs.items()):
            if sub not in text:
                if not (PREFIX_READ.search(text) and name.endswith((".cpp", ".h"))):
                    continue
            hit = pat.search(text)
            if not hit and PREFIX_READ.search(text) and name.endswith((".cpp", ".h")):
                refs = [text]
                for inc in re.findall(r'#include\s+"([^"]+)"', text):
                    for hp in headers.get(os.path.basename(inc), ()):
                        try:
                            refs.append(open(hp, encoding="utf-8", errors="replace").read())
                        except OSError:
                            pass
                hit = any(url.search(r) or re.search(r"(?<![\w/.-])" + re.escape(sub) + r"(?![\w-])", r) for r in refs)
            if hit:
                out.setdefault(name, f"reads {rel}")
    return out


def words(path):
    stem = os.path.splitext(os.path.basename(path))[0]
    parts = re.findall(r"[A-Z]?[a-z]+|[A-Z]+(?![a-z])|[0-9]+", stem)
    parts.append(stem)  # the whole name too: SpaceMouse.cpp -> ui_spacemouse_pen (a test names it as one word)
    return {p.lower() for p in parts if len(p) >= 4 and p.lower() not in STOP_WORDS}


class Graph:
    """The build graph: which outputs (objects, libraries, programs) each repo file reaches."""

    def __init__(self, build, root):
        self.build, self.root = build, root
        self.users = defaultdict(set)  # input path (absolute) -> outputs built from it
        ninja = os.path.join(build, "build.ninja")
        if not os.path.exists(ninja):
            self.ok = self.load_make(build)
            return
        self.ok = True
        text = open(ninja, encoding="utf-8", errors="replace").read().replace("$\n", " ")
        for line in text.split("\n"):
            if not line.startswith("build "):
                continue
            m = re.match(r"build (.+?)(?<!\$): (\S+)(.*)", line)
            if not m or m.group(2) in ("phony", "CUSTOM_COMMAND", "RERUN_CMAKE", "CLEAN", "HELP"):
                continue
            outs = [self.abs(o) for o in self.split(m.group(1)) if o != "|"]
            ins = self.split(m.group(3).split("||")[0])
            for i in ins:
                if i != "|":
                    for o in outs:
                        self.users[self.abs(i)].add(o)
        # Headers: the dependency lists the compiler wrote (valid after a build).
        obj = None
        for line in sh("ninja", "-C", build, "-t", "deps").split("\n"):
            if line and not line.startswith(" "):
                obj = self.abs(line.split(":")[0])
            elif line.strip() and obj:
                self.users[self.abs(line.strip())].add(obj)

    def load_make(self, build):
        """The Makefile generator's graph: CMakeFiles/<target>.dir/link.txt (what links what) and the compiler's
        .o.d dependency files (which headers each object includes). False when there is no build at all."""
        found = False
        for d, dirs, files in os.walk(build):
            dirs[:] = [x for x in dirs if x not in ("_deps", "Testing", "ui-shots", "test-tmp")]
            if not d.endswith(".dir") or os.path.basename(os.path.dirname(d)) != "CMakeFiles":
                continue
            base = os.path.dirname(os.path.dirname(d))  # where the target's outputs and commands live
            try:
                words = open(os.path.join(d, "link.txt"), encoding="utf-8", errors="replace").read().split()
            except OSError:
                words = []
            out = None
            if "-o" in words and words.index("-o") + 1 < len(words):
                out = words[words.index("-o") + 1]
            elif len(words) > 2 and words[0].endswith("ar") and words[1] in ("qc", "cr", "rcs", "qcs"):
                out = words[2]
            for root, _, fs in os.walk(d):
                for f in fs:
                    path = os.path.join(root, f)
                    if f.endswith(".o.d"):
                        found = True
                        text = open(path, encoding="utf-8", errors="replace").read().replace("\\\n", " ")
                        head, _, deps = text.partition(": ")
                        obj = os.path.normpath(os.path.join(base, head.strip()))
                        for dep in deps.split():
                            self.users[os.path.normpath(os.path.join(base, dep))].add(obj)
                    elif f.endswith(".o") and out:
                        self.users[os.path.normpath(path)].add(os.path.normpath(os.path.join(base, out)))
            if out:
                for w in words:
                    if w.endswith((".a", ".so", ".lib")) and not os.path.isabs(w):
                        self.users[os.path.normpath(os.path.join(base, w))].add(os.path.normpath(os.path.join(base, out)))
        return found

    @staticmethod
    def split(s):
        return [p.replace("$ ", " ").replace("$:", ":") for p in re.split(r"(?<!\$) +", s.strip()) if p]

    def abs(self, p):
        return os.path.normpath(p if os.path.isabs(p) else os.path.join(self.build, p))

    def reach(self, path):
        seen, todo = set(), [os.path.normpath(os.path.join(self.root, path))]
        while todo:
            for o in self.users.get(todo.pop(), ()):
                if o not in seen:
                    seen.add(o)
                    todo.append(o)
        return seen


def load_tests(build):
    try:
        out = subprocess.run(["ctest", "--test-dir", build, "--show-only=json-v1"], capture_output=True, text=True,
                             check=True).stdout
        data = json.loads(out)
    except (OSError, subprocess.CalledProcessError, ValueError):
        return []
    tests = []
    for t in data.get("tests", []):
        props = {p["name"]: p["value"] for p in t.get("properties", [])}
        if props.get("DISABLED"):
            continue
        tests.append({"name": t["name"], "command": t.get("command", []), "labels": props.get("LABELS", []),
                      "cwd": props.get("WORKING_DIRECTORY", "")})
    return tests


def co_changed(root, files, ui_names, limit=600, top=6, log_file=None):
    """UI tests whose script changed in the same commits as these files (the last `limit` commits). log_file: that
    `git log --no-merges --name-only --format=@@` output, for a copy of the tree without .git (pc.sh)."""
    if log_file:
        log = open(log_file, encoding="utf-8", errors="replace").read()
    else:
        log = sh("git", "log", f"-{limit}", "--no-merges", "--name-only", "--format=tformat:@@", cwd=root)
    pairs = defaultdict(Counter)
    want = set(files)
    for commit in log.split("@@"):
        names = {f for f in commit.split("\n") if f}
        hit = names & want
        if not hit:
            continue
        scripts = {("ui_e2e_" if f.startswith("tests/e2e/") else "ui_") + os.path.splitext(os.path.basename(f))[0] for f in names
                   if f.startswith(("tests/ui/", "tests/e2e/")) and f.endswith(".sfui")}
        for f in hit:
            for s in scripts & ui_names:
                pairs[f][s] += 1
    out = {}
    for f, c in pairs.items():
        out[f] = [s for s, n in c.most_common(top) if n >= 2]
    return out


def is_app(out):
    return os.path.basename(out) in ("sculptforge", "sculptforge.exe")


TEST_COMMANDS = {"add_test", "set_tests_properties", "sculptforge_ui_test"}  # (the last adds ui_<name>)


def cmake_owners(text):
    """Line number (1-based) -> [command, first line, lines] of the top-level CMake command it is part of."""
    owner, depth, cur = {}, 0, None
    for i, line in enumerate(text.split("\n"), 1):
        code = "" if line.lstrip().startswith("#") else re.sub(r"\s#.*$", "", line)
        if depth == 0:
            m = re.match(r"\s*([A-Za-z_][A-Za-z0-9_]*)\s*\(", code)
            cur = [m.group(1).lower(), i, []] if m else None
        if cur is not None:
            owner[i] = cur
            cur[2].append(code)
        depth = max(0, depth + code.count("(") - code.count(")"))
        if depth == 0:
            cur = None
    return owner


SOURCE_COMMANDS = {"add_library", "add_executable", "target_sources"}
GUARD = re.compile(r"(if|endif)\s*\(", re.I)


def test_registrations(text, diff, files=None):
    """The tests a CMakeLists.txt diff (-U0) registers or changes, or None when it changes anything else.
    Also only a test's area (11-11 qa-lean: 11 of 29 full T0 runs, ~20 min each, were just these):
    - a changed file added to a source list (files: the branch's changed files): the build graph picks its tests;
    - an if() and its endif() added in one hunk (-U0: only added lines between them) around added test registrations."""
    owner, names = cmake_owners(text), set()
    changed = set(files or ())
    new_line, opened = 0, 0
    for d in diff.split("\n"):
        m = re.match(r"@@ -\d+(?:,\d+)? \+(\d+)(?:,(\d+))? @@", d)
        if m:
            if opened:
                return None  # a guard opened in one hunk, closed in another: it wraps lines that already existed
            new_line = int(m.group(1))
            continue
        if not d or d[0] not in "+-" or d.startswith(("+++", "---")):
            continue
        body = d[1:].strip()
        at = new_line if d[0] == "+" else max(new_line, 1)
        if d[0] == "+":
            new_line += 1
        if not body or body.startswith("#"):
            continue
        cmd = owner.get(at)
        if d[0] == "-" and re.match(r"(add_test|set_tests_properties|sculptforge_ui_test)\s*\(", body):
            continue  # a test removed or rewritten: its new lines say what runs
        if d[0] == "+" and GUARD.match(body) and cmd and cmd[1] == at and len(cmd[2]) == 1:
            opened += -1 if body.lower().startswith("endif") else 1
            if opened < 0:
                return None
            continue  # a guard around new tests (balanced within its hunk; the tests inside are checked as usual)
        if (d[0] == "+" and cmd and cmd[0] in SOURCE_COMMANDS and cmd[1] != at
                and all(p in changed for p in body.rstrip(")").split())):
            continue  # a changed (new) file joins a target: its own path picks what links it (build graph, areas)
        if not cmd or cmd[0] not in TEST_COMMANDS:
            return None
        block = " ".join(cmd[2])
        if cmd[0] == "sculptforge_ui_test":
            m = re.search(r"sculptforge_ui_test\s*\(\s*(\S+)", block)
            found = ["ui_" + m.group(1)] if m else []
        elif cmd[0] == "add_test":
            m = re.search(r"\bNAME\s+(\S+)", block) or re.search(r"add_test\s*\(\s*(\S+)", block)
            found = [m.group(1)] if m else []
        else:
            found = re.split(r"\s+", block.split("(", 1)[1].split("PROPERTIES")[0].strip())
        if not found or any("$" in n or not n for n in found):
            return None
        names.update(found)
    return None if opened else names


def impacted(root, build, files, verbose=False, graph=None, tests=None, history=True, log_file=None, cmake_diff=None,
             tier="ready"):
    log = (lambda *a: print(*a, file=sys.stderr)) if verbose else (lambda *a: None)
    tests = load_tests(build) if tests is None else tests
    graph = Graph(build, root) if graph is None else graph
    names = {t["name"] for t in tests}
    ui_names = {n for n in names if n.startswith("ui_")}
    # (nightly_area: picked only through NIGHTLY_AREAS, never as a test of the binary it runs)
    nightly = {t["name"] for t in tests if "nightly" in t["labels"] or "nightly_area" in t["labels"]}
    pick = {}

    def add(name, why):
        if name in names and name not in nightly and name not in pick:
            pick[name] = why

    shards = sorted(t["name"] for t in tests if t["command"] and os.path.basename(t["command"][0]) == "sculptforge_tests"
                    and "--nightly" not in t["command"])  # (a nightly area entry runs only through NIGHTLY_AREAS)
    # Every file a test's command names, and that file's folder (a script's sibling modules).
    by_file, by_dir, by_output = defaultdict(set), defaultdict(set), defaultdict(set)
    for t in tests:
        for arg in t["command"]:
            for a in re.split(r"[=;]", arg):
                if not a or not (os.path.isabs(a) or "/" in a):
                    continue
                p = os.path.normpath(a if os.path.isabs(a) else os.path.join(t["cwd"] or build, a))
                by_output[p].add(t["name"])
                rel = os.path.relpath(p, root).replace(os.sep, "/")  # (git's spelling, also on Windows)
                if not rel.startswith(".."):
                    by_file[rel].add(t["name"])
                    if os.path.isfile(p) and not rel.startswith("tests/ui/"):
                        by_dir[os.path.dirname(rel)].add(t["name"])
                    elif os.path.isdir(p):
                        by_dir[rel].add(t["name"])

    everything, app_files, unmapped = False, [], []
    readers = site_readers(root, files, by_file)  # website/ files -> the test sources that read them (retro 79)
    files = list(files) + [r for r in readers if r not in files]
    for f in files:
        before = len(pick)
        for glob, targets in HAND_MAP:
            if fnmatch.fnmatch(f, glob):
                if targets == "." and f == "CMakeLists.txt" and cmake_diff is not None:
                    path = os.path.join(root, f)
                    regs = test_registrations(open(path, encoding="utf-8").read(), cmake_diff, files) if os.path.isfile(path) else None
                    if regs is not None:
                        for n in sorted(regs):
                            add(n, "registered or changed in CMakeLists.txt")
                        continue
                if targets == ".":
                    everything = True
                for n in targets.split():
                    add(n, f"hand map {glob}")
        for glob, targets in NIGHTLY_AREAS:
            if fnmatch.fnmatch(f, glob):
                for n in targets.split():
                    if n in names and n not in pick:
                        pick[n] = f"nightly area {glob}"
        for n in by_file.get(f, ()):
            add(n, f"runs {f}")
        d = os.path.dirname(f)
        while d:
            for n in by_dir.get(d, ()):
                add(n, f"same folder as its script ({d})")
            if d.startswith("tools/") and d.count("/") > 1:
                d = os.path.dirname(d)
            else:
                break
        if f.startswith("tests/ui/data/"):
            base = os.path.basename(f)
            for t in tests:
                for arg in t["command"]:
                    if arg.endswith(".sfui") and os.path.isfile(arg) and base in open(arg, encoding="utf-8").read():
                        add(t["name"], f"script names {base}")
        if graph.ok:
            for out in graph.reach(f):
                if is_app(out):  # every UI test runs the app: step 5 picks the ones that matter
                    app_files.append(f)
                    continue
                for n in by_output.get(out, ()):
                    add(n, f"build graph: {f} -> {os.path.relpath(out, build)}")
        elif f.startswith(APP_DIRS):
            app_files.append(f)
        if f in readers:
            log(f"  {f}: {readers[f]}")
            if f.endswith(".cpp") and not any(n in pick for n in shards) and "sculptforge_tests" in " ".join(
                    c for t in tests for c in t["command"][:1]):
                for n in shards:
                    add(n, f"unit shards: {f} {readers[f]} and the build graph reached no shard")
        if f.startswith(UNIT_DIRS) and not any(n in pick for n in shards):
            for n in shards:
                add(n, f"unit shards: {f} is core/io and the build graph reached no shard")
        if len(pick) == before and not everything and f not in app_files:
            unmapped.append(f)

    if not graph.ok and any(f.startswith("src/") and not f.startswith(APP_DIRS) for f in files):
        # No build graph: a core source change could reach anything.
        log("no build.ninja: every non-nightly test")
        everything = True
    app_files = sorted(set(app_files))
    if app_files:
        for f in app_files:
            w = words(f)
            for n in ui_names:
                if w & set(n[3:].split("_")):
                    add(n, f"name shares a word with {f}")
        if history and tier != "push":
            for f, ns in co_changed(root, app_files, ui_names, log_file=log_file).items():
                for n in ns:
                    add(n, f"changed together with {f}")
        for n in (PUSH_SMOKE if tier == "push" else SMOKE):
            add(n, "smoke (the app changed)")
    if files:
        for n in ALWAYS:
            add(n, "always")
    for n, why in sorted(pick.items()):
        log(f"  {n:40} {why}")
    for f in unmapped:
        log(f"  (no test reads {f}; T1 still runs everything)")
    if everything:
        return "."
    return "^(" + "|".join(sorted(pick)) + ")$" if pick else ""


def self_test():
    import tempfile
    with tempfile.TemporaryDirectory() as root:
        b = os.path.join(root, "build")
        os.makedirs(os.path.join(root, "tools/guide"))
        os.makedirs(os.path.join(root, "tests/ui/data"))
        os.makedirs(b)
        os.makedirs(os.path.join(root, "tools/test"))
        for p in ("tools/guide/build_site.py", "tools/guide/lib.py", "tools/test/run.py", "tests/ui/micro_levels.sfui", "tests/ui/bake.sfui"):
            open(os.path.join(root, p), "w").write("env F $SCRIPT_DIR/data/feed.json\n" if "bake" in p else "")
        open(os.path.join(root, "tests/ui/data/feed.json"), "w").write("{}")
        # Tests that read website/ files (retro 79): a named read, a prefix read whose url is in a header, scripts.
        os.makedirs(os.path.join(root, "src/app"))
        os.makedirs(os.path.join(root, "website/press"))
        for p, text in (("tests/test_support.cpp", 'read("support.html"); f("/../../website/" + name);\n'),
                        ("tests/test_icon.cpp", '#include "app/Presence.h"\nf(SF_DIR "/../../website/" + url.substr(site.size()));\n'),
                        ("src/app/Presence.h", 'constexpr auto kIcon = "https://sculptforge.app/press/icon-1024.png";\n'),
                        ("tests/ui/support.sfui", "# Help > About: website/founding.json compiled in\nshot a\n"),
                        ("tests/ui/featured.sfui", "env SF_UPDATE_FEED $SCRIPT_DIR/data/featured/latest.json\n"),
                        ("tests/ui/plain.sfui", "shot b\n"),
                        ("website/support.html", ""), ("website/latest.json", ""), ("website/brushes.html", ""),
                        ("website/press/icon-1024.png", ""), ("website/press/other.png", "")):
            open(os.path.join(root, p), "w").write(text)
        open(os.path.join(b, "build.ninja"), "w").write(
            "build CMakeFiles/core.dir/src/core/Mesh.cpp.o: CXX_COMPILER__core ../src/core/Mesh.cpp\n"
            "build libcore.a: CXX_STATIC_LIBRARY_LINKER__core CMakeFiles/core.dir/src/core/Mesh.cpp.o\n"
            "build CMakeFiles/app.dir/src/app/PanelMicro.cpp.o: CXX_COMPILER__app ../src/app/PanelMicro.cpp\n"
            "build sculptforge: CXX_EXECUTABLE_LINKER__app CMakeFiles/app.dir/src/app/PanelMicro.cpp.o | $\n"
            "    libcore.a\n"
            "build CMakeFiles/t.dir/tests/test_support.cpp.o: CXX_COMPILER__t ../tests/test_support.cpp\n"
            "build CMakeFiles/t.dir/tests/test_icon.cpp.o: CXX_COMPILER__t ../tests/test_icon.cpp\n"
            "build sculptforge_tests: CXX_EXECUTABLE_LINKER__t libcore.a CMakeFiles/t.dir/tests/test_support.cpp.o"
            " CMakeFiles/t.dir/tests/test_icon.cpp.o\n")
        g = Graph(b, root)
        g.users[g.abs("../src/core/Mesh.h")].add(g.abs("CMakeFiles/core.dir/src/core/Mesh.cpp.o"))  # a -t deps line
        T = lambda n, *c, labels=(): {"name": n, "command": list(c), "labels": list(labels), "cwd": ""}
        app, ui = os.path.join(b, "sculptforge"), os.path.join(root, "tests/ui")
        tests = [T("sculptforge_tests_0of2", os.path.join(b, "sculptforge_tests"), "--shard", "0/2"),
                 T("sculptforge_tests_1of2", os.path.join(b, "sculptforge_tests"), "--shard", "1/2"),
                 T("ui_micro_levels", app, "--ui-test", ui + "/micro_levels.sfui"),
                 T("ui_bake", app, "--ui-test", ui + "/bake.sfui"),
                 T("ui_support", app, "--ui-test", ui + "/support.sfui"), T("ui_featured", app, "--ui-test", ui + "/featured.sfui"),
                 T("ui_plain", app, "--ui-test", ui + "/plain.sfui"), T("public_email", "python3", root + "/tools/check_public_email.py"),
                 T("ui_bench", app, "--bench", labels=["ui", "nightly"]),
                 T("ui_shell_layout", app), T("marks", "python3", root + "/tools/check_marks.py"),
                 T("guide_site", "python3", root + "/tools/guide/build_site.py", "--check"),
                 T("release_notes_fragments", "python3", "x.py"), T("test_run", "python3", root + "/tools/test/run.py", "--self-test"),
                 T("test_run_waits", "python3", root + "/tools/test/run.py", "--self-test-waits"),
                 T("sculptforge_tests_nightly_voxel", os.path.join(b, "sculptforge_tests"), "--nightly", "voxel", labels=["nightly_area"]),
                 T("sculptforge_tests_nightly_dyntopo", os.path.join(b, "sculptforge_tests"), "--nightly", "dyntopo", labels=["nightly_area"])]
        r = lambda *f: impacted(root, b, list(f), graph=g, tests=tests, history=False)
        assert r("src/core/Mesh.h") == "^(marks|sculptforge_tests_0of2|sculptforge_tests_1of2|ui_shell_layout)$", r("src/core/Mesh.h")
        assert r("src/app/PanelMicro.cpp") == "^(marks|ui_micro_levels|ui_shell_layout)$", r("src/app/PanelMicro.cpp")
        rp = lambda *f: impacted(root, b, list(f), graph=g, tests=tests, history=False, tier="push")
        assert rp("src/app/PanelMicro.cpp") == "^(marks|ui_micro_levels)$", rp("src/app/PanelMicro.cpp")  # (no PUSH_SMOKE here)
        g0 = Graph(b, root)  # no `ninja -t deps` yet: a core header reaches nothing through the graph
        r0 = lambda *f: impacted(root, b, list(f), graph=g0, tests=tests, history=False)
        assert r0("src/core/Mesh.h") == "^(marks|sculptforge_tests_0of2|sculptforge_tests_1of2)$", r0("src/core/Mesh.h")
        assert r0("src/io/ObjIO.cpp") == "^(marks|sculptforge_tests_0of2|sculptforge_tests_1of2)$", r0("src/io/ObjIO.cpp")
        assert r("tests/ui/bake.sfui") == "^(marks|ui_bake)$", r("tests/ui/bake.sfui")
        assert r("tests/ui/data/feed.json") == "^(marks|ui_bake)$"
        assert r("tools/guide/lib.py") == "^(guide_site|marks)$", r("tools/guide/lib.py")
        assert r("tools/test/run.py") == "^(marks|test_run|test_run_waits)$", r("tools/test/run.py")  # (both halves, or one drops out of sight)
        # a nightly test only through its area: a Voxel change runs the real-model voxel nightlies, a Mesh change does not
        assert "sculptforge_tests_nightly_voxel" in r0("src/core/Voxel.cpp"), r0("src/core/Voxel.cpp")
        assert "sculptforge_tests_nightly_dyntopo" in r0("src/core/Dyntopo.cpp"), r0("src/core/Dyntopo.cpp")
        assert "nightly" not in r("src/core/Mesh.h"), r("src/core/Mesh.h")
        # website/ files: the tests whose source reads them (a prefix read through its header), none for a page nothing reads
        shards2 = "sculptforge_tests_0of2|sculptforge_tests_1of2"
        assert r("website/support.html") == f"^(guide_site|marks|public_email|{shards2})$", r("website/support.html")
        assert r("website/founding.json") == "^(guide_site|marks|public_email|ui_support)$", r("website/founding.json")  # (comment in the script)
        assert r("website/press/icon-1024.png") == f"^(guide_site|marks|public_email|{shards2})$", r("website/press/icon-1024.png")
        assert r("website/press/other.png") == "^(guide_site|marks|public_email)$", r("website/press/other.png")  # (no test reads it)
        assert r("website/latest.json") == "^(guide_site|marks|public_email)$", r("website/latest.json")  # (data/featured/latest.json is another file)
        assert r0("website/support.html") == f"^(guide_site|marks|public_email|{shards2})$", r0("website/support.html")  # (no graph: all shards)
        assert r("changes/x.md") == "^(marks|release_notes_fragments)$"  # (stale_tree: not in this fake build)
        assert r("CMakeLists.txt") == "."
        cm = ("project(x)\nadd_executable(sculptforge a.cpp\n  b.cpp)\nif(T)\n  # the bake\n"
              "  add_test(NAME ui_bake COMMAND app --ui-test\n           bake.sfui)\n"
              "  set_tests_properties(ui_bake marks PROPERTIES TIMEOUT 60)\nendif()\n")
        open(os.path.join(root, "CMakeLists.txt"), "w").write(cm)
        rc = lambda diff: impacted(root, b, ["CMakeLists.txt"], graph=g, tests=tests, history=False, cmake_diff=diff)
        assert rc("@@ -5,0 +6,2 @@\n+  add_test(NAME ui_bake COMMAND app --ui-test\n+           bake.sfui)\n") == "^(marks|ui_bake)$"
        assert rc("@@ -7 +8 @@\n-  set_tests_properties(ui_bake PROPERTIES TIMEOUT 30)\n+  set_tests_properties(ui_bake marks PROPERTIES TIMEOUT 60)\n") == "^(marks|ui_bake)$"
        assert rc("@@ -4,0 +5 @@\n+  # the bake\n") == "^(marks)$"
        open(os.path.join(root, "CMakeLists.txt"), "a").write("sculptforge_ui_test(micro_levels micro_levels --size 2400x1350)\n")
        assert rc("@@ -9,0 +10 @@\n+sculptforge_ui_test(micro_levels micro_levels --size 2400x1350)\n") == "^(marks|ui_micro_levels)$"
        assert rc("@@ -3 +3 @@\n-  c.cpp)\n+  b.cpp)\n") == "."  # a source list: everything
        assert rc("@@ -1 +1 @@\n-project(y)\n+project(x)\n") == "."
        rf = lambda diff, *f: impacted(root, b, ["CMakeLists.txt", *f], graph=g, tests=tests, history=False, cmake_diff=diff)
        assert rf("@@ -2,0 +3 @@\n+  src/app/PanelMicro.cpp\n", "src/app/PanelMicro.cpp") == "^(marks|ui_micro_levels|ui_shell_layout)$"
        assert rf("@@ -2,0 +3 @@\n+  src/app/PanelMicro.cpp\n") == "."  # a file the branch didn't change joins a target
        assert rf("@@ -1,0 +2 @@\n+add_executable(sculptforge a.cpp\n", "a.cpp") == "."  # a new target
        open(os.path.join(root, "CMakeLists.txt"), "w").write(
            "add_executable(sculptforge a.cpp\n  b.cpp)\nif(T)\n  if(NOT WIN32)\n    add_test(NAME ui_bake COMMAND app)\n  endif()\n"
            "  if(U)\n  add_executable(x x.cpp)\n  endif()\nendif()\n")
        assert rc("@@ -3,0 +4,3 @@\n+  if(NOT WIN32)\n+    add_test(NAME ui_bake COMMAND app)\n+  endif()\n") == "^(marks|ui_bake)$"
        assert rc("@@ -3,0 +4 @@\n+  if(NOT WIN32)\n@@ -5,0 +6 @@\n+  endif()\n") == "."  # a guard around an existing line
        assert rc("@@ -6,0 +7,3 @@\n+  if(U)\n+  add_executable(x x.cpp)\n+  endif()\n") == "."  # a guard around a build change
        assert rc("@@ -5,0 +6 @@\n+  endif()\n") == "."
        assert r() == ""
        assert words("src/app/PanelMicroLevels.cpp") == {"micro", "levels", "panelmicrolevels"}
        assert "spacemouse" in words("src/app/SpaceMouse.cpp")
    print("impacted.py self-test passed")
    return 0


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--build", default="build")
    ap.add_argument("--base", default="origin/main")
    ap.add_argument("--files", nargs="*")
    ap.add_argument("--git-log", help="git log --no-merges --name-only --format=@@ output (a tree without .git)")
    ap.add_argument("--cmake-diff", help="git diff -U0 of CMakeLists.txt against the base (a tree without .git)")
    ap.add_argument("--tier", choices=("push", "ready"), default="ready",
                    help="push: the per-push smoke (PUSH_SMOKE, no co-changed tests); ready (default): the T0 before READY")
    ap.add_argument("-v", "--verbose", action="store_true")
    ap.add_argument("--self-test", action="store_true")
    ap.add_argument("--site-readers", nargs="+", metavar="FILE",
                    help="no build needed: which test sources read these website/ files (sitepush.sh runs T0 when any do)")
    a = ap.parse_args()
    if a.self_test:
        return self_test()
    root = sh("git", "rev-parse", "--show-toplevel").strip() or os.getcwd()
    if a.site_readers:
        for name, why in sorted(site_readers(root, a.site_readers, runnable=set(runnable_scripts(root))).items()):
            print(f"{name}: {why}")
        return 0
    build = os.path.abspath(a.build)
    files = a.files if a.files is not None else changed_files(root, a.base)
    if a.verbose:
        print(f"{len(files)} changed file(s)", file=sys.stderr)
    cmake_diff = open(a.cmake_diff, encoding="utf-8").read() if a.cmake_diff else None
    if cmake_diff is None and a.files is None and "CMakeLists.txt" in files:
        cmake_diff = sh("git", "diff", "-U0", sh("git", "merge-base", a.base, "HEAD", cwd=root).strip() or a.base, "--", "CMakeLists.txt", cwd=root)
    print(impacted(root, build, files, a.verbose, log_file=a.git_log, cmake_diff=cmake_diff, tier=a.tier))
    return 0


if __name__ == "__main__":
    sys.exit(main())
