---
fixed: On a very dense model, undo and redo of a stroke that moved a large part of it are about a fifth to a quarter quicker: the shading of the hollows was worked out several times over.
---
The upload after an undo called Mesh::curvatureAt once per copy of a vertex on the card. Mesh::updateNormalsForUpload keeps the terms the undo's normals pass can make from the same triangles; Renderer::uploadVertices takes them for the dirty vertices. Any later mark drops them (then as before). From 16'384 moved points; one float per vertex until the upload.
Test: undo_hands_the_upload_its_cavity_terms (test_ghost.cpp).
Longest frame, 240 px stroke, 28.0M triangles, PC, three runs each, before | after, measured on the 0.16.25 base with the same method: undo 872 | 681 ms at 12 threads, 1437 | 1051 at 4.
