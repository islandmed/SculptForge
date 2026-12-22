// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Fill Holes (#103): holes in a sphere, an open hemisphere, a plane, the size filter, attributes and undo.
#include "TestHarness.h"

#include "core/CloseHoles.h"
#include "core/Commands.h"
#include "core/Cut.h"
#include "core/MeshCheck.h"
#include "core/Primitives.h"

#include <chrono>
#include <cmath>
#include <cstdio>

using namespace sf;

namespace {

const CommandRegistry& registry() {
    static CommandRegistry r;
    return r;
}

double volume(const Mesh& m) {
    double v = 0.0;
    for (const glm::uvec3& t : m.triangles)
        v += glm::dot(glm::dvec3(m.positions[t.x]), glm::cross(glm::dvec3(m.positions[t.y]), glm::dvec3(m.positions[t.z])));
    return v / 6.0;
}

// Removes the triangles whose centre `drop` picks (their vertices stay, unused).
template <class F>
Mesh withHoles(Mesh m, F drop) {
    std::vector<glm::uvec3> kept;
    for (const glm::uvec3& t : m.triangles)
        if (!drop((m.positions[t.x] + m.positions[t.y] + m.positions[t.z]) / 3.0f)) kept.push_back(t);
    m.triangles = kept;
    m.rebuildTopology();
    m.recomputeAllNormals();
    return m;
}

double meanEdge(const Mesh& m, size_t fromTriangle) {
    double sum = 0.0;
    size_t n = 0;
    for (size_t t = fromTriangle; t < m.triangleCount(); ++t)
        for (int k = 0; k < 3; ++k) {
            sum += glm::length(m.positions[m.triangles[t][k]] - m.positions[m.triangles[t][(k + 1) % 3]]);
            ++n;
        }
    return n ? sum / double(n) : 0.0;
}

} // namespace

TEST(close_holes_two_holes_in_a_sphere) {
    const Mesh sphere = makeIcosphere(4);
    const double v0 = volume(sphere);
    Mesh open = withHoles(sphere, [](glm::vec3 c) { return c.z > 0.85f || c.x < -0.9f; });
    CHECK(!isWatertight(open));
    CHECK(boundaryLoops(open).size() == 2);
    const size_t t0 = open.triangleCount();
    Document d = makeDoc(open);
    const CommandResult r = registry().execute(d, "close_holes");
    CHECK(r.ok);
    CHECK(r.message.find("closed 2 holes") != std::string::npos);
    CHECK(isWatertight(d.mesh));
    CHECK(boundaryLoops(d.mesh).empty());
    // The rest of the Part is untouched, and the caps continue the sphere's curvature (round, not flat).
    for (size_t t = 0; t < t0; ++t) CHECK(d.mesh.triangles[t] == open.triangles[t]);
    for (size_t v = 0; v < open.vertexCount(); ++v) CHECK(d.mesh.positions[v] == open.positions[v]);
    const double v1 = volume(d.mesh);
    CHECK(std::abs(v1 - v0) < 0.005 * v0);
    float worst = 0.0f;
    for (size_t v = open.vertexCount(); v < d.mesh.vertexCount(); ++v) worst = std::max(worst, std::abs(glm::length(d.mesh.positions[v]) - 1.0f));
    CHECK(worst < 0.03f); // (within 3% of the radius over a hole 60 degrees across)
    // The patches are as dense as the sphere around them.
    const double around = meanEdge(open, 0), patch = meanEdge(d.mesh, t0);
    CHECK(patch > 0.6 * around && patch < 1.5 * around);
    // Each patch is its own new face group.
    CHECK(d.mesh.hasFaceGroups());
    CHECK(d.mesh.facegroupAt(0) == 0 && d.mesh.facegroupAt(uint32_t(d.mesh.triangleCount() - 1)) == 1);
    // Undo brings the holes back; a second Fill Holes finds none.
    CHECK(registry().execute(d, "undo").ok);
    CHECK(d.mesh.triangleCount() == t0);
    CHECK(registry().execute(d, "redo").ok);
    const CommandResult again = registry().execute(d, "close_holes");
    CHECK(again.ok && again.message.find("no holes") != std::string::npos);
}

