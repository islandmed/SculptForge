#!/usr/bin/env python3
# SculptForge - open source digital sculpting
# SPDX-License-Identifier: GPL-3.0-or-later
"""Checks the packages a release is about to publish (release.yml, jobs verify and publish). Refuses on any mismatch.

  verify_staged.py DIST SUMS --run ID --sha SHA [--staged [--ref REF]] [--repo R] [--sums-only] [--require-signed]
  verify_staged.py DIST SUMS --run ID --sha SHA --repo R --replace-dmg SIGNED.dmg

1. Checksums: DIST holds exactly the files SUMS lists (SHA256SUMS.staged.txt, written by packages.yml's job sums in
   the run that built them), and each file's SHA-256, computed here, is the one listed.
2. Provenance (skipped with --sums-only): each file has a GitHub artifact attestation (actions/attest-build-provenance
   in packages.yml), checked with `gh attestation verify`: signed by this repository's packages.yml, for exactly SHA,
   in run ID; with --staged also from a push to REF (default refs/heads/staging; refs/heads/main when main's run built
   it). SHA is the commit the run built: the tagged one, or one with the same build-input key (tools/release/staged_run.py).
3. Windows: the installer, and the exes inside the .zip and the .mcpb, never carry SignPath's TEST certificate (a dry
   run's; always checked). Unsigned is allowed: with SIGNING=signpath a release-policy request not approved in time
   ships unsigned (docs/releasing.md "Windows code signing"). --require-signed (by hand) also refuses unsigned ones.
4. --replace-dmg (job publish, only when job mac-notarize produced a Developer ID signed and notarized .dmg): DIST must still be
   exactly the recorded files; SIGNED.dmg must have the name of the one recorded macOS .dmg (SculptForge-X-darwin-universal.dmg)
   and an attestation from release.yml in THIS run (--run is the Release run's id, mac-notarize attests it) for SHA; it then
   replaces that file, and the only difference left from the record is that file's SHA-256. Nothing looser.
"""
import argparse
import hashlib
import json
import re
import shutil
import subprocess
import sys
import zipfile
from pathlib import Path


def sha256(p):
    h = hashlib.sha256()
    with open(p, "rb") as f:
        for b in iter(lambda: f.read(1 << 20), b""):
            h.update(b)
    return h.hexdigest()


def read_sums(text):
    out = {}
    for line in text.splitlines():
        if not line.strip():
            continue
        digest, name = line.split(None, 1)
        out[name.lstrip("*")] = digest.lower()
    return out


def check_sums(dist, sums):
    """Problems: files missing, extra or with another SHA-256 than recorded."""
    have = {p.name for p in Path(dist).iterdir() if p.is_file()}
    errs = [f"{n}: recorded but not downloaded" for n in sorted(set(sums) - have)]
    errs += [f"{n}: not in the recorded checksums" for n in sorted(have - set(sums))]
    errs += [f"{n}: SHA-256 {d} here, {sums[n]} recorded" for n in sorted(have & set(sums))
             if (d := sha256(Path(dist) / n)) != sums[n]]
    return errs


def attested(certs, run, staged):
    """True when one attestation's certificate is from run `run` (and, staged, a push)."""
    for c in certs:
        if f"/actions/runs/{run}/" not in c.get("runInvocationURI", ""):
            continue
        if staged and c.get("buildTrigger") != "push":
            continue
        return True
    return False


def check_attestation(path, repo, run, sha, staged, ref="refs/heads/staging", workflow="packages.yml"):
    cmd = ["gh", "attestation", "verify", str(path), "--repo", repo, "--signer-workflow", f"{repo}/.github/workflows/{workflow}",
           "--source-digest", sha, "--format", "json"]
    if staged:
        cmd += ["--source-ref", ref]
    p = subprocess.run(cmd, capture_output=True, text=True)
    if p.returncode != 0:
        return f"{path.name}: no valid attestation ({(p.stderr or p.stdout).strip().splitlines()[-1:] or ['gh failed']})"
    certs = [r["verificationResult"]["signature"]["certificate"] for r in json.loads(p.stdout)]
    if not attested(certs, run, staged):
        return f"{path.name}: attested, but not by run {run}{' on a push to ' + ref if staged else ''}"
    return None


# The one file release.yml's mac-notarize job may replace: the universal .dmg (packages.yml's name for it).
DMG_NAME = re.compile(r"^SculptForge-[0-9][\w.+-]*-darwin-universal\.dmg$")


