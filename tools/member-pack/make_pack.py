#!/usr/bin/env python3
# SculptForge - open source digital sculpting
# SPDX-License-Identifier: GPL-3.0-or-later
"""Builds the Monthly Member Pack (.sfpack) from code: the same bytes every run, standard library only.

    python3 tools/member-pack/make_pack.py OUTDIR            # pack 1 (the default)
    python3 tools/member-pack/make_pack.py OUTDIR --check    # build twice, fail unless both are byte-identical

Writes into OUTDIR: <id>.sfpack (the pack), <id>/ (the folder it was zipped from, in the layout `pack_create` takes),
tiles/<item>.png (one preview tile per item), contact-sheet.png, CONTENTS.txt (every item with its one-line use and where
it comes from) and SHA256SUMS.txt. Items are drawn in parallel, one process each; every item has its own fixed seed, so
the bytes do not depend on the number of processes. The build fails when the pack is over 20 MB.

Every item is ours: the brushes are recipes of the built-in brush engine, the alphas, Lit Spheres and the preview are
drawn here from seeded noise and simple shading, nothing is traced, scanned or AI-made and no third-party asset is
in it (so there is no consent text to carry). The license is CC-BY-4.0, credit line "SculptForge". The pack's channel is
"insider", which the Library shows as **Member pack** (display only, docs/pack-format.md).
"""

import hashlib
import json
import math
import multiprocessing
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
    "description": ("Forge Essentials: eight brushes, twelve tileable alphas (the big ones 2048 px), four Lit Spheres "
                    "and four Material Recipes, made for SculptForge members. Credit: SculptForge. Free to use in "
                    "your own work, commercial work included (CC-BY-4.0)."),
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
# Seeded noise (value noise on a wrapping lattice, so every alpha tiles)
# ----------------------------------------------------------------------------------------------------------------------


class Lattice:
    def __init__(self, seed, nx, ny=None):
        rng = random.Random(seed)
        self.nx, self.ny = nx, ny or nx
        self.v = [[rng.random() for _ in range(self.nx)] for _ in range(self.ny)]

    def at(self, x, y):  # x, y in lattice units, wraps
        nx, ny = self.nx, self.ny
        x0, y0 = math.floor(x), math.floor(y)
        fx, fy = x - x0, y - y0
        fx, fy = fx * fx * (3 - 2 * fx), fy * fy * (3 - 2 * fy)
        x0, y0, x1, y1 = x0 % nx, y0 % ny, (x0 + 1) % nx, (y0 + 1) % ny
        a = self.v[y0][x0] + (self.v[y0][x1] - self.v[y0][x0]) * fx
        b = self.v[y1][x0] + (self.v[y1][x1] - self.v[y1][x0]) * fx
        return a + (b - a) * fy


def octaves(seed, nx, ny, count):
    return [Lattice(seed + o, nx * 2 ** o, ny * 2 ** o) for o in range(count)]


def fbm(lat, u, v):
    """u, v in 0..1 (wrapping); each octave's lattice is twice as fine as the last."""
    total, amp, norm = 0.0, 1.0, 0.0
    for l in lat:
        total += amp * l.at(u * l.nx, v * l.ny)
        norm += amp
        amp *= 0.5
    return total / norm


def normalise(grid):
    lo = min(min(r) for r in grid)
    hi = max(max(r) for r in grid)
    span = (hi - lo) or 1.0
    return [[(v - lo) / span for v in r] for r in grid]


def voronoi_points(seed, n):
    rng = random.Random(seed)
    return [[(0.15 + 0.7 * rng.random(), 0.15 + 0.7 * rng.random()) for _ in range(n)] for _ in range(n)]


def voronoi(local, n, u, v):
    """(nearest, second nearest) distance to the seeded points (one per cell of an n x n grid, wrapping)."""
    ci, cj = int(u * n), int(v * n)
    d1 = d2 = 9.0
    for b in range(cj - 1, cj + 2):  # unwrapped cell numbers: the point of cell b % n sits at b + its offset
        for a in range(ci - 1, ci + 2):
            fx, fy = local[b % n][a % n]
            d = (u - (a + fx) / n) ** 2 + (v - (b + fy) / n) ** 2
            if d < d1:
                d1, d2 = d, d1
            elif d < d2:
                d2 = d
    return math.sqrt(d1), math.sqrt(d2)


# ----------------------------------------------------------------------------------------------------------------------
# The twelve alphas (8-bit gray; white raises, black leaves the surface alone). All but Ripples tile.
# ----------------------------------------------------------------------------------------------------------------------


