// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Smooth on a Part made by Extract and then Voxel Remesh (a member report: a single piece made that way smoothed only with
// Dynamic topology on). The path is the app's: extract the masked cap into a shell, Voxel Remesh it (the Document replaces the
// mesh), put a spike on the result, run a Smooth stroke over it (dabs every 0.15 of the radius). Cause: Voxel Remesh at
// Resolution 200 makes edges about the size of the dense-mesh Smooth's grid cell, and a spike (or a shell thinner than a few
// cells) there left the grid's field little to go on, so its "centre of the neighbours" was the spike itself and nothing moved.
// The remeshed surface must also be welded (no two vertices at one place) and every vertex must have neighbours.
#include "GeomInvariants.h"
#include "TestHarness.h"

#include "core/ExtractMirror.h"
#include "core/Primitives.h"
#include "core/Sculpt.h"
#include "core/Voxel.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <set>
#include <tuple>

using namespace sf;

namespace {

constexpr Symmetry kNoSym{false, false, false};

float spikeHeight(const Mesh& m, uint32_t v) {
    glm::vec3 mean(0.0f);
    int n = 0;
    for (uint32_t w : m.neighbors(v)) mean += m.positions[w], ++n;
    return n ? std::abs(glm::dot(m.positions[v] - mean / float(n), m.normals[v])) : 0.0f;
}

Mesh extractedCap(int subdivisions, float thickness) {
    Mesh src = makeIcosphere(subdivisions);
    src.mask.assign(src.vertexCount(), 0.0f);
    for (uint32_t v = 0; v < src.vertexCount(); ++v)
        if (glm::normalize(src.positions[v]).z > 0.5f) src.mask[v] = 1.0f;
    ExtractOptions o;
    o.thickness = thickness;
    std::string err;
    Mesh ex = extractShell(src, o, err);
    ex.recomputeAllNormals();
    return ex;
}

struct Health {
    size_t duplicates = 0, isolated = 0, selfOnly = 0, openEdges = 0, nonManifold = 0;
};

Health health(const Mesh& m) {
    Health h;
    std::set<std::tuple<float, float, float>> seen;
    for (uint32_t v = 0; v < m.vertexCount(); ++v) {
        const glm::vec3 p = m.positions[v];
        if (!seen.insert({std::round(p.x * 1e5f), std::round(p.y * 1e5f), std::round(p.z * 1e5f)}).second) ++h.duplicates;
        const auto ring = m.neighbors(v);
        if (ring.empty()) ++h.isolated;
        bool other = false;
        for (uint32_t w : ring) other |= w != v;
        if (!other && !ring.empty()) ++h.selfOnly;
    }
    std::map<std::pair<uint32_t, uint32_t>, int> use;
    for (const glm::uvec3& t : m.triangles)
        for (int k = 0; k < 3; ++k) {
            const uint32_t a = t[k], b = t[(k + 1) % 3];
            ++use[{std::min(a, b), std::max(a, b)}];
        }
    for (const auto& [e, n] : use) {
        if (n == 1) ++h.openEdges;
        if (n > 2) ++h.nonManifold;
    }
    return h;
}

// The vertex nearest the cap's pole, and its edge length.
uint32_t nearestTo(const Mesh& m, glm::vec3 at) {
    uint32_t best = 0;
    float bd = 1e9f;
    for (uint32_t v = 0; v < m.vertexCount(); ++v) {
        const float d = glm::distance(m.positions[v], at);
        if (d < bd) bd = d, best = v;
    }
    return best;
}

} // namespace