TEST(close_holes_open_hemisphere_and_plane) {
    // The open bottom of a hemisphere: one big loop, capped watertight and rounded on (towards the full sphere).
    Mesh half = withHoles(makeIcosphere(4), [](glm::vec3 c) { return c.y < 0.0f; });
    CHECK(boundaryLoops(half).size() == 1);
    CloseHolesStats s;
    std::string error;
    Mesh m = half;
    CHECK(closeHoles(m, {}, s, error));
    CHECK(s.holes == 1 && s.filled == 1 && s.triangles > 50);
    CHECK(isWatertight(m));
    float lowest = 0.0f;
    for (size_t v = half.vertexCount(); v < m.vertexCount(); ++v) {
        CHECK(m.positions[v].y < 0.05f && m.positions[v].y > -1.1f);
        lowest = std::min(lowest, m.positions[v].y);
    }
    CHECK(lowest < -0.3f);
    // Without refining: only the loop's own vertices (an ear-clipped polygon, n - 2 triangles).
    m = half;
    CloseHolesOptions plain;
    plain.refine = false;
    CHECK(closeHoles(m, plain, s, error));
    CHECK(m.vertexCount() == half.vertexCount());
    CHECK(s.triangles == boundaryLoops(half)[0].size() - 2);
    CHECK(isWatertight(m));
    // A plane: its rim is the hole, capped on the back.
    Mesh plane = makePlane(8);
    m = plane;
    CHECK(closeHoles(m, {}, s, error));
    CHECK(s.filled == 1 && isWatertight(m));
}

TEST(close_holes_size_filter_and_attributes) {
    Mesh open = withHoles(makeIcosphere(4), [](glm::vec3 c) { return c.z > 0.97f || c.y < -0.3f; });
    const std::vector<std::vector<uint32_t>> loops = boundaryLoops(open);
    CHECK(loops.size() == 2);
    const size_t small = std::min(loops[0].size(), loops[1].size());
    open.ensureMask(0.5f);
    open.ensureColors(glm::vec3(0.2f, 0.4f, 0.6f));
    open.ensureFaceGroups(7);
    open.uvs.assign(open.triangleCount() * 3, glm::vec2(0.25f));
    Document d = makeDoc(open);
    const CommandResult r = registry().execute(d, "close_holes", {{"max_edges", double(small)}});
    CHECK(r.ok);
    CHECK(r.message.find("closed 1 hole") != std::string::npos && r.message.find("left 1 bigger one") != std::string::npos);
    CHECK(boundaryLoops(d.mesh).size() == 1);
    const Mesh& m = d.mesh;
    CHECK(m.mask.size() == m.vertexCount() && m.colors.size() == m.vertexCount());
    CHECK(m.facegroups.size() == m.triangleCount() && m.uvs.size() == m.triangleCount() * 3);
    CHECK(m.facegroupAt(uint32_t(m.triangleCount() - 1)) == 8);
    CHECK(m.mask.back() == 0.0f);
    CHECK(glm::length(m.colors.back() - glm::vec3(0.2f, 0.4f, 0.6f)) < 1e-4f);
    // Forge Spheres and empty Parts are refused.
    Document empty = makeDoc(Mesh());
    CHECK(!registry().execute(empty, "close_holes").ok);
}

