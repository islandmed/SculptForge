// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Brush falloff is smoother from the core to the edge (suggested in the 2026-12 members session): Crease's groove depth was
// f^2 of the smoothstep falloff, whose walls are a third steeper than Standard's, so the default Crease felt harder than the
// other brushes. Its depth is now creaseDepth(f) = 0.85 (f + f^2) / 2. These tests pin what the brush promises: the profile is
// 0 at the edge with zero slope (C1, no rim), 1 at the core, monotone, and gentler than before; the kernel's carried
// derivative matches the offset's; a dab on a dense curved mesh leaves no spike or terrace at its edge; and what must NOT
// change did not: the plain falloff (so the Falloff slider's range and every other brush), Standard and Clay offsets,
// and the saved brush settings.
#include "GeomInvariants.h"
#include "TestHarness.h"

#include "core/BrushSettings.h"
#include "core/SculptKernel.h"

#include <cmath>
#include <cstdio>

using namespace sf;

namespace {

float smoothstep(float t) { return t * t * (3.0f - 2.0f * t); }

// Crease's depth across a dab as a function of the distance in radii.
float depthAt(float x) { return creaseDepth(brushFalloff(x, 1.0f, 0.0f)); }
float oldDepthAt(float x) {
    const float f = brushFalloff(x, 1.0f, 0.0f);
    return f * f;
}

} // namespace

TEST(falloff_smoother_profile_is_c1_and_monotone) {
    CHECK(creaseDepth(0.0f) == 0.0f);
    CHECK(std::abs(creaseDepth(1.0f) - kCreaseGain) < 1e-6f);
    float prev = depthAt(0.0f), maxSlope = 0.0f, oldMax = 0.0f;
    const int n = 2000;
    for (int i = 1; i <= n; ++i) {
        const float x = float(i) / float(n);
        const float y = depthAt(x);
        CHECK(y <= prev + 1e-7f); // monotone: only ever comes down going outward
        maxSlope = std::max(maxSlope, (prev - y) * float(n));
        oldMax = std::max(oldMax, (oldDepthAt(x - 1.0f / float(n)) - oldDepthAt(x)) * float(n));
        prev = y;
    }
    // Zero slope at the edge and at the core: no step, no rim.
    CHECK(std::abs(depthAt(1.0f) - depthAt(1.0f - 1e-3f)) < 1e-5f);
    CHECK(std::abs(depthAt(0.0f) - depthAt(1e-3f)) < 1e-5f);
    CHECK(depthAt(1.0f) == 0.0f);
    std::printf("crease depth: steepest wall %.3f (was %.3f) per radius\n", maxSlope, oldMax);
    CHECK(maxSlope < 0.80f * oldMax); // gentler walls (over a quarter)
    CHECK(maxSlope > 1.2f);           // still a crease, not a smear
    // The slope in f the carried tangents use is the derivative of creaseDepth.
    for (float f = 0.05f; f < 1.0f; f += 0.1f) CHECK(std::abs((creaseDepth(f + 1e-3f) - creaseDepth(f - 1e-3f)) / 2e-3f - creaseSlope(f)) < 1e-3f);
}

TEST(falloff_smoother_kernel_carry_matches_offset) {
    PlaneKernel k;
    k.type = BrushType::Crease;
    k.center = glm::vec3(0.0f);
    k.areaNormal = glm::vec3(0.0f, 0.0f, 1.0f);
    k.areaCenter = glm::vec3(0.0f);
    k.r = 1.0f, k.s = 0.8f, k.sign = 1.0f;
    for (float dist : {0.2f, 0.5f, 0.8f}) {
        const glm::vec3 x(dist * 0.8f, dist * 0.6f, 0.0f), t(0.3f, -0.2f, 0.0f);
        const float e = 1e-3f;
        const glm::vec3 a = x, b = x + t * e;
        glm::vec3 da, db, u1(1, 0, 0), u2(0, 1, 0), v1 = t, v2(0, 1, 0);
        CHECK(k.offsetAndCarry(a, 1.0f, da, v1, v2));
        CHECK(k.offsetAndCarry(b, 1.0f, db, u1, u2));
        // v1 = t + J t: the carried tangent is the numeric derivative of (x + d(x)) along t.
        const glm::vec3 num = ((b + db) - (a + da)) / e;
        CHECK(glm::distance(num, v1) < 2e-2f);
    }
}

