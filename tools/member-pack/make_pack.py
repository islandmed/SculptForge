#!/usr/bin/env python3
# SculptForge - open source digital sculpting
# SPDX-License-Identifier: GPL-3.0-or-later
"""Builds the Monthly Member Pack (.sfpack) from code: the same bytes every run, standard library only.

    python3 tools/member-pack/make_pack.py OUTDIR            # pack 1 (the default)
    python3 tools/member-pack/make_pack.py OUTDIR --check    # build twice, fail unless both are byte-identical

Writes into OUTDIR: <id>.sfpack (the pack), <id>/ (the folder it was zipped from, in the layout `pack_create` takes),
tiles/<item>.png (one preview tile per item), contact-sheet.png and SHA256SUMS.txt.

Every item is ours: the brushes are recipes of the built-in brush engine, the alphas, Lit Spheres and the preview are
drawn here from seeded noise and simple shading, nothing is traced, scanned or AI-made and no third-party asset is
in it (so there is no consent text to carry). The license is CC-BY-4.0, credit line "SculptForge". The pack's channel is
"insider", which the Library shows as **Member pack** (display only, docs/pack-format.md).
"""

import hashlib
import json
import math
import os
import random
import struct
import sys
import zipfile
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))

PACK = {
    "id": "member-pack-1",
    "name": "Member Pack 1",
    "version": "1.0",
    "author": "SculptForge",
    "license": "CC-BY-4.0",
    "minAppVersion": "0.16.9",
    "channel": "insider",
    "description": ("Forge Essentials: four brushes, four alphas, two Lit Spheres and two Material Recipes, made "
                    "for SculptForge members. Credit: SculptForge. Free to use in your own work, commercial work "
                    "included (CC-BY-4.0)."),
}

# ----------------------------------------------------------------------------------------------------------------------
# Images (8-bit PNG, deterministic bytes)
# ----------------------------------------------------------------------------------------------------------------------


def _chunk(kind, data):
    return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data) & 0xFFFFFFFF)


def png_bytes(rows, channels):
    """rows: lists of 0..255 ints, channels interleaved."""
    h, w = len(rows), len(rows[0]) // channels
    color = {1: 0, 3: 2, 4: 6}[channels]
    raw = b"".join(b"\x00" + bytes(r) for r in rows)
    return (b"\x89PNG\r\n\x1a\n" + _chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, color, 0, 0, 0)) +
            _chunk(b"IDAT", zlib.compress(raw, 9)) + _chunk(b"IEND", b""))


def q8(v):
    return max(0, min(255, int(round(v * 255.0))))


def gray_png(grid):
    return png_bytes([[q8(v) for v in row] for row in grid], 1)


def rgb_png(grid):
    return png_bytes([[q8(c) for px in row for c in px] for row in grid], 3)


def smoothstep(a, b, x):
    t = max(0.0, min(1.0, (x - a) / (b - a)))
    return t * t * (3.0 - 2.0 * t)


# ----------------------------------------------------------------------------------------------------------------------
# Seeded noise (value noise on a wrapping lattice, so alphas tile)
# ----------------------------------------------------------------------------------------------------------------------


class Lattice:
    def __init__(self, seed, n):
        rng = random.Random(seed)
        self.n = n
        self.v = [[rng.random() for _ in range(n)] for _ in range(n)]

    def at(self, x, y):  # x, y in lattice units, wraps
        n = self.n
        x0, y0 = math.floor(x), math.floor(y)
        fx, fy = x - x0, y - y0
        fx, fy = fx * fx * (3 - 2 * fx), fy * fy * (3 - 2 * fy)
        x0, y0, x1, y1 = x0 % n, y0 % n, (x0 + 1) % n, (y0 + 1) % n
        a = self.v[y0][x0] + (self.v[y0][x1] - self.v[y0][x0]) * fx
        b = self.v[y1][x0] + (self.v[y1][x1] - self.v[y1][x0]) * fx
        return a + (b - a) * fy


