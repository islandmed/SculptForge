#!/usr/bin/env python3
# SculptForge - open source digital sculpting
# SPDX-License-Identifier: GPL-3.0-or-later
"""Writes a skinned glTF binary (.glb: one skin, its meshes) as a text UsdSkel layer (.usda), with the Python standard
library only. Used to make tests/data/rigged_figure.usda from the Khronos sample "RiggedFigure" (CC-BY 4.0, Cesium; see
tests/data/CREDITS.md): an independent rig to test the UsdSkel reader (io/UsdIO.cpp) against.

    python3 -I tools/usdskel/gltf_to_usdskel.py in.glb out.usda

glTF skins: p = sum_j w_j * world_j * inverseBind_j * p. UsdSkel: p = sum_j w_j * skel_j * inverse(bind_j) * geomBind * p,
so bindTransforms = inverse(inverseBindMatrices), the Skeleton at the scene's origin and geomBindTransform the identity.
Joints are written parents first (UsdSkel's order); restTransforms are the joint nodes' own transforms (a root's
includes its non-joint ancestors)."""
import json
import re
import struct
import sys

COMPONENTS = {5120: ("b", 1), 5121: ("B", 1), 5122: ("h", 2), 5123: ("H", 2), 5125: ("I", 4), 5126: ("f", 4)}
WIDTH = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4, "MAT4": 16}


def read_glb(path):
    data = open(path, "rb").read()
    magic, version, length = struct.unpack_from("<4sII", data, 0)
    if magic != b"glTF" or version != 2:
        sys.exit("not a glTF 2 binary")
    at, doc, binary = 12, None, b""
    while at + 8 <= min(length, len(data)):
        size, kind = struct.unpack_from("<I4s", data, at)
        chunk = data[at + 8:at + 8 + size]
        if kind == b"JSON":
            doc = json.loads(chunk)
        elif kind == b"BIN\x00":
            binary = chunk
        at += 8 + size
    return doc, binary


def accessor(doc, binary, index):
    a = doc["accessors"][index]
    view = doc["bufferViews"][a["bufferView"]]
    fmt, size = COMPONENTS[a["componentType"]]
    width = WIDTH[a["type"]]
    stride = view.get("byteStride", size * width)
    base = view.get("byteOffset", 0) + a.get("byteOffset", 0)
    return [list(struct.unpack_from("<" + fmt * width, binary, base + i * stride)) for i in range(a["count"])]


def mat_mul(a, b):
    return [[sum(a[r][k] * b[k][c] for k in range(4)) for c in range(4)] for r in range(4)]


def column_major(m16):  # glTF's 16 numbers -> rows
    return [[m16[c * 4 + r] for c in range(4)] for r in range(4)]


def inverse(m):
    # Gauss-Jordan on a 4x4 (joint matrices are affine and invertible).
    a = [row[:] + [1.0 if r == c else 0.0 for c in range(4)] for r, row in enumerate(m)]
    for c in range(4):
        p = max(range(c, 4), key=lambda r: abs(a[r][c]))
        a[c], a[p] = a[p], a[c]
        d = a[c][c]
        a[c] = [v / d for v in a[c]]
        for r in range(4):
            if r != c:
                f = a[r][c]
                a[r] = [v - f * w for v, w in zip(a[r], a[c])]
    return [row[4:] for row in a]


def node_matrix(node):
    if "matrix" in node:
        return column_major(node["matrix"])
    tx, ty, tz = node.get("translation", [0, 0, 0])
    x, y, z, w = node.get("rotation", [0, 0, 0, 1])
    sx, sy, sz = node.get("scale", [1, 1, 1])
    r = [[1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)],
         [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)],
         [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)]]
    return [[r[0][0] * sx, r[0][1] * sy, r[0][2] * sz, tx], [r[1][0] * sx, r[1][1] * sy, r[1][2] * sz, ty],
            [r[2][0] * sx, r[2][1] * sy, r[2][2] * sz, tz], [0, 0, 0, 1]]


def usd_matrix(m):  # USD writes row vectors: the transpose, row by row
    return "(" + ", ".join("(" + ", ".join("%.9g" % m[r][c] for r in range(4)) + ")" for c in range(4)) + ")"


def ident(name, fallback):
    s = re.sub(r"[^A-Za-z0-9_]", "_", name or fallback)
    return s if s and not s[0].isdigit() else "_" + s


