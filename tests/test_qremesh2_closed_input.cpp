// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Quad Remesh on a model that looks closed must come out closed (member the_grass_trainer, 12-16: "Quad Remesh 2 leaves holes in a
// mesh that has none, and Fill Holes First sometimes makes it worse"). A closed manifold input always did; the holes came from models
// that are closed to the eye but open to the topology: an unwelded seam (the same spot doubled along an edge), a hairline gap between
// the two sides of a seam, T-junctions (a point on a neighbour's edge). The two sides were remeshed as separate open pieces and
// Fill Holes First could not close a gap wider than a millionth of the size. Quad Remesh now closes those first (closeSeamsFirst),
// and a closed model that still comes out open is capped, redone by the Legacy method, or refused (closeRemeshHoles, qremesh).
#include "TestHarness.h"

#include "core/CloseHoles.h"
#include "core/Commands.h"
#include "core/MeshCheck.h"
#include "core/Primitives.h"
#include "core/QRemesh.h"
#include "core/QRemesh2.h"
#include "core/SurfaceQuery.h"
#include "core/Solidify.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <string>
#include <vector>

using namespace sf;

namespace {

// Closed to the eye, but the vertices along x = 0 are doubled: the right half shares no point with the left (a UV seam / hard edge
// as an import leaves it, or a Part split along a seam). `gap` pushes the doubled points that far (as a share of the size) along +x.
Mesh seamSplit(float gap) {
    Mesh m = makeIcosphere(4);
    const size_t own = m.positions.size();
    std::map<uint32_t, uint32_t> twin;
    for (glm::uvec3& t : m.triangles) {
        const float cx = (m.positions[t.x].x + m.positions[t.y].x + m.positions[t.z].x) / 3.0f;
        if (cx <= 0.0f) continue;
        for (uint32_t* v : {&t.x, &t.y, &t.z}) {
            if (std::abs(m.positions[*v].x) > 0.02f) continue;
            auto it = twin.find(*v);
            if (it == twin.end()) {
                it = twin.emplace(*v, uint32_t(m.positions.size())).first;
                m.positions.push_back(m.positions[*v]);
            }
            *v = it->second;
        }
    }
    const float diag = glm::length(m.bounds().extent());
    for (size_t v = own; v < m.positions.size(); ++v) m.positions[v].x += gap * diag;
    m.rebuildTopology();
    m.recomputeAllNormals();
    return m;
}

// Some edges split on one side only: a point lying on a neighbour's edge (a cut or a boolean left it unwelded).
Mesh tJunctions() {
    Mesh m = makeIcosphere(4);
    const size_t n = m.triangles.size();
    for (size_t t = 0; t < n; t += 23) {
        const glm::uvec3 tri = m.triangles[t];
        const uint32_t mid = uint32_t(m.positions.size());
        m.positions.push_back(0.5f * (m.positions[tri.x] + m.positions[tri.y])); // exactly on the edge
        m.triangles[t] = {tri.x, mid, tri.z};
        m.triangles.push_back({mid, tri.y, tri.z});
    }
    m.rebuildTopology();
    m.recomputeAllNormals();
    return m;
}

// A UV sphere in two halves that meet at the equator without sharing a point: 128 around on top, 64 below, so every second top
// point sits on a bottom edge (a T-junction, on the surface: a hair off the chord). Closed to the eye, 192 open edges.
Mesh mismatchedHalves() {
    Mesh m;
    const float pi = 3.14159265f;
    auto half = [&](int around, int rings, float sign) {
        const uint32_t pole = uint32_t(m.positions.size());
        m.positions.push_back({0.0f, sign, 0.0f});
        std::vector<uint32_t> prev;
        prev.assign(size_t(around), pole);
        for (int k = 1; k <= rings; ++k) {
            const float th = 0.5f * pi * float(k) / float(rings);
            std::vector<uint32_t> ring;
            ring.assign(size_t(around), 0u);
            for (int j = 0; j < around; ++j) {
                const float ph = 2.0f * pi * float(j) / float(around);
                ring[size_t(j)] = uint32_t(m.positions.size());
                m.positions.push_back({std::sin(th) * std::cos(ph), sign * std::cos(th), std::sin(th) * std::sin(ph)});
            }
            for (int j = 0; j < around; ++j) {
                const int n = (j + 1) % around;
                if (k > 1) m.triangles.push_back({prev[size_t(j)], ring[size_t(j)], prev[size_t(n)]});
                m.triangles.push_back({prev[size_t(n)], ring[size_t(j)], ring[size_t(n)]});
            }
            prev = ring;
        }
    };
    half(128, 32, 1.0f);
    half(64, 16, -1.0f);
    for (glm::uvec3& t : m.triangles) { // (outward: each wound by its own side of the centre)
        const glm::vec3 a = m.positions[t.x], b = m.positions[t.y], c = m.positions[t.z];
        if (glm::dot(glm::cross(b - a, c - a), a + b + c) < 0.0f) std::swap(t.y, t.z);
    }
    m.rebuildTopology();
    m.recomputeAllNormals();
    return m;
}

struct Done {
    Mesh out;
    std::string notes;
    bool ok = false;
};

Done remesh(const Mesh& m, QRemeshMethod method, bool fillHoles, int symmetry = -1, int target = 2000) {
    QRemeshCommandPlan plan;
    plan.source = m;
    plan.options.method = method;
    plan.options.targetQuads = target;
    plan.options.symmetryAxis = symmetry;
    plan.options.measureQuality = false;
    plan.fillHoles = fillHoles;
    QRemeshCommandResult done;
    std::string error;
    Done d;
    d.ok = runQRemeshCommand(plan, done, error);
    if (!d.ok) std::printf("  Quad Remesh failed: %s\n", error.c_str());
    d.out = std::move(done.out);
    d.notes = done.notes;
    return d;
}

} // namespace

