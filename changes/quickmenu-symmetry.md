---
whats_new: The **Quick Menu** has the symmetry switches **X**, **Y**, **Z** and **R** under the X-Ray controls.
added: **Symmetry switches in the Quick Menu**: X, Y, Z and R (radial) in a row under the See-through slider, the same switches
  as the toolbar's (one state, one undo behaviour, the same key hints), so symmetry can be turned off under the pointer.
  Requested by Fenix.
member_request: true
testers:
  - Any OS: right click the canvas (or Space), click X; the toolbar's X button turns off too, and a stroke no longer mirrors. Y, Z and R do the same.
---
Quick Menu row via ui::Segmented on the existing transform.symmetry_* actions; the lone X in the Rgb row is gone. Guide: sculpting.md.
