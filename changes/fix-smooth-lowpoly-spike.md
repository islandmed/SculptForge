---
fixed: **Smooth on a spike**: with Smooth keeps volume on (or Alt held), a sharp spike on a low-poly mesh barely moved under the brush; it now rounds off as fast as the plain smooth does, while the rest of the form keeps its volume. Plain Smooth and dense meshes are unchanged. Reported by chet9999 on Discord.
---
Keep-volume Smooth (the lambda | mu pair, src/core/Sculpt.cpp) passes most of a spike (a whole stroke left 60% of one three edges tall); a vertex standing out of its neighbours' mean by a third of an edge or more now takes the plain step, fully from 0.9 edge. Tests: tests/test_smooth_lowpoly.cpp (fail on main: keep-volume left 0.6 of the spike).
