// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Smooth's strength on a dense mesh (member report: "Smooth gets weaker as the mesh gets denser; at 100 on very dense meshes it
// barely moves"). A dab moved each vertex a fraction of the way to its neighbours' mean, and on a finer mesh the neighbours are
// closer: the same dab smoothed a surface in proportion to the square of the edge length. The promise: one dab of the same
// brush on the same shape smooths it about as far at every density (here a unit sphere, whose neighbour mean lies inside it: the
// pull inward is the smoothing a dab did, and the profile across the brush is its shape), and a coarse mesh is as it was.
#include "TestHarness.h"

#include "core/Primitives.h"
#include "core/Sculpt.h"

#include <array>
#include <cmath>
#include <chrono>
#include <cstdio>

using namespace sf;

namespace {

constexpr Symmetry kNoSym{false, false, false};
constexpr float kRadius = 0.2f;

// The mean pull inward (the radius lost) of the vertices in three rings of one dab's brush (0-1/3, 1/3-2/3, 2/3-1 of its radius).
std::array<double, 3> denseProfile(int subdivisions, bool keepVolume, float strength) {
    Document d = makeDoc(makeIcosphere(subdivisions));
    const std::vector<glm::vec3> before = d.mesh.positions;
    const glm::vec3 centre(0.0f, 0.0f, 1.0f);
    DabParams p;
    p.center = centre;
    p.viewDir = -centre;
    p.radius = kRadius;
    p.strength = strength;
    p.keepVolume = keepVolume;
    CHECK(d.sculptor.beginStroke(d.mesh, "Smooth"));
    d.sculptor.dab(d.mesh, d.bvh, BrushType::Smooth, p, kNoSym);
    d.undo.push(d.sculptor.endStroke());
    std::array<double, 3> sum{}, count{};
    for (uint32_t v = 0; v < d.mesh.vertexCount(); ++v) {
        const float t = glm::distance(before[v], centre) / kRadius;
        if (t >= 1.0f) continue;
        const int ring = std::min(2, int(t * 3.0f));
        sum[ring] += glm::length(before[v]) - glm::length(d.mesh.positions[v]);
        count[ring] += 1.0;
    }
    for (int i = 0; i < 3; ++i) sum[i] = count[i] > 0.0 ? sum[i] / count[i] : 0.0;
    return sum;
}

} // namespace

TEST(smooth_invariant_strength_does_not_fall_with_mesh_density) {
    // 40k, 164k and 655k vertices (about a 100k-triangle mesh, and meshes 2x and 4x finer in edge): the same brush.
    const std::array<double, 3> coarse = denseProfile(6, false, 1.0f);
    for (int dense : {7, 8}) {
        const std::array<double, 3> fine = denseProfile(dense, false, 1.0f);
        for (int ring = 0; ring < 3; ++ring) {
            std::printf("smooth ico6 vs ico%d ring %d: pull %.3e vs %.3e (x%.2f)\n", dense, ring, coarse[ring], fine[ring],
                        fine[ring] / std::max(coarse[ring], 1e-30));
            std::fflush(stdout);
            CHECK(coarse[ring] > 0.0);
            // (about the same; on main it is 0.06 and 0.02: a margin each way for the grid's cell size)
            CHECK(fine[ring] > 0.5 * coarse[ring]);
            CHECK(fine[ring] < 1.6 * coarse[ring]);
        }
    }
}

TEST(smooth_invariant_half_strength_is_half_as_far_on_a_dense_mesh) {
    // The strength still scales the result: half of it smooths about half as far, at the same density (full strength also runs
    // the wider detail step, test_smooth_full_strength.cpp, so half may be under half).
    const std::array<double, 3> full = denseProfile(7, false, 1.0f);
    const std::array<double, 3> half = denseProfile(7, false, 0.5f);
    for (int ring = 0; ring < 3; ++ring) {
        CHECK(half[ring] > 0.2 * full[ring]);
        CHECK(half[ring] < 0.7 * full[ring]);
    }
}

