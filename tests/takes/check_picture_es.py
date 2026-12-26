#!/usr/bin/env python3
"""Strokes on the picture with OpenGL ES's way of reading the depths (render/ScreenStroke.cpp), run on desktop OpenGL.

check_picture_es.py APP TAKE OUTDIR: plays the take in the app's own loop and reads its log. Good: every one of the four strokes
was worked out on the picture and reached the mesh, the depths equal the ones read straight, and the fingers started no stroke.
"""
import os
import pathlib
import re
import shutil
import subprocess
import sys

STROKES = 4


def main() -> int:
    app, take, out = sys.argv[1], sys.argv[2], pathlib.Path(sys.argv[3])
    shutil.rmtree(out, ignore_errors=True)
    (out / "home").mkdir(parents=True)
    env = dict(os.environ, SF_USER_DATA_DIR=str(out / "home"), SF_ISOLATE="1", SF_NO_UPDATE_CHECK="1", SF_SCREEN_FIRST="1",
               SF_SCREEN_FIRST_VERTICES="1000", SF_PICTURE_ES="1", SF_PICTURE_CHECK="1", SF_PICTURE_MOBILE="1", SF_STROKE_LOG="1")
    r = subprocess.run([app, "--benchmark-script", take, "--benchmark-out", str(out / "take.csv"), "--benchmark-no-video", "--size", "1280x800"],
                       env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors="replace", timeout=220)
    (out / "app.log").write_text(r.stdout, encoding="utf-8")
    bad = [] if r.returncode == 0 else [f"exit {r.returncode}"]
    laid = re.findall(r"picture stroke: (\d+) dabs .* on (\d+) points", r.stdout)
    checks = re.findall(r"picture stroke: check: \d+ depths, (\d+) of the surface, (\d+) differ \(largest ([^)]*)\)", r.stdout)
    if len(laid) != STROKES:
        bad.append(f"{len(laid)} strokes on the picture, {STROKES} drawn")
    if any(int(points) == 0 for _, points in laid):
        bad.append("a stroke moved nothing")
    if not checks:
        bad.append("no depths were read the ES way")
    # (the last bit of a 24 bit depth may be rounded another way by the two reads: 6e-8)
    for solid, off, largest in checks:
        if int(solid) == 0 or float(largest) > 1.2e-7:
            bad.append(f"depths: {solid} of the surface, {off} differ, largest {largest}")
    print(f"strokes {laid}, checks {checks}")
    for line in re.findall(r".*picture stroke: (?:not|no picture).*", r.stdout):
        print(line)
        bad.append(line)
    print("BAD: " + "; ".join(bad) if bad else "good")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