def replace_dmg(dist, sums, new, attest):
    """Swap the signed .dmg `new` into `dist`. `attest(path)` returns a problem text or None (check_attestation against
    this run's release.yml). Problems, or [] when the swap is done and the only difference from `sums` is that file."""
    dist, new = Path(dist), Path(new)
    errs = check_sums(dist, sums)
    if errs:
        return [f"before the swap: {e}" for e in errs]
    name = new.name
    if not DMG_NAME.match(name):
        return [f"{name}: not a macOS .dmg name (SculptForge-X-darwin-universal.dmg)"]
    if name not in sums or not (dist / name).is_file():
        return [f"{name}: no such recorded .dmg to replace"]
    if sum(1 for n in sums if DMG_NAME.match(n)) != 1:
        return ["more than one recorded macOS .dmg: refusing to guess which the signed one replaces"]
    if not new.is_file() or new.is_symlink():
        return [f"{name}: signed file missing"]
    if (e := attest(new)):
        return [e]
    shutil.copyfile(new, dist / name)
    left = check_sums(dist, sums)
    if len(left) != 1 or not left[0].startswith(f"{name}: SHA-256 "):  # (nothing left would mean the same bytes: not signed)
        return [f"after the swap, {name} must be the only difference from the record: {left}"]
    return []


def pe_signed(data):
    """True when a PE file has an Authenticode certificate table (data directory 4). Presence only: packages.yml's
    Windows job verified the signatures; this catches packages that were never signed (or test-signed)."""
    return pe_cert(data) is not None


def pe_cert(data):
    """The bytes of a PE file's Authenticode certificate table (the whole file needed), or None."""
    if data[:2] != b"MZ" or len(data) < 0x40:
        return None
    pe = int.from_bytes(data[0x3C:0x40], "little")
    if data[pe:pe + 4] != b"PE\0\0":
        return None
    opt = pe + 24
    entry = opt + (112 if int.from_bytes(data[opt:opt + 2], "little") == 0x20B else 96) + 4 * 8
    off, size = int.from_bytes(data[entry:entry + 4], "little"), int.from_bytes(data[entry + 4:entry + 8], "little")
    return data[off:off + size] if off > 0 and size > 0 else None


# SignPath's test policy: a self-signed certificate, never for a release ("Test certificate for 'SculptForge [OSS]'" in the
# OSS org; "SculptForge Test" in the self-test and the old trial org)
TEST_CERTS = tuple(t.encode(e) for t in ("SculptForge Test", "Test certificate for 'SculptForge") for e in ("utf-8", "utf-16-be"))


def signed_problem(name, data, require=True):
    cert = pe_cert(data)
    if cert is None:
        return [f"{name}: not code-signed (--require-signed)"] if require else []
    if any(t in cert for t in TEST_CERTS):
        return [f"{name}: signed with SignPath's TEST certificate (self-signed, not for release)"]
    return []


def check_signed(dist, require=True):
    """Problems: Windows executables (installer, and inside the .zip and .mcpb) signed with the test certificate, or
    (require) without a signature."""
    errs = []
    for p in sorted(Path(dist).iterdir()):
        if "windows" not in p.name:
            continue
        if p.suffix == ".exe":
            errs += signed_problem(p.name, p.read_bytes(), require)
        elif p.suffix in (".zip", ".mcpb"):
            with zipfile.ZipFile(p) as z:
                exes = [n for n in z.namelist() if n.lower().endswith(".exe")]
                if not exes:
                    errs.append(f"{p.name}: holds no .exe to check")
                for n in exes:
                    errs += signed_problem(f"{p.name}: {n}", z.read(n), require)
    return errs


def fake_pe(signed, pe32plus=True, cert=b"CN=SculptForge Team"):
    """A PE header with just enough in it for pe_signed (self-test); the certificate table is `cert`."""
    b = bytearray(0x200)
    b[:2] = b"MZ"
    b[0x3C:0x40] = (0x80).to_bytes(4, "little")
    b[0x80:0x84] = b"PE\0\0"
    opt = 0x80 + 24
    b[opt:opt + 2] = (0x20B if pe32plus else 0x10B).to_bytes(2, "little")
    entry = opt + (112 if pe32plus else 96) + 32
    if signed:
        b[entry:entry + 8] = (0x200).to_bytes(4, "little") + len(cert).to_bytes(4, "little")
        b += cert
    return bytes(b)


