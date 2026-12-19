# SculptForge - open source digital sculpting
# SPDX-License-Identifier: GPL-3.0-or-later
#
# The Eevee render script (ai/RenderBlender.h, docs/design/render-bridge.md). The app writes this file into the job
# folder at each render and runs the user's own Blender on it:
#   blender -b --factory-startup --disable-autoexec -noaudio --python-exit-code 2 --python <job>/render.py -- <job>
# It reads only DATA from <job>/job.json (every field checked below), imports <job>/scene.usda, lights it from the job's
# Eevee settings (exposure, view transform, a world built from nodes (an "hdri" world from nine numbers the app sends, never an
# image file), a list of lights; a job without them gets its look's lighting), renders PNGs into <job> and exits. No network, no processes, no .blend files, nothing written
# outside <job>. Exit codes: 0 done, 2 any Python error, 3 no Eevee engine, 4 the render failed (usually no GPU),
# 5 bad job file, 6 the scene would not import.
import json
import math
import os
import sys

EXIT_OK, EXIT_PYTHON, EXIT_NO_ENGINE, EXIT_RENDER, EXIT_BAD_JOB, EXIT_IMPORT = 0, 2, 3, 4, 5, 6
PRESETS = ("studio", "rim", "outdoor", "studio_clay")
LIGHT_KINDS = ("area", "sun", "point")
WORLD_TYPES = ("colour", "sky", "sunset", "overcast", "softboxes", "hdri")  # built from nodes: no image files are ever read
VIEW_TRANSFORMS = ("standard", "filmic", "agx")
MAX_LIGHTS = 8
VIEW_NAMES = {"standard": "Standard", "filmic": "Filmic", "agx": "AgX"}  # (Blender's own names; one a build lacks keeps its default)
MODES = ("still", "turntable")
# 4.2 to 4.5 call the engine BLENDER_EEVEE_NEXT; 3.6 to 4.1 and 5.x call it BLENDER_EEVEE. Detected from the engine list
# of the running build, never from a version number.
ENGINES = ("BLENDER_EEVEE_NEXT", "BLENDER_EEVEE")
MAX_SIDE, MAX_FRAMES = 4096, 120


class JobError(Exception):
    def __init__(self, message, code=EXIT_BAD_JOB):
        Exception.__init__(self, message)
        self.code = code


def pick_engine(available):
    for name in ENGINES:
        if name in available:
            return name
    return None


def _number(data, key, lo, hi):
    v = data.get(key)
    if isinstance(v, bool) or not isinstance(v, (int, float)) or not math.isfinite(v) or v < lo or v > hi:
        raise JobError("job.json: %s must be a number from %s to %s" % (key, lo, hi))
    return float(v)


def _vector(data, key, count, lo, hi):
    v = data.get(key)
    if not isinstance(v, list) or len(v) != count:
        raise JobError("job.json: %s must be a list of %d numbers" % (key, count))
    out = []
    for x in v:
        if isinstance(x, bool) or not isinstance(x, (int, float)) or not math.isfinite(x) or x < lo or x > hi:
            raise JobError("job.json: %s has a bad number" % key)
        out.append(float(x))
    return out


