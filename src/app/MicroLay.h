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

// One dab of the stroke: where the pen was, and how hard it pressed there (the brush's strength with the pen's pressure in it; its part of the size is in `at`).
struct MicroPenDab {
    DabPickFrom at;
    float strength = 0.0f;
};

struct MicroLayTook { // ms
    double looked = 0.0, worked = 0.0; // the places on the surface as it is before the stroke; all the rest
};

// Between stroke.begin() and stroke.end(), which gives the undo. `focal`, `invert`: the whole stroke's. `surface`: a ray on the level as it stands
// (microRaycast, on streamed tiles after the one under the pen is there). True: at once. False: by dabs, nothing of the attempt left behind.
template <class Surface>
bool layMicroStroke(MicroStroke& stroke, Mesh& m, const BVH& bvh, BrushType type, std::span<const MicroPenDab> pen, float focal, bool invert, Surface&& surface, MicroLayTook* took = nullptr) {
    using LayDab = MicroStroke::LayDab;
    const auto now = [] { return std::chrono::steady_clock::now(); };
    const auto dabAt = [&](const MicroPenDab& f, const auto& cast, PickSmoother* smoother, LayDab& d) {
        DabParams p;
        if (!pickDabAgain(f.at, cast, smoother, p)) return false;
        d = {}, d.center = p.center, d.viewDir = p.viewDir, d.radius = p.radius, d.strength = f.strength, d.focal = focal, d.invert = invert;
        return true;
    };
    const auto t0 = now();
    std::vector<LayDab> dabs(pen.size());
    for (size_t k = 0; k < pen.size(); ++k) dabAt(pen[k], surface, nullptr, dabs[k]); // (only where to look)
    const auto t1 = now();
    PickSmoother smoother;
    const bool atOnce = stroke.lay(m, bvh, type, dabs, [&](size_t k, const MicroStroke::LayCast& cast, LayDab& d) {
        if (k == 0) smoother.reset();
        return dabAt(pen[k], cast, &smoother, d);
    });
    if (!atOnce) {
        smoother.reset();
        for (const MicroPenDab& f : pen)
            if (LayDab d; dabAt(f, surface, &smoother, d)) stroke.dab(m, bvh, type, d.center, d.viewDir, d.radius, d.strength, d.invert, d.focal, glm::vec3(0.0f, 1.0f, 0.0f), false, 0.0f);
    }
    if (took) *took = {std::chrono::duration<double, std::milli>(t1 - t0).count(), std::chrono::duration<double, std::milli>(now() - t1).count()};
    return atOnce;
}

} // namespace sf
