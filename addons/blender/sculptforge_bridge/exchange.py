# SculptForge bridge for Blender - exchange with SculptForge
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Everything here works without bpy, so it can be tested with plain Python and numpy
# (tests/blender/test_exchange.py). The add-on (__init__.py) moves data between these arrays and
# Blender meshes.
#
# The two programs share a per-user folder (docs/blender.md):
#   <root>/to_sculptforge/manifest.json + r<rev>_<k>.<ext>   written here
#   <root>/to_blender/manifest.json     + r<rev>_<k>.<ext>   written by SculptForge
#   <root>/app.json    where SculptForge is installed (it writes this when it starts)
#   <root>/alive.json  SculptForge's heartbeat (pid, time), rewritten every 2 s while it runs
# Meshes travel as Bridge files, which SculptForge reads and writes already. The Bridge layout and
# the axis convention follow GoB (github.com/JoseConseco/GoB, GPL), the Blender Bridge add-on by Daniel
# Grauer, JoseConseco and contributors: many thanks to them.

import glob
import json
import os
import shutil
import struct
import subprocess
import sys
import time

import numpy as np

FORMAT = "sculptforge-bridge"
VERSION = 1       # what this add-on writes
READ_VERSION = 2  # the newest it reads: 2 is a send that places objects by matrix_world (moved Parts, linked copies),
                  # which add-ons before 1.3.0 would stack at the origin, so they refuse it with "update the add-on"
NO_INDEX = 0xFFFFFFFF
HEARTBEAT_SECONDS = 6.0  # SculptForge rewrites alive.json every 2 s

# --------------------------------------------------------------------------------------------------
# Folder and manifest
# --------------------------------------------------------------------------------------------------


def default_root():
    """The exchange folder SculptForge uses: <its user data folder>/blender."""
    custom = os.environ.get("SCULPTFORGE_BLENDER_EXCHANGE")
    if custom:
        return custom
    if sys.platform == "win32":
        base = os.environ.get("APPDATA") or os.path.join(os.path.expanduser("~"), "AppData", "Roaming")
        return os.path.join(base, "SculptForge", "SculptForge", "blender")
    if sys.platform == "darwin":
        return os.path.expanduser("~/Library/Application Support/SculptForge/SculptForge/blender")
    xdg = os.environ.get("XDG_DATA_HOME") or os.path.expanduser("~/.local/share")
    return os.path.join(xdg, "SculptForge", "SculptForge", "blender")


def inbox(root):
    """Where SculptForge writes for Blender."""
    return os.path.join(root, "to_blender")


def outbox(root):
    """Where Blender writes for SculptForge."""
    return os.path.join(root, "to_sculptforge")


def manifest_path(folder):
    return os.path.join(folder, "manifest.json")


def file_time(path):
    try:
        return os.stat(path).st_mtime_ns
    except OSError:
        return 0


def plain_file_name(name):
    """True for a plain file name in the same folder (SculptForge's plainFileName: no separators, no drive, no '..')."""
    return (isinstance(name, str) and bool(name) and os.path.basename(name) == name and name not in (".", "..")
            and "/" not in name and "\\" not in name and ":" not in name and "\0" not in name)


def read_manifest(folder):
    """The manifest in `folder` as a dict, or None when there is none. Raises ValueError when it is bad."""
    try:
        with open(manifest_path(folder), "rb") as f:
            data = json.loads(f.read().decode("utf-8"))
    except FileNotFoundError:
        return None
    except (OSError, UnicodeDecodeError, json.JSONDecodeError) as e:
        raise ValueError("Cannot read the bridge manifest: %s" % e)
    if not isinstance(data, dict) or data.get("format") != FORMAT:
        raise ValueError("Not a SculptForge bridge manifest")
    if data.get("version", 1) > READ_VERSION:
        raise ValueError("The manifest is from a newer SculptForge; update the add-on")
    for obj in data.get("objects", []) + data.get("splats", []):
        names = [obj.get("file", "")]
        names += [obj.get(k) for k in ("shapes",) if obj.get(k)]
        multires = obj.get("multires")
        if multires:
            if not isinstance(multires, dict):
                raise ValueError("The manifest has a bad multires entry")
            names += [multires.get("top", ""), multires.get("pure", "")]
        for name in names:
            if not plain_file_name(name):
                raise ValueError("The manifest names a bad file: %r" % (name,))
    return data


def revision(folder):
    try:
        m = read_manifest(folder)
    except ValueError:
        return -1
    return -1 if m is None else int(m.get("revision", 0))


def _write_atomically(path, data):
    tmp = path + ".tmp"
    with open(tmp, "wb") as f:
        f.write(data)
    os.replace(tmp, path)


def write_manifest(folder, objects, sender_version="", splats=None, addon_version=""):
    """Writes manifest.json for `objects` (dicts with name, file and optionally matrix_world as 4 rows) with
    the next revision, then removes the files of earlier sends. `splats`: the same for Gaussian splat objects
    (PLY files), in their own key so that older readers skip them. Returns the revision."""
    splats = splats or []
    os.makedirs(folder, exist_ok=True)
    rev = max(revision(folder), 0) + 1
    manifest = {
        "format": FORMAT,
        "version": VERSION,
        "revision": rev,
        "sender": "blender",
        "sender_version": sender_version,
        "addon_version": addon_version,
        "time": time.time(),
        "objects": objects,
    }
    if splats:
        manifest["splats"] = splats
    _write_atomically(manifest_path(folder), json.dumps(manifest, indent=2).encode("utf-8"))
    keep = {o["file"] for o in objects + splats}
    for path in glob.glob(os.path.join(folder, "r*_*")):
        if os.path.basename(path) not in keep and not os.path.basename(path).startswith("r%d_" % rev):
            try:
                os.remove(path)
            except OSError:
                pass  # still open on Windows: the next send tries again
    return rev


def next_file_prefix(folder):
    """File name prefix of the next send (r<revision>_), so files never overwrite ones still being read."""
    return "r%d_" % (max(revision(folder), 0) + 1)


# --------------------------------------------------------------------------------------------------
# Axes: Blender is Z-up, Bridge files Y-down. GoB maps Bridge (x, y, z) to Blender (x, z, -y).
# SculptForge reads Bridge as Y-up (x, -y, -z), so Blender (x, y, z) arrives as (x, z, -y): metres both.
# --------------------------------------------------------------------------------------------------


