#!/usr/bin/env python3
# SculptForge - open source digital sculpting
# SPDX-License-Identifier: GPL-3.0-or-later
"""The website's download links name the versioned file, so what people save says which version it is
(SculptForge-0.14.7-darwin-universal.dmg, not SculptForge-macos.dmg). Every release also carries a version-less copy of
each file for fixed links (install scripts, the guide, README: releases/latest/download/...); the site is deployed
after its release exists (pages.yml), so its links can name the exact asset.

  site_download_names.py ROOT --app TAG:ASSETS [--blender TAG:ASSETS] [--maya TAG:ASSETS]
        rewrites releases/latest/download/NAME in ROOT's .html files to releases/download/TAG/VERSIONED, where ASSETS is
        a file with the release's asset names (gh release view TAG --json assets -q '.assets[].name'). The add-on links
        use their own lane's release when there is one, else the app's. A link whose versioned file the release does
        not have stays as it is (it still works).
  site_download_names.py --twin-notes DIR
        prints, for every version-less file in DIR whose versioned original is there too, the release-body line saying they
        are the same file (release.yml and integrations.yml append it to the release notes; same list as the links)
  site_download_names.py --self-test    each rule finds its asset in tests/data/beta_release_assets.txt
"""
from __future__ import annotations

import argparse
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
V = r"[0-9][0-9.]*"
# version-less name -> pattern of the versioned asset it is a copy of (release.yml, "Version-less copies")
RULES = {
    "SculptForge-windows-x86_64-setup.exe": rf"SculptForge-{V}-windows-x86_64\.exe",
    "SculptForge-windows-x86_64-portable.zip": rf"SculptForge-{V}-windows-x86_64\.zip",
    "SculptForge-macos.dmg": rf"SculptForge-{V}-darwin-universal\.dmg",
    "SculptForge-linux-x86_64.AppImage": rf"SculptForge-{V}-x86_64\.AppImage",
    "SculptForge-linux-arm64.AppImage": rf"SculptForge-{V}-aarch64\.AppImage",
    "SculptForge-linux-x86_64.flatpak": rf"SculptForge-{V}-x86_64\.flatpak",
    "SculptForge-linux-arm64.flatpak": rf"SculptForge-{V}-aarch64\.flatpak",
    "sculptforge_amd64.deb": rf"sculptforge_{V}_amd64\.deb",
    "sculptforge_arm64.deb": rf"sculptforge_{V}_arm64\.deb",
    "sculptforge.x86_64.rpm": rf"sculptforge-{V}-1\.x86_64\.rpm",
    "sculptforge.aarch64.rpm": rf"sculptforge-{V}-1\.aarch64\.rpm",
    "SculptForge-windows-x86_64.mcpb": rf"SculptForge-{V}-windows-x86_64\.mcpb",
    "SculptForge-macos.mcpb": rf"SculptForge-{V}-darwin-universal\.mcpb",
    "SculptForge-linux-x86_64.mcpb": rf"SculptForge-{V}-linux-x86_64\.mcpb",
    "SculptForge-linux-arm64.mcpb": rf"SculptForge-{V}-linux-arm64\.mcpb",
    "sculptforge_bridge.zip": rf"sculptforge_bridge-{V}\.zip",
    "sculptforge_maya.zip": rf"sculptforge_maya-{V}\.zip",
}
LANE_OF = {"sculptforge_bridge.zip": "blender", "sculptforge_maya.zip": "maya"}
LINK = re.compile(r"releases/latest/download/(" + "|".join(re.escape(n) for n in RULES) + r")(?![\w.-])")


def resolve(name: str, assets: list[str]) -> str | None:
    hit = [a for a in assets if re.fullmatch(RULES[name], a)]
    return hit[0] if len(hit) == 1 else None


def twin_notes(assets: list[str]) -> list[str]:
    """One body line per fixed-name copy that the release carries next to its versioned original (#265: which one is latest?)."""
    lines = []
    for name in RULES:
        orig = resolve(name, assets)
        if orig and name in assets:
            lines.append(f"- `{name}` is the same file as `{orig}` (fixed name for the latest/download link)")
    return lines


def rewrite(text: str, releases: dict[str, tuple[str, list[str]]]) -> str:
    def sub(m):
        name = m.group(1)
        tag, assets = releases.get(LANE_OF.get(name)) or releases["app"]
        v = resolve(name, assets)
        return f"releases/download/{tag}/{v}" if v else m.group(0)

    return LINK.sub(sub, text)


