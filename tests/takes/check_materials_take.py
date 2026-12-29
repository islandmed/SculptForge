#!/usr/bin/env python3
# ui_picture_stroke_materials: one stroke on the picture in each material, played in the app's own loop (the only one that paints there).
#   check_materials_take.py APP OUT_DIR
# The picture as the pen left it is compared with the mesh's own frame of the same stroke (SF_PICTURE_SHOTS), where the stroke changed the
# view: the share of the change that is wrong, against the same share under a plain Lit Sphere. Every stroke leaves the same mesh and its undo is exact.
import glob, os, shutil, struct, subprocess, sys, zlib

app, root = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2])
LIT = ["set_material name=Sculpt", "lights remove=all", "light ambient=0", "viewport_shading mode=lit_sphere"]
PAINT = ["mask_rect x0=-1 x1=0 y0=-1 y1=1", "paint_fill color=20c040", "mask_clear"]  # half the ball green: the border runs through the stroke
MATERIALS = [
    ("lit", LIT),
    ("lit_lights", LIT + ["light ambient=0.3", "lights add=key", "lights add=rim"]),
    ("studio", LIT + ["set_material name=studio"]),
    ("studio_lights", LIT + ["set_material name=studio", "lights add=key"]),
    ("pbr", LIT + ["viewport_shading mode=pbr roughness=0.45 metallic=0"]),
    ("pbr_metal", LIT + ["viewport_shading mode=pbr roughness=0.2 metallic=1 tone_map=agx"]),
    ("pbr_lights", LIT + ["viewport_shading mode=pbr roughness=0.6 metallic=0 tone_map=reinhard", "lights add=key"]),
    ("lit_painted", LIT + PAINT),
    ("studio_painted", LIT + ["set_material name=studio"] + PAINT),
    ("pbr_painted", LIT + ["viewport_shading mode=pbr roughness=0.45 metallic=0"] + PAINT),
]

MATERIALS = [("lit", LIT), ("studio", LIT + ["set_material name=studio"])]  # (the try: two are enough to see it)


def take():
    lines = ["run ui_look look=classic layout=classic", "run new_sphere subdivisions=6", "run save_project path=start.sfproj"]
    for name, commands in MATERIALS:
        lines += ["run open path=start.sfproj"] + ["run " + c for c in commands]
        lines += ["camera 0 0", "key f", "wait_idle 30", "brush_size 40", "wait 1", f"run export_ply path={name}-before.ply", "wait_idle 30",
                  f"drag_frames 0.42 0.45 0.55 0.55 12 {name}", "wait_value picture_strokes_waiting == 0 60", "wait_value stroke_draining == 0 60", "wait_value picture_mesh_shot == 1 120", "wait_idle 30",
                  f"run export_ply path={name}-after.ply", "wait_idle 30", "key ctrl+z", "wait_value picture_strokes_waiting == 0 60",
                  "wait_value stroke_draining == 0 60", "wait_idle 30", f"run export_ply path={name}-undone.ply", "wait_idle 30"]
    return "\n".join(lines) + "\n"