def blender_to_bridge(co):
    co = np.asarray(co, dtype=np.float64).reshape(-1, 3)
    return np.stack([co[:, 0], -co[:, 2], co[:, 1]], axis=1)


def bridge_to_blender(co):
    co = np.asarray(co, dtype=np.float64).reshape(-1, 3)
    return np.stack([co[:, 0], co[:, 2], -co[:, 1]], axis=1)


def transform_points(matrix, co):
    """`matrix` (4x4, rows as Blender prints it) applied to points (N, 3)."""
    m = np.asarray(matrix, dtype=np.float64)
    return np.asarray(co, dtype=np.float64) @ m[:3, :3].T + m[:3, 3]


# --------------------------------------------------------------------------------------------------
# Faces: Blender polygons -> Bridge faces (triangles and quads; n-gons as triangle fans)
# --------------------------------------------------------------------------------------------------


def polygon_corners(loop_start, loop_total, mirrored=False):
    """Bridge faces for Blender polygons, as loop indices.

    Returns (loops, face_polygon): loops is (F, 4) with -1 in the 4th column of triangles, face_polygon (F,)
    the polygon each face comes from. Triangles and quads stay as they are; an n-gon becomes the fan
    (0, i, i+1). `mirrored` reverses every polygon's winding (for objects with a negative scale, whose
    normals would point inwards once SculptForge places them).
    """
    start = np.asarray(loop_start, dtype=np.int64)
    n = np.asarray(loop_total, dtype=np.int64)
    k = np.where(n <= 4, 1, n - 2)
    face_poly = np.repeat(np.arange(len(n), dtype=np.int64), k)
    first = np.cumsum(k) - k
    j = np.arange(len(face_poly), dtype=np.int64) - first[face_poly]
    nn = n[face_poly]
    small = nn <= 4
    c = np.empty((len(face_poly), 4), dtype=np.int64)
    c[:, 0] = 0
    c[:, 1] = np.where(small, 1, j + 1)
    c[:, 2] = np.where(small, 2, j + 2)
    c[:, 3] = np.where(nn == 4, 3, -1)
    if mirrored:
        c = np.where(c > 0, nn[:, None] - c, c)
    loops = np.where(c >= 0, start[face_poly][:, None] + c, -1)
    return loops, face_poly


def faces_from_loops(loops, loop_vertex):
    """Vertex indices (F, 4, uint32, NO_INDEX for the missing 4th corner of triangles)."""
    lv = np.asarray(loop_vertex, dtype=np.int64)
    out = np.where(loops >= 0, lv[np.maximum(loops, 0)], NO_INDEX)
    return out.astype(np.uint32)


def reverse_faces(faces, corner_data=None):
    """Reverses the winding of Bridge faces (a, b, c, d) -> (a, d, c, b), (a, b, c) -> (a, c, b), and the same
    for per-corner data (F, 4, ...)."""
    faces = np.asarray(faces)
    quad = faces[:, 3] != NO_INDEX
    perm = np.where(quad[:, None], np.array([0, 3, 2, 1]), np.array([0, 2, 1, 3]))
    out = np.take_along_axis(faces, perm, axis=1)
    if corner_data is None:
        return out, None
    data = np.asarray(corner_data)
    idx = perm.reshape(perm.shape + (1,) * (data.ndim - 2))
    return out, np.take_along_axis(data, np.broadcast_to(idx, data.shape), axis=1)


def canonical_faces(faces):
    """Each face rotated to start at its smallest vertex (winding kept), and the rotation used (F,)."""
    f = np.asarray(faces, dtype=np.int64)
    quad = f[:, 3] != NO_INDEX
    k = np.where(quad, 4, 3)
    valid = np.arange(4)[None, :] < k[:, None]
    r = np.argmin(np.where(valid, f, np.iinfo(np.int64).max), axis=1)
    idx = (r[:, None] + np.arange(4)[None, :]) % k[:, None]
    out = np.take_along_axis(f, idx, axis=1)
    out[~quad, 3] = NO_INDEX
    return out, r


def same_topology(sent_faces, received_faces):
    """True when SculptForge sent back the faces it was given (in order; each may start at another corner)."""
    a, b = np.asarray(sent_faces), np.asarray(received_faces)
    if a.shape != b.shape:
        return False
    return bool(np.array_equal(canonical_faces(a)[0], canonical_faces(b)[0]))


def corner_map(sent_faces, received_faces):
    """For each sent face corner, the received face's corner at the same vertex: (F, 4), for faces with the
    same topology (same_topology)."""
    _, rs = canonical_faces(sent_faces)
    _, rr = canonical_faces(received_faces)
    k = np.where(np.asarray(sent_faces)[:, 3] != NO_INDEX, 4, 3)
    s = np.arange(4)[None, :]
    return np.where(s < k[:, None], (s - rs[:, None] + rr[:, None]) % k[:, None], 3)


# --------------------------------------------------------------------------------------------------
# Divide levels <-> Multires (docs/blender.md): SculptForge sends the base mesh, the number of levels, the top level
# and the same level without detail ("pure", the base subdivided smoothly). Blender numbers the vertices of a
# subdivided mesh its own way, so each of SculptForge's vertices goes to the vertex of Blender's pure level nearest
# to it, and the pairing is used only when the two levels' faces then agree.
# --------------------------------------------------------------------------------------------------


def nearest_vertices(a, b):
    """For each point of `a` the nearest point of `b`: (index, distance). Plain numpy, for small meshes (the add-on
    passes a KD tree)."""
    a, b = np.asarray(a, dtype=np.float64), np.asarray(b, dtype=np.float64)
    index = np.empty(len(a), dtype=np.int64)
    dist = np.empty(len(a))
    bb = (b * b).sum(axis=1)
    for s in range(0, len(a), 512):
        chunk = a[s:s + 512]
        d = (chunk * chunk).sum(axis=1)[:, None] - 2.0 * chunk @ b.T + bb[None, :]
        index[s:s + 512] = d.argmin(axis=1)
        dist[s:s + 512] = np.sqrt(np.maximum(d.min(axis=1), 0.0))
    return index, dist


