// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Roll (Stroke settings, AlphaOptions::roll): the brush's alpha is laid along the stroke like a wheel or a tape rolled
// out behind the pen, instead of stamped at a spacing. The alpha's top points along the path and one whole alpha
// (its full length, 2 x the brush's radius) fills the stretch between two marks `rollTilePx` apart, so the next tile
// begins where the last one ended and a seam, a zip or a tread reads as ONE strip. The tile phase belongs to the
// path, so it carries across input samples, Lazy / steady strokes and curved gaps (StrokePath's even spacing).
//
// RollTiler turns the path's marks (StrokePath at spacing `rollTilePx`) into tiles: tile k sits halfway between mark k
// and mark k+1 and turns along the chord between them (on a circle the chord is the tangent at that midpoint), so a
// bend turns the strip tile by tile. A tile is laid when the pen has passed its far end; on release the stretch left
// is one more tile when it is at least half a tile (so the strip ends within half a tile of the pen), and a click
// or a very short drag still lays one. Plain floats, no UI: tested without a window (tests/test_roll_stroke.cpp).
#pragma once

#include "core/StrokePath.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace sf {

// One tile's length along the stroke, in pixels: the alpha spans its dab's diameter.
inline float rollTilePx(float radiusPx) { return std::max(2.0f * radiusPx, 2.0f); }

// App::dabAt's angle (radians, 0 = the alpha's top at the top of the screen, counter-clockwise positive) that turns the
// alpha's top along a screen move of (dx, dy) pixels (y down).
inline float rollAngleOf(float dx, float dy) { return std::atan2(-dx, -dy); }

// Pen pressure -> the strip's width (a fraction of the tile's width), never a hairline: Roll with Width follows pressure.
inline float rollWidthFor(float pressure) { return std::clamp(pressure, 0.15f, 1.0f); }

class RollTiler {
public:
    // The press point: where the strip begins.
    void begin(float x, float y, float pressure) {
        x_ = x;
        y_ = y;
        p_ = pressure;
        tiles_ = 0;
        active_ = true;
    }
    bool active() const { return active_; }
    int tiles() const { return tiles_; }

    // The path has reached its next mark `d` (one tile length after the last): lays the tile between them.
    void mark(const PathDab& d, std::vector<PathDab>& out) {
        if (!active_) return;
        const float dx = d.x - x_, dy = d.y - y_;
        if (dx * dx + dy * dy > 1e-12f) out.push_back(tile(0.5f * (x_ + d.x), 0.5f * (y_ + d.y), 0.5f * (p_ + d.pressure), rollAngleOf(dx, dy)));
        x_ = d.x;
        y_ = d.y;
        p_ = d.pressure;
        ++tiles_;
    }

    // Release with the pen at (x, y): the last tile, when the stretch since the last mark is half a tile or more (of
    // `tile` px), or when nothing was laid yet (a click lays one upright, centred on the press; a short drag, one that
    // starts at the press and runs the way it went).
    void end(float x, float y, float pressure, float tilePx, std::vector<PathDab>& out) {
        if (!active_) return;
        active_ = false;
        const float dx = x - x_, dy = y - y_;
        const float gone = std::sqrt(dx * dx + dy * dy);
        if (tiles_ > 0 && gone < 0.5f * tilePx) return;
        if (gone < 3.0f) { // (a click)
            if (tiles_ == 0) {
                out.push_back(tile(x_, y_, pressure, 0.0f));
                ++tiles_;
            }
            return;
        }
        const float ux = dx / gone, uy = dy / gone;
        out.push_back(tile(x_ + ux * 0.5f * tilePx, y_ + uy * 0.5f * tilePx, 0.5f * (p_ + pressure), rollAngleOf(dx, dy)));
        ++tiles_;
    }

private:
    static PathDab tile(float x, float y, float pressure, float angle) {
        PathDab t;
        t.x = x;
        t.y = y;
        t.pressure = pressure;
        t.roll = true;
        t.rollAngle = angle;
        return t;
    }
    float x_ = 0.0f, y_ = 0.0f, p_ = 1.0f;
    int tiles_ = 0;
    bool active_ = false;
};

} // namespace sf