def self_test():
    import tempfile
    bad = []
    with tempfile.TemporaryDirectory() as d:
        (Path(d) / "a.deb").write_bytes(b"deb")
        (Path(d) / "b.dmg").write_bytes(b"dmg")
        good = {"a.deb": sha256(Path(d) / "a.deb"), "b.dmg": sha256(Path(d) / "b.dmg")}
        cases = {
            "good": (good, 0),
            "changed": ({**good, "b.dmg": "0" * 64}, 1),
            "missing": ({**good, "c.exe": "0" * 64}, 1),
            "extra": ({"a.deb": good["a.deb"]}, 1),
        }
        for name, (sums, n) in cases.items():
            if bool(check_sums(d, sums)) != bool(n):
                bad.append(f"sums {name}: {check_sums(d, sums)}")
    with tempfile.TemporaryDirectory() as d:
        d = Path(d)
        dmg = "SculptForge-1.2.3-darwin-universal.dmg"

        def setup(name, files, signed=b"signed", new_name=dmg):
            dd = d / name
            (dd / "dist").mkdir(parents=True)
            (dd / "new").mkdir()
            for n, data in files.items():
                (dd / "dist" / n).write_bytes(data)
            (dd / "new" / new_name).write_bytes(signed)
            sums = {n: hashlib.sha256(data).hexdigest() for n, data in files.items()}
            return dd / "dist", sums, dd / "new" / new_name

        files = {dmg: b"adhoc", "a.deb": b"deb", "SculptForge-1.2.3-windows-x86_64.exe": b"exe"}
        ok_att, no_att = (lambda p: None), (lambda p: f"{p.name}: no valid attestation")
        for name, (mut, att, want) in {
            "swap": (lambda dist, sums, new: None, ok_att, 0),
            "unattested": (lambda dist, sums, new: None, no_att, 1),
            "dist tampered": (lambda dist, sums, new: (dist / "a.deb").write_bytes(b"evil"), ok_att, 1),
            "dist missing a file": (lambda dist, sums, new: (dist / "a.deb").unlink(), ok_att, 1),
            "dist extra file": (lambda dist, sums, new: (dist / "x.sh").write_bytes(b"x"), ok_att, 1),
            "other name": (lambda dist, sums, new: new.rename(new.with_name("SculptForge-1.2.3-windows-x86_64.exe")), ok_att, 1),
            "wrong version name": (lambda dist, sums, new: new.rename(new.with_name("SculptForge-9.9.9-darwin-universal.dmg")), ok_att, 1),
            "not a dmg": (lambda dist, sums, new: new.rename(new.with_name("a.deb")), ok_att, 1),
            "second dmg recorded": (lambda dist, sums, new: ((dist / "SculptForge-0.9-darwin-universal.dmg").write_bytes(b"o"),
                                    sums.update({"SculptForge-0.9-darwin-universal.dmg": hashlib.sha256(b"o").hexdigest()})), ok_att, 1),
            "same bytes (nothing signed)": (lambda dist, sums, new: new.write_bytes(b"adhoc"), ok_att, 1),
        }.items():
            dist, sums, new = setup(name.replace(" ", "_"), files)
            mut(dist, sums, new)
            got = replace_dmg(dist, sums, new, att)
            if bool(got) != bool(want):
                bad.append(f"replace_dmg {name}: {got}")
            if want and (dist / dmg).exists() and (dist / dmg).read_bytes() == b"signed":
                bad.append(f"replace_dmg {name}: swapped despite refusing")
            if not want and ((dist / dmg).read_bytes() != b"signed" or len(check_sums(dist, sums)) != 1):
                bad.append(f"replace_dmg {name}: the swap left more than the .dmg differing")
    if read_sums("ab  x\ncd *y\n") != {"x": "ab", "y": "cd"}:
        bad.append("read_sums")
    run = "https://github.com/o/r/actions/runs/42/attempts/1"
    certs = {
        "staged push": ([{"runInvocationURI": run, "buildTrigger": "push"}], True, True),
        "other run": ([{"runInvocationURI": run.replace("42", "43"), "buildTrigger": "push"}], True, False),
        "run id prefix": ([{"runInvocationURI": run.replace("42", "421"), "buildTrigger": "push"}], True, False),
        "dispatch": ([{"runInvocationURI": run, "buildTrigger": "workflow_dispatch"}], True, False),
        "rebuild dispatch": ([{"runInvocationURI": run, "buildTrigger": "workflow_dispatch"}], False, True),
        "none": ([], False, False),
    }
    for name, (c, staged, want) in certs.items():
        if attested(c, "42", staged) != want:
            bad.append(f"attested {name}")
    if not (pe_signed(fake_pe(True)) and pe_signed(fake_pe(True, False)) and not pe_signed(fake_pe(False))
            and not pe_signed(b"MZ") and not pe_signed(b"\x7fELF" + bytes(100))):
        bad.append("pe_signed")
    with tempfile.TemporaryDirectory() as d:
        signed, unsigned = fake_pe(True), fake_pe(False)
        for name, (inst, zipped, mcpb, want) in {
            "all signed": (signed, signed, signed, 0),
            "installer unsigned": (unsigned, signed, signed, 1),
            "zip exe unsigned": (signed, unsigned, signed, 1),
            "mcpb exe unsigned": (signed, signed, unsigned, 1),
            "all unsigned": (unsigned, unsigned, unsigned, 3),
            "installer test-signed": (fake_pe(True, cert=b"CN=SculptForge Test"), signed, signed, 1),
            "mcpb exe test-signed": (signed, signed, fake_pe(True, cert=b"x CN=SculptForge Test x"), 1),
            "zip exe OSS test-signed": (signed, fake_pe(True, cert=b"CN=Test certificate for 'SculptForge [OSS]'"), signed, 1),
        }.items():
            dd = Path(d) / name.replace(" ", "_")
            dd.mkdir()
            (dd / "SculptForge-1-windows-x86_64.exe").write_bytes(inst)
            (dd / "SculptForge-1-linux-x86_64.deb").write_bytes(b"deb")
            for ext, data in (("zip", zipped), ("mcpb", mcpb)):
                with zipfile.ZipFile(dd / f"SculptForge-1-windows-x86_64.{ext}", "w") as z:
                    z.writestr("x/bin/sculptforge.exe", data)
                    z.writestr("x/readme.txt", "text")
            if len(check_signed(dd)) != want:
                bad.append(f"check_signed {name}: {check_signed(dd)}")
            if len(check_signed(dd, require=False)) != (1 if "test-signed" in name else 0): # unsigned ships; test-signed never
                bad.append(f"check_signed lax {name}: {check_signed(dd, require=False)}")
        dd = Path(d) / "noexe"
        dd.mkdir()
        with zipfile.ZipFile(dd / "SculptForge-1-windows-x86_64.zip", "w") as z:
            z.writestr("readme.txt", "text")
        if not check_signed(dd):
            bad.append("check_signed: a windows zip without an exe passed")
    for b in bad:
        print("self-test FAIL", b)
    print("self-test", "failed" if bad else "ok")
    return 1 if bad else 0


