---
fixed: **Boolean**: where faces of the two Parts lie in one plane, a piece of the result could be missing. It is whole now.
---
Found by the sanitizer run (MeshBoolean.cpp, snapPoints): an edge lying in the other Part's plane has no crossing point, only a mark for "none".
Two such marks were no distance apart, so unrelated crossings were merged. 12,000 Booleans of boxes on a grid: 24 results differ, one was visibly
wrong (Intersect with 0.573 of its 0.75 volume), none after. Cut's wall grid clamps before its conversion. Four test helpers (five functions) fail
aloud when a mesh lost vertices. The code is a1782abe94 (12-24, fix/boolean-marked-crossings), the loud helpers and the second test are new.
