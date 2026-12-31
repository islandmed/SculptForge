---
fixed: **Boolean**: where faces of the two Parts lie in one plane, a piece of the result could be missing. It is whole now. A shape that only stands on
  another Part's flat face no longer leaves a paper-thin skin after Intersect.
---
Found by the sanitizer run (MeshBoolean.cpp, snapPoints): an edge lying in the other Part's plane has no crossing point, only a mark for "none".
Two such marks were no distance apart, so unrelated crossings were merged. 12,000 Booleans of boxes on a grid: 24 results differ, one was visibly
wrong (Intersect with 0.573 of its 0.75 volume), none after. Cut's wall grid clamps before its conversion. Four test helpers (five functions) fail
aloud when a mesh lost vertices. The code is a1782abe94 (12-24, fix/boolean-marked-crossings), the loud helpers and the second test are new.
The hair-wide nudge that decides faces lying on each other went along the mean of a vertex's faces, which at a cone's rim points into the face the
base stands on. It now goes forward for every face around the vertex (forwardForAll). 4,920 touching pairs (cones on a cube,
either one first, base on base, both turned) in three operations: 32 wrong Unions, 32 Subtracts and 460 Intersects before, none after; the first cure alone had made the wrong Intersects common (found by the Rocky 9 build).
Limit: a vertex with faces back to back has no way that is forward for all of them, and keeps the mean as before.