def main():
    doc, binary = read_glb(sys.argv[1])
    nodes = doc["nodes"]
    parent = {}
    for i, n in enumerate(nodes):
        for c in n.get("children", []):
            parent[c] = i

    def world(i):
        m = node_matrix(nodes[i])
        while i in parent:
            i = parent[i]
            m = mat_mul(node_matrix(nodes[i]), m)
        return m

    skin = doc["skins"][0]
    joints = skin["joints"]
    ibm = [column_major(m) for m in accessor(doc, binary, skin["inverseBindMatrices"])]
    in_skin = set(joints)

    def joint_parent(n):
        p = parent.get(n)
        while p is not None and p not in in_skin:
            p = parent.get(p)
        return p

    # Parents first; each joint's path is its joint ancestors' names.
    order, placed = [], set()
    while len(order) < len(joints):
        for n in joints:
            if n not in placed and (joint_parent(n) is None or joint_parent(n) in placed):
                order.append(n)
                placed.add(n)
    names, used = {}, set()
    for n in order:
        base = ident(nodes[n].get("name"), "joint%d" % n)
        name, k = base, 2
        while name in used:
            name, k = "%s_%d" % (base, k), k + 1
        used.add(name)
        names[n] = name
    paths = {}
    for n in order:
        p = joint_parent(n)
        paths[n] = names[n] if p is None else paths[p] + "/" + names[n]
    new_index = {n: i for i, n in enumerate(order)}
    old_slot = {n: i for i, n in enumerate(joints)}
    binds = [inverse(ibm[old_slot[n]]) for n in order]
    rests = [world(n) if joint_parent(n) is None else node_matrix(nodes[n]) for n in order]

    out = ['#usda 1.0\n(\n    defaultPrim = "Figure"\n    metersPerUnit = 1\n    upAxis = "Y"\n)\n\n'
           'def SkelRoot "Figure"\n{\n    def Skeleton "Skeleton"\n    {\n']
    out.append("        uniform token[] joints = [%s]\n" % ", ".join('"%s"' % paths[n] for n in order))
    out.append("        uniform matrix4d[] bindTransforms = [%s]\n" % ", ".join(usd_matrix(m) for m in binds))
    out.append("        uniform matrix4d[] restTransforms = [%s]\n    }\n" % ", ".join(usd_matrix(m) for m in rests))
    meshes = [i for i, n in enumerate(nodes) if "mesh" in n and n.get("skin", -1) == 0]
    for k, ni in enumerate(meshes):
        for pi, prim in enumerate(doc["meshes"][nodes[ni]["mesh"]]["primitives"]):
            attrs = prim["attributes"]
            pts = accessor(doc, binary, attrs["POSITION"])
            ji = accessor(doc, binary, attrs["JOINTS_0"])
            jw = accessor(doc, binary, attrs["WEIGHTS_0"])
            idx = [i[0] for i in accessor(doc, binary, prim["indices"])] if "indices" in prim else list(range(len(pts)))
            name = ident(nodes[ni].get("name"), "Mesh") + ("_%d" % pi if pi else "")
            out.append('\n    def Mesh "%s" (\n        prepend apiSchemas = ["SkelBindingAPI"]\n    )\n    {\n' % name)
            out.append("        int[] faceVertexCounts = [%s]\n" % ", ".join(["3"] * (len(idx) // 3)))
            out.append("        int[] faceVertexIndices = [%s]\n" % ", ".join(str(i) for i in idx))
            out.append("        point3f[] points = [%s]\n" % ", ".join("(%.7g, %.7g, %.7g)" % tuple(p) for p in pts))
            out.append("        int[] primvars:skel:jointIndices = [%s] (\n            elementSize = 4\n"
                       '            interpolation = "vertex"\n        )\n' %
                       ", ".join(str(new_index[joints[j]]) for row in ji for j in row))
            out.append("        float[] primvars:skel:jointWeights = [%s] (\n            elementSize = 4\n"
                       '            interpolation = "vertex"\n        )\n' % ", ".join("%.7g" % w for row in jw for w in row))
            out.append("        matrix4d primvars:skel:geomBindTransform = ((1, 0, 0, 0), (0, 1, 0, 0), (0, 0, 1, 0), (0, 0, 0, 1))\n")
            out.append("        rel skel:skeleton = </Figure/Skeleton>\n    }\n")
    out.append("}\n")
    open(sys.argv[2], "w").write("".join(out))


if __name__ == "__main__":
    main()
