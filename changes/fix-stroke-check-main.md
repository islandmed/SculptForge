---
changed: Tests: the four scripted stroke checks leave no dab out to keep up with the pointer, so a slow test machine no longer fails them. The app
  behaves the same.
---
ui_stroke_background_preview had 165 dabs of 204 wanted on a slow Windows runner: the app leaves dabs out on purpose there, and the check took that for a loss.

no test: the change is the check of four existing tests itself (ui_stroke_path, _background, _background_preview, _persistent_upload), set in CMakeLists.txt
