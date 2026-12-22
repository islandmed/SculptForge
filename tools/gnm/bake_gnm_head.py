#!/usr/bin/env python3
# SculptForge - open source digital sculpting
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Bakes the Parametric Head data (src/core/GnmHead.h) from Google's GNM Head v4 model file (gnm_head.npz, Apache
# License 2.0; https://github.com/google/GNM, weights on the Hugging Face model card google/gnm-v4). See
# docs/parametric-head.md for what is kept and what is changed.
#
#   python3 -I tools/gnm/bake_gnm_head.py <gnm_head.npz> <sampler dir> <out.bin.z> [<reference fixture.txt>]
#
# <sampler dir> holds GNM's semantic sampler decoders (identity_decoder_model.npz, expression_decoder_model.npz;
# Apache 2.0, from the same repository). They are small pre-trained neural decoders from a 64-number latent and a
# condition to GNM parameters; this script runs them once, here, and keeps only their outputs as slider values
# (named expressions, a masculine-feminine direction, four ancestry offsets, random faces). The app runs no network and makes no images.
#
# Reads the .npz as untrusted data: numpy with allow_pickle=False only. Deterministic (same input, same bytes).
#
# What it keeps: the skin, both eyes, the teeth with their gums, and the tongue (five Parts, so an open mouth shows a
# mouth, not a hollow); 40 face-shape and 16 mouth components, each the mirror-symmetric principal variation of
# GNM's 170 head identity and 150 lower-face expression components (see symmetric_pca: biggest first, unit
# variance, every slider keeps the head symmetric); the first 8 components of each eye region (each eye's are the
# other's mirror image already); and a colour per vertex (eye white, iris, pupil, teeth, gums, tongue, the inside of
# the mouth; skin white) so the eyes and the mouth read at a glance. Components are quantised to int8 with their
# own scale. What it changes: metres become centimetres, the head stands on Y = 0 centred on X and Z, and the
# template is made exactly mirror-symmetric (averaged with its mirror image; the original is under 2.2 mm from it).
#
# The file (little-endian, then zlib-compressed as a whole):
#   "SFGNMH02"
#   u32 vertexCount, u32 quadCount, u32 partCount
#   per part: u8 nameLength, name bytes, u32 firstVertex, u32 vertexCount, u32 firstQuad, u32 quadCount
#   f32 template[vertexCount][3]            centimetres
#   u32 quads[quadCount][4]                 global vertex indices, counter-clockwise seen from outside
#   f32 uvs[quadCount][4][2]                per quad corner
#   u32 mirror[vertexCount]                 the vertex's mirror image across X = 0
#   u8 colour[vertexCount][3]               sRGB
#   u32 identityCount, u32 expressionCount
#   per component (identity first): u8 nameLength, name, f32 scale (cm per step), i8 x[V], i8 y[V], i8 z[V]
#   u32 presetCount; per preset: u8 nameLength, name, f32 expression[expressionCount]
#   f32 feminine[identityCount]             the masculine-feminine slider's direction (per +1)
#   u32 ancestryCount; per group: u8 nameLength, name, f32 offset[identityCount]   (weights normalised, then summed)
#   u32 faceCount; per face: f32 feminine, f32 ancestry[ancestryCount], f32 shape[identityCount]   (Random Face)
import sys
import zlib

import numpy as np

IDENTITY_COUNT = 40  # symmetric principal components of GNM's 170 head identity components
MOUTH_COUNT = 16     # ... and of its 150 lower-face expression components
EYES = [f"left_eye_region_{i:03d}" for i in range(8)] + [f"right_eye_region_{i:03d}" for i in range(8)]
PARTS = [("Head", ("skin",)), ("Left Eye", ("left_eye",)), ("Right Eye", ("right_eye",)),
         ("Teeth", ("upper_teeth_and_gums", "lower_teeth_and_gums")), ("Tongue", ("tongue",))]
CM = 100.0  # GNM is in metres
# Vertex colours (linear-ish RGB bytes) so the eyes, teeth and mouth read at a glance; the skin stays white (unpainted).
SKIN, MOUTH, SCLERA, IRIS, PUPIL = (255, 255, 255), (150, 82, 82), (240, 236, 228), (110, 84, 62), (24, 20, 18)
TEETH, GUMS, TONGUE = (238, 230, 208), (196, 120, 118), (190, 104, 104)


