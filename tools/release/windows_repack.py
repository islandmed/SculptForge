#!/usr/bin/env python3
# SculptForge - open source digital sculpting
# SPDX-License-Identifier: GPL-3.0-or-later
"""Windows packages from signed exes, without building again (docs/releasing.md "Windows code signing").

packages.yml's Windows job builds and tests the packages unsigned and keeps what a later job needs to make them again:

    windows_repack.py collect --build build --out signing-pack
        signing-pack/binaries/   our exes and DLLs (build/Release; not the Python runtime's python3*.dll): what SignPath signs
        signing-pack/nsis/       CPack's NSIS directory (project.nsi and the staged install tree, not the installer itself)
        signing-pack/ORIGIN.txt  where that directory was, because project.nsi names files by absolute path

The windows-sign workflow (a separate run, after the release is out) gets those files signed, then

    windows_repack.py repack --pack signing-pack --signed DIR --zip SculptForge-X-windows-x86_64.zip --out OUT
        the signed files replace the unsigned ones in the staged tree and in the portable .zip, the installer is compiled
        again by makensis (the step CPack's NSIS generator runs) and left in OUT beside the .zip, same file names.
        The installer itself goes to SignPath afterwards; the .mcpb is built by build_mcpb.py from the signed CLI.

    windows_repack.py self-test
"""
import argparse
import re
import shutil
import subprocess
import sys
import tempfile
import zipfile
from pathlib import Path

NSIS_REL = Path("_CPack_Packages") / "win64" / "NSIS"


def our_binaries(release_dir):
    """The files SignPath signs: our exes and DLLs, never the Python runtime's (python3*.dll: not ours to sign)."""
    keep = [release_dir / "sculptforge.exe", release_dir / "sculptforge-cli.exe"]
    keep += sorted(p for p in release_dir.glob("*.dll") if not p.name.lower().startswith("python3"))
    missing = [p.name for p in keep[:2] if not p.is_file()]
    if missing:
        sys.exit(f"windows_repack: {release_dir} has no {', '.join(missing)}")
    return keep


def collect(build, out):
    nsis = build / NSIS_REL
    if not (nsis / "project.nsi").is_file():
        sys.exit(f"windows_repack: no project.nsi in {nsis} (did cpack -G NSIS run?)")
    if out.exists():
        shutil.rmtree(out)
    (out / "binaries").mkdir(parents=True)
    for p in our_binaries(build / "Release"):
        shutil.copy2(p, out / "binaries" / p.name)
    # (the installer cpack left at the top of this directory is the unsigned output; makensis makes it again)
    shutil.copytree(nsis, out / "nsis", ignore=lambda d, names: [n for n in names if Path(d) == nsis and n.lower().endswith(".exe")])
    (out / "ORIGIN.txt").write_text(str(nsis.resolve()) + "\n", encoding="utf-8")
    print(f"collected {len(list((out / 'binaries').iterdir()))} binaries and {nsis} into {out}")


def staged_tree(nsis):
    """The install tree CPack staged: the directory under nsis/ that holds bin/sculptforge.exe."""
    trees = [d for d in nsis.iterdir() if d.is_dir() and (d / "bin" / "sculptforge.exe").is_file()]
    if len(trees) != 1:
        sys.exit(f"windows_repack: expected one staged tree with bin/sculptforge.exe in {nsis}, found {len(trees)}")
    return trees[0]


def replace_files(tree, signed):
    """Every file of SIGNED replaces the same-named files under TREE; each must be found at least once."""
    n = 0
    for s in sorted(signed.iterdir()):
        hits = [p for p in tree.rglob("*") if p.is_file() and p.name.lower() == s.name.lower()]
        if not hits:
            sys.exit(f"windows_repack: {s.name} is not in the staged tree {tree}")
        for p in hits:
            shutil.copyfile(s, p)
            n += 1
    return n