def fbm(lat, x, y, octaves):
    total, amp, norm = 0.0, 1.0, 0.0
    for o in range(octaves):
        f = 2 ** o
        total += amp * lat[o].at(x * f, y * f)
        norm += amp
        amp *= 0.5
    return total / norm


def normalise(grid):
    lo = min(min(r) for r in grid)
    hi = max(max(r) for r in grid)
    span = (hi - lo) or 1.0
    return [[(v - lo) / span for v in r] for r in grid]


# ----------------------------------------------------------------------------------------------------------------------
# The four alphas (512 px, 8-bit gray; white raises, black leaves the surface alone)
# ----------------------------------------------------------------------------------------------------------------------

A = 512


def alpha_basalt():
    """Forge Basalt: columns of cells, each a slightly domed top with a dark joint between them (one seeded point per
    grid cell, the nearest and second-nearest of the 3 x 3 cells around a pixel; wraps, so it tiles)."""
    rng = random.Random(1101)
    n = 11
    local = [[(0.2 + 0.6 * rng.random(), 0.2 + 0.6 * rng.random()) for _ in range(n)] for _ in range(n)]
    grid = []
    for y in range(A):
        row = []
        v = y / A
        cj = int(v * n)
        for x in range(A):
            u = x / A
            ci = int(u * n)
            d1 = d2 = 9.0
            for b in range(cj - 1, cj + 2):  # unwrapped cell numbers: the point of cell b % n sits at b + its offset
                for a in range(ci - 1, ci + 2):
                    fx, fy = local[b % n][a % n]
                    d = (u - (a + fx) / n) ** 2 + (v - (b + fy) / n) ** 2
                    if d < d1:
                        d1, d2 = d, d1
                    elif d < d2:
                        d2 = d
            d1, d2 = math.sqrt(d1), math.sqrt(d2)
            row.append(smoothstep(0.0, 0.018, d2 - d1) * (0.65 + 0.35 * (1.0 - d1 * n * 0.9)))
        grid.append(row)
    return normalise(grid)


def alpha_scratches():
    """Forge Scratches: fine hairline scratches at a few shared angles, deep ones rare."""
    rng = random.Random(1102)
    img = [[0.0] * A for _ in range(A)]
    angles = [math.radians(a) for a in (12, 24, 78, 101)]
    for i in range(170):
        a = rng.choice(angles) + rng.uniform(-0.05, 0.05)
        cx, cy = rng.uniform(0, A), rng.uniform(0, A)
        length = rng.uniform(40, 260) * (1.7 if rng.random() < 0.08 else 1.0)
        depth = rng.uniform(0.25, 0.7) if rng.random() > 0.1 else 1.0
        dx, dy = math.cos(a), math.sin(a)
        steps = int(length)
        for s in range(steps):
            t = s / max(1, steps - 1)
            fade = math.sin(t * math.pi) ** 0.6
            x = cx + (s - steps / 2) * dx + math.sin(s * 0.07 + i) * 0.8
            y = cy + (s - steps / 2) * dy
            for off in (-1, 0, 1):
                px, py = int(round(x - dy * off)) % A, int(round(y + dx * off)) % A
                w = depth * fade * (1.0 if off == 0 else 0.45)
                if w > img[py][px]:
                    img[py][px] = w
    return img


def alpha_ripples():
    """Forge Ripples: three drops' rings crossing, the interference clipped to a round stamp."""
    srcs = [(0.36, 0.40, 1.0), (0.66, 0.58, 0.8), (0.50, 0.78, 0.6)]
    grid = []
    for y in range(A):
        row = []
        for x in range(A):
            u, v = (x + 0.5) / A, (y + 0.5) / A
            h = 0.0
            for sx, sy, w in srcs:
                r = math.hypot(u - sx, v - sy)
                h += w * math.cos(r * 70.0) * math.exp(-r * 3.2)
            rad = math.hypot(u - 0.5, v - 0.5) * 2.0
            row.append((0.5 + 0.5 * math.tanh(h * 0.9)) * (1.0 - smoothstep(0.82, 1.0, rad)))
        grid.append(row)
    return grid


