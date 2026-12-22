#!/usr/bin/env python3
# SculptForge - open source digital sculpting
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Bakes the Parametric Body data (src/core/GnmBody.h) from Google's GNM Body v4 preview model file (gnm_body.npz,
# Apache License 2.0; https://github.com/google/GNM, weights on the Hugging Face model card google/gnm-v4). See
# docs/parametric-body.md for what is kept and what is changed.
#
#   python3 -I tools/gnm/bake_gnm_body.py <gnm_body.npz> <gnm_head.npz> <out.bin.z> [<reference fixture.txt>]
#
# <gnm_head.npz> is the Parametric Head's model: the body's expression space is the head's, so the app reuses the
# head's baked expression components and this file only stores which head vertex each body vertex follows.
#
# Reads the .npz as untrusted data: numpy with allow_pickle=False only. Deterministic (same input, same bytes).
#
# The sliders: the model is linear, so every measurement below (height, shoulder width, ...) is (to first order) a
# linear function of its unit-variance parameters z (61 skeletal, mapped to bone lengths by GNM's
# skeletal_pca_mapping, and 208 body, face and hand surface modes). A slider is the most likely z (the smallest) that
# changes its own measurement by one population standard deviation while the measurements it `holds` stay put.
# Body and face shape sliders are the mirror-symmetric principal variation of GNM's surface modes, as for the head.
#
# The file (little-endian, then zlib-compressed as a whole):
#   "SFGNMB01"
#   u32 vertexCount, u32 quadCount, u32 partCount, u32 jointCount, u32 twistCount, u32 componentCount
#   per part: u8 nameLength, name bytes, u32 firstVertex, u32 vertexCount, u32 firstQuad, u32 quadCount
#   i16 template[vertexCount][3]            0.01 cm
#   u16 quads[quadCount][4]                 global vertex indices, counter-clockwise seen from outside
#   u16 uvs[quadCount][4][2]                per quad corner, 0..65535 = 0..1 inside its tile
#   u8  tile[quadCount]                     UDIM column (0 = 1001)
#   u16 mirror[vertexCount]
#   u8  colour[vertexCount][3]              sRGB
#   u16 headVertex[vertexCount]             the Parametric Head vertex whose expression it takes (0xFFFF none)
#   per joint: u8 nameLength, name, i16 parent (-1 root), f32 position[3] (cm)
#   per twist helper: u16 joint, u16 driver, f32 scale, f32 axis[3]
#   u8  skinJoint[4][vertexCount] (jointCount + i = twist helper i), u8 skinWeight[4][vertexCount]
#   per component: u8 nameLength, name, i16 x[V], i16 y[V], i16 z[V] (0.002 cm per +1), f32 joint[jointCount][3]
import sys
import zlib
from pathlib import Path

sys.path.append(str(Path(__file__).resolve().parent))  # (python -I drops the script's own folder)
import numpy as np

import bake_gnm_head as head_bake

PARTS = [("Body", ("skin",)), ("Left Eye", ("left_eye",)), ("Right Eye", ("right_eye",)),
         ("Teeth", ("upper_teeth_and_gums", "lower_teeth_and_gums")), ("Tongue", ("tongue",))]
CM = head_bake.CM
# Sliders: name, its measurement, the measurements it holds still. The panel shows the first seven, the rest are
# behind "More sliders".
SLIDERS = [("Height", "height", []),
           ("Build", "build", ["height"]),
           ("Shoulders", "shoulders", ["height", "hips", "build"]),
           ("Hips", "hips", ["height", "shoulders", "build"]),
           ("Limb Length", "limbs", ["height"]),
           ("Head Size", "head", ["height"]),
           ("Hands", "hands", ["height", "arms"]),
           ("Waist", "waist", ["height", "shoulders", "hips"]),
           ("Arm Length", "arms", ["height", "legs"]),
           ("Leg Length", "legs", ["height", "arms"]),
           ("Neck Length", "neck", ["height", "head"]),
           ("Feet", "feet", ["height", "legs"])]
