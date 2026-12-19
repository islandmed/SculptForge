---
whats_new: **Face Group > By normals** now follows the surface instead of cutting it into patches. A smooth, curved body stays one group however far it bends; only a crease sharper than the angle starts a new group. A body with a flat top gives two groups: the flat top and the rest.
fixed: Face Group > By normals (`facegroup_auto_by_normals`) compared each face with the first face of its group, so a smooth sphere or cylinder broke into vertical stripes and stair-stepped patches wherever it had turned the angle away from that face. It now joins two neighbouring faces whenever the fold between them is within the angle (region growing across edges), so smooth curvature never splits and only creases sharper than the angle do; a cube at 45 degrees is still 6 groups. Reported by a member on Discord, thanks tysoares on Discord.
tour: none (a fix to an existing button, no slide changes)
member_request: true
testers:
  - Any OS: New sphere, Face Groups > By normals at Angle 45: the whole sphere is one group (no stripes or patches), at 5 or 90 as well.
  - Any OS: a cylinder-on-sphere body with a flat top, By normals at 45: exactly two groups, the flat top and the whole smooth body. A cube gives 6 groups.
  - Any OS: sculpt noise onto a sphere (Noise brush), By normals at 45: it stays a handful of groups at most, not dozens of patches.
---
Cause: groupsByNormals passed the region's seed triangle to the flood fill and compared every candidate with the seed's normal (absolute direction), so a region could never turn more than the angle from where it started. Now the test is per edge, between the two neighbouring triangles. Regions are the connected components of the "soft edge" graph, so the result does not depend on seed order (deterministic). Hidden triangles still keep their groups, separate pieces get their own group, and a sliver with no normal still joins its neighbours. No "smooth across" tolerance option: per-edge comparison has no accumulated drift to correct, and noise a few degrees across one edge stays within any usable angle.