def rewrite_nsi(nsi, origin, here):
    """project.nsi names its files by the absolute path they had at build time; point them at HERE."""
    text = nsi.read_text(encoding="utf-8-sig", errors="surrogateescape")
    old = str(origin).rstrip("\\/")
    new = str(here).rstrip("\\/")
    for variant in {old, old.replace("\\", "/"), old.replace("/", "\\")}:
        text = re.sub(re.escape(variant), lambda m: new, text, flags=re.I)
    # what must hold: no path in the script still points at the build machine's directory
    if old and old.lower() in text.lower() and old.lower() != new.lower():
        sys.exit(f"windows_repack: {nsi.name} still names {old}")
    nsi.write_text(text, encoding="utf-8", errors="surrogateescape")
    m = re.search(r'^\s*OutFile\s+"?([^"\r\n]+?)"?\s*$', text, re.M)
    if not m:
        sys.exit(f"windows_repack: no OutFile in {nsi}")
    return Path(m.group(1))


def replace_in_zip(src, signed, dst):
    """SRC copied to DST with every member whose file name is one of SIGNED's replaced by the signed file (order, names and
    the rest, portable.txt included, kept). Every signed file must replace at least one member."""
    by_name = {p.name.lower(): p for p in signed.iterdir() if p.is_file()}
    used = set()
    with zipfile.ZipFile(src) as zi, zipfile.ZipFile(dst, "w", zipfile.ZIP_DEFLATED) as zo:
        for info in zi.infolist():
            base = info.filename.rsplit("/", 1)[-1].lower()
            if not info.is_dir() and base in by_name:
                data = by_name[base].read_bytes()
                used.add(base)
            else:
                data = zi.read(info)
            ni = zipfile.ZipInfo(info.filename, info.date_time)
            ni.compress_type = info.compress_type if info.compress_type else zipfile.ZIP_DEFLATED
            ni.external_attr = info.external_attr
            zo.writestr(ni, data)
    if used != set(by_name):
        dst.unlink(missing_ok=True)
        sys.exit(f"windows_repack: not in {Path(src).name}: {sorted(set(by_name) - used)}")
    return len(used)