def mean_edge_length(co, faces):
    """The mean length of the first edge of (up to 100000 of) the faces."""
    f = np.asarray(faces, dtype=np.int64)[:100000]
    return float(np.linalg.norm(co[f[:, 0]] - co[f[:, 1]], axis=1).mean()) if len(f) else 0.0


def _face_rows(faces):
    f = np.sort(np.asarray(faces, dtype=np.int64), axis=1)  # NO_INDEX sorts last
    return f[np.lexsort(f.T[::-1])]


def multires_pairing(mine, my_faces, theirs, their_faces, nearest=nearest_vertices):
    """`mine` (SculptForge's pure level, its order) -> `theirs` (Blender's, its order): the index in `theirs` of each
    vertex of `mine`. ValueError (saying why) when the levels cannot be paired."""
    mine, theirs = np.asarray(mine, dtype=np.float64), np.asarray(theirs, dtype=np.float64)
    if len(mine) != len(theirs) or len(mine) == 0:
        raise ValueError("the levels have different numbers of vertices (%d and %d)" % (len(mine), len(theirs)))
    if len(my_faces) != len(their_faces):
        raise ValueError("the levels have different numbers of faces (%d and %d)" % (len(my_faces), len(their_faces)))
    cell = mean_edge_length(theirs, their_faces)
    if not cell > 1e-12:
        raise ValueError("the level has no usable size")
    pair, dist = nearest(mine, theirs)
    pair = np.asarray(pair, dtype=np.int64)
    if np.asarray(dist).max() > cell:
        raise ValueError("a vertex has no counterpart nearby")
    if len(np.unique(pair)) != len(pair):
        raise ValueError("two vertices share a counterpart")
    f = np.asarray(my_faces, dtype=np.int64)
    mapped = np.where(f == NO_INDEX, NO_INDEX, pair[np.minimum(f, len(pair) - 1)])
    if not np.array_equal(_face_rows(mapped), _face_rows(their_faces)):
        raise ValueError("the two subdivisions do not have the same faces")
    return pair


MULTIRES_MAX_FACES = 4000000  # SculptForge's cap on a carried top level (kBlenderMultiresMaxTriangles)


def multires_too_big(base_faces, levels):
    """True when `levels` Catmull-Clark levels of `base_faces` polygons would pass MULTIRES_MAX_FACES (each level
    makes four times the faces), checked before anything is subdivided."""
    return levels < 1 or levels > 16 or int(base_faces) * 4 ** int(levels) > MULTIRES_MAX_FACES


def multires_target(top, pair):
    """SculptForge's top level `top` (its order) in Blender's order: row pair[i] is top[i]."""
    out = np.empty_like(np.asarray(top, dtype=np.float64))
    out[pair] = top
    return out


# --------------------------------------------------------------------------------------------------
# Bridge files (docs/bridge-format.md)
# --------------------------------------------------------------------------------------------------

TAG_MESH_NAME = 0x1389
TAG_VERTICES = 0x2711
TAG_FACES = 0x4E21
TAG_UVS = 0x61A9
TAG_MASK = 0x7532
TAG_VERTEXPAINT = 0x88B9
TAG_FACEGROUPS = 0x9C41
try:
    from .bridge_protocol import EXT, HEADER, MAGIC, NAME_PREFIX
except ImportError:  # imported alone (tests/blender/test_exchange.py), not as the add-on package
    from bridge_protocol import EXT, HEADER, MAGIC, NAME_PREFIX


def barycentric(p, a, b, c):
    """Barycentric weights (n, 3) of the points `p` in the triangles a, b, c (each (n, 3)); `p` need not lie in
    the plane (it is projected). Degenerate triangles give (1, 0, 0)."""
    v0, v1, v2 = b - a, c - a, p - a
    d00, d01, d11 = (v0 * v0).sum(1), (v0 * v1).sum(1), (v1 * v1).sum(1)
    d20, d21 = (v2 * v0).sum(1), (v2 * v1).sum(1)
    den = d00 * d11 - d01 * d01
    ok = np.abs(den) > 1e-30
    safe = np.where(ok, den, 1.0)
    v = np.where(ok, (d11 * d20 - d01 * d21) / safe, 0.0)
    w = np.where(ok, (d00 * d21 - d01 * d20) / safe, 0.0)
    return np.stack([1.0 - v - w, v, w], axis=1)


def components(n, a, b):
    """Connected components of the graph on `n` nodes with edges a[i] - b[i]: one label (0 .. k - 1) per node."""
    label = np.arange(n)
    while len(a):
        la, lb = label[a], label[b]
        if (la == lb).all():
            break
        low = np.minimum(la, lb)
        np.minimum.at(label, la, low)
        np.minimum.at(label, lb, low)
        while True:  # (pointer jumping: every label becomes its root's)
            up = label[label]
            if (up == label).all():
                break
            label = up
    return np.unique(label, return_inverse=True)[1].ravel() if n else label


def next_loop(starts, totals):
    """The loop after each loop in its polygon (the last one wraps to the polygon's first)."""
    nxt = np.arange(1, int(totals.sum()) + 1)
    nxt[starts + totals - 1] = starts
    return nxt


def edge_pairs(loop_edge):
    """(l1, l2): the two loops on each edge that has exactly two (the faces on either side), one pair per edge."""
    order = np.argsort(loop_edge, kind="stable")
    sorted_edge = loop_edge[order]
    first = np.flatnonzero(np.r_[True, sorted_edge[1:] != sorted_edge[:-1]])
    two = first[np.diff(np.r_[first, len(order)]) == 2]
    return order[two], order[two + 1]


def uv_continuous(l1, l2, loop_vert, nxt, uv, eps):
    """For the loop pairs of `edge_pairs`: True where both ends of the shared edge have the same UV (within `eps`)
    in both faces, i.e. the edge is not a UV border."""
    same = loop_vert[l1] == loop_vert[l2]  # (a mirrored neighbour runs the edge the same way: its start is ours)
    start2 = np.where(same[:, None], uv[l2], uv[nxt[l2]])
    end2 = np.where(same[:, None], uv[nxt[l2]], uv[l2])
    return np.maximum(np.abs(uv[l1] - start2).max(axis=1), np.abs(uv[nxt[l1]] - end2).max(axis=1)) <= eps


