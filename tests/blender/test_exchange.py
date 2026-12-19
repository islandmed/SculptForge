# SculptForge - Blender bridge: the add-on's exchange code (no Blender needed, only numpy)
# SPDX-License-Identifier: GPL-3.0-or-later
#
#   python3 tests/blender/test_exchange.py [--cli path/to/sculptforge-cli]
#
# With --cli, meshes written the way the add-on writes them go through SculptForge (blender_receive, then
# blender_send) and must come back identical: positions, faces and their winding, UVs, vertex paint, mask and
# face groups, for objects with a rotation, a scale, a negative scale (mirrored) and n-gons. CMake runs this
# when it finds Python 3 with numpy (ctest -R blender_exchange).
import argparse
import json
import os
import subprocess
import sys
import tempfile

import numpy as np

# exchange.py alone: the package's __init__ needs bpy.
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "addons", "blender", "sculptforge_bridge"))
import exchange  # noqa: E402
import splats  # noqa: E402

N = exchange.NO_INDEX
failures = []


def check(cond, what):
    if not cond:
        failures.append(what)
        print("FAIL:", what)


# ---------------------------------------------------------------------------- a Blender-like mesh


def grid_with_ngon():
    """A 3x3 grid of quads (z = bumpy), a pentagon and a triangle hanging off it, as Blender stores
    polygons: vertex positions, loop_start / loop_total and the loops' vertices."""
    co = []
    for j in range(4):
        for i in range(4):
            co.append((i * 0.5, j * 0.5, 0.1 * np.sin(i + 2 * j)))
    polys = []
    for j in range(3):
        for i in range(3):
            a = j * 4 + i
            polys.append([a, a + 1, a + 5, a + 4])
    base = len(co)
    co += [(2.0, 0.0, 0.2), (2.4, 0.6, 0.3), (2.1, 1.2, 0.25)]
    polys.append([3, base, base + 1, base + 2, 7])  # pentagon on the grid's right edge
    polys.append([7, base + 2, 11])  # a triangle
    starts, totals, loop_vert = [], [], []
    for p in polys:
        starts.append(len(loop_vert))
        totals.append(len(p))
        loop_vert += p
    return np.array(co), np.array(starts), np.array(totals), np.array(loop_vert)


def only_ngons():
    """A hexagon and two triangles: a mesh with no quads at all (SculptForge must not pair its fans)."""
    co = [(np.cos(a), np.sin(a), 0.0) for a in np.linspace(0, 2 * np.pi, 7)[:-1]] + [(0.0, 0.0, 1.0), (1.5, 0.0, 0.5)]
    polys = [[0, 1, 2, 3, 4, 5], [0, 6, 1], [5, 7, 0]]
    starts, totals, loop_vert = [], [], []
    for p in polys:
        starts.append(len(loop_vert))
        totals.append(len(p))
        loop_vert += p
    return np.array(co), np.array(starts), np.array(totals), np.array(loop_vert)


def rotation(axis, degrees):
    a = np.radians(degrees)
    c, s = np.cos(a), np.sin(a)
    x, y, z = np.asarray(axis, float) / np.linalg.norm(axis)
    return np.array([[c + x * x * (1 - c), x * y * (1 - c) - z * s, x * z * (1 - c) + y * s],
                     [y * x * (1 - c) + z * s, c + y * y * (1 - c), y * z * (1 - c) - x * s],
                     [z * x * (1 - c) - y * s, z * y * (1 - c) + x * s, c + z * z * (1 - c)]])


def matrix(rot, scale, translate):
    m = np.eye(4)
    m[:3, :3] = rot @ np.diag(scale)
    m[:3, 3] = translate
    return m


def object_arrays(mesh, mirrored, seed):
    co, starts, totals, loop_vert = mesh
    rng = np.random.default_rng(seed)
    loops, face_poly = exchange.polygon_corners(starts, totals, mirrored)
    faces = exchange.faces_from_loops(loops, loop_vert)
    # Values that survive the file exactly: UVs in float32, colours in bytes, mask in 1/65535 steps.
    loop_uv = rng.random((len(loop_vert), 2)).astype(np.float32).astype(np.float64)
    colors = rng.integers(0, 256, (len(co), 3)) / 255.0
    mask = rng.integers(0, 65536, len(co)) / 65535.0
    facegroups = rng.integers(0, 5, len(starts))
    return {"positions": co, "faces": faces, "uvs": loop_uv[np.maximum(loops, 0)], "colors": colors,
            "mask": mask, "groups": facegroups[face_poly]}, loops


# ---------------------------------------------------------------------------- unit tests


def test_polygon_corners():
    co, starts, totals, loop_vert = grid_with_ngon()
    loops, face_poly = exchange.polygon_corners(starts, totals)
    check(len(loops) == 9 + 3 + 1, "9 quads, a pentagon as 3 triangles, 1 triangle")
    check(list(loops[9]) == [36, 37, 38, -1] and list(loops[10]) == [36, 38, 39, -1] and list(loops[11]) == [36, 39, 40, -1],
          "pentagon fan (0, i, i+1)")
    check(list(face_poly[9:13]) == [9, 9, 9, 10], "fan faces point at their polygon")
    m, _ = exchange.polygon_corners(starts, totals, mirrored=True)
    check(list(m[0]) == [0, 3, 2, 1], "mirrored quad reversed")
    check(list(m[12]) == [41, 43, 42, -1], "mirrored triangle reversed")
    # Mirrored fan = fan of the reversed polygon (0, 4, 3, 2, 1).
    check([list(r) for r in m[9:12]] == [[36, 40, 39, -1], [36, 39, 38, -1], [36, 38, 37, -1]], "mirrored pentagon fan")


def test_canonical_and_reverse():
    f = np.array([[5, 2, 7, 1], [4, 9, 3, N]], dtype=np.uint32)
    c, r = exchange.canonical_faces(f)
    check(c.tolist() == [[1, 5, 2, 7], [3, 4, 9, N]] and r.tolist() == [3, 2], "canonical rotation keeps winding")
    rev, data = exchange.reverse_faces(f, np.arange(8).reshape(2, 4))
    check(rev.tolist() == [[5, 1, 7, 2], [4, 3, 9, N]], "reverse_faces")
    check(data.tolist() == [[0, 3, 2, 1], [4, 6, 5, 7]], "reverse_faces moves corner data along")
    check(exchange.same_topology(f, np.roll(f[:1], 1, axis=1).tolist() + [[9, 3, 4, N]]), "rotated faces are the same")
    check(not exchange.same_topology(f, rev), "reversed faces are not")
    rotated = np.array([[7, 1, 5, 2], [3, 4, 9, N]], dtype=np.uint32)
    cm = exchange.corner_map(f, rotated)
    check(all(f[i, s] == rotated[i, cm[i, s]] for i in range(2) for s in range(3)) and f[0, 3] == rotated[0, cm[0, 3]],
          "corner_map finds each corner's vertex")


def test_bridge_round_trip(tmp):
    arrays, _ = object_arrays(grid_with_ngon(), False, 1)
    path = os.path.join(tmp, "t.Bridge")
    exchange.write_bridge(path, "Grid Ünïcode.001", **arrays)
    g = exchange.read_bridge(path)
    check(g.name == "Grid_n_code_001", "Bridge name escaped like GoB (got %r)" % g.name)
    check(np.allclose(g.positions, arrays["positions"], atol=1e-6), "Bridge positions")
    check(np.array_equal(g.faces, arrays["faces"]), "Bridge faces")
    tri = arrays["faces"][:, 3] == N
    check(np.allclose(g.uvs[~tri], arrays["uvs"][~tri]) and np.allclose(g.uvs[tri, :3], arrays["uvs"][tri, :3]), "Bridge UVs")
    check(np.allclose(g.colors, arrays["colors"]), "Bridge vertexpaint")
    check(np.allclose(g.mask, arrays["mask"], atol=1e-9), "Bridge mask")
    check(np.array_equal(g.groups, arrays["groups"]), "Bridge facegroups")
    with open(path, "rb") as f:
        head = f.read(64)
    check(head.startswith(exchange.HEADER), "Bridge header as GoB writes it")


def test_manifest(tmp):
    folder = os.path.join(tmp, "m")
    check(exchange.revision(folder) == -1, "no manifest yet")
    r1 = exchange.write_manifest(folder, [{"name": "A", "file": "r1_000.Bridge"}])
    open(os.path.join(folder, "r1_000.Bridge"), "wb").close()
    check(exchange.next_file_prefix(folder) == "r2_", "next prefix")
    open(os.path.join(folder, "r2_000.Bridge"), "wb").close()
    r2 = exchange.write_manifest(folder, [{"name": "A", "file": "r2_000.Bridge"}])
    check((r1, r2) == (1, 2), "revisions count up")
    check(not os.path.exists(os.path.join(folder, "r1_000.Bridge")), "old files removed")
    check(os.path.exists(os.path.join(folder, "r2_000.Bridge")), "current files kept")
    with open(exchange.manifest_path(folder), "w") as f:
        f.write('{"format": "sculptforge-bridge", "objects": [{"name": "x", "file": "../evil"}]}')
    try:
        exchange.read_manifest(folder)
        check(False, "a manifest naming ../evil is refused")
    except ValueError:
        pass
    # Format 2 (placed or linked objects) reads; a newer one says "update the add-on".
    for version, ok in ((2, True), (3, False)):
        with open(exchange.manifest_path(folder), "w") as f:
            f.write('{"format": "sculptforge-bridge", "version": %d, "objects": []}' % version)
        try:
            exchange.read_manifest(folder)
            check(ok, "manifest version %d is refused" % version)
        except ValueError as e:
            check(not ok and "update the add-on" in str(e), "manifest version %d reads (%s)" % (version, e))
    exchange.write_manifest(folder, [], addon_version="1.3.1")
    check(exchange.read_manifest(folder).get("addon_version") == "1.3.1", "the add-on's version in its manifest")