def load(path):
    z = np.load(path, allow_pickle=False)
    need = ["template_vertex_positions", "vertex_identity_basis", "identity_names", "expression_basis",
            "expression_names", "quads", "quad_uvs", "vertex_group_names", "vertex_groups", "mirror_indices"]
    missing = [k for k in need if k not in z.files]
    if missing:
        sys.exit("not a GNM head model (missing " + ", ".join(missing) + ")")
    return {k: z[k] for k in need}


CAP_RINGS = (0.35, 0.65, 0.85)  # a cap's rings, each this far from its loop towards the loop's centre


def boundary_loops(quads, inside):
    """The open boundary loops of the quads whose vertices are all `inside`: each a list of vertices in order."""
    from collections import Counter
    count = Counter()
    for q in quads[np.all(inside[quads], axis=1)]:
        for i in range(4):
            a, b = int(q[i]), int(q[(i + 1) % 4])
            count[(min(a, b), max(a, b))] += 1
    nxt = {}
    for (a, b), n in count.items():
        if n == 1:
            nxt.setdefault(a, []).append(b)
            nxt.setdefault(b, []).append(a)
    loops, seen = [], set()
    for start in sorted(nxt):
        if start in seen:
            continue
        loop, prev, v = [start], None, start
        seen.add(start)
        while True:
            a, b = nxt[v]
            w = b if a == prev else a
            if w == start:
                break
            loop.append(w)
            seen.add(w)
            prev, v = v, w
        loops.append(loop)
    return loops