def weld_uvs(vertex, group, uv, tol):
    """Corners of one vertex and `group` (UV island) whose UVs lie within `tol` of each other take their mean, so the
    closest-point noise of neighbouring faces does not leave a hairline gap at every vertex; corners further apart (the
    two sides of a seam inside one island) stay apart. Clusters are stars around their first corner (a few rounds)."""
    if len(uv) == 0 or tol <= 0.0:
        return uv
    key = vertex.astype(np.int64) * (int(group.max()) + 1) + group.astype(np.int64)
    _, inv = np.unique(key, return_inverse=True)
    inv = inv.ravel()
    cluster = np.full(len(uv), -1, dtype=np.int64)
    uv64 = uv.astype(np.float64)
    made = 0
    for _ in range(8):  # (a vertex has a few sheets at most; what is left after the rounds keeps its own UV)
        todo = np.flatnonzero(cluster < 0)
        if not len(todo):
            break
        lead_of_group = np.full(int(inv.max()) + 1, -1, dtype=np.int64)
        lead_of_group[inv[todo[::-1]]] = todo[::-1]  # the first unassigned corner of each group
        lead = lead_of_group[inv[todo]]
        near = np.abs(uv64[todo] - uv64[lead]).max(axis=1) <= tol
        members, leads = todo[near], lead[near]
        ids = np.full(len(uv), -1, dtype=np.int64)
        ids[np.unique(leads)] = np.arange(made, made + len(np.unique(leads)))
        cluster[members] = ids[leads]
        made += len(np.unique(leads))
    solo = cluster < 0
    cluster[solo] = made + np.arange(int(solo.sum()))
    n = int(cluster.max()) + 1
    count = np.maximum(np.bincount(cluster, minlength=n), 1)
    mean = np.stack([np.bincount(cluster, uv64[:, 0], n), np.bincount(cluster, uv64[:, 1], n)], axis=1) / count[:, None]
    return mean[cluster].astype(np.float32)


def carry_pieces(starts, totals, loop_vert, loop_edge, seam, layers):
    """The pieces an old mesh's UV maps cut its surface into: ({name: label per polygon}, label per polygon of the
    pieces its seam edges (`seam`, per edge) cut it into, the polygons that touch a seam). The last two are None
    without seams. `layers` maps names to the UV of each corner. Polygons are in one piece of a map when the UVs
    of its islands run on over the edge between them."""
    nf = len(starts)
    face_of = np.repeat(np.arange(nf), totals)
    nxt = next_loop(starts, totals)
    l1, l2 = edge_pairs(loop_edge)
    labels = {}
    for name, uv in layers.items():
        joined = uv_continuous(l1, l2, loop_vert, nxt, uv, 1e-5)
        labels[name] = components(nf, face_of[l1[joined]], face_of[l2[joined]])
    cut, near = None, None
    if seam.any():
        apart = ~seam[loop_edge[l1]]
        cut = components(nf, face_of[l1[apart]], face_of[l2[apart]])
        on_seam = np.zeros(int(loop_vert.max()) + 1, dtype=bool)
        on_seam[loop_vert[seam[loop_edge]]] = True
        on_seam[loop_vert[nxt[seam[loop_edge]]]] = True
        near = np.zeros(nf, dtype=bool)
        near[face_of[on_seam[loop_vert]]] = True
    return labels, cut, near


CARRY_INSET = 0.02  # a new corner looks up the old surface this far (of the way to its face's centre) inside its face, to pick its side of a seam


def closest_on_triangles(p, a, b, c):
    """The closest point to `p` (n, 3) on each triangle a, b, c (each (n, 3)) (Ericson, Real-Time Collision Detection 5.1.5)."""
    ab, ac, ap = b - a, c - a, p - a
    d1, d2 = (ab * ap).sum(1), (ac * ap).sum(1)
    bp = p - b
    d3, d4 = (ab * bp).sum(1), (ac * bp).sum(1)
    cp = p - c
    d5, d6 = (ab * cp).sum(1), (ac * cp).sum(1)
    vc, vb, va = d1 * d4 - d3 * d2, d5 * d2 - d1 * d6, d3 * d6 - d5 * d4
    out = np.zeros_like(a)
    done = np.zeros(len(a), dtype=bool)

    def put(mask, value):
        nonlocal done
        mask = mask & ~done
        out[mask] = value[mask]
        done |= mask

    put((d1 <= 0) & (d2 <= 0), a)
    put((d3 >= 0) & (d4 <= d3), b)
    put((vc <= 0) & (d1 >= 0) & (d3 <= 0), a + (d1 / np.maximum(d1 - d3, 1e-30))[:, None] * ab)
    put((d6 >= 0) & (d5 <= d6), c)
    put((vb <= 0) & (d2 >= 0) & (d6 <= 0), a + (d2 / np.maximum(d2 - d6, 1e-30))[:, None] * ac)
    put((va <= 0) & ((d4 - d3) >= 0) & ((d5 - d6) >= 0), b + (((d4 - d3) / np.maximum((d4 - d3) + (d5 - d6), 1e-30))[:, None]) * (c - b))
    den = 1.0 / np.maximum(va + vb + vc, 1e-30)
    put(np.ones(len(a), dtype=bool), a + ab * (vb * den)[:, None] + ac * (vc * den)[:, None])
    return out


def chart_graph(tri_verts, tri_loops, uv, eps=1e-5):
    """The old triangles' neighbours across edges with a triangle on each side: (t1, t2, joined, (from, to)) per such edge,
    `joined` where both ends have the same UV (within `eps`) in both triangles, i.e. the edge is not a UV border; the
    edge's two vertices run the way t1 has it."""
    nt = len(tri_verts)
    nxt = np.array([1, 2, 0])
    a = np.concatenate([tri_verts[:, k] for k in range(3)]).astype(np.int64)
    b = np.concatenate([tri_verts[:, nxt[k]] for k in range(3)]).astype(np.int64)
    key = np.minimum(a, b) * (int(tri_verts.max()) + 1) + np.maximum(a, b)
    order = np.argsort(key, kind="stable")
    sorted_key = key[order]
    first = np.flatnonzero(np.r_[True, sorted_key[1:] != sorted_key[:-1]])
    two = first[np.diff(np.r_[first, len(order)]) == 2]
    e1, e2 = order[two], order[two + 1]
    t1, k1, t2, k2 = e1 % nt, e1 // nt, e2 % nt, e2 // nt
    same = tri_verts[t2, k2] == tri_verts[t1, k1]  # (a mirrored neighbour runs the edge the same way)
    ua1, ub1 = uv[tri_loops[t1, k1]], uv[tri_loops[t1, nxt[k1]]]
    ua2 = np.where(same[:, None], uv[tri_loops[t2, k2]], uv[tri_loops[t2, nxt[k2]]])
    ub2 = np.where(same[:, None], uv[tri_loops[t2, nxt[k2]]], uv[tri_loops[t2, k2]])
    joined = (np.abs(ua1 - ua2).max(axis=1) <= eps) & (np.abs(ub1 - ub2).max(axis=1) <= eps)
    return t1, t2, joined, (a[e1], b[e1])


