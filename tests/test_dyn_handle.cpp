// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Dynamic topology never changes the topology of the surface it sculpts (GitHub #244 follow-up, a knot that became a HANDLE: a
// tunnel through a thin bridge, which Smooth cannot remove). Collapse, split and flip are local remeshing: whatever the brush does
// to the shape, the surface keeps its Euler characteristic, its boundary loops and its manifold vertices. These scenes are thin on
// purpose (a slab, a rod, a strip, thinner than one edge at the Detail used), where a collapse or flip has the least room before it
// joins two sheets or pinches a boundary. After every stroke:
//   chi      V - E + F over the used vertices, must equal the start's
//   manifold every edge has at most two triangles and every vertex's triangles form ONE fan (no pinch, no bow-tie)
//   loops    boundary loops, must equal the start's
#include "TestHarness.h"

#include "core/Commands.h"
#include "core/Dyntopo.h"
#include "core/Primitives.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <set>

using namespace sf;

namespace {

struct Topo {
    long chi = 0;
    size_t loops = 0;
    bool manifold = true;
    bool operator==(const Topo& o) const { return chi == o.chi && loops == o.loops && manifold == o.manifold; }
};

// (Sorted vectors, not maps: this runs after every stroke on meshes of up to 80k triangles, and the maps were most of the
// 20-30 s these cases took on the PC. The checks are the same.)
Topo topology(const Mesh& m) {
    Topo r;
    const size_t tris = m.triangles.size();
    std::vector<uint64_t> directed; // a << 32 | b for every triangle edge a -> b, sorted
    std::vector<uint64_t> edges;    // the same edge as min << 32 | max, sorted
    directed.reserve(tris * 3);
    edges.reserve(tris * 3);
    std::vector<uint8_t> used(m.positions.size(), 0);
    for (const glm::uvec3& t : m.triangles)
        for (int c = 0; c < 3; ++c) {
            const uint64_t a = t[c], b = t[(c + 1) % 3];
            used[a] = 1;
            directed.push_back(a << 32 | b);
            edges.push_back(std::min(a, b) << 32 | std::max(a, b));
        }
    std::sort(directed.begin(), directed.end());
    std::sort(edges.begin(), edges.end());
    if (std::adjacent_find(directed.begin(), directed.end()) != directed.end()) r.manifold = false; // an edge used twice the same way
    size_t uniqueEdges = 0;
    for (size_t i = 0; i < edges.size();) {
        size_t j = i;
        while (j < edges.size() && edges[j] == edges[i]) ++j;
        if (j - i > 2) r.manifold = false;
        ++uniqueEdges;
        i = j;
    }
    r.chi = long(std::count(used.begin(), used.end(), uint8_t(1))) - long(uniqueEdges) + long(tris);
    // Vertex fans: the triangles around a vertex, joined through the edges they share at it, must be one piece.
    std::vector<uint32_t> first(m.positions.size() + 1, 0), fill;
    for (const glm::uvec3& t : m.triangles)
        for (int c = 0; c < 3; ++c) ++first[t[c] + 1];
    for (size_t v = 0; v < m.positions.size(); ++v) first[v + 1] += first[v];
    std::vector<uint32_t> around(first.back());
    fill.assign(first.begin(), first.end() - 1);
    for (uint32_t t = 0; t < tris; ++t)
        for (int c = 0; c < 3; ++c) around[fill[m.triangles[t][c]]++] = t;
    for (uint32_t v = 0; v < m.positions.size(); ++v) {
        const uint32_t* ts = around.data() + first[v];
        const size_t n = first[v + 1] - first[v];
        if (n == 0) continue;
        std::vector<int> comp(n, -1);
        int pieces = 0;
        for (size_t s = 0; s < n; ++s) {
            if (comp[s] >= 0) continue;
            ++pieces;
            std::vector<size_t> todo{s};
            comp[s] = pieces;
            while (!todo.empty()) {
                const size_t i = todo.back();
                todo.pop_back();
                for (size_t j = 0; j < n; ++j) {
                    if (comp[j] >= 0) continue;
                    int shared = 0;
                    for (int a = 0; a < 3; ++a)
                        for (int b = 0; b < 3; ++b) shared += m.triangles[ts[i]][a] == m.triangles[ts[j]][b] && m.triangles[ts[i]][a] != v;
                    if (shared) comp[j] = pieces, todo.push_back(j);
                }
            }
        }
        if (pieces != 1) r.manifold = false;
    }
    // Boundary loops: boundary edges (one triangle) joined at their vertices.
    std::map<uint32_t, std::vector<uint32_t>> next;
    for (const uint64_t e : directed) {
        const uint32_t a = uint32_t(e >> 32), b = uint32_t(e & 0xffffffffu);
        if (!std::binary_search(directed.begin(), directed.end(), uint64_t(b) << 32 | a)) next[a].push_back(b);
    }
    std::set<uint32_t> seen;
    for (const auto& [v, to] : next) {
        if (seen.count(v)) continue;
        ++r.loops;
        std::vector<uint32_t> todo{v};
        seen.insert(v);
        while (!todo.empty()) {
            const uint32_t u = todo.back();
            todo.pop_back();
            for (uint32_t w : next[u])
                if (seen.insert(w).second) todo.push_back(w);
            for (const auto& [x, ys] : next)
                for (uint32_t y : ys)
                    if (y == u && seen.insert(x).second) todo.push_back(x);
        }
    }
    return r;
}

// One stroke along x at `y`, from the side `side` (+1 = from +z, -1 = from -z, so the back sheet of a slab is the one hit).
void stroke(Document& d, BrushType type, float radius, float detail, float y, int dabs, float strength, float side) {
    d.sculptor.dyntopo.detail = detail;
    d.sculptor.beginStroke(d.mesh, brushName(type));
    for (int i = 0; i < dabs; ++i) {
        const glm::vec3 at(-0.5f + 1.0f * float(i) / float(std::max(1, dabs - 1)), y, 3.0f * side);
        RayHit hit;
        const glm::vec3 dir = glm::vec3(0.0f, 0.0f, -side);
        if (!d.bvh.raycast(d.mesh, at, dir, hit)) continue;
        DabParams p;
        p.center = hit.position;
        p.viewDir = dir;
        p.radius = radius;
        p.strength = strength;
        Symmetry sym;
        sym.x = std::getenv("SF_HANDLE_NOSYM") == nullptr;
        d.sculptor.dab(d.mesh, d.bvh, type, p, sym);
    }
    d.undo.push(d.sculptor.endStroke());
}

// Sessions of strokes of every kind over `d`, from both sides, fine and coarse; the topology is checked after each stroke.
// Returns the first stroke that changed it (-1: none).
int session(Document& d, const Topo& start, uint32_t seed, int strokes, float reach) {
    const BrushType kinds[] = {BrushType::Standard, BrushType::Smooth, BrushType::Clay, BrushType::Pinch, BrushType::Crease, BrushType::Inflate, BrushType::Move};
    uint32_t s = seed * 2654435761u + 12345u;
    auto rnd = [&]() { s = s * 1664525u + 1013904223u; return float(s >> 8) / float(1 << 24); };
    d.sculptor.dyntopo.enabled = true;
    for (int i = 0; i < strokes; ++i) {
        const BrushType k = kinds[int(rnd() * 7) % 7];
        stroke(d, k, 0.04f + 0.2f * rnd(), 0.3f + 0.7f * rnd(), reach * (rnd() - 0.5f), 6 + int(rnd() * 12), 0.3f + 0.7f * rnd(), rnd() < 0.5f ? 1.0f : -1.0f);
        const Topo now = topology(d.mesh);
        if (!(now == start)) {
            std::printf("  stroke %d (%s, seed %u): chi %ld -> %ld, loops %zu -> %zu, manifold %d\n", i, brushName(k), seed, start.chi, now.chi, start.loops, now.loops, int(now.manifold));
            return i;
        }
    }
    return -1;
}

Mesh scaled(Mesh m, const glm::vec3& s) {
    for (glm::vec3& p : m.positions) p *= s;
    m.recomputeAllNormals();
    return m;
}

int seeds() {
    const char* e = std::getenv("SF_HANDLE_SEEDS");
    return e ? std::atoi(e) : 4;
}

} // namespace