def alpha_dunes():
    """Forge Dunes: long wind ridges, warped by a slow noise so no two crests run alike."""
    lat = [Lattice(1104 + o, 8 * 2 ** o) for o in range(3)]
    grid = []
    for y in range(A):
        row = []
        for x in range(A):
            u, v = x / A, y / A
            warp = (fbm(lat, u * 1.0, v * 1.0, 3) - 0.5) * 1.6
            s = (u * 0.55 + v * 0.83) * 13.0 + warp * 5.0
            ridge = 1.0 - abs(math.sin(s * math.pi)) ** 0.7  # sharp crest, round trough
            grain = fbm(lat, u * 4.0, v * 4.0, 3) * 0.12
            row.append(ridge * (0.85 + grain))
        grid.append(row)
    return normalise(grid)


ALPHAS = [
    ("Forge Basalt", alpha_basalt, "Columns of basalt: domed tops split by dark joints."),
    ("Forge Scratches", alpha_scratches, "Fine scratches at a few shared angles, a rare deep one."),
    ("Forge Ripples", alpha_ripples, "Rings from three drops crossing, in a round stamp."),
    ("Forge Dunes", alpha_dunes, "Long wind ridges, warped so no two crests run alike."),
]

# ----------------------------------------------------------------------------------------------------------------------
# The two Lit Spheres (256 px RGB; the image is the sphere seen from the front, normal x to the right, y up)
# ----------------------------------------------------------------------------------------------------------------------

L = 256


def lerp(a, b, t):
    return tuple(x + (y - x) * t for x, y in zip(a, b))


def lit_sphere(shade):
    grid = []
    for j in range(L):
        row = []
        for i in range(L):
            x = (i + 0.5) / L * 2 - 1
            y = 1 - (j + 0.5) / L * 2
            r2 = x * x + y * y
            if r2 > 0.985:  # outside the disk the rim repeats (core/LitSphere.h)
                s = 0.985 ** 0.5
                x, y = x / math.sqrt(r2) * s, y / math.sqrt(r2) * s
                r2 = 0.985
            z = math.sqrt(max(0.0, 1.0 - r2))
            row.append(tuple(max(0.0, min(1.0, c)) for c in shade(x, y, z)))
        grid.append(row)
    return grid


def shade_ember(x, y, z):
    """Forge Ember: warm key from the upper left, a deep red-brown shadow, an orange rim glow below."""
    key = max(0.0, x * -0.45 + y * 0.55 + z * 0.70)
    base = lerp((0.10, 0.035, 0.03), (0.86, 0.43, 0.17), smoothstep(0.0, 0.95, key) ** 0.85)
    rim = (1.0 - z) ** 3.0 * max(0.0, -y * 0.8 + 0.25)
    spec = max(0.0, 2 * z * (x * -0.3 + y * 0.35 + z * 0.88) - z) ** 28.0 * 0.55
    return tuple(b + rim * g + spec for b, g in zip(base, (0.55, 0.20, 0.05)))


def shade_verdigris(x, y, z):
    """Forge Verdigris: aged copper, a bright teal-green patina on the high side over a dark bronze core."""
    key = max(0.0, x * 0.35 + y * 0.6 + z * 0.72)
    patina = smoothstep(0.25, 0.9, key)
    bronze = lerp((0.05, 0.03, 0.02), (0.55, 0.32, 0.18), smoothstep(0.0, 0.8, key))
    teal = lerp((0.08, 0.28, 0.24), (0.52, 0.80, 0.70), smoothstep(0.3, 1.0, key))
    base = lerp(bronze, teal, patina * 0.78)
    rim = (1.0 - z) ** 2.5 * 0.22
    return tuple(b + rim * g for b, g in zip(base, (0.5, 0.8, 0.7)))