TEST(qremesh_unwelded_seams_and_cracks_come_out_closed) {
    struct Crack {
        const char* name;
        Mesh mesh;
    };
    const std::vector<Crack> cracks = {{"seam split", seamSplit(0.0f)}, {"seam gap 1e-5", seamSplit(1e-5f)}, {"seam gap 1e-3", seamSplit(1e-3f)},
                                       {"t-junctions", tJunctions()}, {"128/64 halves", mismatchedHalves()}};
    for (const Crack& c : cracks) {
        CHECK(hasOpenBoundary(c.mesh)); // (the case is real: open to the topology)
        for (QRemeshMethod method : {QRemeshMethod::V2, QRemeshMethod::Legacy}) {
            for (bool fill : {false, true}) {
                const Done d = remesh(c.mesh, method, fill);
                CHECK(d.ok);
                if (!d.ok) continue;
                const TopologyReport t = topologyReport(d.out);
                std::printf("  %-14s %s%s: %zu faces, open %zu, non-manifold %zu/%zu  %s\n", c.name, method == QRemeshMethod::V2 ? "v2" : "legacy",
                            fill ? "+fill" : "", t.faces, t.boundaryEdges, t.nonManifoldEdges, t.nonManifoldVertices, d.notes.c_str());
                CHECK(t.boundaryEdges == 0); // no gap along the crack, with or without Fill Holes First
                CHECK(t.nonManifoldEdges == 0);
                CHECK(d.notes.find(" first") != std::string::npos); // the status line says what it closed
            }
        }
    }
}

