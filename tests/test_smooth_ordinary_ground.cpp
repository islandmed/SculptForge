// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The dense-mesh Smooth takes the mesh's ring step only where its grid has too little to go on (a spike, a thin shell). On
// ordinary ground it must move the surface exactly as the grid's step alone does (Sculptor::smoothRing off). The first version
// of the ring step judged "too little" from the edge length, which on the uneven triangles of a scan fired on nine vertices in
// ten and left Smooth at little more than half its strength; a narrow fold on a solid Part, where opposite walls share a cell,
// must not take it either.
#include "TestHarness.h"

#include "core/Primitives.h"
#include "core/Sculpt.h"

#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <random>

using namespace sf;

namespace {

// A dense sphere with a scan's kind of triangles: every vertex slid along the surface by up to 0.35 of an edge (long, short and
// thin ones side by side), and a little off it, for Smooth to take away.
Mesh unevenSphere() {
    Mesh m = makeIcosphere(7); // (163k vertices, edge 0.0087 on radius 1: well under the dense step's 0.0173)
    m.recomputeAllNormals();
    const float edge = glm::distance(m.positions[0], m.positions[m.neighbors(0)[0]]);
    std::mt19937 rng(7);
    const auto rnd = [&] { return float(rng() % 20001) / 10000.0f - 1.0f; };
    for (size_t v = 0; v < m.vertexCount(); ++v) {
        const glm::vec3 n = m.normals[v];
        glm::vec3 slide(rnd(), rnd(), rnd());
        slide -= n * glm::dot(slide, n);
        m.positions[v] += slide * (0.25f * edge) + n * (rnd() * 0.15f * edge);
    }
    m.recomputeAllNormals();
    return m;
}

// A solid sphere with a slot round its equator, one cell wide and six deep, its walls facing each other: a surface of revolution
// with the rings spaced evenly along the profile, so no triangle is stretched.
Mesh groovedSphere() {
    constexpr float step = 0.0087f, half = 0.0075f, depth = 0.08f;
    std::vector<glm::vec2> profile; // (distance from the axis, height), from the south pole to the north
    const auto line = [&](glm::vec2 a, glm::vec2 b) {
        const int n = std::max(1, int(std::lround(glm::distance(a, b) / step)));
        for (int i = 0; i < n; ++i) profile.push_back(glm::mix(a, b, float(i) / float(n)));
    };
    const float lip = std::asin(half), pole = glm::half_pi<float>();
    const auto arc = [&](float from, float to) {
        const int n = int(std::lround((to - from) / step));
        for (int i = 0; i < n; ++i) {
            const float t = glm::mix(from, to, float(i) / float(n));
            profile.push_back({std::cos(t), std::sin(t)});
        }
    };
    const float r = std::cos(lip);
    arc(-pole + step, -lip);
    line({r, -half}, {r - depth, -half});
    line({r - depth, -half}, {r - depth, half});
    line({r - depth, half}, {r, half});
    arc(lip, pole);
    const uint32_t around = 720, rings = uint32_t(profile.size());
    Mesh m;
    for (const glm::vec2& q : profile)
        for (uint32_t k = 0; k < around; ++k) {
            const float a = glm::two_pi<float>() * float(k) / float(around);
            m.positions.push_back({q.x * std::sin(a), q.y, q.x * std::cos(a)});
        }
    const uint32_t south = rings * around, north = south + 1;
    m.positions.push_back({0, -1, 0});
    m.positions.push_back({0, 1, 0});
    for (uint32_t k = 0; k < around; ++k) {
        const uint32_t l = (k + 1) % around;
        for (uint32_t j = 0; j + 1 < rings; ++j) {
            const uint32_t a = j * around + k, b = j * around + l, c = a + around, d = b + around;
            m.triangles.push_back({a, b, d});
            m.triangles.push_back({a, d, c});
        }
        m.triangles.push_back({south, l, k});
        m.triangles.push_back({north, (rings - 1) * around + k, (rings - 1) * around + l});
    }
    m.rebuildTopology();
    m.recomputeAllNormals();
    return m;
}

struct Stroke {
    std::vector<glm::vec3> after;
    double meanMove = 0.0;
};

Stroke smooth(const Mesh& start, bool ring, bool keepVolume) {
    Document d;
    d.replaceMeshUndoable(Mesh(start), "Sculpt", true);
    d.mesh.recomputeAllNormals();
    d.bvh.build(d.mesh);
    d.sculptor.smoothRing = ring;
    d.sculptor.beginStroke(d.mesh, "Smooth");
    for (int k = 0; k <= 10; ++k) {
        DabParams p;
        p.center = glm::normalize(glm::vec3(-0.3f + 0.06f * float(k), 0.02f, 1.0f));
        p.viewDir = {0, 0, -1};
        p.radius = 0.25f;
        p.strength = 0.5f;
        p.keepVolume = keepVolume;
        d.sculptor.dab(d.mesh, d.bvh, BrushType::Smooth, p, Symmetry{false, false, false});
    }
    d.sculptor.endStroke();
    Stroke s;
    s.after = d.mesh.positions;
    size_t moved = 0;
    for (size_t v = 0; v < s.after.size(); ++v) {
        const float w = glm::distance(start.positions[v], s.after[v]);
        if (w > 0.0f) s.meanMove += w, ++moved;
    }
    s.meanMove /= double(std::max<size_t>(moved, 1));
    return s;
}

} // namespace

TEST(smooth_invariant_ordinary_ground_moves_as_the_grid_step_alone) {
    const struct { const char* name; Mesh mesh; } cases[] = {{"uneven triangles", unevenSphere()}, {"solid with a slot", groovedSphere()}};
    for (const auto& c : cases)
        for (bool keepVolume : {false, true}) {
            const Stroke grid = smooth(c.mesh, false, keepVolume), now = smooth(c.mesh, true, keepVolume);
            double worst = 0.0;
            for (size_t v = 0; v < grid.after.size(); ++v) worst = std::max(worst, double(glm::distance(grid.after[v], now.after[v])));
            std::printf("%s, keep volume %d: mean move %.3g (grid alone %.3g), worst difference %.3g\n", c.name, int(keepVolume),
                        now.meanMove, grid.meanMove, worst);
            CHECK(grid.meanMove > 0.0);
            // Half a percent of strength is far below what a hand can tell; no single vertex off by more than a tenth of a
            // typical move (a straggler on the rim of the slot at most).
            CHECK(std::abs(now.meanMove / grid.meanMove - 1.0) < 0.005);
            CHECK(worst < 0.1 * grid.meanMove);
        }
}