def add_caps(m, parts=PARTS, per_vertex=()):
    """Closes every Part's open edges (the bust cut, the backs of the eyes, teeth and tongue) with an all-quad cap,
    so the head is closed and divides cleanly. A cap is rings drawn towards the loop's centre and a fan of quads
    around a centre vertex (loops have an even vertex count: quads (centre, r[2j], r[2j+1], r[2j+2])). Every cap
    vertex is a fixed blend of its loop's vertices, applied to the template and to every component alike, so the
    sliders move the cap with the loop. Mirror images: a cap on a loop that is its own mirror image starts at a
    vertex on X = 0, and the cap of a mirrored pair of loops is built from the mirror image of the other's.
    `per_vertex`: keys of other (n, V) arrays blended the same way (bake_gnm_body.py's skin weights)."""
    names = [str(n) for n in m["vertex_group_names"]]
    groups = m["vertex_groups"]
    quads, mirror = m["quads"], m["mirror_indices"]
    t = m["template_vertex_positions"].astype(np.float64)
    corner_uv = {}
    for q, uvq in zip(quads, m["quad_uvs"]):
        for c in range(4):
            corner_uv.setdefault(int(q[c]), uvq[c])
    loops = []
    for _, group in parts:
        inside = np.any([groups[names.index(g)] > 0.5 for g in group], axis=0)
        loops += boundary_loops(quads, inside)
    done, ordered = set(), []
    for loop in loops:
        if loop[0] in done:
            continue
        own = set(loop)
        if mirror[loop[0]] in own:  # its own mirror image: start on the midline
            mid = [i for i, v in enumerate(loop) if mirror[v] == v]
            assert mid, "a self-mirrored loop with no vertex on X = 0"
            loop = loop[mid[0]:] + loop[:mid[0]]
            ordered.append(loop)
        else:
            ordered.append(loop)
            ordered.append([int(mirror[v]) for v in loop])
        done.update(ordered[-1])
        done.update(loop)
    base = len(t)
    rows, new_quads, new_uvs = [], [], []
    where = {}  # (loop's first vertex, ring, index) -> new vertex
    for loop in ordered:
        n = len(loop)
        assert n % 2 == 0, "a cap needs a loop with an even vertex count"
        centre_w = np.zeros(base)
        centre_w[loop] = 1.0 / n
        ring_ids = [list(loop)]
        for k, f in enumerate(CAP_RINGS):
            ids = []
            for i, v in enumerate(loop):
                w = centre_w * f
                w[v] += 1.0 - f
                ids.append(base + len(rows))
                where[(loop[0], k, v)] = ids[-1]
                rows.append(w)
            ring_ids.append(ids)
        centre = base + len(rows)
        where[(loop[0], "c", 0)] = centre
        rows.append(centre_w)
        quads_here = []
        for a, b in zip(ring_ids[:-1], ring_ids[1:]):
            for i in range(n):
                j = (i + 1) % n
                quads_here.append([a[i], a[j], b[j], b[i]])
        last = ring_ids[-1]
        for j in range(0, n, 2):
            quads_here.append([centre, last[j], last[j + 1], last[(j + 2) % n]])
        # A smooth membrane, not a cone: each cap vertex the average of its neighbours (a harmonic fill of the loop;
        # still a fixed blend of the loop's vertices, so it follows the sliders), which keeps a curved bust cut from
        # folding along the cap's middle.
        first_row = len(rows) - (len(CAP_RINGS) * n + 1)
        cap = list(range(base + first_row, base + len(rows)))
        local = {v: i for i, v in enumerate(cap)}
        lap = np.zeros((len(cap), len(cap)))
        rhs = np.zeros((len(cap), base))
        for q in quads_here:
            for k in range(4):
                a, b = q[k], q[(k + 1) % 4]
                for x, y in ((a, b), (b, a)):
                    if x in local:
                        lap[local[x], local[x]] += 1.0
                        if y in local:
                            lap[local[x], local[y]] -= 1.0
                        else:
                            rhs[local[x], y] += 1.0
        solved = np.linalg.solve(lap, rhs)
        for i in range(len(cap)):
            rows[first_row + i] = solved[i]
        # Wound like the rest: counter-clockwise seen from outside, which is away from the Part's middle.
        tt = np.vstack([t, np.array(rows) @ t]) if rows else t
        q0 = quads_here[0]
        nrm = np.cross(tt[q0[1]] - tt[q0[0]], tt[q0[3]] - tt[q0[0]])
        part = next(g for _, g in parts if any(groups[names.index(x)][loop[0]] > 0.5 for x in g))
        body_mid = t[np.any([groups[names.index(x)] > 0.5 for x in part], axis=0)].mean(0)
        if np.dot(nrm, tt[q0[0]] - body_mid) < 0:
            quads_here = [q[::-1] for q in quads_here]
        new_quads += quads_here
        def uv_of(i):  # the same blend of the loop's UVs
            if i < base:
                return corner_uv[i]
            nz = np.flatnonzero(rows[i - base])
            return rows[i - base][nz] @ np.array([corner_uv[v] for v in nz])
        new_uvs += [[uv_of(i) for i in q] for q in quads_here]
    W = np.array(rows)
    m["template_vertex_positions"] = np.vstack([t, W @ t])
    for key in ("vertex_identity_basis", "expression_basis"):
        b = m[key].astype(np.float64)
        m[key] = np.concatenate([b, np.einsum("nv,kvc->knc", W, b)], axis=1)
    for key in per_vertex:
        m[key] = np.concatenate([m[key], m[key] @ W.T], axis=1)
    m["quads"] = np.vstack([quads, np.array(new_quads)])
    m["quad_uvs"] = np.concatenate([m["quad_uvs"], np.array(new_uvs)])
    # A cap vertex belongs to its loop's groups (the loop's vertices all agree on the Part).
    g_new = np.zeros((groups.shape[0], len(W)), dtype=groups.dtype)
    for i, r in enumerate(W):
        g_new[:, i] = groups[:, np.flatnonzero(r)].min(axis=1)
    m["vertex_groups"] = np.concatenate([groups, g_new], axis=1)
    # Mirror images of the cap vertices: the same ring and index in the mirrored loop.
    first_of = {}
    for loop in ordered:
        for v in loop:
            first_of[v] = loop[0]
    mir_new = np.zeros(len(W), dtype=np.int64)
    for (first, k, v), idx in where.items():
        if k == "c":
            mfirst = first_of[int(mirror[first])]
            mir_new[idx - base] = where[(mfirst, "c", 0)]
        else:
            mv = int(mirror[v])
            mir_new[idx - base] = where[(first_of[mv], k, mv)]
    m["mirror_indices"] = np.concatenate([mirror, mir_new])
    return m


