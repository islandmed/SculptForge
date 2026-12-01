---
whats_new: **Screencast keys**: **Sculpt > Draw & Tablet > Camera > Screencast keys** shows the keys, mouse buttons and pen buttons you press in a corner of the canvas, for talks and tutorials.
added: **Screencast keys** (Draw > Camera, off by default): a small stack at the bottom right of the canvas shows the key combos (Ctrl+Shift+Z), the mouse buttons with their modifiers, the scroll wheel and the pen's tip and buttons as they are pressed; each stays while held and fades a moment after. Keys typed into a text field are never shown. Saved in the preferences.
testers:
  - Any OS: Sculpt > Draw & Tablet > Camera > Screencast keys on; press B, then Ctrl+Z, then click and scroll on the canvas: each shows at the bottom right and fades after you let go.
  - With a pen: the tip and each barrel button show as "Pen tip" / "Pen button N".
  - Double-click a slider to type a value (or open the command palette and type): none of those keys show.
---
Reviewers: logic in src/app/ScreencastKeys.h (unit test tests/test_screencast_keys.cpp), event hook + drawing in
ScreencastKeys.cpp, UI test tests/ui/screencast_keys.sfui covers the text-field privacy rule. The pref is only written when on.
