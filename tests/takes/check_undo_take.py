#!/usr/bin/env python3
# ui_picture_stroke_undo: plays undo_frames.sfui in the app's own loop as it is, then broken in two ways, which must turn it red.
#   check_undo_take.py APP TAKES_DIR OUT_DIR
import glob, os, re, shutil, subprocess, sys

app, takes, root = sys.argv[1], sys.argv[2], sys.argv[3]
shutil.rmtree(root, ignore_errors=True)
ROUNDS = ["three", "two", "one", "turned", "then_turned"]
LINE = re.compile(r"undo frames (\d+): (\d+) drawn, (\d+) compared with the last, (\d+) of them while strokes waited: (\d+) pixels over 8 at the worst, (\d+) the most; "
                  r"the frame before the undo (\d+) pixels")
fails = []


# How long a lifted stroke is held before it may land. Three strokes are drawn, the view turned and one taken back while the first still waits: about 2 s here, 3.4 s on a
# computer that drew at 20 frames a second. Held 2.5 s, the first landed before the others were ready in 2 of 12 plays, and the test was red with nothing wrong.
HOLD_MS = 6000


# What the app said of the strokes up to the end of a round: where a red one's pixels come from. (A stroke begun on another's picture is done again once that one is on the
# mesh: how far from what was shown it then lies is in there.)
SAID = re.compile(r"picture read in|taken back before|on its picture, |at an edge for|dabs' places|on \d+ points in|a frame with|undo frames \d+:|WRONG")


def said(log, round_):
    lines = log.splitlines()
    ends = [i for i, line in enumerate(lines) if LINE.search(line)]
    begin = ends[round_ - 1] + 1 if round_ else 0
    return [line for line in lines[begin:ends[round_] + 1] if SAID.search(line)] if round_ < len(ends) else []


def play(name, broken, more=None):
    out = os.path.join(root, name)
    user = os.path.join(out, "user")
    os.makedirs(user)
    env = dict(os.environ, SF_NO_UPDATE_CHECK="1", SF_ISOLATE="1", SF_USER_DATA_DIR=user, SF_SCREEN_FIRST="1", SF_TAKE_TESTS="1", SF_SCREEN_FIRST_VERTICES="1000",
               SF_PICTURE_SOFTWARE="1", SF_PICTURE_LAY_DELAY_MS=str(HOLD_MS), SF_UNDO_FRAMES="1", SF_UNDO_BROKEN=str(broken), SF_STROKE_LOG="1", **(more or {}))
    if not broken: # a red round leaves what was shown at the worst and the last frame beside the log
        env["SF_UNDO_SHOTS"] = os.path.join(out, "round")
    run = subprocess.run([app, "--benchmark-script", os.path.join(takes, "undo_frames.sfui"), "--size", "1280x720", "--benchmark-out", os.path.join(out, "take.csv"),
                          "--benchmark-no-video", "--log-dir", out], cwd=out, env=env, capture_output=True, text=True, timeout=300)
    text = run.stdout + run.stderr
    if run.returncode != 0:
        fails.append(f"{name}: exit code {run.returncode}:\n{text[-3000:]}")
    log = "".join(open(f, errors="replace").read() for f in glob.glob(os.path.join(out, "*.log"))) or text
    found = {int(m[1]): [int(x) for x in m.groups()[1:]] for m in LINE.finditer(log)}
    if sorted(found) != list(range(1, len(ROUNDS) + 1)):
        fails.append(f"{name}: undo took back a waiting stroke {len(found)} times, {len(ROUNDS)} wanted; see the log in {out}")
        return {}
    for i, n in enumerate(ROUNDS):
        print(f"{name} {n}: drawn, compared, of them waiting, worst pixels, most, before the undo: {found[i + 1]}")
        if found[i + 1][3] > 0 and not broken:
            print("\n".join("    " + line for line in said(log, i)))
    return {n: found[i + 1] for i, n in enumerate(ROUNDS)}


for n, (drawn, compared, waiting, worst, most, before) in play("whole", 0).items():
    if worst > 0:
        fails.append(f"{n}: a frame after the undo has {worst} pixels off")
    if compared < 4 or (n != "one" and waiting < 4):
        fails.append(f"{n}: only {compared} frames compared, {waiting} while strokes waited")
    if n != "then_turned" and before < 200:
        fails.append(f"{n}: the stroke taken back wasn't to be seen before ({before} pixels)")
if fails: # for whoever looks: the same with no stroke done again on the mesh. Clean there: what was shown and what has landed differ, not what Undo left.
    red = list(fails)
    play("kept-as-drawn", 0, {"SF_PICTURE_AGAIN": "0"})
    fails[:] = red
for name, broken, where in (("picture-stays", 1, ["three", "two"]), ("waiting-not-drawn", 2, ["three", "two", "turned", "then_turned"])):
    got = play(name, broken)
    fails.extend(f"{name} {n}: not seen by the test ({got[n][3]} pixels)" for n in where if got and got[n][3] < 200)
for f in fails:
    print("FAIL", f)
sys.exit(1 if fails else 0)
