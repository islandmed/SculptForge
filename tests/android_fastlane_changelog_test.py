#!/usr/bin/env python3
# SculptForge - open source digital sculpting
# SPDX-License-Identifier: GPL-3.0-or-later
"""tools/android/fastlane_changelog.py: an "Android: ..." CHANGELOG entry keeps the text after its label (0.15.8 shipped three bare
"• Android" lines), and a note line that is only a label fails the check instead of reaching the store."""
import importlib.util
import os
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
spec = importlib.util.spec_from_file_location("fastlane_changelog", ROOT / "tools" / "android" / "fastlane_changelog.py")
fc = importlib.util.module_from_spec(spec)
spec.loader.exec_module(fc)

CHANGELOG = """# Changelog

## [9.9.9] - 2026-12-08

- **Android: member sign-in**: members sign in with the code from their welcome mail. More detail here.
- **Android: Google Play only**: the site says Android is on Google Play for members.
- Booleans keep their quads again, and the Android build opens glTF with colour. Thanks @someone.
- Desktop only change.

## [9.9.8] - 2026-12-01

- Older.
"""


def find_bash():
    """A bash that understands the step's script: Git for Windows' on a Windows runner (PATH's bash.exe there can be WSL's)."""
    for c in (r"C:\\Program Files\\Git\\bin\\bash.exe", r"C:\\Program Files\\Git\\usr\\bin\\bash.exe"):
        if os.name == "nt" and os.path.exists(c):
            return c
    return shutil.which("bash")


def write_lf(path, text):  # (Path.write_text(newline=) needs Python 3.10; the VFX platform builds run 3.9)
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        f.write(text)


def guard_notes(bash, tag_files):
    """Run play.yml's "Release notes" step (the guard job: no secret) on a checkout of a tag holding CHANGELOG.md and tag_files
    ({path: text}); returns (exit code, the notes the publish job would get or None, the step's output)."""
    wf = (ROOT / ".github" / "workflows" / "play.yml").read_text(encoding="utf-8")
    step = re.search(r"- name: Release notes\n(?:.*\n)*?        run: \|\n((?:          .*\n|\n)+)", wf)
    # (the runner's `python3` is this interpreter here: Windows has no python3 on PATH; slashes keep Git bash's paths whole)
    script = "\n".join(l[10:] for l in step.group(1).splitlines()).replace("python3 -I", f'"{Path(sys.executable).as_posix()}" -I')
    tree = Path(tempfile.mkdtemp(prefix="play-guard."))
    (tree / "tools" / "android").mkdir(parents=True)
    shutil.copy(ROOT / "tools" / "android" / "fastlane_changelog.py", tree / "tools" / "android")
    write_lf(tree / "CHANGELOG.md", CHANGELOG)
    for p, text in tag_files.items():
        (tree / p).parent.mkdir(parents=True, exist_ok=True)
        write_lf(tree / p, text)
    env = dict(os.environ, TAG="v9.9.9", CODE="9009009", GITHUB_STEP_SUMMARY=(tree / "summary.md").as_posix())
    r = subprocess.run([bash, "-c", script], cwd=tree, env=env, capture_output=True)
    out = tree / "play-notes" / "9009009.txt"
    got = out.read_bytes().decode("utf-8") if out.exists() else None
    # (bytes: `python -I` ignores PYTHONUTF8, so a Windows console codepage prints the bullet as one byte)
    log = (r.stdout + r.stderr).decode("utf-8", errors="replace")
    if r.returncode and os.environ.get("SF_TEST_VERBOSE"):
        print(log)
    shutil.rmtree(tree, ignore_errors=True)
    return r.returncode, got, log


def main():
    fails = []

    def expect(name, ok):
        if not ok:
            fails.append(name)

    tmp = Path(tempfile.mkdtemp(prefix="fastlane-test."))
    (tmp / "CHANGELOG.md").write_text(CHANGELOG, encoding="utf-8")
    fc.ROOT = tmp
    text = fc.changelog("9.9.9")
    lines = text.splitlines()
    expect("label dropped, text kept", "• Member sign-in" in lines and "• Google Play only" in lines)
    expect("no bare Android line", "• Android" not in lines and not any(fc.label_only(l) for l in lines))
    expect("unlabelled entry kept", "• Booleans keep their quads again, and the Android build opens glTF with colour." in lines)
    expect("desktop entry left out", not any("Desktop only" in l for l in lines))
    expect("closing line", lines[-1].startswith("• Everything in SculptForge 9.9.9"))

    for bad in ("• Android", "• Android:", "•", "• ", "• Play:"):
        expect(f"label-only {bad!r}", fc.label_only(bad))
    for good in ("• Android build opens glTF", "• Member sign-in"):
        expect(f"text line {good!r}", not fc.label_only(good))

    try:
        fc.lint("• Android\n• Fine line\n", "x")
        expect("lint fails on a bare label", False)
    except SystemExit as e:
        expect("lint names the line", "• Android" in str(e))

    notes = "fastlane/metadata/android/en-US/changelogs/9009009.txt"
    bash = find_bash()
    if bash is None:
        print("android_fastlane_changelog: no bash, the guard step cases are skipped")
    else:
        rc, got, log = guard_notes(bash, {})
        expect(f"tag without a notes file: generated ({log.strip()[-300:]})",
               rc == 0 and got is not None and "• Member sign-in" in got and "Everything in SculptForge 9.9.9" in got)
        rc, got, log = guard_notes(bash, {notes: "• Hand written note\n"})
        expect(f"a file in the tag wins ({log.strip()[-300:]})", rc == 0 and got == "• Hand written note\n")
        rc, got, log = guard_notes(bash, {notes: ""})
        expect(f"an empty file in the tag fails ({log.strip()[-300:]})", rc != 0 and got is None and "is empty" in log)
        rc, got, log = guard_notes(bash, {notes: "• Android\n• Fine\n"})
        expect(f"a label-only line in the tag's file fails ({log.strip()[-300:]})",
               rc != 0 and got is None and "no text after the label" in log)

    for f in fails:
        print("FAIL", f)
    print("android_fastlane_changelog: " + ("FAILED" if fails else "ok"))
    return 1 if fails else 0


if __name__ == "__main__":
    raise SystemExit(main())
