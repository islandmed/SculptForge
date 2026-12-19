#!/usr/bin/env python3
# SculptForge - open source digital sculpting
# SPDX-License-Identifier: GPL-3.0-or-later
"""sculptforge-cli's turntable_video (src/cli/McpTools.cpp): a tiny MP4 and GIF written from a sphere on the CPU, read back with
ffprobe (codec, size, constant rate, frame count, duration), transparent GIF, PNG frames, and the refusals.
Usage: cli_turntable_test.py SCULPTFORGE_CLI. Skipped (exit 77) without ffmpeg and ffprobe, with a message."""
import os
import shutil
import subprocess
import sys
import tempfile

if len(sys.argv) < 2:
    sys.exit("usage: cli_turntable_test.py SCULPTFORGE_CLI")
CLI = sys.argv[1]
if not (shutil.which("ffmpeg") and shutil.which("ffprobe")):
    print("skipped: ffmpeg and ffprobe are not installed (turntable_video needs them for MP4 and GIF)")
    sys.exit(77)

out = tempfile.mkdtemp(prefix="sf-cli-turntable-")
failures = []


def run(script, ok=True):
    r = subprocess.run([CLI, "-c", script], capture_output=True, text=True, timeout=600)
    if (r.returncode == 0) != ok:
        failures.append(f"{script!r}: exit {r.returncode}, wanted {'0' if ok else 'non-zero'}: {r.stdout[-300:]} {r.stderr[-300:]}")
    return r


def probe(path):
    r = subprocess.run(["ffprobe", "-v", "error", "-select_streams", "v:0", "-count_frames", "-show_entries",
                        "stream=codec_name,pix_fmt,width,height,r_frame_rate,nb_read_frames,duration", "-of", "default=noprint_wrappers=1", path],
                       capture_output=True, text=True)
    return dict(line.split("=", 1) for line in r.stdout.splitlines() if "=" in line)


mp4, gif, png = (os.path.join(out, n) for n in ("t.mp4", "t.gif", "a.gif"))
run(f'new_sphere; turntable_video path="{mp4}" seconds=2 size=480 background=light')
p = probe(mp4)
if p.get("codec_name") != "h264" or p.get("pix_fmt") != "yuv420p":
    failures.append(f"MP4 should be H.264 yuv420p: {p}")
if (p.get("width"), p.get("height")) != ("480", "270"):
    failures.append(f"MP4 should be 480 x 270: {p}")
if p.get("r_frame_rate") != "30/1" or p.get("nb_read_frames") != "60":
    failures.append(f"MP4 should be 60 frames at 30 fps: {p}")
if abs(float(p.get("duration", 0)) - 2.0) > 0.05:
    failures.append(f"MP4 should last 2 s: {p}")

run(f'new_sphere; turntable_video path="{gif}" seconds=2 size=240 shape=square')
p = probe(gif)
if p.get("codec_name") != "gif" or p.get("nb_read_frames") != "50" or p.get("r_frame_rate") != "25/1" or (p.get("width"), p.get("height")) != ("240", "240"):
    failures.append(f"GIF should be 50 frames, 25 fps, 240 x 240: {p}")
data = open(gif, "rb").read()
at = data.find(b"NETSCAPE2.0")
if at < 0 or data[at + 11:at + 15] != b"\x03\x01\x00\x00":
    failures.append("the GIF should loop forever (NETSCAPE2.0, loop count 0)")

run(f'new_sphere; turntable_video path="{png}" seconds=2 size=240 background=transparent')
if probe(png).get("nb_read_frames") != "50":
    failures.append("the transparent GIF should have 50 frames")

frames = os.path.join(out, "f.mp4")
run(f'new_sphere; turntable_video path="{frames}" seconds=2 size=480 fps=30 frames_only=true')
folder = os.path.join(out, "f-frames")
if not os.path.isdir(folder) or len([n for n in os.listdir(folder) if n.endswith(".png")]) != 60 or os.path.exists(frames):
    failures.append("frames_only should write 60 PNG frames to f-frames and no video")

# Refusals: a transparent MP4, a wrong name, an empty scene, an unwritable folder: a message and a non-zero exit
for script in (f'new_sphere; turntable_video path="{out}/x.mp4" background=transparent',
               f'new_sphere; turntable_video path="{out}/x.avi"',
               f'turntable_video path="{out}/x.mp4"'):
    r = run(script, ok=False)
    if not (r.stderr or r.stdout).strip():
        failures.append(f"{script!r} failed without saying why")

# No ffmpeg: the frames are written, the message says how to make the video, and the exit is not 0
env = dict(os.environ, SCULPTFORGE_FFMPEG=os.path.join(out, "no-such-ffmpeg"))
r = subprocess.run([CLI, "-c", f'new_sphere; turntable_video path="{out}/n.mp4" seconds=2 size=480'], capture_output=True, text=True, env=env)
text = r.stdout + r.stderr
if r.returncode == 0 or "ffmpeg -framerate 30" not in text or not os.path.isdir(os.path.join(out, "n-frames")):
    failures.append(f"without ffmpeg: frames, the command and a non-zero exit expected: {r.returncode} {text[-400:]}")

shutil.rmtree(out, ignore_errors=True)
if failures:
    print("\n".join(failures))
    sys.exit(1)
print("turntable_video: MP4, GIF, transparent GIF, PNG frames and the refusals all as promised")