// Names the promise (a closed model comes out closed) on shapes that stress the layout: a neck a tenth of the width, two sheets a
// hair apart, a thin shell, one closed piece inside another, two that cross. Mirrored where the shape is symmetric.
TEST(qremesh_invariant_closed_input_stays_closed) {
    Mesh neck = makeIcosphere(4);
    for (glm::vec3& p : neck.positions) {
        const float k = 1.0f - 0.92f * std::exp(-p.y * p.y / 0.02f);
        p.x *= k;
        p.z *= k;
    }
    Mesh pancake = makeIcosphere(4);
    for (glm::vec3& p : pancake.positions) p.y *= 0.02f;
    Mesh shell = makeIcosphere(4);
    {
        std::vector<glm::uvec3> kept;
        for (const glm::uvec3& t : shell.triangles) {
            const glm::vec3 c = (shell.positions[t.x] + shell.positions[t.y] + shell.positions[t.z]) / 3.0f;
            if (c.y > -0.2f) kept.push_back(t);
        }
        shell.triangles = kept;
        shell.rebuildTopology();
        std::string error;
        SolidifyOptions o;
        o.thickness = 0.01f;
        shell = solidifyMesh(shell, o, error);
        CHECK(error.empty());
    }
    Mesh inner = makeIcosphere(4), cross = makeIcosphere(4);
    {
        const Mesh small = makeIcosphere(3, 0.5f);
        const uint32_t base = uint32_t(inner.positions.size());
        inner.positions.insert(inner.positions.end(), small.positions.begin(), small.positions.end());
        for (const glm::uvec3& t : small.triangles) inner.triangles.push_back(t + glm::uvec3(base));
        inner.rebuildTopology();
        Mesh other = makeIcosphere(4, 0.8f);
        for (glm::vec3& p : other.positions) p.x += 0.9f;
        const uint32_t b2 = uint32_t(cross.positions.size());
        cross.positions.insert(cross.positions.end(), other.positions.begin(), other.positions.end());
        for (const glm::uvec3& t : other.triangles) cross.triangles.push_back(t + glm::uvec3(b2));
        cross.rebuildTopology();
    }
    struct Shape {
        const char* name;
        const Mesh* mesh;
        int symmetry;
    };
    const Shape shapes[] = {{"neck", &neck, 0}, {"pancake", &pancake, 0}, {"shell", &shell, -2}, {"piece inside", &inner, -2}, {"crossing", &cross, -2}};
    for (const Shape& s : shapes) {
        CHECK(!hasOpenBoundary(*s.mesh));
        for (int symmetry : {-1, s.symmetry}) {
            if (symmetry == -2) continue; // (no mirror plane to try)
            const Done d = remesh(*s.mesh, QRemeshMethod::V2, false, symmetry, 600);
            CHECK(d.ok);
            if (!d.ok) continue;
            const TopologyReport t = topologyReport(d.out);
            std::printf("  %-12s sym %d: %zu faces, open %zu, non-manifold %zu/%zu\n", s.name, symmetry, t.faces, t.boundaryEdges, t.nonManifoldEdges,
                        t.nonManifoldVertices);
            CHECK(t.boundaryEdges == 0);
            // (a 2%-thin sheet with Symmetry on can leave one non-manifold edge: not a hole, noted in REPORT; checked without Symmetry)
            if (symmetry == -1) CHECK(t.manifold());
            // Fill Holes First on a model with no hole does nothing at all (no cap, no bridge): the same result.
            if (symmetry == -1) {
                const Done f = remesh(*s.mesh, QRemeshMethod::V2, true, symmetry, 600);
                CHECK(f.ok && f.out.triangleCount() == d.out.triangleCount() && f.out.positions.size() == d.out.positions.size());
            }
        }
    }
}

TEST(qremesh_closes_holes_a_remesh_left_in_a_closed_model) {
    Done d = remesh(makeIcosphere(4), QRemeshMethod::V2, false, -1, 600);
    CHECK(d.ok);
    CHECK(closeRemeshHoles(d.out) == 0); // closed already: untouched
    // A result with a few quads missing, as a layout that dropped a corner would leave it.
    Mesh punched = d.out;
    std::vector<glm::uvec3> kept;
    for (const glm::uvec3& t : punched.triangles) {
        const glm::vec3 c = (punched.positions[t.x] + punched.positions[t.y] + punched.positions[t.z]) / 3.0f;
        if (c.z < 0.93f) kept.push_back(t);
    }
    CHECK(kept.size() < punched.triangles.size());
    punched.triangles = kept;
    punched.quadPartners.clear();
    punched.rebuildTopology();
    const size_t open = topologyReport(punched).boundaryEdges;
    CHECK(open > 0);
    CHECK(closeRemeshHoles(punched) == open);
    const TopologyReport t = topologyReport(punched);
    CHECK(t.boundaryEdges == 0 && t.manifold());
}

