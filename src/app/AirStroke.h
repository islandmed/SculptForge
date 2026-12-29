// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Preferences > Input > Start strokes off the model (#62): which left presses on the background wait to become a
// stroke (App::airStrokeMouseDown) instead of moving the view.
#pragma once

namespace sf {

// lockCamera: the preference (Lock camera, Shift+L). nearPart: the press is over another visible Part, or a few points
// off the active one: a stroke may start there whatever the preference says, and the view never turns or pans for it.
// Alt (subtract) doesn't matter: it only chooses the direction once the stroke reaches the surface, and Alt+drag
// that navigates (Maya, Blender keys) took the press before this. ctrlShift: Ctrl+Shift, the hide / show selection
// shapes, left alone. busy: a LOD preview, or Append > Insert waiting for its click.
inline bool airStrokeStarts(bool lockCamera, bool nearPart, bool ctrlShift, bool busy) {
    return (lockCamera || nearPart) && !ctrlShift && !busy;
}

// Just off the active Part: is it `at(x, y)` at one of eight places `far` points around the press?
template <class At>
bool nearPress(float x, float y, float far, const At& at) {
    constexpr float kRing[8][2] = {{1, 0}, {0.7071f, 0.7071f}, {0, 1}, {-0.7071f, 0.7071f}, {-1, 0}, {-0.7071f, -0.7071f}, {0, -1}, {0.7071f, -0.7071f}};
    for (const auto& d : kRing)
        if (at(x + d[0] * far, y + d[1] * far)) return true;
    return false;
}

} // namespace sf
