// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Smooth on the starting Human Head's open rims (member chet9999, Discord, 0.16.17: "Smooth barely moves a jagged edge on the subdivided
// head"). Past about 1.2 reference edges the dab takes the dense mesh's grid step (Sculptor::smoothWorld), which moves a vertex along its normal
// only: a zigzag along an open rim (the eye and mouth openings, a cut border) is in the rim's own direction and stayed as it was, while
// the coarse level below smoothed it in one dab. The promise, as for the dense cube: one dab smooths a jagged rim by about the same
// margin at every level, and a clean rim is left where it is.
#include "TestHarness.h"
#include "core/Multires.h"
#include "core/Primitives.h"
#include "core/Sculpt.h"
#include "core/StarterMeshes.h"
#include <cstdio>
#include <map>
#include <set>
using namespace sf;
namespace {
float meanEdge(const Mesh& m) {
    double s = 0; size_t n = 0;
    for (const glm::uvec3& t : m.triangles) for (int k = 0; k < 3; ++k) { s += glm::distance(m.positions[t[k]], m.positions[t[(k + 1) % 3]]); ++n; }
    return float(s / std::max<size_t>(n, 1));
}
struct Rim { std::map<uint32_t, std::vector<uint32_t>> next; };
Rim rimOf(const Mesh& m) {
    std::map<std::pair<uint32_t, uint32_t>, int> cnt;
    for (const glm::uvec3& t : m.triangles) for (int k = 0; k < 3; ++k) ++cnt[{std::min(t[k], t[(k + 1) % 3]), std::max(t[k], t[(k + 1) % 3])}];
    Rim r;
    for (auto& [e, n] : cnt) if (n == 1) { r.next[e.first].push_back(e.second); r.next[e.second].push_back(e.first); }
    return r;
}
double jag(const Mesh& m, const Rim& r, const std::vector<uint32_t>& vs, float edge) {
    double s = 0; size_t n = 0;
    for (uint32_t v : vs) {
        const auto& nb = r.next.at(v);
        if (nb.size() != 2) continue;
        s += glm::distance(m.positions[v], 0.5f * (m.positions[nb[0]] + m.positions[nb[1]])); ++n;
    }
    return s / std::max<size_t>(n, 1) / edge;
}

// The jaggedness of the rim vertices `vs`: the mean distance of each from the midpoint of its two rim neighbours, in edges.
struct Case { double before, after1, after3; size_t verts; };
Case rimCase(const Mesh& src, bool roughen) {
    Document d = makeDoc(src);
    Mesh& m = d.mesh;
    const Rim rim = rimOf(m);
    const float edge = meanEdge(m);
    uint32_t r0 = ~0u;
    for (auto& [v, nb] : rim.next) if (nb.size() == 2 && m.positions[v].z > 0.0f) { r0 = v; break; }
    CHECK(r0 != ~0u);
    const glm::vec3 c = m.positions[r0];
    const float radius = 8.0f * edge;
    std::vector<uint32_t> in;
    for (auto& [v, nb] : rim.next) if (glm::distance(m.positions[v], c) < radius * 0.6f) in.push_back(v);
    if (roughen)
        for (uint32_t v : in) { // (a fixed pseudo-random push of up to 0.3 edge each way)
            uint32_t h = v * 2654435761u; h ^= h >> 15;
            const glm::vec3 j(((h >> 4) & 255) / 127.5f - 1.0f, ((h >> 12) & 255) / 127.5f - 1.0f, ((h >> 20) & 255) / 127.5f - 1.0f);
            m.positions[v] += j * edge * 0.3f;
        }
    m.recomputeAllNormals();
    d.bvh.build(m);
    Case r{};
    r.verts = in.size();
    r.before = jag(m, rim, in, edge);
    DabParams p;
    p.center = c;
    p.viewDir = -m.normals[r0];
    p.radius = radius;
    p.strength = 1.0f;
    CHECK(d.sculptor.beginStroke(m, "Smooth"));
    for (int k = 0; k < 3; ++k) {
        d.sculptor.dab(m, d.bvh, BrushType::Smooth, p, Symmetry{false, false, false});
        if (k == 0) r.after1 = jag(m, rim, in, edge);
    }
    d.undo.push(d.sculptor.endStroke());
    r.after3 = jag(m, rim, in, edge);
    return r;
}

// The head at subdivision levels 1..3 (level 2 is the one it opens at, 135k triangles: where the grid step begins).
Mesh headLevel(int level) {
    const StarterMesh* sm = findStarterMesh("human-head");
    Document d;
    std::string err, msg;
    CHECK(sm && loadStarterMesh(*sm, d, 3, err));
    CHECK(setSubdivLevelUndoable(d, level, msg));
    return d.mesh;
}

} // namespace

TEST(smooth_invariant_jagged_rim_of_the_head_smooths_at_every_level) {
    for (int level = 1; level <= 3; ++level) {
        const Mesh m = headLevel(level);
        const Case r = rimCase(m, true);
        std::printf("head level %d (%zu triangles): rim jaggedness %.3f -> %.3f after one dab (x%.2f), %.3f after three (x%.2f)\n", level,
                    m.triangles.size(), r.before, r.after1, r.after1 / r.before, r.after3, r.after3 / r.before);
        CHECK(r.verts >= 8);
        CHECK(r.before > 0.2); // (the push is the jag)
        CHECK(r.after1 < 0.6 * r.before); // (main: 0.88 at level 2, 0.94 at level 3; the coarse level 0.37)
        CHECK(r.after3 < 0.3 * r.before);
    }
}

TEST(smooth_invariant_clean_rim_of_the_head_stays_in_place) {
    // Smooth does not eat an opening: a clean rim relaxes along itself, a small fraction of an edge a dab (the curve's own shortening).
    for (int level = 1; level <= 3; ++level) {
        const Mesh m = headLevel(level);
        const Case r = rimCase(m, false);
        std::printf("head level %d: clean rim jaggedness %.3f -> %.3f after three dabs\n", level, r.before, r.after3);
        CHECK(r.after3 <= r.before + 1e-6);
        CHECK(r.before < 0.2);
    }
}