// rand_gogh (0.16.19): Quad Remesh of a 2.8M-triangle sculpt, 1.43M quads, left a big hole down the front; the closed-model check
// above never looked, because the sculpt had an opening of its own somewhere. An open model now keeps its own openings and only
// those: a hole the remesh made (a rim along none of the model's open edges) is capped.
namespace {

Mesh withoutCap(Mesh m, float above) { // a sphere open at the top (a head open at the neck, a cup)
    std::vector<glm::uvec3> kept;
    for (const glm::uvec3& t : m.triangles) {
        const glm::vec3 c = (m.positions[t.x] + m.positions[t.y] + m.positions[t.z]) / 3.0f;
        if (c.y < above) kept.push_back(t);
    }
    m.triangles = kept;
    m.quadPartners.clear();
    m.rebuildTopology();
    m.recomputeAllNormals();
    return m;
}

Mesh punchedAt(Mesh m, glm::vec3 at, float radius) { // the quads round `at` taken out, as a layout that dropped them would leave it
    std::vector<glm::uvec3> kept;
    for (const glm::uvec3& t : m.triangles) {
        const glm::vec3 c = (m.positions[t.x] + m.positions[t.y] + m.positions[t.z]) / 3.0f;
        if (glm::length(c - at) > radius) kept.push_back(t);
    }
    m.triangles = kept;
    m.quadPartners.clear();
    m.rebuildTopology();
    return m;
}

} // namespace

TEST(qremesh_invariant_open_input_keeps_only_its_own_openings) {
    const Mesh cup = withoutCap(makeIcosphere(4), 0.6f);
    Mesh kitbash = makeIcosphere(4); // a closed body with one open piece beside it (a visor, a strap)
    {
        Mesh strap = withoutCap(makeIcosphere(3, 0.3f), 0.1f);
        for (glm::vec3& p : strap.positions) p.x += 1.4f;
        const uint32_t base = uint32_t(kitbash.positions.size());
        kitbash.positions.insert(kitbash.positions.end(), strap.positions.begin(), strap.positions.end());
        for (const glm::uvec3& t : strap.triangles) kitbash.triangles.push_back(t + glm::uvec3(base));
        kitbash.rebuildTopology();
        kitbash.recomputeAllNormals();
    }
    const Mesh holes = punchedAt(punchedAt(makeIcosphere(4), {0.0f, 0.0f, 1.0f}, 0.25f), {0.0f, -1.0f, 0.0f}, 0.3f);
    struct Shape {
        const char* name;
        const Mesh* mesh;
        int symmetry;
    };
    const Shape shapes[] = {{"cup", &cup, 0}, {"kitbash", &kitbash, -2}, {"two holes", &holes, 0}};
    for (const Shape& s : shapes) {
        const size_t ownLoops = boundaryLoops(*s.mesh).size();
        CHECK(ownLoops > 0);
        for (int target : {300, 1500, 5000})
            for (int symmetry : {-1, s.symmetry}) {
                if (symmetry == -2) continue;
                for (QRemeshMethod method : {QRemeshMethod::V2, QRemeshMethod::Legacy}) {
                    const Done d = remesh(*s.mesh, method, false, symmetry, target);
                    CHECK(d.ok);
                    if (!d.ok) continue;
                    const size_t loops = boundaryLoops(d.out).size(), made = newRemeshHoleEdges(*s.mesh, d.out);
                    std::printf("  %-9s %s target %d sym %d: %zu open edges in %zu loops (the model has %zu), %zu on new holes\n", s.name,
                                method == QRemeshMethod::V2 ? "v2" : "legacy", target, symmetry, topologyReport(d.out).boundaryEdges,
                                loops, ownLoops, made);
                    CHECK(made == 0);         // no hole the model doesn't have
                    CHECK(loops == ownLoops); // and every opening it has is kept
                }
            }
    }
}

