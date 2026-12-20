#!/usr/bin/env python3
# SculptForge - open source digital sculpting
# SPDX-License-Identifier: GPL-3.0-or-later
"""May this release go out as a HOTFIX (scripts/release.sh X.Y.Z --stage --hotfix vX.Y.W <sha>...), without the PC suite?

  tools/release/hotfix_eligible.py BASE [HEAD]   BASE = the last tag (vX.Y.W), HEAD default HEAD (the hotfix branch)
        exit 0: eligible, prints "hotfix: PC suite skipped (eligible: N files, all allowlisted)"
        exit 1: not eligible: every offending path with its reason, then "use the full train"
        exit 2: can't compare
  tools/release/hotfix_eligible.py --self-test

The cumulative diff BASE..HEAD, minus the bump paperwork (the version lines step bump writes, CHANGELOG.md, the What's New
pin; tools/release/paperwork_only.py's exact files and lines), may touch ONLY allowlisted paths: the iOS and Android shells,
the UI and strings, tests/ui, docs, notes, store text and the site. DENY wins over ALLOW (the engine, renderer, file formats,
AI, link, Python, shaders, brush and asset data, build files, third-party code, dependency manifests, the build-input list
and workflows). A file in neither list is not eligible. One source: the regexes started from ~/Work/.sf/lane_fast.py's.
Mechanical on purpose: a diff the allowlist can't vouch for takes the full train (the PC PRIO suite, merge queue --with t1).
"""
import importlib.util
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))

ALLOW = [re.compile(p) for p in (
    r"^src/app/Ios[^/]*\.(mm|swift|cpp)$",
    r"^src/app/Android[^/]*\.cpp$",
    r"^android/app/src/.*\.java$",
    r"^android/app/src/(.*/)?res/xml/[^/]+$",
    r"^packaging/ios/",
    r"^src/app/Shell\.cpp$",
    r"^src/app/Panel[^/]*\.cpp$",
    r"^src/app/Ui[^/]*\.cpp$",
    r"^src/app/I18n[^/]*\.cpp$",
    r"^src/app/i18n/[^/]+/[^/]+\.inc$",
    r"^tests/ui/",
    r"^tests/test_i18n\.cpp$",
    r"^docs/.*\.md$",
    r"^changes/.*\.md$",
    r"^fastlane/",
    r"^website/",
)]

DENY = [re.compile(p) for p in (
    r"^src/(core|render|io|ai|link|python)/",
    r"\.(glsl|vert|frag|comp|geom|tesc|tese|wgsl|metal|hlsl|spv)$",  # shaders, wherever they live
    r"(^|/)shaders?/",
    r"^(assets|brushes)/",  # brush and asset data
    r"(^|/)CMakeLists\.txt$",  # build inputs
    r"\.cmake(\.in)?$",
    r"^cmake/",
    r"^third_party/",
    r"^(vcpkg|deps)/",  # dependency manifests
    r"(^|/)(vcpkg\.json|vcpkg-configuration\.json|conanfile\.(txt|py)|requirements[^/]*\.txt|pyproject\.toml|Package\.(swift|resolved)|Podfile(\.lock)?)$",
    r"(^|/)(build\.gradle(\.kts)?|settings\.gradle(\.kts)?|gradle\.properties|libs\.versions\.toml)$",
    r"^packaging/ios/.*(CMakeLists\.txt|\.cmake|\.pbxproj|\.xcconfig|\.xcworkspace/|Podfile|Package\.(swift|resolved)|project\.yml)",
    r"^tools/release/build_inputs\.txt$",  # which files count as build inputs
    r"^tools/release/build_key\.py$",
    r"^\.github/workflows/",
)]


def load(name):
    spec = importlib.util.spec_from_file_location(name, os.path.join(HERE, name + ".py"))
    m = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(m)
    return m


PAPER = load("paperwork_only")


def git(*args, cwd=None):
    return subprocess.run(["git", *args], capture_output=True, text=True, check=True, cwd=cwd).stdout


def classify(path):
    """(ok, why) for one changed path that is not bump paperwork. DENY wins."""
    if PAPER.app_input(path):
        return False, "compiled into the app (an app input, never the site lane)"
    for r in DENY:
        if r.search(path):
            return False, f"denied ({r.pattern})"
    for r in ALLOW:
        if r.search(path):
            return True, ""
    return False, "in neither list"