def validate_job(data):
    """The job as clean values, or JobError. Nothing from the file is used before it passes."""
    if not isinstance(data, dict) or data.get("format") != "sculptforge-render-job" or data.get("version") != 1:
        raise JobError("job.json is not a SculptForge render job")
    mode, preset = data.get("mode"), data.get("preset")
    if mode not in MODES or preset not in PRESETS:
        raise JobError("job.json: unknown mode or look")
    big = 1e9
    job = {
        "mode": mode,
        "preset": preset,
        "frames": int(_number(data, "frames", 1, MAX_FRAMES)) if mode == "turntable" else 1,
        "width": int(_number(data, "width", 16, MAX_SIDE)),
        "height": int(_number(data, "height", 16, MAX_SIDE)),
        "camera": _vector(data, "camera", 16, -big, big),
        "ortho": data.get("ortho") is True,
        "fov": _number(data, "fov", 0.01, 3.0),
        "ortho_half_height": _number(data, "ortho_half_height", 1e-6, big),
        "shift": _vector(data, "shift", 2, -4.0, 4.0),
        "near": _number(data, "near", 1e-6, big),
        "far": _number(data, "far", 1e-6, big),
        "bbox_min": _vector(data, "bbox_min", 3, -big, big),
        "bbox_max": _vector(data, "bbox_max", 3, -big, big),
    }
    if job["far"] <= job["near"]:
        raise JobError("job.json: far must be beyond near")
    # The Eevee settings (all optional: a job without them is lit by its look, as before 0.16.16).
    if "exposure" in data:
        job["exposure"] = _number(data, "exposure", -10.0, 10.0)
    if "view_transform" in data:
        if data["view_transform"] not in VIEW_TRANSFORMS:
            raise JobError("job.json: unknown view transform")
        job["view_transform"] = data["view_transform"]
    if "world" in data:
        w = data["world"]
        if not isinstance(w, dict) or w.get("type") not in WORLD_TYPES:
            raise JobError("job.json: unknown world")
        job["world"] = {"type": w["type"], "colour": _vector(w, "colour", 3, 0.0, 1000.0),
                        "strength": _number(w, "strength", 0.0, 1000.0), "rotation": _number(w, "rotation", -720.0, 720.0)}
        if w["type"] == "hdri":  # the environment's light: nine RGB spherical-harmonic coefficients
            sh = w.get("sh")
            if not isinstance(sh, list) or len(sh) != 9:
                raise JobError("job.json: an hdri world needs sh, 9 lists of 3 numbers")
            job["world"]["sh"] = [_vector({"sh": c}, "sh", 3, -1e6, 1e6) for c in sh]
    if "lights" in data:
        ls = data["lights"]
        if not isinstance(ls, list) or len(ls) > MAX_LIGHTS:
            raise JobError("job.json: lights must be a list of at most %d" % MAX_LIGHTS)
        job["lights"] = []
        for l in ls:
            if not isinstance(l, dict) or l.get("kind") not in LIGHT_KINDS or not isinstance(l.get("on"), bool):
                raise JobError("job.json: a light has a bad kind")
            job["lights"].append({
                "kind": l["kind"], "on": l["on"],
                "azimuth": _number(l, "azimuth", -360.0, 360.0), "elevation": _number(l, "elevation", -90.0, 90.0),
                "distance": _number(l, "distance", 0.5, 50.0), "power": _number(l, "power", 0.0, 1e6),
                "size": _number(l, "size", 0.0, 100.0), "colour": _vector(l, "colour", 3, 0.0, 1.0),
                "shadow": l.get("shadow", True) is True})
    return job


def read_job(folder):
    path = os.path.join(folder, "job.json")
    try:
        with open(path, "r", encoding="utf-8") as f:
            data = json.load(f)
    except (OSError, ValueError) as e:
        raise JobError("job.json can't be read: %s" % e)
    return validate_job(data)


def frame_name(index):
    return "frame_%04d.png" % index


def preset_lights(preset, radius):
    """The lights of a look, in a frame where +Y is up and the camera looks down -Z from +Z, as
    (kind, direction the light comes from, energy (W for area lights, strength for the sun), size factor, colour).
    Pure data, so a plain Python can test it."""
    if preset == "rim":
        return [("AREA", (-0.9, 0.5, -1.0), 1000.0, 1.2, (1.0, 1.0, 1.0)),
                ("AREA", (0.9, 0.4, -1.0), 800.0, 1.2, (0.85, 0.92, 1.0)),
                ("AREA", (0.0, 0.1, 1.0), 45.0, 2.0, (1.0, 1.0, 1.0))]
    if preset == "outdoor":
        return [("SUN", (-0.5, 0.8, 0.6), 2.6, 0.0, (1.0, 0.96, 0.88))]
    if preset == "studio_clay":  # (the app sends these as explicit lights, with its softboxes world and the key's shadow only)
        return [("AREA", light_direction(-41.0, 35.0), 72.0, 1.6, (1.0, 0.947, 0.879)),
                ("AREA", light_direction(59.0, 0.0), 9.6, 1.6, (0.783, 0.863, 1.0)),
                ("AREA", light_direction(141.0, 43.0), 345.6, 1.2, (0.098, 0.539, 1.0))]
    return [("AREA", (-0.8, 0.9, 1.0), 155.0, 1.6, (1.0, 0.98, 0.95)),
            ("AREA", (1.0, 0.1, 0.8), 35.0, 1.6, (0.95, 0.97, 1.0)),
            ("AREA", (0.3, 0.8, -1.0), 120.0, 1.2, (1.0, 1.0, 1.0))]


def light_direction(azimuth, elevation):
    """Where a light is, as a unit vector in the camera's frame (+X right, +Y up, +Z toward the viewer): azimuth 0 is in front
    of the model (behind the camera), positive turns to the viewer's right; elevation lifts it. Pure."""
    az, el = math.radians(azimuth), math.radians(elevation)
    return (math.sin(az) * math.cos(el), math.sin(el), math.cos(az) * math.cos(el))


