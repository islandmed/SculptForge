---
changed: Nothing a user sees: UI-test hooks only (`pen_drag ... release` lets go of Alt mid-drag, `view_trace zoom`, `key_repeat`), with tests that pin the zoom after an Alt release over pen streams and that a held F (key repeat) is one Frame press.
---
Test-only. tests/ui/pen_alt_release_zoom.sfui and tests/ui/frame_key_repeat.sfui pass on 0.15.2 behaviour: neither is a failing-first test (the held-F one fails when the key-repeat gate in App.cpp is removed). The member's stall is not reproduced; TESTERS.md asks Windows pen users what their pen and driver do.