# A slider is at most this far from the average per +1 (the size of z): beyond it a held measurement would take an
# unlikely body to move by a whole standard deviation. GAIN: head and hands vary little, so their sliders go further.
MAX_LATENT = 1.5
GAIN = {"Head Size": 1.6, "Hands": 1.3, "Feet": 0.8}
BODY_SHAPES = 12
FACE_SHAPES = 12


def load(path):
    z = np.load(path, allow_pickle=False)
    need = ["variant", "template_vertex_positions", "template_joint_positions", "vertex_identity_basis",
            "joint_identity_basis", "identity_names", "expression_basis", "expression_names", "joint_names",
            "joint_parent_indices", "skinning_weights", "quads", "quad_uvs", "vertex_group_names", "vertex_groups",
            "mirror_indices", "skeletal_pca_mapping", "deformation_rig/joint_names",
            "deformation_rig/skinning_weights", "deformation_rig/control_joint_indices",
            "deformation_rig/twist_driver_indices", "deformation_rig/twist_fractions"]
    missing = [k for k in need if k not in z.files]
    if missing or str(z["variant"]) != "body":
        sys.exit("not a GNM body model (missing " + ", ".join(missing) + ")")
    return {k: z[k] for k in need}


def measurements(m):
    """{name: (modes,)}: the change of each measurement (cm) per unit of each identity parameter."""
    names = [str(n) for n in m["vertex_group_names"]]
    jn = [str(n) for n in m["joint_names"]]
    g = lambda n: m["vertex_groups"][names.index(n)] > 0.5
    w = m["skinning_weights"].astype(np.float64)
    on = lambda *joints: w[[i for i, n in enumerate(jn) if n in joints or
                            any(n.startswith(j[:-1]) for j in joints if j.endswith("*"))]].sum(0)
    t = m["template_vertex_positions"].astype(np.float64) * CM
    J = m["template_joint_positions"].astype(np.float64) * CM
    B = m["vertex_identity_basis"].astype(np.float64) * CM  # (modes, V, 3)
    JB = m["joint_identity_basis"].astype(np.float64) * CM  # (modes, J, 3)
    skin = np.flatnonzero(g("skin") & ~g("mouth_sock"))
    out = {}

    def between(a, b):  # the distance between two joints, linearised
        a, b = jn.index(a), jn.index(b)
        d = J[b] - J[a]
        return (JB[:, b] - JB[:, a]) @ (d / np.linalg.norm(d))

    out["height"] = B[:, skin[np.argmax(t[skin, 1])], 1] - B[:, skin[np.argmin(t[skin, 1])], 1]

    def width(weight, level, tall=2.0):
        band = skin[(np.abs(t[skin, 1] - level) < tall) & (weight[skin] > 0.9)]
        hi, lo = band[np.argsort(t[band, 0])[-6:]], band[np.argsort(t[band, 0])[:6]]
        return B[:, hi, 0].mean(1) - B[:, lo, 0].mean(1)

    out["shoulders"] = width(on("spine_2", "spine_3", "neck", "left_shoulder", "right_shoulder", "left_arm",
                                "right_arm"), J[jn.index("left_arm"), 1])
    out["hips"] = width(on("hips", "spine_1", "left_leg", "right_leg"), J[jn.index("left_leg"), 1], 3.0)

    def girth(joint_a, joint_b, along, weight):
        """The mean radius of the skin around the bone a-b at `along` of the way, linearised: the surface's move away
        from the (moving) bone, along the direction from the bone."""
        a, b = jn.index(joint_a), jn.index(joint_b)
        axis = J[b] - J[a]
        length = np.linalg.norm(axis)
        axis = axis / length
        s = (t[skin] - J[a]) @ axis / length
        ring = skin[(np.abs(s - along) < 2.5 / length) & (weight[skin] > 0.8)]
        s = (t[ring] - J[a]) @ axis / length
        radial = t[ring] - J[a] - np.outer(s * length, axis)
        radial /= np.linalg.norm(radial, axis=1, keepdims=True)
        bone = JB[:, a][:, None, :] * (1 - s)[None, :, None] + JB[:, b][:, None, :] * s[None, :, None]
        return np.einsum("kvc,vc->k", B[:, ring] - bone, radial) / len(ring)

    torso = on("hips", "spine_1", "spine_2", "spine_3")
    out["waist"] = girth("spine_1", "spine_2", 0.3, torso)
    rings = [out["waist"], girth("hips", "spine_1", 0.2, on("hips", "spine_1", "left_leg", "right_leg")),
             girth("spine_2", "spine_3", 0.8, torso)]
    for side in ("left", "right"):
        rings += [girth(f"{side}_arm", f"{side}_elbow", 0.5, on(f"{side}_arm", f"{side}_elbow")),
                  girth(f"{side}_elbow", f"{side}_hand", 0.35, on(f"{side}_elbow", f"{side}_arm", f"{side}_hand")),
                  girth(f"{side}_leg", f"{side}_knee", 0.5, on(f"{side}_leg", f"{side}_knee")),
                  girth(f"{side}_knee", f"{side}_foot", 0.3, on(f"{side}_knee", f"{side}_leg", f"{side}_foot"))]
    out["build"] = np.mean(rings, axis=0)
    out["arms"] = 0.5 * sum(between(f"{s}_arm", f"{s}_elbow") + between(f"{s}_elbow", f"{s}_hand")
                            for s in ("left", "right"))
    out["legs"] = 0.5 * sum(between(f"{s}_leg", f"{s}_knee") + between(f"{s}_knee", f"{s}_foot")
                            for s in ("left", "right"))
    out["limbs"] = 0.5 * (out["arms"] + out["legs"])
    out["neck"] = between("neck", "head")

    def size(verts, joint=None):  # the mean distance of `verts` from their middle (or a joint), linearised
        centre = t[verts].mean(0) if joint is None else J[jn.index(joint)]
        move = B[:, verts].mean(1) if joint is None else JB[:, jn.index(joint)]
        r = t[verts] - centre
        r /= np.linalg.norm(r, axis=1, keepdims=True)
        return np.einsum("kvc,vc->k", B[:, verts] - move[:, None, :], r) / len(verts)

    out["head"] = size(skin[(on("head", "left_eye", "right_eye")[skin] > 0.9)])
    out["hands"] = 0.5 * sum(size(skin[on(f"{s}_hand*")[skin] > 0.9], f"{s}_hand") for s in ("left", "right"))
    out["feet"] = 0.5 * sum(size(skin[on(f"{s}_foot", f"{s}_toe_base")[skin] > 0.9], f"{s}_foot")
                            for s in ("left", "right"))
    return out


