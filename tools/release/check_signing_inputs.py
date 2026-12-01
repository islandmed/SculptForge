#!/usr/bin/env python3
# SculptForge - open source digital sculpting
# SPDX-License-Identifier: GPL-3.0-or-later
"""Provenance of what windows-sign.yml is about to sign with the production certificate (docs/releasing.md "Windows code
signing"). SignPath's origin verification only sees the windows-sign run on the tag, so the run that BUILT the files must be
checked here, before the first SignPath request:

  1. the run `--run-id` names (gh api repos/REPO/actions/runs/ID): this repository's own (not a fork's), a packages.yml or
     release.yml run, event push, workflow_dispatch or workflow_call (never pull_request*), on main, staging or the tag,
     concluded success, and built the tagged commit, or one with the same build-input key (tools/release/build_key.py: the
     reuse rule of the release itself);
  2. the unsigned installer, .zip and .mcpb downloaded from it are byte for byte the files the release published
     (their lines in the release's SHA256SUMS.txt);
  3. what is sent to SignPath is what those files contain: every file of signing-pack/binaries equals the same-named file
     in the published .zip, and every file of the NSIS staging directory (the installer is made from it) equals its file
     in the .zip, the portable marker being the only extra there.

    check_signing_inputs.py --repo OWNER/REPO --tag vX.Y.Z --run-id N --unsigned DIR --pack DIR
    check_signing_inputs.py self-test
Exit 0 and a summary, or 1 with every reason."""
import argparse
import hashlib
import json
import subprocess
import sys
import tempfile
import zipfile
from pathlib import Path

WORKFLOWS = {".github/workflows/packages.yml", ".github/workflows/release.yml"}
EVENTS = {"push", "workflow_dispatch", "workflow_call"}
HERE = Path(__file__).resolve().parent


