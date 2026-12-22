// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Polygon mode: what a left press does where nothing polygonal is under the pointer. Empty space turns the view as it does
// in sculpt mode (the same orbit: speed, pivot, axis lock), unless the press is a selection gesture: Shift (add) or Ctrl
// (remove), Tool > Polygon > Box select from empty space, or Lock camera on (the camera stays put, so the drag is the
// box). A press on the model always selects. A click that never moves still deselects (App::polyMouseDown).
#pragma once

namespace sf {

inline bool polyPressOrbits(bool onModel, bool shift, bool ctrl, bool boxFromEmpty, bool lockCamera) {
    return !onModel && !shift && !ctrl && !boxFromEmpty && !lockCamera;
}

} // namespace sf
