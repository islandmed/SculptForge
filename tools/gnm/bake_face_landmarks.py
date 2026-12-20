#!/usr/bin/env python3
# SculptForge - open source digital sculpting
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Writes assets/gnm/face-landmarks.tsv, the table the face fitter (src/core/FaceFit.h) reads: for each of the 729
# dense face points of Google's GLR v4 landmark model (Apache License 2.0), the Parametric Head vertex it sits on and
# a calibration (where the landmark model really puts that point on a head, learned once from synthetic renders of
# GNM heads with known shape: an offset in cm and a sigma multiplier), for the small and the large landmark model.
#
#   python3 -I bake_face_landmarks.py <gnm_head.npz> <glr metadata.json> <calib small> <calib large> <out.tsv>
#
# Untrusted inputs: numpy with allow_pickle=False, json only. The vertex is stored as (Part, position in that Part's
# run of GNM vertices), so the table survives the baker's cap vertices (they come after a Part's GNM vertices);
# the program adds the Part's first vertex. A calibration file has 729 lines "dx dy dz sigmaScale" (model frame, cm).
import json
import os
import sys

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import bake_gnm_head as bake  # noqa: E402


def calib(path):
    rows = [list(map(float, line.split())) for line in open(path) if line.strip()]
    a = np.array(rows)
    if a.shape != (729, 4) or not np.all(np.isfinite(a)) or np.abs(a[:, :3]).max() > 5.0 or a[:, 3].min() <= 0:
        sys.exit(f"{path}: not a 729-line calibration")
    return a


def main():
    if len(sys.argv) != 6:
        sys.exit(__doc__ or "usage: bake_face_landmarks.py <gnm_head.npz> <metadata.json> <small> <large> <out.tsv>")
    m = bake.load(sys.argv[1])
    with open(sys.argv[2]) as f:
        meta = json.load(f)
    glr = [int(i) for i in meta["signatures"][0]["tasks"][0]["landmarks"]["landmark_indices"]]
    if len(glr) != 729:
        sys.exit("expected 729 landmarks")
    small, large = calib(sys.argv[3]), calib(sys.argv[4])
    names = [str(n) for n in m["vertex_group_names"]]
    groups = m["vertex_groups"]
    where = {}
    for p, (_, group) in enumerate(bake.PARTS):
        inside = np.any([groups[names.index(g)] > 0.5 for g in group], axis=0)
        for pos, v in enumerate(np.flatnonzero(inside)):
            where[int(v)] = (p, pos)
    mask, eyes = groups[names.index("hockey_mask")] > 0.5, groups[names.index("eyes")] > 0.5
    # Check against the real bake: the baked template at (Part first vertex + position) is the GNM vertex.
    parts, t, *_ = bake.bake(m)
    gt = m["template_vertex_positions"].astype(np.float64) * bake.CM
    shift = np.median(np.array([t[parts[where[v][0]][1] + where[v][1]] - gt[v] for v in glr if v in where]), axis=0)
    worst = max(np.linalg.norm(t[parts[where[v][0]][1] + where[v][1]] - gt[v] - shift) for v in glr if v in where)
    if worst > 0.15:  # cm; the baker symmetrises the template (moves a point up to ~0.7 mm)
        sys.exit(f"vertex mapping check failed ({worst:.3f} cm)")
    out = ["# SculptForge face landmark table (tools/gnm/bake_face_landmarks.py). Google GLR v4 landmark i -> "
           "Parametric Head vertex; calibration per landmark model (cm, model frame; sigma multiplier).",
           "# i\tpart\tpos\tflags\tsmall_dx\tsmall_dy\tsmall_dz\tsmall_sigma\tlarge_dx\tlarge_dy\tlarge_dz\tlarge_sigma"]
    for i, v in enumerate(glr):
        p, pos = where.get(v, (-1, -1))
        flags = int(mask[v]) | 2 * int(eyes[v])  # 1 front face, 2 eyeball (moves with gaze)
        cells = [i, p, pos, flags] + [f"{x:.4f}" for x in small[i]] + [f"{x:.4f}" for x in large[i]]
        out.append("\t".join(map(str, cells)))
    with open(sys.argv[5], "w") as f:
        f.write("\n".join(out) + "\n")
    print(f"729 landmarks, {sum(1 for v in glr if v in where)} on kept vertices, mapping check {worst * 10:.3f} mm")


if __name__ == "__main__":
    main()
