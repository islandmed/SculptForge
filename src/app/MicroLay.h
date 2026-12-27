// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// A small brush's whole stroke on a Micro level: laid at once where that can be (MicroStroke::lay), else its dabs one by one, as the pen would have. Either
// way every dab has the pick the app gives it, and the stroke is one change with one undo. No window and no GL: tests use it as the app does.
#pragma once

#include "app/DabPick.h"
#include "core/Micro.h"

#include <chrono>
#include <span>
#include <vector>

namespace sf {

struct MicroLayTook { // ms
    double looked = 0.0, worked = 0.0; // the places on the surface as it is before the stroke; all the rest
};

// Between stroke.begin() and stroke.end(), which gives the undo. `like`: strength, focal, invert of every dab. `surface`: a ray on the level as it stands
// (microRaycast, on streamed tiles after the one under the pen is there). True: at once. False: by dabs, nothing of the attempt left behind.
template <class Surface>
bool layMicroStroke(MicroStroke& stroke, Mesh& m, const BVH& bvh, BrushType type, std::span<const DabPickFrom> from, const MicroStroke::LayDab& like, Surface&& surface, MicroLayTook* took = nullptr) {
    using LayDab = MicroStroke::LayDab;
    const auto now = [] { return std::chrono::steady_clock::now(); };
    const auto dabAt = [&](const DabPickFrom& f, const auto& cast, PickSmoother* smoother, LayDab& d) {
        DabParams p;
        if (!pickDabAgain(f, cast, smoother, p)) return false;
        d = like, d.center = p.center, d.viewDir = p.viewDir, d.radius = p.radius;
        return true;
    };
    const auto t0 = now();
    std::vector<LayDab> dabs(from.size());
    for (size_t k = 0; k < from.size(); ++k) dabAt(from[k], surface, nullptr, dabs[k]); // (only where to look)
    const auto t1 = now();
    PickSmoother smoother;
    const bool atOnce = stroke.lay(m, bvh, type, dabs, [&](size_t k, const MicroStroke::LayCast& cast, LayDab& d) {
        if (k == 0) smoother.reset();
        return dabAt(from[k], cast, &smoother, d);
    });
    if (!atOnce) {
        smoother.reset();
        for (const DabPickFrom& f : from)
            if (LayDab d; dabAt(f, surface, &smoother, d)) stroke.dab(m, bvh, type, d.center, d.viewDir, d.radius, d.strength, d.invert, d.focal, glm::vec3(0.0f, 1.0f, 0.0f), false, 0.0f);
    }
    if (took) *took = {std::chrono::duration<double, std::milli>(t1 - t0).count(), std::chrono::duration<double, std::milli>(now() - t1).count()};
    return atOnce;
}

} // namespace sf
