---
tour: none (a fix, no slide)
fixed: With Backface culling on, the pen no longer passes over a face that lies just behind one turned away from you.
testers: Tool > Viewport Look > Backface culling on, a scan with holes or an open surface: draw through the opening onto the far side and along the outline. The dabs land on what you see.
---
- App::frontRaycast cast again from just past each face turned away, and passed over any face within that step. BVH::raycast and surfaceRaycast now take `frontOnly` and pass over
  such faces inside the one search, on a micro level by the micro faces themselves. Off (the default) nothing changes. Scripts and tests that call app/DabPick.h give `cast` the flag.
- perf/road-b-wiring: Sculptor::PickCast (core/Sculpt.h) is a `cast` as well. Whichever of the two lands second gives it the flag, or groups with the exact place keep the old step.
