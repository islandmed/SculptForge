// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Quad Remesh at a high Target as a coarse layout refined into grids (QRemeshOptions::layoutQuads, core/QRemeshLayered.cpp).
// What it promises on any surface: a manifold of quads only, open where the source is and nowhere else, no triangle turned
// over or without area, about the Target asked, on the sculpt, and never the Legacy method. Small layouts keep it quick here;
// sf_remesh_bench runs the real sizes.
#include "TestHarness.h"

#include "core/Primitives.h"
#include "core/QRemesh.h"
#include "core/QRemeshInternal.h"
#include "core/SurfaceQuery.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <string>
#include <utility>
#include <vector>

using namespace sf;

namespace {

struct Seen {
    TopologyReport topo;
    QRemeshStats st;
    size_t flipped = 0, zeroArea = 0;
    Mesh out;
};

// Flipped: facing against the source under it and against a neighbour across an edge.
Seen layered(const Mesh& src, int target, int layout, int symmetry = -1) {
    Seen s;
    QRemeshOptions o;
    o.targetQuads = target;
    o.layoutQuads = layout;
    o.symmetryAxis = symmetry;
    std::string error;
    const bool ok = qremesh(src, o, s.out, error, {}, &s.st);
    if (!ok) std::printf("  %s\n", error.c_str());
    CHECK(ok);
    if (!ok) return s;
    s.topo = topologyReport(s.out);
    TriangleBVH under;
    under.build(src);
    const Mesh& m = s.out;
    std::vector<glm::vec3> n(m.triangleCount(), glm::vec3(0.0f));
    std::vector<uint8_t> against(m.triangleCount(), 0);
    for (size_t t = 0; t < m.triangleCount(); ++t) {
        const glm::uvec3 q = m.triangles[t];
        const glm::vec3 a = m.positions[q.x], u = m.positions[q.y] - a, v = m.positions[q.z] - a, c = glm::cross(u, v);
        const float l = glm::length(c);
        if (!(l > 1e-4f * std::max(glm::dot(u, u), glm::dot(v, v)))) {
            ++s.zeroArea;
            continue;
        }
        n[t] = c / l;
        SurfaceHit hit;
        if (under.closestPoint(a + (u + v) / 3.0f, 1e30f, hit)) against[t] = glm::dot(n[t], under.faceNormal(hit.prim)) < 0.0f;
    }
    for (uint32_t t = 0; t < m.triangleCount(); ++t) {
        if (!against[t]) continue;
        bool turned = false;
        for (int k = 0; k < 3; ++k)
            for (uint32_t u : m.vertexTriangles(m.triangles[t][k])) turned |= glm::dot(n[t], n[u]) < 0.0f;
        s.flipped += turned;
    }
    std::printf("  %zu -> %zu quads, %zu triangles, %zu open, flipped %zu, no area %zu, Hausdorff %.3f%%, %zu poles, angle %.1f\n",
                src.triangleCount(), s.topo.quads, s.topo.triangles, s.topo.boundaryEdges, s.flipped, s.zeroArea, double(s.st.quality.hausdorff),
                s.st.quality.poles, double(s.st.quality.angleDeviation));
    return s;
}

void clean(const Seen& s, int target, bool closed) {
    CHECK(s.topo.manifold());
    CHECK(s.topo.triangles == 0);
    CHECK(closed == (s.topo.boundaryEdges == 0));
    CHECK(s.flipped == 0);
    CHECK(s.zeroArea == 0);
    CHECK(s.st.fallbackPieces == 0);
    CHECK(double(s.topo.quads) > 0.7 * target);
    CHECK(double(s.topo.quads) < 1.4 * target);
}

Mesh bumpySphere() {
    Mesh m = makeQuadSphere(70, 2.0f);
    for (glm::vec3& p : m.positions) {
        const glm::vec3 n = glm::normalize(p);
        p = n * (1.0f + 0.06f * std::sin(7.0f * n.x) * std::sin(5.0f * n.y) + 0.02f * std::sin(23.0f * n.z + 3.0f * n.x));
    }
    m.recomputeAllNormals();
    return m;
}

} // namespace

