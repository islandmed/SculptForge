---
whats_new: **Wrap Rings** (**Tool > Remesh > Guides**): the Quad Remesh Guides brush puts rings all the way round an arm, a leg or a finger. Click for one ring, drag to tilt it either way, Shift+drag along the limb for an evenly spaced row.
whats_new: **Guides you can edit**: Ctrl+drag a Quad Remesh guide to pull it over the model with an adjustable **Falloff**, join lines end to end, and put them exactly on hard edges with **Snap to Edges** and **Push to Edges**.
tour: none (the remesh slide names the guides; what it says still holds)
added: **Wrap Rings** (Tool > Remesh > Guides): rings of guide curves that go all the way round a limb, where the camera can't see too. A click makes one square to the limb, a drag across it tilts the ring along the stroke, a drag up or down it tips the ring towards you or away, Shift+drag makes a row of **Rings**; the rings show while you hover and drag. Script command `qremesh_guide_ring`.
added: Guides (Quad Remesh and Fold): Ctrl+drag pulls a curve over the surface, its mirror copy too, whichever mask shape is picked; **Falloff** (or the wheel) sets how much of it follows, and Shift+drag relaxes it. Alt+drag erases part of a curve (Alt+click still deletes all of it; command `qremesh_guide_erase`). A curve that starts or ends at the end of another joins it. A curve becomes a loop the same way, when it ends on its own start (before, whenever it ended within a tenth of its length). Ctrl+Z / Ctrl+Y for changes to guides while their brush is picked. Commands `qremesh_guide_drag`, `qremesh_guides_join`.
added: **Snap to Edges** and **Push to Edges** (Tool > Remesh > Guides): guides settle on the hard edges and creases within **Reach** that turn by at least **Angle**. Command `qremesh_guides_to_edges`.
fixed: Guides on small parts of a big model (an eye, a fingernail, beside the nose of a whole figure): short curves were refused, loops stayed open and mirror copies went missing, because guides were as coarse as 0.5% of the whole model. They are now as fine as drawn.
fixed: With a guides brush picked, Alt+click beside a curve no longer carves the model.
testers:
  - Tool > Remesh > Guides > Wrap Rings on a body: Shift+drag down an arm, then Quad Remesh; an edge loop sits on each ring.
  - Quad Remesh Guides: Ctrl+drag a ring at the neck down to the chest at Falloff 35, then at 100; Ctrl+Z puts it back.
---
Tried by hand on a full figure and a suit of armor, with a pen tablet on Windows.