def lights_for(job):
    """The lights to build: the job's own list (switched-off ones left out), else its look's. As
    (kind, direction, energy (W per radius squared; the sun's strength), size factor (the sun: degrees), colour, distance in radii,
    casts a shadow)."""
    if "lights" not in job:
        return [(k, d, e, sz, c, 4.0, True) for k, d, e, sz, c in preset_lights(job["preset"], 1.0)]
    out = []
    for l in job["lights"]:
        if l["on"]:
            out.append((l["kind"].upper(), light_direction(l["azimuth"], l["elevation"]), l["power"], l["size"], tuple(l["colour"]), l["distance"], l["shadow"]))
    return out


def world_for(preset):
    """(background colour, strength, a sky gradient instead of the flat colour)."""
    if preset == "rim":
        return (0.01, 0.01, 0.012), 1.0, False
    if preset == "outdoor":
        return (0.5, 0.6, 0.8), 0.7, True
    if preset == "studio_clay":
        return (0.62, 0.62, 0.62), 0.5, False
    return (0.62, 0.62, 0.62), 0.25, False


COLOR_NAMES = ("displayColor", "Col", "Color", "color")


def pick_color_attribute(names):
    """The vertex paint among a mesh's colour attributes: our exporter's `displayColor`, else a usual name, else the first.
    None when there is none. Pure, so a plain Python can test it."""
    names = list(names)
    for wanted in COLOR_NAMES:
        if wanted in names:
            return wanted
    return names[0] if names else None


def wire_vertex_paint(nodes, links, attribute):
    """Makes the material's Principled BSDF read the colour attribute `attribute` as its Base Color, unless something (a
    texture, the importer's own Attribute node) already drives it. `nodes` / `links` are a node tree's collections. Returns
    "wired", "kept" (already driven) or "none" (no Principled BSDF to wire). Blender's USD importer does not always turn the
    UsdPrimvarReader of our materials into an Attribute node, and 0.16.14 rendered such paint as plain clay."""
    principled = None
    for n in nodes:
        if getattr(n, "type", "") == "BSDF_PRINCIPLED":
            principled = n
            break
    if principled is None:
        return "none"
    base = principled.inputs["Base Color"]
    if base.is_linked:
        return "kept"
    node = nodes.new("ShaderNodeAttribute")
    node.attribute_type = "GEOMETRY"
    node.attribute_name = attribute
    links.new(node.outputs["Color"], base)
    return "wired"


def use_vertex_paint(bpy, meshes):
    """Every imported mesh that carries vertex paint shows it: its materials read the colour attribute (a mesh with no material
    gets a plain one that does). Returns how many meshes were wired."""
    count = 0
    for obj in meshes:
        attrs = getattr(obj.data, "color_attributes", None)
        name = pick_color_attribute([a.name for a in attrs]) if attrs is not None else None
        if name is None:
            continue
        if not obj.data.materials:
            obj.data.materials.append(bpy.data.materials.new("SculptForgePaint"))
        done = False
        for m in obj.data.materials:
            if m is None:
                continue
            if not m.use_nodes:
                m.use_nodes = True
            if wire_vertex_paint(m.node_tree.nodes, m.node_tree.links, name) == "wired":
                done = True
        count += 1 if done else 0
    return count


def world_settings(job):
    """The world as (type, colour, strength, rotation in degrees): the job's own, else its look's."""
    if "world" in job:
        w = job["world"]
        return w["type"], tuple(w["colour"]), w["strength"], w["rotation"]
    colour, strength, sky = world_for(job["preset"])
    return ("sky" if sky else "colour"), colour, strength, 0.0


# The built-in environments: a colour ramp over the direction's height (Generated coordinates, -1 ground to +1 zenith),
# plus bright patches that make the rotation mean something. (height stop, colour), then (patch direction, colour with its brightness).
ENVIRONMENTS = {
    "sky": ([(0.0, (0.42, 0.38, 0.33)), (0.5, (0.78, 0.82, 0.88)), (1.0, (0.18, 0.38, 0.85))], []),
    "sunset": ([(0.0, (0.10, 0.07, 0.06)), (0.45, (0.95, 0.45, 0.18)), (0.6, (0.55, 0.30, 0.35)), (1.0, (0.08, 0.12, 0.30))],
               [((1.0, 0.0, 0.12), (1.0, 0.62, 0.30, 1.0), 0.2, 12.0)]),
    "overcast": ([(0.0, (0.30, 0.30, 0.31)), (0.5, (0.62, 0.63, 0.65)), (1.0, (0.85, 0.87, 0.90)), ], []),
    "softboxes": ([(0.0, (0.10, 0.10, 0.11)), (0.5, (0.25, 0.25, 0.26)), (1.0, (0.35, 0.35, 0.37))],
                  [((-0.8, 0.6, 0.5), (1.0, 0.97, 0.92, 1.0), 0.10, 16.0), ((0.9, 0.2, 0.4), (0.92, 0.96, 1.0, 1.0), 0.08, 10.0),
                   ((0.0, -0.3, -1.0), (1.0, 1.0, 1.0, 1.0), 0.10, 12.0)]),
}


