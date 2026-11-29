---
whats_new: **Wireframe** (Shift+F): layered Parts (a garment, a Shell, a Duplicate just off the body) no longer flicker into each other while the wireframe is on.
fixed: **Wireframe** with near-coplanar Parts (a garment, a Shell, Drape or a Duplicate 0.5-2% off the body): the Parts fought at rest while the wireframe was on. The wire lines now come toward the eye by a slope-aware bias (half a pixel of the surface's depth slope, from the vertex normal and the view) instead of every Part's fill stepping back, so the lines still win over their own surface and the Parts keep their order; silhouettes of thin forms look as before.
testers:
  - Any OS: Duplicate a Part, scale the copy to 99.5% and paint it dark, press Shift+F and orbit; the copy never shows through the body, and wire lines at the silhouettes of a thin rod and a head show no lines from the back.
---
Wire lines: kWireVS biases clip depth from the packed normal (front faces full, back faces a quarter, zero at the silhouette). Fills no longer use glPolygonOffset.