LITSPHERES = [
    ("Forge Ember", shade_ember, "A warm key light, a deep red-brown shadow and an orange glow on the lower rim."),
    ("Forge Verdigris", shade_verdigris, "Aged copper: teal-green patina on the lit side over dark bronze."),
]

# ----------------------------------------------------------------------------------------------------------------------
# The four brushes (recipes of the built-in engine: core/BrushRecipe.h) and the two Material Recipes
# ----------------------------------------------------------------------------------------------------------------------

BRUSH_DEFAULTS = {"direction": "normal", "depth": 0.0, "plane": "none", "planeAmount": 0.0, "pinch": 0.0, "drag": 0.0,
                  "smooth": 0.0, "hardness": 0.5, "tipSharpness": 0.0, "pattern": "none", "patternScale": 0.3,
                  "patternAmount": 0.0, "spacing": 0.2, "jitter": 0.0, "pressureCurve": 1.0,
                  "frontFacesOnly": False, "cavityMask": 0.0}


def brush(name, description, tags, **kw):
    b = {"name": name, "description": description}
    b.update(BRUSH_DEFAULTS)
    b.update(kw)
    b.update({"author": PACK["author"], "tags": tags, "format": "sfbrush", "version": 1})
    return b


BRUSHES = [
    brush("Forge Chisel", "Cuts a crisp, flat-bottomed groove for panel lines and carved edges.",
          ["hard surface", "carve"], depth=-0.6, plane="flatten", planeAmount=0.85, hardness=0.95, tipSharpness=0.7,
          spacing=0.12, smooth=0.1, pressureCurve=1.2),
    brush("Forge Pebble Press", "Presses small rounded pebbles into the surface for gravel and rough ground.",
          ["stone", "environment"], depth=0.45, hardness=0.7, pattern="noise", patternScale=0.18, patternAmount=0.95,
          spacing=0.35, jitter=0.45),
    brush("Forge Wind Drag", "Drags the surface into long, soft wind-blown ridges.",
          ["organic", "terrain"], depth=0.15, drag=0.7, smooth=0.25, hardness=0.4, pattern="ridges", patternScale=0.4,
          patternAmount=0.55, spacing=0.1),
    brush("Forge Pore Stamp", "Stamps fine, uneven pores for skin, orange peel and leather.",
          ["skin", "detail"], depth=-0.25, hardness=0.8, pattern="pores", patternScale=0.09, patternAmount=0.9,
          spacing=0.3, jitter=0.6, cavityMask=0.2),
]


def fill(color, rough, metal, mask):
    return {"material": {"channels": ["base_color", "roughness", "metallic"], "color": color, "roughness": rough,
                         "metallic": metal}, "mask": mask}


MATERIALS = [
    {"format": "sculptforge-material-recipe", "version": 1, "id": "forge_soot_and_chalk", "name": "Forge Soot and Chalk",
     "description": "Black soot in the crevices and pale chalk on the faces that look up: a quick aged-ceramic look.",
     "layers": [
         {"name": "Soot", "fill": fill([0.045, 0.04, 0.038], 0.9, 0.0, [
             {"kind": "generator", "generator": "dirt", "level": 0.45, "softness": 0.3, "breakup": 0.6, "scale": 0.035,
              "seed": 61}, {"kind": "blur", "radius": 2}])},
         {"name": "Chalk", "fill": fill([0.86, 0.84, 0.78], 1.0, 0.0, [
             {"kind": "generator", "generator": "light_direction", "direction": [0, 1, 0], "level": 0.35,
              "softness": 0.3, "breakup": 0.7, "scale": 0.03, "seed": 62},
             {"kind": "noise", "blend": "multiply", "scale": 0.01, "octaves": 3, "seed": 63, "contrast": 1.4},
             {"kind": "levels", "in_low": 0.1, "in_high": 0.65, "out_high": 0.8}])},
     ]},
    {"format": "sculptforge-material-recipe", "version": 2, "id": "forge_amber_glass", "name": "Forge Amber Glass",
     "description": "Amber glass: see-through with an index of refraction of 1.52 and a warm honey tint. Needs no "
                    "texture: it sets the Part's own look.",
     "material": {"transmission": 1.0, "ior": 1.52, "tint": [1.0, 0.62, 0.18], "thickness_scale": 1.0,
                  "roughness": 0.04}},
]

