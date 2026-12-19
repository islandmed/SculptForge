# SculptForge - open source digital sculpting
# SPDX-License-Identifier: GPL-3.0-or-later
"""Plain-Python checks of src/ai/blender/sf_render.py (run by tests/test_render_blender.cpp; no Blender needed): the engine
choice over the engine lists of the supported Blender versions, job.json validation, the presets, and what the script
must never contain. Usage: python3 -I test_sf_render.py <path to sf_render.py>"""
import importlib.util
import json
import re
import sys

path = sys.argv[1]
spec = importlib.util.spec_from_file_location("sf_render", path)
sf = importlib.util.module_from_spec(spec)
spec.loader.exec_module(sf)
failures = []


def check(ok, what):
    if not ok:
        failures.append(what)


# --- the engine id differs by version: detected from the list the running Blender gives ---
check(sf.pick_engine(["BLENDER_EEVEE", "BLENDER_WORKBENCH", "CYCLES"]) == "BLENDER_EEVEE", "3.6 / 4.1 / 5.x name it BLENDER_EEVEE")
check(sf.pick_engine(["BLENDER_EEVEE_NEXT", "BLENDER_WORKBENCH", "CYCLES"]) == "BLENDER_EEVEE_NEXT", "4.2 - 4.5 name it NEXT")
check(sf.pick_engine(["BLENDER_EEVEE_NEXT", "BLENDER_EEVEE"]) == "BLENDER_EEVEE_NEXT", "NEXT wins when both exist")
check(sf.pick_engine(["CYCLES", "BLENDER_WORKBENCH"]) is None, "no Eevee: None (exit 3)")
check(sf.pick_engine([]) is None, "empty list")


def good():
    return {"format": "sculptforge-render-job", "version": 1, "mode": "still", "preset": "studio", "frames": 1,
            "width": 1280, "height": 720, "camera": [1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 5, 1], "ortho": False,
            "fov": 0.61, "ortho_half_height": 1.0, "shift": [0, 0], "near": 0.05, "far": 500,
            "bbox_min": [-1, -1, -1], "bbox_max": [1, 1, 1]}


def refused(change, what):
    data = good()
    change(data)
    try:
        sf.validate_job(data)
    except sf.JobError as e:
        check(e.code == sf.EXIT_BAD_JOB, what + ": exit 5")
        return
    failures.append(what + ": accepted")


job = sf.validate_job(good())
check(job["mode"] == "still" and job["frames"] == 1 and job["width"] == 1280, "a good job passes")
t = good()
t["mode"], t["frames"] = "turntable", 36
check(sf.validate_job(t)["frames"] == 36, "turntable frames")
t["frames"] = 120
check(sf.validate_job(t)["frames"] == 120, "120 frames is the cap")
for k, v, w in [("mode", "movie", "unknown mode"), ("preset", "../evil", "unknown look"), ("width", 4097, "too wide"),
                ("width", 8, "too narrow"), ("height", "720", "a string height"), ("width", True, "a bool is not a number"),
                ("fov", float("nan"), "nan fov"), ("fov", 0, "zero fov"), ("camera", [1] * 15, "short matrix"),
                ("camera", [1] * 15 + ["x"], "bad matrix entry"), ("shift", [0], "short shift"), ("near", -1, "negative near"),
                ("far", 0.01, "far inside near"), ("format", "other", "wrong format"), ("version", 2, "wrong version"),
                ("bbox_min", None, "no box")]:
    refused(lambda d, k=k, v=v: d.__setitem__(k, v), w)
t = good()
t["mode"], t["frames"] = "turntable", 121
try:
    sf.validate_job(t)
    failures.append("121 frames accepted")
except sf.JobError:
    pass
try:
    sf.validate_job(["not", "a", "dict"])
    failures.append("a list accepted")
except sf.JobError:
    pass
# extra fields are ignored, never used
d = good()
d["evil"] = "import os; os.system('x')"
check("evil" not in sf.validate_job(d), "unknown fields are dropped")

# --- names and presets ---
check(sf.frame_name(1) == "frame_0001.png" and sf.frame_name(120) == "frame_0120.png", "frame names")
check(len(sf.orbit_angles(36)) == 36 and sf.orbit_angles(4)[1] == sf.orbit_angles(4)[0] + 1.5707963267948966, "a quarter turn")
for p in sf.PRESETS:
    lights = sf.preset_lights(p, 1.0)
    check(len(lights) >= 1 and all(l[0] in ("AREA", "SUN") for l in lights), p + " has lights")
    colour, strength, sky = sf.world_for(p)
    check(len(colour) == 3 and strength > 0, p + " has a world")