def repack(pack, signed, unsigned_zip, out, makensis):
    work = Path(tempfile.mkdtemp(prefix="sf-repack-", dir=out.parent if out.parent.exists() else None))
    try:
        nsis = work / "NSIS"
        shutil.copytree(pack / "nsis", nsis)
        tree = staged_tree(nsis)
        n = replace_files(tree, signed)
        origin = Path((pack / "ORIGIN.txt").read_text(encoding="utf-8").strip())
        outfile = rewrite_nsi(nsis / "project.nsi", origin, nsis.resolve())
        r = subprocess.run([makensis, "project.nsi"], cwd=nsis, text=True, errors="replace",
                           stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        print("\n".join(r.stdout.splitlines()[-25:]))
        if r.returncode != 0:
            sys.exit(f"windows_repack: makensis exited {r.returncode}")
        built = outfile if outfile.is_absolute() else nsis / outfile
        if not built.is_file():
            sys.exit(f"windows_repack: makensis left no {built}")
        out.mkdir(parents=True, exist_ok=True)
        installer = out / Path(unsigned_zip).name.replace(".zip", ".exe")
        shutil.copyfile(built, installer)
        z = out / Path(unsigned_zip).name
        m = replace_in_zip(Path(unsigned_zip), signed, z)
        print(f"repacked: {n} files in the install tree, {m} in {z.name}, installer {installer.name} ({installer.stat().st_size} bytes)")
    finally:
        shutil.rmtree(work, ignore_errors=True)


def self_test():
    with tempfile.TemporaryDirectory() as t:
        t = Path(t)
        build = t / "build"
        rel = build / "Release"
        rel.mkdir(parents=True)
        for n in ("sculptforge.exe", "sculptforge-cli.exe", "sculptforge_pyhost.dll", "python313.dll", "python3.dll"):
            (rel / n).write_bytes(b"unsigned " + n.encode())
        nsis = build / NSIS_REL
        tree = nsis / "SculptForge-1.2.3-windows-x86_64"
        (tree / "bin").mkdir(parents=True)
        for n in ("sculptforge.exe", "sculptforge-cli.exe", "sculptforge_pyhost.dll", "python313.dll"):
            (tree / "bin" / n).write_bytes(b"unsigned " + n.encode())
        (nsis / "project.nsi").write_text(
            f'OutFile "{nsis}/SculptForge-1.2.3-windows-x86_64.exe"\n'
            f'File /r "{tree}/*.*"\n', encoding="utf-8")
        (nsis / "SculptForge-1.2.3-windows-x86_64.exe").write_bytes(b"old installer")
        pack = t / "pack"
        collect(build, pack)
        assert sorted(p.name for p in (pack / "binaries").iterdir()) == ["sculptforge-cli.exe", "sculptforge.exe", "sculptforge_pyhost.dll"]
        assert not list((pack / "nsis").glob("*.exe")), "the old installer travelled"
        z = t / "SculptForge-1.2.3-windows-x86_64.zip"
        with zipfile.ZipFile(z, "w") as zf:
            for n in ("sculptforge.exe", "sculptforge-cli.exe", "sculptforge_pyhost.dll", "python313.dll", "portable.txt"):
                zf.writestr(f"SculptForge-1.2.3-windows-x86_64/bin/{n}", b"unsigned " + n.encode())
        signed = t / "signed"
        signed.mkdir()
        for p in (pack / "binaries").iterdir():
            (signed / p.name).write_bytes(b"SIGNED " + p.name.encode())
        # the pack moves to another directory (another runner): only ORIGIN.txt remembers the old one
        moved = t / "elsewhere" / "pack"
        shutil.copytree(pack, moved)
        fake = t / "makensis"
        fake.write_text("#!/bin/sh\n"
                        "f=$(sed -n 's/^OutFile \"\\(.*\\)\"$/\\1/p' project.nsi | tr '\\\\' '/')\n"
                        "case \"$f\" in \"$PWD\"/*) ;; *) echo \"OutFile outside the work dir: $f\" >&2; exit 3 ;; esac\n"
                        "grep -q \"$PWD\" project.nsi || exit 4\n"
                        "cat bin/x 2>/dev/null; cat SculptForge-*/bin/sculptforge.exe > \"$f\"\n")
        fake.chmod(0o755)
        out = t / "out"
        repack(moved, signed, z, out, str(fake))
        assert (out / "SculptForge-1.2.3-windows-x86_64.exe").read_bytes() == b"SIGNED sculptforge.exe"
        with zipfile.ZipFile(out / z.name) as zf:
            got = {i.filename.rsplit("/", 1)[-1]: zf.read(i) for i in zf.infolist()}
        assert got["sculptforge.exe"] == b"SIGNED sculptforge.exe" and got["sculptforge-cli.exe"] == b"SIGNED sculptforge-cli.exe"
        assert got["python313.dll"] == b"unsigned python313.dll" and got["portable.txt"] == b"unsigned portable.txt", got
        assert [i.filename for i in zipfile.ZipFile(z).infolist()] == [i.filename for i in zipfile.ZipFile(out / z.name).infolist()]
        # a signed file the install tree doesn't have is an error, not a silent skip
        (signed / "stray.dll").write_bytes(b"x")
        try:
            repack(moved, signed, z, t / "out2", str(fake))
        except SystemExit as e:
            assert "stray.dll" in str(e), e
        else:
            raise AssertionError("a stray signed file was accepted")
    print("windows_repack self-test: OK")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest="cmd", required=True)
    c = sub.add_parser("collect")
    c.add_argument("--build", required=True, type=Path)
    c.add_argument("--out", required=True, type=Path)
    r = sub.add_parser("repack")
    r.add_argument("--pack", required=True, type=Path)
    r.add_argument("--signed", required=True, type=Path)
    r.add_argument("--zip", required=True, type=Path)
    r.add_argument("--out", required=True, type=Path)
    r.add_argument("--makensis", default="makensis")
    sub.add_parser("self-test")
    a = ap.parse_args()
    if a.cmd == "self-test":
        self_test()
    elif a.cmd == "collect":
        collect(a.build, a.out)
    else:
        repack(a.pack, a.signed, a.zip, a.out, a.makensis)
    return 0


if __name__ == "__main__":
    sys.exit(main())
