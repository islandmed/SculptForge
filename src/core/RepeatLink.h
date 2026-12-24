// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Repeat along curve: the settings, and the live link a Repeat Part keeps to the curve and the piece it was made from
// (core/Tube.h). While the link holds, the Part's copies are laid again whenever the curve's points, the piece or the
// surface under the curve change (a point dragged, an undo, a command), so a chain follows the curve as it is edited.
// The link lives in the session only: a saved project keeps the copies as a plain Part.
#pragma once

#include <cstdint>

namespace sf {

struct RepeatSpec {
    float spacing = 1.0f;      // distance between the copies' centres, in lengths of the piece (0.1 to 4)
    float turn = 0.0f;         // degrees each copy is turned about the curve more than the one before
    float scale = 1.0f;        // size of the copies (at the curve's start)
    float endScale = 1.0f;     // size at the curve's end as a multiple of `scale`; between: a straight blend (a taper)
    bool followRadius = false; // sizes also follow the curve's point radii (relative to their average)
    float twist = 0.0f;        // degrees the copies are turned in all along the curve (the last one has turned this far more)
    float surface = 0.0f;      // 0..1: how far the piece's thinnest side is turned to stand on the surface under the curve
    // Rotate X / Y / Z (degrees) of every copy about its own axes: X along the curve, Y and Z across it (X is the Turn's axis).
    // `vary`: the angles ramp from `rot` at the curve's start to `rotEnd` at its end instead of staying `rot` all along.
    float rot[3] = {0.0f, 0.0f, 0.0f};
    float rotEnd[3] = {0.0f, 0.0f, 0.0f};
    bool vary = false;
    bool operator==(const RepeatSpec&) const = default;
};

struct RepeatLink {
    uint32_t curve = 0;       // the Tube or Curve Part (its id)
    uint32_t source = 0;      // the piece (its id)
    RepeatSpec spec;
    uint64_t inputs = 0;      // what the copies were laid from (hash): when it changes they are laid again
    uint64_t made = 0;        // what they looked like (hash): if the Part is sculpted the link ends
};

} // namespace sf
