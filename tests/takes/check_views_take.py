#!/usr/bin/env python3
# ui_picture_stroke_views: plays the two views takes in the app's own loop (the only one that paints on the picture).
#   check_views_take.py APP TAKES_DIR OUT_DIR
import glob, json, os, shutil, subprocess, sys

app, takes, root = sys.argv[1], sys.argv[2], sys.argv[3]
shutil.rmtree(root, ignore_errors=True)
fails = []


def play(take, tags, prefs):
    out = os.path.join(root, take)
    user = os.path.join(out, "user")
    os.makedirs(user)
    if prefs:
        with open(os.path.join(user, "ui.json"), "w") as f:
            json.dump(prefs, f)
    env = dict(os.environ, SF_NO_UPDATE_CHECK="1", SF_ISOLATE="1", SF_USER_DATA_DIR=user, SF_SCREEN_FIRST="1", SF_TAKE_TESTS="1",
               SF_SCREEN_FIRST_VERTICES="1000", SF_PICTURE_SOFTWARE="1")
    run = subprocess.run([app, "--benchmark-script", os.path.join(takes, take + ".sfui"), "--size", "1280x720", "--benchmark-out",
                          os.path.join(out, "take.csv"), "--benchmark-no-video", "--log-dir", out], cwd=out, env=env,
                         capture_output=True, text=True, timeout=250)
    text = run.stdout + run.stderr
    fails.extend(line for line in text.splitlines() if line.startswith("FAIL"))
    if run.returncode != 0:
        fails.append(f"{take}: exit code {run.returncode}:\n{text[-3000:]}")
    log = "".join(open(f, errors="replace").read() for f in glob.glob(os.path.join(out, "*.log")))
    laid = sum(1 for line in log.splitlines() if "picture stroke:" in line and " dabs (" in line)
    if laid != len(tags) or "not this one" in log or "the mesh takes this stroke" in log:
        fails.append(f"{take}: {len(tags)} strokes on the picture wanted, {laid} laid; see the log in {out}")

    def read(name):
        path = os.path.join(out, name + ".ply")
        return open(path, "rb").read() if os.path.exists(path) else b""

    for tag in tags:
        before, after, undone = read(tag + "-before"), read(tag + "-after"), read(tag + "-undone")
        if not before or not after or not undone:
            fails.append(f"{tag}: an export is missing")
        elif after == before:
            fails.append(f"{tag}: the stroke moved nothing")
        elif undone != before:
            fails.append(f"{tag}: undo is not exact")
    return read


full = play("views_stroke", ["lit", "unlit", "split"], None)
if full("lit-after") != full("unlit-after"):
    fails.append("the unlit stroke left another mesh than the lit one")
play("views_stroke_half", ["half", "halfsplit"], {"viewResolution": 50})
for f in fails:
    print("FAIL", f)
sys.exit(1 if fails else 0)