def main():
    if "--self-test" in sys.argv:
        return self_test()
    ap = argparse.ArgumentParser()
    ap.add_argument("dist")
    ap.add_argument("sums")
    ap.add_argument("--run", required=True)
    ap.add_argument("--sha", required=True)
    ap.add_argument("--repo", default="islandmed/SculptForge")
    ap.add_argument("--staged", action="store_true")
    ap.add_argument("--ref", default="refs/heads/staging", choices=["refs/heads/staging", "refs/heads/main"])
    ap.add_argument("--sums-only", action="store_true")
    ap.add_argument("--require-signed", action="store_true")
    ap.add_argument("--replace-dmg", metavar="SIGNED.dmg")
    a = ap.parse_args()
    sums = read_sums(Path(a.sums).read_text(encoding="utf-8"))
    if a.replace_dmg:  # job publish, after mac-sign and mac-notarize signed and notarized the .dmg (this Release run's attestation)
        errs = replace_dmg(a.dist, sums, a.replace_dmg,
                           lambda p: check_attestation(p, a.repo, a.run, a.sha, False, workflow="release.yml"))
        for e in errs:
            print(f"::error::{e}")
        print(f"REFUSED: {len(errs)} problem(s); nothing is published" if errs else
              f"{Path(a.replace_dmg).name}: the signed and notarized .dmg replaces the packaged one (attested by release.yml, run {a.run}); nothing else changed")
        return 1 if errs else 0
    errs = ["no recorded checksums"] if not sums else check_sums(a.dist, sums)
    if not errs and not a.sums_only:
        errs = [e for p in sorted(Path(a.dist).iterdir()) if (e := check_attestation(p, a.repo, a.run, a.sha, a.staged, a.ref))]
    if not errs:
        errs = check_signed(a.dist, a.require_signed)
    for e in errs:
        print(f"::error::{e}")
    if errs:
        print(f"REFUSED: {len(errs)} problem(s); nothing is published")
        return 1
    print(f"{len(sums)} files: SHA-256 as recorded by run {a.run}" + ("" if a.sums_only else ", each attested by packages.yml for " + a.sha[:12]))
    return 0


if __name__ == "__main__":
    sys.exit(main())