def bake(m):
    """Returns (parts, template, quads, uvs, mirror, components) in the baked vertex order, all float64 before
    quantisation; components is a list of (name, basis[V][3] in cm)."""
    m = add_caps(dict(m))
    names = [str(n) for n in m["vertex_group_names"]]
    groups = m["vertex_groups"]
    order, parts, quads, uvs = [], [], [], []
    all_quads = m["quads"]
    for label, group in PARTS:
        inside = np.any([groups[names.index(g)] > 0.5 for g in group], axis=0)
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
    head = m["vertex_identity_basis"][[i for i, n in enumerate(id_names) if n.startswith("head_")]]
    shape, proj_shape = symmetric_pca(head[:, order].astype(np.float64) * CM, mirror, IDENTITY_COUNT, "shape")
    comps += shape
    lower = m["expression_basis"][[i for i, n in enumerate(ex_names) if n.startswith("lower_face_region_")]]
    mouth, proj_mouth = symmetric_pca(lower[:, order].astype(np.float64) * CM, mirror, MOUTH_COUNT, "mouth")
    comps += mouth
    for n in EYES:  # (the two eyes' components are exact mirror images of each other already)
        comps.append((n, m["expression_basis"][ex_names.index(n)][order].astype(np.float64) * CM))
    proj = {"shape": proj_shape, "mouth": proj_mouth, "id_names": id_names, "ex_names": ex_names}
    return parts, t, quads, np.array(uvs, dtype=np.float64), mirror, comps, order, offset, colours(m, order, t), proj


def symmetric_pca(basis, mirror, count, prefix):
    """GNM's parameters are unit-variance and independent, so its shapes are x = sum(c_i * B_i), c ~ N(0, I). Their
    mirror-symmetric halves S_i = (B_i + mirror(B_i)) / 2 have the covariance S^T S; its principal directions, each
    scaled by its standard deviation, are components whose parameters are unit-variance again: the symmetric
    variation of the model, biggest first, and every slider keeps the head mirror-symmetric."""
    flip = np.array([-1.0, 1.0, 1.0])
    sym = 0.5 * (basis + basis[:, mirror] * flip)
    u, sv, vt = np.linalg.svd(sym.reshape(len(sym), -1), full_matrices=False)
    out, proj = [], []
    for k in range(count):
        c = (sv[k] * vt[k]).reshape(-1, 3)
        # A sign that makes the component's largest move positive, so the bake is the same on every machine.
        sign = -1.0 if c.reshape(-1)[np.argmax(np.abs(c))] < 0 else 1.0
        out.append((f"{prefix}_{k:03d}", c * sign))
        proj.append(u[:, k] * sign)  # GNM parameters -> this component's parameter (of their symmetric half)
    return out, np.array(proj)


# Named expressions: GNM's expression sampler classes in our own words (the sampler's class index), each the class's
# most typical expression (its decoder at latent 0). Left out: the mouth pulled to one side (the mouth components are
# symmetric), the tongue out (no tongue components are kept), and the neck tensing (reads badly on a bust).
PRESETS = [("Smile", 5), ("Wide Smile", 10), ("Frown", 11), ("Surprise", 0), ("Disgust", 1), ("Snarl", 18),
           ("Squint", 6), ("Scrunch", 3), ("Wide Mouth", 4), ("Pucker", 12), ("Oh", 9), ("Puff Cheeks", 8),
           ("Cheeks In", 2), ("Lips In", 17), ("Wink Left", 13), ("Wink Right", 14)]
# Ancestry: the four groups GNM's identity sampler was trained with, in our words and order (the decoder's class).
ANCESTRY = [("African", 3), ("Asian", 1), ("European", 2), ("Middle Eastern", 0)]
FACES = 256              # pre-computed random faces
FACE_SEED = 20261218
FACE_LATENT = 1.5        # the random faces' latent spread: 1 gives faces too alike; 1.5 varied, still natural


def load_decoder(path, inputs, outputs):
    """GNM's semantic sampler decoder: 5 dense layers (relu, relu, relu, relu, linear). Read as data only."""
    z = np.load(path, allow_pickle=False)
    layers, width = [], inputs
    for i in range(5):
        k, b = z[f"kernel_{i}"].astype(np.float64), z[f"bias_{i}"].astype(np.float64)
        act = str(z["activations"][i])
        if k.ndim != 2 or k.shape[0] != width or b.shape != (k.shape[1],) or act not in ("relu", "linear"):
            sys.exit(f"{path}: not the expected decoder")
        layers.append((k, b, act))
        width = k.shape[1]
    if width != outputs:
        sys.exit(f"{path}: not the expected decoder")

    def run(x):
        for k, b, act in layers:
            x = x @ k + b
            if act == "relu":
                x = np.maximum(x, 0.0)
        return x
    return run