TEST(smooth_moves_a_spike_after_extract_and_voxel_remesh) {
    for (int res : {96, 200, 320}) // (96: the ring step; 200: edges about a grid cell, where it failed; 320: finer)
        for (float thickness : {0.0f, 0.008f, 0.015f, 0.03f, 0.08f}) { // (a single surface, then shells of 0.4% to 4% of the part)
            Mesh ex = extractedCap(5, thickness);
            CHECK(ex.vertexCount() > 0);
            std::string err;
            Mesh vm = voxelRemesh(ex, res, &err);
            CHECK(vm.triangleCount() > 0);
            if (vm.triangleCount() == 0) {
                std::printf("res %d thickness %.3f: remesh failed: %s\n", res, thickness, err.c_str());
                continue;
            }
            vm.recomputeAllNormals();
            const Health h = health(vm);
            Document d;
            d.replaceMeshUndoable(std::move(vm), "Remesh", true); // (as the Remesh command lands it)
            Mesh& m = d.mesh;
            m.recomputeAllNormals();
            const uint32_t spike = nearestTo(m, glm::vec3(0, 0, 1));
            const float edge = glm::distance(m.positions[spike], m.positions[m.neighbors(spike)[0]]);
            m.positions[spike] += m.normals[spike] * (2.5f * edge);
            m.recomputeAllNormals();
            d.bvh.build(m);
            const float before = spikeHeight(m, spike);
            std::vector<glm::vec3> start = m.positions;

            const float radius = std::max(0.2f, 6.0f * edge), spacing = 0.15f * radius;
            d.sculptor.beginStroke(m, "Smooth");
            glm::vec3 prev(0.0f);
            for (float x = -0.35f; x <= 0.35f; x += spacing) {
                const glm::vec3 c = glm::normalize(glm::vec3(x, 0.0f, 1.0f));
                DabParams p;
                p.center = c;
                p.viewDir = -c;
                p.radius = radius;
                p.strength = 0.5f;
                p.strokeDelta = c - prev;
                prev = c;
                d.sculptor.dab(m, d.bvh, BrushType::Smooth, p, kNoSym);
            }
            d.undo.push(d.sculptor.endStroke());
            m.recomputeAllNormals();
            const float after = spikeHeight(m, spike);
            size_t moved = 0;
            for (size_t i = 0; i < start.size(); ++i) moved += glm::distance(start[i], m.positions[i]) > 1e-5f * edge;
            std::printf("res %3d thickness %.3f: %zu verts edge %.4f | dup %zu isolated %zu selfOnly %zu open %zu nonmanifold %zu | "
                        "spike %.4f -> %.4f, moved %zu\n",
                        res, thickness, m.vertexCount(), edge, h.duplicates, h.isolated, h.selfOnly, h.openEdges, h.nonManifold,
                        before, after, moved);
            std::fflush(stdout);
            CHECK(h.duplicates == 0);
            CHECK(h.isolated == 0);
            CHECK(moved > 0);
            CHECK(after < 0.5f * before);
        }
}

namespace {

// A thin dense curved shell, mirror-symmetric by construction: an icosphere and a copy 0.01 inside it, turned inward. Both layers
// fall in one cell of the dense-mesh Smooth's grid, so the ring step is what moves them.
Mesh thinShell() {
    Mesh m = makeIcosphere(7);
    const uint32_t n = uint32_t(m.vertexCount());
    const std::vector<glm::vec3> outer = m.positions;
    const std::vector<glm::uvec3> tris = m.triangles;
    for (const glm::vec3& p : outer) m.positions.push_back(p * 0.99f);
    for (const glm::uvec3& t : tris) m.triangles.push_back(glm::uvec3(t.x, t.z, t.y) + n);
    m.rebuildTopology();
    m.recomputeAllNormals();
    return m;
}

void smoothStroke(Document& d, glm::vec3 from, glm::vec3 to, glm::vec3 viewDir, const Symmetry& sym, bool keepVolume = false) {
    d.sculptor.beginStroke(d.mesh, "Smooth");
    glm::vec3 prev = from;
    for (int k = 0; k <= 10; ++k) {
        DabParams p;
        p.center = glm::mix(from, to, float(k) / 10.0f);
        p.viewDir = viewDir;
        p.radius = 0.2f;
        p.strength = 0.5f;
        p.keepVolume = keepVolume;
        p.strokeDelta = p.center - prev;
        prev = p.center;
        d.sculptor.dab(d.mesh, d.bvh, BrushType::Smooth, p, sym);
    }
    d.undo.push(d.sculptor.endStroke());
    d.mesh.recomputeAllNormals();
}

Document docOf(Mesh m) {
    Document d;
    d.replaceMeshUndoable(std::move(m), "Sculpt", true);
    d.mesh.recomputeAllNormals();
    d.bvh.build(d.mesh);
    return d;
}

// How far the worst vertex within `r` of `at` stands from its ring's mean, in units of `edge`.
float worstUmbrella(const Mesh& m, const std::vector<glm::vec3>& base, glm::vec3 at, float r, float edge) {
    float worst = 0.0f;
    for (uint32_t v = 0; v < m.vertexCount(); ++v) {
        if (glm::distance(base[v], at) >= r) continue;
        glm::vec3 mean(0.0f);
        int n = 0;
        for (uint32_t w : m.neighbors(v)) mean += m.positions[w], ++n;
        if (n) worst = std::max(worst, glm::length(m.positions[v] - mean / float(n)) / edge);
    }
    return worst;
}

} // namespace

