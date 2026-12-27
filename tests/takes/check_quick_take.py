#!/usr/bin/env python3
# ui_picture_stroke_quick: plays quick_stroke.sfui twice (without and with SF_STROKE_LOG), quick_parts.sfui and quick_turned.sfui in the app's own loop.
#   check_quick_take.py APP TAKES_DIR OUT_DIR
import glob, os, shutil, struct, subprocess, sys

app, takes, root = sys.argv[1], sys.argv[2], sys.argv[3]
shutil.rmtree(root, ignore_errors=True)
fails = []


def play(name, take, **more):
    out = os.path.join(root, name)
    user = os.path.join(out, "user")
    os.makedirs(user)
    env = dict(os.environ, SF_NO_UPDATE_CHECK="1", SF_ISOLATE="1", SF_USER_DATA_DIR=user, SF_SCREEN_FIRST="1", SF_TAKE_TESTS="1",
               SF_SCREEN_FIRST_VERTICES="1000", SF_PICTURE_SOFTWARE="1")
    env.pop("SF_STROKE_LOG", None)
    env.update(more)
    run = subprocess.run([app, "--benchmark-script", os.path.join(takes, take + ".sfui"), "--size", "1280x720", "--benchmark-out",
                          os.path.join(out, "take.csv"), "--benchmark-no-video", "--log-dir", out], cwd=out, env=env,
                         capture_output=True, text=True, timeout=180)
    text = run.stdout + run.stderr
    fails.extend(f"{name}: {line}" for line in text.splitlines() if line.startswith("FAIL"))
    if run.returncode != 0:
        fails.append(f"{name}: exit code {run.returncode}:\n{text[-3000:]}")
    return "".join(open(f, errors="replace").read() for f in glob.glob(os.path.join(out, "*.log"))), out


def want(name, log, text, times):
    if log.count(text) != times:
        fails.append(f"{name}: '{text}' {log.count(text)} times in the log, {times} wanted")


for name, more, times in (("quick", {}, 0), ("quick-log", {"SF_STROKE_LOG": "1"}, 1)):
    log, _ = play(name, "quick_stroke", SF_PICTURE_LAY_DELAY_MS="1500", SF_PICTURE_KEEP_S="1", **more)
    want(name, log, "number 2 on its picture, done again on the mesh", 1)
    want(name, log, "px of depth from what was shown", times)
    want(name, log, "moved by the card", 2)
    want(name, log, "of the card's memory given back", 2)
log, out = play("parts", "quick_parts", SF_PICTURE_FAIL="2")
want("parts", log, "moved by the processor", 1)
want("parts", log, "no picture to paint on, the mesh takes this stroke", 1)
want("parts", log, "not this one", 0)
exports = [os.path.join(out, f) for f in ("parts-before.ply", "parts-after.ply")]
if not all(os.path.exists(f) and os.path.getsize(f) for f in exports):
    fails.append("parts: an export is missing")
elif open(exports[0], "rb").read() == open(exports[1], "rb").read():
    fails.append("parts: the stroke moved nothing")


def points(path):  # x, y, z of every vertex
    data = open(path, "rb").read()
    head, body = data.split(b"end_header\n", 1)
    lines = head.decode().split("\n")
    count = int(next(l for l in lines if l.startswith("element vertex")).split()[2])
    props = []
    for l in lines[next(i for i, l in enumerate(lines) if l.startswith("element vertex")) + 1:]:
        if not l.startswith("property"):
            break
        props.append(l.split()[1:])
    at = [i for i, p in enumerate(props) if p[1] in ("x", "y", "z")]
    if "format ascii 1.0" in lines:
        return [tuple(float(v) for i, v in enumerate(row.split()) if i in at) for row in body.decode().split("\n")[:count]]
    kinds = {"float": "f", "float32": "f", "double": "d", "uchar": "B", "uint8": "B", "char": "b", "short": "h", "ushort": "H", "int": "i", "uint": "I"}
    row = struct.Struct("<" + "".join(kinds[p[0]] for p in props))
    return [tuple(v[i] for i in at) for v in row.iter_unpack(body[:row.size * count])]


def apart(a, b):
    return max(max(abs(p - q) for p, q in zip(u, v)) for u, v in zip(a, b)) if len(a) == len(b) else float("inf")


log, out = play("turned", "quick_turned", SF_PICTURE_LAY_DELAY_MS="1500")
want("turned", log, "the turned view's drawing with 1 strokes in it", 1)
want("turned", log, "the next one, on the turned drawing", 1)
want("turned", log, "number 1 on its picture, done again on the mesh", 1)
want("turned", log, "press: waits for", 0)
want("turned", log, "on the mesh and with the renderer", 4)
names = ("before", "quick", "quick-one", "quick-undone", "waited-one", "waited")
if not all(os.path.exists(os.path.join(out, n + ".ply")) for n in names):
    fails.append("turned: an export is missing")
else:
    mesh = {n: points(os.path.join(out, n + ".ply")) for n in names}
    high = apart(mesh["waited"], mesh["waited-one"])
    print(f"turned: the second stroke moves up to {high:.6f}; quick against waited {apart(mesh['quick'], mesh['waited']):.6f}, "
          f"the first ones {apart(mesh['quick-one'], mesh['waited-one']):.6f}, undone {apart(mesh['quick-undone'], mesh['before']):.6f}")
    if not high > 0 or apart(mesh["quick"], mesh["quick-one"]) == 0:
        fails.append("turned: a second stroke moved nothing")
    if apart(mesh["quick-undone"], mesh["before"]) != 0:
        fails.append("turned: two undos don't give the mesh back")
    if apart(mesh["quick"], mesh["waited"]) > 0.02 * high:  # (the waited one's picture is the card's, the other's is cast on the mesh)
        fails.append("turned: the quick stroke is not the one that waited")
for f in fails:
    print("FAIL", f)
sys.exit(1 if fails else 0)