def directions(m):
    """[(name, identity[352])] for every slider, and the latent space's pieces for the error report."""
    names = [str(n) for n in m["identity_names"]]
    pick = lambda p: [i for i, n in enumerate(names) if n.startswith(p)]
    skel, body, face, hand = pick("skel_"), pick("body_"), pick("face_"), pick("hand_")
    used = skel + body + face + hand
    W = np.eye(len(used))  # latent z -> identity of `used`: identity[skel] = z[skel] @ mapping
    W[:len(skel), :len(skel)] = m["skeletal_pca_mapping"].astype(np.float64)

    def identity(z):
        out = np.zeros(len(names))
        out[used] = z @ W
        return out

    meas = measurements(m)
    A = {k: W @ v[used] for k, v in meas.items()}  # measurement = A[k] . z
    out, report = [], []
    for name, what, hold in SLIDERS:
        C = np.array([A[what]] + [A[h] for h in hold])
        d = np.zeros(len(C))
        d[0] = np.linalg.norm(A[what])
        z = C.T @ np.linalg.solve(C @ C.T, d)
        k = min(1.0, MAX_LATENT / np.linalg.norm(z)) * GAIN.get(name, 1.0)
        out.append((name, identity(z * k)))
        report.append((name, d[0] * k, float(np.linalg.norm(z * k))))
    return out, report, identity, used