def alpha_basalt(A):
    local = voronoi_points(1101, 11)
    grid = []
    for y in range(A):
        row = []
        for x in range(A):
            d1, d2 = voronoi(local, 11, x / A, y / A)
            row.append(smoothstep(0.0, 0.018, d2 - d1) * (0.65 + 0.35 * (1.0 - d1 * 11 * 0.9)))
        grid.append(row)
    return normalise(grid)


def alpha_scratches(A):
    rng = random.Random(1102)
    img = [[0.0] * A for _ in range(A)]
    angles = [math.radians(a) for a in (12, 24, 78, 101)]
    for i in range(int(170 * (A / 512) ** 2)):
        a = rng.choice(angles) + rng.uniform(-0.05, 0.05)
        cx, cy = rng.uniform(0, A), rng.uniform(0, A)
        length = rng.uniform(40, 260) * (A / 512) * (1.7 if rng.random() < 0.08 else 1.0)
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


def alpha_ripples(A):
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


def alpha_dunes(A):
    lat = octaves(1104, 2, 2, 2)
    fine = octaves(1108, 4, 4, 2)
    grid = []
    for y in range(A):
        row = []
        v = y / A
        for x in range(A):
            u = x / A
            warp = (fbm(lat, u, v) - 0.5) * 1.6
            s = (u * 5 + v * 9) + warp * 1.6  # whole numbers of waves across the tile: it repeats
            ridge = 1.0 - abs(math.sin(s * math.pi)) ** 0.7
            row.append(ridge * (0.88 + fbm(fine, u, v) * 0.12))
        grid.append(row)
    return normalise(grid)


def alpha_rivets(A):
    """Rivet grid: rows of domed rivets, every other row shifted half a step, each with a ring groove round it."""
    n = 8
    grid = []
    for y in range(A):
        row = []
        v = y / A * n
        j = int(v)
        fv = v - j
        for x in range(A):
            u = x / A * n + (0.5 if j % 2 else 0.0)
            fu = u - math.floor(u)
            r = math.hypot(fu - 0.5, fv - 0.5)
            dome = math.sqrt(max(0.0, 1.0 - (r / 0.34) ** 2)) if r < 0.34 else 0.0
            groove = 1.0 - 0.5 * math.exp(-((r - 0.40) / 0.025) ** 2)
            row.append(min(1.0, 0.5 * groove * (1.0 if r >= 0.34 else 0.0) + (0.5 + 0.5 * dome if r < 0.34 else 0.0)))
        grid.append(row)
    return grid


def _hash01(i, j, k):
    return (math.sin(i * 127.1 + j * 311.7 + k * 74.7) * 43758.5453) % 1.0


def alpha_plates(A):
    """Panel plates: plates of different widths in rows of different heights, grooves between them, each plate a hair
    higher or lower than its neighbours and a screw in each corner."""
    rows = 6
    widths = [[(0.2 + 0.6 * _hash01(r, c, 1)) for c in range(6)] for r in range(rows)]
    grid = []
    for y in range(A):
        row = []
        v = y / A * rows
        r = int(v)
        fv = v - r
        w = widths[r]
        total = sum(w)
        for x in range(A):
            u = x / A * total
            acc, c = 0.0, 0
            while c < 5 and acc + w[c] <= u:
                acc += w[c]
                c += 1
            fu = (u - acc) / w[c]
            du = min(fu, 1 - fu) * w[c]  # distance to the plate's side edges, in plate-row units
            dv = min(fv, 1 - fv)
            e = min(du, dv)
            h = 0.55 + 0.35 * _hash01(r, c, 2)
            val = h * smoothstep(0.012, 0.03, e)
            for sx in (0.07, w[c] - 0.07):
                for sy in (0.07, 0.93):
                    d = math.hypot((fu * w[c]) - sx, fv - sy)
                    if d < 0.03:
                        val = max(val, 0.95 - d * 10)
            row.append(val)
        grid.append(row)
    return grid


def alpha_weave(A):
    n = 24
    grid = []
    for y in range(A):
        row = []
        v = y / A * n
        j = int(v)
        fv = v - j
        for x in range(A):
            u = x / A * n
            i = int(u)
            fu = u - i
            if (i + j) % 2 == 0:
                h = math.sin(math.pi * fv) ** 0.6 * (0.62 + 0.38 * math.sin(math.pi * fu))
            else:
                h = math.sin(math.pi * fu) ** 0.6 * (0.62 + 0.38 * math.sin(math.pi * fv))
            row.append(h)
        grid.append(row)
    return normalise(grid)


