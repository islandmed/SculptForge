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

TEST(view_figure_head_has_bold_features) {
    const Mesh head = makeViewFigureHead();
    CHECK(!head.triangles.empty() && head.triangles.size() <= kViewFigureTriangles);
    CHECK(head.normals.size() == head.positions.size());
    CHECK(allFinite(head) && indicesInRange(head));
    CHECK(reach(head) <= kViewFigureRadius);
    CHECK(reach(head) > 0.9f * kViewFigureRadius);
    // The face is +z. Depth of the surface at (x, y): the largest z among vertices near that spot.
    auto depthAt = [&](float x, float y, float tol) {
        float best = -10.0f;
        for (const glm::vec3& p : head.positions)
            if (std::abs(p.x - x) < tol && std::abs(p.y - y) < tol && p.z > 0.0f) best = std::max(best, p.z);
        return best;
    };
    const float cx = 0.0f;
    const float nose = depthAt(cx, 0.0f, 0.07f);   // the nose ridge
    const float cheek = depthAt(0.42f, 0.0f, 0.07f); // beside it
    const float brow = depthAt(0.28f, 0.42f, 0.06f);
    const float socket = depthAt(0.28f, 0.16f, 0.06f);
    CHECK(nose > cheek + 0.15f);  // a nose that sticks out: it is what makes a face read at 70 px
    CHECK(brow > socket + 0.05f); // eyes set back under the brow
    // The face is wider than the ears' bump makes it look: the silhouette from the front is an oval, taller than wide.
    float minX = 10.0f, maxX = -10.0f, minY = 10.0f, maxY = -10.0f;
    for (const glm::vec3& p : head.positions) {
        minX = std::min(minX, p.x); maxX = std::max(maxX, p.x);
        minY = std::min(minY, p.y); maxY = std::max(maxY, p.y);
    }
    CHECK(maxY - minY > 1.15f * (maxX - minX));
    // Symmetric left to right.
    CHECK(std::abs(minX + maxX) < 0.02f);
    // Not the benchmark head and not the skull.
    CHECK(makeViewFigureSkull().positions != head.positions);
}

TEST(view_figure_anvil_shape) {
    const Mesh anvil = makeViewFigureAnvil();
    CHECK(!anvil.triangles.empty() && anvil.triangles.size() <= kViewFigureTriangles);
    CHECK(anvil.normals.size() == anvil.positions.size());
    CHECK(allFinite(anvil) && indicesInRange(anvil));
    CHECK(reach(anvil) <= kViewFigureRadius);
    // In its own frame (the turn that points the horn at the viewer undone): the horn along +x.
    const float yaw = glm::radians(-kViewFigureAnvilYawDeg), cs = std::cos(yaw), sn = std::sin(yaw);
    std::vector<glm::vec3> own;
    for (const glm::vec3& p : anvil.positions) own.emplace_back(p.x * cs + p.z * sn, p.y, -p.x * sn + p.z * cs);
    float minX = 10.0f, maxX = -10.0f, minY = 10.0f, maxY = -10.0f, minZ = 10.0f, maxZ = -10.0f;
    for (const glm::vec3& p : own) {
        minX = std::min(minX, p.x); maxX = std::max(maxX, p.x);
        minY = std::min(minY, p.y); maxY = std::max(maxY, p.y);
        minZ = std::min(minZ, p.z); maxZ = std::max(maxZ, p.z);
    }
    CHECK((maxX - minX) > 1.6f * (maxY - minY)); // long, low
    CHECK((maxX - minX) > 1.6f * (maxZ - minZ)); // and narrow
    // The waist is narrower than the foot and the top: slice the width at three heights.
    auto width = [&](float y) {
        float lo = 10.0f, hi = -10.0f;
        for (const glm::vec3& p : own)
            if (std::abs(p.y - y) < 0.03f) { lo = std::min(lo, p.x); hi = std::max(hi, p.x); }
        return hi - lo;
    };
    const float h = maxY - minY;
    const float foot = width(minY + 0.04f * h), waist = width(minY + 0.40f * h), top = width(minY + 0.80f * h);
    CHECK(waist < 0.75f * foot);
    CHECK(waist < 0.6f * top);
    // The horn is on +x: its end is thin (in height and width), the heel's end on -x is the body's full size.
    auto sizeNear = [&](float x, bool height) {
        float lo = 10.0f, hi = -10.0f;
        for (const glm::vec3& p : own)
            if (std::abs(p.x - x) < 0.04f) { lo = std::min(lo, height ? p.y : p.z); hi = std::max(hi, height ? p.y : p.z); }
        return hi - lo;
    };
    CHECK(sizeNear(maxX - 0.03f, true) < 0.7f * sizeNear(minX + 0.03f, true));
    CHECK(sizeNear(maxX - 0.03f, false) < 0.7f * sizeNear(minX + 0.03f, false));
    // The horn is the front: the point farthest toward the viewer (+z) is on the horn, in its thin half.
    size_t front = 0;
    for (size_t i = 0; i < anvil.positions.size(); ++i)
        if (anvil.positions[i].z > anvil.positions[front].z) front = i;
    CHECK(own[front].x > 0.5f * maxX);
}

