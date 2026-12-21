---
whats_new: **A new interface: 2027.** SculptForge now opens in it, once, for everyone: more room for your model, and one place for each control. Want your old setup? Press **Back to my layout** beside **History** at the top of the 3D view (phones: **More > Back to my layout**), or choose Classic in **Edit > Preferences > Interface**. Your own layout comes back exactly as it was.
tour: none (the switch has its own one-time note with the way back)
added: **2027 on phones** (upright and sideways): no shelves or edge lines; the bar (Brush, Size, Intensity, your own controls and **More**),
  a **Tools** sheet (families, Mask, the family's brushes, Library), **Undo / Redo / Frame / View** above the bar, and
  a **More** sheet (transform tools, stroke, alpha, material, symmetry, Dynamic, Tool panel, History). A transform tool shows **Done**
  in the bar. While the first start's question is up on a small phone, one row (Tools, Undo, Redo, Frame, View) stands in for the bar. Sheets close by **Close**, a tap outside or Back. Camera and sculpting gestures are unchanged.
changed: **2027 is the default.** A new install starts in it (the first-start card keeps Classic one click away). An existing install is switched once at its next start: the
  layout, My Panel, saved layout and shortcuts are kept, a copy of the settings stays beside them (ui.before-2027.json), and a note offers the way back. Whoever goes back stays in
  Classic. The lowest hardware tier and software OpenGL start with Solid panels. **Back to my layout** is now a small chip beside History instead of a large button. The **Bench** list is compact: one short line per Bench, only as wide as it needs, about a quarter of the view; the rest scrolls.
changed: **2027 on a tablet leaves the screen to your model.** The Library stays closed, **Tools** folds to a tab, and the bar is one row: Brush, Size, Intensity, your own controls and **More**. The model is framed clear of the panels, upright and sideways.
testers:
  - iPad, fresh install, upright: one card; choose 2027. The model is whole and clear; only Tools, History and the bar at the bottom, no box about checking the machine and no way-back button. Tap More, then tap the model: the tray closes. Turn the iPad and back.
  - iPad: zoom in on a detail, turn the iPad and turn it back: the same view. Resize in Split View: the zoom and the spot in the middle stay.
  - Android phone: open the brush list from the bar, press Back: the list closes, the app stays.
  - Any computer or iPad that already runs SculptForge in Classic with its own layout: update and start. It opens in 2027 with a note; Back to my layout gives your layout back exactly. Restart twice: Classic stays.
  - iPad or phone: tap the Bench button; the list is small, every row is easy to tap, and a finger scrolls to This Bench and New Bench.
  - Android phone or iPhone, upright and sideways: a fresh install starts in the new look. Sculpt with one finger, orbit and zoom with two, then Undo above the bar.
  - Tap Tools, pick a family and a brush; tap More, pick Move, then Done. Close each sheet with Close, a tap outside and the Back gesture.
  - Turn the phone while a sheet is open; open the Tool panel from More. Nothing should cover another button.
---
Stacked on feat/ui-2027-declutter (which carries feat/ui-2027-s3): land those first, or this branch lands all of them.