def alpha_scales(A):
    """Scale rows: round scales in rows shifted half a step; each is a shallow dome with its free lip at the bottom, and
    every row lies over the one above it (the first scale found from the lowest row up wins)."""
    n = 12
    grid = []
    for y in range(A):
        row = []
        v = y / A * n
        j = int(v)
        for x in range(A):
            val = 0.0
            for jj in (j + 1, j, j - 1):
                u = x / A * n - (0.5 if jj % 2 else 0.0)
                cx, cy = math.floor(u) + 0.5, jj + 0.5
                dx, dy = u - cx, v - cy
                d = math.hypot(dx, dy)
                if d < 0.6:
                    lip = smoothstep(-0.5, 0.55, dy)  # rises toward the free edge
                    val = (0.22 + 0.78 * lip) * smoothstep(0.6, 0.5, d)
                    if val > 0.0:
                        break
            row.append(val)
        grid.append(row)
    return normalise(grid)


def alpha_leather(A):
    local = voronoi_points(1106, 26)
    lat = octaves(1107, 8, 8, 3)
    grid = []
    for y in range(A):
        row = []
        v = y / A
        for x in range(A):
            u = x / A
            d1, d2 = voronoi(local, 26, u, v)
            fold = smoothstep(0.0, 0.035, (d2 - d1) * 26 * 0.5)
            row.append(0.45 * fold + 0.55 * fold * fbm(lat, u, v))
        grid.append(row)
    return normalise(grid)


def alpha_bark(A):
    lat = octaves(1109, 14, 3, 4)
    warp = octaves(1113, 3, 3, 2)
    grid = []
    for y in range(A):
        row = []
        v = y / A
        for x in range(A):
            u = x / A
            w = (fbm(warp, u, v) - 0.5) * 0.08
            n = fbm(lat, (u + w) % 1.0, v)
            ridge = 1.0 - abs(2.0 * n - 1.0)
            row.append(ridge ** 1.8)
        grid.append(row)
    return normalise(grid)


def alpha_cracks(A):
    local = voronoi_points(1110, 9)
    warp = octaves(1111, 5, 5, 2)
    grid = []
    for y in range(A):
        row = []
        for x in range(A):
            u, v = x / A, y / A
            wu = (u + (fbm(warp, u, v) - 0.5) * 0.06) % 1.0
            wv = (v + (fbm(warp, v, u) - 0.5) * 0.06) % 1.0
            d1, d2 = voronoi(local, 9, wu, wv)
            edge = (d2 - d1) * 9
            row.append(smoothstep(0.0, 0.07, edge) ** 0.8)
        grid.append(row)
    return grid


def alpha_pores(A):
    rng = random.Random(1112)
    img = [[0.0] * A for _ in range(A)]
    count = int(2600 * (A / 1024) ** 2)
    for _ in range(count):
        cx, cy = rng.uniform(0, A), rng.uniform(0, A)
        r = rng.uniform(1.4, 4.2) * (A / 1024)
        depth = rng.uniform(0.5, 1.0)
        reach = int(r * 2) + 1
        for dy in range(-reach, reach + 1):
            for dx in range(-reach, reach + 1):
                d = math.hypot(dx - (cx - math.floor(cx)), dy - (cy - math.floor(cy))) / r
                if d < 1.6:
                    px, py = (int(cx) + dx) % A, (int(cy) + dy) % A
                    w = depth * math.exp(-d * d * 1.6)
                    if w > img[py][px]:
                        img[py][px] = w
    return [[1.0 - 0.9 * v for v in row] for row in img]  # pores are dips: white surface, dark holes


# name, generator, pixels a side, one line "what it is for", where it comes from
ALPHAS = [
    ("Forge Basalt", alpha_basalt, 1024, "Cliffs, cobbles and cracked ground: domed columns split by joints.",
     "seeded Voronoi cells, one point per cell of an 11 x 11 grid"),
    ("Forge Scratches", alpha_scratches, 1024, "Wear on metal, plastic and leather: hairline scratches, a few deep ones.",
     "seeded line strokes at four shared angles"),
    ("Forge Ripples", alpha_ripples, 1024, "Water, sand and soft impact marks: rings from three drops crossing.",
     "three damped cosine waves, clipped to a round stamp"),
    ("Forge Dunes", alpha_dunes, 1024, "Sand, wind-blown snow and fabric drift: long ridges that repeat.",
     "warped sine ridges with whole numbers of waves across the tile"),
    ("Forge Rivet Grid", alpha_rivets, 2048, "Armour, boilers and ships: domed rivets in offset rows with a ring groove.",
     "closed-form dome on an 8 x 8 grid"),
    ("Forge Panel Plates", alpha_plates, 2048, "Hard-surface skins: plates of mixed widths, grooves between, a screw in each corner.",
     "seeded plate widths and heights from a fixed hash"),
    ("Forge Weave", alpha_weave, 2048, "Cloth, baskets and carbon fibre: an over-under weave with rounded threads.",
     "closed-form thread profile on a 24 x 24 grid"),
    ("Forge Scale Rows", alpha_scales, 1024, "Creature skin and armour: round scales in offset rows, each over the one above.",
     "closed-form disc profile on a 12-row grid"),
    ("Forge Leather Grain", alpha_leather, 1024, "Leather, hide and orange peel: fine cells with soft folds between.",
     "seeded Voronoi cells (26 x 26) times value noise"),
    ("Forge Bark", alpha_bark, 1024, "Trees and driftwood: long ridged fissures with a wavering run.",
     "ridged value noise, stretched along the grain"),
    ("Forge Crack Net", alpha_cracks, 1024, "Dry earth, old paint and glaze: a net of thin cracks.",
     "seeded Voronoi edges with a soft warp"),
    ("Forge Pore Field", alpha_pores, 1024, "Skin, orange peel and cast metal: scattered pores of mixed size.",
     "seeded random dips, wrapped at the edges"),
]

