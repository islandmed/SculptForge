#!/usr/bin/env python3
# SculptForge - open source digital sculpting
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Builds the bundled material sets (Render > Materials > Material sets) from CC0 1.0 texture sets by Poly Haven and
# ambientCG. A DEV-ONLY tool, run by hand when a set is added or changed: CMake, CI and the app never run it, and the app
# never downloads anything for this. Only the PNGs and set.sfmaterial files committed in assets/materials/sets are built
# into the program (embed_files, CMakeLists.txt).
#
# Every download is a pinned URL checked against the SHA-256 recorded for it in assets/materials/sets/SOURCES.md
# ("Pinned downloads"); a file whose hash differs is deleted and the run stops. Sources, authors and licence per set are
# in SOURCES.md and THIRD_PARTY_NOTICES.md ("Bundled material sets").
#
# Usage: build_bundled_sets.py --fetch <download dir>                (the pinned files, about 150 MB, hashes checked)
#        build_bundled_sets.py <download dir> <repo>/assets/materials/sets   (hashes checked again, then built)
#        build_bundled_sets.py --pin <download dir>                  (adding a set: downloads the files that have no pin
#                                                                     yet and prints their SOURCES.md rows; look at
#                                                                     every image before committing them)
#
# Each set becomes <out>/<id>/set.sfmaterial (a version 2 Material Recipe, core/MaterialSet.h) and
# <out>/<id>/{basecolor,normal_gl,roughness[,metallic]}.png at 512 x 512, 8 bit (grey maps as one channel at 64 levels,
# base colour as a 256-colour palette). Normal maps are resized as vectors and renormalised, OpenGL green (+Y up). AO and
# height maps are left out: the viewport draws its own ambient occlusion and the normal map carries the relief; that
# keeps all twelve sets under 10 MB in the binary. Deterministic: the same inputs give the same bytes.

import hashlib
import json
import os
import re
import subprocess
import sys
import zipfile

from PIL import Image

SIZE = 512
HERE = os.path.dirname(os.path.abspath(__file__))
SOURCES_MD = os.path.join(HERE, "..", "..", "assets", "materials", "sets", "SOURCES.md")

PH = "https://dl.polyhaven.org/file/ph-assets/Textures/png/1k/{a}/{a}_{m}_1k.png"
ACG = "https://ambientcg.com/get?file={a}_1K-PNG.zip"

# id, display name, source, source asset, maps {our channel: source map}, authors, source page.
# Poly Haven maps are the 1K PNG files' suffixes (diff, nor_gl, rough...); ambientCG's are the 1K-PNG zip's suffixes.
SETS = [
    ("clay", "Clay", "polyhaven", "clay_plaster",
     {"basecolor": "diff", "normal_gl": "nor_gl", "roughness": "rough"},
     "Amal Kumar", "https://polyhaven.com/a/clay_plaster"),
    ("bronze", "Bronze", "ambientcg", "Metal013",
     {"basecolor": "Color", "normal_gl": "NormalGL", "roughness": "Roughness", "metallic": "Metalness"},
     "ambientCG", "https://ambientcg.com/view?id=Metal013"),
    ("worn_stone", "Worn stone", "polyhaven", "rock_boulder_dry",
     {"basecolor": "diff", "normal_gl": "nor_gl", "roughness": "rough"},
     "Dimitrios Savva, Rico Cilliers", "https://polyhaven.com/a/rock_boulder_dry"),
    ("marble", "Marble", "ambientcg", "Marble012",
     {"basecolor": "Color", "normal_gl": "NormalGL", "roughness": "Roughness"},
     "ambientCG", "https://ambientcg.com/view?id=Marble012"),
    ("wood", "Wood", "polyhaven", "oak_veneer_01",
     {"basecolor": "diff", "normal_gl": "nor_gl", "roughness": "rough"},
     "Jenelle van Heerden", "https://polyhaven.com/a/oak_veneer_01"),
    ("leather", "Leather", "polyhaven", "brown_leather",
     {"basecolor": "albedo", "normal_gl": "nor_gl", "roughness": "rough"},
     "Rob Tuytel", "https://polyhaven.com/a/brown_leather"),
    ("rusty_metal", "Rusty metal", "polyhaven", "rusty_metal_03",
     {"basecolor": "diff", "normal_gl": "nor_gl", "roughness": "rough"},
     "Amal Kumar", "https://polyhaven.com/a/rusty_metal_03"),
    ("linen", "Linen", "polyhaven", "rough_linen",
     {"basecolor": "diff", "normal_gl": "nor_gl", "roughness": "rough"},
     "colormass, Rico Cilliers", "https://polyhaven.com/a/rough_linen"),
    ("gold", "Gold", "ambientcg", "Metal048C",
     {"basecolor": "Color", "normal_gl": "NormalGL", "roughness": "Roughness", "metallic": "Metalness"},
     "ambientCG", "https://ambientcg.com/view?id=Metal048C"),
    ("granite", "Granite", "ambientcg", "Granite002A",
     {"basecolor": "Color", "normal_gl": "NormalGL", "roughness": "Roughness"},
     "ambientCG", "https://ambientcg.com/view?id=Granite002A"),
    ("terracotta", "Glazed terracotta", "ambientcg", "GlazedTerracotta001",
     {"basecolor": "Color", "normal_gl": "NormalGL", "roughness": "Roughness"},
     "ambientCG", "https://ambientcg.com/view?id=GlazedTerracotta001"),
    ("bark", "Bark", "polyhaven", "bark_brown_02",
     {"basecolor": "diff", "normal_gl": "nor_gl", "roughness": "rough"},
     "Rob Tuytel", "https://polyhaven.com/a/bark_brown_02"),
]

