#!/usr/bin/env python3
# SculptForge - open source digital sculpting
# SPDX-License-Identifier: GPL-3.0-or-later
"""Every workflow step that saves an Actions cache saves only from main, unless tools/ci/cache_save_allow.txt says why not.

    tools/ci/check_cache_saves.py [--root DIR]
    tools/ci/check_cache_saves.py --self-test

The repository gets 10 GB of cache and evicts the least recently used first. A cache saved under refs/tags/* or a one-off
branch can be read only by that same ref, so it is dead weight that pushes main's compiler caches out (12-20: v0.16.20 saved
about 700 MB on its tag and the next T0 built cold, 54 minutes instead of about 15). So each `uses: actions/cache/save@...` step
needs an `if:` that names `github.ref == 'refs/heads/main'` and nothing wider (no `||`, no `github.ref !=`, no startsWith, no other ref).
`env.SAVE_CACHE` in the `if:` is read as the workflow's top-level `SAVE_CACHE:` expression, which must pass the same test.
A step that must save from another ref (staging's own caches, a t0/release branch) is listed in cache_save_allow.txt:
`file<TAB>text on the step's key: line<TAB>reason`; an allow line that matches no save step fails (the list only shrinks).
Not covered: the combined `actions/cache@...` step (restore, then save in the job's post step on an exact-key miss); every
one is keyed by a lockfile hash that main saves first, so a tag or branch run hits it.
Exit 0 ok, 1 refused, 2 usage error.
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
MAIN = "github.ref == 'refs/heads/main'"
SAVE = re.compile(r"^(\s*)(?:-\s+)?uses:\s*actions/cache/save@")


def steps(text):
    """Yield (first line number, step text) for each step that uses actions/cache/save."""
    lines = text.splitlines()
    for i, line in enumerate(lines):
        m = SAVE.match(line)
        if not m:
            continue
        # The step starts at the nearest earlier line "<indent>- " whose indent is below this key's (or the same, when
        # `- uses:` is the first key); it ends before the next such "- " line at that indent.
        start = i
        while start > 0:
            s = lines[start]
            ind = len(s) - len(s.lstrip())
            if s.lstrip().startswith("- ") and ind <= len(m.group(1)):
                break
            start -= 1
        ind = len(lines[start]) - len(lines[start].lstrip())
        end = i + 1
        while end < len(lines):
            s = lines[end]
            if s.strip() and (len(s) - len(s.lstrip())) <= ind:
                break
            end += 1
        yield start + 1, "\n".join(lines[start:end])


def field(step, name):
    m = re.search(r"^[\s-]*" + name + r":\s*(.*)$", step, re.M)
    return m.group(1).strip() if m else None


def main_only(cond):
    """True when the expression is true on main alone (one equality with main's ref, and no way around it)."""
    c = cond.strip()
    if c.startswith("${{") and c.endswith("}}"):
        c = c[3:-2].strip()
    if "||" in c or re.search(r"github\.ref\s*!=", c) or "startsWith" in c or "contains(" in c or "!(" in c:
        return False
    if re.search(r"refs/(?!heads/main')", c.replace(MAIN, "")):
        return False
    return MAIN in c


def load_allow(root):
    path = root / "tools/ci/cache_save_allow.txt"
    out = []
    for n, line in enumerate(path.read_text(encoding="utf-8").splitlines(), 1) if path.exists() else []:
        if line.strip() and not line.startswith("#"):
            parts = line.split("\t")
            if len(parts) != 3 or not all(x.strip() for x in parts):
                sys.exit(f"{path.name}:{n}: want file<TAB>text on the key line<TAB>reason")
            out.append((parts[0].strip(), parts[1].strip(), parts[2].strip(), n))
    return out


def check(root):
    """(problems, saves counted)."""
    allow = load_allow(root)
    used = set()
    bad = []
    count = 0
    for wf in sorted((root / ".github/workflows").glob("*.yml")):
        text = wf.read_text(encoding="utf-8")
        save_env = None
        m = re.search(r"^  SAVE_CACHE:\s*(.*)$", text, re.M)
        if m:
            save_env = m.group(1)
        for line_no, step in steps(text):
            count += 1
            key = field(step, "key") or ""
            cond = field(step, "if")
            name = field(step, "name") or key
            hit = [i for i, (f, t, _, _) in enumerate(allow) if f == wf.name and t in key]
            used.update(hit)
            if hit:
                continue
            where = f"{wf.name}:{line_no}: {name}"
            if cond is None:
                bad.append(f"{where}: saves on every ref (no `if:`)")
                continue
            expanded = cond
            if "env.SAVE_CACHE" in cond:
                if save_env is None:
                    bad.append(f"{where}: reads env.SAVE_CACHE but the workflow does not define it")
                    continue
                if not main_only(save_env):
                    bad.append(f"{where}: SAVE_CACHE ({save_env}) is not main-only")
                    continue
                expanded = cond.replace("env.SAVE_CACHE == 'true'", MAIN)
            if not main_only(expanded):
                bad.append(f"{where}: `if: {cond}` is not main-only")
    for i, (f, t, _, n) in enumerate(allow):
        if i not in used:
            bad.append(f"cache_save_allow.txt:{n}: matches no cache save step ({f}: {t})")
    return bad, count


def self_test():
    import tempfile
    wf = """name: X
env:
  SAVE_CACHE: ${{ github.ref == 'refs/heads/main' && github.event_name != 'pull_request' }}
jobs:
  a:
    steps:
      - name: ok main
        if: always() && github.ref == 'refs/heads/main'
        uses: actions/cache/save@abc # v6
        with:
          key: k1.${{ github.sha }}
      - if: env.SAVE_CACHE == 'true'
        uses: actions/cache/save@abc # v6
        with:
          key: k2
      - name: unconditional
        uses: actions/cache/save@abc # v6
        with:
          key: k3
      - name: also staging
        if: github.ref == 'refs/heads/main' || github.ref == 'refs/heads/staging'
        uses: actions/cache/save@abc # v6
        with:
          key: k4
      - name: not main
        if: ${{ !startsWith(github.ref, 'refs/tags/') }}
        uses: actions/cache/save@abc # v6
        with:
          key: k5
      - name: restore is not a save
        uses: actions/cache/restore@abc # v6
        with:
          key: k6
"""
    with tempfile.TemporaryDirectory() as d:
        root = Path(d)
        (root / ".github/workflows").mkdir(parents=True)
        (root / "tools/ci").mkdir(parents=True)
        (root / ".github/workflows/x.yml").write_text(wf)
        bad, n = check(root)
        assert n == 5, n
        assert len(bad) == 3, bad
        assert any("k3" in b or "unconditional" in b for b in bad), bad
        assert any("also staging" in b for b in bad), bad
        assert any("not main" in b for b in bad), bad
        (root / "tools/ci/cache_save_allow.txt").write_text("x.yml\tk4\tstaging reads its own\nx.yml\tk3\tr\nx.yml\tgone\tr\n")
        bad, _ = check(root)
        assert len(bad) == 2 and any("gone" in b for b in bad) and any("not main" in b for b in bad), bad
        (root / ".github/workflows/x.yml").write_text(wf.replace("${{ github.ref == 'refs/heads/main' &&", "${{ !startsWith(github.ref, 'refs/tags/') &&"))
        bad, _ = check(root)
        assert any("SAVE_CACHE" in b for b in bad), bad
    print("check_cache_saves self-test ok")


def main(argv):
    if argv[1:] == ["--self-test"]:
        self_test()
        return 0
    root = ROOT
    if argv[1:2] == ["--root"] and len(argv) == 3:
        root = Path(argv[2])
    elif len(argv) > 1:
        print(__doc__)
        return 2
    bad, count = check(root)
    for b in bad:
        print("REFUSED " + b)
    if bad:
        print(f"{len(bad)} cache save(s) can write from a tag or a one-off branch: add `&& github.ref == 'refs/heads/main'` to the step's if, "
              "or list it in tools/ci/cache_save_allow.txt with the reason (docs: the top of this file).")
        return 1
    print(f"ok: {count} cache save steps, each main-only or allow-listed")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