# The real SH basis, band 0 to 2 (core/EnvironmentMath.cpp shBasis), as (constant, term) over the environment's direction (x, y, z),
# Y up: the term names the product the nodes build. Pure, so a plain Python can test it.
SH_TERMS = ((0.282095, "1"), (0.488603, "y"), (0.488603, "z"), (0.488603, "x"), (1.092548, "xy"), (1.092548, "yz"),
            (0.315392, "3zz-1"), (1.092548, "xz"), (0.546274, "xx-yy"))


def sh_term(term, d):
    x, y, z = d
    return {"1": 1.0, "y": y, "z": z, "x": x, "xy": x * y, "yz": y * z, "3zz-1": 3.0 * z * z - 1.0, "xz": x * z,
            "xx-yy": x * x - y * y}[term]


def sh_radiance(sh, d):
    """The light an hdri world sends from direction d (the environment's frame, Y up): its SH, never below 0. Pure."""
    out = [0.0, 0.0, 0.0]
    for (k, term), c in zip(SH_TERMS, sh):
        b = k * sh_term(term, d)
        for i in range(3):
            out[i] += c[i] * b
    return tuple(max(v, 0.0) for v in out)


# An area light's watts (per model radius squared, at distance 4) for an irradiance of 1 on a surface facing it: Blender 5.2
# measured 140 W against a view light of intensity 1, which is an irradiance of pi (EeveeLighting.h kWattsPerViewIntensity).
WATTS_PER_IRRADIANCE = 140.0 / math.pi
LUMA = (0.2126, 0.7152, 0.0722)
HDRI_BACKDROP = (0.05, 0.05, 0.05)  # what the camera sees of an hdri world: a dark neutral grey


def environment_key(sh):
    """The environment's key light, pulled out of its SH: Eevee lights diffuse from the world's first two bands only, so an
    environment's soft box (its band 2, which the viewport's SH9 keeps) would be lost and the model lit flat. Returns
    (direction in the environment's frame, irradiance per channel, the SH left for the world), or None for an even one.
    The direction is the brightest side (band 1); the irradiance is what a light from there needs to give the environment's
    band 2 in that direction, capped so the world keeps a positive average and band 1; the light's own SH is taken off the
    world, so the light in total is the environment's. Pure."""
    lum = [sum(LUMA[i] * c[i] for i in range(3)) for c in sh]
    v = (lum[3], lum[1], lum[2])  # (band 1: y, z, x)
    n = math.sqrt(sum(a * a for a in v))
    if n < 1e-6:
        return None
    d = tuple(a / n for a in v)
    b = [k * sh_term(term, d) for k, term in SH_TERMS]
    b2 = sum(b[i] * b[i] for i in range(4, 9))
    if b2 < 1e-9:
        return None
    cap = n / SH_TERMS[1][0]
    e = []
    for c in range(3):
        x = sum(sh[i][c] * b[i] for i in range(4, 9)) / b2
        e.append(max(0.0, min(x, cap, sh[0][c] / SH_TERMS[0][0])))
    if sum(LUMA[i] * e[i] for i in range(3)) < 1e-3:
        return None
    rest = [[sh[i][c] - e[c] * b[i] for c in range(3)] for i in range(9)]
    return d, tuple(e), rest


def environment_turn(rotation, to_z_up):
    """Blender's world direction -> the app environment's frame (Y up, turned by `rotation` degrees as the viewport turns it),
    as a 3x3 row list. The importer turned a Y-up stage to Z-up (x, y, z) -> (x, -z, y); undone first. Pure."""
    a = math.radians(rotation)
    c, s = math.cos(a), math.sin(a)
    spin = ((c, 0.0, s), (0.0, 1.0, 0.0), (-s, 0.0, c))  # (the viewport's spin, Renderer.cpp frameViewToEnv_)
    back = ((1.0, 0.0, 0.0), (0.0, 0.0, 1.0), (0.0, -1.0, 0.0)) if to_z_up else ((1.0, 0.0, 0.0), (0.0, 1.0, 0.0), (0.0, 0.0, 1.0))
    return tuple(tuple(sum(spin[r][k] * back[k][col] for k in range(3)) for col in range(3)) for r in range(3))


