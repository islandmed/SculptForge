---
fixed: Quick strokes begun at an edge no longer land on the far side of a coarser form behind it, such as an eye or a tooth in a finely divided head.
---
- ScreenSculptNow.cpp: the reach round the pen's line goes by each depth and by how far a surface's own points lie apart, so a fine surface in front says nothing of a coarse one behind.
- ScreenSculptSparse.h: the points of a heavy mesh's coarse surfaces, looked for a part each frame after the triangles have changed (App::screenFirstSparse), not with the pen down; kept as long as the triangles are the same.
- ScreenSculptMirror.cpp: a place found at an edge stays where fewer than 50 points lie under the brush; only the plane comes from the grid.
