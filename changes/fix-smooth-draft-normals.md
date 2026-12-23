---
fixed: **Smooth** with Predictive Strokes and Draft Strokes on no longer draws a groove's walls into long strips (worst with a negative Falloff) (reported by chet9999).
tour: none (a fix, no slide changes)
testers:
  - Any OS: Preferences > Performance: Predictive Strokes and Draft Strokes on, a dense remeshed model with tight grooves, Smooth at 100 with Falloff -100, scrub over them in one long stroke: the grooves soften, the grid stays even.
---
Smooth and Smooth Peaks move vertices along their normals, so they never run as a draft (stale normals feed themselves).
