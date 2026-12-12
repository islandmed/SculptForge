---
whats_new: **Phone first start**: the one-time "Tap to show the tools" hint no longer covers the view's name under the corner axes.
tour: none (a layout fix)
fixed: **First-start hint on phones**: the one-time "Tap to show the tools" bubble slides clear of the corner axes and the view's name ("Front view") instead of covering them.
testers:
  - Fresh phone install (landscape and upright): the "Tap to show the tools" bubble beside the left line does not cover "Front view" or the axes.
---
Reviewers: drawEdges clears both one-time bubbles (the first, and the first-stroke one) of the corner gizmo's rect (edgeMetrics().avoid[0]); the arrow stays on the line's side. No geometry change; the edge lines are untouched.
no test: the bubble placement is ImGui drawing with no layout function to unit-test; checked by phone shots (2400x1080 and 1080x2400 at 300 %) and artist-qa.