def sha256(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for chunk in iter(lambda: f.read(1 << 20), b""):
            h.update(chunk)
    return h.hexdigest()


def run(cmd, **kw):
    return subprocess.run(cmd, text=True, stdout=subprocess.PIPE, stderr=subprocess.PIPE, **kw)


def tag_commit(tag):
    r = run(["git", "rev-parse", f"{tag}^{{commit}}"])
    return r.stdout.strip() if r.returncode == 0 else ""


def same_inputs(a, b):
    """True when two commits have the same build-input key (the release's own reuse rule)."""
    keys = set()
    for sha in (a, b):
        r = run([sys.executable, "-I", str(HERE / "build_key.py"), sha])
        if r.returncode != 0:
            run(["git", "fetch", "-q", "--depth=1", "--filter=blob:none", "origin", sha])
            r = run([sys.executable, "-I", str(HERE / "build_key.py"), sha])
        if r.returncode != 0:
            return False
        keys.add(r.stdout.split()[0])
    return len(keys) == 1


def check_run(repo, tag, run_id, gh_api=None):
    errs = []
    gh_api = gh_api or (lambda path: json.loads(run(["gh", "api", path]).stdout or "{}"))
    d = gh_api(f"repos/{repo}/actions/runs/{run_id}")
    if not d:
        return [f"run {run_id}: cannot read it (gh api repos/{repo}/actions/runs/{run_id})"]
    if (d.get("head_repository") or {}).get("full_name") != repo:
        errs.append(f"run {run_id} is not this repository's own (head_repository {(d.get('head_repository') or {}).get('full_name')})")
    path = (d.get("path") or "").split("@")[0]
    if path not in WORKFLOWS:
        errs.append(f"run {run_id} is workflow '{path}', not packages.yml or release.yml")
    ev = d.get("event") or ""
    if ev not in EVENTS or ev.startswith("pull_request"):
        errs.append(f"run {run_id} was triggered by '{ev}' (want push, workflow_dispatch or workflow_call)")
    if d.get("head_branch") not in ("main", "staging", tag):
        errs.append(f"run {run_id} ran on '{d.get('head_branch')}', not main, staging or {tag}")
    if d.get("conclusion") != "success":
        errs.append(f"run {run_id} concluded '{d.get('conclusion')}', not success")
    want = tag_commit(tag)
    got = d.get("head_sha") or ""
    if not want:
        errs.append(f"cannot resolve {tag} to a commit")
    elif got != want and not same_inputs(want, got):
        errs.append(f"run {run_id} built {got[:12]}, whose build inputs differ from {tag}'s commit {want[:12]}")
    return errs


def check_files(tag, unsigned, pack, sums_text):
    errs = []
    v = tag[1:]
    names = [f"SculptForge-{v}-windows-x86_64.{e}" for e in ("exe", "zip", "mcpb")]
    listed = {}
    for line in sums_text.splitlines():
        parts = line.split(None, 1)
        if len(parts) == 2:
            listed[parts[1].strip().lstrip("*")] = parts[0]
    for n in names:
        f = unsigned / n
        if not f.is_file():
            errs.append(f"{n} is not in the downloaded packages")
        elif listed.get(n) != sha256(f):
            errs.append(f"{n} is not the file the release published (SHA256SUMS.txt says {str(listed.get(n))[:12]}, the download is {sha256(f)[:12]})")
    if errs:
        return errs
    with zipfile.ZipFile(unsigned / names[1]) as z:
        members = {i.filename: i for i in z.infolist() if not i.is_dir()}
        by_base = {}
        for n in members:
            by_base.setdefault(n.rsplit("/", 1)[-1].lower(), []).append(n)

        def digest(member):
            h = hashlib.sha256()
            with z.open(member) as f:
                for chunk in iter(lambda: f.read(1 << 20), b""):
                    h.update(chunk)
            return h.hexdigest()

        for f in sorted((pack / "binaries").iterdir()):
            hits = by_base.get(f.name.lower(), [])
            if not hits or any(digest(m) != sha256(f) for m in hits):
                errs.append(f"signing-pack/binaries/{f.name} is not the file in the published .zip")
        nsis = pack / "nsis"
        trees = [d for d in nsis.iterdir() if d.is_dir() and (d / "bin" / "sculptforge.exe").is_file()] if nsis.is_dir() else []
        if len(trees) != 1:
            errs.append("signing-pack/nsis has no single staged install tree")
        else:
            tree = trees[0]
            top = {m.split("/", 1)[0] for m in members}
            if len(top) != 1:
                errs.append("the published .zip has more than one top directory")
            else:
                root = top.pop()
                seen = set()
                for f in sorted(p for p in tree.rglob("*") if p.is_file()):
                    rel = f.relative_to(tree).as_posix()
                    seen.add(f"{root}/{rel}")
                    m = members.get(f"{root}/{rel}")
                    if m is None or digest(m.filename) != sha256(f):
                        errs.append(f"the installer's file {rel} is not the one in the published .zip")
                extra = sorted(set(members) - seen)
                if extra != [f"{root}/bin/portable.txt"]:
                    errs.append(f"the .zip has files the installer tree lacks, other than portable.txt: {extra[:5]}")
    return errs


def self_test():
    with tempfile.TemporaryDirectory() as t:
        t = Path(t)
        repo = "o/r"
        sh = lambda *a: run(["git", "-c", "user.name=t", "-c", "user.email=t@e", *a], cwd=t)
        sh("init", "-q")
        (t / "f").write_text("x")
        sh("add", "-A")
        sh("commit", "-q", "-m", "a")
        sh("tag", "v1.2.3")
        import os
        cwd = os.getcwd()
        os.chdir(t)
        try:
            sha = tag_commit("v1.2.3")
            good = {"head_repository": {"full_name": repo}, "path": ".github/workflows/packages.yml", "event": "push",
                    "head_branch": "staging", "conclusion": "success", "head_sha": sha}
            api = lambda d: (lambda path: d)
            assert check_run(repo, "v1.2.3", 7, api(good)) == []
            assert check_run(repo, "v1.2.3", 7, api({**good, "path": ".github/workflows/packages.yml@refs/heads/staging"})) == []
            for bad in ({"head_repository": {"full_name": "fork/r"}}, {"path": ".github/workflows/evil.yml"}, {"event": "pull_request"},
                        {"event": "pull_request_target"}, {"head_branch": "feature"}, {"conclusion": "failure"},
                        {"head_sha": "0" * 40}):
                assert check_run(repo, "v1.2.3", 7, api({**good, **bad})), bad
            assert check_run(repo, "v1.2.3", 7, lambda p: {}), "unreadable run"
        finally:
            os.chdir(cwd)
        # the files
        un, pack = t / "un", t / "pack"
        (pack / "binaries").mkdir(parents=True)
        tree = pack / "nsis" / "SculptForge-1.2.3-windows-x86_64"
        (tree / "bin").mkdir(parents=True)
        for n, c in (("sculptforge.exe", b"exe"), ("sculptforge-cli.exe", b"cli")):
            (tree / "bin" / n).write_bytes(c)
            (pack / "binaries" / n).write_bytes(c)
        (tree / "README").write_bytes(b"r")
        un.mkdir()
        z = un / "SculptForge-1.2.3-windows-x86_64.zip"
        with zipfile.ZipFile(z, "w") as zf:
            for n, c in (("bin/sculptforge.exe", b"exe"), ("bin/sculptforge-cli.exe", b"cli"), ("README", b"r"), ("bin/portable.txt", b"p")):
                zf.writestr(f"SculptForge-1.2.3-windows-x86_64/{n}", c)
        (un / "SculptForge-1.2.3-windows-x86_64.exe").write_bytes(b"installer")
        (un / "SculptForge-1.2.3-windows-x86_64.mcpb").write_bytes(b"mcpb")
        sums = "".join(f"{sha256(p)}  {p.name}\n" for p in sorted(un.iterdir()))
        assert check_files("v1.2.3", un, pack, sums) == [], check_files("v1.2.3", un, pack, sums)
        # a package that is not the published one
        (un / "SculptForge-1.2.3-windows-x86_64.mcpb").write_bytes(b"other")
        assert any("mcpb" in e for e in check_files("v1.2.3", un, pack, sums))
        (un / "SculptForge-1.2.3-windows-x86_64.mcpb").write_bytes(b"mcpb")
        # a binary in the pack that the published zip does not contain
        (pack / "binaries" / "sculptforge.exe").write_bytes(b"EVIL")
        assert any("binaries/sculptforge.exe" in e for e in check_files("v1.2.3", un, pack, sums))
        (pack / "binaries" / "sculptforge.exe").write_bytes(b"exe")
        # a changed file in the installer tree, and an extra one
        (tree / "README").write_bytes(b"changed")
        assert any("README" in e for e in check_files("v1.2.3", un, pack, sums))
        (tree / "README").write_bytes(b"r")
        (tree / "extra.dll").write_bytes(b"x")
        assert any("extra.dll" in e for e in check_files("v1.2.3", un, pack, sums))
    print("check_signing_inputs self-test: OK")


def main():
    if len(sys.argv) > 1 and sys.argv[1] == "self-test":
        self_test()
        return 0
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--repo", required=True)
    ap.add_argument("--tag", required=True)
    ap.add_argument("--run-id", required=True)
    ap.add_argument("--unsigned", required=True, type=Path)
    ap.add_argument("--pack", required=True, type=Path)
    a = ap.parse_args()
    errs = check_run(a.repo, a.tag, a.run_id)
    with tempfile.TemporaryDirectory() as t:
        r = run(["gh", "release", "download", a.tag, "-R", a.repo, "-p", "SHA256SUMS.txt", "-D", t])
        sums = Path(t, "SHA256SUMS.txt")
        if r.returncode != 0 or not sums.is_file():
            errs.append(f"cannot download SHA256SUMS.txt of {a.tag} (is the release published?)")
        else:
            errs += check_files(a.tag, a.unsigned, a.pack, sums.read_text(encoding="utf-8"))
    for e in errs:
        print(f"::error::{e}")
    if errs:
        print(f"check_signing_inputs: refusing to sign (run {a.run_id}, {a.tag}): {len(errs)} problem(s)")
        return 1
    print(f"check_signing_inputs: run {a.run_id} is this repository's build of {a.tag}; the packages and the files sent to SignPath are the published ones")
    return 0


if __name__ == "__main__":
    sys.exit(main())