// A ripple on the sphere (0.003 of its radius, a wavelength of 0.16: a handful of brush-widths across the dab) and one dab over it:
// the share of the ripple the dab took out (RMS of the radius's change over the middle of the brush).
double rippleTaken(int subdivisions, bool keepVolume) {
    Mesh m = makeIcosphere(subdivisions);
    for (glm::vec3& v : m.positions) v *= 1.0f + 0.003f * std::sin(40.0f * v.x) * std::sin(40.0f * v.y);
    Document d = makeDoc(std::move(m));
    d.mesh.recomputeAllNormals();
    const std::vector<glm::vec3> before = d.mesh.positions;
    const glm::vec3 centre = glm::normalize(glm::vec3(0.1f, 0.05f, 1.0f));
    DabParams p;
    p.center = centre;
    p.viewDir = -centre;
    p.radius = kRadius;
    p.strength = 1.0f;
    p.keepVolume = keepVolume;
    CHECK(d.sculptor.beginStroke(d.mesh, "Smooth"));
    d.sculptor.dab(d.mesh, d.bvh, BrushType::Smooth, p, kNoSym);
    d.undo.push(d.sculptor.endStroke());
    double was = 0.0, now = 0.0;
    for (uint32_t v = 0; v < d.mesh.vertexCount(); ++v) {
        if (glm::distance(before[v], centre) > 0.4f * kRadius) continue;
        const double a = glm::length(before[v]) - 1.0, b = glm::length(d.mesh.positions[v]) - 1.0;
        was += a * a, now += b * b;
    }
    return was > 0.0 ? 1.0 - std::sqrt(now / was) : 0.0;
}

TEST(smooth_invariant_takes_out_as_much_ripple_on_a_dense_mesh) {
    const double coarse = rippleTaken(6, false), fine = rippleTaken(8, false);
    std::printf("ripple taken by one dab: ico6 %.3f, ico8 %.3f\n", coarse, fine);
    std::fflush(stdout);
    CHECK(coarse > 0.02);
    CHECK(fine > 0.5 * coarse);
    CHECK(fine < 2.0 * coarse);
}

TEST(smooth_invariant_keep_volume_still_keeps_the_volume_on_a_dense_mesh) {
    // The Taubin pair (Brush > Smooth > Keep volume) is taken with the same world step: it must still hold the form
    // (the pull inward stays a small share of the plain smooth's) and not blow up. At full strength the wider detail step
    // follows (test_smooth_full_strength.cpp): it gives the form back too, short by under a hundredth of a percent of the
    // radius near the brush's edge, hence the bound of 0.6.
    const std::array<double, 3> plain = denseProfile(8, false, 1.0f);
    const std::array<double, 3> kept = denseProfile(8, true, 1.0f);
    for (int ring = 0; ring < 3; ++ring) {
        std::printf("keep volume ico8 ring %d: pull %.3e, plain %.3e\n", ring, kept[ring], plain[ring]);
        std::fflush(stdout);
        CHECK(std::isfinite(kept[ring]));
        CHECK(std::abs(kept[ring]) < 0.6 * plain[ring]);
    }
}

TEST(smooth_invariant_on_a_dense_mesh_leaves_the_masked_half_alone_and_unrecorded) {
    Document d = makeDoc(makeIcosphere(8)); // (several steps a dab)
    d.mesh.ensureMask();
    for (uint32_t v = 0; v < d.mesh.vertexCount(); ++v) d.mesh.mask[v] = d.mesh.positions[v].x > 0.0f ? 1.0f : 0.0f;
    const std::vector<glm::vec3> before = d.mesh.positions;
    DabParams p;
    p.center = glm::vec3(0, 0, 1);
    p.radius = 0.2f;
    p.strength = 1.0f;
    CHECK(d.sculptor.beginStroke(d.mesh, "Smooth"));
    for (int i = 0; i < 2; ++i) d.sculptor.dab(d.mesh, d.bvh, BrushType::Smooth, p, kNoSym);
    UndoRecord r = d.sculptor.endStroke();
    bool maskedStill = true, freeMoved = false;
    for (uint32_t v = 0; v < d.mesh.vertexCount(); ++v) {
        if (d.mesh.mask[v] == 1.0f) maskedStill = maskedStill && d.mesh.positions[v] == before[v];
        else freeMoved = freeMoved || d.mesh.positions[v] != before[v];
    }
    CHECK(maskedStill && freeMoved);
    for (uint32_t v : r.positions.indices) CHECK(d.mesh.mask[v] < 1.0f);
}

