// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Smooth Face Group Borders (core/Deform.h smoothGroupBordersActivePart, the smooth_group_borders command; tysoares on
// Discord): the brush's border rule over every border at once, sliding along the surface (no shrinking), mask and
// symmetry respected, one undo step. Measured on a curved mesh, where a tangent-plane move alone would leave the surface.
#include "TestHarness.h"

#include "GeomInvariants.h"
#include "core/Commands.h"
#include "core/Deform.h"
#include "core/Primitives.h"
#include "core/Sculpt.h"

#include <algorithm>
#include <chrono>
#include <cmath>

using namespace sf;
using glm::vec3;

namespace {

// A sphere (radius 1) whose upper half is group 1 along a staircase border (mirror-symmetric in X).
Document staircaseSphere(int level = 6) {
    Document d = makeDoc(makeIcosphere(level, 1.0f));
    Mesh& m = d.mesh;
    std::vector<uint32_t>& groups = m.ensureFaceGroups();
    for (uint32_t t = 0; t < m.triangleCount(); ++t) {
        const glm::uvec3 tr = m.triangles[t];
        const vec3 c = (m.positions[tr.x] + m.positions[tr.y] + m.positions[tr.z]) / 3.0f;
        const float step = (int(std::floor(std::abs(c.x) * 14.0f)) & 1) ? 0.04f : 0.0f;
        groups[t] = c.y > step ? 1u : 0u;
    }
    return d;
}

double borderLength(const Mesh& m) {
    double len = 0.0;
    for (uint32_t v = 0; v < m.vertexCount(); ++v) {
        uint32_t nb[3];
        const int c = groupBorderNeighbours(m, v, nb);
        if (c == 2)
            for (int k = 0; k < 2; ++k)
                if (nb[k] > v) len += glm::distance(m.positions[v], m.positions[nb[k]]);
    }
    return len;
}

} // namespace

TEST(smooth_group_borders_straightens_and_stays_on_the_surface) {
    Document d = staircaseSphere();
    const Mesh& m = d.mesh;
    const std::vector<vec3> before = m.positions;
    const double lengthBefore = borderLength(m);
    GroupBorderOptions o;
    o.strength = 60.0f;
    o.iterations = 20;
    std::string err;
    const size_t moved = smoothGroupBordersActivePart(d, o, err);
    std::printf("group borders: moved %zu, border length %.4f -> %.4f\n", moved, lengthBefore, borderLength(m));
    CHECK(moved > 50);
    CHECK(borderLength(m) < 0.85 * lengthBefore); // a cleaner curve
    float off = 0.0f;
    for (uint32_t v = 0; v < m.vertexCount(); ++v) {
        off = std::max(off, std::abs(glm::length(m.positions[v]) - 1.0f));
        if (m.positions[v] == before[v]) continue;
        uint32_t nb[3];
        CHECK(groupBorderNeighbours(m, v, nb) == 2); // only border vertices move
    }
    const float edge = geom::meanEdge(m);
    std::printf("group borders: worst distance off the sphere %.6f (edge %.4f)\n", off, edge);
    CHECK(off < 0.06f * edge); // slid along the surface: nothing sank (a tangent step alone leaves it, then pulls back in)
    CHECK(geom::nonFinite(m) == 0);
    CHECK(geom::flippedFaces(before, m) == 0);
    // One undo step puts it all back.
    CHECK(d.undo.undoCount() == 1);
    CHECK(d.undo.undo(d.mesh, d.bvh));
    CHECK(d.mesh.positions == before);
}

TEST(smooth_group_borders_strength_and_iterations_scale) {
    const double start = borderLength(staircaseSphere().mesh);
    auto after = [&](float strength, int iterations) {
        Document d = staircaseSphere();
        GroupBorderOptions o;
        o.strength = strength;
        o.iterations = iterations;
        std::string err;
        CHECK(smoothGroupBordersActivePart(d, o, err) > 0);
        return borderLength(d.mesh);
    };
    const double gentle = after(20.0f, 3), more = after(20.0f, 30), strong = after(100.0f, 30);
    std::printf("group borders: %.4f gentle, %.4f more passes, %.4f strong (from %.4f)\n", gentle, more, strong, start);
    CHECK(gentle < start);
    CHECK(more < gentle);
    CHECK(strong < gentle); // (a stronger step can be held back where it would fold a triangle, so no strict order against `more`)
}

TEST(smooth_group_borders_mask_symmetry_and_no_groups) {
    Document d = staircaseSphere();
    Mesh& m = d.mesh;
    const std::vector<vec3> before = m.positions;
    // Mask every vertex with x > 0.05: the border there stays, the other half smooths.
    std::vector<float>& mask = m.ensureMask();
    for (uint32_t v = 0; v < m.vertexCount(); ++v) mask[v] = m.positions[v].x > 0.05f ? 1.0f : 0.0f;
    GroupBorderOptions o;
    o.iterations = 15;
    o.symmetryAxes = DeformX;
    std::string err;
    CHECK(smoothGroupBordersActivePart(d, o, err) > 0);
    size_t movedFree = 0;
    for (uint32_t v = 0; v < m.vertexCount(); ++v) {
        if (m.positions[v].x > 0.05f) CHECK(m.positions[v] == before[v]);
        else if (m.positions[v] != before[v]) ++movedFree;
        if (std::abs(before[v].x) < 1e-5f) CHECK(m.positions[v].x == before[v].x); // on the mirror plane: stays on it
    }
    CHECK(movedFree > 20);
    // Unmasked, the two sides stay mirror images.
    Document e = staircaseSphere();
    GroupBorderOptions all;
    all.symmetryAxes = DeformX;
    CHECK(smoothGroupBordersActivePart(e, all, err) > 0);
    const std::vector<uint32_t> map = geom::mirrorMapX(e.mesh, 1e-4f);
    const float asym = geom::symmetryError(e.mesh, map);
    std::printf("group borders: mirror error %.7f\n", asym);
    CHECK(asym < 1e-3f * geom::meanEdge(e.mesh));
    // No face groups, or no borders: an error, nothing recorded.
    Document plain = makeDoc(makeIcosphere(3, 1.0f));
    CommandRegistry reg;
    const size_t steps = plain.undo.undoCount();
    CHECK(!reg.execute(plain, "smooth_group_borders").ok);
    plain.mesh.ensureFaceGroups(); // one group: no borders
    CHECK(!reg.execute(plain, "smooth_group_borders").ok);
    CHECK(plain.undo.undoCount() == steps);
}

TEST(smooth_group_borders_command_and_speed) {
    CommandRegistry reg;
    Document d = staircaseSphere();
    const double start = borderLength(d.mesh);
    const CommandResult r = reg.execute(d, "smooth_group_borders", {{"strength", 50.0}, {"iterations", 10.0}, {"symmetry", std::string("x")}});
    CHECK(r.ok);
    CHECK(borderLength(d.mesh) < start);
    // 1.3M triangles with a border all round: well under a second of work on top of the surface BVH build.
    Document big = staircaseSphere(8);
    const auto t0 = std::chrono::steady_clock::now();
    GroupBorderOptions o;
    std::string err;
    CHECK(smoothGroupBordersActivePart(big, o, err) > 0);
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    std::printf("group borders: %zu triangles in %.0f ms\n", big.mesh.triangleCount(), ms);
    CHECK(ms < timeLimit(5000.0));
}