def png(path):  # 8 bits a channel, RGB or RGBA: (width, height, channels, rows)
    data = open(path, "rb").read()
    w, h, bits, kind = struct.unpack(">IIBB", data[16:26])
    assert data[:8] == b"\x89PNG\r\n\x1a\n" and bits == 8 and kind in (2, 6), path
    n, at, packed = (3 if kind == 2 else 4), 8, b""
    while at < len(data):
        size, = struct.unpack(">I", data[at:at + 4])
        if data[at + 4:at + 8] == b"IDAT":
            packed += data[at + 8:at + 8 + size]
        at += size + 12
    raw, rows, last, step = zlib.decompress(packed), [], bytearray(w * n), w * n + 1
    for y in range(h):
        f, row = raw[y * step], bytearray(raw[y * step + 1:(y + 1) * step])
        for i in range(len(row) if f else 0):
            a, b, c = row[i - n] if i >= n else 0, last[i], last[i - n] if i >= n else 0
            if f == 4:
                p = a + b - c
                da, db, dc = abs(p - a), abs(p - b), abs(p - c)
                guess = a if da <= db and da <= dc else b if db <= dc else c
            else:
                guess = (0, a, b, (a + b) // 2)[f]
            row[i] = (row[i] + guess) & 255
        rows.append(row)
        last = row
    return w, h, n, rows


def off(prefix):  # (the share of the change that is wrong, how many pixels changed, the change's mean)
    before, picture, mesh = (png(prefix + s) for s in ("-before.png", "-picture.png", "-mesh.png"))
    assert before[:3] == picture[:3] == mesh[:3], "the three frames differ in size"
    w, h, n, _ = mesh
    wrong = change = pixels = 0
    for y in range(h):
        a, b, c = before[3][y], picture[3][y], mesh[3][y]
        if a == c and a == b:
            continue
        for x in range(w):
            i = x * n
            d = [abs(c[i + k] - a[i + k]) for k in range(3)]
            e = [abs(b[i + k] - c[i + k]) for k in range(3)]
            if max(d) > 6 or max(e) > 6:  # (what the picture alone changed counts too)
                pixels += 1
                change += sum(d)
                wrong += sum(e)
    return wrong / max(change, 1), pixels, change / max(3 * pixels, 1)


def main():
    shutil.rmtree(root, ignore_errors=True)
    user = os.path.join(root, "user")
    os.makedirs(user)
    script = os.path.join(root, "materials.sfui")
    with open(script, "w") as f:
        f.write(take())
    env = dict(os.environ, SF_NO_UPDATE_CHECK="1", SF_ISOLATE="1", SF_USER_DATA_DIR=user, SF_SCREEN_FIRST="1", SF_TAKE_TESTS="1", SF_SCREEN_FIRST_VERTICES="1000",
               SF_PICTURE_SOFTWARE="1", SF_PICTURE_SHOTS=os.path.join(root, "shot"), SF_TRY_REST=os.path.join(root, "shot-0-"))
    run = subprocess.run([app, "--benchmark-script", script, "--size", "960x600", "--benchmark-out", os.path.join(root, "take.csv"), "--benchmark-no-video",
                          "--log-dir", root], cwd=root, env=env, capture_output=True, text=True, timeout=1700)
    text = run.stdout + run.stderr
    fails = [line for line in text.splitlines() if line.startswith("FAIL")]
    if run.returncode:
        fails.append(f"exit code {run.returncode}:\n{text[-3000:]}")
    log = "".join(open(f, errors="replace").read() for f in glob.glob(os.path.join(root, "*.log")))
    by_card = log.count("moved by the card")
    if by_card != len(MATERIALS) or "not this one" in log or "the mesh takes this stroke" in log:
        fails.append(f"{len(MATERIALS)} strokes on the card's picture wanted, {by_card} were:\n" + "\n".join(l for l in log.splitlines() if "picture stroke" in l)[-3000:])

    def read(name):
        path = os.path.join(root, name + ".ply")
        return open(path, "rb").read() if os.path.exists(path) else b""

    plain = None
    for k, (name, _) in enumerate(MATERIALS):
        before, after, undone = read(name + "-before"), read(name + "-after"), read(name + "-undone")
        if not before or not after or before == after:
            fails.append(f"{name}: no export, or the stroke moved nothing")
        if undone != before:
            fails.append(f"{name}: undo is not exact")
        if after != read("lit_painted-after" if "painted" in name else "lit-after"):  # (the paint is in the file)
            fails.append(f"{name}: another mesh than under the Lit Sphere")
        try:
            share, pixels, change = off(os.path.join(root, f"shot-{k}"))
        except (OSError, AssertionError) as e:
            fails.append(f"{name}: {e}")
            continue
        print(f"MATERIAL {name:14s} wrong {100 * share:5.1f} % of the change, {pixels} pixels, changed by {change:.1f} of 255")
        if plain is None:
            plain = share
        if pixels < 500 or share > min(1.5 * plain + 0.02, 0.15):
            fails.append(f"{name}: the picture is off by {100 * share:.1f} % of the change (a plain Lit Sphere: {100 * plain:.1f} %), {pixels} pixels")
    fails.append("TRY: red on purpose, so that the log is shown")
    for f in fails:
        print("FAIL", f)
    if True:  # (the try: its pictures and what the app said)
        keep = os.path.join(os.path.dirname(root), "ui-shots", "try-materials-" + str(os.getpid()))
        os.makedirs(keep)
        for k in (0, 1):
            for p in glob.glob(os.path.join(root, f"shot-{k}-*.png")):
                shutil.copy(p, keep)
        print("\n".join([l for l in log.splitlines() if "picture stroke" in l or "Hardware" in l or "View frame" in l or "begins on" in l or "TRY" in l][:160]))
    return 1 if fails else 0


sys.exit(main())
