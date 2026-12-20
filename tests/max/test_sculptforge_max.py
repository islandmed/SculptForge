# SculptForge - open source digital sculpting
# SPDX-License-Identifier: GPL-3.0-or-later
#
#   python3 tests/max/test_sculptforge_max.py [--cli path/to/sculptforge-cli]
#
# The 3ds Max script (integrations/max/sculptforge_max.py) without 3ds Max: its folder protocol, OBJ and quad code
# with plain Python, and Send / Get against a small mocked pymxs (a scene of nodes whose "snapshot" and "attach"
# calls work on real lists). With --cli, what the script sends goes through SculptForge (max_receive, then max_send)
# and comes back into the mocked scene, replacing the meshes by name. NOT run inside a real 3ds Max: the mock only
# knows the pymxs calls the script makes, taken from the MAXScript reference.
import argparse
import json
import os
import shutil
import subprocess
import sys
import tempfile
import types
from contextlib import contextmanager

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "..", "integrations", "max"))

failures = 0


def check(cond, what):
    global failures
    if not cond:
        failures += 1
        print("FAILED: " + what)


class P3(object):
    def __init__(self, x, y=0.0, z=0.0):
        self.x, self.y, self.z = x, y, z


class Tri(object):
    """A TriMesh value: Z-up positions, faces (1-based), hidden edges, a map channel 1."""

    def __init__(self):
        self.verts, self.faces, self.vis, self.map_verts, self.map_faces, self.smooth = [], [], {}, [], [], {}
        self.maps = False

    numverts = property(lambda s: len(s.verts))
    numfaces = property(lambda s: len(s.faces))


class Node(object):
    _handles = 0

    def __init__(self, name, tri, cls="Editable_Poly", modifiers=0):
        Node._handles += 1
        self.name, self.handle, self.tri, self.modifiers_count = name, Node._handles, tri, modifiers
        self.cls, self.deleted, self.material = cls, False, "mat_" + name
        self.modifiers = types.SimpleNamespace(count=modifiers)

    @property
    def baseobject(self):
        return types.SimpleNamespace(cls=self.cls)


def cube_tri(scale=1.0):
    """A cube of six quads (each two triangles, the diagonal hidden), Z-up, with UVs."""
    t = Tri()
    t.verts = [(x * scale, y * scale, z * scale) for z in (-1, 1) for y in (-1, 1) for x in (-1, 1)]
    quads = [(1, 2, 4, 3), (5, 7, 8, 6), (1, 5, 6, 2), (3, 4, 8, 7), (1, 3, 7, 5), (2, 6, 8, 4)]
    t.maps, t.map_verts = True, [(0, 0), (1, 0), (1, 1), (0, 1)]
    for q in quads:
        for tri, mf in (((q[0], q[1], q[2]), (1, 2, 3)), ((q[0], q[2], q[3]), (1, 3, 4))):
            t.faces.append(tri)
            t.map_faces.append(mf)
            f = len(t.faces)
            diagonal = 3 if tri[0] == q[0] and tri[1] == q[1] else 1  # the edge q0-q2: v3->v1 / v1->v2
            for e in (1, 2, 3):
                t.vis[(f, e)] = e != diagonal
    return t


