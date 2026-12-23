---
whats_new: **Primitives as brushes**: the Insert shapes can go on the bottom shelf, take a key and be found in Search. The **Insert** bar picks **This Part** or **New Part** and where the Gizmo's pivot lands (**Base**, **Clicked point**, **Centre**). Drag a Library model onto the model with <kbd>Shift</kbd>, or press **Place on model**, and it stands where you put it, mirrored with Symmetry.
highlight: Primitives as brushes
member_request: true
tour: none (the Insert bar labels its own choices)
added: **Primitives as brushes** (thanks _wacom on Discord): each Insert shape is a brush of its own (bottom shelf, keys,
  Search). An **Insert** bar shows while one is chosen: make a New Part (the default) or add to This Part (on whichever Part you press on,
  mirrored pair included, one undo step), the pivot choice, the mask choice and Done.
added: **Library models where you want them** (thanks _wacom on Discord): Shift+drag a model or primitive onto the model and
  it stands on that spot, along the surface, mirrored with Symmetry; Shift+double-click or **Place on model** makes it an
  Insert brush. The `part_append` command takes a surface point (`x`, `y`, `z`, `nx`, `ny`, `nz`, `symmetry`), and
  `insert_primitive` / `insert_mesh` take `new_part=true`.
added: **Insert: Conform, Sink depth and Variations**: the Insert bar bends a piece to hug the surface (**Conform**), sets how
  deep it sits (**Sink depth**), and lets a set place the next or a random item with a little random size and turn.
changed: **Insert pivot**: after an insert the Gizmo's pivot now lands at the foot of the new piece by default (the Insert
  bar's **Pivot** has Base, Clicked point and Centre); it replaces the **Pivot on the inserted piece** checkbox.
changed: Shift+double-click a model in the Library now makes it an Insert brush; **Append as Part** in its right-click menu
  still adds it beside the model.
queue: 1579653902649925742
testers:
  - Any OS: B, Insert Sphere, New Part, drag on a head for an ear (both sides with Symmetry X), press on the head again for a
    nose: each new Part lands where pressed, one Ctrl+Z takes one press back.
  - Insert bar: Conform 1 and a wide Cube on the side of a sphere bends round it; Sink 0 rests on top; Eyes set with Next in set.
  - Library: Shift+drag the Cube onto the model: it stands on that spot. Tablet or pen: tap a model, Place on model, drag.
---
