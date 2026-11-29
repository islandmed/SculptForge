---
changed: Nothing a user sees: the nightly random-action UI test (ui_monkey_many) starts every seed from the same input style and brush size and frames the view by its action, so it is green on the PC again.
---
Test harness only (src/app/UiTestModes.cpp, tests/ui/sizes/monkey_state_reset.sfui). Cause: the Blender style's F is the Size pop-up, which left a
1 px brush for every later seed. See REPORT.md in the worktree.
