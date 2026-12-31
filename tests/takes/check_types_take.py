#!/usr/bin/env python3
# ui_picture_stroke_types: Spray, Drag Stamp and Slide Stamp on the drawn picture, played in the app's own loop. Two crossing strokes of each, twice:
# "waited" (the second after the first is on the mesh) and "early" (pressed while it is being laid: done again there). Both are on the picture, the
# picture as the pen left it is the mesh's frame of the same stroke, and early ends where waited does (the same spray).
#   check_types_take.py APP OUT_DIR TYPE...   (three tests, to stay under the time a test may take)
import glob, os, shutil, struct, subprocess, sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from picture_off import png

app, root = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2])
TYPES = sys.argv[3:]
if not TYPES or set(TYPES) - {"spray", "drag_stamp", "slide_stamp", "drag_outline"}:
    sys.exit(f"FAIL the types to play, of spray, drag_stamp, slide_stamp, drag_outline: got {TYPES}")
# The stamps: twice on the same spot in the model's middle at full Intensity, to be deep enough to judge. "drag_outline": a Drag Stamp that reaches over
# the outline, where the mesh swells past it and the picture can't before the lift: those pixels are counted apart.
STAMPS = {"drag_stamp": ["0.48 0.48 0.55 0.52"] * 2, "slide_stamp": ["0.45 0.48 0.52 0.52"] * 2, "drag_outline": ["0.40 0.44 0.56 0.52", "0.40 0.54 0.56 0.44"]}
FULL = ["mouse_move 0.5 0.5", "key u", "key 1", "key 0", "key 0", "key enter", "expect_value z_intensity == 100"]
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


def deep(before, after, high):  # the height in radii of what moved: its radius is the farthest moved vertex from the middle of them all
    moved = [a for a, b in zip(before, after) if max(abs(p - q) for p, q in zip(a, b)) > 0.02 * high]
    middle = [sum(c) / len(moved) for c in zip(*moved)]
    return high / max(sum((p - q) ** 2 for p, q in zip(v, middle)) ** 0.5 for v in moved)


def shown(prefix, laid=None):  # (share of the change wrong away from the outline, pixels there, wrong pixels on the outline, the most a pixel changed)
    before, picture, mesh = (png(prefix + "-before.png"), png(prefix + "-picture.png"), png((laid or prefix) + "-mesh.png"))  # (laid: another play's mesh)
    w, h, n, _ = mesh
    inside = [[[sum(f[3][y][x * n:x * n + 3]) > 186 for x in range(w)] for y in range(h)] for f in (before, mesh)]

    def outline(x, y):
        return any(g[j][i] != g[y][x] for g in inside for j in range(max(y - 2, 0), min(y + 3, h)) for i in range(max(x - 2, 0), min(x + 3, w)))

    wrong = change = pixels = edge = most = 0
    for y in range(h):
        a, b, c = before[3][y], picture[3][y], mesh[3][y]
        if a == b and a == c:
            continue
        for x in range(w):
            i = x * n
            d = [abs(c[i + k] - a[i + k]) for k in range(3)]
            e = [abs(b[i + k] - c[i + k]) for k in range(3)]
            if max(d) <= 6 and max(e) <= 6:
                continue
            if outline(x, y):
                edge += max(e) > 6
                continue
            most, pixels, change, wrong = max(most, max(d)), pixels + 1, change + sum(d), wrong + sum(e)
    return wrong / max(change, 1), pixels, edge, most


def say(line):  # (a green run keeps no test output: the figures go on the run's summary page too)
    print(line)
    if page := os.environ.get("GITHUB_STEP_SUMMARY"):
        with open(page, "a") as f:
            f.write(f"- {line}\n")


def other(stroke, aside, size):  # the same stamp 3 px aside (of the 960), or its drag a tenth shorter (a Drag Stamp's Size is its drag)
    x0, y0, x1, y1 = map(float, stroke.split())
    x1, y1 = x0 + (x1 - x0) * size, y0 + (y1 - y0) * size
    return f"{x0 + aside / 960:.5f} {y0:.5f} {x1 + aside / 960:.5f} {y1:.5f}"


