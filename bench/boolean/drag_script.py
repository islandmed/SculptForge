#!/usr/bin/env python3
# SculptForge - open source digital sculpting
# SPDX-License-Identifier: GPL-3.0-or-later
"""The Boolean preview while you drag: writes a --ui-test script (stdout) that builds a sphere of SUBDIV subdivisions
(8: 1.3M triangles, 9: 5.2M) with N cutters half sunk into it (cube, sphere and capsule in turn, every fifth adds),
then drags the last cutter with the gizmo for SECONDS and strokes the base, printing the preview's run time, how many
runs followed each edit, whether the Parts were drawn as they are (raw) or the stroke was copied into the last result
(synced) at the end of the stroke, and the slowest frame (during the stroke, then through its release).

  python3 bench/boolean/drag_script.py 8 10 [SECONDS] [plain] > /tmp/drag.sfui
  SDL_VIDEO_DRIVER=offscreen build/sculptforge --ui-test /tmp/drag.sfui
"""
import math
import sys

subdiv = int(sys.argv[1]) if len(sys.argv) > 1 else 8
n = int(sys.argv[2]) if len(sys.argv) > 2 else 10
seconds = float(sys.argv[3]) if len(sys.argv) > 3 else 3.0
plain = len(sys.argv) > 4 and sys.argv[4] == "plain"  # (a build from before the boolean_preview_* values: frames only)
out = [f"run new_sphere subdivisions={min(subdiv, 8)}"] + ["run subdivide"] * max(0, subdiv - 8)  # (new_sphere stops at 8)
out += ["run part_boolean index=0 mode=add"]
shapes = ["cube", "icosphere", "capsule"]
for k in range(n):
    y = 1.0 - 2.0 * (k + 0.5) / n
    r = math.sqrt(max(0.0, 1.0 - y * y))
    a = 2.39996323 * k
    x, z = r * math.cos(a), r * math.sin(a)
    out += [f"run part_append type={shapes[k % 3]} size={min(0.35, 1.6 / math.sqrt(n)) / 2:.3f} low_poly=true",
            "run center_on_origin",
            f"run transform translate={x:.4f},{y:.4f},{z:.4f}",
            f"run part_boolean mode={'add' if k % 5 == 4 else 'subtract'}"]
out += ["wait_value boolean_preview > 0 300", "wait 1",
        "print boolean_preview_ms", "print boolean_preview_runs", "print longest_frame_ms",
        "key w", f"gizmo_drag move_x 120 0 {seconds}", "print longest_frame_ms", "print boolean_preview_runs",
        "wait_real 4", "print boolean_preview_ms",
        "run part_select index=0", "key q", "print longest_frame_ms", "print boolean_preview_runs",
        f"stroke 0.4 0.5 0.6 0.5 {seconds} hold", "print boolean_preview_raw", "print boolean_preview_synced",
        "print longest_frame_ms", "release", "wait_real 4", "print longest_frame_ms", "print boolean_preview_runs",
        "print boolean_preview_ms"]
if plain:
    out = [l for l in out if not l.startswith("print boolean_preview_")]
print("\n".join(out))