def check(base, head="HEAD", cwd=None):
    """(eligible paths, problems) of base..head: [(path, why)]. Bump paperwork: the version lines of CMakeLists.txt and
    the like, CHANGELOG.md, packaging/rez, CITATION.cff, the metainfo <release> line, the What's New pin."""
    files, problems = [], []
    for line in git("diff", "--no-renames", "--raw", base, head, cwd=cwd).splitlines():
        meta, path = line.split("\t", 1)
        om, nm, _, _, status = meta[1:].split()
        if om != nm and om != "000000" and nm != "000000":
            problems.append((path, "mode change"))
            continue
        rule = PAPER.LINES.get(path) if path in PAPER.LINES else False
        if rule is not False and not path.startswith(("tests/", "docs/", "website/")):
            # a bump file (CMakeLists.txt, CITATION.cff, ...): only its bump lines are allowed; CHANGELOG.md any lines
            if rule:
                bad = []
                for d in git("diff", "--no-renames", "-U0", base, head, "--", path, cwd=cwd).splitlines():
                    if d.startswith(("+++", "---")) or not d.startswith(("+", "-")):
                        continue
                    if not re.fullmatch(rule, d[1:]):
                        bad.append(d[:70])
                if bad:
                    problems.append((path, "more than the version bump: " + " | ".join(bad[:3])))
                    continue
            files.append(path)
            continue
        ok, why = classify(path)
        (files if ok else problems).append(path if ok else (path, why))
    return files, problems


def report(base, head="HEAD", cwd=None):
    files, problems = check(base, head, cwd)
    if problems:
        print(f"hotfix: not eligible, {len(problems)} path(s) outside the allowlist:")
        for p, why in problems:
            print(f"  {p}: {why}")
        print("use the full train")
        return 1
    if not files:
        print("hotfix: nothing changed since " + base + ": nothing to release")
        return 1
    print(f"hotfix: PC suite skipped (eligible: {len(files)} files, all allowlisted)")
    return 0