TEST(qremesh_layered_invariant_bumpy_sphere) {
    const Mesh src = bumpySphere();
    const Seen s = layered(src, 20000, 1500);
    clean(s, 20000, true);
    CHECK(s.st.quality.hausdorff < 0.5f);
}

TEST(qremesh_layered_invariant_symmetry_is_exact) {
    Mesh src = bumpySphere();
    for (glm::vec3& p : src.positions) { // even in x
        const glm::vec3 n = glm::normalize(p);
        p = n * (1.0f + 0.05f * std::cos(6.0f * n.x) * std::sin(5.0f * n.y));
    }
    src.recomputeAllNormals();
    const Seen s = layered(src, 20000, 1500, 0);
    clean(s, 20000, true);
    CHECK(s.st.symmetryUsed);
    size_t onPlane = 0;
    for (const glm::vec3& p : s.out.positions) onPlane += p.x == 0.0f;
    CHECK(onPlane > 100);
}

TEST(qremesh_layered_invariant_cube_keeps_its_edges) {
    const Mesh src = makeCube(40, 2.0f);
    const Seen s = layered(src, 24000, 1500);
    clean(s, 24000, true);
    CHECK(s.st.quality.hausdorff < 0.2f); // (a corner cut off by one quad is ~0.5%)
}

TEST(qremesh_layered_invariant_torus) {
    const Seen s = layered(makeTorus(90, 2.0f), 18000, 1500);
    clean(s, 18000, true);
}

TEST(qremesh_layered_invariant_open_surface_keeps_its_opening) {
    const Mesh whole = bumpySphere();
    Mesh src;
    std::vector<uint32_t> id(whole.vertexCount(), 0xffffffffu); // (only the vertices kept: Hausdorff looks at every one)
    for (glm::uvec3 t : whole.triangles) {
        if (whole.positions[t.x].y <= -0.6f) continue;
        for (int k = 0; k < 3; ++k) {
            uint32_t& to = id[t[k]];
            if (to == 0xffffffffu) to = uint32_t(src.positions.size()), src.positions.push_back(whole.positions[t[k]]);
            t[k] = to;
        }
        src.triangles.push_back(t);
    }
    src.rebuildTopology();
    src.recomputeAllNormals();
    const Seen s = layered(src, 16000, 1500);
    clean(s, 16000, false);
    CHECK(s.topo.boundaryEdges > 100);
    CHECK(s.st.quality.hausdorff < 1.0f);
}

// A pit narrower than a layout quad (here about half of one) is followed down, not bridged.
TEST(qremesh_layered_invariant_narrow_pit_is_not_bridged) {
    Mesh src = makeQuadSphere(160, 2.0f);
    const glm::vec3 dir = glm::normalize(glm::vec3(0.31f, 0.42f, 0.85f));
    for (glm::vec3& p : src.positions) {
        const glm::vec3 n = glm::normalize(p);
        const float d = glm::length(n - dir) / 0.05f;
        p = n * (1.0f - (d < 1.0f ? 0.15f * (1.0f - d * d) * (1.0f - d * d) : 0.0f));
    }
    src.recomputeAllNormals();
    const Seen s = layered(src, 40000, 600);
    clean(s, 40000, true);
    TriangleBVH result;
    result.build(s.out);
    float farthest = 0.0f;
    for (const glm::vec3& p : src.positions) {
        SurfaceHit hit;
        if (result.closestPoint(p, 1e30f, hit)) farthest = std::max(farthest, glm::length(p - hit.position));
    }
    std::printf("  narrow pit: farthest sculpt point %.4f off (quad %.4f)\n", double(farthest), std::sqrt(12.57 / 40000.0));
    CHECK(farthest < 0.018f); // (one quad)
}

// topologyReport counts per vertex, on all cores; the plain count over a map of edges is what it must agree with.
TEST(qremesh_topology_report_matches_a_plain_count) {
    Mesh m = makeQuadSphere(30, 2.0f);
    m.triangles.push_back({m.triangles[0].x, m.triangles[0].y, m.triangles[500].z}); // a third face on an edge
    m.triangles.erase(m.triangles.begin() + 900, m.triangles.begin() + 903);         // a hole
    m.quadPartners.clear();
    m.rebuildTopology();
    std::map<std::pair<uint32_t, uint32_t>, int> uses;
    for (const glm::uvec3& t : m.triangles)
        for (int k = 0; k < 3; ++k) ++uses[std::minmax(t[k], t[(k + 1) % 3])];
    size_t open = 0, shared = 0;
    for (const auto& [edge, n] : uses) open += n == 1, shared += n > 2;
    const TopologyReport r = topologyReport(m);
    CHECK(open > 0 && shared > 0);
    CHECK(r.boundaryEdges == open);
    CHECK(r.nonManifoldEdges == shared);
    CHECK(!r.manifold());
}

