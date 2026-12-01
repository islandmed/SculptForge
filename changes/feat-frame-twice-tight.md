---
whats_new: **Frame, edge to edge**: press F a second time and the model fills the view, fitted by its outline on screen.
changed: **Frame, edge to edge on a second press**: F (Blender style: Home) pressed again within 1.5 s with the view where the first press left it now fits the outline of what is shown, as it looks from this angle (perspective or orthographic), to the free area of the view, with about 1% to spare, instead of halving the margin round the bounding sphere. A third press goes back to the normal frame.
member_request: true
testers:
  - Any OS: sculpt something long and uneven (an arm, a horn), press F twice quickly, and the model should touch the view's edges on its tighter axis without being cut off. Turn the view, press Numpad 5 for orthographic and try again.
  - Any OS: open the Library or the Sculpt Timeline strip, press F twice, and the model fills the space left, not behind the strip. Press F a third time and it is back to the normal margin.
---
Follow-up to the Frame second press of 0.15.0; the first press is unchanged.
