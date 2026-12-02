---
whats_new: **Selection Sets after a remesh**: Decimate, Remesh, Dynamic strokes and removed levels now clear the Selection Sets they leave behind (with a note, and Undo brings them back), so projects no longer keep, or save, sets sized for an old mesh.
fixed: **Selection Sets kept for an old mesh** inflated projects: sets (and the Morph target) stored before Decimate, Remesh, Quad Remesh, a Dynamic stroke or Remove Below/Above stayed in the file, so a 3,350-triangle sculpt saved at 24 MB, and Save Visible Parts As wrote them too. Those operations now clear the sets that no longer fit the mesh (status line note, one undo step), saving skips any set that doesn't fit, and loading an older project drops them with a note. Thanks _wacom on Discord.
testers:
  - Store a Selection Set (Tool > Selection Sets, all channels) on a dense mesh, then Decimate to a few thousand triangles; the status line says the sets were cleared, Undo brings them back, and the saved .sfproj is small.
  - Open an older project that has a set from before a Decimate; it loads without the set and says so.
---
Reported by a member (artist-qa finding): a 996k-vertex set stayed in a 3,350-triangle project.
