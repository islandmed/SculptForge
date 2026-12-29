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
    size_t points = 0; // grid points that waited at its start
    size_t shaded = 0; // of them, those whose computing was timed, and what that took (a test that fails on `frames` says it: a dear point or few a frame?)
    double shadeMs = 0.0, stepMs = 0.0, dearestNs = 0.0; // stepMs: the same steps by the clock, uploads and all; dearestNs: a point's price in the frame where it was highest
    size_t steps = 0;
    std::chrono::steady_clock::time_point since{};

    void begin(size_t waiting, size_t pointsPerTile) {
        share = std::max((waiting + kFrames - 1) / kFrames, 256 * pointsPerTile);
        frames = 0, points = waiting;
        shaded = steps = 0, shadeMs = stepMs = dearestNs = 0.0;
        since = std::chrono::steady_clock::now();
    }
    size_t atLeast(bool smooth) const { return smooth ? 1 : share; } // (a stroke or a turning view goes first)
    // `took`: what the price is learned from; `step`: from the step's start to its end, whatever it waited for.
    void cost(double took, double step, size_t of) {
        if (of == 0) return;
        shaded += of, shadeMs += took, stepMs += step, ++steps;
        ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - since).count(); // (with this frame's own upload)
        dearestNs = std::max(dearestNs, took * 1e6 / double(of));
    }
    double uncountedMs() const { return steps ? (stepMs - shadeMs) / double(steps) : 0.0; } // a step: the upload's wait, which must not count as computing (no drawing in it)
    double nsPerPoint() const { return shaded ? shadeMs * 1e6 / double(shaded) : 0.0; }
    void frame() {
        ++frames;
        ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - since).count();
    }
};

} // namespace sf