# One line for the Library tooltip, and the default pattern size: scene units one repeat spans on a Part whose
# bounding box diagonal is 4 units (the default sphere is 3.46); the panel scales it by the Part's own size when a set
# is applied (core/MaterialSetPreview.h kReferencePartSize, patternSizeFor). Chosen by eye on a head and a sphere.
LOOK = {
    "clay": ("Smooth modelling clay with fine tool marks.", 1.0),
    "bronze": ("Cast bronze with a dark, worn patina.", 1.0),
    "worn_stone": ("Weathered pale stone, pitted and cracked.", 0.6),
    "marble": ("Polished white marble with grey veins.", 0.8),
    "wood": ("Oak with a clear, straight grain.", 1.0),
    "leather": ("Brown leather with a pebbled grain.", 0.5),
    "rusty_metal": ("Steel under heavy orange rust.", 1.0),
    "linen": ("Rough woven linen in natural flax.", 0.6),
    "gold": ("Hammered gold with a soft satin shine.", 1.0),
    "granite": ("Speckled grey granite, polished.", 0.8),
    "terracotta": ("Orange terracotta under a glossy glaze.", 1.0),
    "bark": ("Deeply furrowed brown tree bark.", 0.8),
}
# Base colours tuned from the source: the linen photo is dyed pale blue (it read as denim on a sculpt); its luminance is
# kept and tinted natural flax. (r, g, b) in 0..1, multiplied with the image's luminance scaled to a mean of 1.
TINT = {"linen": (0.80, 0.72, 0.58)}
# Normal maps strengthened: the slope of each texel times this (then renormalised). The linen photo's weave is only a
# texel or two deep at 512 px and vanished on a sculpt (artist-qa 11-28).
NORMAL_GAIN = {"linen": 2.5}
# Our channel file -> the recipe's image key (core/MaterialSet.h).
IMAGE_KEYS = {"basecolor": "base_color", "normal_gl": "normal", "roughness": "roughness", "metallic": "metallic"}


def downloads():
    """(local file name, pinned URL) for every file the sets need."""
    out = []
    for _, _, source, asset, maps, _, _ in SETS:
        if source == "polyhaven":
            out += [(f"{asset}__{m}.png", PH.format(a=asset, m=m)) for m in maps.values()]
        else:
            out.append((f"{asset}.zip", ACG.format(a=asset)))
    return out


def pinned():
    """{local file name: (URL, SHA-256)} from SOURCES.md's "Pinned downloads" table."""
    pins = {}
    with open(SOURCES_MD, encoding="utf-8") as f:
        for line in f:
            m = re.match(r"\|\s*`([^`]+)`\s*\|\s*(\S+)\s*\|\s*`([0-9a-f]{64})`\s*\|", line)
            if m:
                pins[m.group(1)] = (m.group(2), m.group(3))
    return pins