# ----------------------------------------------------------------------------------------------------------------------
# The four Lit Spheres (256 px RGB; the image is the sphere seen from the front, normal x to the right, y up)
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
                k = math.sqrt(0.985 / r2)
                x, y = x * k, y * k
                r2 = 0.985
            z = math.sqrt(max(0.0, 1.0 - r2))
            row.append(tuple(max(0.0, min(1.0, c)) for c in shade(x, y, z)))
        grid.append(row)
    return grid


def shade_ember(x, y, z):
    key = max(0.0, x * -0.45 + y * 0.55 + z * 0.70)
    base = lerp((0.10, 0.035, 0.03), (1.0, 0.60, 0.28), smoothstep(0.0, 0.9, key) ** 0.9)
    rim = (1.0 - z) ** 3.0 * max(0.0, -y * 0.8 + 0.25)
    spec = max(0.0, 2 * z * (x * -0.3 + y * 0.35 + z * 0.88) - z) ** 22.0 * 0.8
    return tuple(b + rim * g + spec for b, g in zip(base, (0.55, 0.20, 0.05)))


def shade_verdigris(x, y, z):
    key = max(0.0, x * 0.35 + y * 0.6 + z * 0.72)
    patina = smoothstep(0.25, 0.9, key)
    bronze = lerp((0.05, 0.03, 0.02), (0.55, 0.32, 0.18), smoothstep(0.0, 0.8, key))
    teal = lerp((0.08, 0.28, 0.24), (0.66, 0.96, 0.86), smoothstep(0.3, 0.9, key))
    base = lerp(bronze, teal, patina * 0.78)
    rim = (1.0 - z) ** 2.5 * 0.22
    return tuple(b + rim * g for b, g in zip(base, (0.5, 0.8, 0.7)))


def shade_slate(x, y, z):
    key = max(0.0, x * -0.3 + y * 0.65 + z * 0.7)
    base = lerp((0.035, 0.045, 0.07), (0.62, 0.70, 0.82), smoothstep(0.0, 1.0, key) ** 0.9)
    back = max(0.0, x * 0.8 - y * 0.2) * (1.0 - z) ** 2 * 0.35  # a cool back light on the right edge
    spec = max(0.0, 2 * z * (x * -0.2 + y * 0.45 + z * 0.87) - z) ** 12.0 * 0.28
    return tuple(b + back * g + spec for b, g in zip(base, (0.5, 0.7, 1.0)))


def shade_pearl(x, y, z):
    key = max(0.0, x * -0.2 + y * 0.45 + z * 0.87)
    base = lerp((0.30, 0.28, 0.30), (0.97, 0.96, 0.94), smoothstep(0.0, 0.9, key) ** 0.7)
    tint = (1.0 - z) ** 2.0
    spec = max(0.0, 2 * z * (x * -0.35 + y * 0.4 + z * 0.85) - z) ** 40.0 * 0.6
    return (base[0] + tint * (0.22 * smoothstep(-0.2, 0.8, x) + 0.02) + spec, base[1] + tint * 0.06 + spec,
            base[2] + tint * (0.22 * smoothstep(0.2, -0.8, x) + 0.04) + spec)


LITSPHERES = [
    ("Forge Ember", shade_ember, "Warm clay for form checks: orange key light, deep red-brown shadow.",
     "closed-form shading: key, rim and highlight terms"),
    ("Forge Verdigris", shade_verdigris, "Aged copper: reads curvature on busy surfaces with teal on the lit side.",
     "closed-form two-colour ramp over the key light"),
    ("Forge Slate", shade_slate, "Cool grey-blue satin: the calm one for judging silhouettes and planes.",
     "closed-form shading with a cool back light"),
    ("Forge Pearl", shade_pearl, "Bright neutral pearl with coloured rims: shows small forms on a phone.",
     "closed-form shading with side tints and a sharp highlight"),
]

