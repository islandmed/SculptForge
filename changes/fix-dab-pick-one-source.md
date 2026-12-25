---
changed: The steps from the pen to a dab's place and size stand in one file now. Nothing changes in the app.
---
- app/DabPick.h: App::dabAt and App::frontRaycast call it, on the frame loop and on the solver thread. They had their own writing of the same steps.
- tests/test_dab_pick.cpp holds the old writing word for word and compares both to the bit: perspective and parallel, Size and World Size, Spray, pressure on
  the size, the rings at an outline, no surface, Backface culling on and off, a micro level.
