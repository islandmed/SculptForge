---
whats_new: "**Touch gestures**: on a touch screen, tap the 3D view with two fingers to undo, three to redo and four for fullscreen; drag three fingers up or down for the brush Size and left or right for the Intensity. Each has its own switch in **Edit > Preferences > Input > Touch gestures** (on by default on Android)."
highlight: Touch gestures for undo, redo, fullscreen, brush Size and Intensity
added: "**Touch gestures** (Preferences > Input): over the 3D view a two-finger tap undoes, a three-finger tap redoes, a four-finger tap toggles fullscreen, and three fingers dragging up or down change the brush Size and left or right the Intensity (the drag locks to the way it starts). A tap is short and still, so two-finger pan, pinch and twist navigate as before. One switch for each gesture; on by default on Android, off on a desktop touch screen."
member_request: true
testers:
  - "Android phone or tablet: sculpt a few strokes, tap the model with two fingers (quickly, without moving them): the last stroke is undone. Three fingers: it comes back. Four fingers: fullscreen toggles."
  - "Two-finger pinch, twist and pan still navigate and never undo anything, even when the fingers start together. Rest two fingers for a second: nothing happens."
  - "Drag three fingers up and down on the model: the brush Size changes (readout on screen) and the model does not move; left and right: the Intensity. A slightly slanted drag changes only one."
  - "Edit > Preferences > Input > Touch gestures: switch each gesture off; it then does nothing. Resting your palm while drawing with a pen (Tablet > Ignore fingers while the pen is near) never triggers a tap."
---
UI test touch_gestures drives synthetic SDL finger events (new verb touch_multi N u v [dx dy [hold]]); the recogniser is
core/TouchGesture.h MultiTap + BrushDrag (unit tests in tests/test_touch.cpp). Desktop trackpads are excluded (their
coordinates are not the screen's).
