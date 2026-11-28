---
added: **Hover and focus rings**: a soft ring follows the pointer over buttons, sliders and boxes (Preferences > Interface > Look > Outlines sets how loud). Alt-dragging a control that sits right of another into My Panel takes just that control.
testers:
  - Anyone: move the pointer over a button, a slider, a checkbox in the Tool and Brush panels; a soft ring follows it and fades out, in the light, dark and Monochrome looks.
  - Anyone with a keyboard: Alt-drag a control that sits right of another (a row of two buttons) into My Panel; the dragged control is the one you picked, not the whole row.
---
Branch fix/hook-only-paths. The ImGui item hooks (Demo.cpp) run only while TestEngineHookItems is on (recordings and UI tests), and the item notes that
the rings and pinLastItem read were filled by them. Now ImGui's ItemAdd and its item-label call two always-on callbacks (patched in cmake/Dependencies.cmake, same
checked mechanism as Inputable; src/app/ItemNotes.h); the hook records only. tools/ci/check_test_hook.py also refuses a hook function that calls a
user function or changes state. Tests: hooks_off_* in tests/test_hooks_off.cpp.