// Automatic (the app's setting): at or under kQRemeshLayeredFrom quads a piece nothing may change, bit for bit; above it
// the layout comes first and its result is the one kept when it is clean and on the sculpt.
TEST(qremesh_layered_invariant_automatic_leaves_lower_targets_alone) {
    const Mesh src = makeQuadSphere(40, 2.0f); // (a small source: the switch point's own Target is the slow one)
    for (int target : {3000, 30000}) { // (the switch point itself takes too long for this suite: sf_remesh_proof has it)
        QRemeshOptions o;
        o.targetQuads = target;
        Mesh a, b;
        std::string error;
        QRemeshStats sa, sb;
        o.layoutQuads = -1;
        CHECK(qremesh(src, o, a, error, {}, &sa));
        o.layoutQuads = 0;
        CHECK(qremesh(src, o, b, error, {}, &sb));
        CHECK(sb.layeredPieces == 0 && sb.layeredRefused == 0);
        CHECK(a.positions == b.positions);
        CHECK(a.triangles == b.triangles);
    }
}

// A refined layout that fails its strict check but is whole is kept without the legacy method (which never did better there
// and doubled the wait); a torn one still goes to the comparison.
TEST(qremesh_layered_whole_with_flaws_is_kept_torn_is_not) {
    qr::PieceCheck c;
    CHECK(c.passes() && c.whole(400000));
    c.turned = 1, c.farthest = 2.84f, c.most = 0.9f; // (the 1M head with eyes, PC 12-22)
    CHECK(!c.passes() && c.whole(1000000));
    c.turned = 8, c.zeroArea = 1; // more folds than a small piece may keep ...
    CHECK(!c.whole(40000));
    CHECK(c.whole(1000000)); // ... but within a million quads' allowance (8 + 20)
    c.turned = 400, c.zeroArea = 28; // (what the legacy method leaves on the head)
    CHECK(!c.whole(1000000));
    c = qr::PieceCheck{};
    c.strayOpen = 1;
    CHECK(!c.whole(1000000));
    c = qr::PieceCheck{};
    c.nonManifold = 1;
    CHECK(!c.whole(1000000));
    c = qr::PieceCheck{};
    c.farthest = 6.5f;
    CHECK(!c.whole(1000000));
}

TEST(qremesh_layered_invariant_automatic_takes_a_high_target) {
    const Mesh src = bumpySphere();
    QRemeshOptions o;
    o.targetQuads = kQRemeshLayeredFrom + kQRemeshLayeredFrom / 5;
    Mesh out;
    std::string error;
    QRemeshStats st;
    CHECK(qremesh(src, o, out, error, {}, &st));
    std::printf("  automatic at %d: %zu by the layout, %zu refused, %zu legacy, %zu quads, Hausdorff %.3f%%\n", o.targetQuads, st.layeredPieces,
                st.layeredRefused, st.fallbackPieces, st.quads, double(st.quality.hausdorff));
    CHECK(st.layeredPieces == 1);
    CHECK(st.layeredRefused == 0);
    CHECK(st.fallbackPieces == 0);
    const TopologyReport topo = topologyReport(out);
    CHECK(topo.manifold());
    CHECK(topo.boundaryEdges == 0);
    CHECK(topo.triangles == 0);
}

TEST(qremesh_layered_low_target_is_the_one_map) {
    const Mesh src = makeQuadSphere(40, 2.0f);
    QRemeshOptions o;
    o.targetQuads = 2000;
    Mesh a, b;
    std::string error;
    CHECK(qremesh(src, o, a, error));
    o.layoutQuads = kQRemeshLayoutQuads;
    CHECK(qremesh(src, o, b, error));
    CHECK(a.positions == b.positions);
    CHECK(a.triangles == b.triangles);
}