TEST(view_figure_light_is_directional_and_never_flat) {
    // Facing the light is brighter than facing away; the rim adds light at the grazing edge; never black, never white.
    const float lit = viewFigureLight(glm::normalize(glm::vec3(-0.58f, 0.62f, 0.45f)));
    const float away = viewFigureLight(glm::normalize(glm::vec3(0.6f, -0.6f, 0.3f)));
    const float flat = viewFigureLight(glm::vec3(0.0f, 0.0f, 1.0f));
    const float grazing = viewFigureLight(glm::normalize(glm::vec3(0.6f, -0.6f, 0.0f)));
    CHECK(lit > flat + 0.08f);
    CHECK(flat > away);
    CHECK(grazing > away); // the rim: the edge facing away from the light still separates from the background
    float lo = 1.0f, hi = 0.0f;
    for (float yaw = 0.0f; yaw < 6.28f; yaw += 0.3f)
        for (float pitch = -1.5f; pitch <= 1.5f; pitch += 0.3f) {
            const float v = viewFigureLight(glm::vec3(std::cos(pitch) * std::sin(yaw), std::sin(pitch), std::cos(pitch) * std::cos(yaw)));
            CHECK(std::isfinite(v) && v >= 0.0f && v <= 1.0f);
            lo = std::min(lo, v); hi = std::max(hi, v);
        }
    CHECK(lo >= 0.05f);
    CHECK(hi - lo > 0.5f); // contrast enough to read form at a glance
    CHECK(std::isfinite(viewFigureLight(glm::vec3(0.0f)))); // a zero normal does not blow up
}

TEST(view_figure_look_hollows_and_neighbours) {
    const Mesh head = makeViewFigureHead();
    const ViewFigureLook look = makeViewFigureLook(head);
    CHECK(look.cavity.size() == head.positions.size());
    CHECK(look.across.size() == head.triangles.size());
    // A closed surface: every triangle has all three neighbours, and the relation is mutual.
    bool closed = true, mutual = true;
    for (size_t t = 0; t < head.triangles.size(); ++t)
        for (int e = 0; e < 3; ++e) {
            const int32_t o = look.across[t][size_t(e)];
            if (o < 0) { closed = false; continue; }
            bool back = false;
            for (int k = 0; k < 3; ++k) back = back || look.across[size_t(o)][size_t(k)] == int32_t(t);
            mutual = mutual && back;
        }
    CHECK(closed);
    CHECK(mutual);
    // Eye sockets are hollows, the nose ridge is not.
    auto cavityNear = [&](float x, float y) {
        float best = 0.0f;
        for (size_t v = 0; v < head.positions.size(); ++v) {
            const glm::vec3& p = head.positions[v];
            if (p.z > 0.0f && std::abs(p.x - x) < 0.08f && std::abs(p.y - y) < 0.08f) best = std::max(best, look.cavity[v]);
        }
        return best;
    };
    CHECK(cavityNear(0.28f, 0.16f) > 0.2f);
    CHECK(cavityNear(0.0f, 0.0f) < 0.05f);
    for (float c : look.cavity) CHECK(c >= 0.0f && c <= 1.0f);

    // An unwelded copy (every triangle with its own vertices) gets the same neighbours: seams are not edges.
    Mesh split;
    for (const glm::uvec3& t : head.triangles) {
        const uint32_t base = uint32_t(split.positions.size());
        for (int i = 0; i < 3; ++i) split.positions.push_back(head.positions[t[i]]);
        split.triangles.push_back({base, base + 1, base + 2});
    }
    split.recomputeAllNormals();
    const ViewFigureLook look2 = makeViewFigureLook(split);
    for (size_t t = 0; t < split.triangles.size(); ++t)
        for (int e = 0; e < 3; ++e) CHECK(look2.across[t][size_t(e)] >= 0);

    // Empty and tiny meshes do not crash.
    CHECK(makeViewFigureLook(Mesh()).across.empty());
}