class FakeRt(object):
    GeometryClass, Editable_mesh, Editable_Poly = "Geometry", "Editable_mesh", "Editable_Poly"

    def __init__(self, folder):
        self.nodes, self.selection, self.folder, self.messages, self.macros_made = [], [], folder, [], []
        self.polyop = types.SimpleNamespace(deleteFaces=self._delete, attach=self._attach)
        self.meshop = types.SimpleNamespace(
            getMapSupport=lambda m, c: m.maps, getNumMapVerts=lambda m, c: len(m.map_verts),
            getMapVert=lambda m, c, i: P3(*m.map_verts[i - 1], 0), getMapFace=lambda m, c, f: P3(*m.map_faces[f - 1]),
            setMapSupport=self._set_map_support, setNumMapVerts=lambda m, c, n: setattr(m, "map_verts", [None] * n),
            setMapVert=lambda m, c, i, p: m.map_verts.__setitem__(i - 1, (p.x, p.y)),
            setNumMapFaces=lambda m, c, n: setattr(m, "map_faces", [None] * n),
            setMapFace=lambda m, c, f, p: m.map_faces.__setitem__(f - 1, (int(p.x), int(p.y), int(p.z))),
            deleteFaces=self._delete, attach=self._attach)
        self.maxOps = types.SimpleNamespace(getNodeByHandle=self._by_handle)
        self.pathConfig = types.SimpleNamespace(getDir=lambda n: folder)
        self.units = types.SimpleNamespace(SystemType="#Centimeters")
        self.macros = types.SimpleNamespace(new=lambda *a: self.macros_made.append(a))

    geometry = property(lambda s: [n for n in s.nodes if not n.deleted])
    Name = staticmethod(lambda n: ("name", n))
    Point3 = P3

    def TriMesh(self):
        return Tri()

    def _set_map_support(self, m, c, on):
        m.maps = on

    def _by_handle(self, h):
        return next((n for n in self.nodes if n.handle == h), None)

    def isDeleted(self, n):
        return n.deleted

    def canConvertTo(self, n, cls):
        return True

    def superClassOf(self, n):
        return self.GeometryClass

    def classOf(self, base):
        return base.cls

    def snapshotAsMesh(self, node):
        return node.tri

    def getVert(self, m, i):
        return P3(*m.verts[i - 1])

    def getFace(self, m, f):
        return P3(*m.faces[f - 1])

    def getEdgeVis(self, m, f, e):
        return m.vis[(f, e)]

    def setNumVerts(self, m, n):
        m.verts = [None] * n

    def setVert(self, m, i, p):
        m.verts[i - 1] = (p.x, p.y, p.z)

    def setNumFaces(self, m, n):
        m.faces = [None] * n

    def setFace(self, m, f, a, b, c):
        m.faces[f - 1] = (a, b, c)

    def setFaceSmoothGroup(self, m, f, g):
        m.smooth[f] = g

    def setEdgeVis(self, m, f, e, vis):
        m.vis[(f, e)] = vis

    def mesh(self, mesh=None):
        n = Node("Object%03d" % (len(self.nodes) + 1), mesh, "Editable_mesh")
        self.nodes.append(n)
        return n

    def convertToPoly(self, node):
        node.cls = "Editable_Poly"

    def _delete(self, node, which):
        check(which == ("name", "all"), "deleteFaces gets #all")
        node.tri = Tri()

    def _attach(self, node, other, attachMat=None):
        check(attachMat == ("name", "neither"), "attach keeps the materials (attachMat #neither)")
        node.tri = other.tri
        other.deleted = True

    def messageBox(self, text, title=""):
        self.messages.append(text)

    def displayTempPrompt(self, text, ms):
        self.messages.append(text)

    def getSavePath(self, caption="", initialDir=""):
        return self.folder_pick

    def execute(self, text):
        self.messages.append("execute")


def install_fake_max(folder):
    rt = FakeRt(folder)
    rt.folder_pick = folder
    pymxs = types.ModuleType("pymxs")
    pymxs.runtime = rt

    @contextmanager
    def undo(state, label=""):
        rt.undo_labels = getattr(rt, "undo_labels", []) + [label]
        yield

    @contextmanager
    def redraw(state):
        yield

    pymxs.undo, pymxs.redraw = undo, redraw
    sys.modules["pymxs"] = pymxs
    return rt


def faces_of(obj_text):
    return [line.split()[1:] for line in obj_text.splitlines() if line.startswith("f ")]


