#!/usr/bin/env python3
# SculptForge - open source digital sculpting
# SPDX-License-Identifier: GPL-3.0-or-later
"""The line's compiler cache (ccache-t0line-linux.<commit>, .github/workflows/t0-line-cache.yml) is read by t0.yml's build job alone.

    tools/ci/check_line_cache.py [--root DIR]
    tools/ci/check_line_cache.py --self-test

It is built on main from a commit that is not on main yet, so nothing that ships may start from it. Every cache step (actions/cache,
/restore, /save) of every workflow and local action is read: a key or restore key is a prefix on GitHub's side, so what is refused is
any that could match the line's cache, a shorter prefix included (`ccache-t0` would). An expression counts as every text in it; one
without any text must be on the short list below. The workflow that saves it stays by hand, on main, contents: read, without secrets.
Exit 0 ok, 1 refused.
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
LINE = "ccache-t0line-"
WRITER = "t0-line-cache.yml"
READER_KEY = "${{ steps.line.outputs.key }}"
SAVE_KEY = "ccache-t0line-linux.${{ env.LINE_SHA }}"
OPAQUE = {("ci.yml", "${{ steps.cmake-cache.outputs.cache-primary-key }}")}  # the key its own restore step (read here too) was given
USES = re.compile(r"^(\s*)(?:-\s+)?uses:\s*['\"]?actions/cache(/restore|/save)?@")


def cache_steps(text):
    """Yield (line number, "restore" | "save" | "both", [key and restore keys]) for each cache step."""
    lines = text.splitlines()
    for i, line in enumerate(lines):
        m = USES.match(line)
        if not m:
            continue
        start = i
        while start > 0 and not re.match(r"\s*- ", lines[start]):
            start -= 1
        ind = len(lines[start]) - len(lines[start].lstrip())
        end = i + 1
        while end < len(lines) and (not lines[end].strip() or len(lines[end]) - len(lines[end].lstrip()) > ind):
            end += 1
        keys, block = [], None
        for l in lines[start:end]:
            body, here = l.strip(), len(l) - len(l.lstrip())
            if block is not None and body and here > block:
                keys.append(body)
                continue
            block = None
            k = re.match(r"(?:- )?(key|restore-keys):\s*(.*)$", body)
            if k and re.match(r"[|>]", k.group(2)):
                block = here
            elif k and k.group(2):
                keys.append(re.sub(r"\s+#.*$", "", k.group(2)).strip("'\""))
        yield i + 1, {"/restore": "restore", "/save": "save"}.get(m.group(2), "both"), keys


def prefixes(key, text):
    """The texts a key can start with (`${{ matrix.x }}`: every value x has in the file), or None when it is an expression without any text."""
    head = key.split("${{", 1)[0]
    if head:
        return [head]
    m = re.match(r"\$\{\{\s*matrix\.([\w-]+)\s*\}\}", key)
    if m:
        return [v.strip() for v in re.findall(r"(?<![\w-])" + re.escape(m.group(1)) + r":\s*['\"]?([^'\",}\n]+)", text)] or None
    texts = [t for t in re.findall(r"'([^']*)'", key.split("}}", 1)[0]) if t]
    return [t for t in texts if "-" in t] or None


def matches_line(prefix):
    return prefix.startswith(LINE) or LINE.startswith(prefix)


def check(root):
    bad, reads, saves, count = [], 0, 0, 0
    files = sorted((root / ".github/workflows").glob("*.y*ml")) + sorted((root / ".github/actions").glob("**/action.y*ml"))
    for f in files:
        text = f.read_text(encoding="utf-8")
        job = {}
        name = None
        for n, l in enumerate(text.splitlines(), 1):
            m = re.match(r"^  ([\w-]+):\s*(#.*)?$", l)
            name = m.group(1) if m else name
            job[n] = name
        for n, what, keys in cache_steps(text):
            count += 1
            where = f"{f.name}:{n}"
            if not keys:
                bad.append(f"{where}: a cache step without a readable key")
            for key in keys:
                if key == READER_KEY and f.name == "t0.yml" and job[n] == "build" and what == "restore":
                    reads += 1
                elif key == SAVE_KEY and f.name == WRITER and what == "save":
                    saves += 1
                elif (f.name, key) in OPAQUE:
                    pass
                elif prefixes(key, text) is None:
                    bad.append(f"{where}: `{key}` does not say which cache it reads")
                elif any(matches_line(p) for p in prefixes(key, text)):
                    bad.append(f"{where}: `{key}` can match the line's cache ({LINE}...): only t0.yml's build job reads it, only {WRITER} saves it")
        if f.name not in ("t0.yml", WRITER) and ("t0line" in text or "SF_T0_LINE_SHA" in text):
            bad.append(f"{f.name}: names the line's cache")
    if reads != 1:
        bad.append(f"t0.yml: {reads} reads of the line's cache in job build, not 1")
    if saves != 1:
        bad.append(f"{WRITER}: {saves} saves of the line's cache, not 1")
    writer = root / ".github/workflows" / WRITER
    if writer.exists():
        t = "\n".join(re.sub(r"(^|\s)#.*$", "", l) for l in writer.read_text(encoding="utf-8").splitlines())
        on = re.search(r"^on:\n((?:  .*\n|\s*\n)*)", t, re.M)
        if not on or re.findall(r"^  (\w+):", on.group(1), re.M) != ["workflow_dispatch"]:
            bad.append(f"{WRITER}: starts by hand only (workflow_dispatch, nothing else)")
        if re.findall(r"^permissions:\n((?:  .*\n)+)", t, re.M) != ["  contents: read\n"] or t.count("permissions:") != 1:
            bad.append(f"{WRITER}: permissions are contents: read, once, for the whole file")
        if re.search(r"\bsecrets\b|github\.token|GITHUB_TOKEN|GH_TOKEN", t):
            bad.append(f"{WRITER}: reads a secret or a token")
        if t.count("actions/checkout@") != 1 or t.count("persist-credentials: false") != 1:
            bad.append(f"{WRITER}: one checkout, with persist-credentials: false")
        if re.findall(r"^.*\$\{\{\s*(?:inputs|github\.event)\b.*$", t, re.M) != ["      LINE_SHA: ${{ inputs.sha }}"]:
            bad.append(f"{WRITER}: the commit comes in once, through the environment (LINE_SHA), never in a command")
        if t.count("    if: github.ref == 'refs/heads/main'\n    runs-on:") != 1 or len(re.findall(r"^    runs-on:", t, re.M)) != 1:
            bad.append(f"{WRITER}: one job, on main only")
        for need in ('[[ "$LINE_SHA" =~ ^[0-9a-f]{40}$ ]] || {', 'git merge-base --is-ancestor "$LINE_SHA" "refs/remotes/origin/$LINE_BRANCH" || {'):
            if need not in t:
                bad.append(f"{WRITER}: the check `{need} ...` is gone")
    return bad, count


def self_test():
    import shutil
    import tempfile

    def case(edit):
        with tempfile.TemporaryDirectory() as d:
            root = Path(d)
            shutil.copytree(ROOT / ".github", root / ".github")
            wf = root / ".github/workflows"
            edit(wf)
            return check(root)[0]

    def sub(name, a, b):
        def edit(wf):
            t = (wf / name).read_text(encoding="utf-8")
            assert a in t, (name, a)
            (wf / name).write_text(t.replace(a, b, 1), encoding="utf-8")
        return edit

    def step(name, how, keys):
        def edit(wf):
            (wf / name).write_text("on: push\njobs:\n  a:\n    steps:\n      - uses: actions/cache" + how + "@" + "a" * 40 + "\n        with:\n          path: x\n" + keys, encoding="utf-8")
        return edit

    assert case(lambda wf: None) == []
    refused = {
        "a package build reads it": sub("packages.yml", "restore-keys: ccache-pkg-macos.", "restore-keys: ccache-t0line-linux."),
        "a shorter prefix": step("x.yml", "/restore", "          key: k\n          restore-keys: ccache-t0\n"),
        "the shortest": step("x.yml", "", "          key: c\n"),
        "in a block of keys": step("x.yml", "/restore", "          key: k-1\n          restore-keys: |\n            ccache-pkg-\n            ccache-t0line-linux.\n"),
        "in an expression": step("x.yml", "/restore", "          key: ${{ matrix.a == 'b' && 'ccache-t0line-linux.' || '' }}\n"),
        "in a matrix value": sub("packages.yml", "ci: 'ccache-ci-CY2027.'", "ci: 'ccache-t0line-linux.'"),
        "a key nobody can read": step("x.yml", "/restore", "          key: ${{ inputs.key }}\n"),
        "no key": step("x.yml", "/restore", ""),
        "the reader's key elsewhere": step("x.yml", "/restore", "          key: ${{ steps.line.outputs.key }}\n"),
        "saved elsewhere": step("x.yml", "/save", "          key: ccache-t0line-linux.${{ env.LINE_SHA }}\n"),
        "the variable elsewhere": step("x.yml", "/restore", "          key: k-${{ vars.SF_T0_LINE_SHA }}\n"),
        "t0.yml's store job too": sub("t0.yml", "          restore-keys: |\n            ccache-t0-linux.\n", "          restore-keys: |\n            ${{ steps.line.outputs.key }}\n            ccache-t0-linux.\n"),
        "a push starts it": sub(WRITER, "on:\n", "on:\n  push:\n"),
        "it may write": sub(WRITER, "contents: read\n", "contents: read\n  actions: write\n"),
        "a token": sub(WRITER, "      LINE_BRANCH:", "      GH_TOKEN: ${{ github.token }}\n      LINE_BRANCH:"),
        "credentials kept": sub(WRITER, "persist-credentials: false", "persist-credentials: true"),
        "the commit in a command": sub(WRITER, "git checkout -q --detach \"$LINE_SHA\"", "git checkout -q --detach ${{ inputs.sha }}"),
        "any ref": sub(WRITER, "    if: github.ref == 'refs/heads/main'\n    runs-on:", "    runs-on:"),
        "no form check": sub(WRITER, "=~ ^[0-9a-f]{40}$", "=~ ^[0-9a-f]+"),
        "no branch check": sub(WRITER, "git merge-base --is-ancestor", "true"),
    }
    for what, edit in refused.items():
        assert case(edit), f"not refused: {what}"
    assert case(step("x.yml", "/restore", "          key: ccache-t0-linux.${{ github.sha }}\n          restore-keys: ccache-t0-linux.\n")) == []
    print(f"check_line_cache self-test ok ({len(refused)} refusals)")


def main(argv):
    if argv[1:] == ["--self-test"]:
        self_test()
        return 0
    root = Path(argv[2]) if argv[1:2] == ["--root"] and len(argv) == 3 else ROOT
    bad, count = check(root)
    for b in bad:
        print("REFUSED " + b)
    if not bad:
        print(f"ok: {count} cache steps, the line's cache read by t0.yml's build job alone")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