def bake(m, head_path):
    m = head_bake.add_caps(dict(m), PARTS, per_vertex=("skinning_weights", "deformation_rig/skinning_weights"))
    names = [str(n) for n in m["vertex_group_names"]]
    groups = m["vertex_groups"]
    g = lambda n: groups[names.index(n)] > 0.5
    order, parts, quads, uvs, tiles = [], [], [], [], []
    all_quads = m["quads"]
    eye_in, eye_left = g("eye_interiors"), g("left_eye")
    for label, group in PARTS:
        inside = np.any([g(x) for x in group], axis=0)
        idx = np.flatnonzero(inside)
        q = np.flatnonzero(np.all(inside[all_quads], axis=1))
        if np.any(np.any(inside[all_quads], axis=1) & ~np.all(inside[all_quads], axis=1)):
            sys.exit(f"group {group} has quads that cross its border")
        parts.append((label, len(order), len(idx), len(quads), len(q)))
        order.extend(idx.tolist())
        quads.extend(all_quads[q].tolist())
        uvs.extend(m["quad_uvs"][q].tolist())
        # GNM's own UDIM layout (README_BODY.md): 1001 skin, 1002-1005 the eyes' shells, 1006 teeth, 1007 tongue.
        for f in all_quads[q]:
            if "eye" in group[0]:
                tiles.append((1 if eye_left[f].all() else 3) + (0 if eye_in[f].all() else 1))
            else:
                tiles.append({"skin": 0, "upper_teeth_and_gums": 5, "tongue": 6}[group[0]])
    order = np.array(order)
    remap = np.full(len(m["template_vertex_positions"]), -1, dtype=np.int64)
    remap[order] = np.arange(len(order))
    quads = remap[np.array(quads)]
    assert quads.min() >= 0 and len(order) < 0xFFFF
    mirror = remap[m["mirror_indices"][order]]
    assert mirror.min() >= 0
    flip = np.array([-1.0, 1.0, 1.0])
    raw = m["template_vertex_positions"][order].astype(np.float64) * CM
    t = 0.5 * (raw + raw[mirror] * flip)  # exactly symmetric
    t[mirror == np.arange(len(t)), 0] = 0.0

    jn = [str(n) for n in m["joint_names"]]
    swap = lambda n: n.replace("left_", "#").replace("right_", "left_").replace("#", "right_")
    jmirror = np.array([jn.index(swap(n)) for n in jn])
    J = m["template_joint_positions"].astype(np.float64) * CM
    J = 0.5 * (J + J[jmirror] * flip)
    parents = m["joint_parent_indices"].astype(np.int64)
    assert parents[0] < 0 and all(0 <= p < i for i, p in enumerate(parents) if i)

    # The twist rig: a deformation joint with a driver is a hidden helper (also the upper arms and thighs themselves,
    # which lose their own twist there); its weights are numbered after the 64 joints. Each follows its control joint,
    # turned about that joint's bone by (fraction, less 1 when it drives itself) times the driver's twist.
    ctrl, driver = m["deformation_rig/control_joint_indices"], m["deformation_rig/twist_driver_indices"]
    fraction = m["deformation_rig/twist_fractions"].astype(np.float64)
    rig_w = m["deformation_rig/skinning_weights"]
    nj = len(jn)
    columns = [rig_w[d] if driver[d] < 0 else np.zeros(rig_w.shape[1]) for d in range(nj)]
    twists = []
    for d in range(len(ctrl)):
        if driver[d] < 0:
            assert d < nj
            continue
        child = [i for i, p in enumerate(parents) if p == ctrl[d]]
        assert len(child) == 1, "a twisted joint with one child"
        axis = J[child[0]] - J[ctrl[d]]
        twists.append((int(ctrl[d]), int(driver[d]), fraction[d] - (driver[d] == ctrl[d]), axis / np.linalg.norm(axis)))
        columns.append(rig_w[d])

    # Skin weights: the 4 heaviest, as bytes that sum to 255.
    w = np.stack(columns)[:, order].T.astype(np.float64)
    top = np.argsort(-w, axis=1, kind="stable")[:, :4]
    wt = np.clip(np.take_along_axis(w, top, 1), 0.0, None)
    wt = np.round(wt / wt.sum(1, keepdims=True) * 255.0)
    wt[:, 0] += 255.0 - wt.sum(1)

    # Each body vertex's Parametric Head vertex: the one whose expression components are the same (the caps' the
    # nearest). The head's components are made here exactly as its bake makes them.
    head = head_bake.load(head_path)
    baked_head = head_bake.bake(dict(head))
    hcomps, hproj = baked_head[5], baked_head[9]
    hx = np.stack([b for name, b in hcomps[head_bake.IDENTITY_COUNT:]], axis=1).reshape(len(hcomps[0][1]), -1)
    ex = m["expression_basis"][:, order].astype(np.float64) * CM
    enames = [str(n) for n in m["expression_names"]]
    lower = ex[[i for i, n in enumerate(enames) if n.startswith("lower_face_region_")]]
    mouth = np.einsum("km,mvc->kvc", hproj["mouth"], lower)
    eyes = ex[[enames.index(n) for n in head_bake.EYES]]
    bx = np.concatenate([mouth, eyes]).transpose(1, 0, 2).reshape(len(order), -1)
    head_map = np.full(len(order), 0xFFFF, dtype=np.int64)
    moving = np.flatnonzero(np.abs(bx).max(1) > 1e-4)
    worst = 0.0
    for i in range(0, len(moving), 1000):
        rows = moving[i:i + 1000]
        d = (bx[rows] ** 2).sum(1)[:, None] + (hx ** 2).sum(1)[None, :] - 2.0 * bx[rows] @ hx.T
        head_map[rows] = d.argmin(1)
        worst = max(worst, float(np.abs(bx[rows] - hx[head_map[rows]]).max()))

    colours = head_bake.colours(m, order, t)
    sliders, report, identity, used = directions(load_original(m))
    B = m["vertex_identity_basis"][:, order].astype(np.float64) * CM
    JB = m["joint_identity_basis"].astype(np.float64) * CM

    def symmetric(v, mir):
        return 0.5 * (v + v[..., mir, :] * flip)

    comps = []
    for name, ident in sliders:
        comps.append((name, symmetric(np.einsum("k,kvc->vc", ident, B), mirror),
                      symmetric(np.einsum("k,kjc->jc", ident, JB), jmirror), ident))
    inames = [str(n) for n in m["identity_names"]]
    for prefix, label, count in (("body_", "Body Shape", BODY_SHAPES), ("face_", "Face Shape", FACE_SHAPES)):
        modes = [i for i, n in enumerate(inames) if n.startswith(prefix)]
        shapes, proj = head_bake.symmetric_pca(B[modes], mirror, count, label)
        for k, (_, c) in enumerate(shapes):
            ident = np.zeros(len(inames))
            ident[modes] = proj[k]
            comps.append((f"{label} {k + 1}", c, symmetric(np.einsum("k,kjc->jc", ident, JB), jmirror), ident))
    return dict(parts=parts, t=t, quads=quads, uvs=np.array(uvs, dtype=np.float64), tiles=np.array(tiles),
                mirror=mirror, colours=colours, head_map=head_map, head_worst=worst, joints=jn, parents=parents,
                J=J, order=order, twists=twists, skin_joint=top, skin_weight=wt, comps=comps, report=report, B=B, JB=JB, jmirror=jmirror,
                identity=identity, used=used, cap_free=m)