check(sf.world_for("outdoor")[2] and not sf.world_for("studio")[2], "only outdoor has a sky")
check(sf.preset_lights("outdoor", 1.0)[0][0] == "SUN", "outdoor is lit by a sun")
# Exposure budget (0.16.15 Studio was washed out: a mid-grey Part rendered near white, shadows filled by a bright world).
# Calibrated on a mid-grey and a skin-tone sphere in Blender 5.2 (mid-grey 128 reads about 123 under Studio).
# The key area light's energy is per radius squared, the world is ambient radiance on every side.
studio_key = max(l[2] for l in sf.preset_lights("studio", 1.0))
studio_ambient = sf.world_for("studio")[0][0] * sf.world_for("studio")[1]
check(studio_key <= 250.0, "Studio key light stays at its calibrated level (not over-exposed)")
check(studio_ambient <= 0.2, "Studio ambient stays low enough for shadows to exist")
check(sf.preset_lights("outdoor", 1.0)[0][2] <= 3.2, "the sun stays at its calibrated level")
check("studio_clay" in sf.PRESETS and len(sf.preset_lights("studio_clay", 1.0)) == 3, "studio clay is a look: key, fill and a blue rim")
check(max(l[2] for l in sf.preset_lights("studio_clay", 1.0)) <= 360.0, "studio clay stays at its calibrated level")
check(sf.validate_job(dict(good(), lights=[dict(kind="area", on=True, azimuth=0, elevation=0, distance=4, power=10, size=1, colour=[1, 1, 1], shadow=False)]))["lights"][0]["shadow"] is False
      and sf.validate_job(dict(good(), lights=[dict(kind="area", on=True, azimuth=0, elevation=0, distance=4, power=10, size=1, colour=[1, 1, 1])]))["lights"][0]["shadow"] is True,
      "a light's shadow switch (on when not given)")

# --- the Eevee settings of a job (0.16.16): all optional; the job's own lights replace the look's ---
check("lights" not in job and "world" not in job and "exposure" not in job, "a job without them keeps the look's lighting")
check([l[0] for l in sf.lights_for(job)] == ["AREA", "AREA", "AREA"] and all(l[5] == 4.0 for l in sf.lights_for(job)), "the look's lights")
rich = good()
rich.update({"exposure": 1.5, "view_transform": "agx",
             "world": {"type": "sunset", "colour": [1, 1, 1], "strength": 1.0, "rotation": 90},
             "lights": [{"kind": "area", "on": True, "azimuth": -40, "elevation": 35, "distance": 4, "power": 190, "size": 1.6, "colour": [1, 1, 1]},
                        {"kind": "sun", "on": False, "azimuth": 0, "elevation": 60, "distance": 4, "power": 3, "size": 2.5, "colour": [1, 1, 1]},
                        {"kind": "point", "on": True, "azimuth": 170, "elevation": -10, "distance": 6, "power": 400, "size": 0.3, "colour": [1, 0.5, 0.2]}]})
rj = sf.validate_job(rich)
check(rj["exposure"] == 1.5 and rj["view_transform"] == "agx" and rj["world"]["type"] == "sunset" and len(rj["lights"]) == 3, "the Eevee settings pass")
check([l[0] for l in sf.lights_for(rj)] == ["AREA", "POINT"], "switched-off lights are left out")
check(sf.lights_for(dict(rj, lights=[]))== [], "no lights at all is allowed (the world alone)")
BAD = [(lambda d: d.__setitem__("exposure", 11), "exposure out of range"),
       (lambda d: d.__setitem__("exposure", float("nan")), "nan exposure"),
       (lambda d: d.__setitem__("view_transform", "../x"), "unknown view transform"),
       (lambda d: d["world"].__setitem__("type", "hdri.exr"), "a world is never a file"),
       (lambda d: d["world"].__setitem__("colour", [1, 2]), "short world colour"),
       (lambda d: d["world"].__setitem__("strength", -1), "negative world strength"),
       (lambda d: d["lights"][0].__setitem__("kind", "laser"), "unknown light kind"),
       (lambda d: d["lights"][0].__setitem__("on", 1), "on must be a bool"),
       (lambda d: d["lights"][0].__setitem__("power", -3), "negative power"),
       (lambda d: d["lights"][0].__setitem__("elevation", 100), "elevation out of range"),
       (lambda d: d["lights"][0].__setitem__("colour", [2, 0, 0]), "colour above 1"),
       (lambda d: d.__setitem__("lights", [dict(d["lights"][0])] * 9), "more than 8 lights"),
       (lambda d: d.__setitem__("lights", "all"), "lights is not a list")]
for change, what in BAD:
    data = good(); data.update(json.loads(json.dumps({k: rich[k] for k in ("exposure", "view_transform", "world", "lights")})))
    change(data)
    try:
        sf.validate_job(data)
        failures.append(what + ": accepted")
    except sf.JobError:
        pass