def test_format(sm):
    check(sm.safe_name("Box 01") == "Box_01" and sm.safe_name("3D head") == "_3D_head" and sm.safe_name("") == "Part",
          "safe_name: letters, digits, '_'; not a digit first; empty is Part")
    check(len(sm.safe_name("x" * 1000)) == sm.MAX_NAME and len(sm.safe_name("9" + "x" * 1000)) == sm.MAX_NAME,
          "safe_name: capped")
    check(sm.unique_names(["A B", "A_B", "A B"]) == ["A_B", "A_B1", "A_B2"], "unique_names: Name, Name1, Name2")
    check(sm.file_name_ok("r1_000.obj") and sm.file_name_ok("a-b.c.OBJ"), "file_name_ok: plain obj names")
    for bad in ("", ".obj", "../x.obj", "..obj", "a..b.obj", "/etc/x.obj", "C:\\x.obj", "c:x.obj", "a/b.obj", "a\\b.obj",
                "x.ms", "x.py", "x.obj.py", "x obj.obj", ".hidden.obj", "x\n.obj", "a" * 70 + ".obj", None, 5):
        check(not sm.file_name_ok(bad), "file_name_ok refuses %r" % (bad,))

    text = sm.write_manifest([("Box_01", "r3_000.obj")], 3, "1.0.0", "centimeters", "abc")
    m = sm.parse_manifest(text)
    check(m["revision"] == 3 and m["objects"] == [("Box_01", "r3_000.obj")] and m["writer"] == "abc"
          and m["sender"] == "max", "manifest: round trip")
    good = {"format": sm.FORMAT, "version": 1, "revision": 1, "objects": []}
    for what, change in (("format", {"format": "sculptforge-maya"}), ("newer version", {"version": 2}),
                         ("bool version", {"version": True}), ("negative revision", {"revision": -1}),
                         ("fraction", {"revision": 1.5}), ("objects", {"objects": {}}),
                         ("long sender", {"sender": "x" * 65}),
                         ("traversal", {"objects": [{"name": "a", "file": "../x.obj"}]}),
                         ("twice", {"objects": [{"name": "a", "file": "x.obj"}] * 2}),
                         ("no file", {"objects": [{"name": "a"}]}),
                         ("too many", {"objects": [{"name": "a", "file": "f%d.obj" % i} for i in range(257)]})):
        try:
            sm.parse_manifest(json.dumps(dict(good, **change)))
            check(False, "manifest refuses " + what)
        except ValueError:
            pass
    try:
        sm.parse_manifest("{" + " " * sm.MAX_MANIFEST_BYTES + "}")
        check(False, "manifest refuses a huge file")
    except ValueError:
        pass

    check(sm.from_yup(sm.to_yup((1.0, 2.0, 3.0))) == (1.0, 2.0, 3.0) and sm.to_yup((0, 1, 0)) == (0, 0, -1),
          "Z-up <-> Y-up are inverse; Max's +Y goes to -Z")

    # Triangulate then merge: quads come back as quads, a pentagon as a quad and a triangle.
    polys = [[(0, None), (1, None), (2, None), (3, None)], [(4, None), (5, None), (6, None)],
             [(10, None), (11, None), (12, None), (13, None), (14, None)]]
    tris, hidden = sm.triangulate(polys)
    check(len(tris) == 2 + 1 + 3, "triangulate: n-2 triangles each")
    merged = sm.merge_quads(tris, hidden)
    check([len(p) for p in merged] == [4, 3, 4, 3], "merge_quads: quad, triangle, pentagon -> quad + triangle (%s)" % merged)
    ring = [c[0] for c in merged[0]]
    check(ring in ([3, 0, 1, 2], [0, 1, 2, 3], [1, 2, 3, 0], [2, 3, 0, 1]), "merge_quads: the quad keeps its winding (%s)" % ring)
    tmp = tempfile.mkdtemp()
    try:
        with open(os.path.join(tmp, "a.obj"), "w") as f:
            f.write("v 0 0 0\nv 1 0 0\nv 1 1 0\nv 0 1 0\nvt 0 0\nvt 1 0\nvt 1 1\nvt 0 1\nvn 0 0 1\n"
                    "f 1/1/1 2/2/1 3/3/1 4/4/1\nf -4 -3 -2\no x\ng y\ns 1\nusemtl m\n")
        verts, uvs, fs = sm.parse_obj(os.path.join(tmp, "a.obj"))
        check(len(verts) == 4 and len(uvs) == 4 and len(fs) == 2 and fs[0][2] == (2, 2) and fs[1] == [(0, None), (1, None), (2, None)],
              "parse_obj: v/vt/vn, negative indices, other lines ignored")
        with open(os.path.join(tmp, "b.obj"), "w") as f:
            f.write("v 0 0 0\nf 1 2 3\n")
        try:
            sm.parse_obj(os.path.join(tmp, "b.obj"))
            check(False, "parse_obj refuses a face outside the file")
        except ValueError:
            pass
    finally:
        shutil.rmtree(tmp, ignore_errors=True)


