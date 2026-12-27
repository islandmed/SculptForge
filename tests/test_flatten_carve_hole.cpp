// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Flatten carving pushes away from its plane. Scrubbed long over one place of flat ground, every hair of it grew into a hole; now it stays flat
// (SculptKernel.h, carveHeight). Each dab is picked on the mesh as the dabs before left it, as the app picks it (DabPick.h).
#include "GeomInvariants.h"
#include "TestHarness.h"

#include "app/DabPick.h"
#include "core/BVH.h"
#include "core/Precision.h"
#include "core/Primitives.h"
#include "core/Sculpt.h"
#include "core/SculptKernel.h"

#include <glm/gtc/quaternion.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>

using namespace sf;

namespace {

constexpr int kSize = 512;
constexpr float kRadius = 0.2f, kFlat = 0.00075f * kRadius; // .05 px at a brush of 67

// Flat ground with a hair of noise (the same every run), turned this many degrees and, if turned, shifted off the axes.
Mesh ground(float noise, float degrees) {
    Mesh m = makePlane(600, 2.0f);
    const glm::vec3 n = m.normals[0];
    uint32_t seed = 12345;
    const glm::quat turn = glm::angleAxis(glm::radians(degrees), glm::normalize(glm::vec3(1.0f, 0.3f, 0.6f)));
    const glm::vec3 shift = degrees != 0.0f ? glm::vec3(0.137f, -0.291f, 0.453f) : glm::vec3(0.0f);
    for (glm::vec3& p : m.positions) {
        seed = seed * 1664525u + 1013904223u;
        p += n * (noise * kRadius * (float(seed >> 8) / float(1u << 23) - 1.0f));
        p = turn * p + shift;
    }
    m.recomputeAllNormals();
    return m;
}

// One stroke to and fro over the middle, one radius to each side, dabs .15 r apart. `seen`: told the farthest any point is from its start, after every dab.
template <class Seen> void scrub(Mesh& mesh, BrushType brush, bool invert, float strength, int dabs, glm::vec3 middle, glm::vec3 normal, const Seen& seen) {
    const glm::vec3 side = glm::normalize(glm::cross(normal, std::abs(normal.x) < 0.9f ? glm::vec3(1, 0, 0) : glm::vec3(0, 1, 0)));
    DabPickFrom f;
    f.camera.target = middle, f.camera.distance = 3.0f, f.camera.fovY = 0.5f, f.camera.aspect = 1.0f;
    f.camera.setOrientation(glm::quatLookAt(-normal, glm::cross(side, normal)));
    f.canvas = glm::vec4(0.0f, 0.0f, float(kSize), float(kSize)), f.worldRadius = kRadius;
    f.radiusPx = kRadius / f.camera.worldPerPixel(middle, float(kSize));
    const glm::mat4 see = f.camera.projection() * f.camera.view();
    BVH tree;
    tree.build(mesh);
    Sculptor by;
    CHECK(by.beginStroke(mesh, "Sculpt"));
    PickSmoother steady;
    glm::vec3 last(0.0f);
    int laid = 0;
    for (int i = 0; i < dabs; ++i) {
        const float gone = std::fmod(0.15f * float(i), 4.0f), t = (gone < 2.0f ? gone : 4.0f - gone) - 1.0f;
        const glm::vec4 c = see * glm::vec4(middle + side * (t * kRadius), 1.0f);
        f.x = (c.x / c.w * 0.5f + 0.5f) * kSize, f.y = (0.5f - c.y / c.w * 0.5f) * kSize;
        DabParams p;
        if (!pickDabAgain(f, [&](const glm::vec3& o, const glm::vec3& d, bool culling, RayHit& h) { return tree.raycast(mesh, o, d, h, culling); }, &steady, p)) continue;
        p.viewDir = -normal, p.strength = strength, p.invert = invert;
        p.strokeDelta = laid++ ? p.center - last : glm::vec3(0.0f), last = p.center;
        by.dab(mesh, tree, brush, p, Symmetry{false, false, false});
        seen(i + 1);
    }
    CHECK(laid == dabs);
    by.endStroke();
}

float farthest(const Mesh& a, const Mesh& b) {
    float most = 0.0f;
    for (size_t i = 0; i < a.positions.size(); ++i) most = std::max(most, glm::distance(a.positions[i], b.positions[i]));
    return most;
}

void staysFlat(BrushType brush, bool invert, float noise, float degrees, float strength) {
    const Mesh start = ground(noise, degrees);
    const glm::vec3 shift = degrees != 0.0f ? glm::vec3(0.137f, -0.291f, 0.453f) : glm::vec3(0.0f);
    const glm::vec3 n = glm::angleAxis(glm::radians(degrees), glm::normalize(glm::vec3(1.0f, 0.3f, 0.6f))) * makePlane(1, 2.0f).normals[0];
    Mesh m = start;
    float at600 = 0.0f, at2000 = 0.0f;
    scrub(m, brush, invert, strength, 2000, shift, n, [&](int k) {
        if (k == 600) at600 = farthest(m, start);
        if (k == 2000) at2000 = farthest(m, start);
    });
    std::printf("  %s%s I %.0f, noise %.0e r, turned %.0f: farthest %.5f r at 600 dabs, %.5f r at 2000\n", brush == BrushType::Trim ? "Trim" : "Flatten", invert ? " carved" : "",
                double(strength * 100.0f), double(noise), double(degrees), double(at600 / kRadius), double(at2000 / kRadius));
    std::fflush(stdout);
    CHECK(at600 <= kFlat);
    CHECK(at2000 <= kFlat);
}

} // namespace