def test_addon_versions(tmp):
    """addon.json for SculptForge, and the add-on's notice when SculptForge comes with a newer add-on."""
    root = os.path.join(tmp, "versions")
    check(exchange.addon_notice(root, "1.3.1") == "", "no app.json: nothing to say")
    exchange.write_addon_info(root, "1.3.1", "5.3.0")
    with open(os.path.join(root, "addon.json")) as f:
        check(json.load(f) == {"version": "1.3.1", "blender": "5.3.0"}, "addon.json names the add-on and Blender")
    for wanted, mine, says in (("1.3.1", "1.3.1", False), ("1.3.1", "1.2.1", True), ("1.10.0", "1.9.0", True),
                               ("1.3.1", "1.10.0", False), ("", "1.2.1", False), (None, "1.2.1", False),
                               ("1.3", "1.3.0", False), ("1.3.0", "1.3", False)):
        with open(os.path.join(root, "app.json"), "w") as f:
            json.dump({"path": "/x", "version": "0.16.16", "addon_version": wanted}, f)
        notice = exchange.addon_notice(root, mine)
        check(bool(notice) == says, "notice for add-on %s when SculptForge comes with %r: %r" % (mine, wanted, notice))
        if says:
            check("sculptforge_bridge.zip" in notice and wanted in notice and "0.16.16" in notice, "the notice says what to do")


# ---------------------------------------------------------------------------- Gaussian splats


def sample_splats(n=500, degree=3, seed=7):
    """Splats a capture could hold: values inside the ranges the PLY's logit and log can carry."""
    rng = np.random.default_rng(seed)
    q = rng.normal(size=(n, 4))
    q /= np.linalg.norm(q, axis=1, keepdims=True)
    sh = rng.normal(scale=0.4, size=(n, (degree + 1) ** 2, 3))
    return splats.SplatArrays(rng.normal(size=(n, 3)), q, np.exp(rng.uniform(-6, -1, (n, 3))),
                              rng.uniform(0.02, 0.98, n), sh)


def same_splats(a, b, what, atol=2e-5):
    """Equal splats (a and b in the same order): compared after float32, which the files hold."""
    ok = len(a) == len(b) and a.sh.shape == b.sh.shape
    err = {}
    if ok:
        # q and -q turn the same way
        sign = np.sign(np.sum(a.rotations * b.rotations, axis=1, keepdims=True))
        err = {"positions": np.abs(a.positions - b.positions).max(), "rotations": np.abs(a.rotations - sign * b.rotations).max(),
               "scales": np.abs(a.scales / b.scales - 1).max(), "opacities": np.abs(a.opacities - b.opacities).max(),
               "sh": np.abs(a.sh - b.sh).max()}
        ok = all(v < atol for v in err.values())
    check(ok, "%s: positions, rotations, scales, opacity and SH agree (%s)" % (
        what, ", ".join("%s %.2g" % kv for kv in err.items()) if err else "different sizes"))


def test_splat_files(tmp):
    a = sample_splats()
    path = os.path.join(tmp, "s.ply")
    splats.write_ply(path, a)
    header = open(path, "rb").read(4000).split(b"end_header")[0].decode()
    check("property float f_rest_44" in header and "f_rest_45" not in header, "degree 3: 45 f_rest properties")
    check(header.index("f_dc_0") < header.index("f_rest_0") < header.index("opacity") < header.index("rot_3"),
          "standard 3DGS property order")
    same_splats(a, splats.read_ply(path), "PLY round trip")
    for degree in (0, 1, 2):
        b = sample_splats(40, degree, degree)
        splats.write_ply(path, b)
        back = splats.read_ply(path)
        check(back.degree == degree, "SH degree %d kept" % degree)
        same_splats(b, back, "PLY round trip, degree %d" % degree)
    # f_rest holds red's coefficients first: coefficient 1 of green is f_rest_15 at degree 3.
    one = splats.SplatArrays([[0, 0, 0]], [[1, 0, 0, 0]], [[0.1] * 3], [0.5], np.arange(48, dtype=float).reshape(1, 16, 3))
    splats.write_ply(path, one)
    raw = open(path, "rb").read()
    cols = np.frombuffer(raw[raw.index(b"end_header\n") + 11:], dtype="<f4")
    check(cols[9 + 0] == one.sh[0, 1, 0] and cols[9 + 15] == one.sh[0, 1, 1] and cols[9 + 30] == one.sh[0, 1, 2],
          "f_rest is channel-major (the k-th coefficient of red, green, blue at k, 15 + k, 30 + k)")
    check(abs(cols[9 + 45] - 0.0) < 1e-6, "opacity 0.5 is logit 0")
    # Not splat files: a mesh PLY, ASCII.
    with open(path, "wb") as f:
        f.write(b"ply\nformat binary_little_endian 1.0\nelement vertex 1\nproperty float x\nproperty float y\n"
                b"property float z\nelement face 1\nproperty list uchar int vertex_indices\nend_header\n")
    try:
        splats.read_ply(path)
        check(False, "a mesh PLY is not read as splats")
    except ValueError:
        check(True, "a mesh PLY is not read as splats")
    # The compact .splat format: 32 bytes per splat.
    rec = bytearray()
    for i in range(3):
        rec += np.array([i, 2 * i, -i, 0.1, 0.2, 0.3], dtype="<f4").tobytes() + bytes([255, 128, 0, 200, 255, 128, 128, 128])
    dot = os.path.join(tmp, "s.splat")
    open(dot, "wb").write(bytes(rec))
    d = splats.read_dot_splat(dot)
    check(len(d) == 3 and np.allclose(d.positions[2], (2, 4, -2)) and np.allclose(d.scales[0], (0.1, 0.2, 0.3)),
          ".splat: positions and scales")
    check(np.allclose(d.colors()[0], (1.0, 128 / 255, 0.0), atol=1e-6) and abs(d.opacities[0] - 200 / 255) < 1e-6,
          ".splat: colour and opacity")
    check(np.allclose(d.rotations[0], (1, 0, 0, 0)), ".splat: rotation bytes 255,128,128,128 -> identity")


def test_splat_bake():
    a = sample_splats(60, 2, 3)
    rot = rotation((0.3, 1.0, -0.5), 41.0)
    m = matrix(rot, (2.0, 2.0, 2.0), (1.0, -2.0, 0.5))
    b = splats.baked(a, m)
    check(b.sh.shape == a.sh.shape, "turned splats keep every SH band")
    # Each splat shows the same colour from the turned camera (direction d before is rot @ d after).
    d = np.random.default_rng(5).normal(size=(len(a), 3))
    d /= np.linalg.norm(d, axis=1, keepdims=True)
    check(np.allclose(splats.eval_sh(b.sh, d @ rot.T), splats.eval_sh(a.sh, d), atol=1e-5), "baked SH: same colour, turned view")
    back = splats.baked(b, matrix(rot.T, (0.5, 0.5, 0.5), (0, 0, 0)))
    check(np.allclose(back.sh, a.sh, atol=1e-5), "turned by R then R^-1: the SH come back")
    check(np.allclose(b.positions, exchange.transform_points(m, a.positions), atol=1e-5), "baked positions")
    check(np.allclose(b.scales, a.scales * 2.0, atol=1e-6), "baked scale")
    # The covariance R S S^T R^T of a splat, before and after: the splat is the same ellipsoid, moved.
    def cov(r_q, scale):
        w, x, y, z = r_q
        r = np.array([[1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)],
                      [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)],
                      [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)]])
        return r @ np.diag(scale ** 2) @ r.T
    for i in (0, 17, 59):
        want = (rot * 2.0) @ cov(a.rotations[i], a.scales[i]) @ (rot * 2.0).T
        check(np.allclose(cov(b.rotations[i], b.scales[i]), want, atol=1e-6), "baked splat %d is the moved ellipsoid" % i)
    c = splats.baked(a, matrix(np.eye(3), (1, 1, 1), (0, 0, 1)))
    check(c.sh.shape[1] == 9 and np.array_equal(c.sh, a.sh), "a plain move leaves the SH as they are")


