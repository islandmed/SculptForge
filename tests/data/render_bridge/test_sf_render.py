# SculptForge - open source digital sculpting
# SPDX-License-Identifier: GPL-3.0-or-later
"""Plain-Python checks of src/ai/blender/sf_render.py (run by tests/test_render_blender.cpp; no Blender needed): the engine
choice over the engine lists of the supported Blender versions, job.json validation, the presets, and what the script
must never contain. Usage: python3 -I test_sf_render.py <path to sf_render.py>"""
import importlib.util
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
