// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Walks along a mesh's edges on every core. A grab's press measures millions of vertices this way (Front faces only, Surface
// distance, Connected only), and one thread with a queue of the nearest took seconds on a dense model.
// The distances are the least over all edge paths of the sum along the path. An edge never makes a path shorter, so that least value
// is one number whatever order the vertices are taken in: the same bits as the walk that takes the nearest first.
#pragma once

#include "core/AtomicRef.h"
#include "core/Mesh.h"
#include "core/ThreadPool.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <vector>

namespace sf {

// `near`: the vertices whose distance is set already. load(v): a vertex's distance now. lower(v, d): puts d there if it is less than what
// stands there (false: it isn't; a NaN never is). step(u, d, w): the distance of w reached from u, which has d; NaN: not that way.
// load and lower are called from several threads at once. `band`: how far the walk goes before it takes up what lies beyond.
template <class Load, class Lower, class Step>
void walkSurface(const Mesh& mesh, std::vector<uint32_t> near, float band, const Load& load, const Lower& lower, const Step& step) {
    constexpr size_t kBlock = 512;
    struct Found {
        std::vector<uint32_t> near, far;
    };
    std::vector<Found> found;
    std::vector<uint32_t> far, later;
    float from = 0.0f, to = band;
    const auto gather = [](std::vector<Found>& all, size_t blocks, std::vector<uint32_t>& out, std::vector<uint32_t> Found::* list) {
        for (size_t b = 0; b < blocks; ++b) {
            std::vector<uint32_t>& l = all[b].*list;
            out.insert(out.end(), l.begin(), l.end());
            l.clear();
        }
    };
    for (;;) {
        while (!near.empty()) {
            const size_t blocks = (near.size() + kBlock - 1) / kBlock;
            if (found.size() < blocks) found.resize(blocks);
            poolFor(near.size(), [&](size_t b, size_t e) {
                Found& f = found[b / kBlock];
                for (size_t i = b; i < e; ++i) {
                    const uint32_t u = near[i];
                    const float d = load(u);
                    for (uint32_t w : mesh.neighbors(u)) {
                        const float nd = step(u, d, w);
                        if (nd < load(w) && lower(w, nd)) (nd < to ? f.near : f.far).push_back(w);
                    }
                }
            }, kBlock);
            near.clear();
            gather(found, blocks, near, &Found::near);
            gather(found, blocks, far, &Found::far);
        }
        if (far.empty()) return;
        // The next band (from the nearest vertex left, so an empty stretch costs nothing). One that came nearer since is done.
        float least = std::numeric_limits<float>::max();
        later.clear();
        for (uint32_t v : far) {
            const float d = load(v);
            if (d < to) continue;
            least = std::min(least, d);
            later.push_back(v);
        }
        from = to, to = std::max(least + band, std::nextafter(least, std::numeric_limits<float>::max()));
        far.clear();
        for (uint32_t v : later) (load(v) < to ? near : far).push_back(v);
        if (near.empty() && !(from < to)) return; // (distances past what a float holds)
    }
}

} // namespace sf