def test_macro_script(sm):
    """The macro text survives paths with quotes and backslashes: undo MAXScript's string escapes, run the Python."""
    import re
    for folder in ("C:/Users/Artist/Documents/SculptForge", "C:/Users/O'Brien/SculptForge", 'D:/say "hi"/x',
                   "C:\\Users\\a\\b", "C:/Users/Jos\u00e9/\u30c4\u30fc\u30eb", "x'; import os; os.remove('y')#"):
        text = sm.macro_script(folder, "send_to_sculptforge")
        m = re.fullmatch(r'python\.Execute "((?:[^"\\]|\\.)*)"', text)
        check(m is not None, "macro: one MAXScript string for %r (%s)" % (folder, text))
        if not m:
            continue
        code = re.sub(r"\\(.)", r"\1", m.group(1))  # MAXScript: \\ -> \, \" -> "
        called, saved = [], list(sys.path)
        stub = types.ModuleType("sculptforge_max")
        stub.send_to_sculptforge = lambda: called.append(sys.path[0])
        sys.modules["sculptforge_max"] = stub
        try:
            exec(code, {})
        finally:
            sys.modules["sculptforge_max"] = sm
            sys.path[:] = saved
        check(called == [folder], "macro: the folder arrives intact in sys.path for %r (got %r)" % (folder, called))


