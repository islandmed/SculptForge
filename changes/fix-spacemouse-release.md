---
whats_new: **SpaceMouse**: with older models that never report letting go of the cap, the view stops when you let go instead of drifting on.
fixed: **SpaceMouse** (experimental): with some older models (a SpaceExplorer on Windows) the view kept moving at the last speed after the cap was let go. The device never says the cap is back at the centre, so a cap whose six axes have not changed at all for a third of a second now counts as let go (**Preferences > Input > SpaceMouse > Stop when the cap stops reporting**, on by default).
tour: none (a fix; its switch is on by default)
testers:
  - SpaceMouse owners, any model, older ones on Windows especially (SpaceExplorer, SpaceNavigator, SpacePilot): push the cap and let go; the view stops. Push steadily for several seconds, then push all the way to the stop and hold it there: the view keeps moving the whole time. If it stops mid-push, tell us your model.
---
Checked with a simulated SpaceMouse only (no real device here). A cap at its stop is never taken as let go: a model that
skips its release report after a full push still drifts until the cap is touched.