TEST(smooth_invariant_dab_cost_on_a_very_dense_mesh_stays_bounded) {
    // 2.6M vertices, a brush of 0.4 of the radius (about 0.5M vertices): the step is one pass over the dab's points whatever the density, so a dab
    // costs a few times a Standard dab, never a hundred times.
    Document d = makeDoc(makeIcosphere(9));
    DabParams p;
    p.center = glm::vec3(0, 0, 1);
    p.viewDir = glm::vec3(0, 0, -1);
    p.radius = 0.4f;
    p.strength = 1.0f;
    const auto ms = [&](BrushType type) {
        CHECK(d.sculptor.beginStroke(d.mesh, brushName(type)));
        d.sculptor.dab(d.mesh, d.bvh, type, p, kNoSym); // (the first dab warms the scratch)
        const auto t0 = std::chrono::steady_clock::now();
        d.sculptor.dab(d.mesh, d.bvh, type, p, kNoSym);
        const double t = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        d.undo.push(d.sculptor.endStroke());
        return t;
    };
    const double standard = ms(BrushType::Standard), smooth = ms(BrushType::Smooth);
    std::printf("dab on 2.6M vertices, r 0.4: Standard %.1f ms, Smooth %.1f ms\n", standard, smooth);
    std::fflush(stdout);
    CHECK(smooth < 400.0 + 20.0 * standard);
}

TEST(smooth_invariant_on_a_dense_thin_shell_does_not_push_one_layer_through_the_other) {
    // Two spheres 0.012 and 0.02 apart (a shell of one to two grid cells' thickness, as Make Shell leaves): the dab's grid holds both
    // layers in the same cells, and a vertex must not take the other layer's points for its neighbours (artist-qa: dark pinholes).
    for (float thickness : {0.012f, 0.02f}) {
        Mesh shell = makeIcosphere(7);
        const Mesh inner = makeIcosphere(7, 1.0f - thickness);
        const uint32_t outerCount = uint32_t(shell.positions.size());
        for (const glm::vec3& q : inner.positions) shell.positions.push_back(q);
        for (const glm::uvec3& t : inner.triangles) shell.triangles.push_back(glm::uvec3(t.x, t.z, t.y) + glm::uvec3(outerCount)); // (turned inside out)
        shell.rebuildTopology();
        shell.recomputeAllNormals();
        Document d = makeDoc(std::move(shell));
        const glm::vec3 centre(0.0f, 0.0f, 1.0f);
        CHECK(d.sculptor.beginStroke(d.mesh, "Smooth"));
        for (int k = 0; k < 8; ++k) {
            DabParams p;
            p.center = glm::normalize(centre + glm::vec3(0.02f * float(k % 3 - 1), 0.02f * float(k % 2), 0.0f));
            p.viewDir = -p.center;
            p.radius = 0.25f;
            p.strength = 1.0f;
            d.sculptor.dab(d.mesh, d.bvh, BrushType::Smooth, p, kNoSym);
        }
        d.undo.push(d.sculptor.endStroke());
        float outerMin = 1e9f, innerMax = -1e9f;
        double outerMean = 0.0, innerMean = 0.0, outerN = 0.0, innerN = 0.0;
        for (uint32_t v = 0; v < d.mesh.vertexCount(); ++v) {
            if (glm::distance(glm::normalize(d.mesh.positions[v]), centre) > 0.2f) continue;
            const float r = glm::length(d.mesh.positions[v]);
            if (v < outerCount) outerMin = std::min(outerMin, r), outerMean += r, outerN += 1.0;
            else innerMax = std::max(innerMax, r), innerMean += r, innerN += 1.0;
        }
        std::printf("thin shell %.3f: outer min %.4f (mean %.4f), inner max %.4f (mean %.4f)\n", thickness, outerMin,
                    outerMean / std::max(outerN, 1.0), innerMax, innerMean / std::max(innerN, 1.0));
        std::fflush(stdout);
        CHECK(outerMin - innerMax > 0.5f * thickness);            // (the layers never come within half their thickness: no pinholes)
        CHECK(std::abs(outerMean / outerN - 1.0) < 0.5 * thickness); // (and neither is carried toward the other)
        CHECK(std::abs(innerMean / innerN - (1.0f - thickness)) < 0.5 * thickness);
    }
}
