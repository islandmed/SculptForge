// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Smooth on a mesh of 5M triangles, where its time goes (nightly: it prints, and hashes the result so that a faster build can be
// held to the same bits): the stroke's first dab apart (anything worked out once for the whole mesh lands there, and is felt as
// a hitch when the pen touches), then the kernel, the tree and the normals of the rest. And, in every run, what keeps that first
// dab short: the mesh's shells (a pass over all of it) are worked out only for a stroke that has something covered under it.
#include "TestHarness.h"

#include "GeomInvariants.h"

#include "core/MeshBoolean.h"
#include "core/Primitives.h"
#include "core/Sculpt.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstring>

using namespace sf;

namespace {

uint64_t hashOf(const std::vector<glm::vec3>& p) {
    uint64_t h = 1469598103934665603ull;
    for (const glm::vec3& v : p) {
        uint32_t b[3];
        std::memcpy(b, &v, sizeof b);
        for (uint32_t x : b) h = (h ^ x) * 1099511628211ull;
    }
    return h;
}

// A stroke down the middle of `m`, seen from +Z; how many times the mesh's shells were worked out.
size_t shellMapsOf(Mesh m, BrushType type, bool fused) {
    Document d;
    m.recomputeAllNormals();
    d.replaceMeshUndoable(std::move(m), "Sculpt", true);
    d.mesh.recomputeAllNormals();
    d.bvh.build(d.mesh);
    d.sculptor.adaptiveDabs = fused;
    d.sculptor.beginStroke(d.mesh, "Stroke");
    for (int k = 0; k < 9; ++k) {
        if (fused && k % 3 == 0) d.sculptor.beginBatch();
        DabParams p;
        p.center = glm::normalize(glm::vec3(-0.2f + 0.05f * float(k), 0.02f, 1.0f));
        p.viewDir = {0, 0, -1};
        p.pickNormal = p.center;
        p.radius = fused ? 0.9f : 0.3f;
        p.strength = 0.5f;
        d.sculptor.dab(d.mesh, d.bvh, type, p, Symmetry{false, false, false});
        if (fused && k % 3 == 2) d.sculptor.endBatch(d.mesh, d.bvh);
    }
    d.sculptor.endStroke();
    return d.sculptor.shellMaps;
}

// A sphere with a smaller one inside it, just under the skin that faces the viewer.
Mesh hiddenShell(int level) {
    Mesh a = makeIcosphere(level);
    const Mesh b = makeIcosphere(level, 0.6f);
    const uint32_t off = a.vertexCount();
    for (const glm::vec3& p : b.positions) a.positions.push_back(p + glm::vec3(0, 0, 0.3f));
    for (const glm::uvec3& t : b.triangles) a.triangles.push_back(t + glm::uvec3(off));
    a.normals.clear();
    a.uvs.clear();
    a.rebuildTopology();
    return a;
}

} // namespace

TEST(smooth_stroke_with_nothing_covered_never_works_out_the_shells) {
    for (BrushType type : {BrushType::Smooth, BrushType::Standard, BrushType::Clay}) CHECK(shellMapsOf(makeIcosphere(6), type, false) == 0);
    CHECK(shellMapsOf(makeIcosphere(8), BrushType::Standard, true) == 0);
}

TEST(stroke_over_a_hidden_shell_works_them_out_once) {
    CHECK(shellMapsOf(hiddenShell(6), BrushType::Smooth, false) == 1);
    CHECK(shellMapsOf(hiddenShell(8), BrushType::Standard, true) == 1);
}

// The promise behind the test the shells are for: a shell hidden under the skin the brush is on does not move at all, a cut lets
// no vertex rise, Smooth keeps the volume, and nothing turns over. (660k triangles, curved, the shell a tenth of a radius down.)
TEST(stroke_over_a_hidden_shell_invariant_it_stays_put) {
    struct Case { BrushType type; bool invert; };
    Mesh base = hiddenShell(7);
    base.recomputeAllNormals();
    const size_t outer = base.vertexCount() / 2;
    for (const Case c : {Case{BrushType::Smooth, false}, Case{BrushType::Standard, true}, Case{BrushType::Clay, true}}) {
        Document d;
        d.replaceMeshUndoable(Mesh(base), "Sculpt", true);
        d.mesh.recomputeAllNormals();
        d.bvh.build(d.mesh);
        const std::vector<glm::vec3> before = d.mesh.positions, dirs = d.mesh.normals;
        const double volume = meshVolume(d.mesh);
        d.sculptor.beginStroke(d.mesh, "Stroke");
        for (int k = 0; k < 9; ++k) {
            DabParams p;
            p.center = glm::normalize(glm::vec3(-0.2f + 0.05f * float(k), 0.02f, 1.0f));
            p.viewDir = {0, 0, -1};
            p.radius = 0.25f;
            p.strength = 0.3f;
            p.invert = c.invert;
            p.keepVolume = c.type == BrushType::Smooth;
            d.sculptor.dab(d.mesh, d.bvh, c.type, p, Symmetry{false, false, false});
        }
        d.sculptor.endStroke();
        size_t moved = 0, hidden = 0;
        for (size_t v = 0; v < before.size(); ++v)
            if (d.mesh.positions[v] != before[v]) ++(v < outer ? moved : hidden);
        CHECK(moved > 1000); // (the skin takes the stroke)
        CHECK(hidden == 0);
        CHECK(geom::nonFinite(d.mesh) == 0);
        CHECK(geom::flippedFaces(before, d.mesh) == 0);
        if (c.invert) CHECK(geom::maxRise(before, d.mesh, dirs) < 1e-4f);
        else CHECK(std::abs(geom::volumeChange(volume, meshVolume(d.mesh))) < 1e-4f);
    }
}