# ----------------------------------------------------------------------------------------------------------------------
# The eight brushes (recipes of the built-in engine: core/BrushRecipe.h) and the four Material Recipes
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
          ["hard surface", "carve"], depth=-0.6, plane="scrape", planeAmount=0.85, hardness=0.95, tipSharpness=0.7,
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
    brush("Forge Trim Clay", "Builds flat clay planes you can stack, for blocking and hard-edged forms.",
          ["clay", "blockout"], depth=0.35, plane="clay", planeAmount=0.6, hardness=0.6, smooth=0.2, spacing=0.12),
    brush("Forge Crease Knife", "Draws a thin, deep crease with a sharp edge for folds, lids and seams.",
          ["detail", "carve"], depth=-0.8, pinch=0.6, hardness=0.9, tipSharpness=0.9, spacing=0.08),
    brush("Forge Scale Press", "Presses overlapping scales into the surface for lizards, fish and armour.",
          ["creature", "detail"], depth=0.5, hardness=0.75, pattern="scales", patternScale=0.12, patternAmount=0.9,
          spacing=0.3, jitter=0.1),
    brush("Forge Crack Splitter", "Splits the surface with a net of cracks for dry ground, old paint and stone.",
          ["stone", "damage"], depth=-0.55, hardness=0.7, pattern="cracks", patternScale=0.2, patternAmount=0.95,
          spacing=0.25),
]
BRUSH_USES = {
    "Forge Chisel": "recipe of the built-in brush engine: scrape plane (cuts, never fills), hard tip",
    "Forge Pebble Press": "recipe of the built-in brush engine: noise pattern, jittered dabs",
    "Forge Wind Drag": "recipe of the built-in brush engine: drag, ridge pattern",
    "Forge Pore Stamp": "recipe of the built-in brush engine: pore pattern, jittered dabs, cavity mask",
    "Forge Trim Clay": "recipe of the built-in brush engine: clay plane, soft smoothing",
    "Forge Crease Knife": "recipe of the built-in brush engine: pinch, sharp tip",
    "Forge Scale Press": "recipe of the built-in brush engine: scale pattern",
    "Forge Crack Splitter": "recipe of the built-in brush engine: crack pattern",
}


def fill(color, rough, metal, mask):
    return {"material": {"channels": ["base_color", "roughness", "metallic"], "color": color, "roughness": rough,
                         "metallic": metal}, "mask": mask}


def recipe(id_, name, description, layers):
    return {"format": "sculptforge-material-recipe", "version": 1, "id": id_, "name": name, "description": description,
            "layers": [{"name": n, "fill": f} for n, f in layers]}


