---
whats_new: **Find Problems > Holes > Fix** also handles holes beside extra triangles standing on an edge (scans and generated models): it loosens those triangles first, so many more holes close.
fixed: **Holes > Fix on scanned or layered models**: holes whose rim ran along a non-manifold edge (extra triangles standing on an edge, a doubled skin) were left open with "Fix non-manifold edges first". The Holes Fix now loosens those triangles itself (nothing is deleted), turns each piece to one winding, then caps every clean rim, and puts a fin no cap can close back on its edge (no crack along the surface); on a 1.8M-triangle scan 16,005 holes close instead of 2,444. The status also counts the holes left open consistently and says when a rim is pinched or tangled, and that a Voxel Remesh builds one closed surface from loose sheets. Reported by Fenix.
testers:
  - Any OS: open a scan or generated model that Find Problems shows non-manifold edges and hundreds of holes on; Holes > Fix: far fewer holes stay, the status says what stays open and why; ctrl+Z restores it.
  - Any OS: a clean mesh with a few holes: Holes > Fix closes them as before.
---
OBJ import itself is unchanged: files with only v/f lines, or with vt/vn indices, keep the file's own points (welded by the v index; tests/test_obj_import_structure.cpp). The reported files are genuinely open and non-manifold, with about half the triangles wound against their neighbours before the import turns them.