def slit_corrections(src, uv, tri_piece, face_of, starts, totals, corner, centre, anchor_tri, got, nearest):
    """Corners that read the far lip of a slit. A seam that ends inside an island (a short vertical seam joined to a
    longer one) does not split its piece: the surface goes on round its end, so the closest point of the piece to a
    corner by a slit can lie across it, and a face over the slit would take its UVs from both lips. A face near a
    slit (a UV border between two triangles of one piece) looks again among the old triangles round its own (the one
    under its centre): those reached without crossing a UV border and within reach of the face. A corner takes the
    closest point of those that is not across one of the slit's edges from the face's own triangle (the way from its
    closest point on that triangle to the candidate's crosses the edge: a corner beyond the slit has that point ON the
    edge, one beyond the slit's end is not across). It stays on its side of the slit. Returns `got` with the corners of
    those faces replaced."""
    old, tv, tl = src["co"], src["tri_verts"], src["tri_loops"]
    t1, t2, joined, (ea, eb) = chart_graph(tv, tl, uv)
    in_piece = tri_piece[t1] == tri_piece[t2]
    slit = in_piece & ~joined
    if not slit.any():
        return got
    nt = len(tv)
    near = np.zeros(nt, dtype=bool)
    near[t1[slit]] = near[t2[slit]] = True
    edge_len = np.maximum(np.linalg.norm(old[tv[:, 1]] - old[tv[:, 0]], axis=1),
                          np.maximum(np.linalg.norm(old[tv[:, 2]] - old[tv[:, 1]], axis=1), np.linalg.norm(old[tv[:, 0]] - old[tv[:, 2]], axis=1)))
    nl = len(face_of)
    new_edge = float(np.linalg.norm(corner[np.arange(nl)] - corner[next_loop(starts, totals)], axis=1).mean())
    rings = 4 + int(min(40.0, np.ceil(3.0 * new_edge / max(float(edge_len.mean()) * 2.0 / 3.0, 1e-30))))
    for _ in range(rings):  # (as many rings of triangles as a new face is long in old edges)
        grown = near.copy()
        grown[t2[near[t1] & in_piece]] = True
        grown[t1[near[t2] & in_piece]] = True
        if (grown == near).all():
            break
        near = grown
    faces = np.unique(face_of[near[anchor_tri][face_of]])
    if not len(faces):
        return got
    both = np.concatenate([t1[joined], t2[joined]]), np.concatenate([t2[joined], t1[joined]])
    sort = np.argsort(both[0], kind="stable")
    link = both[1][sort]
    start = np.searchsorted(both[0][sort], np.arange(nt + 1))
    # the slit's edges: where they start, their direction and length, and the way across them (in the surface)
    s_from, s_to = old[ea[slit]], old[eb[slit]]
    s_len = np.linalg.norm(s_to - s_from, axis=1)
    s_dir = (s_to - s_from) / np.maximum(s_len, 1e-30)[:, None]
    normal = np.cross(old[tv[t1[slit], 1]] - old[tv[t1[slit], 0]], old[tv[t1[slit], 2]] - old[tv[t1[slit], 0]])
    s_side = np.cross(normal, s_dir)
    s_side /= np.maximum(np.linalg.norm(s_side, axis=1), 1e-30)[:, None]
    s_ok = (s_len > 1e-12) & (np.linalg.norm(normal, axis=1) > 1e-20)
    of_tri = {}
    for i, (x, y) in enumerate(zip(t1[slit].tolist(), t2[slit].tolist())):
        if s_ok[i]:
            of_tri.setdefault(x, []).append(i)
            of_tri.setdefault(y, []).append(i)
    diam = np.zeros(len(starts))
    np.maximum.at(diam, face_of, np.linalg.norm(corner - centre[face_of], axis=1))
    got = got.copy()
    for f in faces.tolist():
        anchor = int(anchor_tri[f])
        reach = 2.5 * diam[f]
        patch, seen, frontier = [anchor], {anchor}, [anchor]
        while frontier and len(patch) < 768:  # the triangles within reach of the face, reached without crossing a UV border
            cand = sorted({nb for tri in frontier for nb in link[start[tri]:start[tri + 1]].tolist() if nb not in seen})
            seen.update(cand)
            if not cand:
                break
            cand = np.array(cand)
            at = closest_on_triangles(np.broadcast_to(centre[f], (len(cand), 3)), old[tv[cand, 0]], old[tv[cand, 1]], old[tv[cand, 2]])
            frontier = cand[np.linalg.norm(at - centre[f], axis=1) <= reach].tolist()
            patch += frontier
        patch = np.array(patch)
        edges = np.unique([i for tri in patch.tolist() for i in of_tri.get(tri, [])]).astype(int)
        ef, ed, el, es = s_from[edges], s_dir[edges], s_len[edges], s_side[edges]
        inside = old[tv[anchor]].mean(axis=0)
        margin = 1e-4 * diam[f]
        pa, pb, pc = old[tv[patch, 0]], old[tv[patch, 1]], old[tv[patch, 2]]
        for loop in range(starts[f], starts[f] + totals[f]):
            x = corner[loop]
            points = closest_on_triangles(np.broadcast_to(x, pa.shape), pa, pb, pc)
            dist = np.linalg.norm(points - x, axis=1)
            own = points[0]  # (the anchor is first)
            chosen = 0
            for k in np.argsort(dist, kind="stable").tolist():
                if k == 0 or dist[k] >= dist[0] - 1e-5 * diam[f]:
                    break  # (a tie stays on the anchor's lip)
                p = points[k]
                if len(edges):
                    s_inside = ((inside - ef) * es).sum(axis=1)
                    s_own = ((own - ef) * es).sum(axis=1)
                    s_p = ((p - ef) * es).sum(axis=1)
                    lam = np.where((np.abs(s_own) <= margin) | (s_own * s_inside <= 0.0), 0.0, np.clip(s_own / np.where(s_own == s_p, 1.0, s_own - s_p), 0.0, 1.0))
                    along = ((own + (p - own) * lam[:, None] - ef) * ed).sum(axis=1)
                    if ((np.abs(s_p) > margin) & (s_inside * s_p < 0.0) & (along >= -margin) & (along <= el + margin)).any():
                        continue  # across the slit
                chosen = k
                break
            hv, hl = tv[patch[chosen]], tl[patch[chosen]]
            w = barycentric(points[chosen][None, :], old[hv[None, 0]], old[hv[None, 1]], old[hv[None, 2]])[0]
            got[loop] = uv[hl[0]] * w[0] + uv[hl[1]] * w[1] + uv[hl[2]] * w[2]
    return got


