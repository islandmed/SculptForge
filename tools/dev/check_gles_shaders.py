#!/usr/bin/env python3
# SculptForge - open source digital sculpting
# SPDX-License-Identifier: GPL-3.0-or-later
"""Checks that every shader the renderer compiles is valid GLSL ES 3.20 (the Android renderer) and desktop GLSL 3.30, and
that each program's stages fit: every input of a stage is an output of the one before it.

The renderer writes its shaders once, as "#version 330 core", and src/render/GL.cpp (shaderSourceES) swaps in the ES
header when it compiles them on Android. Desktop Mesa accepts things a phone's driver doesn't, so this takes the same
sources, puts on the same header and runs glslangValidator on every program (stage by stage, then linked). glslang's link
doesn't mind a fragment input no stage writes, but Apple's linker refuses the program ("Input of fragment shader 'vPaint'
not written by vertex shader": Focus Detail drew nothing on a Mac), so the stages' in/out declarations are compared here,
after the preprocessor, for every mesh variant the renderer can build (tests/data/mesh_variants.txt, kept current by
tests/test_mesh_variants.cpp):

    tools/dev/check_gles_shaders.py            exit 1 on an error (ctest gles_shaders; skipped when glslangValidator is missing)
    tools/dev/check_gles_shaders.py --dump DIR write every ES source and stop (to look at one, or to try another validator)
    tools/dev/check_gles_shaders.py --self-test the interface comparison catches an unwritten input

A shader added to src/render needs a line in PROGRAMS below (this check fails on one it doesn't know), so it is checked too.
"""
import re
import shutil
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]

# GL.cpp shaderSourceES: keep in step (the check below fails when the header there changes).
ES_HEADER = ("#version 320 es\n"
             "precision highp float;\nprecision highp int;\nprecision highp sampler2D;\n"
             "precision highp usampler2D;\nprecision highp isampler2D;\nprecision highp samplerBuffer;\n"
             "precision highp usamplerBuffer;\nprecision highp isamplerBuffer;\n")

# Renderer::meshProgramKey -> its #defines, every variant (key: names)
VARIANTS = ROOT / "tests/data/mesh_variants.txt"


def mesh_variants():
    out = []
    for line in VARIANTS.read_text(encoding="utf-8").splitlines():
        if line and not line.startswith("#"):
            key, names = line.split(":", 1)
            out.append((int(key), names.split()))
    return out


