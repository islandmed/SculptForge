---
security: **PLY import**: a damaged Gaussian splat file missing one of its scale or rotation columns is now read safely, as a point cloud (found by the new nightly file-reader fuzz).
---
src/io/PlyIO.cpp: a file with scale_0, rot_0 and opacity counted as splats and read row[-1] for a missing scale_1/2 or rot_1/2/3. Splats now need all eight columns. Audit of loadPly: every other column read (x/y/z, f_dc, f_rest, rgb) is checked >= 0 first.
