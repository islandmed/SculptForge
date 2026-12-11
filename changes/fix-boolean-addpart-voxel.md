---
fixed: **Boolean**: a piece you insert into a Part (Append > Insert on the model, or a Part joined to another) where a cutter meets it no longer turns the whole result into a blocky voxel surface. The piece and the Part it overlaps are united exactly first, so the preview and Make Boolean Mesh stay exact and keep the Part's own resolution, with the preview on or off and the cutter shown or hidden. Only a Part that is open, or one single shell that folds through itself, still falls back to voxels, as before.
testers:
  - Any OS: Parts > Append > Primitive, make the sphere a Subtract (Boolean mark in the Parts list) over a base that is Add. Then Insert on the model with a sphere right over the rim of the cutter: the base stays smooth (no blocky facets), the insert is part of the cut. Make Boolean Mesh says "(exact)".
  - The same with Boolean Preview off, and with the cutter hidden (it takes no part, the base is as it was). Insert into the cutter itself: the cutter still cuts cleanly.
---
Cause: insert_primitive / insert_mesh merge the piece into the active Part as a second closed shell that crosses the Part's surface, so that Part
"runs through itself" where a cutter meets it (booleanExact: selfCross); combineOperands then ran booleanVoxel on the whole result (128 cells
in the preview, 256 in Make Boolean Mesh), which remeshes the base everywhere. Fix (PartBoolean.cpp): when a step fails with "runs through
itself", joinOverlappingShells splits the base-so-far and the cutter into shells (splitIntoParts), unites the ones whose boxes meet exactly (each shell
closed and outward), and runs the step again; voxels only if that fails too. Tests: boolean_invariant_insert_into_base_at_a_cutter_stays_exact,
boolean_invariant_insert_into_cutter_stays_exact, boolean_invariant_insert_at_a_cutter_make_mesh_and_hidden_cutter, ui boolean_insert_at_cutter (+ boolean_voxel_outside
now uses an open sheet to keep reaching the voxel path). Still voxel (unchanged): an open Part, a single shell that folds through itself.
