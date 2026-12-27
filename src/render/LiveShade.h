// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// How much of the shading that waits after a big undo, redo or Move a frame takes (MicroRenderer::shadeLive, MicroFocus::shadeLive).
#pragma once

#include <algorithm>
#include <chrono>
#include <cstddef>

namespace sf {

// The computing alone, per unit (a tile, a grid point). Not the upload: glBufferSubData waits there until the graphics card is done with
// the last frame, 50 ms whether two tiles go up or 100 000 (12-26, M1 Pro). Counted in, a small job made the next one smaller, down to
// one tile a frame and a wait without an end. A job computes while the card draws, so a bigger one takes that much off the wait.
struct LivePrice {
    double ns = 0.0;
    double or_(double unknown) const { return ns > 0.0 ? ns : unknown; }
    void learn(double ms, size_t tiles, size_t units) {
        if (tiles < 256) return; // (a few tiles: starting the threads is most of it)
        const double each = ms * 1e6 / double(units);
        ns = ns > 0.0 ? ns * 0.7 + each * 0.3 : each;
    }
};

// One wait, from the undo to the last tile. With the view at rest every frame takes at least its share, whatever the price says:
// it ends within kFrames frames. A stroke or a turning view leaves it less (liveBudgetMs, at least a cluster a frame): slower, never still.
struct LiveWait {
    static constexpr size_t kFrames = 600;
    size_t share = 0;  // grid points
    size_t frames = 0; // frames that shaded some of it: this wait's, or the last one's
    double ms = 0.0;   // what it took from the undo on
    std::chrono::steady_clock::time_point since{};

    void begin(size_t points, size_t pointsPerTile) {
        share = std::max((points + kFrames - 1) / kFrames, 256 * pointsPerTile);
        frames = 0;
        since = std::chrono::steady_clock::now();
    }
    size_t atLeast(bool smooth) const { return smooth ? 1 : share; } // (a stroke or a turning view goes first)
    void frame() {
        ++frames;
        ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - since).count();
    }
};

} // namespace sf
