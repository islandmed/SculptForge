#!/usr/bin/env python3
# SculptForge - open source digital sculpting
# SPDX-License-Identifier: GPL-3.0-or-later
"""The release's AUR PKGBUILD edit (scripts/release.sh, step aur).

  aur_pkgbuild.py pin FETCH_CMAKE                       prints "VERSION SHA256" of the Dear ImGui archive the build pins
  aur_pkgbuild.py sync PKGBUILD VERSION SHA256 FETCH_CMAKE
                                                        pkgver, pkgrel=1, the source checksum, and _imgui + its checksum
  aur_pkgbuild.py --self-test

The PKGBUILD builds the release tag with the Dear ImGui archive that tag pins (cmake/Fetch.cmake), so both move together.
Any line this cannot find or rewrite is an error (exit 1, the file untouched): a PKGBUILD that silently kept the old
ImGui would ship an AUR package that cannot build.
"""
import re
import sys
import tempfile
from pathlib import Path

PIN = re.compile(r"SF_PIN_imgui\s+\S+/tags/v([0-9][0-9.]*)\.tar\.gz\s+([0-9a-f]{64})")


def imgui_pin(fetch_cmake: str) -> tuple[str, str]:
    m = PIN.search(Path(fetch_cmake).read_text(encoding="utf-8"))
    if not m:
        raise SystemExit(f"{fetch_cmake}: no 'set(SF_PIN_imgui <url>/tags/vX.Y.Z.tar.gz <sha256>)' pin (did its format change? "
                         "then fix tools/release/aur_pkgbuild.py)")
    return m.group(1), m.group(2)


def sync(pkgbuild: str, version: str, source_sha: str, fetch_cmake: str) -> None:
    iver, isha = imgui_pin(fetch_cmake)
    p = Path(pkgbuild)
    t = p.read_text(encoding="utf-8")
    for pat, rep in ((r"^pkgver=.*$", f"pkgver={version}"), (r"^pkgrel=.*$", "pkgrel=1"), (r"^_imgui=.*$", f"_imgui={iver}"),
                     (r"^(sha256sums=\(')[0-9a-f]{64}'", rf"\g<1>{source_sha}'"),
                     (r"(^sha256sums=\('[0-9a-f]{64}'\s*)'[0-9a-f]{64}'", rf"\g<1>'{isha}'")):
        t, n = re.subn(pat, rep, t, count=1, flags=re.M)
        if n != 1:
            raise SystemExit(f"{pkgbuild}: no line matching {pat.split('(')[0] or pat} to rewrite")
    p.write_text(t, encoding="utf-8")


def self_test() -> int:
    pk = ("pkgver=0.14.8\npkgrel=2\n_imgui=1.91.9\n_glm=1.0.1\nsource=(a b c)\n"
          f"sha256sums=('{'1' * 64}'\n            '{'2' * 64}'\n            '{'3' * 64}')\n")
    fc = f"set(SF_PIN_imgui https://github.com/ocornut/imgui/archive/refs/tags/v1.93.1.tar.gz\n    {'a' * 64})\n"
    with tempfile.TemporaryDirectory() as d:
        (Path(d) / "PKGBUILD").write_text(pk)
        (Path(d) / "Fetch.cmake").write_text(fc)
        sync(str(Path(d) / "PKGBUILD"), "0.15.1", "b" * 64, str(Path(d) / "Fetch.cmake"))
        out = (Path(d) / "PKGBUILD").read_text()
        want = (f"pkgver=0.15.1\npkgrel=1\n_imgui=1.93.1\n_glm=1.0.1\nsource=(a b c)\n"
                f"sha256sums=('{'b' * 64}'\n            '{'a' * 64}'\n            '{'3' * 64}')\n")
        assert out == want, out
        assert imgui_pin(str(Path(d) / "Fetch.cmake")) == ("1.93.1", "a" * 64)
        (Path(d) / "Fetch.cmake").write_text("set(SF_PIN_imgui other)\n")  # a pin in a new format: loud, file untouched
        try:
            sync(str(Path(d) / "PKGBUILD"), "0.15.2", "c" * 64, str(Path(d) / "Fetch.cmake"))
            raise AssertionError("a missing pin must fail")
        except SystemExit as e:
            assert "Fetch.cmake" in str(e), e
        assert (Path(d) / "PKGBUILD").read_text() == want
        (Path(d) / "PKGBUILD").write_text(pk.replace("_imgui=1.91.9\n", ""))  # a PKGBUILD without _imgui: loud as well
        (Path(d) / "Fetch.cmake").write_text(fc)
        try:
            sync(str(Path(d) / "PKGBUILD"), "0.15.2", "c" * 64, str(Path(d) / "Fetch.cmake"))
            raise AssertionError("a PKGBUILD without _imgui must fail")
        except SystemExit as e:
            assert "_imgui" in str(e), e
    print("aur_pkgbuild.py self-test OK")
    return 0


if __name__ == "__main__":
    a = sys.argv[1:]
    if a == ["--self-test"]:
        sys.exit(self_test())
    if len(a) == 2 and a[0] == "pin":
        print(*imgui_pin(a[1]))
    elif len(a) == 5 and a[0] == "sync":
        sync(*a[1:])
    else:
        sys.exit(__doc__)