# where a light is: azimuth 0 in front of the model (+Z, behind the camera), + to the right, elevation up
fx, fy, fz = sf.light_direction(0, 0)
check(abs(fx) < 1e-9 and abs(fy) < 1e-9 and abs(fz - 1) < 1e-9, "azimuth 0 is in front")
check(sf.light_direction(90, 0)[0] > 0.999 and sf.light_direction(-90, 0)[0] < -0.999, "azimuth turns right / left")
check(abs(sf.light_direction(180, 0)[2] + 1) < 1e-9 and abs(sf.light_direction(0, 90)[1] - 1) < 1e-9, "180 behind, elevation 90 above")
for t in sf.WORLD_TYPES:
    check(t in ("colour", "hdri") or t in sf.ENVIRONMENTS, t + " has an environment")
check('light_path.outputs["Is Camera Ray"]' in open(path, encoding="utf-8").read(), "an environment's bright patches light the model but are hidden from camera rays")
check(not any(c in sf.WORLD_TYPES for c in ("file", "image", "exr")), "no world reads an image file")
src = open(path, encoding="utf-8").read()
check("ShaderNodeTexEnvironment" not in src and "images.load" not in src, "an hdri world is built from numbers, never an image")

# --- an hdri world (12-17: "Use viewport lighting" dropped the viewport's environment; the render was 50 against 119) ---
SH_UP = [[0.0, 0.0, 0.0] for _ in range(9)]
SH_UP[0] = [1.0 / 0.282095] * 3          # 1 everywhere
SH_UP[1] = [0.5 / 0.488603] * 3          # + 0.5 y: brighter from above
hd = good()
hd["world"] = {"type": "hdri", "colour": [1, 1, 1], "strength": 1, "rotation": 30, "sh": SH_UP}
hj = sf.validate_job(hd)
check(hj["world"]["sh"][1][0] > 1.0 and len(hj["world"]["sh"]) == 9, "an hdri world's numbers pass")
check(abs(sf.sh_radiance(hj["world"]["sh"], (0, 1, 0))[0] - 1.5) < 1e-4 and abs(sf.sh_radiance(SH_UP, (0, -1, 0))[1] - 0.5) < 1e-4,
      "the radiance from above and below")
neg = [[0.0] * 3 for _ in range(9)]
neg[3] = [-5.0] * 3
check(sf.sh_radiance(neg, (1, 0, 0)) == (0.0, 0.0, 0.0), "never below 0")
for bad_sh, what in [(None, "no sh"), ([[1, 1, 1]] * 8, "8 coefficients"), ([[1, 1]] * 9, "2 channels"),
                     ([[float("nan"), 0, 0]] + [[0, 0, 0]] * 8, "nan"), ([["x", 0, 0]] + [[0, 0, 0]] * 8, "a string"),
                     ([[1e9, 0, 0]] + [[0, 0, 0]] * 8, "huge")]:
    data = good()
    data["world"] = {"type": "hdri", "colour": [1, 1, 1], "strength": 1, "rotation": 0}
    if bad_sh is not None:
        data["world"]["sh"] = bad_sh
    try:
        sf.validate_job(data)
        failures.append("hdri " + what + ": accepted")
    except sf.JobError:
        pass


def apply(m, v):
    return tuple(sum(m[r][k] * v[k] for k in range(3)) for r in range(3))


# Blender's up (+Z after the importer's turn) is the environment's up (+Y) at any rotation; the rotation turns as the viewport's
# (Renderer.cpp: env = spin(yaw) * world, spin's first column (cos, 0, -sin)): the app's +X (Blender +X) goes to (cos, 0, -sin).
for rot in (0, 40, 180):
    up = apply(sf.environment_turn(rot, True), (0, 0, 1))
    check(abs(up[1] - 1) < 1e-9 and abs(up[0]) < 1e-9 and abs(up[2]) < 1e-9, "up stays up at %d" % rot)
x = apply(sf.environment_turn(40, True), (1, 0, 0))
c, s_ = __import__("math").cos(__import__("math").radians(40)), __import__("math").sin(__import__("math").radians(40))
check(abs(x[0] - c) < 1e-9 and abs(x[2] + s_) < 1e-9, "the rotation turns as the viewport's")
check(apply(sf.environment_turn(0, True), (0, -1, 0)) == (0.0, 0.0, 1.0), "Blender's -Y is the app's +Z (the importer's turn undone)")
check(apply(sf.environment_turn(0, False), (0, 0, 1)) == (0.0, 0.0, 1.0), "a scene that was not turned stays as it is")