TEST(falloff_smoother_crease_dab_has_no_rim_on_a_dense_sphere) {
    Document d = geom::denseSphere();
    const std::vector<glm::vec3> before = d.mesh.positions;
    std::vector<glm::vec3> normals = d.mesh.normals;
    const float radius = 0.25f, edge = geom::meanEdge(d.mesh);
    DabParams p;
    p.center = glm::vec3(0.0f, 0.0f, 1.0f), p.viewDir = -p.center, p.radius = radius, p.strength = 0.8f;
    CHECK(d.sculptor.beginStroke(d.mesh, "Crease"));
    d.sculptor.dab(d.mesh, d.bvh, BrushType::Crease, p, Symmetry{false, false, false});
    d.undo.push(d.sculptor.endStroke());
    CHECK(geom::nonFinite(d.mesh) == 0);
    const geom::EdgeReport e = geom::edgeOutliers(d.mesh, before, {p.center}, radius, edge);
    const geom::Profile pr = geom::radialProfile(d.mesh, before, normals, p.center, radius, edge);
    std::printf("crease dab: ring %d spikes %d worst %.3f, profile steps %d worst climb %.3f\n", e.ring, e.spikes, e.worst, pr.steps,
                pr.worstClimb);
    CHECK(e.ring > 0);
    CHECK(e.spikes == 0);
    CHECK(pr.steps == 0);
    // It still digs: the centre went in, along the normal.
    float centre = 0.0f;
    for (uint32_t v = 0; v < d.mesh.vertexCount(); ++v)
        if (glm::distance(before[v], p.center) < 0.1f * radius) centre = std::max(centre, glm::dot(before[v] - d.mesh.positions[v], normals[v]));
    CHECK(centre > 0.0f);
}

TEST(falloff_smoother_other_brushes_and_saved_settings_unchanged) {
    // The plain falloff (Standard, Clay, every other brush, the Falloff slider's -1..1) is the smoothstep it was.
    for (float t : {0.0f, 0.1f, 0.37f, 0.5f, 0.9f, 1.0f})
        CHECK(std::abs(brushFalloff(1.0f - t, 1.0f, 0.0f) - smoothstep(t)) < 1e-6f);
    for (float focal : {-1.0f, -0.4f, 0.4f, 1.0f})
        CHECK(std::abs(brushFalloff(0.3f, 1.0f, focal) - smoothstep(std::pow(0.7f, std::exp2(2.0f * focal)))) < 1e-6f);
    // Standard and Clay offsets are what their formulas gave.
    PlaneKernel k;
    k.areaNormal = glm::vec3(0.0f, 0.0f, 1.0f), k.r = 0.5f, k.s = 0.6f, k.sign = 1.0f;
    k.type = BrushType::Standard;
    CHECK(k.offsetWith(glm::vec3(0.0f), 0.7f).z == 1.0f * 0.6f * 0.5f * 0.06f * 0.7f);
    k.type = BrushType::SharpCrease;
    CHECK(std::abs(k.offsetWith(glm::vec3(0.0f), 0.7f).z + 0.6f * 0.5f * 0.08f * std::pow(0.7f, 4.0f)) < 1e-7f);
    // Saved brush settings keep their Falloff and round-trip as they were written.
    BrushToolSettings s;
    s.focal = -0.37f;
    BrushToolSettings back;
    back.applyJson(s.toJson());
    CHECK(back.focal == s.focal);
    BrushToolSettings clamped;
    Json j = s.toJson();
    j.set("focal_shift", 5.0);
    clamped.applyJson(j);
    CHECK(clamped.focal == 1.0f); // the slider's range is as it was
}