def build_sh_world(nodes, links, sh, turn, background):
    """An hdri world: the SH radiance over the view direction, from math nodes (Eevee lights the model with it as the viewport
    does)."""
    coords = nodes.new("ShaderNodeTexCoord")
    rows = []
    for r in range(3):  # (the turn as three dot products: no Euler angles to get wrong)
        dot = nodes.new("ShaderNodeVectorMath")
        dot.operation = "DOT_PRODUCT"
        links.new(coords.outputs["Generated"], dot.inputs[0])
        dot.inputs[1].default_value = turn[r]
        rows.append(dot.outputs["Value"])
    x, y, z = rows

    def math_node(op, a, b=None, c=None):
        n = nodes.new("ShaderNodeMath")
        n.operation = op
        for i, v in enumerate((a, b, c)):
            if v is None:
                continue
            if isinstance(v, (int, float)):
                n.inputs[i].default_value = float(v)
            else:
                links.new(v, n.inputs[i])
        return n.outputs["Value"]

    terms = {"x": x, "y": y, "z": z, "xy": math_node("MULTIPLY", x, y), "yz": math_node("MULTIPLY", y, z),
             "xz": math_node("MULTIPLY", x, z), "3zz-1": math_node("MULTIPLY_ADD", math_node("MULTIPLY", z, z), 3.0, -1.0),
             "xx-yy": math_node("SUBTRACT", math_node("MULTIPLY", x, x), math_node("MULTIPLY", y, y))}
    total = nodes.new("ShaderNodeVectorMath")  # the constant band first
    total.operation = "ADD"
    total.inputs[0].default_value = tuple(c * SH_TERMS[0][0] for c in sh[0])
    total.inputs[1].default_value = (0.0, 0.0, 0.0)
    out = total.outputs["Vector"]
    for (k, term), c in list(zip(SH_TERMS, sh))[1:]:
        scale = nodes.new("ShaderNodeVectorMath")
        scale.operation = "SCALE"
        scale.inputs[0].default_value = tuple(v * k for v in c)
        links.new(terms[term], scale.inputs["Scale"])
        add = nodes.new("ShaderNodeVectorMath")
        add.operation = "ADD"
        links.new(out, add.inputs[0])
        links.new(scale.outputs["Vector"], add.inputs[1])
        out = add.outputs["Vector"]
    floor = nodes.new("ShaderNodeVectorMath")
    floor.operation = "MAXIMUM"
    links.new(out, floor.inputs[0])
    floor.inputs[1].default_value = (0.0, 0.0, 0.0)
    return floor.outputs["Vector"]