# every program: name -> (file, [(stage, constant or constant + constant)...], defines)
# stage is vert, frag or geom; "A+B" is the text of A followed by B.
PROGRAMS = {
    "wire": ("Renderer.cpp", [("vert", "kDabSH+kWaitSH+kCardSteps+kWireVS"), ("frag", "kWireFS")]),
    "kept places, a cluster drawn in": ("CardKept.cpp", [("vert", "kFirstVS+kCardPlace+kDecode+kFirstMain"), ("frag", "kFirstFS")]),
    "kept places, whole steps": ("CardKept.cpp", [("vert", "kStepVS"), ("frag", "kVersion+kCardStepsFS+kDecode+kStepMain")]),
    "wire lines": ("Renderer.cpp", [("vert", "kDabSH+kWaitSH+kCardSteps+kWireVS"), ("geom", "kWireLineGS"), ("frag", "kWireLineFS")]),
    "vertex id probe": ("Renderer.cpp", [("vert", "kVertexIdVS"), ("frag", "kVertexIdFS")]),
    "background": ("Renderer.cpp", [("vert", "kBgVS"), ("frag", "kBgFS")]),
    "reference image": ("Renderer.cpp", [("vert", "kReferenceVS"), ("frag", "kReferenceFS")]),
    "floor": ("Renderer.cpp", [("vert", "kFloorVS"), ("frag", "kFloorFS")]),
    "environment background": ("Renderer.cpp", [("vert", "kBgVS"), ("frag", "kEnvBgFS")]),
    "splats": ("Renderer.cpp", [("vert", "kSplatSH+kSplatVS"), ("frag", "kSplatFS")]),
    "splat colour": ("Renderer.cpp", [("vert", "kBgVS"), ("frag", "kSplatSH+kSplatColorFS")]),
    "shadows and AO": ("Occlusion.cpp", [("vert", "kVS"), ("frag", "kOccFS")]),
    "shadows blur": ("Occlusion.cpp", [("vert", "kVS"), ("frag", "kBlurFS")]),
    "shadows composite": ("Occlusion.cpp", [("vert", "kVS"), ("frag", "kCompFS")]),
    "glass blur": ("GlassBackdrop.cpp", [("vert", "kVS"), ("frag", "kBlurFS")]),
    "still shadows": ("RendererStill.cpp", [("vert", "kVS"), ("frag", "kCompositeFS")]),
    "UV view background": ("UvView.cpp", [("vert", "kBgVS"), ("frag", "kBgFS")]),
    "UV view mesh": ("UvView.cpp", [("vert", "kMeshVS"), ("frag", "kMeshFS")]),
    "screen stroke": ("ScreenStroke.cpp", [("vert", "kVS"), ("frag", "kFS")]),
    "screen stroke, on the picture": ("ScreenStroke.cpp", [("vert", "kVS"), ("frag", "kPictureFS")]),
    "picture's surface, start": ("PictureSurface.cpp", [("vert", "kFullVS"), ("frag", "kPointSH+kNormalSH+kStartFS")]),
    "picture's surface, dabs": ("PictureSurface.cpp", [("vert", "kFullVS"), ("frag", "kDabSH+kHeldSH+kDabFS")]),
    "picture's surface": ("PictureSurface.cpp", [("vert", "kPointSH+kDabSH+kHeldSH+kShownSH+kDrawVS"), ("frag", "kPointSH+kNormalSH+kDabSH+kHeldSH+kShownSH+kValuesSH+kPictureShadeSH+kDrawFS")]),
    "picture's surface, something masked": ("PictureSurface.cpp", [("vert", "kPointSH+kDabSH+kHeldSH+kShownSH+kDrawVS"), ("frag", "kPointSH+kNormalSH+kDabSH+kHeldSH+kShownSH+kValuesSH+kPictureShadeSH+kDrawFS")], ["PULLED"]),
    "picture's surface, onto the view": ("PictureSurface.cpp", [("vert", "kFullVS"), ("frag", "kCopyFS")]),
}
# shaders outside src/render that are desktop-only today (the Android build leaves them out), so not checked
SKIPPED = {"src/app/Calibration.cpp", "src/app/OptimisticBench.cpp"}

TOKEN = re.compile(r'R"([^()\\\s]{0,16})\((.*?)\)\1"|"((?:[^"\\\n]|\\.)*)"|(//[^\n]*)|([A-Za-z_]\w*)', re.S)


def unescape(s):
    return re.sub(r"\\(.)", lambda m: {"n": "\n", "t": "\t"}.get(m.group(1), m.group(1)), s)


def evaluate(expr, macros):
    """The text of a C++ expression made of string literals, raw string literals and macros that are those."""
    out = []
    for m in TOKEN.finditer(expr):
        if m.group(2) is not None:
            out.append(m.group(2))
        elif m.group(3) is not None:
            out.append(unescape(m.group(3)))
        elif m.group(5) in macros: # (group 4 is a comment between two literals)
            out.append(macros[m.group(5)])
    return "".join(out)


def constants(path):
    """name -> text of every `const char* kName = <string literals>;` in a source file."""
    text = path.read_text(encoding="utf-8")
    macros = {}
    for m in re.finditer(r"^#define\s+(\w+)((?:[^\n]*\\\n)*[^\n]*)", text, re.M):
        macros[m.group(1)] = evaluate(m.group(2).replace("\\\n", "\n"), {})
    found = {}
    for m in re.finditer(r"\bconst char\*\s+(k\w+)\s*=\s*", text):
        i, depth, raw = m.end(), 0, None
        # the end of the declaration: the first ';' outside a literal
        while i < len(text):
            if text.startswith('R"', i):
                d = re.match(r'R"([^()\\\s]{0,16})\(', text[i:])
                i = text.index(")" + d.group(1) + '"', i) + len(d.group(1)) + 2
                continue
            if text[i] == '"':
                i += 1
                while text[i] != '"':
                    i += 2 if text[i] == "\\" else 1
            elif text.startswith("//", i):
                i = text.index("\n", i)
            elif text[i] == ";":
                break
            i += 1
        found[m.group(1)] = evaluate(text[m.end():i], macros)
    return found