def carry_maps(src, co, loop_vert, starts, totals, loop_edge, ne, sent_uv, nearest):
    """UV maps and seams for a rebuilt mesh (positions `co`, corners `loop_vert`, polygons `starts` / `totals`, the
    edge of each corner `loop_edge`, `ne` edges) from `carry_source`'s `src`. `nearest(tris, points)` gives, for
    each point, the closest old triangle among `tris` (None = all) and the closest point on it.

    Every new face takes its island of each UV map from the old face under its centre, and every corner the UVs of
    the closest point of that island alone, so a face next to a seam never reads the island across it (and a face next
    to a short seam that ends inside its island, a slit, reads only its own side of it: `slit_corrections`). A new edge is
    a seam when the faces on its two sides lie in different pieces of the old surface (cut by its seams), or, next
    to an old seam, when the UVs (of `sent_uv`, the active map SculptForge sent, else the first carried map) split there.
    Returns ({name: UVs per corner}, per-edge seam flags or None)."""
    nf, nl = len(starts), len(loop_vert)
    face_of = np.repeat(np.arange(nf), totals)
    centre = np.zeros((nf, 3))
    np.add.at(centre, face_of, co[loop_vert])
    centre /= np.maximum(totals, 1)[:, None]
    corner = co[loop_vert]
    query = corner + CARRY_INSET * (centre[face_of] - corner)
    anchor_tri, _ = nearest(None, centre)
    anchor_poly = src["tri_poly"][anchor_tri]
    nxt = next_loop(starts, totals)
    old = src["co"]
    maps, reference, scale = {}, sent_uv, 0.0
    for name, uv in src["layers"].items():
        piece = src["labels"][name]
        loop_piece = piece[anchor_poly][face_of]
        tri_piece = piece[src["tri_poly"]]
        got = np.zeros((nl, 2), dtype=np.float32)
        for island in np.unique(loop_piece):
            sel = np.flatnonzero(loop_piece == island)
            hit_tri, hit = nearest(np.flatnonzero(tri_piece == island), query[sel])
            tv, tl = src["tri_verts"][hit_tri], src["tri_loops"][hit_tri]
            w = barycentric(hit, old[tv[:, 0]], old[tv[:, 1]], old[tv[:, 2]])
            got[sel] = uv[tl[:, 0]] * w[:, :1] + uv[tl[:, 1]] * w[:, 1:2] + uv[tl[:, 2]] * w[:, 2:3]
        got = slit_corrections(src, uv, tri_piece, face_of, starts, totals, corner, centre, anchor_tri, got, nearest)
        edge_uv = np.linalg.norm(got[nxt] - got, axis=1)
        typical = float(np.median(edge_uv)) if nl else 0.0
        maps[name] = weld_uvs(loop_vert, loop_piece, got, 0.2 * typical)
        if reference is None:
            reference, scale = maps[name], typical
    seam = None
    if src["seam_labels"] is not None:
        l1, l2 = edge_pairs(loop_edge)
        gap = src["seam_labels"][anchor_poly][face_of[l1]] != src["seam_labels"][anchor_poly][face_of[l2]]
        if reference is not None:
            # A UV border that is no seam of the old mesh (islands nobody marked) is not made one: only where an old seam is.
            eps = 1e-5 if sent_uv is not None else 0.4 * scale
            at_seam = src["seam_near"][anchor_poly][face_of[l1]] | src["seam_near"][anchor_poly][face_of[l2]]
            gap |= ~uv_continuous(l1, l2, loop_vert, nxt, reference, eps) & at_seam
        seam = np.zeros(ne, dtype=bool)
        seam[loop_edge[l1][gap]] = True
    return maps, seam


def bridge_name(name):
    """Bridge file object names: ASCII letters, digits, '_' and '-' (GoB's escaping); the manifest keeps the real name."""
    out = ""
    for ch in name:
        if ch.isascii() and (ch.isalnum() or ch in "_-"):
            out += ch
        elif not out.endswith("_"):
            out += "_"
    out = out.strip("_-")
    return out or "Object"


def _section(tag, payload, count):
    return struct.pack("<IIQ", tag, len(payload) + 16, count) + payload