def load_original(m):
    """The model's own (uncapped) vertex arrays, for measuring: the caps only added vertices at the end."""
    out = dict(m)
    n = out["n_original"] if "n_original" in out else 37105
    out["template_vertex_positions"] = m["template_vertex_positions"][:n]
    out["vertex_identity_basis"] = m["vertex_identity_basis"][:, :n]
    out["skinning_weights"] = m["skinning_weights"][:, :n]
    out["deformation_rig/skinning_weights"] = m["deformation_rig/skinning_weights"][:, :n]
    out["vertex_groups"] = m["vertex_groups"][:, :n]
    return out


TEMPLATE_STEP, SLIDER_STEP = 0.01, 0.002  # cm (fine enough that the face and hands stay within half a millimetre)


def quantised(cm, step=SLIDER_STEP):
    q = np.round(cm / step)
    assert np.abs(q).max() < 32767
    return q.astype("<i2")


def write(path, d):
    out = bytearray(b"SFGNMB01")
    nv, nq, nj = len(d["t"]), len(d["quads"]), len(d["joints"])
    out += np.array([nv, nq, len(d["parts"]), nj, len(d["twists"]), len(d["comps"])], "<u4").tobytes()

    def name(s):
        b = s.encode()
        return bytes([len(b)]) + b

    for label, v0, vn, q0, qn in d["parts"]:
        out += name(label) + np.array([v0, vn, q0, qn], "<u4").tobytes()
    out += quantised(d["t"], TEMPLATE_STEP).tobytes()
    out += d["quads"].astype("<u2").tobytes()
    assert d["uvs"].min() >= 0.0 and d["uvs"].max() <= 1.0
    out += np.round(d["uvs"] * 65535.0).astype("<u2").tobytes()
    out += d["tiles"].astype(np.uint8).tobytes()
    out += d["mirror"].astype("<u2").tobytes()
    out += d["colours"].astype(np.uint8).tobytes()
    out += d["head_map"].astype("<u2").tobytes()
    for j in range(nj):
        out += name(d["joints"][j]) + np.array([d["parents"][j]], "<i2").tobytes() + d["J"][j].astype("<f4").tobytes()
    for joint, drv, scale, axis in d["twists"]:
        out += np.array([joint, drv], "<u2").tobytes() + np.array([scale, *axis], "<f4").tobytes()
    out += np.ascontiguousarray(d["skin_joint"].T).astype(np.uint8).tobytes()
    out += np.ascontiguousarray(d["skin_weight"].T).astype(np.uint8).tobytes()
    for label, b, jb, _ in d["comps"]:
        out += name(label)
        out += np.ascontiguousarray(quantised(b).T).tobytes()
        out += jb.astype("<f4").tobytes()
    data = zlib.compress(bytes(out), 9)
    with open(path, "wb") as f:
        f.write(data)
    return len(out), len(data)