def card_steps(stage="vert"):
    """A drag of steps as the app puts it together (render/CardShader.cpp cardShader): the head, what the stage has of a point, each kind's formula, the call that picks one, the loop."""
    ours = constants(ROOT / "src/render/CardShader.cpp")
    raw = [m.group(1) for p in sorted((ROOT / "src/core").glob("*.cpp")) for m in re.finditer(r'R"\((\nvoid card\w+\(int head, int step.*?)\)"', p.read_text(encoding="utf-8"), re.S)]
    if not raw:
        raise SystemExit("no kind of step found in src/core (core/CardSteps.h)")
    calls = "".join(f"    if (kind == {i}) {re.search(r'void (card[A-Za-z0-9_]+)', text).group(1)}(head, step, p, x, way, u, G);\n" for i, text in enumerate(raw))
    own = ours["kVertexSH"] if stage == "vert" else ours["kFragmentSH"]
    return ours["kCardHeadSH"] + own + ours["kPlaceSH"] + "".join(raw) + "void cardKind(int kind, int head, int step, CardPoint p, vec3 x, mat3 way, inout vec3 u, inout mat3 G) {\n" + calls + "}\n" + ours["kCardSH"] + (ours["kStartSH"] if stage == "vert" else "")


def validator():
    return shutil.which("glslangValidator") or shutil.which("glslang")


def es_source(body, defines):
    """What shaderSourceES hands the driver: the ES header in place of the desktop #version line, after the defines."""
    prefix = "".join(f"#define {d}\n" for d in defines)
    src = prefix + body if not body.lstrip().startswith("#version") else None
    if src is None:  # a shader with its own "#version 330 core" line: the header replaces it, defines go after
        rest = body.split("\n", 1)[1] if "\n" in body else ""
        src = prefix + rest
    return ES_HEADER + src


def desktop_source(body, defines):
    """What Renderer hands a desktop driver: "#version 330 core", the defines, the body (or a shader's own #version line)."""
    prefix = "".join(f"#define {d}\n" for d in defines)
    if body.lstrip().startswith("#version"):
        first, _, rest = body.lstrip().partition("\n")
        return first + "\n" + prefix + rest
    return "#version 330 core\n" + prefix + body


DECL = re.compile(r"(?:^|(?<=;))\s*(?:layout\s*\([^)]*\)\s*)?((?:(?:flat|smooth|noperspective|centroid|invariant|highp|mediump|lowp)\s+)*)"
                  r"(in|out)\s+\w+\s+([^;{}()]+);", re.M)


def interface(text):
    """{"in": {name: interpolation}, "out": ...} of a preprocessed stage's global in/out variables (a geometry stage's arrays
    by name; interpolation "flat", "noperspective" or "smooth")."""
    text = re.sub(r"/\*.*?\*/|//[^\n]*", " ", text, flags=re.S)
    flat, depth = [], 0
    for ch in text:  # (only what is outside every function and block)
        depth += ch == "{"
        if depth == 0:
            flat.append(ch)
        depth -= ch == "}" and depth > 0
    found = {"in": {}, "out": {}}
    for m in DECL.finditer("".join(flat)):
        how = next((q for q in ("flat", "noperspective") if q in m.group(1).split()), "smooth")
        for name in m.group(3).split(","):
            name = re.sub(r"\[.*?\]", "", name).strip()
            if re.fullmatch(r"[A-Za-z_]\w*", name):
                found[m.group(2)][name] = how
    return found


