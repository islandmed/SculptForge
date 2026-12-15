// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The fold relaxation in Smooth's dense step (Sculptor::smoothFold) must cost nothing where there is no fold: the same strokes
// on a dense sphere (163k triangles, the dense step; one fine band along a fold is the case that works, the rest of a model is
// ordinary ground) take no longer with it than without, within the timer's noise. Nightly (timings).
#include "TestHarness.h"

#include "core/Primitives.h"
#include "core/Sculpt.h"

#include <algorithm>
#include <chrono>
#include <cstdio>

using namespace sf;

namespace {

// `rough`: every vertex off the surface by up to 1.5 edges (a scan's grain and hair: the cells' normals cancel in many places, the
// case where the fold step must not turn into work on ground that is no fold).
double strokeMs(bool fold, bool rough) {
    Mesh m = makeIcosphere(7);
    m.recomputeAllNormals();
    if (rough) {
        uint32_t seed = 12345;
        const auto rnd = [&] { seed = seed * 1664525u + 1013904223u; return float(seed >> 8) / float(1u << 24) * 2.0f - 1.0f; };
        const float edge = 0.0087f;
        for (size_t v = 0; v < m.vertexCount(); ++v) m.positions[v] *= 1.0f + 1.5f * edge * rnd();
        m.recomputeAllNormals();
    }
    Document d;
    d.replaceMeshUndoable(std::move(m), "Sculpt", true);
    d.mesh.recomputeAllNormals();
    d.bvh.build(d.mesh);
    d.sculptor.smoothFold = fold;
    const auto t0 = std::chrono::steady_clock::now();
    d.sculptor.beginStroke(d.mesh, "Smooth");
    for (int k = 0; k <= 60; ++k) {
        DabParams p;
        p.center = glm::normalize(glm::vec3(-0.5f + 0.017f * float(k), 0.02f, 1.0f));
        p.viewDir = {0, 0, -1};
        p.radius = 0.3f;
        p.strength = 0.5f;
        d.sculptor.dab(d.mesh, d.bvh, BrushType::Smooth, p, Symmetry{false, false, false});
    }
    d.sculptor.endStroke();
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
}

} // namespace

TEST(nightly_smooth_fold_speed_dense_sphere_costs_the_same_with_the_fold_step) {
    for (bool rough : {false, true}) {
        double on = 1e30, off = 1e30;
        for (int round = 0; round < 5; ++round) { // (interleaved, best of five: the machine's noise cancels)
            off = std::min(off, strokeMs(false, rough));
            on = std::min(on, strokeMs(true, rough));
        }
        std::printf("61 dabs on 163k triangles, %s: fold step off %.1f ms, on %.1f ms (%.1f%%)\n", rough ? "rough" : "smooth", off, on,
                    100.0 * (on / off - 1.0));
        CHECK(on < off * 1.10 + 2.0);
    }
}