// The pass on the pool against the plain one, on pieces whose vertices are shuffled through the whole list, with some no triangle uses.
TEST(mesh_shells_on_the_pool_match_the_serial_ones) {
    Mesh m;
    uint32_t seed = 99;
    const auto next = [&] { seed = seed * 1664525u + 1013904223u; return seed >> 8; };
    for (int level : {6, 2, 7, 0, 5}) {
        const Mesh s = makeIcosphere(level);
        const uint32_t off = uint32_t(m.positions.size());
        m.positions.insert(m.positions.end(), s.positions.begin(), s.positions.end());
        m.positions.push_back(glm::vec3(9.0f)); // (used by nothing)
        for (const glm::uvec3& t : s.triangles) m.triangles.push_back(t + glm::uvec3(off));
    }
    const uint32_t n = uint32_t(m.positions.size());
    std::vector<uint32_t> to(n);
    for (uint32_t v = 0; v < n; ++v) to[v] = v;
    for (uint32_t v = n - 1; v > 0; --v) std::swap(to[v], to[next() % (v + 1)]);
    for (glm::uvec3& t : m.triangles) t = {to[t.x], to[t.y], to[t.z]};

    std::vector<uint32_t> parent(n), want(n, ~0u), label(n, ~0u);
    std::vector<uint8_t> used(n, 0);
    for (uint32_t v = 0; v < n; ++v) parent[v] = v;
    const auto find = [&](uint32_t v) {
        while (parent[v] != v) v = parent[v] = parent[parent[v]];
        return v;
    };
    for (const glm::uvec3& t : m.triangles) {
        used[t.x] = used[t.y] = used[t.z] = 1;
        parent[find(t.x)] = find(t.y);
        parent[find(t.y)] = find(t.z);
    }
    uint32_t count = 0;
    for (uint32_t v = 0; v < n; ++v) {
        if (!used[v]) continue;
        uint32_t& l = label[find(v)];
        if (l == ~0u) l = count++;
        want[v] = l;
    }
    CHECK(count == 5);
    for (int run = 0; run < 5; ++run) {
        std::vector<uint32_t> id;
        CHECK(meshShells(m, id) == count);
        CHECK(id == want);
    }
}

TEST(nightly_smooth_dense_speed_5m) {
    Mesh base = makeIcosphere(9);
    uint32_t seed = 12345;
    const auto rnd = [&] { seed = seed * 1664525u + 1013904223u; return float(seed >> 8) / float(1u << 24) * 2.0f - 1.0f; };
    for (glm::vec3& p : base.positions) p *= 1.0f + 0.0005f * rnd();
    base.recomputeAllNormals();
    for (bool keep : {false, true})
        for (float radius : {0.05f, 0.15f, 0.3f}) {
            double first = 1e30, rest = 1e30, kernel = 0, tree = 0, normals = 0;
            uint64_t hash = 0, verts = 0;
            for (int round = 0; round < 4; ++round) {
                Document d;
                d.replaceMeshUndoable(Mesh(base), "Sculpt", true);
                d.mesh.recomputeAllNormals();
                d.bvh.build(d.mesh);
                d.sculptor.beginStroke(d.mesh, "Smooth");
                double f = 0;
                auto t = std::chrono::steady_clock::now();
                for (int k = 0; k <= 20; ++k) {
                    DabParams p;
                    p.center = glm::normalize(glm::vec3(-0.2f + 0.02f * float(k), 0.02f, 1.0f));
                    p.viewDir = {0, 0, -1};
                    p.radius = radius;
                    p.strength = 0.5f;
                    p.keepVolume = keep;
                    d.sculptor.dab(d.mesh, d.bvh, BrushType::Smooth, p, Symmetry{false, false, false});
                    if (k == 0) {
                        f = lapMs(t);
                        d.sculptor.timings = {};
                    }
                }
                const double r = lapMs(t) / 20;
                first = std::min(first, f);
                if (r < rest) {
                    rest = r;
                    const SculptTimings& s = d.sculptor.timings;
                    kernel = s.kernelMs / 20, tree = s.bvhMs / 20, normals = s.normalsMs / 20, verts = s.vertices / 20;
                }
                d.sculptor.endStroke();
                const uint64_t h = hashOf(d.mesh.positions) ^ hashOf(d.mesh.normals);
                CHECK(round == 0 || h == hash); // (the same result every run)
                hash = h;
            }
            std::printf("keep %d radius %.2f (%llu k points): first dab %.1f ms, then %.2f ms a dab = kernel %.2f + tree %.2f + normals %.2f; %016llx\n", int(keep),
                        double(radius), (unsigned long long)(verts / 1000), first, rest, kernel, tree, normals, (unsigned long long)hash);
        }
}

TEST(nightly_mesh_shells_speed_5m) {
    const Mesh m = makeIcosphere(9);
    std::vector<uint32_t> id;
    double best = 1e30;
    for (int k = 0; k < 5; ++k) {
        auto t = std::chrono::steady_clock::now();
        CHECK(meshShells(m, id) == 1);
        best = std::min(best, lapMs(t));
    }
    std::printf("shells of 5.2M triangles: %.1f ms\n", best);
}