TEST(smooth_invariant_thin_shell_symmetry_no_edge_spikes_area) {
    for (bool keepVolume : {false, true}) {
        Document d = docOf(thinShell());
        Mesh& m = d.mesh;
        const float edge = geom::meanEdge(m);
        const std::vector<uint32_t> mirror = geom::mirrorMapX(m);
        for (uint32_t v = 0; v < m.vertexCount(); ++v) // a symmetric ripple for Smooth to take off
            m.positions[v] *= 1.0f + 0.15f * edge * std::cos(90.0f * m.positions[v].x) * std::cos(90.0f * m.positions[v].y);
        m.recomputeAllNormals();
        d.bvh.build(m);
        const std::vector<glm::vec3> before = m.positions;
        const double start = geom::meshArea(m);
        smoothStroke(d, {0.3f, -0.2f, 0.93f}, {0.3f, 0.2f, 0.93f}, {0, 0, -1}, Symmetry{true, false, false}, keepVolume);
        std::vector<glm::vec3> centres;
        for (int k = 0; k <= 10; ++k) {
            const glm::vec3 c = glm::mix(glm::vec3(0.3f, -0.2f, 0.93f), glm::vec3(0.3f, 0.2f, 0.93f), float(k) / 10.0f);
            centres.push_back(c);
            centres.push_back({-c.x, c.y, c.z});
        }
        const geom::EdgeReport e = geom::edgeOutliers(m, before, centres, 0.2f, edge);
        const float sym = geom::symmetryError(m, mirror) / edge;
        const double area = geom::volumeChange(start, geom::meshArea(m));
        std::printf("thin shell keepVolume %d: symmetry %.4f edge, edge spikes %d (worst %.3f of %d), area %+.5f%%, inverted %zu\n",
                    int(keepVolume), sym, e.spikes, e.worst, e.ring, 100.0 * area, geom::invertedFaces(before, m));
        CHECK(sym < 0.05f);
        CHECK(e.spikes == 0);
        CHECK(std::abs(area) < 0.001);
        CHECK(geom::invertedFaces(before, m) == 0);
    }
}

// The ring step is along the field's direction only: the whole step would draw the border of an open sheet in.
TEST(smooth_invariant_open_border_is_not_drawn_in) {
    Document d = docOf(geom::saddle(400));
    Mesh& m = d.mesh;
    const float edge = geom::meanEdge(m);
    const std::vector<glm::vec3> before = m.positions;
    const glm::vec3 a(-0.2f, -0.33f, 1.0f), b(0.2f, -0.33f, 1.0f);
    smoothStroke(d, a, b, {0, -1, 0}, kNoSym);
    float drawn = 0.0f;
    size_t border = 0;
    for (uint32_t v = 0; v < m.vertexCount(); ++v)
        if (before[v].z > 1.0f - 1e-5f && std::abs(before[v].x) < 0.15f) {
            drawn = std::max(drawn, (before[v].z - m.positions[v].z) / edge);
            ++border;
        }
    std::printf("open border: %zu vertices, drawn in %.3f edges\n", border, drawn);
    CHECK(border > 10);
    CHECK(drawn < 0.1f);
}

// A tall spike on a thin Extract + Voxel Remesh shell: stroke after stroke it must not fold into a knot (without the ring step the
// worst vertex got rougher with every pass).
TEST(smooth_invariant_spike_on_thin_shell_does_not_knot) {
    std::string err;
    Mesh vm = voxelRemesh(extractedCap(6, 0.015f), 320, &err);
    CHECK(vm.triangleCount() > 0);
    Document d = docOf(std::move(vm));
    Mesh& m = d.mesh;
    const uint32_t top = nearestTo(m, glm::vec3(0, 0, 1));
    const glm::vec3 at = m.positions[top], n = m.normals[top];
    const float edge = glm::distance(m.positions[top], m.positions[m.neighbors(top)[0]]), r = 6.0f * edge;
    const std::vector<glm::vec3> base = m.positions;
    for (uint32_t v = 0; v < m.vertexCount(); ++v) {
        const float q = glm::distance(base[v], at);
        if (q >= r || glm::dot(m.normals[v], n) < 0.3f) continue;
        const float f = 1.0f - q / r;
        m.positions[v] += n * (8.0f * edge * f * f * (3.0f - 2.0f * f));
    }
    m.recomputeAllNormals();
    d.bvh.build(m);
    const float start = worstUmbrella(m, base, at, r, edge);
    for (int pass = 1; pass <= 3; ++pass) {
        smoothStroke(d, {-0.15f, 0, 1}, {0.15f, 0, 1}, {0, 0, -1}, kNoSym);
        d.bvh.build(m);
        const float worst = worstUmbrella(m, base, at, r, edge);
        std::printf("spike on thin shell, pass %d: worst %.3f edges (start %.3f)\n", pass, worst, start);
        CHECK(worst < 1.35f * start); // (without the ring step: 1.6 to 1.7 times)
    }
}