def sample(sampler_dir, proj):
    """What the sliders take from GNM's semantic sampler, decoded here once (the app runs no network):
    the named expressions, the masculine-feminine direction, and FACES random faces. Decoder input: a 64-number
    latent, then the condition (identity: 2 gender weights [female, male] and 4 ancestry weights [Middle Eastern,
    Asian, White, Black: the groups GNM was trained with]; expression: 20 class weights)."""
    idf = load_decoder(f"{sampler_dir}/identity_decoder_model.npz", 64 + 6, len(proj["id_names"]))
    exf = load_decoder(f"{sampler_dir}/expression_decoder_model.npz", 64 + 20, len(proj["ex_names"]))
    head = [i for i, n in enumerate(proj["id_names"]) if n.startswith("head_")]
    lower = [i for i, n in enumerate(proj["ex_names"]) if n.startswith("lower_face_region_")]
    eyes = [proj["ex_names"].index(n) for n in EYES]

    def expression(p):
        return np.concatenate([proj["mouth"] @ p[lower], p[eyes]])

    presets = []
    for name, cls in PRESETS:
        presets.append((name, expression(exf(np.concatenate([np.zeros(64), np.eye(20)[cls]])))))
    rng = np.random.default_rng(FACE_SEED)

    def shape(z, female, blend):
        cond = np.concatenate([z, np.stack([female, 1.0 - female], axis=-1), blend], axis=-1)
        return idf(cond)[..., head] @ proj["shape"].T

    # Masculine - feminine: half the difference between the average decoded face of each (ancestry an even mix);
    # +1 is the average feminine face's shape, -1 the masculine one's.
    z = rng.standard_normal((20000, 64))
    n = len(z)
    even = np.full((n, 4), 0.25)
    feminine = 0.5 * (shape(z, np.ones(n), even).mean(0) - shape(z, np.zeros(n), even).mean(0))
    # Ancestry: each group's average decoded face (masculine-feminine even) less the mean of the four, so a mix of
    # weights w (normalised) adds sum(w_k * ancestry_k) and the even mix adds exactly nothing.
    mid = np.full(n, 0.5)
    means = [shape(z, mid, np.tile(np.eye(4)[cls], (n, 1))).mean(0) for _, cls in ANCESTRY]
    centre = np.mean(means, axis=0)
    ancestry = [(name, means[k] - centre) for k, (name, _) in enumerate(ANCESTRY)]
    # Random faces: a random latent, a random feminine weight and a random ancestry mix, so faces are varied; each
    # stored as those slider values and the shape sliders that, added to them, give that face.
    z = rng.standard_normal((FACES, 64)) * FACE_LATENT
    female = rng.uniform(0.0, 1.0, FACES)
    blend = rng.dirichlet(np.ones(4), FACES)  # in the decoder's class order
    faces = []
    for k, c in enumerate(shape(z, female, blend)):
        f = 2.0 * female[k] - 1.0
        w = np.array([blend[k][cls] for _, cls in ANCESTRY])
        rest = c - f * feminine - sum(w[i] * ancestry[i][1] for i in range(len(ANCESTRY)))
        faces.append((f, w, rest))
    return presets, feminine, ancestry, faces


def colours(m, order, t):
    names = [str(n) for n in m["vertex_group_names"]]
    g = lambda n: (m["vertex_groups"][names.index(n)] > 0.5)[order]
    col = np.tile(np.array(SKIN, np.uint8), (len(order), 1))
    col[g("mouth_sock")] = MOUTH
    # The eyes by the angle from each eye's axis (its centre to the pupil's), not by the model's pupil and iris
    # vertices: round edges, softened over a band, instead of the vertex grid's square ones. The cornea (the clear
    # outer shell) takes the colour of the eye right under it the same way.
    for eye in ("left_eye", "right_eye"):
        idx = np.flatnonzero(g(eye))
        centre = t[idx].mean(0)
        def angle(sel):
            d = t[sel] - centre
            return np.arccos(np.clip(d @ axis / np.linalg.norm(d, axis=1), -1.0, 1.0))
        pupil = np.flatnonzero(g(eye) & g("pupils"))
        axis = t[pupil].mean(0) - centre
        axis /= np.linalg.norm(axis)
        pupil_edge = np.percentile(angle(pupil), 75)
        iris_edge = np.percentile(angle(np.flatnonzero(g(eye) & g("irises"))), 90)
        a = angle(idx)
        smooth = lambda x, lo, hi: np.clip((x - lo) / (hi - lo), 0.0, 1.0)
        to_iris = smooth(a, pupil_edge * 0.85, pupil_edge * 1.1)[:, None]
        to_sclera = smooth(a, iris_edge * 0.93, iris_edge * 1.05)[:, None]
        c = np.array(PUPIL) * (1 - to_iris) + np.array(IRIS) * to_iris
        c = c * (1 - to_sclera) + np.array(SCLERA) * to_sclera
        col[idx] = np.round(c).astype(np.uint8)
    col[g("upper_teeth_and_gums") | g("lower_teeth_and_gums")] = GUMS
    col[g("teeth")] = TEETH
    col[g("tongue")] = TONGUE
    return col