ALL = [{"kind": "fill", "value": 1.0}]
MATERIALS = [
    recipe("forge_soot_and_chalk", "Forge Soot and Chalk",
           "Black soot in the crevices and pale chalk on the faces that look up: a quick aged-ceramic look.",
           [("Soot", fill([0.045, 0.04, 0.038], 0.9, 0.0, [
               {"kind": "generator", "generator": "dirt", "level": 0.45, "softness": 0.3, "breakup": 0.6, "scale": 0.035,
                "seed": 61}, {"kind": "blur", "radius": 2}])),
            ("Chalk", fill([0.86, 0.84, 0.78], 1.0, 0.0, [
                {"kind": "generator", "generator": "light_direction", "direction": [0, 1, 0], "level": 0.35,
                 "softness": 0.3, "breakup": 0.7, "scale": 0.03, "seed": 62},
                {"kind": "noise", "blend": "multiply", "scale": 0.01, "octaves": 3, "seed": 63, "contrast": 1.4},
                {"kind": "levels", "in_low": 0.1, "in_high": 0.65, "out_high": 0.8}]))]),
    {"format": "sculptforge-material-recipe", "version": 2, "id": "forge_amber_glass", "name": "Forge Amber Glass",
     "description": "Amber glass: see-through with an index of refraction of 1.52 and a warm honey tint. Needs no "
                    "texture: it sets the Part's own look.",
     "material": {"transmission": 1.0, "ior": 1.52, "tint": [1.0, 0.62, 0.18], "thickness_scale": 1.0,
                  "roughness": 0.04}},
    recipe("forge_brass_edge_wear", "Forge Brass Edge Wear",
           "Dark bronze with teal verdigris in the crevices and bright brass worn through on the edges.",
           [("Bronze", fill([0.16, 0.11, 0.06], 0.6, 0.9, ALL)),
            ("Verdigris", fill([0.2, 0.5, 0.42], 0.85, 0.0, [
                {"kind": "generator", "generator": "dirt", "level": 0.5, "softness": 0.35, "breakup": 0.6, "scale": 0.04,
                 "seed": 71}, {"kind": "blur", "radius": 2}])),
            ("Worn Brass", fill([0.78, 0.58, 0.22], 0.25, 1.0, [
                {"kind": "generator", "generator": "edge_wear", "level": 0.45, "softness": 0.15, "breakup": 0.5,
                 "scale": 0.03, "seed": 72}]))]),
    recipe("forge_mossy_stone", "Forge Mossy Stone",
           "Grey stone with damp, dark crevices and moss on the faces that look up.",
           [("Stone", fill([0.36, 0.35, 0.33], 0.9, 0.0, ALL)),
            ("Wet Crevice", fill([0.08, 0.08, 0.08], 0.5, 0.0, [
                {"kind": "generator", "generator": "dirt", "level": 0.5, "softness": 0.3, "breakup": 0.6, "scale": 0.04,
                 "seed": 81}, {"kind": "blur", "radius": 2}])),
            ("Moss", fill([0.14, 0.28, 0.08], 1.0, 0.0, [
                {"kind": "generator", "generator": "light_direction", "direction": [0, 1, 0], "level": 0.4,
                 "softness": 0.3, "breakup": 0.75, "scale": 0.035, "seed": 82},
                {"kind": "noise", "blend": "multiply", "scale": 0.015, "octaves": 4, "seed": 83, "contrast": 1.5},
                {"kind": "levels", "in_low": 0.15, "in_high": 0.7, "out_high": 0.9}]))]),
]
MATERIAL_USES = {
    "Forge Soot and Chalk": ("Aged ceramic, bone and plaster in one click.", "recipe of built-in Fill layers and mask generators"),
    "Forge Amber Glass": ("Honey-coloured glass for bottles, jewels and resin; no texture needed.", "the Part's own glass look, set by number"),
    "Forge Brass Edge Wear": ("Old brass and bronze fittings: verdigris in the corners, bright edges.", "recipe of built-in Fill layers and mask generators"),
    "Forge Mossy Stone": ("Ruins, statues and rocks that have stood outside for years.", "recipe of built-in Fill layers and mask generators"),
}

# ----------------------------------------------------------------------------------------------------------------------
# Tiles: one 256 px preview per item. Alphas and Lit Spheres are their own picture; a brush shows the stamp its recipe
# describes (hardness, pattern, spacing) laid along a short stroke, a Material Recipe its colours; the app draws the real
# preview ball itself, these are for the contact sheet.
# ----------------------------------------------------------------------------------------------------------------------

T = 256
INK, BG = (0.93, 0.62, 0.30), (0.075, 0.08, 0.09)


def resize_gray(grid, size):
    n = len(grid)
    out = []
    for y in range(size):
        row = []
        y0, y1 = y * n // size, max(y * n // size + 1, (y + 1) * n // size)
        for x in range(size):
            x0, x1 = x * n // size, max(x * n // size + 1, (x + 1) * n // size)
            total, cnt = 0.0, 0
            for yy in range(y0, y1):
                total += sum(grid[yy][x0:x1])
                cnt += x1 - x0
            row.append(total / cnt)
        out.append(row)
    return out


def tile_from_alpha(grid):
    g = resize_gray(grid, T)
    return [[lerp(BG, INK, v ** 0.9) for v in row] for row in g]


def tile_from_brush(b):
    """The stamp seen from above, laid along a short stroke: tip hardness, the pattern's grain, jitter and spacing."""
    seed = zlib.crc32(b["name"].encode())
    rng = random.Random(seed)
    lat = octaves(seed, 6, 6, 3)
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
                p = fbm(lat, x / T, y / T)
                if b["pattern"] == "ridges":
                    p = 1.0 - abs(math.sin(p * 9.0))
                elif b["pattern"] == "pores":
                    p = smoothstep(0.55, 0.9, p) * 0.9 + 0.1
                elif b["pattern"] == "scales":
                    p = 0.5 + 0.5 * math.sin(x * 0.55) * math.sin((y + 6 * (int(x / 11) % 2)) * 0.55)
                elif b["pattern"] == "cracks":
                    p = smoothstep(0.0, 0.12, abs(p - 0.5))
                amt = b["patternAmount"] if b["pattern"] != "none" else 0.0
                h[y][x] = max(h[y][x], fall * (1.0 - amt + amt * p))
    if b["depth"] < 0:  # a cut: a dark groove with a lit edge on the side the light comes from
        out = []
        for y in range(T):
            row = []
            for x in range(T):
                v = min(1.0, h[y][x] * 1.2)
                lit = max(0.0, h[y][x] - h[max(0, y - 2)][max(0, x - 2)]) * 3.0
                row.append(lerp(lerp((0.2, 0.21, 0.23), INK, min(1.0, lit)), (0.03, 0.03, 0.035), v * (1.0 - min(1.0, lit))))
            out.append(row)
        return out
    return [[lerp(BG, INK, min(1.0, v)) for v in row] for row in h]