# ----------------------------------------------------------------------------------------------------------------------
# Tiles: one 256 px preview per item. Alphas and Lit Spheres are their own picture; a brush shows the stamp profile its
# recipe describes (hardness, pattern, spacing) as drawn dabs, a Material Recipe its colours; the app draws the real
# preview ball itself, these are for the Library shelf card and the contact sheet.
# ----------------------------------------------------------------------------------------------------------------------

T = 256


def resize_gray(grid, size):
    n = len(grid)
    out = []
    for y in range(size):
        row = []
        for x in range(size):
            x0, x1 = x * n // size, max(x * n // size + 1, (x + 1) * n // size)
            y0, y1 = y * n // size, max(y * n // size + 1, (y + 1) * n // size)
            total, cnt = 0.0, 0
            for yy in range(y0, y1):
                total += sum(grid[yy][x0:x1])
                cnt += x1 - x0
            row.append(total / cnt)
        out.append(row)
    return out


def tile_from_alpha(grid):
    g = resize_gray(grid, T)
    ink, bg = (0.93, 0.62, 0.30), (0.075, 0.08, 0.09)
    return [[lerp(bg, ink, v ** 0.9) for v in row] for row in g]


def tile_from_brush(b):
    """The stamp seen from above, laid along a short stroke: tip hardness, the pattern's grain, jitter and spacing."""
    rng = random.Random(zlib.crc32(b["name"].encode()))
    lat = [Lattice(zlib.crc32(b["name"].encode()) + o, 6 * 2 ** o) for o in range(3)]
    h = [[0.0] * T for _ in range(T)]
    radius = 34.0
    n = max(5, int(150 / (b["spacing"] * radius * 2 * 0.5 + 6)))
    for k in range(n):
        t = k / (n - 1)
        cx = 36 + t * (T - 72) + rng.uniform(-1, 1) * b["jitter"] * 14
        cy = T / 2 + math.sin(t * math.pi * 1.5) * 38 + rng.uniform(-1, 1) * b["jitter"] * 14
        for y in range(max(0, int(cy - radius)), min(T, int(cy + radius) + 1)):
            for x in range(max(0, int(cx - radius)), min(T, int(cx + radius) + 1)):
                d = math.hypot(x - cx, y - cy) / radius
                if d >= 1.0:
                    continue
                fall = 1.0 - smoothstep(b["hardness"] * 0.9, 1.0, d) if b["hardness"] > 0.0 else 1.0 - d
                p = fbm(lat, x / T * 6, y / T * 6, 3)
                if b["pattern"] == "ridges":
                    p = 1.0 - abs(math.sin(p * 9.0))
                elif b["pattern"] == "pores":
                    p = smoothstep(0.55, 0.9, p) * 0.9 + 0.1
                amt = b["patternAmount"] if b["pattern"] != "none" else 0.0
                v = fall * (1.0 - amt + amt * p)
                h[y][x] = max(h[y][x], v)
    ink, bg = (0.93, 0.62, 0.30), (0.075, 0.08, 0.09)
    if b["depth"] < 0:  # a cut: a dark groove with a lit edge on the side the light comes from
        out = []
        for y in range(T):
            row = []
            for x in range(T):
                v = min(1.0, h[y][x] * 1.2)
                lit = max(0.0, h[y][x] - h[max(0, y - 2)][max(0, x - 2)]) * 3.0
                row.append(lerp(lerp((0.2, 0.21, 0.23), ink, min(1.0, lit)), (0.03, 0.03, 0.035), v * (1.0 - min(1.0, lit))))
            out.append(row)
        return out
    return [[lerp(bg, ink, min(1.0, v)) for v in row] for row in h]