TEST(close_holes_big_hole_is_quick) {
    // A dense hemisphere's open bottom (a loop of hundreds of edges: the fan path) closes round in well under a second.
    Mesh half = withHoles(makeIcosphere(6), [](glm::vec3 c) { return c.y < 0.0f; });
    const size_t loop = boundaryLoops(half)[0].size();
    CHECK(loop > 300);
    CloseHolesStats s;
    std::string error;
    const auto start = std::chrono::steady_clock::now();
    CHECK(closeHoles(half, {}, s, error));
    const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    std::printf("  fill holes: %zu-edge loop, %zu triangles in %.0f ms\n", loop, s.triangles, seconds * 1000.0);
    CHECK(seconds < sf::test::timeLimit(1.5));
    CHECK(isWatertight(half));
    float lowest = 0.0f;
    for (const glm::vec3& p : half.positions) lowest = std::min(lowest, p.y);
    CHECK(lowest < -0.5f);
}

namespace {

// A torn shell like a face made from an image: the front half of a sphere with the borders of random cells cut out
// (thin shredded gaps that pinch vertices together) and a few triangles doubled (edges with three triangles).
Mesh shreddedShell(int subdiv, int cells, int doubled) {
    Mesh m = withHoles(makeIcosphere(subdiv), [](glm::vec3 c) { return c.z < 0.0f; });
    std::vector<glm::vec3> seeds;
    uint32_t s = 12345u;
    auto rnd = [&s] { s = s * 1664525u + 1013904223u; return float(s >> 8) / float(1 << 24); };
    for (int i = 0; i < cells; ++i) {
        glm::vec3 p(rnd() * 2.0f - 1.0f, rnd() * 2.0f - 1.0f, rnd());
        seeds.push_back(glm::normalize(p));
    }
    m = withHoles(m, [&](glm::vec3 c) {
        float d1 = 9.0f, d2 = 9.0f;
        for (const glm::vec3& p : seeds) {
            const float d = glm::length(c - p);
            if (d < d1) d2 = d1, d1 = d;
            else if (d < d2) d2 = d;
        }
        return d2 - d1 < 0.04f;
    });
    const size_t n = m.triangleCount();
    for (int i = 0; i < doubled && n; ++i) m.triangles.push_back(m.triangles[(size_t(i) * 7919u) % n]);
    m.rebuildTopology();
    m.recomputeAllNormals();
    return m;
}

} // namespace

TEST(close_holes_shredded_shell_reports_every_hole) {
    for (int doubled : {0, 40}) {
        Mesh open = shreddedShell(5, 30, doubled);
        CloseHolesStats s;
        std::string error;
        Mesh m = open;
        const size_t loops = boundaryLoops(open).size();
        CHECK(closeHoles(m, {}, s, error));
        std::printf("  shredded (doubled %d): %zu tris, %zu loops, filled %zu skipped %zu\n", doubled, open.triangleCount(), loops, s.filled, s.skipped);
        CHECK(loops > 5);
        CHECK(s.holes == loops);
        Document d = makeDoc(open);
        const CommandResult r = registry().execute(d, "close_holes");
        std::printf("  %s\n", r.message.c_str());
        CHECK(r.message.find("no holes") == std::string::npos);
    }
}

TEST(close_holes_mixed_winding_shell_still_finds_holes) {
    // A shell made from an image has triangles wound the other way here and there (the pits the check reports). The
    // boundary walk must not lose a hole to them: 0.15.5 said "the Part has no holes" on such a Part (Fenix).
    Mesh open = shreddedShell(5, 30, 0);
    const size_t clean = boundaryLoops(open).size();
    CHECK(clean > 5);
    uint32_t s = 99u;
    for (glm::uvec3& t : open.triangles) {
        s = s * 1664525u + 1013904223u;
        if ((s >> 24) < 40u) std::swap(t.y, t.z); // about 1 in 6
    }
    open.rebuildTopology();
    open.recomputeAllNormals();
    const std::vector<std::vector<uint32_t>> loops = boundaryLoops(open);
    std::printf("  mixed winding: %zu loops (clean %zu)\n", loops.size(), clean);
    CHECK(loops.size() >= clean);
    Document d = makeDoc(open);
    const CommandResult r = registry().execute(d, "close_holes");
    std::printf("  %s\n", r.message.c_str());
    CHECK(r.ok);
    CHECK(r.message.find("no holes") == std::string::npos);
    CHECK(r.message.find("closed ") != std::string::npos);
    // Only what the walk can't follow is left open, and it is said.
    CloseHolesStats st;
    std::string error;
    Mesh m = open;
    CHECK(closeHoles(m, {}, st, error));
    CHECK(st.filled == st.holes - st.skipped - st.loose);
}