def sha256(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for chunk in iter(lambda: f.read(1 << 20), b""):
            h.update(chunk)
    return h.hexdigest()


def curl(url, out):
    subprocess.run(["curl", "-sSfL", "--proto", "=https", "-m", "300", "-o", out, url], check=True)


def verify(dl, pins):
    for name, url in downloads():
        if name not in pins or pins[name][0] != url:
            sys.exit(f"{name}: no pin for {url} in SOURCES.md (add it with --pin, after looking at the images)")
        path = os.path.join(dl, name)
        if not os.path.isfile(path):
            sys.exit(f"{name}: not downloaded (--fetch {dl})")
        got = sha256(path)
        if got != pins[name][1]:
            os.remove(path)
            sys.exit(f"{name}: SHA-256 {got} is not the pinned {pins[name][1]}: deleted, stopping")


def fetch(dl, pins):
    os.makedirs(dl, exist_ok=True)
    for name, url in downloads():
        if name not in pins or pins[name][0] != url:
            sys.exit(f"{name}: no pin in SOURCES.md for {url}")
        path = os.path.join(dl, name)
        if not (os.path.isfile(path) and sha256(path) == pins[name][1]):
            curl(url, path)
    verify(dl, pins)


def pin(dl):
    os.makedirs(dl, exist_ok=True)
    pins = pinned()
    for name, url in downloads():
        if name in pins:
            continue
        path = os.path.join(dl, name)
        curl(url, path)
        print(f"| `{name}` | {url} | `{sha256(path)}` |")


def source_png(dl, source, asset, m):
    if source == "polyhaven":
        return Image.open(os.path.join(dl, f"{asset}__{m}.png"))
    with zipfile.ZipFile(os.path.join(dl, f"{asset}.zip")) as zf:
        with zf.open(f"{asset}_1K-PNG_{m}.png") as f:
            img = Image.open(f)
            img.load()
            return img


def recipe(sid, name, maps, url):
    desc, tile = LOOK[sid]
    return json.dumps({
        "format": "sculptforge-material-recipe",
        "version": 2,
        "id": sid,
        "name": name,
        "description": desc,
        "source": url,
        "license": "CC0 1.0",
        "set": {
            "images": {IMAGE_KEYS[c]: c + ".png" for c in maps},
            "tile_scale": tile,
            "normal_green": "up",
        },
    }, indent=2) + "\n"


def grey(img):
    # 16-bit grey sources (I;16 or I) scale to 8 bit before resizing; colour sources keep their luminance.
    if img.mode.startswith("I"):
        img = img.convert("I").point(lambda v: v / 257.0)
    # 64 levels (centred in each step): noisy roughness/metal maps show no banding, and it leaves room under 10 MB.
    return img.convert("L").resize((SIZE, SIZE), Image.LANCZOS).point(lambda v: (v & 0xFC) | 2)


def tinted(img, rgb):
    """The image's luminance (mean scaled to 1) times `rgb`: the texture's light and dark kept, its colour replaced."""
    lum = img.convert("L")
    mean = sum(i * c for i, c in enumerate(lum.histogram())) / max(1, lum.width * lum.height) or 1.0
    bands = [lum.point(lambda v, k=k: max(0, min(255, round(v / mean * k * 255)))) for k in rgb]
    return Image.merge("RGB", bands)


def normal(img, gain=1.0):
    img = img.convert("RGB").resize((SIZE, SIZE), Image.LANCZOS)
    px = img.load()
    for y in range(SIZE):
        for x in range(SIZE):
            v = [c / 127.5 - 1.0 for c in px[x, y]]
            v[0] *= gain
            v[1] *= gain
            n = (v[0] * v[0] + v[1] * v[1] + v[2] * v[2]) ** 0.5 or 1.0
            px[x, y] = tuple(max(0, min(255, round((c / n + 1.0) * 127.5))) for c in v)
    return img


def build(dl, out):
    verify(dl, pinned())
    total = 0
    for sid, name, source, asset, maps, _, url in SETS:
        d = os.path.join(out, sid)
        os.makedirs(d, exist_ok=True)
        with open(os.path.join(d, "set.sfmaterial"), "w", newline="\n") as f:
            f.write(recipe(sid, name, maps, url))
        for chan, m in maps.items():
            img = source_png(dl, source, asset, m)
            if chan == "basecolor" and sid in TINT:
                img = tinted(img, TINT[sid])
            if chan == "basecolor":
                # A 256-colour palette with dithering: these are low-chroma photos, the difference is not visible
                # at 1:1 and it halves the size.
                img = img.convert("RGB").resize((SIZE, SIZE), Image.LANCZOS).quantize(
                    256, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.FLOYDSTEINBERG)
            elif chan == "normal_gl":
                img = normal(img, NORMAL_GAIN.get(sid, 1.0))
            else:
                img = grey(img)
            img.info.pop("icc_profile", None)  # some sources carry an RGB profile, wrong on a grey map
            path = os.path.join(d, chan + ".png")
            img.save(path, optimize=True)
            total += os.path.getsize(path)
    print(f"{len(SETS)} sets, {total / 1e6:.2f} MB")


if __name__ == "__main__":
    if len(sys.argv) == 3 and sys.argv[1] == "--fetch":
        fetch(sys.argv[2], pinned())
    elif len(sys.argv) == 3 and sys.argv[1] == "--pin":
        pin(sys.argv[2])
    elif len(sys.argv) == 3:
        build(sys.argv[1], sys.argv[2])
    else:
        sys.exit("usage: build_bundled_sets.py --fetch <dir> | --pin <dir> | <dir> <out>")