def unwritten(stages):
    """A line for each input of a geom/frag stage its predecessor doesn't write, or writes with another interpolation
    (GLSL 4.10, Apple's OpenGL: a link error). `stages` is [(stage, preprocessed text)] in pipeline order; gl_ built-ins
    aren't declared, so never counted."""
    out, before = [], None
    for stage, text in stages:
        io = interface(text)
        if before is not None:
            for name, how in sorted(io["in"].items()):
                if name not in before[1]:
                    out.append(f"{stage} shader input {name} is not written by the {before[0]} shader")
                elif before[1][name] != how:
                    out.append(f"{stage} shader input {name} is {how}, the {before[0]} shader's output {before[1][name]}")
        before = (stage, io["out"])
    return out


UNITS = 16  # texture units one stage may read: all OpenGL 3.3 and ES 3.2 promise, and all a Mac gives (Mesa and NVIDIA: 32)
SAMPLER = re.compile(r"\buniform\s+(?:(?:highp|mediump|lowp)\s+)?[iu]?sampler\w+\s+([^;]+);")


def units(text):
    """The samplers a preprocessed stage declares and reads (an array counts each of its elements)."""
    text = re.sub(r"/\*.*?\*/|//[^\n]*", " ", text, flags=re.S)
    found = {}
    for m in SAMPLER.finditer(text):
        for name in m.group(1).split(","):
            size = re.search(r"\[\s*(\d+)\s*\]", name)
            name = re.sub(r"\[.*?\]", "", name).strip()
            if len(re.findall(rf"\b{name}\b", text)) > 1:  # (more than its declaration)
                found[name] = int(size.group(1)) if size else 1
    return found


def too_many(stages):
    out = []
    for stage, text in stages:
        found = units(text)
        if (n := sum(found.values())) > UNITS:
            out.append(f"{stage} shader reads {n} textures, a Mac gives {UNITS}: {', '.join(sorted(found))}")
    return out


def self_test():
    vert = "#version 330 core\nout vec4 vNormal; out vec3 vPos, vView;\nvoid main() { if (true) { } gl_Position = vec4(0.0); }\n"
    frag = "#version 330 core\nin vec4 vNormal;\nflat in vec3 vPos;\nin vec4 vPaint; // micro: never written\nout vec4 o;\nvoid main() { o = vNormal + vPaint; }\n"
    geom = "layout(triangles) in;\nlayout(triangle_strip, max_vertices = 3) out;\nin vec4 vNormal[];\nout vec4 gNormal;\nvoid main() {}\n"
    ok = unwritten([("vert", vert), ("frag", frag)]) == ["frag shader input vPaint is not written by the vert shader",
                                                         "frag shader input vPos is flat, the vert shader's output smooth"]
    ok &= unwritten([("vert", vert), ("frag", frag.replace("in vec4 vPaint;", ""))]) == [
        "frag shader input vPos is flat, the vert shader's output smooth"]
    ok &= unwritten([("vert", vert.replace("out vec3", "flat out vec3")), ("frag", frag.replace("in vec4 vPaint;", ""))]) == []
    ok &= unwritten([("vert", vert), ("geom", geom), ("frag", "in vec4 gNormal;\nin vec4 vNormal;\n")]) == [
        "frag shader input vNormal is not written by the geom shader"]
    many = "".join(f"uniform sampler2D u{i};\n" for i in range(16)) + "uniform highp usamplerBuffer uIdle; // uIdle\nvoid main() { %s }\n"
    read = " ".join(f"f(u{i});" for i in range(16))
    ok &= too_many([("frag", many % read)]) == [] and units(many % read).get("uIdle") is None
    ok &= len(too_many([("frag", many % (read + " g(uIdle);"))])) == 1
    ok &= units("uniform sampler2D uA[3];\nvoid main() { f(uA[0]); }") == {"uA": 3}
    print("self-test " + ("passed" if ok else "FAILED"))
    return 0 if ok else 1