// A closed slab thinner than an edge: its two sheets are within reach of each other's collapses and flips.
// (In two cases, seeds 1-2 and 3 on, that run in different test processes: the seeds took 12 s together on the laptop.)
static void thinSlabSeeds(int from, int to) {
    for (int seed = from; seed <= to; ++seed) {
        Document d = makeDoc(scaled(makeIcosphere(4, 1.0f), glm::vec3(1.0f, 1.0f, 0.06f)));
        const Topo start = topology(d.mesh);
        CHECK(start.chi == 2 && start.loops == 0 && start.manifold);
        CHECK(session(d, start, uint32_t(seed), 14, 1.2f) < 0);
    }
}
TEST(dyn_handle_invariant_a_thin_slab_keeps_its_topology) { thinSlabSeeds(1, std::min(2, seeds())); }
TEST(dyn_handle_invariant_a_thin_slab_keeps_its_topology_b) { thinSlabSeeds(3, seeds()); }

// A closed rod thinner than an edge: a bridge between two forms.
TEST(dyn_handle_invariant_a_thin_rod_keeps_its_topology) {
    for (int seed = 1; seed <= seeds(); ++seed) {
        Document d = makeDoc(scaled(makeIcosphere(5, 1.0f), glm::vec3(1.0f, 0.04f, 0.04f)));
        const Topo start = topology(d.mesh);
        CHECK(start.chi == 2 && start.loops == 0 && start.manifold);
        CHECK(session(d, start, uint32_t(seed), 14, 0.2f) < 0);
    }
}