def write_bridge(path, name, positions, faces, uvs=None, colors=None, mask=None, groups=None):
    """Writes a Bridge file.

    positions (N, 3) Blender coordinates; faces (F, 4) vertex indices with NO_INDEX as the 4th of
    triangles; uvs (F, 4, 2) per face corner (V up, as Blender has it); colors (N, 3) sRGB 0..1; mask (N,)
    0 = free, 1 = masked; groups (F,) facegroup ids (0..65535).
    """
    name = bridge_name(name).encode("ascii")
    pos = blender_to_bridge(positions).astype("<f4")
    faces = np.ascontiguousarray(faces, dtype="<u4").reshape(-1, 4)
    parts = [HEADER, struct.pack("<IIQ", 1, len(name) + 24, 1), NAME_PREFIX, name,
             struct.pack("<IIQI", TAG_MESH_NAME, 20, 1, 0),
             _section(TAG_VERTICES, pos.tobytes(), len(pos)),
             _section(TAG_FACES, faces.tobytes(), len(faces))]
    if uvs is not None:
        uv = np.array(uvs, dtype="<f4").reshape(-1, 4, 2)
        uv[:, :, 1] = 1.0 - uv[:, :, 1]  # Bridge stores V downwards
        uv[faces[:, 3] == NO_INDEX, 3] = (0.0, 1.0)  # GoB's padding for triangles
        parts.append(_section(TAG_UVS, uv.tobytes(), len(faces)))
    if colors is not None:
        c = np.clip(np.asarray(colors, dtype=np.float64).reshape(-1, 3), 0.0, 1.0)
        bgra = np.zeros((len(c), 4), dtype=np.uint8)
        bgra[:, :3] = np.floor(c[:, ::-1] * 255.0 + 0.5).astype(np.uint8)
        parts.append(_section(TAG_VERTEXPAINT, bgra.tobytes(), len(c)))
    if mask is not None:
        m = np.clip(np.asarray(mask, dtype=np.float64), 0.0, 1.0)
        parts.append(_section(TAG_MASK, np.floor((1.0 - m) * 65535.0 + 0.5).astype("<u2").tobytes(), len(m)))
    if groups is not None:
        g = np.asarray(groups, dtype=np.int64)
        if len(g) and (g.min() < 0 or g.max() > 0xFFFF):  # Bridge groups are 16-bit: renumber 0, 1, 2...
            g = np.unique(g, return_inverse=True)[1] & 0xFFFF
        parts.append(_section(TAG_FACEGROUPS, g.astype("<u2").tobytes(), len(g)))
    parts.append(b"\0" * 16)
    _write_atomically(path, b"".join(parts))


class BridgeMesh:
    """A Bridge file read into Blender coordinates (see write_bridge for the arrays)."""

    def __init__(self):
        self.name = ""
        self.positions = np.zeros((0, 3))
        self.faces = np.zeros((0, 4), dtype=np.uint32)
        self.uvs = None
        self.colors = None
        self.mask = None
        self.groups = None


