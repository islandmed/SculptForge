#!/usr/bin/env python3
# SculptForge - open source digital sculpting
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Bakes the Parametric Head data (src/core/GnmHead.h) from Google's GNM Head v4 model file (gnm_head.npz, Apache
# License 2.0; https://github.com/google/GNM, weights on the Hugging Face model card google/gnm-v4). See
# docs/parametric-head.md for what is kept and what is changed.
#
#   python3 -I tools/gnm/bake_gnm_head.py <gnm_head.npz> <out.bin.z> [<reference fixture.txt>]
#
# Reads the .npz as untrusted data: numpy with allow_pickle=False only. Deterministic (same input, same bytes).
#
# What it keeps: the skin and both eyes (teeth, gums and tongue are dropped), the first 40 head identity components
# ("face shape") and 32 expression components (the first 16 of the lower face, the first 8 of each eye region),
# each quantised to int8 with its own scale. What it changes: metres become centimetres, the head stands on
# Y = 0 centred on X and Z, and the template is made exactly mirror-symmetric (averaged with its mirror image;
# the original is under 2.2 mm from it) so X symmetry works on the starter.
#
# The file (little-endian, then zlib-compressed as a whole):
#   "SFGNMH01"
#   u32 vertexCount, u32 quadCount, u32 partCount
#   per part: u8 nameLength, name bytes, u32 firstVertex, u32 vertexCount, u32 firstQuad, u32 quadCount
#   f32 template[vertexCount][3]            centimetres
#   u32 quads[quadCount][4]                 global vertex indices, counter-clockwise seen from outside
#   f32 uvs[quadCount][4][2]                per quad corner
#   u32 mirror[vertexCount]                 the vertex's mirror image across X = 0
#   u32 identityCount, u32 expressionCount
#   per component (identity first): u8 nameLength, name, f32 scale (cm per step), i8 x[V], i8 y[V], i8 z[V]
import sys
import zlib

import numpy as np

IDENTITY = [f"head_{i:03d}" for i in range(40)]
EXPRESSION = ([f"lower_face_region_{i:03d}" for i in range(16)] + [f"left_eye_region_{i:03d}" for i in range(8)] +
              [f"right_eye_region_{i:03d}" for i in range(8)])
PARTS = [("Head", "skin"), ("Left Eye", "left_eye"), ("Right Eye", "right_eye")]
CM = 100.0  # GNM is in metres


def load(path):
    z = np.load(path, allow_pickle=False)
    need = ["template_vertex_positions", "vertex_identity_basis", "identity_names", "expression_basis",
            "expression_names", "quads", "quad_uvs", "vertex_group_names", "vertex_groups", "mirror_indices"]
    missing = [k for k in need if k not in z.files]
    if missing:
        sys.exit("not a GNM head model (missing " + ", ".join(missing) + ")")
    return {k: z[k] for k in need}


def bake(m):
    """Returns (parts, template, quads, uvs, mirror, components) in the baked vertex order, all float64 before
    quantisation; components is a list of (name, basis[V][3] in cm)."""
    names = [str(n) for n in m["vertex_group_names"]]
    groups = m["vertex_groups"]
    order, parts, quads, uvs = [], [], [], []
    all_quads = m["quads"]
    for label, group in PARTS:
        inside = groups[names.index(group)] > 0.5
        idx = np.flatnonzero(inside)
        q = np.flatnonzero(np.all(inside[all_quads], axis=1))
        if np.any(np.any(inside[all_quads], axis=1) & ~np.all(inside[all_quads], axis=1)):
            sys.exit(f"group {group} has quads that cross its border")
        parts.append((label, len(order), len(idx), len(quads), len(q)))
        order.extend(idx.tolist())
        quads.extend(all_quads[q].tolist())
        uvs.extend(m["quad_uvs"][q].tolist())
    order = np.array(order)
    remap = np.full(len(m["template_vertex_positions"]), -1, dtype=np.int64)
    remap[order] = np.arange(len(order))
    quads = remap[np.array(quads)]
    assert quads.min() >= 0
    mirror = remap[m["mirror_indices"][order]]
    if mirror.min() < 0:
        sys.exit("a kept vertex mirrors onto a dropped one")

    flip = np.array([-1.0, 1.0, 1.0])
    t = m["template_vertex_positions"][order].astype(np.float64) * CM
    t = 0.5 * (t + t[mirror] * flip)  # exactly symmetric
    t[mirror == np.arange(len(t)), 0] = 0.0
    offset = np.array([0.0, -t[:, 1].min(), -0.5 * (t[:, 2].min() + t[:, 2].max())])
    t += offset

    comps = []
    id_names = [str(n) for n in m["identity_names"]]
    ex_names = [str(n) for n in m["expression_names"]]
    for n in IDENTITY:
        comps.append((n, m["vertex_identity_basis"][id_names.index(n)][order].astype(np.float64) * CM))
    for n in EXPRESSION:
        comps.append((n, m["expression_basis"][ex_names.index(n)][order].astype(np.float64) * CM))
    return parts, t, quads, np.array(uvs, dtype=np.float64), mirror, comps, order, offset


