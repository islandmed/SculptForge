---
whats_new: **Frame (F)** fits only what you can see: hidden Parts, Solo, Isolate and hidden areas no longer count, and the model fills the view with a smaller border.
changed: **Frame** (F, Frame Part, Frame scene) fits the visible geometry only: hidden Parts and hidden triangles (Isolate, Solo, hide by mask or lasso) are left out, so an isolated region is framed by itself. The view is fitted to the sphere round what is shown, with a 7% border, instead of the bounds' box diagonal with 10%: the model fills more of the view. Requested by _wacom.
testers:
  - Any OS: sculpt a head, hide half of it (Ctrl+Shift+drag), press F; the visible half fills the view.
  - Any OS: Isolate a face group or Solo a Part, press F; it is framed alone, close, nothing cut off.
---
