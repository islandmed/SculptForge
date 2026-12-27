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
void ScreenSculpt::takeBack() {
    Rect r;
    for (const Laid& l : laid_) {
        const float wide = std::max(l.r, l.mesh.rule ? l.r * l.mesh.rule->reach : l.r) + 1.0f; // (dab()'s box, a pixel more)
        r.add({std::clamp(int(std::floor(l.x - wide)), 0, v_.width), std::clamp(int(std::floor(l.y - wide)), 0, v_.height),
               std::clamp(int(std::ceil(l.x + wide)) + 1, 0, v_.width), std::clamp(int(std::ceil(l.y + wide)) + 1, 0, v_.height)});
    }
    laid_.clear();
    dabs_ = 0;
    if (r.empty()) return;
    const size_t w = size_t(v_.width), n = size_t(r.x1 - r.x0);
    poolFor(size_t(r.y1 - r.y0), [&](size_t from, size_t to) {
        for (size_t y = size_t(r.y0) + from; y < size_t(r.y0) + to; ++y) {
            const size_t at = y * w + size_t(r.x0);
            std::copy_n(&z0_[at], n, &z_[at]);
            std::fill_n(&moved_[at], n, 0.0f);
            if (!shown_.empty()) std::copy_n(&before_[at], n, &shown_[at]);
            if (!kept_.empty()) std::fill_n(&kept_[at], n, 1.0f);
            if (!notes_.empty()) std::fill_n(&notes_[at], n, 0.0f);
        }
    }, 64);
    changed_.add(r);
}

} // namespace sf