def test_splats_through_sculptforge(tmp, cli):
    root = os.path.join(tmp, "splat-exchange")
    out = exchange.outbox(root)
    os.makedirs(out)
    a = sample_splats(300, 3, 11)
    m = matrix(rotation((1.0, 2.0, 0.5), 37.0), (1.5, 1.5, 1.5), (0.3, -1.2, 2.0))
    splats.write_ply(os.path.join(out, "r1_splats.ply"), a)
    # A mesh and the splats in one send; the older keys are untouched.
    arrays, _ = object_arrays(grid_with_ngon(), False, 1)
    exchange.write_bridge(os.path.join(out, "r1_000.Bridge"), "Grid", **arrays)
    exchange.write_manifest(out, [{"name": "Grid", "file": "r1_000.Bridge"}], "test",
                            [{"name": "Capture ü", "file": "r1_splats.ply", "matrix_world": m.tolist()}])
    r = subprocess.run([cli, "-c", 'blender_receive folder="%s"; splat_info; blender_send folder="%s"' % (root, root)],
                       capture_output=True, text=True)
    print(r.stdout.strip())
    check(r.returncode == 0 and "300 Gaussian splats" in r.stdout and "SH degree 3" in r.stdout,
          "sculptforge-cli received the splats (%s)" % r.stderr.strip())
    if r.returncode:
        return
    manifest = exchange.read_manifest(exchange.inbox(root))
    check([o["name"] for o in manifest["objects"]] == ["Grid"], "the mesh still comes back")
    entries = manifest.get("splats", [])
    check(len(entries) == 1 and entries[0]["name"] == "Capture ü", "the splats come back under their Blender name")
    if not entries:
        return
    back = splats.read_ply(os.path.join(exchange.inbox(root), entries[0]["file"]))
    same_splats(a, back, "through SculptForge (nothing baked, SH degree 3 intact)")
    got = np.array(entries[0]["matrix_world"])
    check(np.abs(got - m).max() < 1e-5, "the object's matrix comes back (max error %.2g)" % np.abs(got - m).max())
    # No matrix: the splats come back at the origin, upright in Blender's axes.
    exchange.write_manifest(out, [], "test", [{"name": "Plain", "file": "r2_splats.ply"}])
    splats.write_ply(os.path.join(out, "r2_splats.ply"), a)
    r = subprocess.run([cli, "-c", 'blender_receive folder="%s"; blender_send folder="%s"' % (root, root)],
                       capture_output=True, text=True)
    check(r.returncode == 0, "splats alone are received (%s)" % (r.stdout + r.stderr).strip())
    entries = exchange.read_manifest(exchange.inbox(root)).get("splats", [])
    check(len(entries) == 1 and np.abs(np.array(entries[0]["matrix_world"]) - np.eye(4)).max() < 1e-6,
          "no matrix in, identity out")


# ---------------------------------------------------------------------------- through SculptForge


def test_write_read_shapes(tmp):
    shapes = [("A b", 0.25, np.array([0, 3, 7]), np.array([[0.5, 0, 0], [0, -1.5, 0.25], [1, 2, 3]])),
              ("Empty", 1.5, np.zeros(0, dtype=np.int64), np.zeros((0, 3))), ("\u00fc", -0.5, np.array([9]), np.array([[1e-4, 0, 0]]))]
    path = os.path.join(tmp, "x.shapes")
    exchange.write_shapes(path, 12, shapes)
    nv, got = exchange.read_shapes(path)
    check(nv == 12 and [g[0] for g in got] == [s[0] for s in shapes], "write_shapes / read_shapes: names and order")
    check(all(abs(g[1] - s[1]) < 1e-7 and (g[2] == s[2]).all() and np.abs(g[3] - s[3]).max(initial=0.0) < 1e-7 for g, s in zip(got, shapes)),
          "write_shapes / read_shapes: weights, indices and offsets")


def test_round_trip_through_sculptforge(tmp, cli):
    root = os.path.join(tmp, "exchange")
    out = exchange.outbox(root)
    os.makedirs(out)
    rot = rotation((1.0, 2.0, 0.5), 37.0)
    objects = [
        ("Grid", grid_with_ngon(), matrix(rot, (1.0, 1.0, 1.0), (0.3, -1.2, 2.0))),
        ("Grid.scaled", grid_with_ngon(), matrix(rot.T, (2.0, 0.5, 3.0), (-4.0, 1.0, 0.0))),
        ("Mirrored", grid_with_ngon(), matrix(np.eye(3), (-1.0, 1.0, 1.0), (1.0, 1.0, 1.0))),
        ("Hexagon ünïcode", only_ngons(), matrix(rotation((0, 0, 1), 90), (1, 1, 1), (0, 0, 5))),
    ]
    sent = {}
    entries = []
    for k, (name, mesh, m) in enumerate(objects):
        mirrored = np.linalg.det(m[:3, :3]) < 0
        arrays, _ = object_arrays(mesh, mirrored, k + 10)
        file = "r1_%03d.Bridge" % k
        exchange.write_bridge(os.path.join(out, file), name, **arrays)
        entries.append({"name": name, "file": file, "matrix_world": m.tolist()})
        sent[name] = (mesh, m, arrays)
    exchange.write_manifest(out, entries, "test")

    r = subprocess.run([cli, "-c", 'blender_receive folder="%s"; blender_send folder="%s"' % (root, root)],
                       capture_output=True, text=True)
    print(r.stdout.strip())
    check(r.returncode == 0, "sculptforge-cli ran (%s)" % r.stderr.strip())
    if r.returncode:
        return
    manifest = exchange.read_manifest(exchange.inbox(root))
    names = [o["name"] for o in manifest["objects"]]
    check(names == [o[0] for o in objects], "every object comes back under its Blender name (got %s)" % names)
    for entry in manifest["objects"]:
        name = entry["name"]
        if name not in sent:
            continue
        mesh, m, arrays = sent[name]
        g = exchange.read_bridge(os.path.join(exchange.inbox(root), entry["file"]))
        # What the add-on does on receive (update_object): into object space, and the faces compared with the
        # ones it sent (reversed for a mirrored object).
        local = exchange.transform_points(np.linalg.inv(m), g.positions)
        mirrored = np.linalg.det(m[:3, :3]) < 0
        co, starts, totals, loop_vert = mesh
        loops, face_poly = exchange.polygon_corners(starts, totals, mirrored)
        expect = exchange.faces_from_loops(loops, loop_vert)
        same = exchange.same_topology(expect, g.faces)
        check(same, "%s: same faces and winding" % name)
        err = np.abs(local - co).max()
        check(err < 1e-5, "%s: positions back in object space (max error %.2g)" % (name, err))
        # World placement in SculptForge's file: Blender world space.
        world = exchange.transform_points(m, co)
        check(np.abs(g.positions - world).max() < 1e-5, "%s: placed in the scene as in Blender" % name)
        # Placed with a negative scale, the reversed faces wind outwards again: the normals SculptForge sees
        # point the way Blender's do (here: the grid's first quad, whose Blender normal is +z before the matrix).
        f0 = g.faces[0]
        n = np.cross(g.positions[f0[1]] - g.positions[f0[0]], g.positions[f0[2]] - g.positions[f0[0]])
        p = co[mesh[3][mesh[1][0]:mesh[1][0] + 3]]
        nb = np.cross(p[1] - p[0], p[2] - p[0])
        expect_n = np.linalg.inv(m[:3, :3]).T @ nb
        check(np.dot(n, expect_n) > 0, "%s: winding faces outwards in SculptForge" % name)
        if not same:
            continue
        cm = exchange.corner_map(expect, g.faces)
        # Per loop: the UV that was sent and the one that came back.
        loop_uv_sent = np.zeros((len(loop_vert), 2))
        loop_uv_sent[loops[loops >= 0]] = arrays["uvs"][loops >= 0]
        back = np.take_along_axis(g.uvs, cm[:, :, None].repeat(2, axis=2), axis=1)
        loop_uv_back = np.zeros_like(loop_uv_sent)
        loop_uv_back[loops[loops >= 0]] = back[loops >= 0]
        check(np.allclose(loop_uv_back, loop_uv_sent, atol=1e-6), "%s: UVs" % name)
        check(g.colors is not None and np.allclose(g.colors, arrays["colors"]), "%s: vertexpaint" % name)
        check(g.mask is not None and np.allclose(g.mask, arrays["mask"], atol=1e-9), "%s: mask" % name)
        check(g.groups is not None and np.array_equal(g.groups, arrays["groups"]), "%s: facegroups" % name)

    # A second send from SculptForge: the next revision, the previous files gone.
    r = subprocess.run([cli, "-c", 'blender_receive folder="%s"; blender_send folder="%s"' % (root, root)],
                       capture_output=True, text=True)
    check(exchange.revision(exchange.inbox(root)) == 2, "SculptForge's revision counts up")
    left = sorted(f for f in os.listdir(exchange.inbox(root)) if f.startswith("r1_"))
    check(not left, "SculptForge removes its earlier files (left: %s)" % left)


def test_shapes_through_sculptforge(tmp, cli):
    """Sculpt layers (here the 52 ARKit facial shapes) travel as a shapes file beside the Bridge, which holds the base
    shape: read_shapes gives the names in order and offsets in Blender's axes (jawOpen drops the chin: -Z)."""
    root = os.path.join(tmp, "shapes")
    r = subprocess.run([cli, "-c", 'new_head; face_shapes_generate; blender_send folder="%s"' % root],
                       capture_output=True, text=True)
    check(r.returncode == 0, "sculptforge-cli new_head; face_shapes_generate; blender_send (%s)" % r.stderr.strip())
    if r.returncode:
        return
    folder = exchange.inbox(root)  # (the add-on's inbox: what SculptForge sent)
    manifest = exchange.read_manifest(folder)
    head = [o for o in manifest["objects"] if o["name"] == "Head"]
    check(len(head) == 1 and head[0].get("shapes"), "the Head object names its shapes file")
    if not head or not head[0].get("shapes"):
        return
    g = exchange.read_bridge(os.path.join(folder, head[0]["file"]))
    nv, shapes = exchange.read_shapes(os.path.join(folder, head[0]["shapes"]))
    check(nv == len(g.positions), "shapes file vertex count matches the .Bridge")
    names = [s[0] for s in shapes]
    check(len(names) == 52 and names[0] == "browDownLeft" and names[-1] == "tongueOut" and "jawOpen" in names,
          "the 52 ARKit names, in order")
    jaw = shapes[names.index("jawOpen")]
    check(len(jaw[2]) > 100 and jaw[3][:, 2].min() < -0.01, "jawOpen moves the chin down (Blender -Z)")
    check(all(s[1] == 0.0 for s in shapes), "weights are sent (all 0 after generating)")
    eyes = [o for o in manifest["objects"] if o["name"] == "Eyes"]
    check(len(eyes) == 1 and eyes[0].get("shapes"), "the Eyes Part has its eyeLook shapes too")