def run_scene(sm, tmp, cli):
    folder = os.path.join(tmp, "exchange")
    os.makedirs(folder)
    rt = install_fake_max(folder)
    sm._rt = lambda: rt
    sm._state.update({"folder": "", "seen": None, "stamp": None, "sent": {}, "timer": None, "watch": False})
    sm.start_watch = lambda: True  # (no Qt here: the timer's body, _poll, is called by hand below)
    box = os.path.join(folder, sm.TO_SCULPTFORGE)
    out = os.path.join(folder, sm.FROM_SCULPTFORGE)

    body = Node("Box 01", cube_tri(2.0))
    sphereish = Node("Plain", cube_tri(1.0), "Editable_mesh")
    modded = Node("Modded", cube_tri(1.0), "Box", modifiers=1)
    rt.nodes = [body, sphereish, modded]

    rt.selection = []
    sm.send_to_sculptforge()
    check("select one or more meshes first" in rt.messages and not os.path.exists(box), "send: nothing selected, nothing written")
    rt.selection = [body, sphereish]
    sm.send_to_sculptforge()
    check(sm._state["folder"] == folder, "send: asks for the folder once and remembers it")
    m = sm.read_manifest(box)
    check(m and m["revision"] == 1 and [n for n, _ in m["objects"]] == ["Box_01", "Plain"], "send: manifest lists the selection")
    text = open(os.path.join(box, m["objects"][0][1])).read()
    fs = faces_of(text)
    check(len(fs) == 6 and all(len(f) == 4 and all("/" in c for c in f) for f in fs), "send: six quads with UVs (%d faces)" % len(fs))
    vs = [tuple(map(float, l.split()[1:])) for l in text.splitlines() if l.startswith("v ")]
    check(len(vs) == 8 and max(v[1] for v in vs) == 2.0 and min(v[1] for v in vs) == -2.0, "send: positions are Y-up")
    check(m and os.path.exists(os.path.join(box, "manifest.json")) and json.load(open(os.path.join(box, "manifest.json")))["writer"] == sm.WRITER,
          "send: this session's writer id is in the manifest")
    victim = os.path.join(tmp, "victim.txt")
    open(victim, "w").write("keep me")
    try:
        os.symlink(victim, os.path.join(box, "r2_000.obj"))
        os.symlink(victim, os.path.join(box, "manifest.json.tmp"))
    except (OSError, AttributeError):
        pass
    sm.send_to_sculptforge()
    check(open(victim).read() == "keep me", "send: a planted link is not written through")
    m2 = sm.read_manifest(box)
    check(m2["revision"] == 2 and not os.path.exists(os.path.join(box, m["objects"][0][1])),
          "a second send: next revision, old files removed")

    if cli:
        r = subprocess.run([cli, "-c", 'max_receive folder="%s"; max_send folder="%s"' % (folder, folder)],
                           capture_output=True, text=True)
        check(r.returncode == 0, "sculptforge-cli max_receive; max_send (%s %s)" % (r.stdout, r.stderr))
    else:  # what SculptForge's max_send writes
        os.makedirs(out)
        for k in range(2):
            polys = [[(0, None), (1, None), (3, None), (2, None)]]
            sm.write_obj(os.path.join(out, "r1_%03d.obj" % k), [(0, 0, 0), (1, 0, 0), (0, 0, -1), (1, 0, -1)], polys)
        sm.write_atomically(os.path.join(out, "manifest.json"),
                            sm.write_manifest([("Box_01", "r1_000.obj"), ("Plain", "r1_001.obj")], 1)
                            .replace('"max"', '"sculptforge"'))
    sent = sm.read_manifest(out)
    check(sent is not None and [n for n, _ in sent["objects"]] == ["Box_01", "Plain"],
          "SculptForge sends the objects back under their folder names")

    # A new object in SculptForge too, and one that matches a node with modifiers on a parametric base.
    for extra in ("Extra", "Modded"):
        shutil.copy(os.path.join(out, sent["objects"][0][1]), os.path.join(out, "r9_%s.obj" % extra.lower()))
    data = json.load(open(os.path.join(out, "manifest.json")))
    data["objects"] += [{"name": "Extra", "file": "r9_extra.obj"}, {"name": "Modded", "file": "r9_modded.obj"}]
    sm.write_atomically(os.path.join(out, "manifest.json"), json.dumps(data))

    before_modded = modded.tri
    sm.get_from_sculptforge()
    check(rt.undo_labels == ["Get from SculptForge"], "get: one undo step")
    check(body.tri is not None and body.name == "Box 01" and body.material == "mat_Box 01" and not body.deleted,
          "get: Box 01 keeps its node, name and material")
    check(len(body.tri.faces) == 6 * 2 if cli else len(body.tri.faces) == 2, "get: the new mesh is in the node (%d tris)" % len(body.tri.faces))
    hid = sum(1 for v in body.tri.vis.values() if not v)
    check(hid == len(body.tri.faces), "get: every quad's diagonal is hidden again, in both triangles (%d hidden)" % hid)
    check(all(v == 1 for v in body.tri.smooth.values()) and body.tri.smooth, "get: smoothing group 1")
    if cli:
        check(body.tri.maps and len(body.tri.map_faces) == len(body.tri.faces), "get: UVs come back")
        ys = [v[2] for v in body.tri.verts]  # Y-up 2.0 is Max Z 2.0 again
        check(max(ys) == 2.0 and min(ys) == -2.0 and max(v[1] for v in body.tri.verts) == 2.0, "get: positions are Z-up again")
    check(modded.tri is before_modded and any("Modded" in x and "skipped" in x for x in rt.messages),
          "get: a parametric object with modifiers is skipped and said so")
    extra = [n for n in rt.nodes if n.name == "Extra"]
    check(len(extra) == 1 and extra[0].cls == "Editable_Poly", "get: a new object becomes an Editable Poly named Extra")
    check(sm._state["seen"] == data["revision"], "get: the revision is remembered")

    # Watch: a new send loads once; a manifest this session wrote and an unchanged one don't.
    got = []
    real_get = sm.get_from_sculptforge
    sm.get_from_sculptforge = lambda: got.append(1)
    sm._state["watch"] = True
    sm._poll()
    check(not got, "watch: nothing new, nothing loaded")
    data["revision"] += 1
    sm.write_atomically(os.path.join(out, "manifest.json"), json.dumps(data))
    os.utime(os.path.join(out, "manifest.json"), ns=(1, 3_000_000_000))
    sm._poll()
    sm._poll()
    check(len(got) == 1, "watch: a new send is loaded once")
    data["revision"] += 1
    data["writer"] = sm.WRITER
    sm.write_atomically(os.path.join(out, "manifest.json"), json.dumps(data))
    os.utime(os.path.join(out, "manifest.json"), ns=(1, 4_000_000_000))
    sm._poll()
    check(len(got) == 1, "watch: a manifest this session wrote is never loaded back")

    # A manifest that points outside the folder: nothing changes.
    del sm.get_from_sculptforge
    sm.get_from_sculptforge = real_get
    sm.write_atomically(os.path.join(out, "manifest.json"),
                        '{"format": "sculptforge-max", "version": 1, "revision": 99, '
                        '"objects": [{"name": "Box_01", "file": "../outside.obj"}]}')
    before = body.tri
    rt.messages = []
    sm.get_from_sculptforge()
    check(body.tri is before and any("get failed" in x for x in rt.messages), "get: a traversal attempt is refused")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--cli")
    args = ap.parse_args()
    import sculptforge_max as sm
    test_format(sm)
    test_macro_script(sm)
    tmp = tempfile.mkdtemp()
    try:
        run_scene(sm, tmp, args.cli)
    finally:
        shutil.rmtree(tmp, ignore_errors=True)
    if failures:
        print("%d check(s) failed" % failures)
        return 1
    print("ok")
    return 0


if __name__ == "__main__":
    sys.exit(main())