# The mesh shader's functions that the held picture's shading (src/render/PictureShade.h) has a copy of
SAME_SHADING = ("addedLights", "envSample", "shIrradiance", "toneMapped", "directLights", "pbrShade")
PICTURE_SHADE_MAIN = """out vec4 fragColor;
void main() { vec3 n = normalize(gl_FragCoord.xyz); fragColor = vec4(reshaded(vec3(0.5), ivec2(gl_FragCoord.xy), n, vec3(0.0, 0.0, 1.0), n.zxy, vec3(0.0, 0.0, 1.0)), 1.0); }
"""


def function(text, name):
    """The text of a GLSL function that ends with a brace in the first column."""
    m = re.search(rf"^\w+ {name}\(.*?^}}$", text, re.M | re.S)
    return m.group(0) if m else ""


MOST = []  # (textures read, program, stage) of each program's fullest stage


def check(glsl, work, n, name, stages):
    """The problems of one program: [(stage, ES source, desktop source)]."""
    errors, es_paths, preprocessed = [], [], []
    tag = f"{n:03d}-{re.sub(r'[^A-Za-z0-9+]+', '_', name)}"
    for stage, es, desk in stages:
        p, d = work / f"{tag}.{stage}", work / f"{tag}.desktop.{stage}"
        p.write_text(es, encoding="utf-8")
        d.write_text(desk, encoding="utf-8")
        es_paths.append(p)
        for path, what in ((p, "GLSL ES 3.20"), (d, "desktop GLSL 3.30")):  # each stage on its own: the error names the line
            r = subprocess.run([glsl, "-S", stage, str(path)], capture_output=True, text=True)
            if r.returncode:
                errors.append(f"{name}: {stage} shader is not valid {what}:\n" + "\n".join(
                    l for l in (r.stdout + r.stderr).splitlines() if l.startswith(("ERROR", "WARNING: 0")) or "error" in l.lower()))
        r = subprocess.run([glsl, "-E", "-S", stage, str(d)], capture_output=True, text=True)
        preprocessed.append((stage, r.stdout))
    r = subprocess.run([glsl, "-l", *map(str, es_paths)], capture_output=True, text=True)  # linked: the stages' interfaces
    if r.returncode:
        errors.append(f"{name}: stages do not link:\n" + "\n".join(l for l in (r.stdout + r.stderr).splitlines() if "ERROR" in l))
    errors += [f"{name}: {e} (Apple's linker refuses the program)" for e in unwritten(preprocessed)]
    errors += [f"{name}: {e}" for e in too_many(preprocessed)]
    MOST.append(max((sum(units(t).values()), name, stage) for stage, t in preprocessed))
    return errors


