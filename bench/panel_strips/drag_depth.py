#!/usr/bin/env python3
# SculptForge - open source digital sculpting
# SPDX-License-Identifier: GPL-3.0-or-later
"""Make panel's live preview while you drag Depth: writes a --ui-test script (stdout) that builds a sphere of SUBDIV
subdivisions (8: 1.3M triangles), makes a face group of the ANGLE degrees round the top, then drags Depth for SECONDS and
prints the slowest frame at the start of the drag (the region cut out, the first panel built on a worker and uploaded, the Part's
faces under it hidden), the setup and panel times, and the slowest frame of Make panel itself.

  python3 bench/panel_strips/drag_depth.py 8 40 [SECONDS] > ~/Work/.sf/state/<me>/drag.sfui
  SDL_VIDEO_DRIVER=offscreen build/sculptforge --ui-test ~/Work/.sf/state/<me>/drag.sfui
(tests/tools/panel_strips_bench.cpp times the core alone: sf_panel_strips_bench --tris 1000000 --cap 20000.)
"""
import sys

subdiv = int(sys.argv[1]) if len(sys.argv) > 1 else 8
angle = float(sys.argv[2]) if len(sys.argv) > 2 else 40.0
seconds = float(sys.argv[3]) if len(sys.argv) > 3 else 3.0
out = [f"run new_sphere subdivisions={min(subdiv, 8)}"] + ["run subdivide"] * max(0, subdiv - 8)
out += [f"run mask_by_facing x=0 y=1 z=0 angle={angle}", "run facegroup_from_mask", "run mask_clear",
        "camera 0 35", "wait 1", "print longest_frame_ms",
        # the drag starts: the region is cut out, the first panel builds on a worker, then lands and the Part's faces under it go
        'drag_item "Extract/##panel_depth" 2 0 0.3 keep',
        "print longest_frame_ms", "wait_value panel_updates > 0 60",
        "print longest_frame_ms", "print panel_setup_ms", "print panel_ms", "print panel_preview", "print hidden",
        'wait 0.5', "print longest_frame_ms", "release", "print hidden", "wait 1", "print longest_frame_ms",
        'click "Extract/Make panel"', "wait 1", "print longest_frame_ms", "print triangles", "print open_edges"]
print("\n".join(out))