// An open strip (a disk with one boundary loop): its rim vertices must never be joined through its middle.
TEST(dyn_handle_invariant_a_thin_open_strip_keeps_its_topology) {
    for (int seed = 1; seed <= seeds(); ++seed) {
        Mesh strip = makePlane(48, 2.0f); // (in the xz plane: turned to face +z, 0.06 wide, about two edges)
        for (glm::vec3& p : strip.positions) p = glm::vec3(p.x, p.z * 0.03f, 0.0f);
        strip.rebuildTopology();
        strip.recomputeAllNormals();
        Document d = makeDoc(std::move(strip));
        const Topo start = topology(d.mesh);
        CHECK(start.chi == 1 && start.loops == 1 && start.manifold);
        CHECK(session(d, start, uint32_t(seed), 14, 0.2f) < 0);
    }
}

// An open annulus, a thin ring of sheet (two boundary loops): an edge across it joins one rim to the other.
TEST(dyn_handle_invariant_a_thin_ring_of_sheet_keeps_its_topology) {
    for (int seed = 1; seed <= seeds(); ++seed) {
        Mesh ring;
        const int segs = 96, rows = 3;
        for (int r = 0; r < rows; ++r)
            for (int i = 0; i < segs; ++i) {
                const float a = 6.2831853f * float(i) / float(segs), rad = 0.5f + 0.03f * float(r);
                ring.positions.emplace_back(rad * std::cos(a), rad * std::sin(a), 0.0f);
            }
        for (int r = 0; r + 1 < rows; ++r)
            for (int i = 0; i < segs; ++i) {
                const uint32_t a = uint32_t(r * segs + i), b = uint32_t(r * segs + (i + 1) % segs), c = a + segs, e = b + segs;
                ring.triangles.push_back({a, b, c});
                ring.triangles.push_back({b, e, c});
            }
        ring.rebuildTopology();
        ring.recomputeAllNormals();
        Document d = makeDoc(std::move(ring));
        const Topo start = topology(d.mesh);
        CHECK(start.chi == 0 && start.loops == 2 && start.manifold);
        CHECK(session(d, start, uint32_t(seed), 14, 1.0f) < 0);
    }
}

// The knot of #244 itself: hubs of 11-12 spokes with tiny triangles around them (a cluster inside the surface), taken apart by
// coarse strokes. Taking it apart is collapses and flips only: the sphere stays a sphere.
TEST(dyn_handle_invariant_taking_a_knot_apart_keeps_a_sphere_a_sphere) {
    for (int seed = 1; seed <= seeds(); ++seed) {
        Document d = makeDoc(makeIcosphere(6, 1.0f));
        const glm::vec3 axis(0.0f, 0.0f, 1.0f);
        std::vector<uint32_t> hubs;
        for (uint32_t v = 0; v < d.mesh.vertexCount(); ++v)
            if (glm::distance(glm::normalize(d.mesh.positions[v]), axis) < 0.09f && d.mesh.vertexTriangles(v).size() == 6) {
                bool apart = true;
                for (uint32_t h : hubs) apart = apart && glm::distance(d.mesh.positions[h], d.mesh.positions[v]) > 0.04f;
                if (apart) hubs.push_back(v);
            }
        for (uint32_t v : hubs) {
            for (int k = 0; k < 5; ++k) { // (flips that give v more spokes)
                const IndexRing ring = d.mesh.vertexTriangles(v);
                const uint32_t t = ring[size_t(k) % ring.size()];
                glm::uvec3 tri = d.mesh.triangles[t];
                while (tri.x != v) tri = glm::uvec3(tri.y, tri.z, tri.x);
                const uint32_t a = tri.y, b = tri.z;
                uint32_t other = ~0u, x = 0;
                for (uint32_t u : d.mesh.vertexTriangles(a)) {
                    const glm::uvec3 w = d.mesh.triangles[u];
                    for (int c = 0; c < 3; ++c)
                        if (w[c] == b && w[(c + 1) % 3] == a) other = u, x = w[(c + 2) % 3];
                }
                if (other == ~0u || d.mesh.vertexTriangles(a).size() <= 4 || d.mesh.vertexTriangles(b).size() <= 4) continue;
                d.mesh.triangles[t] = glm::uvec3(v, a, x);
                d.mesh.triangles[other] = glm::uvec3(v, x, b);
                d.mesh.rebuildTopology();
            }
        }
        for (glm::vec3& p : d.mesh.positions) { // everything within 0.12 of the axis pulled in towards it
            const glm::vec3 n = glm::normalize(p);
            const float r = glm::distance(n, axis);
            if (r < 0.12f) p = glm::normalize(axis + (n - axis) * (r < 0.09f ? 0.3f : 0.3f + 0.7f * (r - 0.09f) / 0.03f));
        }
        d.mesh.recomputeAllNormals();
        d.bvh.build(d.mesh);
        const Topo start = topology(d.mesh);
        CHECK(start.chi == 2 && start.loops == 0 && start.manifold);
        CHECK(session(d, start, uint32_t(seed), 10, 0.2f) < 0);
    }
}