def read_bridge(path):
    with open(path, "rb") as f:
        data = f.read()
    if len(data) < 40 or data[:4] != MAGIC:
        raise ValueError("Not a Bridge file: %s" % path)
    out = BridgeMesh()
    (name_len,) = struct.unpack_from("<I", data, 36)
    if name_len >= 24 and 32 + name_len <= len(data):
        out.name = data[56:32 + name_len].decode("ascii", "replace")
    pos = 32 + max(name_len, 8)
    while pos + 8 <= len(data):
        tag, length = struct.unpack_from("<II", data, pos)
        if tag == 0 or length < 8:
            break
        body = data[pos + 8:min(pos + length, len(data))]
        pos += length
        if len(body) < 8:
            continue
        (count,) = struct.unpack_from("<Q", body, 0)
        payload = body[8:]

        def records(size):
            return min(count, len(payload) // size)

        if tag == TAG_VERTICES:
            v = np.frombuffer(payload, dtype="<f4", count=records(12) * 3).reshape(-1, 3)
            out.positions = bridge_to_blender(v)
        elif tag == TAG_FACES:
            out.faces = np.frombuffer(payload, dtype="<u4", count=records(16) * 4).reshape(-1, 4).copy()
        elif tag == TAG_UVS:
            uv = np.frombuffer(payload, dtype="<f4", count=records(32) * 8).reshape(-1, 4, 2).astype(np.float64)
            uv[:, :, 1] = 1.0 - uv[:, :, 1]
            out.uvs = uv
        elif tag == TAG_VERTEXPAINT:
            c = np.frombuffer(payload, dtype=np.uint8, count=records(4) * 4).reshape(-1, 4)
            out.colors = c[:, 2::-1].astype(np.float64) / 255.0
        elif tag == TAG_MASK:
            out.mask = 1.0 - np.frombuffer(payload, dtype="<u2", count=records(2)).astype(np.float64) / 65535.0
        elif tag == TAG_FACEGROUPS:
            out.groups = np.frombuffer(payload, dtype="<u2", count=records(2)).astype(np.int64)
    nv, nf = len(out.positions), len(out.faces)
    if nv == 0 or nf == 0:
        raise ValueError("Bridge file has no %s: %s" % ("vertices" if nv == 0 else "faces", path))
    quad = out.faces[:, 3] != NO_INDEX
    corners = np.where(quad[:, None], out.faces, np.where(np.arange(4) < 3, out.faces, 0))
    if corners.max() >= nv:
        raise ValueError("Bridge file has faces with bad vertex indices: %s" % path)
    if out.uvs is not None and len(out.uvs) != nf:
        out.uvs = None
    if out.colors is not None and len(out.colors) != nv:
        out.colors = None
    if out.mask is not None and len(out.mask) != nv:
        out.mask = None
    if out.groups is not None and len(out.groups) != nf:
        out.groups = None
    return out


def read_shapes(path):
    """A SculptForge blend shapes file (an object's sculpt layers, e.g. the 52 ARKit facial shapes): a list of
    (name, weight, indices, offsets) with offsets (N, 3) in Blender's axes, world space, and the vertex count.
    The object's Bridge file then holds the base shape (every layer at zero)."""
    with open(path, "rb") as f:
        data = f.read()
    if len(data) < 20 or data[:8] != b"SFSHAPES":
        raise ValueError("Not a SculptForge shapes file: %s" % path)
    version, nv, count = struct.unpack_from("<III", data, 8)
    if version != 1:
        raise ValueError("The shapes file is from a newer SculptForge; update the add-on")
    pos = 20
    shapes = []
    for _ in range(count):
        if pos + 4 > len(data):
            raise ValueError("Truncated shapes file: %s" % path)
        (n,) = struct.unpack_from("<I", data, pos)
        name = data[pos + 4:pos + 4 + n].decode("utf-8", "replace")
        pos += 4 + n
        weight, k = struct.unpack_from("<fI", data, pos)
        pos += 8
        if k > nv or pos + 16 * k > len(data):
            raise ValueError("Truncated shapes file: %s" % path)
        idx = np.frombuffer(data, dtype="<u4", count=k, offset=pos).astype(np.int64)
        pos += 4 * k
        off = np.frombuffer(data, dtype="<f4", count=3 * k, offset=pos).reshape(-1, 3).astype(np.float64)
        pos += 12 * k
        if k and idx.max() >= nv:
            raise ValueError("The shapes file has bad vertex indices: %s" % path)
        shapes.append((name, float(weight), idx, off))
    return nv, shapes


def write_shapes(path, nv, shapes):
    """The same file read_shapes reads, for Blender -> SculptForge: `shapes` is a list of (name, weight, indices,
    offsets) with offsets (N, 3) in Blender's axes, in the object's own space (like its Bridge file: SculptForge
    applies the object's matrix_world to them as it does to the positions). Written for a shape key (its offsets
    from the Basis); SculptForge turns each into a sculpt layer."""
    out = [b"SFSHAPES", struct.pack("<III", 1, nv, len(shapes))]
    for name, weight, idx, off in shapes:
        raw = name.encode("utf-8")
        idx = np.asarray(idx, dtype="<u4")
        off = np.asarray(off, dtype="<f4").reshape(-1, 3)
        out += [struct.pack("<I", len(raw)), raw, struct.pack("<fI", float(weight), len(idx)), idx.tobytes(), off.tobytes()]
    _write_atomically(path, b"".join(out))


# --------------------------------------------------------------------------------------------------
# SculptForge: running? installed where? start it
# --------------------------------------------------------------------------------------------------


def version_tuple(text):
    """(1, 3, 1) for "1.3.1"; () when it is not a version."""
    try:
        parts = tuple(int(x) for x in str(text).split("-")[0].split("."))
    except ValueError:
        return ()
    while len(parts) > 1 and parts[-1] == 0:  # 1.3 == 1.3.0
        parts = parts[:-1]
    return parts


def write_addon_info(root, addon_version, blender_version):
    """<root>/addon.json: this add-on's version (and Blender's), so SculptForge can say when the add-on is older than the
    one it comes with. Writes only when it changes; quietly does nothing when the folder cannot be written."""
    text = json.dumps({"version": addon_version, "blender": blender_version}, indent=2).encode("utf-8")
    path = os.path.join(root, "addon.json")
    try:
        with open(path, "rb") as f:
            if f.read() == text:
                return
    except OSError:
        pass
    try:
        os.makedirs(root, exist_ok=True)
        _write_atomically(path, text)
    except OSError:
        pass


def addon_notice(root, addon_version):
    """A plain sentence when the SculptForge that last ran (<root>/app.json) comes with a newer add-on than this one,
    else ""."""
    try:
        with open(os.path.join(root, "app.json"), "rb") as f:
            app = json.loads(f.read().decode("utf-8"))
        wanted = str(app.get("addon_version") or "")
        app_version = str(app.get("version") or "")
    except (OSError, ValueError, AttributeError):
        return ""
    if not version_tuple(wanted) or version_tuple(wanted) <= version_tuple(addon_version):
        return ""
    return ("This add-on is %s; SculptForge%s comes with add-on %s. Install sculptforge_bridge.zip from that "
            "SculptForge release (Edit > Preferences > Get Extensions > Install from Disk), or moved and linked "
            "Parts may not arrive in place" % (addon_version, " " + app_version if app_version else "", wanted))


def sculptforge_running(root):
    try:
        with open(os.path.join(root, "alive.json"), "rb") as f:
            beat = json.loads(f.read().decode("utf-8"))
        return abs(time.time() - float(beat.get("time", 0))) < HEARTBEAT_SECONDS
    except (OSError, ValueError, AttributeError):
        return False


def wait_for_heartbeat(root, seconds):
    end = time.time() + seconds
    while time.time() < end:
        if sculptforge_running(root):
            return True
        time.sleep(0.2)
    return sculptforge_running(root)


def find_sculptforge(root, override=""):
    """Path of SculptForge: the add-on preference, else where SculptForge said it is (app.json), else PATH
    and the usual install folders. Empty when not found."""
    candidates = []
    if override:
        candidates.append(os.path.expanduser(override))
    try:
        with open(os.path.join(root, "app.json"), "rb") as f:
            candidates.append(json.loads(f.read().decode("utf-8")).get("path", ""))
    except (OSError, ValueError, AttributeError):
        pass
    for name in ("sculptforge", "SculptForge"):
        found = shutil.which(name)
        if found:
            candidates.append(found)
    if sys.platform == "win32":
        for base in filter(None, (os.environ.get("ProgramFiles"), os.environ.get("LOCALAPPDATA"))):
            candidates += sorted(glob.glob(os.path.join(base, "SculptForge*", "bin", "sculptforge.exe")), reverse=True)
            candidates += sorted(glob.glob(os.path.join(base, "SculptForge*", "sculptforge.exe")), reverse=True)
    elif sys.platform == "darwin":
        candidates += ["/Applications/SculptForge.app", os.path.expanduser("~/Applications/SculptForge.app")]
    else:
        for folder in ("~/Applications", "~/.local/bin", "~/Downloads", "/opt"):
            candidates += sorted(glob.glob(os.path.join(os.path.expanduser(folder), "SculptForge*.AppImage")), reverse=True)
        candidates += ["/usr/bin/sculptforge", "/usr/local/bin/sculptforge", "/opt/sculptforge/bin/sculptforge"]
        # The Flatpak's launchers, per-user and system-wide.
        candidates += [os.path.expanduser("~/.local/share/flatpak/exports/bin/org.sculptforge.SculptForge"),
                       "/var/lib/flatpak/exports/bin/org.sculptforge.SculptForge"]
    for c in candidates:
        if c and os.path.exists(c):
            return c
    return ""


def launch_sculptforge(path):
    """Starts SculptForge with --blender (it loads what was sent), detached from Blender."""
    if path.endswith(".app"):
        args = ["open", "-n", path, "--args", "--blender"]
    else:
        args = [path, "--blender"]
    kwargs = {"stdin": subprocess.DEVNULL, "stdout": subprocess.DEVNULL, "stderr": subprocess.DEVNULL, "close_fds": True}
    if sys.platform == "win32":
        kwargs["creationflags"] = 0x00000008 | 0x00000200  # DETACHED_PROCESS | CREATE_NEW_PROCESS_GROUP
    else:
        kwargs["start_new_session"] = True
    env = dict(os.environ)
    for key in ("PYTHONHOME", "PYTHONPATH"):  # Blender's Python, not SculptForge's
        env.pop(key, None)
    kwargs["env"] = env
    subprocess.Popen(args, **kwargs)