# --- vertex paint: carried over and wired into the material (0.16.14 rendered plain clay) ---
check(sf.pick_color_attribute(["displayColor"]) == "displayColor", "our paint attribute is picked")
check(sf.pick_color_attribute(["Other", "Col", "displayColor"]) == "displayColor", "displayColor wins")
check(sf.pick_color_attribute(["Other", "Col"]) == "Col", "a usual name next")
check(sf.pick_color_attribute(["Xyz"]) == "Xyz", "else the first")
check(sf.pick_color_attribute([]) is None, "no colour attribute: none")


class Sock:
    def __init__(self):
        self.is_linked = False
        self.source = None


class Node:
    def __init__(self, kind):
        self.type = kind
        self.inputs = {"Base Color": Sock()}
        self.outputs = {"Color": Sock()}
        self.attribute_type = self.attribute_name = None


class Nodes(list):
    def new(self, idname):
        n = Node("ATTRIBUTE" if idname == "ShaderNodeAttribute" else idname)
        self.append(n)
        return n


class Links:
    def new(self, out, inp):
        inp.is_linked, inp.source = True, out


def material(with_bsdf=True, linked=False):
    nodes, links = Nodes(), Links()
    if with_bsdf:
        b = nodes.new("BSDF_PRINCIPLED")
        b.inputs["Base Color"].is_linked = linked
    return nodes, links


nodes, links = material()
check(sf.wire_vertex_paint(nodes, links, "displayColor") == "wired", "an unlinked Base Color is wired")
attr = [n for n in nodes if n.type == "ATTRIBUTE"]
check(len(attr) == 1 and attr[0].attribute_name == "displayColor" and attr[0].attribute_type == "GEOMETRY", "the Attribute node reads the paint")
check(nodes[0].inputs["Base Color"].source is attr[0].outputs["Color"], "and feeds Base Color")
nodes, links = material(linked=True)
check(sf.wire_vertex_paint(nodes, links, "displayColor") == "kept" and len(nodes) == 1, "a texture / importer link is kept")
nodes, links = material(with_bsdf=False)
check(sf.wire_vertex_paint(nodes, links, "displayColor") == "none", "no Principled BSDF: nothing to wire")


class Mat:
    def __init__(self, bsdf=True):
        self.use_nodes = False
        self.node_tree = type("T", (), {})()
        self.node_tree.nodes, self.node_tree.links = material(bsdf)


class Slots(list):
    pass


class Obj:
    def __init__(self, colors, mats):
        self.data = type("D", (), {})()
        self.data.color_attributes = [type("A", (), {"name": n}) for n in colors]
        self.data.materials = Slots(mats)


class FakeBpy:
    class data:
        class materials:
            @staticmethod
            def new(name):
                m = Mat(False)
                m.node_tree.nodes.new("BSDF_PRINCIPLED")  # (a new material's node tree has its Principled BSDF)
                return m


painted, plain, nocolor = Obj(["displayColor"], [Mat(True)]), Obj(["displayColor"], []), Obj([], [Mat(True)])
check(sf.use_vertex_paint(FakeBpy, [painted, plain, nocolor]) == 2, "two painted meshes are wired")
check(painted.data.materials[0].use_nodes and len(plain.data.materials) == 1, "a mesh with no material gets one")
check(any(n.type == "ATTRIBUTE" for n in plain.data.materials[0].node_tree.nodes), "...that reads the paint")
check(not any(n.type == "ATTRIBUTE" for n in nocolor.data.materials[0].node_tree.nodes), "an unpainted mesh is left alone")

# --- the import asks for colours, the look is the Standard view transform (not AgX / Filmic) ---
src = open(path, encoding="utf-8").read()
check("read_mesh_colors=True" in src, "the import asks for the mesh colours")
check(sf.VIEW_NAMES["standard"] == "Standard" and 'job.get("view_transform", "standard")' in src,
      "the Standard view transform unless the job asks otherwise (not washed out)")
check("use_vertex_paint(bpy, meshes)" in src, "the paint is wired after the import")

# --- what the script must never do ---
text = open(path, encoding="utf-8").read()
code = "\n".join(l for l in text.splitlines() if not l.lstrip().startswith("#"))
for banned in ["save_as_mainfile", "save_mainfile", "open_mainfile", "wm.save", "wm.open", "subprocess", "socket", "urllib",
               "http", "eval(", "exec(", "__import__", "os.system", "os.popen", "os.remove", "shutil", "ctypes", "requests",
               "read_factory_settings", "addon_enable", "preferences", "pickle", "marshal"]:
    check(banned not in code, "the script contains " + banned)
imports = set(re.findall(r"^\s*(?:import|from)\s+(\w+)", code, re.M))
check(imports <= {"json", "math", "os", "sys", "bpy", "mathutils"}, "unexpected imports: %s" % sorted(imports))

for f in failures:
    print("FAIL: " + f)
print("sf_render.py: %d failures" % len(failures))
sys.exit(1 if failures else 0)
