// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Stroke types on the picture (ScreenSculpt.h): Spray's dabs, and strokes of ONE dab that is laid anew with every move of the pen
// (Drag Stamp, Slide Stamp).
#include "core/ScreenSculpt.h"

#include "core/ThreadPool.h"

#include <algorithm>
#include <cmath>

namespace sf {

ScreenSculpt::Dab ScreenSculpt::sprayed(Dab d, const SprayDab& s, float scale) {
    d.x += s.offset.x * scale, d.y -= s.offset.y * scale;
    d.radius *= s.scale, d.strength *= s.strength, d.share = 1.0f;
    return d;
}

// The picture as this stroke found it. Costs the pixels its dabs reached, however large the view.
void ScreenSculpt::hold(const Dab& d) {
    unshow();
    run_.down = false, run_.way = 0.0;
    run_.next = d, run_.next.share = 1.0f, run_.waits = run_.stamp = true;
}

bool ScreenSculpt::place() {
    if (!run_.stamp) return false;
    lift();
    return dab(run_.next);
}

} // namespace sf
