// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Smooth on a dense Quad-Remeshed mesh with a deep narrow groove (member chet9999, 0.16.16: "Smooth at Intensity 100, Dynamic off, size
// about 175 px on a dense Quad Remesh mesh (361k triangles) is very weak and leaves a swirl of stretched triangles around a groove").
// Quad Remesh 2 puts small quads along a groove and large ones away from it (Size Variation), so the groove is a band of much finer
// triangles in a coarse field. Smooth must bring the groove down (not leave it as it was) without stretching the mesh round it.
#include "TestHarness.h"

#include "core/Primitives.h"
#include "core/QRemesh.h"
#include "core/Sculpt.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

using namespace sf;

namespace {

struct Shape {
    float depth = 0.0f;      // how far the groove's floor lies under the sphere, mean over y in [-0.3, 0.3] (x within 0.02 of the plane)
    size_t stretched = 0;    // triangles whose longest edge is over 8 times the shortest
    float worstRatio = 0.0f; // the largest longest/shortest edge ratio
    float p999 = 0.0f;       // 99.9th percentile of the same
    size_t needles = 0;      // vertices standing out of their ring's mean by more than two edges
};

Shape measure(const Mesh& m) {
    Shape s;
    double sum = 0.0;
    size_t n = 0;
    for (const glm::vec3& p : m.positions) {
        if (std::abs(p.x) > 0.02f || std::abs(p.y) > 0.3f || p.z < 0.3f) continue;
        const float r = glm::length(p);
        sum += 1.0f - r, ++n;
    }
    s.depth = n ? float(sum / double(n)) : 0.0f;
    std::vector<float> ratios;
    ratios.reserve(m.triangleCount());
    for (const glm::uvec3& f : m.triangles) {
        const float a = glm::distance(m.positions[f.x], m.positions[f.y]), b = glm::distance(m.positions[f.y], m.positions[f.z]),
                    c = glm::distance(m.positions[f.z], m.positions[f.x]);
        const float lo = std::min({a, b, c}), hi = std::max({a, b, c});
        const float ratio = hi / std::max(lo, 1e-9f);
        ratios.push_back(ratio);
        s.stretched += ratio > 8.0f;
        s.worstRatio = std::max(s.worstRatio, ratio);
    }
    if (!ratios.empty()) {
        std::sort(ratios.begin(), ratios.end());
        s.p999 = ratios[size_t(double(ratios.size() - 1) * 0.999)];
    }
    for (uint32_t v = 0; v < m.vertexCount(); ++v) {
        const auto ring = m.neighbors(v);
        if (ring.empty()) continue;
        glm::vec3 mean(0.0f);
        float len = 0.0f;
        for (uint32_t u : ring) mean += m.positions[u], len += glm::distance(m.positions[u], m.positions[v]);
        mean /= float(ring.size());
        len /= float(ring.size());
        s.needles += glm::distance(mean, m.positions[v]) / std::max(len, 1e-9f) > 2.0f;
    }
    return s;
}

// A stroke of dabs down the sphere's +z side along x = x0 (y from 0.6 to -0.6), the dab on the surface.
void stroke(Document& d, BrushType type, float x0, float radius, float strength, int passes, bool symmetry) {
    const Symmetry sym{symmetry, false, false};
    for (int pass = 0; pass < passes; ++pass) {
        CHECK(d.sculptor.beginStroke(d.mesh, type == BrushType::Smooth ? "Smooth" : "Crease"));
        const float step = std::max(0.15f * radius, 0.015f);
        for (float y = 0.6f; y >= -0.6f; y -= step) {
            DabParams p;
            const glm::vec3 dir = glm::normalize(glm::vec3(x0, y, 1.0f));
            p.center = dir;
            p.viewDir = {0, 0, -1};
            p.radius = radius;
            p.strength = strength;
            p.strokeDelta = {0, -step, 0};
            d.sculptor.dab(d.mesh, d.bvh, type, p, sym);
        }
        d.undo.push(d.sculptor.endStroke());
        d.mesh.recomputeAllNormals();
        d.bvh.build(d.mesh);
    }
}

} // namespace

TEST(smooth_invariant_quad_remesh_groove_is_relaxed_not_stretched) {
    const int target = std::getenv("SF_QG_TARGET") ? std::atoi(std::getenv("SF_QG_TARGET")) : 60000;
    const float adaptive = std::getenv("SF_QG_ADAPT") ? float(std::atof(std::getenv("SF_QG_ADAPT"))) : 0.5f;
    // The groove, made on a fine sphere with Crease (the member's was a gluteal cleft: two bulges and a deep slit between them).
    Document src = makeDoc(makeIcosphere(6));
    src.mesh.recomputeAllNormals();
    src.bvh.build(src.mesh);
    // (Crease's softer falloff cuts a little deeper at the same strength: 0.065 makes the groove this test was tuned on, 0.036 deep like the old 0.07's 0.037.
    // Quad Remesh of a groove is sensitive to its exact shape, so the test keeps the depth the same, not the strength.)
    // (6 passes: the groove this test was tuned on, 3 passes cut twice over by the mirror copies on x = 0; they are one dab now)
    stroke(src, BrushType::Crease, 0.0f, std::getenv("SF_QG_CR") ? float(std::atof(std::getenv("SF_QG_CR"))) : 0.065f, 1.0f, std::getenv("SF_QG_PASSES") ? std::atoi(std::getenv("SF_QG_PASSES")) : 6, true);
    const Shape g0 = measure(src.mesh);
    std::printf("source: %zu triangles, groove depth %.3f\n", src.mesh.triangleCount(), g0.depth);

    QRemeshOptions o;
    o.method = QRemeshMethod::V2;
    o.targetQuads = target;
    o.adaptive = adaptive;
    o.symmetryAxis = 0;
    o.measureQuality = false;
    Mesh quad;
    std::string err;
    QRemeshStats st;
    CHECK(qremesh(src.mesh, o, quad, err, {}, &st));
    if (quad.triangleCount() == 0) return;
    Document d = makeDoc(std::move(quad));
    d.mesh.recomputeAllNormals();
    d.bvh.build(d.mesh);
    const Shape s0 = measure(d.mesh);
    std::printf("quad remesh (target %d, size variation %.2f): %zu quads, %zu triangles; depth %.3f, stretched %zu, worst ratio %.1f, p99.9 %.1f, needles %zu\n",
                target, adaptive, st.quads, d.mesh.triangleCount(), s0.depth, s0.stretched, s0.worstRatio, s0.p999, s0.needles);
    for (int round = 1; round <= 4; ++round) {
        stroke(d, BrushType::Smooth, 0.0f, 0.3f, 1.0f, 2, true);
        const Shape s = measure(d.mesh);
        // (0.16.16 and before: the worst triangle's longest/shortest edge went from 21 to 39 in the first stroke and stayed; now it is relaxed)
        CHECK(s.worstRatio <= s0.worstRatio * 1.1f);
        CHECK(s.stretched <= s0.stretched);
        CHECK(s.needles == 0);
        CHECK(s.depth < 0.8f * s0.depth); // (the groove comes down: it plateaus at 55-65% of its depth, as before)
        std::printf("  smooth r 0.30 x2 (round %d): depth %.3f (%.0f%% of before), stretched %zu, worst ratio %.1f, p99.9 %.1f, needles %zu\n", round, s.depth,
                    s0.depth > 0.0f ? 100.0f * s.depth / s0.depth : 0.0f, s.stretched, s.worstRatio, s.p999, s.needles);
    }
}