def google(d, weights):
    """GNM's own linear maths (float, the full model) at the sliders' identity parameters: vertices and joints in cm,
    made mirror-symmetric as the baked template is."""
    ident = sum(w * c[3] for w, c in zip(weights, d["comps"]))
    flip = np.array([-1.0, 1.0, 1.0])
    v = np.einsum("k,kvc->vc", ident, d["B"])
    j = np.einsum("k,kjc->jc", ident, d["JB"])
    return (d["t"] + 0.5 * (v + v[d["mirror"]] * flip), d["J"] + 0.5 * (j + j[d["jmirror"]] * flip))


def baked_positions(d, weights, baked):
    return quantised(d["t"], TEMPLATE_STEP) * TEMPLATE_STEP + sum(w * b for w, b in zip(weights, baked) if w != 0.0)


def errors(d):
    """The baked file against the float maths, in mm: one slider at a time at +-2, then random settings."""
    nv = len(d["t"])
    baked = [quantised(c[1]) * SLIDER_STEP for c in d["comps"]]
    rows = []

    def err(weights):
        got = baked_positions(d, weights, baked)
        e = np.linalg.norm(got - google(d, weights)[0], axis=1) * 10.0
        return float(np.sqrt((e ** 2).mean())), float(e.max())

    n = len(d["comps"])
    for i, (label, b, _, _) in enumerate(d["comps"][:len(SLIDERS)]):
        w = np.zeros(n)
        w[i] = 2.0
        rms, worst = err(w)
        rows.append((label, rms, worst, float(np.linalg.norm(b, axis=1).max()) * 20.0))
    rng = np.random.default_rng(1)
    sets = [err(np.clip(rng.standard_normal(n), -2, 2)) for _ in range(20)]
    rows.append(("20 random settings of every slider", float(np.mean([s[0] for s in sets])), max(s[1] for s in sets),
                 0.0))
    assert nv
    return rows


def regions(d):
    """{region: vertex mask} over the baked vertices, for the error report."""
    m = d["cap_free"]
    names = [str(n) for n in m["vertex_group_names"]]
    g = lambda n: m["vertex_groups"][names.index(n)][d["order"]] > 0.5
    head, hands = g("head"), g("left_hand") | g("right_hand")
    return {"face and head": head & g("skin"), "hands": hands, "eyes, teeth, tongue": ~g("skin"),
            "rest of the body": g("skin") & ~head & ~hands}


