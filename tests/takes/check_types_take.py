#!/usr/bin/env python3
# ui_picture_stroke_types: Spray on the drawn picture, played in the app's own loop. Two crossing strokes of each, twice:
# "waited" (the second after the first is on the mesh) and "early" (pressed while it is being laid: done again there). Both are on the picture, the
# picture as the pen left it is the mesh's frame of the same stroke, and early ends where waited does (the same spray).
#   check_types_take.py APP OUT_DIR
import glob, os, shutil, struct, subprocess, sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from picture_off import off, png

app, root = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2])
TYPES = ["spray"]  # (the two stamps are still refused)
STROKES = ["0.40 0.44 0.56 0.52", "0.40 0.54 0.56 0.44"]
fails = []


def points(path):  # x, y, z of every vertex of the app's binary or ascii PLY
    data = open(path, "rb").read()
    head, body = data.split(b"end_header\n", 1)
    lines = head.decode().split("\n")
    at = next(i for i, l in enumerate(lines) if l.startswith("element vertex"))
    count, props = int(lines[at].split()[2]), []
    for l in lines[at + 1:]:
        if not l.startswith("property"):
            break
        props.append(l.split()[1:])
    xyz = [i for i, p in enumerate(props) if p[1] in ("x", "y", "z")]
    if "format ascii 1.0" in lines:
        return [tuple(float(row.split()[i]) for i in xyz) for row in body.decode().split("\n")[:count]]
    kinds = {"float": "f", "float32": "f", "double": "d", "uchar": "B", "uint8": "B", "char": "b", "short": "h", "ushort": "H", "int": "i", "uint": "I"}
    row = struct.Struct("<" + "".join(kinds[p[0]] for p in props))
    return [tuple(v[i] for i in xyz) for v in row.iter_unpack(body[:row.size * count])]


def apart(a, b):
    return max(max(abs(p - q) for p, q in zip(u, v)) for u, v in zip(a, b)) if len(a) == len(b) else float("inf")


def say(line):  # (a green run keeps no test output: the figures go on the run's summary page too)
    print(line)
    if page := os.environ.get("GITHUB_STEP_SUMMARY"):
        with open(page, "a") as f:
            f.write(f"- {line}\n")


def play(kind, early):
    name = f"{kind}-{'early' if early else 'waited'}"
    out = os.path.join(root, name)
    user = os.path.join(out, "user")
    os.makedirs(user)
    done = ["wait_value picture_strokes_waiting == 0 60", "wait_value stroke_draining == 0 60", "wait_idle 30"]
    lines = ["run ui_look look=classic layout=classic", "run new_sphere subdivisions=6", "camera 0 0", "key f", "wait_idle 30", "brush_size 30",
             f"action stroke.type.{kind}", "wait 1", "run export_ply path=before.ply", "wait_idle 30", f"drag_frames {STROKES[0]} 8 first"]
    lines += ["wait_value picture_strokes_waiting == 1 2"] if early else done + ["wait 3"]  # (the mesh's shot of the first: 40 frames at rest)
    lines += [f"drag_frames {STROKES[1]} 8 second"] + done + ["wait 3"] + ["run export_ply path=after.ply", "wait_idle 30"]
    script = os.path.join(out, "case.sfui")
    with open(script, "w") as f:
        f.write("\n".join(lines) + "\n")
    env = dict(os.environ, SF_NO_UPDATE_CHECK="1", SF_ISOLATE="1", SF_USER_DATA_DIR=user, SF_SCREEN_FIRST="1", SF_TAKE_TESTS="1", SF_SCREEN_FIRST_VERTICES="1000",
               SF_PICTURE_SOFTWARE="1", SF_PICTURE_SHOTS=os.path.join(out, "shot"))
    if early:
        env["SF_PICTURE_LAY_DELAY_MS"] = "3000"
    run = subprocess.run([app, "--benchmark-script", script, "--size", "960x600", "--benchmark-out", os.path.join(out, "take.csv"), "--benchmark-no-video",
                          "--log-dir", out], cwd=out, env=env, capture_output=True, text=True, timeout=300)
    text = run.stdout + run.stderr
    fails.extend(f"{name}: {line}" for line in text.splitlines() if line.startswith("FAIL"))
    if run.returncode:
        fails.append(f"{name}: exit code {run.returncode}:\n{text[-3000:]}")
    log = "".join(open(f, errors="replace").read() for f in glob.glob(os.path.join(out, "*.log")))
    said = "\n".join(l for l in log.splitlines() if "picture stroke" in l)[-2000:]
    fails.extend(f"{name}: {line}" for line in log.splitlines() if "WRONG:" in line)
    if sum("moved by the card" in l or "picture stroke: the next one" in l for l in log.splitlines()) != 2 or "not this one" in log:
        fails.append(f"{name}: two strokes by the card wanted:\n{said}")
    if early and "done again on the mesh" not in log:
        fails.append(f"{name}: the second stroke wasn't done again:\n{said}")
    return out


shutil.rmtree(root, ignore_errors=True)
for kind in TYPES:
    outs = [play(kind, False), play(kind, True)]
    try:
        before = points(os.path.join(outs[0], "before.ply"))
        waited, early = (points(os.path.join(o, "after.ply")) for o in outs)
        high = apart(before, waited)
        share, pixels, change = off(os.path.join(outs[0], "shot-0"))
    except (OSError, ValueError, AssertionError) as e:
        fails.append(f"{kind}: {e}")
        continue
    seen, shots = os.path.join(os.path.dirname(root), "ui-shots"), os.path.join(outs[0], "shot-0")
    before_png, picture, mesh = (png(shots + s) for s in ("-before.png", "-picture.png", "-mesh.png"))
    n = mesh[2]
    wrong = [(i // n, y) for y in range(mesh[1]) for i in range(0, len(mesh[3][y]), n) if max(abs(picture[3][y][i + k] - mesh[3][y][i + k]) for k in range(3)) > 6]
    if wrong:
        print(f"WHERE {kind}: {len(wrong)} pixels over 6 levels off, x {min(w[0] for w in wrong)}..{max(w[0] for w in wrong)}, y {min(w[1] for w in wrong)}..{max(w[1] for w in wrong)} of {mesh[0]}x{mesh[1]}")
    if pixels < 300 or share > 0.15:
        os.makedirs(seen, exist_ok=True)
        for which in ("before", "picture", "mesh"):
            shutil.copy(f"{shots}-{which}.png", os.path.join(seen, f"FAIL-types-{kind}-{which}.png"))
    gap = apart(waited, early) / max(high, 1e-12)
    say(f"TYPE {kind:12s} picture wrong {100 * share:5.1f} % of the change, {pixels} pixels; early from waited {100 * gap:.2f} % of the height")
    if high <= 0:
        fails.append(f"{kind}: the strokes moved nothing")
    if pixels < 300 or share > 0.15:
        fails.append(f"{kind}: the picture is off by {100 * share:.1f} % of the change, {pixels} pixels")
    if gap > 0.08:
        fails.append(f"{kind}: pressed early it ends {100 * gap:.1f} % of the height from waited")
for f in fails:
    print("FAIL", f)
sys.exit(1 if fails else 0)