def self_test():
    import tempfile
    # the lists by name
    for p in ("src/app/IosShell.mm", "src/app/IosBridge.swift", "src/app/AndroidHttp.cpp", "android/app/src/main/java/a/B.java",
              "android/app/src/main/res/xml/network.xml", "packaging/ios/Info.plist.in", "src/app/Shell.cpp", "src/app/PanelBrush.cpp",
              "src/app/UiScale.cpp", "src/app/I18nDe.cpp", "src/app/i18n/de/tube.inc", "tests/ui/a.sfui", "tests/test_i18n.cpp", "docs/guide/a.md",
              "changes/fix-x.md", "fastlane/metadata/android/en-US/changelogs/16012.txt", "website/index.html"):
        assert classify(p) == (True, ""), p
    for p in ("src/core/Mesh.cpp", "src/render/Pass.cpp", "src/io/Obj.cpp", "src/ai/A.cpp", "src/link/L.cpp", "src/python/P.cpp",
              "src/app/App.cpp", "src/app/IosShell.h", "src/app/Android.mm", "assets/brushes/x.json", "brushes/a.sfbrush",
              "src/app/shaders/a.frag", "assets/shaders/x.glsl", "CMakeLists.txt", "src/CMakeLists.txt", "cmake/x.cmake",
              "third_party/zstd/a.c", "vcpkg.json", "vcpkg/ports/a.txt", "android/app/build.gradle", "packaging/ios/CMakeLists.txt",
              "packaging/ios/App.xcodeproj/project.pbxproj", "tools/release/build_inputs.txt", ".github/workflows/ci.yml",
              "website/founding.json", "website/link/a.js", "docs/supporters.txt", "docs/a.txt", "tests/a.cpp", "scripts/release.sh",
              "packaging/arch/PKGBUILD", "python/sculptforge/a.py"):
        assert not classify(p)[0], p
    assert "denied" in classify("src/core/Mesh.cpp")[1] and "neither" in classify("scripts/release.sh")[1]
    # DENY wins over ALLOW: a build file inside an allowlisted tree, a shader under tests/ui
    assert not classify("packaging/ios/Podfile")[0] and not classify("tests/ui/shaders/a.glsl")[0]
    with tempfile.TemporaryDirectory() as d:
        env = {"GIT_AUTHOR_NAME": "t", "GIT_AUTHOR_EMAIL": "t@t", "GIT_COMMITTER_NAME": "t", "GIT_COMMITTER_EMAIL": "t@t",
               "PATH": os.environ.get("PATH", ""), "HOME": d}

        def run(*a):
            subprocess.run(a, cwd=d, check=True, capture_output=True, env=env)

        def w(p, t):
            os.makedirs(os.path.dirname(os.path.join(d, p)) or d, exist_ok=True)
            open(os.path.join(d, p), "w").write(t)

        def commit(m):
            run("git", "add", "-A")
            run("git", "commit", "-qm", m)

        run("git", "init", "-q")
        w("CMakeLists.txt", 'project(SculptForge VERSION 1.2.3 LANGUAGES C CXX)\nset(SCULPTFORGE_PRERELEASE "")\nadd_x()\n')
        w("CHANGELOG.md", "## [Unreleased]\n\n## [1.2.3] - a\n")
        w("src/core/a.cpp", "int a;")
        w("src/app/IosShell.mm", "a")
        w("changes/f.md", "x")
        commit("tag")
        run("git", "tag", "v1.2.3")
        # an eligible hotfix: an iOS fix, its note, then the bump paperwork
        w("src/app/IosShell.mm", "b")
        w("changes/fix-ios.md", "fixed: x")
        commit("fix")
        w("CMakeLists.txt", 'project(SculptForge VERSION 1.2.4 LANGUAGES C CXX)\nset(SCULPTFORGE_PRERELEASE "")\nadd_x()\n')
        w("CHANGELOG.md", "## [Unreleased]\n\n## [1.2.4] - b\n\n## [1.2.3] - a\n")
        os.remove(os.path.join(d, "changes/fix-ios.md"))
        commit("Release 1.2.4")
        files, problems = check("v1.2.3", "HEAD", cwd=d)
        assert problems == [] and len(files) == 3, (files, problems)  # IosShell.mm, CMakeLists.txt, CHANGELOG.md (the note came and went)
        # an engine file refused, named; the build file with more than the version bump refused
        w("src/core/a.cpp", "int b;")
        commit("engine")
        files, problems = check("v1.2.3", "HEAD", cwd=d)
        assert [p for p, _ in problems] == ["src/core/a.cpp"], problems
        run("git", "reset", "-q", "--hard", "HEAD~1")
        w("CMakeLists.txt", 'project(SculptForge VERSION 1.2.4 LANGUAGES C CXX)\nset(SCULPTFORGE_PRERELEASE "")\nadd_y()\n')
        commit("build")
        files, problems = check("v1.2.3", "HEAD", cwd=d)
        assert [p for p, _ in problems] == ["CMakeLists.txt"] and "add_y" in problems[0][1], problems
        run("git", "reset", "-q", "--hard", "HEAD~1")
        # a file in neither list, and a mode change
        w("scripts/x.sh", "x")
        commit("script")
        assert [p for p, _ in check("v1.2.3", "HEAD", cwd=d)[1]] == ["scripts/x.sh"]
        run("git", "reset", "-q", "--hard", "HEAD~1")
        run("git", "update-index", "--chmod=+x", "src/app/IosShell.mm")  # (os.chmod does nothing on Windows; no `add -A` after it:
        run("git", "commit", "-qm", "mode")                                # with core.filemode off it would restore the old mode)
        assert check("v1.2.3", "HEAD", cwd=d)[1] == [("src/app/IosShell.mm", "mode change")]
    print("hotfix_eligible.py self-test passed")
    return 0


def main(argv):
    if argv[:1] == ["--self-test"]:
        return self_test()
    if not 1 <= len(argv) <= 2:
        print(__doc__)
        return 2
    try:
        return report(*argv)
    except (subprocess.CalledProcessError, ValueError) as e:
        print(f"can't compare {argv[0]} and {argv[1:] or 'HEAD'}: {e}")
        return 2


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