def tile_from_material(m):
    if "material" in m and "layers" not in m:  # glass: the tint over a soft ring
        tint = m["material"]["tint"]
        grid = []
        for y in range(T):
            row = []
            for x in range(T):
                u, v = x / T * 2 - 1, y / T * 2 - 1
                r = math.hypot(u, v)
                a = 1.0 - smoothstep(0.78, 0.8, r)
                shine = max(0.0, 1.0 - math.hypot(u + 0.35, v + 0.4) * 2.6) ** 2
                c = lerp((0.075, 0.08, 0.09), tuple(0.25 + 0.65 * t for t in tint), a * (0.55 + 0.35 * (1 - r)))
                row.append(tuple(min(1.0, ch + shine * 0.8 * a) for ch in c))
            grid.append(row)
        return grid
    cols = [m["layers"][0]["fill"]["material"]["color"], m["layers"][1]["fill"]["material"]["color"]]
    lat = [Lattice(77 + o, 4 * 2 ** o) for o in range(3)]
    grid = []
    for y in range(T):
        row = []
        for x in range(T):
            u, v = x / T, y / T
            n = fbm(lat, u * 4, v * 4, 3)
            top = smoothstep(0.2, 0.8, n * 0.7 + (1 - v) * 0.4)
            row.append(lerp(tuple(c * 1.6 + 0.02 for c in cols[0]), tuple(cols[1]), top))
        grid.append(row)
    return grid


