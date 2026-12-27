#!/usr/bin/env python3
# ui_picture_stroke_levels: plays tests/takes/levels_stroke.sfui in the app's own loop and compares what it exported.
# Not covered: a second stroke drawn and lifted before the waiting step has run goes to the mesh (the held press's replay).
#   check_levels_take.py APP TAKE OUT_DIR
import glob, os, shutil, subprocess, sys

app, take, out = sys.argv[1], sys.argv[2], sys.argv[3]
shutil.rmtree(out, ignore_errors=True)
os.makedirs(out)
env = dict(os.environ, SF_NO_UPDATE_CHECK="1", SF_ISOLATE="1", SF_USER_DATA_DIR=os.path.join(out, "user"),
           SF_SCREEN_FIRST="1", SF_TAKE_TESTS="1", SF_SCREEN_FIRST_VERTICES="1000", SF_PICTURE_SOFTWARE="1", SF_PICTURE_LAY_DELAY_MS="1500")
run = subprocess.run([app, "--benchmark-script", take, "--size", "1280x720", "--benchmark-out", os.path.join(out, "take.csv"),
                      "--benchmark-no-video", "--log-dir", out], cwd=out, env=env, capture_output=True, text=True, timeout=280)
text = run.stdout + run.stderr
fails = [line for line in text.splitlines() if line.startswith("FAIL")]
if run.returncode != 0:
    fails.append(f"exit code {run.returncode}:\n{text[-3000:]}")
log = "".join(open(f, errors="replace").read() for f in glob.glob(os.path.join(out, "*.log")))
laid = sum(1 for line in log.splitlines() if "picture stroke:" in line and " dabs (" in line)
if laid != 8 or "not this one" in log or "the mesh takes this stroke" in log:
    fails.append(f"8 strokes on the picture wanted, {laid} laid; see the log in {out}")


def same(a, b):
    paths = [os.path.join(out, f) for f in (a, b)]
    if not all(os.path.exists(p) and os.path.getsize(p) > 0 for p in paths):
        fails.append(f"{a} or {b} is missing or empty")
    elif open(paths[0], "rb").read() != open(paths[1], "rb").read():
        fails.append(f"{a} and {b} differ")


for level in (1, 2, 3):
    same(f"waited-end{level}.ply", f"held-end{level}.ply")
    same(f"swaited-end{level}.ply", f"sheld-end{level}.ply")
    same(f"swaited-saved{level}.ply", f"sheld-saved{level}.ply")
for f in fails:
    print("FAIL", f)
sys.exit(1 if fails else 0)
