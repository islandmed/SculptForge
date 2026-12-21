---
whats_new: **Smoother trackpad zoom on macOS**: pinching follows your fingers and zooms where the pointer is; a two-finger slide zooms gently, by how far you slide, and no longer flies into or away from the model.
tour: none (zoom feel only, no slide changes)
fixed: macOS trackpad zoom jumped too far in or out: a two-finger slide counted every bit of precise scroll (and the
  glide after lifting) as a full wheel notch, and the fingers drifting apart during the slide zoomed a second time. A
  slide now zooms in proportion to the distance scrolled, its glide fades within a quarter second and stops if it turns,
  and a touch is either a pinch or a slide, never both. A pinch follows the fingers' spread 1:1 and keeps the point
  under the pointer in place. A plain mouse wheel is unchanged.
testers:
  - macOS, built-in trackpad or Magic Trackpad: slide two fingers up a little, then a lot; the zoom grows with the slide, never jumps into the model; a fast flick glides only briefly.
  - macOS: pinch slowly over an ear or a corner of the model; that spot stays under the pointer and the model grows with your fingers.
  - macOS: slide two fingers diagonally (fingers drifting apart); only one smooth zoom, no sudden jump.
  - macOS with a Magic Mouse: swipe on it; the zoom is gentle and the glide fades.
  - Any OS with a plain mouse wheel: one notch zooms as before.
---
Reviewers: core/TouchGesture (PreciseWheelZoom, TrackpadPinchLock, pinchEventScale; tests/test_touch.cpp), App.cpp
wheel path + zoomAt, Touch.cpp trackpad pinch, UiTest verbs trackpad_scroll / trackpad_pinch, tests/ui/trackpad_zoom.sfui.
macOS builds use SDL 3.2.30 (no SDL pinch events): the Mac pinch is the finger-spread path; the SDL 3.4 pinch path is
covered too (Linux builds, and Mac once it moves to 3.4).