def load(spec: str) -> tuple[str, list[str]]:
    tag, _, f = spec.partition(":")
    return tag, Path(f).read_text().split()


def self_test():
    assets = (ROOT / "tests/data/beta_release_assets.txt").read_text().split()
    for name in RULES:
        assert resolve(name, assets), f"{name}: no versioned asset in tests/data/beta_release_assets.txt"
    assert resolve("SculptForge-linux-x86_64.AppImage", assets) == "SculptForge-9.9.9-x86_64.AppImage"  # not .zsync
    assert resolve("sculptforge_bridge.zip", assets) == "sculptforge_bridge-9.9.9.zip"  # not -legacy
    rel = {"app": ("v9.9.9", assets), "maya": ("maya-v1.2.0", ["sculptforge_maya-1.2.0.zip", "sculptforge_maya.zip"])}
    notes = twin_notes(assets + list(RULES))  # the fixture is a beta's (no copies): add each fixed name
    assert twin_notes(assets) == []  # a beta carries no copies: no lines
    assert len(notes) == len(RULES), notes  # every rule yields its line
    assert "- `SculptForge-macos.dmg` is the same file as `SculptForge-9.9.9-darwin-universal.dmg` (fixed name for the latest/download link)" in notes
    assert twin_notes(["sculptforge_maya-1.2.0.zip", "sculptforge_maya.zip"]) == [
        "- `sculptforge_maya.zip` is the same file as `sculptforge_maya-1.2.0.zip` (fixed name for the latest/download link)"]
    assert twin_notes(["sculptforge_maya-1.2.0.zip"]) == []  # a beta carries no copy: no line
    # the list is the workflows' copies, and both release bodies carry the lines
    rel_yml = (ROOT / ".github/workflows/release.yml").read_text()
    copied = {l.split()[-1].removeprefix("dist/") for l in rel_yml.splitlines() if l.lstrip().startswith("cp ")}
    for name in RULES:
        assert name in copied, f"{name}: release.yml makes no such copy (or the list names one it does not)"
    assert "site_download_names.py --twin-notes dist" in rel_yml, "release.yml: the release notes lack the twin lines"
    assert "site_download_names.py --twin-notes dist" in (ROOT / ".github/workflows/integrations.yml").read_text()
    page = ('<a href="https://github.com/o/r/releases/latest/download/SculptForge-macos.dmg">dmg</a>'
            '<a href="https://github.com/o/r/releases/latest/download/sculptforge_maya.zip">m</a>'
            '<a href="https://github.com/o/r/releases/latest/download/sculptforge_bridge.zip">b</a>'
            '<a href="https://github.com/o/r/releases/latest/download/SculptForge-macos.dmg.sig">x</a>')
    out = rewrite(page, rel)
    assert "releases/download/v9.9.9/SculptForge-9.9.9-darwin-universal.dmg\"" in out, out
    assert "releases/download/maya-v1.2.0/sculptforge_maya-1.2.0.zip" in out, out
    assert "releases/download/v9.9.9/sculptforge_bridge-9.9.9.zip" in out, out  # no blender lane: the app's release
    assert "latest/download/SculptForge-macos.dmg.sig" in out, out  # a longer name is not ours
    assert rewrite(page, {"app": ("v1", [])}) == page  # nothing to name: unchanged
    print("site_download_names self-test: OK")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("root", nargs="?")
    ap.add_argument("--app")
    ap.add_argument("--blender")
    ap.add_argument("--maya")
    ap.add_argument("--twin-notes", metavar="DIR")
    ap.add_argument("--self-test", action="store_true")
    a = ap.parse_args()
    if a.self_test:
        self_test()
        return 0
    if a.twin_notes:
        lines = twin_notes([f.name for f in Path(a.twin_notes).iterdir()])
        if lines:
            print("\n### Same files under a fixed name\n\n" + "\n".join(lines))
        return 0
    if not (a.root and a.app):
        ap.error("ROOT and --app are required")
    releases = {"app": load(a.app)}
    if a.blender:
        releases["blender"] = load(a.blender)
    if a.maya:
        releases["maya"] = load(a.maya)
    n = 0
    for p in sorted(Path(a.root).rglob("*.html")):
        t = p.read_text(encoding="utf-8")
        o = rewrite(t, releases)
        if o != t:
            p.write_text(o, encoding="utf-8")
            n += 1
    print(f"site_download_names: {n} page(s) now name the versioned files")
    return 0


if __name__ == "__main__":
    sys.exit(main())