def play(kind, early, aside=0, size=1.0):
    name = f"{kind}-{'early' if early else 'waited'}" + (f"-aside{aside}" if aside else "") + (f"-size{size}" if size != 1.0 else "")
    out = os.path.join(root, name)
    user = os.path.join(out, "user")
    os.makedirs(user)
    strokes = [other(s, aside, size if kind == "drag_stamp" else 1.0) for s in STAMPS.get(kind, STROKES)]
    done = ["wait_value picture_strokes_waiting == 0 60", "wait_value stroke_draining == 0 60", "wait_idle 30"]
    lines = ["run ui_look look=classic layout=classic", "run new_sphere subdivisions=6", "camera 0 0", "key f", "wait_idle 30", f"brush_size {round(60 * size) if kind == 'slide_stamp' else 30}",
             f"action stroke.type.{'drag_stamp' if kind == 'drag_outline' else kind}"] + (FULL if kind in STAMPS else []) + ["wait 1", "run export_ply path=before.ply", "wait_idle 30", f"drag_frames {strokes[0]} 8 first"]
    lines += ["wait_value picture_strokes_waiting == 1 2"] if early else done + ["wait 3"]  # (the mesh's shot of the first: 40 frames at rest)
    lines += [f"drag_frames {strokes[1]} 8 second"] + done + ["wait 3"] + ["run export_ply path=after.ply", "wait_idle 30"]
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
        share, pixels, edge, most = shown(os.path.join(outs[0], "shot-0"))
        tall = deep(before, waited, high)
    except (OSError, ValueError, AssertionError) as e:
        fails.append(f"{kind}: {e}")
        continue
    seen, shots = os.path.join(os.path.dirname(root), "ui-shots"), os.path.join(outs[0], "shot-0")
    if pixels < 300 or share > (0.05 if kind in ("drag_stamp", "slide_stamp") else 0.15):
        os.makedirs(seen, exist_ok=True)
        for which in ("before", "picture", "mesh"):
            shutil.copy(f"{shots}-{which}.png", os.path.join(seen, f"FAIL-types-{kind}-{which}.png"))
    gap = apart(waited, early) / max(high, 1e-12)
    say(f"TYPE {kind:12s} picture wrong {100 * share:5.1f} % of the change, {pixels} pixels, {edge} wrong on the outline; {tall:.2f} radii high, {most} levels; early from waited {100 * gap:.2f} % of the height")
    if kind in ("drag_stamp", "slide_stamp") and (tall < 0.1 or most < 12):
        fails.append(f"{kind}: too shallow to judge: {tall:.2f} radii high (0.1 wanted), {most} levels (12 wanted)")
    if high <= 0:
        fails.append(f"{kind}: the strokes moved nothing")
    bar = 0.05 if kind in ("drag_stamp", "slide_stamp") else 0.15
    if bar == 0.05:  # the counter-proof: this comparison has to see a stamp 3 px aside, and one a tenth smaller
        for what, aside, size in (("3 px aside", 3, 1.0), ("a tenth smaller", 0, 0.9)):
            try:
                seen_off = shown(os.path.join(outs[0], "shot-0"), os.path.join(play(kind, False, aside, size), "shot-0"))[0]
            except (OSError, ValueError, AssertionError) as e:
                fails.append(f"{kind} {what}: {e}")
                continue
            say(f"TYPE {kind:12s} against one {what}: {100 * seen_off:5.1f} % wrong (must be over the bar of 5)")
            if seen_off <= bar:
                fails.append(f"{kind}: the take can't see a stamp {what}: {100 * seen_off:.1f} %")
    if pixels < 300 or share > bar:
        fails.append(f"{kind}: the picture is off by {100 * share:.1f} % of the change, {pixels} pixels")
    if gap > 0.08:
        fails.append(f"{kind}: pressed early it ends {100 * gap:.1f} % of the height from waited")
for f in fails:
    print("FAIL", f)
sys.exit(1 if fails else 0)