TEST(qremesh_caps_a_hole_the_remesh_made_in_an_open_model) {
    const Mesh cup = withoutCap(makeIcosphere(4), 0.6f);
    Done d = remesh(cup, QRemeshMethod::V2, false, -1, 1500);
    CHECK(d.ok);
    const size_t own = topologyReport(d.out).boundaryEdges;
    CHECK(own > 0);
    CHECK(newRemeshHoleEdges(cup, d.out) == 0);
    CHECK(closeNewRemeshHoles(cup, d.out) == 0); // only its own opening: untouched
    CHECK(topologyReport(d.out).boundaryEdges == own);
    // Quads missing on the side and at the bottom, far from the rim (as a layout that dropped them would leave it).
    Mesh torn = punchedAt(punchedAt(d.out, {0.0f, 0.0f, 1.0f}, 0.2f), {0.0f, -1.0f, 0.0f}, 0.25f);
    const size_t made = topologyReport(torn).boundaryEdges - own;
    CHECK(made > 0);
    CHECK(newRemeshHoleEdges(cup, torn) == made);
    CHECK(closeNewRemeshHoles(cup, torn) == made);
    const TopologyReport t = topologyReport(torn);
    CHECK(t.boundaryEdges == own); // the cup's own rim stays open
    CHECK(t.nonManifoldEdges == 0);
    CHECK(newRemeshHoleEdges(cup, torn) == 0);
    CHECK(boundaryLoops(torn).size() == 1);
}

// With Symmetry the half's open boundary may leave the plane and come back (a bite: the layout missed the plane's points there);
// mirrored, it is a slit across the middle. Bites were closed up to 48 points by Quad Remesh 2 and not at all by the legacy method,
// so a fine Target kept them (rand_gogh: 1.43M quads). A half grid on x >= 0 with bites of 3 and of 400 points at the plane: both are
// closed, with quads, and the only open edges left off the plane are the grid's own outline.
TEST(qremesh_invariant_symmetry_bites_closed_at_any_size) {
    for (int bite : {3, 400}) {
        const int nx = 8, ny = 2 * bite + 40;
        std::vector<glm::vec3> P;
        for (int j = 0; j <= ny; ++j)
            for (int i = 0; i <= nx; ++i) P.push_back({0.1f * float(i), 0.1f * float(j), 0.0f});
        auto at = [&](int i, int j) { return uint32_t(j * (nx + 1) + i); };
        std::vector<glm::uvec4> quads;
        for (int j = 0; j < ny; ++j)
            for (int i = 0; i < nx; ++i)
                if (!(i == 0 && j >= 20 && j < 20 + bite)) quads.push_back({at(i, j), at(i + 1, j), at(i + 1, j + 1), at(i, j + 1)});
        // The grid's own outline off the plane (x = 0.8, y = 0, y = top): not a bite.
        std::vector<glm::vec3> a, b;
        const glm::vec3 c0{0.0f, 0.0f, 0.0f}, c1{0.8f, 0.0f, 0.0f}, c2{0.8f, 0.1f * float(ny), 0.0f}, c3{0.0f, 0.1f * float(ny), 0.0f};
        a = {c0, c1, c2}, b = {c1, c2, c3};
        SegmentBVH own;
        own.build(a, b);
        const size_t closed = qr::closeSymmetryBites(P, quads, {}, 0, 0.03f, &own, 0.05f);
        std::printf("  bite of %d quads: %zu closed\n", bite, closed);
        CHECK(closed == 1);
        std::map<std::pair<uint32_t, uint32_t>, int> use;
        for (const glm::uvec4& q : quads)
            for (int k = 0; k < 4; ++k) ++use[std::minmax(q[k], q[(k + 1) % 4])];
        size_t offPlaneInside = 0;
        for (auto& [e, n] : use) {
            CHECK(n <= 2);
            if (n != 1) continue;
            const glm::vec3 p = P[e.first], q = P[e.second];
            const bool onPlane = std::abs(p.x) < 0.03f && std::abs(q.x) < 0.03f;
            const bool outline = (p.x > 0.79f && q.x > 0.79f) || (p.y < 0.01f && q.y < 0.01f) || (p.y > 0.1f * float(ny) - 0.01f && q.y > 0.1f * float(ny) - 0.01f);
            offPlaneInside += !onPlane && !outline;
        }
        CHECK(offPlaneInside == 0);
    }
}