def build_world(bpy, scene, job, to_z_up=True):
    kind, colour, strength, rotation = world_settings(job)
    world = bpy.data.worlds.new("SculptForgeWorld")
    world.use_nodes = True
    scene.world = world
    nodes, links = world.node_tree.nodes, world.node_tree.links
    background = nodes.get("Background")
    background.inputs["Strength"].default_value = strength
    if kind == "colour":
        background.inputs["Color"].default_value = (colour[0], colour[1], colour[2], 1.0)
        return
    if kind == "hdri":
        sh = job["world"]["sh"]
        key = environment_key(sh)
        light = build_sh_world(nodes, links, key[2] if key else sh, environment_turn(rotation, to_z_up), background)
        # The camera sees a dark neutral backdrop, as the viewport's (the SH as a picture rings into dark and bright bands).
        camera = nodes.new("ShaderNodeLightPath")
        backdrop = new_mix(nodes, "MIX")
        links.new(camera.outputs["Is Camera Ray"], backdrop.inputs[0])
        links.new(light, _port(backdrop.inputs, "A_Color"))
        _port(backdrop.inputs, "B_Color").default_value = HDRI_BACKDROP + (1.0,)
        tint = new_mix(nodes, "MULTIPLY")
        tint.inputs[0].default_value = 1.0
        links.new(_port(backdrop.outputs, "Result_Color"), _port(tint.inputs, "A_Color"))
        _port(tint.inputs, "B_Color").default_value = (colour[0], colour[1], colour[2], 1.0)
        links.new(_port(tint.outputs, "Result_Color"), background.inputs["Color"])
        return key
    ramp_colours, patches = ENVIRONMENTS[kind]
    coords = nodes.new("ShaderNodeTexCoord")
    mapping = nodes.new("ShaderNodeMapping")  # (the rotation about the up axis)
    mapping.inputs["Rotation"].default_value = (0.0, 0.0, math.radians(rotation))
    links.new(coords.outputs["Generated"], mapping.inputs["Vector"])
    split = nodes.new("ShaderNodeSeparateXYZ")
    ramp_in = nodes.new("ShaderNodeMapRange")
    ramp = nodes.new("ShaderNodeValToRGB")
    links.new(mapping.outputs["Vector"], split.inputs["Vector"])
    links.new(split.outputs["Z"], ramp_in.inputs["Value"])
    ramp_in.inputs["From Min"].default_value, ramp_in.inputs["From Max"].default_value = -1.0, 1.0
    links.new(ramp_in.outputs["Result"], ramp.inputs["Fac"])
    stops = ramp.color_ramp.elements
    while len(stops) > 2:
        stops.remove(stops[len(stops) - 1])
    stops[0].position, stops[0].color = ramp_colours[0][0], ramp_colours[0][1] + (1.0,)
    stops[1].position, stops[1].color = ramp_colours[-1][0], ramp_colours[-1][1] + (1.0,)
    for position, rgb in ramp_colours[1:-1]:
        stop = stops.new(position)
        stop.color = rgb + (1.0,)
    out = ramp.outputs["Color"]
    for direction, glow, width, gain in patches:  # a bright patch where the direction is near `direction`
        d = _unit(direction)
        dot = nodes.new("ShaderNodeVectorMath")
        dot.operation = "DOT_PRODUCT"
        links.new(mapping.outputs["Vector"], dot.inputs[0])
        dot.inputs[1].default_value = d
        edge = nodes.new("ShaderNodeMapRange")
        edge.clamp = True
        edge.inputs["From Min"].default_value = 1.0 - width
        edge.inputs["From Max"].default_value = 1.0
        links.new(dot.outputs["Value"], edge.inputs["Value"])
        mix = new_mix(nodes, "MIX")
        links.new(edge.outputs["Result"], mix.inputs[0])
        links.new(out, _port(mix.inputs, "A_Color"))
        _port(mix.inputs, "B_Color").default_value = (glow[0] * gain, glow[1] * gain, glow[2] * gain, 1.0)
        out = _port(mix.outputs, "Result_Color")
    if patches:
        # The bright patches light the model (and show in its reflections) but never in the picture itself: the camera sees the
        # plain gradient, so a softbox or sun glow can't land as a white disc in the frame at some rotation.
        light_path = nodes.new("ShaderNodeLightPath")
        hide = new_mix(nodes, "MIX")
        links.new(light_path.outputs["Is Camera Ray"], hide.inputs[0])
        links.new(out, _port(hide.inputs, "A_Color"))
        links.new(ramp.outputs["Color"], _port(hide.inputs, "B_Color"))
        out = _port(hide.outputs, "Result_Color")
    tint = new_mix(nodes, "MULTIPLY")  # the world's colour tints the whole environment
    tint.inputs[0].default_value = 1.0
    links.new(out, _port(tint.inputs, "A_Color"))
    _port(tint.inputs, "B_Color").default_value = (colour[0], colour[1], colour[2], 1.0)
    links.new(_port(tint.outputs, "Result_Color"), background.inputs["Color"])


def _port(ports, identifier):
    """An input or output by its identifier (the Mix node has an "A" and a "B" for each data type; the names alone are ambiguous)."""
    for port in ports:
        if port.identifier == identifier:
            return port
    raise JobError("this Blender's Mix node has no %s" % identifier, EXIT_PYTHON)


def new_mix(nodes, blend):
    node = nodes.new("ShaderNodeMix")
    node.data_type = "RGBA"
    node.blend_type = blend
    return node


def _unit(v):
    n = math.sqrt(sum(x * x for x in v))
    return tuple(x / n for x in v)


def orbit_angles(frames):
    return [2.0 * math.pi * i / frames for i in range(frames)]


