---
tour: none (a fix, no slide)
fixed: Switching **Backface culling** while the last dabs of a stroke are still being worked out no longer changes those
  dabs: it counts for the ones after it.
---
- app/DabPick.h: App::dabAt and App::frontRaycast call it, on the frame loop and on the solver thread. They had their own writing of the same steps.
- Backface culling goes with the settings a dab is queued with: ticked while a stroke's dabs still wait, it counts for the dabs after it.
- tests/test_dab_pick.cpp holds the old writing word for word and compares both to the bit: perspective and parallel, Size and World Size, Spray, pressure on
  the size, the rings at an outline, no surface, Backface culling on and off, a micro level.
