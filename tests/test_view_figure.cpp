// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The View Figure's shapes (core/ViewFigure.h): the built-in skull, and any model decimated to a bounded size and fitted
// to the figure's radius.
#include "TestHarness.h"

#include "core/Benchmark.h"
#include "core/Primitives.h"
#include "core/ViewFigure.h"

#include <algorithm>
#include <cmath>

using namespace sf;

namespace {
float reach(const Mesh& m) {
    float r = 0.0f;
    for (const glm::vec3& p : m.positions) r = std::max(r, glm::length(p));
    return r;
}
bool allFinite(const Mesh& m) {
    for (const glm::vec3& p : m.positions)
        if (!std::isfinite(p.x) || !std::isfinite(p.y) || !std::isfinite(p.z)) return false;
    return true;
}
bool indicesInRange(const Mesh& m) {
    for (const glm::uvec3& t : m.triangles)
        for (int c = 0; c < 3; ++c)
            if (t[c] >= m.positions.size()) return false;
    return true;
}
} // namespace

TEST(view_figure_skull_is_bounded_and_not_the_head) {
    const Mesh skull = makeViewFigureSkull();
    CHECK(!skull.triangles.empty());
    CHECK(skull.triangles.size() <= kViewFigureTriangles);
    CHECK(skull.normals.size() == skull.positions.size());
    CHECK(allFinite(skull) && indicesInRange(skull));
    CHECK(reach(skull) <= kViewFigureRadius);
    CHECK(reach(skull) > 0.6f * kViewFigureRadius);
    // Not the default head: the same triangle count budget, a different shape.
    const Mesh head = makeBenchHead(3000);
    float diff = 0.0f;
    for (size_t i = 0; i < std::min(head.positions.size(), skull.positions.size()); ++i)
        diff = std::max(diff, glm::length(head.positions[i] - skull.positions[i]));
    CHECK(diff > 0.1f);
    // Eye sockets: the face (+z) at eye height is much deeper than the brow above it.
    float brow = -10.0f, socket = 10.0f;
    for (const glm::vec3& p : skull.positions) {
        if (std::abs(p.x - 0.34f * 0.8f) < 0.06f && p.z > 0.0f) {
            if (p.y > 0.30f && p.y < 0.40f) brow = std::max(brow, p.z);
            if (p.y > 0.02f && p.y < 0.12f) socket = std::min(socket, p.z);
        }
    }
    CHECK(brow > socket + 0.1f);
}

TEST(view_figure_custom_mesh_decimation_bound) {
    // A dense model comes out within the bound, centred, fitted to the figure's radius, and still a closed-looking shape.
    Mesh big = makeIcosphere(6, 40.0f); // 81920 triangles, far from the origin's scale
    for (glm::vec3& p : big.positions) p += glm::vec3(100.0f, -20.0f, 5.0f);
    const Mesh fig = makeViewFigureFromMesh(big);
    CHECK(!fig.triangles.empty());
    CHECK(fig.triangles.size() <= kViewFigureTriangles);
    CHECK(fig.triangles.size() > kViewFigureTriangles / 4); // not collapsed to nothing
    CHECK(allFinite(fig) && indicesInRange(fig));
    CHECK(fig.normals.size() == fig.positions.size());
    CHECK(std::abs(reach(fig) - kViewFigureRadius * 0.96f) < 0.02f);
    glm::vec3 mean(0.0f);
    for (const glm::vec3& p : fig.positions) mean += p;
    mean /= float(fig.positions.size());
    CHECK(glm::length(mean) < 0.1f);

    // A model past the clustering threshold (hundreds of thousands of triangles) also lands within the bound.
    Mesh huge = makeIcosphere(8, 3.0f); // 1.3M triangles
    const Mesh fig2 = makeViewFigureFromMesh(huge);
    CHECK(!fig2.triangles.empty() && fig2.triangles.size() <= kViewFigureTriangles);
    CHECK(allFinite(fig2) && indicesInRange(fig2));
    CHECK(std::abs(reach(fig2) - kViewFigureRadius * 0.96f) < 0.05f);

    // A small model is kept as it is (only centred and scaled).
    const Mesh small = makeIcosphere(2, 1.0f);
    const Mesh fig3 = makeViewFigureFromMesh(small);
    CHECK(fig3.triangles.size() == small.triangles.size());
}

TEST(view_figure_custom_mesh_degenerate_sources) {
    CHECK(makeViewFigureFromMesh(Mesh()).triangles.empty());
    Mesh dot; // every vertex in one place: nothing to fit
    dot.positions = {glm::vec3(1.0f), glm::vec3(1.0f), glm::vec3(1.0f)};
    dot.triangles = {glm::uvec3(0, 1, 2)};
    CHECK(makeViewFigureFromMesh(dot).triangles.empty());
}
