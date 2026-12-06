---
fixed: **Polygon mode**: undoing an Extrude could crash the app (the Polygon tray read the selection of the mesh
  before the undo).
testers:
  - Any OS: Tool > Polygon, Polygon mode on a quad cage; select a side's border edges (Edges), Extrude, then
    Ctrl+Z twice and click Faces / Points in the tray. No crash; the selection is empty after the undo.
---
PolySelection::triangles / vertices / edgeList used `topo` without checking it still had the mesh's shape; between an
undo that grew the mesh and the overlay's next sync, the Extrude button's enabled check read cornerEdge past its end
(ASan: heap-buffer-overflow in PolySelection::triangles from registerPolygonUiActions). Windows CI crashed on it at 1440.
