---
changed: **Move with Front faces only**: pulled a long way (more than about a brush radius) while Front faces only is holding part of the surface still, Move now says so in the status line, not only at the press: the held band stretches into a lip and the hint tells how to pull the surface fully (turn the option off). Reported by a member.
testers:
  - Sphere, Move, **Front faces only** on, press near the silhouette and drag far out: after about one brush radius the status line says Front faces only is holding part of the surface still. With the option off the pull makes a clean spike and says nothing.
---
No test beyond tests/test_move_front_faces.cpp (grabFrontHeld).