def quantise(b):
    scale = float(np.abs(b).max()) / 127.0
    if scale == 0.0:
        scale = 1.0
    return np.clip(np.round(b / scale), -127, 127).astype(np.int8), np.float32(scale)


def write(path, parts, t, quads, uvs, mirror, comps, col, extra):
    out = bytearray(b"SFGNMH02")
    out += np.array([len(t), len(quads), len(parts)], "<u4").tobytes()
    for label, v0, vn, q0, qn in parts:
        name = label.encode()
        out += bytes([len(name)]) + name + np.array([v0, vn, q0, qn], "<u4").tobytes()
    out += t.astype("<f4").tobytes()
    out += quads.astype("<u4").tobytes()
    out += uvs.astype("<f4").tobytes()
    out += mirror.astype("<u4").tobytes()
    out += col.astype(np.uint8).tobytes()
    out += np.array([IDENTITY_COUNT, len(comps) - IDENTITY_COUNT], "<u4").tobytes()
    for name, b in comps:
        q, s = quantise(b)
        nm = name.encode()
        out += bytes([len(nm)]) + nm + np.array([s], "<f4").tobytes()
        out += np.ascontiguousarray(q.T).tobytes()  # planar: x of every vertex, then y, then z
    presets, feminine, ancestry, faces = extra
    out += np.array([len(presets)], "<u4").tobytes()
    for name, coeffs in presets:
        nm = name.encode()
        out += bytes([len(nm)]) + nm + np.asarray(coeffs, "<f4").tobytes()
    out += np.asarray(feminine, "<f4").tobytes()
    out += np.array([len(ancestry)], "<u4").tobytes()
    for name, offset in ancestry:
        nm = name.encode()
        out += bytes([len(nm)]) + nm + np.asarray(offset, "<f4").tobytes()
    out += np.array([len(faces)], "<u4").tobytes()
    for f, w, c in faces:
        out += np.array([f], "<f4").tobytes() + np.asarray(w, "<f4").tobytes() + np.asarray(c, "<f4").tobytes()
    data = zlib.compress(bytes(out), 9)
    with open(path, "wb") as f:
        f.write(data)
    return len(out), len(data)


def fixture(path, t, comps):
    """Reference positions from the float components (no int8): the evaluator is checked against the linear maths,
    v = template + sum(shape * component) + sum(expression * component), on 97 spread vertices; the tolerance is
    the int8 rounding bound of that parameter set."""
    rng = np.random.default_rng(20261218)
    verts = np.linspace(0, len(t) - 1, 97).round().astype(int)
    sets = [np.zeros(len(comps))]
    for _ in range(3):
        sets.append(np.clip(rng.standard_normal(len(comps)), -2, 2))  # (the sliders' range, kGnmParamLimit)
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
    if len(sys.argv) not in (4, 5):
        sys.exit("usage: bake_gnm_head.py <gnm_head.npz> <sampler dir> <out.bin.z> [<reference fixture.txt>]")
    m = load(sys.argv[1])
    parts, t, quads, uvs, mirror, comps, order, offset, col, proj = bake(m)
    extra = sample(sys.argv[2], proj)
    raw, packed = write(sys.argv[3], parts, t, quads, uvs, mirror, comps, col, extra)
    print(f"{len(t)} vertices, {len(quads)} quads, {len(comps)} components: {raw} bytes, {packed} compressed")
    if len(sys.argv) == 5:
        fixture(sys.argv[4], t, comps)


if __name__ == "__main__":
    main()
