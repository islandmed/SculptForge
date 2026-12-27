#!/usr/bin/env python3
# ui_picture_stroke_quick: plays quick_stroke.sfui twice (without and with SF_STROKE_LOG) and quick_parts.sfui in the app's own loop.
# ui_picture_stroke_ahead: the takes of a picture taken while the pen rests, before the press; ui_picture_stroke_ahead_changes: it is thrown away
# as soon as anything it shows has changed, with the control that must see an old one.
#   check_quick_take.py APP TAKES_DIR OUT_DIR [ahead|changes]
import glob, os, shutil, struct, subprocess, sys, time, zlib

app, takes, root = sys.argv[1], sys.argv[2], sys.argv[3]
part = sys.argv[4] if len(sys.argv) > 4 else "quick"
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
    began = time.monotonic()
    run = subprocess.run([app, "--benchmark-script", os.path.join(takes, take + ".sfui"), "--size", "1280x720", "--benchmark-out",
                          os.path.join(out, "take.csv"), "--benchmark-no-video", "--log-dir", out], cwd=out, env=env,
                         capture_output=True, text=True, timeout=180)
    print(f"{name}: {time.monotonic() - began:.0f} s", flush=True)
    text = run.stdout + run.stderr
    fails.extend(f"{name}: {line}" for line in text.splitlines() if line.startswith("FAIL"))
    if run.returncode != 0:
        fails.append(f"{name}: exit code {run.returncode}:\n{text[-3000:]}")
    return "".join(open(f, errors="replace").read() for f in glob.glob(os.path.join(out, "*.log"))), out


def want(name, log, text, times):
    if log.count(text) != times:
        fails.append(f"{name}: '{text}' {log.count(text)} times in the log, {times} wanted")


def done():
    for f in fails:
        print("FAIL", f)
    sys.exit(1 if fails else 0)


for name, more, times in () if part != "quick" else (("quick", {}, 0), ("quick-log", {"SF_STROKE_LOG": "1"}, 1)):
    log, _ = play(name, "quick_stroke", SF_PICTURE_LAY_DELAY_MS="1500", SF_PICTURE_KEEP_S="3", **more)
    want(name, log, "number 2 on its picture, done again on the mesh", 1)
    want(name, log, "px of depth from what was shown", times)
    want(name, log, "moved by the card", 2)
    want(name, log, "of the card's memory given back", 2)
    between = log.split("of the card's memory given back")
    if len(between) < 2 or "the pen is near" not in between[1]:
        fails.append(f"{name}: the memory was not taken again as the pen came near, before the press")
if part == "quick":
    log, out = play("parts", "quick_parts", SF_PICTURE_FAIL="2")
    want("parts", log, "moved by the processor", 1)
    want("parts", log, "no picture to paint on, the mesh takes this stroke", 1)
    want("parts", log, "not this one", 0)
    exports = [os.path.join(out, f) for f in ("parts-before.ply", "parts-after.ply")]
    if not all(os.path.exists(f) and os.path.getsize(f) for f in exports):
        fails.append("parts: an export is missing")
    elif open(exports[0], "rb").read() == open(exports[1], "rb").read():
        fails.append("parts: the stroke moved nothing")
    done()
if part == "ahead":
    log, _ = play("ahead", "quick_ahead", SF_PICTURE_AHEAD="check")
    want("ahead", log, "(taken ahead)", 3)
    want("ahead", log, "taken now: the same to the bit", 3)
    want("ahead", log, "(begun ahead)", 3)
    want("ahead", log, "begun now: alike to the bit", 3)
    want("ahead", log, "NOT THE SAME", 0)
    log, _ = play("rest", "quick_ahead_rest")
    want("rest", log, "taken at rest: the view and the model's facts", 2)
    want("rest", log, "skipped (a take checks", 0)
    want("rest", log, "no picture is taken at rest here", 0)
    log, _ = play("restless", "quick_ahead_restless", SF_PICTURE_AHEAD="restless")
    want("restless", log, "no picture is taken at rest here", 2)
    want("restless", log, "skipped (a take checks", 0)
    done()
for name, top in (("ball-a", (230, 120, 60)), ("ball-b", (60, 150, 230))): # two Lit Spheres of one name
    rows = b"".join(b"\0" + bytes(int(c * (63 - y) / 63) for x in range(64) for c in top) for y in range(64))
    chunk = lambda kind, data: struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))
    os.makedirs(os.path.join(root, name))
    with open(os.path.join(root, name, "Ball.png"), "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", 64, 64, 8, 2, 0, 0, 0)) + chunk(b"IDAT", zlib.compress(rows)) + chunk(b"IEND", b""))
log, _ = play("changes", "quick_ahead_changes", SF_PICTURE_AHEAD="check")
want("changes", log, "NOT THE SAME", 0)
if "taken now: the same to the bit" not in log:
    fails.append("changes: no picture was taken ahead at all")
log, _ = play("blind", "quick_ahead_changes", SF_PICTURE_AHEAD="blind") # (without the count of uploads the same check must see an old picture)
if "NOT THE SAME" not in log:
    fails.append("blind: the check doesn't see a Lit Sphere's contents changed")
done()
