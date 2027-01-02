#!/usr/bin/env python3
"""A script still running at the frame limit (src/app/App.cpp, frameLimit) is a FAIL that names the line it had reached, in
a UI test and in a recording. Until 2027-01 the loop just ended and the run said PASS: ui_monkey_many had tried 73 of its
200 seeds. SF_UI_MAX_FRAMES lowers the limit here, so no case takes 54,000 frames.

Usage: ui_frame_limit_test.py APP DATA_DIR OUT_DIR
"""
import concurrent.futures
import os
import re
import shutil
import subprocess
import sys

app, data, out = sys.argv[1:4]
os.makedirs(out, exist_ok=True)
script, known = os.path.join(data, "ui_frame_limit.sfui"), os.path.join(data, "ui_frame_limit_known.sfui")
clip = os.path.join(out, "demo.mp4")


def run(name, args, frames):
    env = dict(os.environ)
    if sys.platform.startswith("linux"):
        env.setdefault("SDL_VIDEO_DRIVER", "offscreen")
    env.pop("SF_UI_MAX_FRAMES", None)
    if frames:
        env["SF_UI_MAX_FRAMES"] = str(frames)
    # 10 frames a second of the script's own time: its two waits are 20 and 30 frames
    r = subprocess.run([app] + args + ["--fps", "10", "--size", "640x400", "--ui-out", os.path.join(out, name)], env=env,
                       stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=240)
    return name, r.returncode, r.stdout.decode("utf-8", "replace")


cases = [("whole", ["--ui-test", script], 0), ("cut", ["--ui-test", script], 35), ("known", ["--ui-test", known], 35)]
if shutil.which("ffmpeg"):
    cases.append(("recording", ["--demo", "sculpt", "--record", clip], 12))
with concurrent.futures.ThreadPoolExecutor(2) as pool:
    got = {n: (rc, text) for n, rc, text in pool.map(lambda c: run(*c), cases)}

bad = []


def check(name, ok, what):
    print("%s %s: %s" % ("ok  " if ok else "FAIL", name, what))
    if not ok:
        bad.append(name)
        print(got[name][1][-3000:])


rc, text = got["whole"]
check("whole", rc == 0 and re.search(r"^PASS .*frames\)", text, re.M), "the whole script passes (exit %d)" % rc)
for name, line in (("cut", 4), ("known", 4)):
    rc, text = got[name]
    check(name, rc == 1 and re.search(r'^FAIL ui_frame_limit\w*(\.sfui)?:%d: not finished after 35 frames.*at "wait 3"' % line, text, re.M)
          and not re.search(r"^(PASS|XFAIL|XPASS) ", text, re.M), "stopped at 35 frames: red, and it names line %d (exit %d)" % (line, rc))
if "recording" in got:
    rc, text = got["recording"]
    check("recording", rc == 1 and re.search(r"^FAIL .*not finished after 12 frames", text, re.M), "a cut recording is red (exit %d)" % rc)
else:
    print("recording: not run, no ffmpeg here")
sys.exit(1 if bad else 0)