def tile_from_material(m):
    if "layers" not in m:  # glass: the tint over a soft disc with a shine
        tint = m["material"]["tint"]
        grid = []
        for y in range(T):
            row = []
            for x in range(T):
                u, v = x / T * 2 - 1, y / T * 2 - 1
                r = math.hypot(u, v)
                a = 1.0 - smoothstep(0.78, 0.8, r)
                shine = max(0.0, 1.0 - math.hypot(u + 0.35, v + 0.4) * 2.6) ** 2
                c = lerp(BG, tuple(0.25 + 0.65 * t for t in tint), a * (0.55 + 0.35 * (1 - r)))
                row.append(tuple(min(1.0, ch + shine * 0.8 * a) for ch in c))
            grid.append(row)
        return grid
    cols = [tuple(min(1.0, c ** 0.75) for c in l["fill"]["material"]["color"]) for l in m["layers"]]
    lat = octaves(77 + len(m["id"]), 4, 4, 3)
    grid = []
    for y in range(T):
        row = []
        for x in range(T):
            u, v = x / T, y / T
            c = cols[0]
            for k in range(1, len(cols)):  # each layer a noisy blob field, the later ones on top
                n = fbm(lat if k % 2 else lat[::-1], (u + 0.31 * k) % 1.0, (v + 0.17 * k) % 1.0)
                c = lerp(c, cols[k], smoothstep(0.42, 0.62, n * 0.8 + (0.45 if k == len(cols) - 1 else 0.2) * (1 - v)))
            row.append(c)
        grid.append(row)
    return grid