def test_shape_keys_through_sculptforge(tmp, cli):
    """Blender -> SculptForge -> Blender: shape keys written as the add-on writes them (offsets from the Basis, object
    space, a rotated, scaled, mirrored object) become sculpt layers on receive and come back as the same shapes: names,
    order, weights and offsets (world space, as SculptForge sends them) within 1e-5; a key that moves nothing stays."""
    root = os.path.join(tmp, "keys")
    out = exchange.outbox(root)
    os.makedirs(out)
    mesh = grid_with_ngon()
    nv = len(mesh[0])
    rng = np.random.default_rng(5)
    specs = [("Smile", 0.5, 0.05), ("mouthSmileLeft", 0.0, 0.03), ("Brow Up #2 \u00fc", 1.0, 0.08), ("Empty", 0.4, 0.0),
             ("Overdrive", 1.5, 0.02), ("Negative", -0.5, 0.04)]
    objects = [("Keyed", matrix(rotation((1.0, 2.0, 0.5), 37.0), (1.5, 0.5, 2.0), (0.3, -1.2, 2.0))),
               ("Keyed.mirrored", matrix(np.eye(3), (-1.0, 1.0, 1.0), (1.0, 1.0, 1.0)))]
    sent = {}
    entries = []
    for k, (name, m) in enumerate(objects):
        mirrored = np.linalg.det(m[:3, :3]) < 0
        arrays, _ = object_arrays(mesh, mirrored, k + 20)
        shapes = []
        for key, weight, size in specs:
            idx = np.sort(rng.choice(nv, nv // 2, replace=False)) if size else np.zeros(0, dtype=np.int64)
            off = rng.normal(0.0, size, (len(idx), 3)).astype(np.float32).astype(np.float64)
            shapes.append((key, weight, idx, off))
        file, shape_file = "r1_%03d.Bridge" % k, "r1_%03d.shapes" % k
        exchange.write_bridge(os.path.join(out, file), name, **arrays)
        exchange.write_shapes(os.path.join(out, shape_file), nv, shapes)
        entries.append({"name": name, "file": file, "shapes": shape_file, "matrix_world": m.tolist()})
        sent[name] = (m, shapes)
    exchange.write_manifest(out, entries, "test")
    r = subprocess.run([cli, "-c", 'blender_receive folder="%s"; blender_send folder="%s"' % (root, root)],
                       capture_output=True, text=True)
    print(r.stdout.strip())
    check(r.returncode == 0, "sculptforge-cli blender_receive; blender_send with shape keys (%s)" % r.stderr.strip())
    if r.returncode:
        return
    folder = exchange.inbox(root)
    manifest = exchange.read_manifest(folder)
    for entry in manifest["objects"]:
        name = entry["name"]
        if name not in sent:
            continue
        m, shapes = sent[name]
        check(bool(entry.get("shapes")), "%s: SculptForge sends its layers back as shapes" % name)
        if not entry.get("shapes"):
            continue
        got_nv, got = exchange.read_shapes(os.path.join(folder, entry["shapes"]))
        check(got_nv == nv, "%s: shapes file vertex count" % name)
        check([g[0] for g in got] == [s[0] for s in shapes], "%s: the same shape names in the same order" % name)
        check(all(abs(g[1] - s[1]) < 1e-6 for g, s in zip(got, shapes)), "%s: the same weights (also outside 0..1)" % name)
        worst = 0.0
        for g, s in zip(got, shapes):
            want = np.zeros((nv, 3))
            want[s[2]] = s[3] @ m[:3, :3].T  # SculptForge sends world-space offsets
            have = np.zeros((nv, 3))
            have[g[2]] = g[3]
            worst = max(worst, float(np.abs(have - want).max()))
        check(worst < 1e-5, "%s: offsets within 1e-5 (%.3g)" % (name, worst))


def test_carry_invariant_helpers():
    """The pure maths behind "Carry seams and UV maps": barycentric weights reproduce any linear function of position,
    components() labels the connected pieces, edge_pairs / uv_continuous find the UV borders, and weld_uvs closes
    hairline gaps without closing real ones."""
    rng = np.random.default_rng(3)
    a, b, c = rng.normal(size=(3, 50, 3))
    w = rng.dirichlet([1, 1, 1], size=50)
    p = a * w[:, :1] + b * w[:, 1:2] + c * w[:, 2:3]
    check(np.abs(exchange.barycentric(p, a, b, c) - w).max() < 1e-9, "barycentric: weights of a point in the triangle")
    uv = lambda x: np.stack([2 * x[:, 0] - x[:, 2], x[:, 1] + 0.5], axis=1)  # a linear map of position
    got = (np.stack([uv(a), uv(b), uv(c)], axis=1) * exchange.barycentric(p, a, b, c)[:, :, None]).sum(1)
    check(np.abs(got - uv(p)).max() < 1e-9, "barycentric: a linear UV map is reproduced exactly")
    off = p + 0.3 * np.cross(b - a, c - a) / np.linalg.norm(np.cross(b - a, c - a), axis=1)[:, None]
    check(np.abs(exchange.barycentric(off, a, b, c) - w).max() < 1e-9, "barycentric: a point above the plane projects")
    check(np.allclose(exchange.barycentric(p[:1], a[:1], a[:1], a[:1]), [[1, 0, 0]]), "barycentric: a degenerate triangle")

    # A long chain, a pair and a loner: three components, whatever the order of the edges.
    chain = np.arange(1999)
    lab = exchange.components(2005, np.r_[chain, 2000], np.r_[chain + 1, 2001])
    check(len(set(lab.tolist())) == 5 and lab[0] == lab[1999] and lab[2000] == lab[2001] and lab[0] != lab[2000]
          and lab[2002] not in (lab[0], lab[2000]), "components: a chain, a pair and loners (%d labels)" % len(set(lab.tolist())))
    mix = rng.permutation(1999)
    check(len(set(exchange.components(2000, chain[mix], (chain + 1)[mix]).tolist())) == 1, "components: one chain in any edge order")

    # Two quads sharing an edge (loops 0-3 and 4-7): joined while the UVs run on, split once one island moves away.
    starts, totals = np.array([0, 4]), np.array([4, 4])
    loop_vert = np.array([0, 1, 2, 3, 1, 4, 5, 2])
    loop_edge = np.array([0, 1, 2, 3, 4, 5, 6, 1])
    nxt = exchange.next_loop(starts, totals)
    check(nxt.tolist() == [1, 2, 3, 0, 5, 6, 7, 4], "next_loop wraps at the end of each polygon")
    l1, l2 = exchange.edge_pairs(loop_edge)
    check(len(l1) == 1 and {int(l1[0]), int(l2[0])} == {1, 7}, "edge_pairs: only the edge with a face on each side")
    flat = np.array([[0, 0], [1, 0], [1, 1], [0, 1], [1, 0], [2, 0], [2, 1], [1, 1]], dtype=np.float32)
    check(exchange.uv_continuous(l1, l2, loop_vert, nxt, flat, 1e-5).all(), "uv_continuous: UVs that run on across the edge")
    moved = flat.copy()
    moved[4:] += 0.5
    check(not exchange.uv_continuous(l1, l2, loop_vert, nxt, moved, 1e-5).any(), "uv_continuous: a moved island is a border")
    noisy = np.array([[0.100, 0.1], [0.101, 0.1], [0.5, 0.5], [0.102, 0.1]], dtype=np.float32)
    welded = exchange.weld_uvs(np.array([7, 7, 7, 7]), np.zeros(4, int), noisy, 0.05)
    check(np.allclose(welded[[0, 1, 3]], welded[0]) and np.allclose(welded[2], noisy[2]),
          "weld_uvs: the near corners of one vertex join, the far one (a seam's other side) stays")
    straddle = np.array([[0.099, 0.3], [0.101, 0.3], [0.5, 0.3], [0.102, 0.299]], dtype=np.float32)  # (across a 0.05 grid line)
    w2 = exchange.weld_uvs(np.full(4, 3), np.zeros(4, int), straddle, 0.05)
    check(np.allclose(w2[[0, 1, 3]], w2[0]) and np.allclose(w2[2], straddle[2]), "weld_uvs: a cluster over any grid line still joins")
    two = exchange.weld_uvs(np.full(6, 3), np.zeros(6, int), np.array([[0.1, 0.1], [0.9, 0.9], [0.101, 0.1], [0.9, 0.901], [0.1, 0.101], [0.5, 0.5]], dtype=np.float32), 0.05)
    check(np.allclose(two[[0, 2, 4]], two[0]) and np.allclose(two[[1, 3]], two[1]) and not np.allclose(two[0], two[1]) and np.allclose(two[5], [0.5, 0.5]),
          "weld_uvs: two sheets and a stray at one vertex each weld on their own")
    check(np.allclose(exchange.weld_uvs(np.array([1, 2]), np.zeros(2, int), noisy[:2], 0.05), noisy[:2]),
          "weld_uvs: corners of different vertices stay apart")


def cube_surface(n):
    """The surface of the cube [-1, 1]^3 as Blender stores it: n x n quads a side, welded corners; also the edge of
    each corner, and the island (side of the cube) of each polygon."""
    verts, index, polys, side = [], {}, [], []

    def vert(p):
        key = tuple(np.round(p, 9))
        if key not in index:
            index[key] = len(verts)
            verts.append(p)
        return index[key]

    t = np.linspace(-1.0, 1.0, n + 1)
    for axis in range(3):
        for sign in (-1.0, 1.0):
            u, v = [k for k in range(3) if k != axis]
            for i in range(n):
                for j in range(n):
                    quad = []
                    for di, dj in ((0, 0), (1, 0), (1, 1), (0, 1)):
                        p = np.zeros(3)
                        p[axis], p[u], p[v] = sign, t[i + di], t[j + dj]
                        quad.append(vert(p))
                    polys.append(quad if (sign > 0) != (axis == 1) else quad[::-1])  # (outwards: the cyclic order of u, v flips for y)
                    side.append(axis * 2 + (sign > 0))
    starts = np.arange(len(polys)) * 4
    totals = np.full(len(polys), 4)
    loop_vert = np.array(polys).ravel()
    pairs = {}
    loop_edge = np.zeros(len(loop_vert), dtype=int)
    for loop in range(len(loop_vert)):
        key = tuple(sorted((loop_vert[loop], loop_vert[exchange.next_loop(starts, totals)[loop]])))
        loop_edge[loop] = pairs.setdefault(key, len(pairs))
    return np.array(verts), starts, totals, loop_vert, loop_edge, np.array(side), pairs


def closest_on_triangles(p, a, b, c):
    """The closest point to `p` on each triangle a, b, c (n, 3) (Ericson, Real-Time Collision Detection 5.1.5)."""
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
    put((va <= 0) & ((d4 - d3) >= 0) & ((d5 - d6) >= 0),
        b + (((d4 - d3) / np.maximum((d4 - d3) + (d5 - d6), 1e-30))[:, None]) * (c - b))
    den = 1.0 / np.maximum(va + vb + vc, 1e-30)
    put(np.ones(len(a), dtype=bool), a + ab * (vb * den)[:, None] + ac * (vc * den)[:, None])
    return out


def brute_nearest(src):
    def nearest(tris, points):
        tris = np.arange(len(src["tri_verts"])) if tris is None else tris
        tv = src["tri_verts"][tris]
        a, b, c = (src["co"][tv[:, k]] for k in range(3))
        index, hit = np.zeros(len(points), dtype=int), np.zeros((len(points), 3))
        for i, q in enumerate(points):
            point = closest_on_triangles(np.broadcast_to(q, a.shape), a, b, c)
            d = np.linalg.norm(point - q, axis=1)
            index[i] = d.argmin()
            hit[i] = point[index[i]]
        return tris[index], hit
    return nearest


def island_uv(p, side, kind):
    """The UV of position `p` on cube side `side` (0..5) for UV map `kind`: "main" one island per side, planar;
    "second" two islands (the +z side, and the rest), another projection."""
    if kind == "main":
        return np.array([p[0] * 0.1 + 0.2 * (side % 3), p[1] * 0.1 + p[2] * 0.05 + 0.2 * (side // 3) + 0.5])
    return np.array([p[0] * 0.2 + (0.0 if side == 5 else 0.7), p[1] * 0.2 - p[2] * 0.1 + (0.0 if side == 5 else 0.6)])


def cube_src(n, kinds, seam_edges):
    """`carry_source`'s src for the n x n cube: UV maps `kinds` (analytic per island), seams on the cube's `seam_edges`."""
    co, starts, totals, loop_vert, loop_edge, side, pairs = cube_surface(n)
    layers = {}
    for kind in kinds:
        uv = np.zeros((len(loop_vert), 2), dtype=np.float32)
        for loop in range(len(loop_vert)):
            uv[loop] = island_uv(co[loop_vert[loop]], side[loop // 4], kind)
        layers[kind] = uv
    # Triangles as Blender's loop_triangles: (l0, l1, l2) and (l0, l2, l3) of each quad.
    loops = np.concatenate([starts[:, None] + np.array([[0, 1, 2], [0, 2, 3]])[None, k] for k in range(2)])
    tri_poly = np.concatenate([np.arange(len(starts))] * 2)
    seam = np.zeros(len(pairs), dtype=bool)
    for (v0, v1), e in pairs.items():
        p0, p1 = co[v0], co[v1]
        on_edge = (np.abs(p0) > 1 - 1e-9) & (np.abs(p1) > 1 - 1e-9)  # both ends on the same two faces
        if on_edge.sum() >= 2 and seam_edges(p0, p1):
            seam[e] = True
    labels, cut, near = exchange.carry_pieces(starts, totals, loop_vert, loop_edge, seam, layers)
    src = {"co": co, "layers": layers, "labels": labels, "seam_labels": cut, "seam_near": near, "tri_verts": loop_vert[loops], "tri_loops": loops,
           "tri_poly": tri_poly}
    return src, side


def test_carry_over_a_cube():
    """Remesh a cube with two UV maps onto a finer, offset grid: every corner has exactly the UV the old surface gives it
    (the islands' borders are the cube's edges), no corner reads the island across a seam, and the new seams are the old
    ones (12 edges' worth), not a band around them."""
    old_n, new_n = 4, 7
    src, _ = cube_src(old_n, ["main", "second"], lambda p0, p1: True)
    co, starts, totals, loop_vert, loop_edge, side, pairs = cube_surface(new_n)
    for sent in (False, True):
        ref = None
        if sent:  # SculptForge sends the main map (what its own carry produced: exact on every island)
            ref = np.zeros((len(loop_vert), 2), dtype=np.float32)
            for loop in range(len(loop_vert)):
                ref[loop] = island_uv(co[loop_vert[loop]], side[loop // 4], "main")
        layers = dict(src["layers"])
        use = dict(src)
        if sent:
            layers.pop("main")
            use = dict(src, layers=layers)
        maps, seam = exchange.carry_maps(use, co, loop_vert, starts, totals, loop_edge, len(pairs), ref, brute_nearest(src))
        check(set(maps) == set(layers), "cube (sent=%s): every UV map is carried by name (%s)" % (sent, sorted(maps)))
        # No hairline gaps: across every edge the UVs either run on exactly (welded) or split for real (an island border),
        # so a carried map has its own islands and no crumbs of single faces from closest-point noise beside a seam.
        l1, l2 = exchange.edge_pairs(loop_edge)
        nxt_new = exchange.next_loop(starts, totals)
        for kind, uv in maps.items():
            step = float(np.median(np.linalg.norm(uv[nxt_new] - uv, axis=1)))
            exact = exchange.uv_continuous(l1, l2, loop_vert, nxt_new, uv, 1e-6)
            near = exchange.uv_continuous(l1, l2, loop_vert, nxt_new, uv, 0.3 * step)
            check(bool((exact == near).all()), "cube (sent=%s): the %s map has no hairline gaps (%d of %d edges)" % (sent, kind, int((near & ~exact).sum()), len(l1)))
        for kind, uv in maps.items():
            want = np.array([island_uv(co[loop_vert[l]], side[l // 4], kind) for l in range(len(loop_vert))])
            err = np.abs(uv - want).max()
            edge = float(np.median(np.linalg.norm(want[exchange.next_loop(starts, totals)] - want, axis=1)))
            # (a corner looks up the old surface a hair inside its face, to pick its side of a seam: a few percent of an edge)
            check(err < 0.03 * edge, "cube (sent=%s): the %s map's UV is within %.1f%% of a new edge at every corner, island borders included (%.2g)"
                  % (sent, kind, 100 * err / edge, err))
        check(seam is not None and int(seam.sum()) == 12 * new_n,
              "cube (sent=%s): the seams are the cube's 12 edges, not multiplied (%d, want %d; the old mesh had %d)"
              % (sent, -1 if seam is None else int(seam.sum()), 12 * new_n, 12 * old_n))
    # Seams on four edges only (the +z side's border): the second map's islands, and nothing else, split the new mesh.
    src, _ = cube_src(old_n, ["second", "main"], lambda p0, p1: abs(p0[2] - 1) < 1e-9 and abs(p1[2] - 1) < 1e-9)
    maps, seam = exchange.carry_maps(src, co, loop_vert, starts, totals, loop_edge, len(pairs), None, brute_nearest(src))
    cut_edges = int(seam.sum()) if seam is not None else -1
    check(cut_edges >= 4 * new_n, "cube (four seams): at least the +z border is cut (%d)" % cut_edges)
    check(cut_edges <= 12 * new_n, "cube (four seams): no more than the UV borders (%d)" % cut_edges)
    check(list(maps) == ["second", "main"], "cube: the maps keep their order")
    # The main map's islands (one per side) are no seams of this mesh: with that map the one that splits, only the
    # +z border (marked) and the cube edges next to it get seams, never the far (-z) side.
    src, _ = cube_src(old_n, ["main", "second"], lambda p0, p1: abs(p0[2] - 1) < 1e-9 and abs(p1[2] - 1) < 1e-9)
    _, seam = exchange.carry_maps(src, co, loop_vert, starts, totals, loop_edge, len(pairs), None, brute_nearest(src))
    low = [e for (v0, v1), e in pairs.items() if co[v0][2] < -1 + 1e-9 and co[v1][2] < -1 + 1e-9]
    check(seam is not None and not seam[low].any(), "cube: a UV border far from any seam (the -z edges) is not made a seam")
    check(seam is not None and 4 * new_n <= int(seam.sum()) < 12 * new_n, "cube: seams stay near the marked ones (%d)" % int(seam.sum()))
    # No seams on the old mesh: nothing is added.
    src, _ = cube_src(old_n, ["main"], lambda p0, p1: False)
    _, none = exchange.carry_maps(src, co, loop_vert, starts, totals, loop_edge, len(pairs), None, brute_nearest(src))
    check(none is None, "cube (no seams): the new mesh gets none")


def slit_uv(p, side, right):
    """GH #246: the +z side's UV map with a slit: the planar UVs of `island_uv` ("main"), the right lip's moved by a gap
    that grows from nothing at the tip (y = 0.25) to 0.08 at the cube's edge (y = 1) and fades out to the right."""
    uv = island_uv(p, side, "main")
    if side == 5 and right:
        uv[0] += 0.08 * min(max((p[1] - 0.25) / 0.75, 0.0), 1.0) * max(0.0, 1.0 - p[0] / 0.5)
    return uv


def slit_src(n):
    """`carry_source`'s src for the n x n cube whose +z side has a short seam: a slit down x = 0 from the cube's edge to
    y = 0.25 (3 of 8 edges), ending inside the side (its UV map is split along it, the side is still one island)."""
    co, starts, totals, loop_vert, loop_edge, side, pairs = cube_surface(n)
    uv = np.zeros((len(loop_vert), 2), dtype=np.float32)
    for loop in range(len(loop_vert)):
        poly = loop // 4
        right = co[loop_vert[poly * 4:poly * 4 + 4]][:, 0].mean() > 0
        uv[loop] = slit_uv(co[loop_vert[loop]], side[poly], right)
    layers = {"slit": uv}
    loops = np.concatenate([starts[:, None] + np.array([[0, 1, 2], [0, 2, 3]])[None, k] for k in range(2)])
    tri_poly = np.concatenate([np.arange(len(starts))] * 2)
    seam = np.zeros(len(pairs), dtype=bool)
    for (v0, v1), e in pairs.items():
        p0, p1 = co[v0], co[v1]
        cube_edge = ((np.abs(p0) > 1 - 1e-9) & (np.abs(p1) > 1 - 1e-9)).sum() >= 2
        in_slit = abs(p0[0]) < 1e-9 and abs(p1[0]) < 1e-9 and p0[2] > 1 - 1e-9 and p1[2] > 1 - 1e-9 and min(p0[1], p1[1]) > 0.25 - 1e-9
        seam[e] = cube_edge or in_slit
    labels, cut, near = exchange.carry_pieces(starts, totals, loop_vert, loop_edge, seam, layers)
    return {"co": co, "layers": layers, "labels": labels, "seam_labels": cut, "seam_near": near, "tri_verts": loop_vert[loops], "tri_loops": loops,
            "tri_poly": tri_poly}, seam


def test_carry_a_short_seam():
    """GH #246 (0.15.0 retest): a short seam that ends inside an island (3 edges, joined to the cube's edge) is carried:
    the new mesh has a seam chain along it, the UVs split across the chain, and nothing else splits."""
    src, old_seam = slit_src(8)
    check(int(old_seam.sum()) == 12 * 8 + 3, "slit cube: 12 cube edges and 3 slit edges are seams (%d)" % int(old_seam.sum()))
    check(len(set(src["seam_labels"].tolist())) == 6, "slit cube: the slit does not split its side (6 pieces)")
    co, starts, totals, loop_vert, loop_edge, side, pairs = cube_surface(7)
    maps, seam = exchange.carry_maps(src, co, loop_vert, starts, totals, loop_edge, len(pairs), None, brute_nearest(src))
    uv = maps["slit"]
    nxt = exchange.next_loop(starts, totals)
    step = float(np.median(np.linalg.norm(uv[nxt] - uv, axis=1)))
    span = float(np.linalg.norm(uv[nxt] - uv, axis=1).max())
    check(span < 1.6 * step, "slit cube: no face smears across the slit (longest UV edge %.4f, typical %.4f)" % (span, step))
    cube_edge = lambda p0, p1: ((np.abs(p0) > 1 - 1e-9) & (np.abs(p1) > 1 - 1e-9)).sum() >= 2
    top = {e: (co[v0], co[v1]) for (v0, v1), e in pairs.items() if co[v0][2] > 1 - 1e-9 and co[v1][2] > 1 - 1e-9}
    zone = [e for e, (p0, p1) in top.items() if abs(p0[0]) < 0.3 and abs(p1[0]) < 0.3 and min(p0[1], p1[1]) > 0.1 and max(p0[1], p1[1]) < 1.01 and not cube_edge(p0, p1)]
    chain = [e for e in zone if seam[e]]
    check(len(chain) >= 2, "slit cube: a seam chain follows the slit (%d seam edges)" % len(chain))
    stray = [e for (v0, v1), e in pairs.items() if seam[e] and not cube_edge(co[v0], co[v1]) and e not in zone]
    check(not stray, "slit cube: no seam but the cube's edges and the slit's chain (%d stray)" % len(stray))
    l1, l2 = exchange.edge_pairs(loop_edge)
    split = ~exchange.uv_continuous(l1, l2, loop_vert, nxt, uv, 1e-5)
    split_edges = {int(loop_edge[l1[i]]) for i in np.flatnonzero(split)}
    ends = {e: (co[v0], co[v1]) for (v0, v1), e in pairs.items()}
    inside = {e for e in split_edges if not cube_edge(*ends[e])}
    check(inside <= set(zone) and len(inside) >= 2, "slit cube: the UVs split across the chain and nowhere else inside the sides (%d)" % len(inside))
    check(all(seam[e] for e in inside), "slit cube: every UV split is a seam")


BEV_HALF, BEV_RADIUS = 1.0, 0.2
BEV_LINE = BEV_HALF - BEV_RADIUS  # 0.8: the flat part of a side is |c| <= 0.8


def bevel_line(k):
    """The k-th grid line (0..15) of one axis of the 15 x 15 cube: 6 fine rings, 3 big cells, 6 fine rings."""
    if k <= 6:
        return -BEV_HALF + k * BEV_RADIUS / 6.0
    if k <= 9:
        return -BEV_LINE + (k - 6) * (2.0 * BEV_LINE / 3.0)
    return BEV_LINE + (k - 9) * BEV_RADIUS / 6.0


def bevel_round(q):
    """Points q on the cube's surface pulled onto the bevelled cube (radius 0.2)."""
    inner = np.clip(q, -BEV_LINE, BEV_LINE)
    d = q - inner
    return inner + BEV_RADIUS * d / np.linalg.norm(d, axis=1)[:, None]


def bevel_uv(p, q, right, cap, second):
    """GH #246 (0.15.2): the bevelled cube's UV map: the flat top is a cap island (+1.5, +0.5); the rest is one island of
    azimuthal UVs round the bottom, split along the slit (x = 0.8 on the +Y side, |z| <= 0.8) whose right lip moves by a gap
    that is biggest mid-slit, nothing at both ends, fading out to the right."""
    if cap:
        return np.array([p[0] * 0.2 + 1.5, p[1] * 0.2 + 0.5])
    theta = np.arccos(np.clip(-p[2] / np.linalg.norm(p), -1.0, 1.0))
    xy = np.linalg.norm(p[:2])
    uv = (p[:2] / xy if xy > 1e-9 else np.zeros(2)) * 0.15 * theta + 0.5
    if second:
        uv = np.array([uv[1], uv[0] * 0.8 + 0.1 * np.sin(6.0 * uv[1])])
    if right:
        along = np.sin(np.pi * np.clip((p[2] + BEV_LINE) / (2.0 * BEV_LINE), 0.0, 1.0))
        across = max(0.0, 1.0 - (p[0] - BEV_LINE) / 0.625)
        up = np.clip((q[1] - 0.375) / 0.375, 0.0, 1.0)
        uv[0] += 0.12 * along * across * up
    return uv


def bevel_slit_src(kinds):
    """`carry_source`'s src for the member's bevelled cube (15 x 15 quads a side): a cap island on top (its border is the top
    seam) and a slit of 3 edges down the +Y side's flat part along x = 0.8, both ends free inside the island. Also the slit's
    vertices, bottom to top (positions)."""
    co, starts, totals, loop_vert, loop_edge, side, pairs = cube_surface(15)
    q = np.stack([[bevel_line(int(np.rint((c + 1.0) * 7.5))) for c in co[:, a]] for a in range(3)], axis=1)
    pos = bevel_round(q)
    quads = loop_vert.reshape(-1, 4)
    cap_vert = (np.abs(q[:, 2] - 1.0) < 1e-9) & (np.abs(q[:, 0]) <= BEV_LINE + 1e-9) & (np.abs(q[:, 1]) <= BEV_LINE + 1e-9)
    cap = cap_vert[quads].all(axis=1)
    right = q[quads][:, :, 0].max(axis=1) > BEV_LINE + 1e-9
    layers = {}
    for kind in kinds:
        uv = np.zeros((len(loop_vert), 2), dtype=np.float32)
        for loop in range(len(loop_vert)):
            poly = loop // 4
            uv[loop] = bevel_uv(pos[loop_vert[loop]], q[loop_vert[loop]], right[poly], cap[poly], kind == "second")
        layers[kind] = uv
    on_slit = (np.abs(q[:, 0] - BEV_LINE) < 1e-9) & (np.abs(q[:, 1] - 1.0) < 1e-9) & (np.abs(q[:, 2]) <= BEV_LINE + 1e-9)
    seam = np.zeros(len(pairs), dtype=bool)
    poly_of_edge = {}
    for loop in range(len(loop_vert)):
        poly_of_edge.setdefault(int(loop_edge[loop]), []).append(loop // 4)
    for (v0, v1), e in pairs.items():
        two = poly_of_edge[e]
        seam[e] = (on_slit[v0] and on_slit[v1]) or (len(two) == 2 and cap[two[0]] != cap[two[1]])
    loops = np.concatenate([starts[:, None] + np.array([[0, 1, 2], [0, 2, 3]])[None, k] for k in range(2)])
    labels, cut, near = exchange.carry_pieces(starts, totals, loop_vert, loop_edge, seam, layers)
    chain = np.flatnonzero(on_slit)
    chain = chain[np.argsort(q[chain, 2])]
    src = {"co": pos, "layers": layers, "labels": labels, "seam_labels": cut, "seam_near": near, "tri_verts": loop_vert[loops],
           "tri_loops": loops, "tri_poly": np.concatenate([np.arange(len(starts))] * 2)}
    return src, pos[chain], seam


def test_carry_a_slit_to_both_ends():
    """GH #246 (0.15.2 retest, @maxyui77): the member's bevelled cube with a 3-edge slit down one side (free at both ends
    inside the island) and two UV maps, carried onto a finer cube of another grid: the new mesh has the slit's seam from end to end
    (at least 95% of its length), no seam elsewhere but the cap's border, no branch off it, and nothing smeared across it."""
    src, chain, old_seam = bevel_slit_src(["main", "second"])
    check(int(old_seam.sum()) == 12 + 3, "bevelled cube: the cap's 12 edges and the slit's 3 are seams (%d)" % int(old_seam.sum()))
    check(len(set(src["seam_labels"].tolist())) == 2, "bevelled cube: the slit does not split its side (2 pieces)")
    length = float(np.linalg.norm(np.diff(chain, axis=0), axis=1).sum())
    co, starts, totals, loop_vert, loop_edge, side, pairs = cube_surface(22)
    co = bevel_round(co * BEV_HALF)  # (the same surface on a uniform grid of another size)
    maps, seam = exchange.carry_maps(src, co, loop_vert, starts, totals, loop_edge, len(pairs), None, brute_nearest(src))
    nxt = exchange.next_loop(starts, totals)
    edge = float(np.linalg.norm(co[loop_vert[nxt]] - co[loop_vert], axis=1).mean())

    def near_chain(p, tol):
        for a, b in zip(chain[:-1], chain[1:]):
            d = b - a
            t = np.clip(np.dot(p - a, d) / np.dot(d, d), 0.0, 1.0)
            if np.linalg.norm(p - (a + t * d)) <= tol:
                return True
        return False

    segs, stray, degree = [], 0, {}
    for (v0, v1), e in pairs.items():
        if not seam[e]:
            continue
        a, b = co[v0], co[v1]
        mid = (a + b) / 2.0
        if mid[2] > BEV_HALF - 0.04 and abs(max(abs(mid[0]), abs(mid[1])) - BEV_LINE) < 0.75 * edge:
            continue  # (the cap's border)
        degree[v0] = degree.get(v0, 0) + 1
        degree[v1] = degree.get(v1, 0) + 1
        if near_chain(mid, edge):
            segs.append((a, b))
        else:
            stray += 1

    def to_seg(p, a, b):
        d = b - a
        t = np.clip(np.dot(p - a, d) / max(np.dot(d, d), 1e-30), 0.0, 1.0)
        return float(np.linalg.norm(p - (a + t * d)))

    covered = 0.0
    for a, b in zip(chain[:-1], chain[1:]):
        steps = max(1, int(np.ceil(np.linalg.norm(b - a) / (0.25 * edge))))
        for k in range(steps):
            p = a + (b - a) * ((k + 0.5) / steps)
            if any(to_seg(p, sa, sb) <= 0.75 * edge for sa, sb in segs):
                covered += np.linalg.norm(b - a) / steps
    ends = (chain[0], chain[-1])
    branches = sum(1 for d in degree.values() if d >= 3)
    spurs = sum(1 for v, d in degree.items() if d == 1 and all(np.linalg.norm(co[v] - e) > 2.5 * edge for e in ends))
    print("  bevelled cube slit: %.2f long, new edge %.3f; %d seam edges cover %.1f%%, stray %d, branch vertices %d, spurs %d"
          % (length, edge, len(segs), 100.0 * covered / length, stray, branches, spurs))
    check(covered >= 0.95 * length, "bevelled slit: the seam covers at least 95%% of the slit's length (%.1f%%)" % (100.0 * covered / length))
    check(stray == 0, "bevelled slit: no seam but the cap's border and the slit's (%d stray)" % stray)
    check(branches == 0, "bevelled slit: no branch off the slit's chain (%d)" % branches)
    check(spurs == 0, "bevelled slit: no stub end along the chain (%d)" % spurs)
    # Along the middle of the slit (the gap is 0.07 or more) every corner next to it has the UV of its own lip (the face's
    # side) as the UV map gives it, give or take the way a corner beyond the slit is held on the edge: never a gap off.
    nl = len(loop_vert)
    face_of = np.repeat(np.arange(len(starts)), totals)
    mid_x = np.zeros(len(starts))
    np.add.at(mid_x, face_of, co[loop_vert][:, 0])
    mid_x /= totals
    for name in ("main", "second"):
        worst = 0.0
        for loop in range(nl):
            p = co[loop_vert[loop]]
            if p[1] < BEV_HALF - 0.003 or abs(p[2]) > 0.475 or abs(p[0] - BEV_LINE) > 3.0 * edge:
                continue
            q = np.array([p[0], BEV_HALF, p[2]])
            lip = mid_x[face_of[loop]]
            err = float(np.linalg.norm(maps[name][loop] - bevel_uv(p, q, lip > BEV_LINE, False, name == "second")))
            if abs(lip - BEV_LINE) < 0.2 * edge:  # (a face on the slit's line: either lip)
                err = min(err, float(np.linalg.norm(maps[name][loop] - bevel_uv(p, q, lip <= BEV_LINE, False, name == "second"))))
            worst = max(worst, err)
        print("    UV next to the slit (%s): worst %.4f" % (name, worst))
        check(worst < 0.035, "bevelled slit (%s): every corner next to the slit is on its own lip, never a gap off (worst %.4f)" % (name, worst))


def side_uv(p, side):
    """UV of a point of the cube [-1, 1]^3 on side `side` (axis * 2 + positive): planar, an island 1.0 apart from the next."""
    axis = side // 2
    u, v = [k for k in range(3) if k != axis]
    return np.array([0.2 * p[u] + side % 3, 0.2 * p[v] + side // 3])


def test_uv_survives_quad_remesh(tmp, cli):
    """GH #246: a cube with six UV islands goes to SculptForge, is Quad Remeshed (5 x the faces), and comes back with
    its UV map (the one the add-on sends is the active one), no face reading the island across a cube edge."""
    root = os.path.join(tmp, "uv-remesh")
    out = exchange.outbox(root)
    os.makedirs(out)
    co, starts, totals, loop_vert, loop_edge, side, pairs = cube_surface(8)
    co = co / (np.abs(co) ** 6).sum(axis=1)[:, None] ** (1 / 6)  # a rounded cube (as in the report), the islands still its six sides
    loops, face_poly = exchange.polygon_corners(starts, totals, False)
    faces = exchange.faces_from_loops(loops, loop_vert)
    loop_uv = np.array([side_uv(co[loop_vert[l]], side[l // 4]) for l in range(len(loop_vert))], dtype=np.float32)
    exchange.write_bridge(os.path.join(out, "r1_000.Bridge"), "UVCube", co, faces, uvs=loop_uv[np.maximum(loops, 0)])
    exchange.write_manifest(out, [{"name": "UVCube", "file": "r1_000.Bridge", "matrix_world": np.eye(4).tolist()}], "test")
    script = 'blender_receive folder="%s"; qremesh target=600 symmetry=x; blender_send folder="%s"' % (root, root)
    r = subprocess.run([cli, "-c", script], capture_output=True, text=True)
    print(r.stdout.strip())
    check(r.returncode == 0, "sculptforge-cli ran the Quad Remesh (%s)" % r.stderr.strip())
    if r.returncode:
        return
    check("UV map kept" in r.stdout, "Quad Remesh says the UV map was kept")
    manifest = exchange.read_manifest(exchange.inbox(root))
    g = exchange.read_bridge(os.path.join(exchange.inbox(root), manifest["objects"][0]["file"]))
    check(g.uvs is not None, "the remeshed Part comes back with its UVs (the active UV map)")
    if g.uvs is None:
        return
    count = np.where(g.faces[:, 3] != N, 4, 3)
    corner = np.arange(4)[None, :] < count[:, None]
    island = np.rint(g.uvs).astype(int)
    id_ = island[:, :, 0] + 3 * island[:, :, 1]
    first = id_[:, :1]
    check(bool((id_[corner] == np.broadcast_to(first, id_.shape)[corner]).all()), "no face has corners in two islands (no bleed across a seam)")
    check(set(np.unique(id_[corner]).tolist()) == set(range(6)), "all six islands are there (%s)" % sorted(set(np.unique(id_[corner]).tolist())))
    worst = 0.0
    for f in range(len(g.faces)):
        for k in range(count[f]):
            worst = max(worst, float(np.abs(g.uvs[f, k] - side_uv(g.positions[g.faces[f, k]], int(id_[f, k]))).max()))
    check(worst < 0.1, "every corner's UV is where the old surface puts it (worst %.3f)" % worst)
    # The seams: the faces on the two sides of an edge differ in island along (about) the cube's 12 edges.
    edge_count = {}
    for f in range(len(g.faces)):
        ring = [int(g.faces[f, k]) for k in range(count[f])]
        for k in range(count[f]):
            key = tuple(sorted((ring[k], ring[(k + 1) % count[f]])))
            edge_count.setdefault(key, set()).add(int(id_[f, 0]))
    seams = sum(1 for v in edge_count.values() if len(v) == 2)
    # Islands as Blender sees them: faces joined across an edge whose two ends have the same UVs on both sides.
    ends = {}
    for f in range(len(g.faces)):
        for k in range(count[f]):
            a, b = int(g.faces[f, k]), int(g.faces[f, (k + 1) % count[f]])
            ends.setdefault((min(a, b), max(a, b)), []).append((f, {a: tuple(g.uvs[f, k]), b: tuple(g.uvs[f, (k + 1) % count[f]])}))
    join = [(x[0][0], x[1][0]) for x in ends.values() if len(x) == 2 and x[0][1] == x[1][1]]
    label = exchange.components(len(g.faces), np.array([j[0] for j in join]), np.array([j[1] for j in join]))
    islands = len(set(label.tolist()))
    print("  islands after the Quad Remesh: %d, faces in each %s" % (islands, sorted(np.bincount(label).tolist())))
    check(islands == 6, "the six islands stay six: no island splits, no crumbs of single faces (%d)" % islands)
    along = 12 * np.sqrt(len(g.faces) / 6.0)  # the cube's 12 edges, each as long as a side's row of quads
    print("  seam edges after the Quad Remesh: %d (the 12 cube edges are %d long, 96 before)" % (seams, round(along)))
    check(0.9 * along <= seams <= 1.5 * along, "the seams follow the cube's edges, not multiplied (%d, edges %d)" % (seams, round(along)))
    check(not any(len(x) == 1 for x in ends.values()), "the remeshed Part is closed")


def catmull_clark(co, polys):
    """One Catmull-Clark step of a closed polygon mesh: (positions, quads), SculptForge's numbering (the vertices,
    then one per edge, then one per polygon)."""
    co = np.asarray(co, dtype=np.float64)
    edges, elist = {}, []
    for p in polys:
        for i in range(len(p)):
            a, b = p[i], p[(i + 1) % len(p)]
            k = (min(a, b), max(a, b))
            if k not in edges:
                edges[k] = len(elist)
                elist.append(k)
    ef = [[] for _ in elist]
    for fi, p in enumerate(polys):
        for i in range(len(p)):
            a, b = p[i], p[(i + 1) % len(p)]
            ef[edges[(min(a, b), max(a, b))]].append(fi)
    fp = np.array([co[list(p)].mean(axis=0) for p in polys])
    ep = np.array([(co[a] + co[b] + fp[ef[e][0]] + fp[ef[e][1]]) / 4 for e, (a, b) in enumerate(elist)])
    vf = [[] for _ in co]
    ve = [[] for _ in co]
    for fi, p in enumerate(polys):
        for v in p:
            vf[v].append(fi)
    for e, (a, b) in enumerate(elist):
        ve[a].append(e)
        ve[b].append(e)
    vp = np.zeros_like(co)
    for v in range(len(co)):
        n = len(vf[v])
        r = np.array([(co[elist[e][0]] + co[elist[e][1]]) / 2 for e in ve[v]]).mean(axis=0)
        vp[v] = (fp[vf[v]].mean(axis=0) + 2 * r + (n - 3) * co[v]) / n
    nv = len(co)
    quads = []
    for fi, p in enumerate(polys):
        for i in range(len(p)):
            a, b, z = p[i], p[(i + 1) % len(p)], p[(i - 1) % len(p)]
            quads.append((a, nv + edges[(min(a, b), max(a, b))], nv + len(elist) + fi, nv + edges[(min(a, z), max(a, z))]))
    return np.vstack([vp, ep, fp]), quads


def test_multires_pairing():
    cube = np.array([(x, y, z) for z in (-1, 1) for y in (-1, 1) for x in (-1, 1)], dtype=float)
    polys = [(0, 1, 3, 2), (4, 6, 7, 5), (0, 4, 5, 1), (2, 3, 7, 6), (0, 2, 6, 4), (1, 5, 7, 3)]
    pure, quads = cube, polys
    for _ in range(2):
        pure, quads = catmull_clark(pure, quads)
    faces = np.array(quads, dtype=np.uint32)
    # Blender's numbering: a shuffle, and positions a little off (it evaluates the limit surface, not the control mesh).
    rng = np.random.default_rng(3)
    order = rng.permutation(len(pure))  # Blender's vertex j is ours order[j]
    where = np.argsort(order)  # ours i is Blender's where[i]
    theirs = pure[order] * 0.97 + rng.normal(0, 0.004, pure.shape)
    their_faces = where[faces.astype(np.int64)].astype(np.uint32)[rng.permutation(len(faces))]
    pair = exchange.multires_pairing(pure, faces, theirs, their_faces)
    check(np.array_equal(pair, where), "the pairing finds Blender's numbering of a twice divided cube")
    top = pure + 0.05 * np.stack([np.sin(4 * pure[:, 1]), np.cos(3 * pure[:, 2]), np.sin(5 * pure[:, 0])], axis=1)
    check(np.allclose(exchange.multires_target(top, pair)[where], top), "the top level lands in Blender's order")
    wrong = their_faces.copy()
    wrong[0] = wrong[1]
    try:
        exchange.multires_pairing(pure, faces, theirs, wrong)
        check(False, "levels with other faces are refused")
    except ValueError as e:
        check("same faces" in str(e), "levels with other faces are refused (%s)" % e)
    try:
        exchange.multires_pairing(pure, faces, theirs[:-1], their_faces)
        check(False, "levels with other vertex counts are refused")
    except ValueError:
        pass
    try:
        exchange.multires_pairing(pure, faces, theirs + 5.0, their_faces)
        check(False, "levels far apart are refused")
    except ValueError as e:
        check("nearby" in str(e), "levels far apart are refused (%s)" % e)


def test_multires_manifest_and_size(tmp):
    base = {"format": exchange.FORMAT, "version": 1, "revision": 1}
    for field, value in (("top", "../x.Bridge"), ("pure", "/etc/passwd"), ("top", "C:\\x.Bridge"), ("pure", "")):
        multires = {"levels": 2, "top": "r1_000.top.Bridge", "pure": "r1_000.pure.Bridge"}
        multires[field] = value
        folder = os.path.join(tmp, "mr_%s_%d" % (field, len(value)))
        os.makedirs(folder, exist_ok=True)
        with open(os.path.join(folder, "manifest.json"), "w") as f:
            json.dump(dict(base, objects=[{"name": "A", "file": "r1_000.Bridge", "multires": multires}]), f)
        try:
            exchange.read_manifest(folder)
            check(False, "multires %s %r is refused" % (field, value))
        except ValueError:
            pass
    folder = os.path.join(tmp, "mr_shapes")
    os.makedirs(folder, exist_ok=True)
    with open(os.path.join(folder, "manifest.json"), "w") as f:
        json.dump(dict(base, objects=[{"name": "A", "file": "a.Bridge", "shapes": "../a.shapes"}]), f)
    try:
        exchange.read_manifest(folder)
        check(False, "a shapes name outside the folder is refused")
    except ValueError:
        pass
    folder = os.path.join(tmp, "mr_ok")
    os.makedirs(folder, exist_ok=True)
    with open(os.path.join(folder, "manifest.json"), "w") as f:
        json.dump(dict(base, objects=[{"name": "A", "file": "a.Bridge", "shapes": "a.shapes",
                                       "multires": {"levels": 2, "top": "a.top.Bridge", "pure": "a.pure.Bridge"}}]), f)
    check(exchange.read_manifest(folder) is not None, "plain multires and shapes names are accepted")
    check(not exchange.multires_too_big(6, 2) and not exchange.multires_too_big(1000, 5), "small levels pass the size cap")
    check(exchange.multires_too_big(1000, 6) and exchange.multires_too_big(6, 16) and exchange.multires_too_big(6, 0),
          "levels past 4 million faces (or 16, or 0) are refused before subdividing")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--cli", help="sculptforge-cli, for the round trip through SculptForge")
    args = ap.parse_args()
    with tempfile.TemporaryDirectory() as tmp:
        test_polygon_corners()
        test_canonical_and_reverse()
        test_bridge_round_trip(tmp)
        test_manifest(tmp)
        test_addon_versions(tmp)
        test_write_read_shapes(tmp)
        test_splat_files(tmp)
        test_splat_bake()
        test_carry_invariant_helpers()
        test_carry_over_a_cube()
        test_carry_a_short_seam()
        test_multires_pairing()
        test_multires_manifest_and_size(tmp)
        test_carry_a_slit_to_both_ends()
        if args.cli:
            test_splats_through_sculptforge(tmp, args.cli)
            test_round_trip_through_sculptforge(tmp, args.cli)
            test_uv_survives_quad_remesh(tmp, args.cli)
            test_shapes_through_sculptforge(tmp, args.cli)
            test_shape_keys_through_sculptforge(tmp, args.cli)
    if failures:
        print("%d check(s) failed" % len(failures))
        return 1
    print("all checks passed")
    return 0


if __name__ == "__main__":
    sys.exit(main())