def quantise(b):
    scale = float(np.abs(b).max()) / 127.0
    if scale == 0.0:
        scale = 1.0
    return np.clip(np.round(b / scale), -127, 127).astype(np.int8), np.float32(scale)


def write(path, parts, t, quads, uvs, mirror, comps):
    out = bytearray(b"SFGNMH01")
    out += np.array([len(t), len(quads), len(parts)], "<u4").tobytes()
    for label, v0, vn, q0, qn in parts:
        name = label.encode()
        out += bytes([len(name)]) + name + np.array([v0, vn, q0, qn], "<u4").tobytes()
    out += t.astype("<f4").tobytes()
    out += quads.astype("<u4").tobytes()
    out += uvs.astype("<f4").tobytes()
    out += mirror.astype("<u4").tobytes()
    out += np.array([len(IDENTITY), len(EXPRESSION)], "<u4").tobytes()
    for name, b in comps:
        q, s = quantise(b)
        nm = name.encode()
        out += bytes([len(nm)]) + nm + np.array([s], "<f4").tobytes()
        out += np.ascontiguousarray(q.T).tobytes()  # planar: x of every vertex, then y, then z
    data = zlib.compress(bytes(out), 9)
    with open(path, "wb") as f:
        f.write(data)
    return len(out), len(data)


def fixture(path, t, comps):
    """Reference positions from the float bases (no int8): the evaluator is checked against GNM's own maths,
    v = template + sum(identity * basis) + sum(expression * basis), on 97 spread vertices; the tolerance is the
    int8 rounding bound of that parameter set."""
    rng = np.random.default_rng(20261218)
    verts = np.linspace(0, len(t) - 1, 97).round().astype(int)
    sets = [np.zeros(len(comps))]
    for _ in range(3):
        sets.append(np.clip(rng.standard_normal(len(comps)), -3, 3))
    lines = ["# Parametric Head reference (tools/gnm/bake_gnm_head.py): GNM's float maths at 4 parameter sets.",
             "# set <i> <tolerance cm> <coefficients...> then vertex lines: v <index> <x> <y> <z> (centimetres)"]
    for i, c in enumerate(sets):
        pos = t.copy()
        tol = 1e-4
        for k, (name, b) in enumerate(comps):
            pos = pos + c[k] * b
            tol += abs(c[k]) * float(np.abs(b).max()) / 127.0 * 0.5
        lines.append(f"set {i} {tol:.6g} " + " ".join(f"{x:.9g}" for x in c))
        for v in verts:
            lines.append(f"v {v} {pos[v, 0]:.7f} {pos[v, 1]:.7f} {pos[v, 2]:.7f}")
    with open(path, "w") as f:
        f.write("\n".join(lines) + "\n")


def main():
    if len(sys.argv) not in (3, 4):
        sys.exit("usage: bake_gnm_head.py <gnm_head.npz> <out.bin.z> [<reference fixture.txt>]")
    m = load(sys.argv[1])
    parts, t, quads, uvs, mirror, comps, order, offset = bake(m)
    raw, packed = write(sys.argv[2], parts, t, quads, uvs, mirror, comps)
    print(f"{len(t)} vertices, {len(quads)} quads, {len(comps)} components: {raw} bytes, {packed} compressed")
    if len(sys.argv) == 4:
        fixture(sys.argv[3], t, comps)


if __name__ == "__main__":
    main()