def main():
    if sys.argv[1:] == ["--self-test"]:
        return self_test()
    dump = Path(sys.argv[2]) if len(sys.argv) == 3 and sys.argv[1] == "--dump" else None
    glsl = validator()
    if not glsl and not dump:
        print("glslangValidator not found: GLES shaders not checked")
        return 77  # (ctest SKIP_RETURN_CODE)
    gl_cpp = (ROOT / "src/render/GL.cpp").read_text(encoding="utf-8")
    if "#version 320 es" not in gl_cpp or ES_HEADER.splitlines()[1] not in gl_cpp.replace('\\n"\n', "\n").replace('"', ""):
        print("src/render/GL.cpp: the GLES shader header changed; update ES_HEADER in tools/dev/check_gles_shaders.py")
        return 1
    files = {p.name: constants(p) for p in (ROOT / "src/render").glob("*.cpp")}
    files["DabShader.h"] = constants(ROOT / "src/render/DabShader.h")
    files["PictureShade.h"] = constants(ROOT / "src/render/PictureShade.h")
    errors = []
    # a shader constant this check doesn't know
    known = {(f, c) for f, parts, *_ in PROGRAMS.values() for _, expr in parts for c in expr.split("+")}
    known |= {("Renderer.cpp", c) for c in ("kMeshVS", "kMeshFS", "kMeshGS")} | {("MicroRenderer.cpp", "kMicroVS")}
    for fname, consts in files.items():
        for name, text in consts.items():
            if ("#version 330" in text or name.endswith(("VS", "FS", "GS"))) and (fname, name) not in known:
                if not any(fname in s for s in SKIPPED):
                    errors.append(f"src/render/{fname}: shader {name} is not listed in tools/dev/check_gles_shaders.py PROGRAMS")
    shared = {"kCardSteps": card_steps(), "kCardStepsFS": card_steps("frag"), "kCardPlace": constants(ROOT / "src/render/CardShader.cpp")["kPlaceSH"], "kVersion": "#version 330 core\n"}
    jobs = []  # (name, [(stage, ES source, desktop source)])
    for name, (fname, parts, *more) in PROGRAMS.items():
        stages = []
        for stage, expr in parts:
            try:
                body = "".join((files["DabShader.h"] if c == "kDabSH" else files["PictureShade.h"] if c == "kPictureShadeSH" else shared if c in shared else files[fname])[c] for c in expr.split("+"))
            except KeyError as e:
                errors.append(f"{name}: no constant {e} in src/render/{fname}")
                break
            stages.append((stage, es_source(body, more[0] if more else []), desktop_source(body, more[0] if more else [])))
        else:
            jobs.append((name, stages))
    renderer = files["Renderer.cpp"]
    shade = files["PictureShade.h"]["kPictureShadeSH"]
    for values in ([], ["PICTURE_VALUES"]):
        body = "#version 330 core\n#ifdef PICTURE_VALUES\nvoid pictureValues(ivec2 p, inout vec3 c, inout float r, inout float m, inout float k) { r += float(p.x); }\n#endif\n" + shade + PICTURE_SHADE_MAIN
        full = "#version 330 core\nvoid main() { gl_Position = vec4(float(gl_VertexID)); }\n"
        jobs.append((f"picture's materials {' '.join(values)}", [("vert", es_source(full, []), desktop_source(full, [])), ("frag", es_source(body, values), desktop_source(body, values))]))
    for name in SAME_SHADING:
        ours, theirs = function(shade, name), function(renderer["kMeshFS"], name)
        if not ours or ours != theirs:
            errors.append(f"{name}() in src/render/PictureShade.h is not the mesh shader's (Renderer.cpp, kMeshFS): keep them the same, word for word")
    micro = files["MicroRenderer.cpp"]["kMicroVS"]
    for key, defs in mesh_variants():
        # (micro programs: the micro vertex shader and the mesh fragment shader under MICRO; the geometry shader with TEXTURED)
        parts = [("vert", micro if "MICRO" in defs else (files["DabShader.h"]["kDabSH"] + renderer["kWaitSH"] + card_steps() if "GHOST" in defs else "") + renderer["kMeshVS"]), ("frag", renderer["kMeshFS"])]
        if "TEXTURED" in defs:
            parts.insert(1, ("geom", renderer["kMeshGS"]))
        jobs.append((f"mesh variant {key} ({' '.join(defs) or 'plain'})",
                     [(stage, es_source(body, defs), desktop_source(body, defs)) for stage, body in parts]))
    if errors:
        print("\n".join(errors))
    work = dump or Path(tempfile.mkdtemp(prefix="sf-gles-"))
    work.mkdir(parents=True, exist_ok=True)
    try:
        if dump:
            for n, (name, stages) in enumerate(jobs):
                for stage, es, _ in stages:
                    (work / f"{n:03d}-{re.sub(r'[^A-Za-z0-9+]+', '_', name)}.{stage}").write_text(es, encoding="utf-8")
        else:
            with ThreadPoolExecutor(max_workers=4) as pool:
                for found in pool.map(lambda j: check(glsl, work, j[0], *j[1]), enumerate(jobs)):
                    errors += found
    finally:
        if not dump:
            shutil.rmtree(work, ignore_errors=True)
    if dump:
        print(f"{len(jobs)} programs written to {work}")
        return 0
    for e in errors:
        print(e)
    print(f"{len(jobs)} programs checked (GLSL ES 3.20, desktop GLSL 3.30, stage interfaces), {len(errors)} problems")
    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main())