TEST(flatten_carved_and_scrubbed_long_leaves_flat_ground_flat) {
    for (const float noise : {1e-4f, 1e-3f})
        for (const float strength : {0.5f, 1.0f}) staysFlat(BrushType::Flatten, true, noise, 0.0f, strength);
    for (const float degrees : {17.0f, 31.0f}) staysFlat(BrushType::Flatten, true, 1e-4f, degrees, 0.5f);
}

// Trim goes on down under a long scrub, but not by growing hairs: its plane stands .01 r (at Intensity 50) under the surface by design, so each
// pass cuts that much deeper, on perfectly flat ground as on ground with noise. The dead zone is not for it.
TEST(flatten_carve_beside_trim_cuts_by_its_own_plane_not_by_hairs) {
    for (const bool invert : {false, true}) {
        float deep[2] = {0.0f, 0.0f};
        for (int k = 0; k < 2; ++k) {
            const Mesh start = ground(k ? 1e-4f : 0.0f, 0.0f);
            Mesh m = start;
            scrub(m, BrushType::Trim, invert, 0.5f, 600, glm::vec3(0.0f), makePlane(1, 2.0f).normals[0], [](int) {});
            deep[k] = farthest(m, start) / kRadius;
        }
        std::printf("  Trim%s I 50, 600 dabs: farthest %.4f r on exactly flat ground, %.4f r with noise\n", invert ? " carved" : "", double(deep[0]), double(deep[1]));
        CHECK(deep[0] > 0.5f);
        CHECK(std::abs(deep[1] - deep[0]) < 0.25f * deep[0]);
    }
}

// The dead zone is a hair: nothing within kCarveNone r of the plane, all of the height from kCarveFull r, a ramp between (no ring), its slope what the normals take.
TEST(flatten_carve_dead_zone_is_a_smooth_hair) {
    const float r = 0.2f;
    float slope = -1.0f;
    CHECK(carveHeight(0.95f * kCarveNone * r, r, &slope) == 0.0f);
    CHECK(slope == 0.0f);
    const float out = 1.02f * kCarveFull * r;
    CHECK(carveHeight(out, r, &slope) == out);
    CHECK(slope == 1.0f);
    CHECK(carveHeight(-out, r) == -out);
    float before = 0.0f;
    for (int i = 0; i <= 80; ++i) {
        const float h = 1.3f * kCarveFull * float(i) / 80.0f * r, step = 1e-6f * r;
        const float y = carveHeight(h, r, &slope);
        CHECK(y >= before);
        CHECK(std::abs((carveHeight(h + step, r) - carveHeight(h - step, r)) / (2.0f * step) - slope) < 0.05f);
        before = y;
    }
}

// Real shape is still carved: a bump ten hairs high is pushed up, a ball keeps being worked.
TEST(flatten_carve_still_works_on_bumps_and_a_ball) {
    Mesh bumps = makePlane(600, 2.0f);
    const glm::vec3 n = bumps.normals[0];
    for (glm::vec3& p : bumps.positions) p += n * (0.05f * kRadius * std::sin(30.0f * p.x) * std::sin(30.0f * (std::abs(n.y) > 0.9f ? p.z : p.y)));
    bumps.recomputeAllNormals();
    Mesh m = bumps;
    scrub(m, BrushType::Flatten, true, 0.5f, 40, glm::vec3(0.0f), n, [](int) {});
    std::printf("  bumps .05 r high, 40 dabs: farthest %.4f r\n", double(farthest(m, bumps) / kRadius));
    CHECK(farthest(m, bumps) > 0.02f * kRadius);

    const Mesh ball = makeIcosphere(7);
    Mesh worked = ball;
    scrub(worked, BrushType::Flatten, true, 0.5f, 14, glm::vec3(0.0f, 0.0f, 1.0f), glm::vec3(0.0f, 0.0f, 1.0f), [](int) {});
    std::printf("  ball, 14 dabs: farthest %.4f r\n", double(farthest(worked, ball) / kRadius));
    CHECK(farthest(worked, ball) > 0.01f * kRadius);
}

// The promise on a dense curved mesh: the dead zone tears nothing. Carved on the 1.3M ball no triangle turns over or folds, and nothing moves
// away from the brush.
TEST(flatten_carve_invariant_no_fold_and_nothing_outside_on_a_dense_ball) {
    Mesh m = geom::denseSphereFixture().mesh;
    const std::vector<glm::vec3> before = m.positions;
    scrub(m, BrushType::Flatten, true, 0.5f, 14, glm::vec3(0.0f, 0.0f, 1.0f), glm::vec3(0.0f, 0.0f, 1.0f), [](int) {});
    CHECK(geom::maxMove(before, m) > 0.0f);
    CHECK(geom::nonFinite(m) == 0);
    CHECK(geom::flippedFaces(before, m) == 0);
    CHECK(geom::foldedFaces(before, m) == 0);
    CHECK(geom::maxMoveOutside(before, m, {glm::vec3(0.0f, 0.0f, 1.0f)}, 2.5f * kRadius) == 0.0f);
}