def resize_rgb(grid, size):
    h, w = len(grid), len(grid[0])
    return [[grid[y * h // size][x * w // size] for x in range(size)] for y in range(size)]


def contact_sheet(tiles, cols=6):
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


def lit_range(grid):
    """(lowest, highest) luminance inside the sphere's disc: a Lit Sphere that reads on a small screen spans a wide range."""
    lums = []
    for j in range(0, L, 2):
        for i in range(0, L, 2):
            x, y = (i + 0.5) / L * 2 - 1, 1 - (j + 0.5) / L * 2
            if x * x + y * y < 0.9:
                r, g, b = grid[j][i]
                lums.append(0.2126 * r + 0.7152 * g + 0.0722 * b)
    return min(lums), max(lums)


def make_item(job):
    """One item's files, built in a worker process: (archive path, type, bytes, tile grid, name, extra)."""
    kind, index = job
    if kind == "brush":
        b = BRUSHES[index]
        return (f"brushes/{b['name']}.sfbrush", "brush", (json.dumps(b, indent=2) + "\n").encode(), tile_from_brush(b),
                b["name"], None)
    if kind == "alpha":
        name, fn, size, _, _ = ALPHAS[index]
        grid = fn(size)
        return f"alphas/{name}.png", "alpha", gray_png(grid), tile_from_alpha(grid), name, None
    if kind == "litsphere":
        name, fn, _, _ = LITSPHERES[index]
        grid = lit_sphere(fn)
        return (f"litspheres/{name}.png", "litsphere", rgb_png(grid), resize_rgb(grid, T), name, lit_range(grid))
    m = MATERIALS[index]
    return (f"materials/{m['name']}.sfmaterial", "material", (json.dumps(m, indent=2) + "\n").encode(),
            tile_from_material(m), m["name"], None)


def jobs():
    return ([("brush", i) for i in range(len(BRUSHES))] + [("alpha", i) for i in range(len(ALPHAS))] +
            [("litsphere", i) for i in range(len(LITSPHERES))] + [("material", i) for i in range(len(MATERIALS))])


def uses():
    """name -> (one line of what it is for, where it comes from)."""
    out = {b["name"]: (b["description"], BRUSH_USES[b["name"]]) for b in BRUSHES}
    out.update({n: (u, f"drawn by make_pack.py: {src}") for n, _, _, u, src in ALPHAS})
    out.update({n: (u, f"drawn by make_pack.py: {src}") for n, _, u, src in LITSPHERES})
    out.update({n: (u, f"{src}") for n, (u, src) in MATERIAL_USES.items()})
    return out


def credits_text():
    lines = ["Credits and provenance (one line each: what it is for; where it comes from). Every item: SculptForge."]
    u = uses()
    for title, names in (("Brushes", [b["name"] for b in BRUSHES]), ("Alphas", [a[0] for a in ALPHAS]),
                         ("Lit Spheres", [l[0] for l in LITSPHERES]), ("Material Recipes", [m["name"] for m in MATERIALS])):
        lines.append("")
        lines.append(title)
        for n in names:
            lines.append(f"  {n}: {u[n][0]}")
            lines.append(f"      made by: {u[n][1]}")
    return "\n".join(lines) + "\n"


LICENSE = """Member Pack 1 - Creative Commons Attribution 4.0 International (CC-BY-4.0)

Every item in this pack was made by SculptForge from its own code: the brushes are recipes of the built-in brush engine;
the alphas, Lit Spheres and the preview are drawn from seeded noise and simple shading by tools/member-pack/make_pack.py
in the SculptForge repository, which rebuilds this file byte for byte. Nothing in it is traced, scanned or AI-made, and
no third-party asset is in it.

You may use, change and share the items, in your own work and in commercial work, as long as you give credit:
"Member Pack 1 by SculptForge". License text: https://creativecommons.org/licenses/by/4.0/legalcode

"""

MAX_BYTES = 20 * 1024 * 1024


def build(outdir):
    with multiprocessing.Pool() as pool:
        items = pool.map(make_item, jobs(), chunksize=1)
    for name, kind, _, _, _, extra in items:
        if extra is not None and (extra[1] - extra[0] < 0.4 or extra[1] < 0.65):
            raise SystemExit(f"{name}: too flat to read on a small screen (luminance {extra[0]:.2f} to {extra[1]:.2f})")
    sheet = contact_sheet([it[3] for it in items])
    preview = png_bytes([[q8(c) for px in row for c in px] for row in resize_rgb(sheet, 768)], 3)
    manifest = {"format": "sculptforge-pack", "formatVersion": 1}
    manifest.update({k: PACK[k] for k in ("id", "name", "version", "author", "license", "description", "minAppVersion")})
    manifest["preview"] = "preview.png"
    manifest["channel"] = PACK["channel"]
    manifest["contents"] = [{"type": it[1], "path": it[0]} for it in items]
    files = {"pack.json": (json.dumps(manifest, indent=2) + "\n").encode(),
             "LICENSE.txt": (LICENSE + credits_text()).encode(), "preview.png": preview}
    for it in items:
        files[it[0]] = it[2]
    os.makedirs(outdir, exist_ok=True)
    folder = os.path.join(outdir, PACK["id"])
    for p, data in files.items():
        os.makedirs(os.path.dirname(os.path.join(folder, p)), exist_ok=True)
        with open(os.path.join(folder, p), "wb") as f:
            f.write(data)
    os.makedirs(os.path.join(outdir, "tiles"), exist_ok=True)
    for it in items:
        with open(os.path.join(outdir, "tiles", it[4] + ".png"), "wb") as f:
            f.write(rgb_png(it[3]))
    with open(os.path.join(outdir, "contact-sheet.png"), "wb") as f:
        f.write(rgb_png(sheet))
    u = uses()
    with open(os.path.join(outdir, "CONTENTS.txt"), "w") as f:
        for it in items:
            f.write(f"{it[1]:10} {it[4]:24} {u[it[4]][0]}\n")
    pack_path = os.path.join(outdir, PACK["id"] + ".sfpack")
    with zipfile.ZipFile(pack_path, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        for p in ["pack.json", "LICENSE.txt", "preview.png"] + [it[0] for it in items]:
            zi = zipfile.ZipInfo(p, date_time=(2026, 12, 12, 0, 0, 0))
            zi.compress_type = zipfile.ZIP_DEFLATED
            zi.external_attr = 0o100644 << 16
            zi.create_system = 3
            z.writestr(zi, files[p], zipfile.ZIP_DEFLATED, 9)
    size = os.path.getsize(pack_path)
    if size > MAX_BYTES:
        raise SystemExit(f"the pack is {size / 1048576:.1f} MB: over the 20 MB limit")
    with open(os.path.join(outdir, "SHA256SUMS.txt"), "w") as f:
        f.write("%s  %s.sfpack\n" % (hashlib.sha256(open(pack_path, "rb").read()).hexdigest(), PACK["id"]))
    return pack_path, size


def main(argv):
    if len(argv) < 2:
        print(__doc__)
        return 2
    out = argv[1]
    path, size = build(out)
    print("%s  %.1f KB, %d items" % (path, size / 1024, len(jobs())))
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