def region_errors(d):
    """The worst error (mm) per region over each slider at +-2 and 40 random settings."""
    n = len(d["comps"])
    baked = [quantised(c[1]) * SLIDER_STEP for c in d["comps"]]
    rng = np.random.default_rng(1)
    sets = [2.0 * np.eye(n)[i] for i in range(n)] + [np.clip(rng.standard_normal(n), -2, 2) for _ in range(40)]
    masks = regions(d)
    worst = {k: 0.0 for k in masks}
    for w in sets:
        got = baked_positions(d, w, baked)
        e = np.linalg.norm(got - google(d, w)[0], axis=1) * 10.0
        for k, mask in masks.items():
            worst[k] = max(worst[k], float(e[mask].max()))
    return worst


def coverage(d, count=30):
    """How close the kept sliders (all of them, least squares) get to random bodies of the full model, in mm."""
    rng = np.random.default_rng(2)
    X = np.stack([(c[1]).reshape(-1) for c in d["comps"]], axis=1)
    pinv = np.linalg.pinv(X)
    before, after = [], []
    for _ in range(count):
        ident = d["identity"](rng.standard_normal(len(d["used"])))
        v = np.einsum("k,kvc->vc", ident, d["B"])
        v = 0.5 * (v + v[d["mirror"]] * np.array([-1.0, 1.0, 1.0]))
        res = v.reshape(-1) - X @ (pinv @ v.reshape(-1))
        before.append(np.sqrt((v ** 2).sum(1).mean()))
        after.append(np.sqrt((res.reshape(-1, 3) ** 2).sum(1).mean()))
    return float(np.mean(before)) * 10.0, float(np.mean(after)) * 10.0


def fixture(path, d):
    """Reference positions from the float maths: the evaluator is checked against them on spread vertices and every
    joint; the tolerance is that parameter set's quantisation bound."""
    rng = np.random.default_rng(20261222)
    n = len(d["comps"])
    verts = np.linspace(0, len(d["t"]) - 1, 97).round().astype(int)
    sets = [np.zeros(n)] + [np.clip(rng.standard_normal(n), -2, 2) for _ in range(3)]
    lines = ["# Parametric Body reference (tools/gnm/bake_gnm_body.py): GNM's float maths at 4 slider settings.",
             "# set <i> <tolerance cm> <sliders...>, then v <vertex> <x y z> and j <joint> <x y z> (centimetres)"]
    for i, w in enumerate(sets):
        pos, joints = google(d, w)
        tol = 0.01 + np.sqrt(3.0) * 0.5 * (TEMPLATE_STEP + SLIDER_STEP * np.abs(w).sum())  # (rounding, at its worst)
        lines.append(f"set {i} {tol:.6g} " + " ".join(f"{x:.9g}" for x in w))
        lines += [f"v {v} {pos[v, 0]:.6f} {pos[v, 1]:.6f} {pos[v, 2]:.6f}" for v in verts]
        lines += [f"j {j} {p[0]:.6f} {p[1]:.6f} {p[2]:.6f}" for j, p in enumerate(joints)]
    with open(path, "w") as f:
        f.write("\n".join(lines) + "\n")


def main():
    if len(sys.argv) not in (4, 5):
        sys.exit("usage: bake_gnm_body.py <gnm_body.npz> <gnm_head.npz> <out.bin.z> [<reference fixture.txt>]")
    d = bake(load(sys.argv[1]), sys.argv[2])
    raw, packed = write(sys.argv[3], d)
    print(f"{len(d['t'])} vertices, {len(d['quads'])} quads, {len(d['comps'])} sliders: {raw} bytes, {packed} compressed")
    print(f"head expression map: worst difference {d['head_worst'] * 10:.3f} mm per unit")
    print("slider: measurement change per +1 (cm), latent size per +1")
    for name, step, z in d["report"]:
        print(f"  {name:12s} {step:6.2f} cm  |z| {z:5.2f}")
    print("error against the float model (mm): rms, max, (largest move at +2)")
    for name, rms, worst, move in errors(d):
        print(f"  {name:36s} {rms:6.3f} {worst:6.3f}   ({move:.0f})")
    print("worst error by region (mm):", ", ".join(f"{k} {v:.3f}" for k, v in region_errors(d).items()))
    before, after = coverage(d)
    print(f"random bodies of the full model: {before:.1f} mm rms from the template, {after:.1f} mm from the sliders' best")
    if len(sys.argv) == 5:
        fixture(sys.argv[4], d)


if __name__ == "__main__":
    main()
