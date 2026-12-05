---
fixed: **Move with Front faces only** now says why a grab won't follow the pen: where the surface under the cursor is held still because the surface round it faces away from you (the wall of a slit, an edge turned side-on), a note on the viewport and the status line tells you the first time, once per brush a session, and that turning **Front faces only** off pulls it fully (Reported by _wacom on Discord).
---
Tests: tests/test_move_frontfaces.cpp (the weights are the facing's own on a clean sphere; the hint's measure on a grab at the front, on the silhouette and with the option off) and tests/ui/move_front_faces_hint.sfui. Weights unchanged:
the existing Front faces tests (what faces away stays exactly put) are green as they were.