TEST(close_holes_non_manifold_edges_are_reported) {
    // A sheet doubled on itself (every border edge on four triangles) has no loop to close: say why, not "no holes".
    Mesh open = withHoles(makeIcosphere(3), [](glm::vec3 c) { return c.z > 0.7f; });
    const size_t n = open.triangleCount();
    for (size_t t = 0; t < n; ++t) open.triangles.push_back(open.triangles[t]);
    open.rebuildTopology();
    Document d = makeDoc(open);
    const CommandResult r = registry().execute(d, "close_holes");
    std::printf("  %s\n", r.message.c_str());
    CHECK(r.ok);
    CHECK(r.message.find("no holes") == std::string::npos);
    CHECK(r.message.find("shared by more than two triangles") != std::string::npos);
}

TEST(close_holes_invariant_caps_stay_on_the_surface_with_mixed_winding) {
    // The promise on a dense curved shell: every hole is closed whichever way its neighbours are wound, the rest of the Part is
    // not touched, and the caps continue the sphere (no spike or dip, no NaN, the volume stays).
    Mesh clean = withHoles(makeIcosphere(6), [](glm::vec3 c) { return c.z < 0.0f; }); // (its open rim is capped flat: only the round holes are measured)
    std::vector<glm::vec3> seeds;
    uint32_t s = 4242u;
    auto rnd = [&s] { s = s * 1664525u + 1013904223u; return float(s >> 8) / float(1 << 24); };
    for (int i = 0; i < 12; ++i) seeds.push_back(glm::normalize(glm::vec3(rnd() * 2.0f - 1.0f, rnd() * 2.0f - 1.0f, 0.2f + rnd())));
    Mesh open = withHoles(clean, [&](glm::vec3 c) {
        for (const glm::vec3& p : seeds)
            if (glm::length(c - p) < 0.12f) return true; // round holes, 12 of them
        return false;
    });
    const size_t holes = boundaryLoops(open).size();
    for (glm::uvec3& t : open.triangles) {
        s = s * 1664525u + 1013904223u;
        if ((s >> 24) < 30u) std::swap(t.y, t.z); // about 1 in 8 turned the other way
    }
    open.rebuildTopology();
    CHECK(boundaryLoops(open).size() == holes);
    const Mesh before = open;
    CloseHolesStats st;
    std::string error;
    CHECK(closeHoles(open, {}, st, error));
    // (a triangle the holes left standing alone is not capped: its cap would be the triangle again, turned round)
    std::printf("  filled %zu, loose %zu of %zu loops\n", st.filled, st.loose, holes);
    CHECK(st.holes == holes && st.filled + st.loose == holes && st.loose <= 2 && st.skipped == 0);
    CHECK(checkMesh(open).count[size_t(MeshIssue::Duplicate)] == checkMesh(before).count[size_t(MeshIssue::Duplicate)]);
    for (size_t v = 0; v < before.vertexCount(); ++v) CHECK(open.positions[v] == before.positions[v]);
    for (size_t t = 0; t < before.triangleCount(); ++t) CHECK(open.triangles[t] == before.triangles[t]);
    float worst = 0.0f;
    for (size_t v = before.vertexCount(); v < open.vertexCount(); ++v) {
        const glm::vec3 p = open.positions[v];
        CHECK(std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z));
        if (p.z > 0.05f) worst = std::max(worst, std::abs(glm::length(p) - 1.0f));
    }
    std::printf("  invariant: %zu holes closed, worst cap point %.4f off the sphere\n", holes, worst);
    CHECK(holes >= 8);
    CHECK(worst < 0.03f);
}