def contact_sheet(tiles, cols=4, label_h=0):
    rows_n = (len(tiles) + cols - 1) // cols
    pad = 8
    W, H = cols * (T + pad) + pad, rows_n * (T + pad) + pad
    sheet = [[(0.04, 0.045, 0.05)] * W for _ in range(H)]
    for k, t in enumerate(tiles):
        ox, oy = pad + (k % cols) * (T + pad), pad + (k // cols) * (T + pad)
        for y in range(T):
            sheet[oy + y][ox:ox + T] = t[y]
    return sheet


# ----------------------------------------------------------------------------------------------------------------------
# The pack
# ----------------------------------------------------------------------------------------------------------------------

LICENSE = """Member Pack 1 - Creative Commons Attribution 4.0 International (CC-BY-4.0)

Every item in this pack was made by SculptForge from its own code: the brushes are recipes of the built-in brush engine;
the alphas, Lit Spheres and the preview are drawn from seeded noise and simple shading by tools/member-pack/make_pack.py
in the SculptForge repository, which rebuilds this file byte for byte. Nothing in it is traced, scanned or AI-made, and
no third-party asset is in it.

You may use, change and share the items, in your own work and in commercial work, as long as you give credit:
"Member Pack 1 by SculptForge". License text: https://creativecommons.org/licenses/by/4.0/legalcode

Credits
  Brushes   : Forge Chisel, Forge Pebble Press, Forge Wind Drag, Forge Pore Stamp  - SculptForge
  Alphas    : Forge Basalt, Forge Scratches, Forge Ripples, Forge Dunes            - SculptForge
  Lit Spheres: Forge Ember, Forge Verdigris                                         - SculptForge
  Materials : Forge Soot and Chalk, Forge Amber Glass                              - SculptForge
"""


def build_items():
    """[(archive path, type, bytes, tile grid)] in a fixed order."""
    items = []
    for b in BRUSHES:
        items.append((f"brushes/{b['name']}.sfbrush", "brush", (json.dumps(b, indent=2) + "\n").encode(),
                      tile_from_brush(b), b["name"]))
    for name, fn, _ in ALPHAS:
        grid = fn()
        items.append((f"alphas/{name}.png", "alpha", gray_png(grid), tile_from_alpha(grid), name))
    for name, fn, _ in LITSPHERES:
        grid = lit_sphere(fn)
        items.append((f"litspheres/{name}.png", "litsphere", rgb_png(grid), resize_rgb(grid, T), name))
    for m in MATERIALS:
        items.append((f"materials/{m['name']}.sfmaterial", "material", (json.dumps(m, indent=2) + "\n").encode(),
                      tile_from_material(m), m["name"]))
    return items


def resize_rgb(grid, size):
    n = len(grid)
    return [[grid[y * n // size][x * n // size] for x in range(size)] for y in range(size)]


def build(outdir):
    items = build_items()
    sheet = contact_sheet([it[3] for it in items])
    preview = png_bytes([[q8(c) for px in row for c in px] for row in resize_rgb_any(sheet, 512)], 3)
    manifest = {"format": "sculptforge-pack", "formatVersion": 1}
    manifest.update({k: PACK[k] for k in ("id", "name", "version", "author", "license", "description", "minAppVersion")})
    manifest["preview"] = "preview.png"
    manifest["channel"] = PACK["channel"]
    manifest["contents"] = [{"type": t, "path": p} for p, t, _, _, _ in items]
    files = {"pack.json": (json.dumps(manifest, indent=2) + "\n").encode(), "LICENSE.txt": LICENSE.encode(),
             "preview.png": preview}
    for p, _, data, _, _ in items:
        files[p] = data
    os.makedirs(outdir, exist_ok=True)
    folder = os.path.join(outdir, PACK["id"])
    for p, data in files.items():
        os.makedirs(os.path.dirname(os.path.join(folder, p)), exist_ok=True)
        with open(os.path.join(folder, p), "wb") as f:
            f.write(data)
    os.makedirs(os.path.join(outdir, "tiles"), exist_ok=True)
    for _, _, _, tile, name in items:
        with open(os.path.join(outdir, "tiles", name + ".png"), "wb") as f:
            f.write(rgb_png(tile))
    with open(os.path.join(outdir, "contact-sheet.png"), "wb") as f:
        f.write(rgb_png(sheet))
    pack_path = os.path.join(outdir, PACK["id"] + ".sfpack")
    with zipfile.ZipFile(pack_path, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        for p in ["pack.json", "LICENSE.txt", "preview.png"] + [it[0] for it in items]:
            zi = zipfile.ZipInfo(p, date_time=(2026, 12, 12, 0, 0, 0))
            zi.compress_type = zipfile.ZIP_DEFLATED
            zi.external_attr = 0o100644 << 16
            zi.create_system = 3
            z.writestr(zi, files[p], zipfile.ZIP_DEFLATED, 9)
    sums = []
    for rel in ["%s.sfpack" % PACK["id"]]:
        with open(os.path.join(outdir, rel), "rb") as f:
            sums.append("%s  %s" % (hashlib.sha256(f.read()).hexdigest(), rel))
    with open(os.path.join(outdir, "SHA256SUMS.txt"), "w") as f:
        f.write("\n".join(sums) + "\n")
    return pack_path, os.path.getsize(pack_path)


def resize_rgb_any(grid, size):
    h, w = len(grid), len(grid[0])
    return [[grid[y * h // size][x * w // size] for x in range(size)] for y in range(size)]


def main(argv):
    if len(argv) < 2:
        print(__doc__)
        return 2
    out = argv[1]
    path, size = build(out)
    print("%s  %.1f KB" % (path, size / 1024))
    if "--check" in argv:
        first = open(path, "rb").read()
        path2, _ = build(out + ".again")
        if open(path2, "rb").read() != first:
            print("NOT reproducible: two builds differ")
            return 1
        print("reproducible: two builds are byte-identical")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