def main(folder):
    import bpy  # (only inside Blender)
    from mathutils import Matrix, Vector

    job = read_job(folder)

    engines = [i.identifier for i in bpy.types.RenderSettings.bl_rna.properties["engine"].enum_items]
    engine = pick_engine(engines)
    if engine is None:
        raise JobError("this Blender has no Eevee engine", EXIT_NO_ENGINE)

    scene = bpy.context.scene
    for o in list(scene.objects):  # (the factory scene's cube, light and camera)
        bpy.data.objects.remove(o)
    before = set(scene.objects)
    try:
        path = os.path.join(folder, "scene.usda")
        try:
            # Vertex paint is a primvar: Blender 3.6 to 4.x leave `read_mesh_colors` off unless asked (the paint then never
            # arrives and the still is plain clay). Older/newer builds that don't know a keyword are asked without it.
            bpy.ops.wm.usd_import(filepath=path, import_cameras=False, import_lights=False, import_materials=True,
                                  read_mesh_colors=True, read_mesh_attributes=True)
        except TypeError:
            try:
                bpy.ops.wm.usd_import(filepath=path, import_cameras=False, import_lights=False, import_materials=True,
                                      read_mesh_colors=True)
            except TypeError:
                bpy.ops.wm.usd_import(filepath=path, import_cameras=False, import_lights=False, import_materials=True)
    except Exception as e:  # (Blender raises RuntimeError for a failed operator)
        raise JobError("the scene would not import: %s" % e, EXIT_IMPORT)
    meshes = [o for o in scene.objects if o not in before and o.type == "MESH"]
    if not meshes:
        raise JobError("the scene has no meshes after import", EXIT_IMPORT)

    use_vertex_paint(bpy, meshes)

    # Where the importer put the scene: it turns a Y-up stage to Z-up (x, -z, y); the camera follows the same way.
    # Compared with the bounding box we sent, and the other way (no turn) is used when that is the one that matches.
    bpy.context.view_layer.update()
    lo = Vector((1e30, 1e30, 1e30))
    hi = Vector((-1e30, -1e30, -1e30))
    for o in meshes:
        for corner in o.bound_box:
            p = o.matrix_world @ Vector(corner)
            lo = Vector((min(lo[i], p[i]) for i in range(3)))
            hi = Vector((max(hi[i], p[i]) for i in range(3)))
    bmin, bmax = job["bbox_min"], job["bbox_max"]
    turned = (Vector((bmin[0], -bmax[2], bmin[1])), Vector((bmax[0], -bmin[2], bmax[1])))
    def miss(a, b):
        return sum(abs(lo[i] - a[i]) + abs(hi[i] - b[i]) for i in range(3))
    to_z_up = miss(*turned) <= miss(Vector(bmin), Vector(bmax)) + 1e-6
    turn = Matrix(((1, 0, 0, 0), (0, 0, -1, 0), (0, 1, 0, 0), (0, 0, 0, 1))) if to_z_up else Matrix.Identity(4)

    c = job["camera"]  # the app's camera-to-world, column-major (glm)
    cam_world = turn @ Matrix(((c[0], c[4], c[8], c[12]), (c[1], c[5], c[9], c[13]), (c[2], c[6], c[10], c[14]),
                               (c[3], c[7], c[11], c[15])))
    centre = (lo + hi) * 0.5
    radius = max((hi - lo).length * 0.5, 1e-3)

    cam_data = bpy.data.cameras.new("SculptForgeCamera")
    cam = bpy.data.objects.new("SculptForgeCamera", cam_data)
    scene.collection.objects.link(cam)
    scene.camera = cam
    cam_data.sensor_fit = "VERTICAL"
    cam_data.clip_start, cam_data.clip_end = job["near"], job["far"]
    if job["ortho"]:
        cam_data.type = "ORTHO"
        cam_data.ortho_scale = job["ortho_half_height"] * 2.0
    else:
        cam_data.type = "PERSP"
        cam_data.sensor_height = 24.0
        cam_data.lens = 12.0 / math.tan(job["fov"] * 0.5)
    # (our lens shift moves the image by `shift` in clip space; Blender's shift is a fraction of the frame's long side)
    aspect = job["width"] / job["height"]
    cam_data.shift_x = -job["shift"][0] * 0.5 * aspect
    cam_data.shift_y = -job["shift"][1] * 0.5

    # The lights turn with the camera (a rig placed in the camera's frame), as the app's studio light does.
    rig = bpy.data.objects.new("SculptForgeRig", None)
    scene.collection.objects.link(rig)
    for kind, source, energy, size, colour, distance, shadow in lights_for(job):
        data = bpy.data.lights.new("SculptForgeLight", kind)
        data.color = colour
        data.use_shadow = shadow
        if kind == "SUN":
            data.energy = energy
            data.angle = math.radians(size if size > 0.0 else 2.5)
        else:
            # (watts per radius squared, and the light's own distance squared: moving a light never changes its brightness)
            data.energy = energy * radius * radius * (distance / 4.0) ** 2
            if kind == "AREA":
                data.shape = "DISK"
                data.size = size * radius
            else:
                data.shadow_soft_size = size * radius
        obj = bpy.data.objects.new("SculptForgeLight", data)
        scene.collection.objects.link(obj)
        obj.parent = rig
        direction = Vector(source).normalized()
        obj.location = direction * radius * distance
        obj.rotation_euler = (-direction).to_track_quat("-Z", "Y").to_euler()

    key = build_world(bpy, scene, job, to_z_up)
    if key:  # the environment's key: fixed in the world as the environment is (not on the camera's rig), with the key's shadow
        direction_env, irradiance, _ = key
        kind_, colour_, strength_, rotation_ = world_settings(job)
        m = environment_turn(rotation_, to_z_up)  # (Blender -> the environment; its transpose goes back)
        d = Vector(tuple(sum(m[r][c] * direction_env[r] for r in range(3)) for c in range(3))).normalized()
        e = [irradiance[i] * colour_[i] * strength_ for i in range(3)]
        top = max(e)
        if top > 1e-6:
            data = bpy.data.lights.new("SculptForgeEnvironmentKey", "AREA")
            data.color = tuple(x / top for x in e)
            data.energy = top * WATTS_PER_IRRADIANCE * radius * radius
            data.shape = "DISK"
            data.size = 2.0 * radius
            data.use_shadow = True
            obj = bpy.data.objects.new("SculptForgeEnvironmentKey", data)
            scene.collection.objects.link(obj)
            obj.location = centre + d * radius * 4.0
            obj.rotation_euler = (-d).to_track_quat("-Z", "Y").to_euler()

    scene.render.engine = engine
    scene.render.resolution_x, scene.render.resolution_y = job["width"], job["height"]
    scene.render.resolution_percentage = 100
    scene.render.image_settings.file_format = "PNG"
    scene.render.image_settings.color_mode = "RGBA"
    scene.render.film_transparent = False
    # The colours as painted: the Standard view transform. Blender's default (AgX, Filmic before 4.0) lifts and flattens them,
    # which 0.16.14 showed as a washed-out still.
    try:
        scene.view_settings.view_transform = VIEW_NAMES[job.get("view_transform", "standard")]
        scene.view_settings.look = "None"
        scene.view_settings.exposure = job.get("exposure", 0.0)
        scene.view_settings.gamma = 1.0
    except (TypeError, AttributeError):
        pass  # (a build without that name keeps its own default; the render still runs)
    samples = 64 if job["mode"] == "still" else 24
    if hasattr(scene, "eevee") and hasattr(scene.eevee, "taa_render_samples"):
        scene.eevee.taa_render_samples = samples

    # The turntable: the camera and its rig turn together about the (Z) up axis through the scene's centre.
    pivot = Matrix.Translation(centre)
    for index, angle in enumerate(orbit_angles(job["frames"]) if job["mode"] == "turntable" else [0.0], start=1):
        spin = pivot @ Matrix.Rotation(angle, 4, "Z") @ pivot.inverted()
        cam.matrix_world = spin @ cam_world
        # (the rig keeps the camera's own frame: its lights are placed along the camera's axes)
        rig.matrix_world = Matrix.Translation(centre) @ (spin @ cam_world).to_3x3().to_4x4()
        scene.render.filepath = os.path.join(folder, "still.png" if job["mode"] == "still" else frame_name(index))
        try:
            bpy.ops.render.render(write_still=True)
        except Exception as e:
            raise JobError("the render failed: %s" % e, EXIT_RENDER)
        if not os.path.isfile(scene.render.filepath):
            raise JobError("the render wrote no image", EXIT_RENDER)
    return EXIT_OK


def run(argv):
    if "--" not in argv:
        sys.stderr.write("SculptForge render: no job folder\n")
        return EXIT_BAD_JOB
    rest = argv[argv.index("--") + 1:]
    if len(rest) != 1 or not os.path.isdir(rest[0]):
        sys.stderr.write("SculptForge render: the job folder is missing\n")
        return EXIT_BAD_JOB
    try:
        return main(os.path.abspath(rest[0]))
    except JobError as e:
        sys.stderr.write("SculptForge render: %s\n" % e)
        return e.code
    except Exception as e:
        sys.stderr.write("SculptForge render: %s: %s\n" % (type(e).__name__, e))
        return EXIT_PYTHON


if __name__ == "__main__":
    code = run(sys.argv)
    sys.stdout.flush()
    sys.stderr.flush()
    if code:
        sys.exit(code)
