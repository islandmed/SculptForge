// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Dynamic + Smooth over a neck that thins to nothing (Discord #ideas, tpqz.draw: "when Smooth thins a section to nothing, split it
// cleanly"). A dense capsule is pinched at its middle to a hair-thin neck (and to a neck of zero width: two lobes touching at one
// ring of points), then Smooth strokes cross the neck with Dynamic on. Promised after every pass: the mesh is valid and closed
// (every edge in two triangles, no repeated corner), no vertex has gone not-a-number, no spike stands out of the lobes, no sliver
// is left at the neck; and the result is clean either way it goes: one body with an open neck, or two closed bodies (a cut)
// with the volume split between them.
#include "GeomInvariants.h"

#include <cstdio>
#include <unordered_map>

using namespace sf;
using namespace sf::geom;

namespace {

struct Neck {
    size_t bad = 0;       // edges not in exactly two triangles (one each way), repeated corners
    size_t pieces = 0;    // connected components (by shared vertices)
    size_t slivers = 0;   // triangles with an aspect quality under 0.05 near the neck
    size_t spikes = 0;    // vertices further than 2.5 mean edges from their neighbours' centre
    size_t tris = 0;
    double volume = 0.0;
    double smallest = 0.0; // volume of the smaller piece
    size_t nonFinite = 0;
    double start = 0.0;    // volume before the strokes
};

size_t manifoldProblems(const Mesh& m) {
    std::unordered_map<uint64_t, int> directed;
    size_t bad = 0;
    for (const glm::uvec3& t : m.triangles) {
        if (t.x == t.y || t.y == t.z || t.z == t.x) ++bad;
        for (int c = 0; c < 3; ++c) ++directed[(uint64_t(t[c]) << 32) | t[(c + 1) % 3]];
    }
    for (const auto& [e, n] : directed) {
        const uint64_t rev = (e << 32) | (e >> 32);
        auto it = directed.find(rev);
        if (n != 1 || it == directed.end() || it->second != 1) ++bad;
    }
    return bad;
}

Neck measure(const Mesh& m) {
    Neck r;
    r.tris = m.triangleCount();
    r.nonFinite = sf::geom::nonFinite(m);
    r.bad = manifoldProblems(m);
    // components by triangle connectivity through shared vertices (union-find)
    std::vector<uint32_t> up(m.vertexCount());
    for (uint32_t i = 0; i < up.size(); ++i) up[i] = i;
    auto find = [&](uint32_t a) {
        while (up[a] != a) a = up[a] = up[up[a]];
        return a;
    };
    for (const glm::uvec3& t : m.triangles) up[find(t.y)] = find(t.x), up[find(t.z)] = find(t.x);
    std::unordered_map<uint32_t, double> vol;
    for (const glm::uvec3& t : m.triangles) {
        const glm::vec3 a = m.positions[t.x], b = m.positions[t.y], c = m.positions[t.z];
        vol[find(t.x)] += double(glm::dot(a, glm::cross(b, c))) / 6.0;
    }
    r.pieces = vol.size();
    r.smallest = 1e30;
    for (const auto& [k, v] : vol) r.volume += v, r.smallest = std::min(r.smallest, v);
    for (const glm::uvec3& t : m.triangles) {
        const glm::vec3 a = m.positions[t.x], b = m.positions[t.y], c = m.positions[t.z];
        if (std::abs(a.y) > 0.35f && std::abs(b.y) > 0.35f && std::abs(c.y) > 0.35f) continue; // (near the neck)
        const float l2 = glm::dot(b - a, b - a) + glm::dot(c - b, c - b) + glm::dot(a - c, a - c);
        const float area = 0.5f * glm::length(glm::cross(b - a, c - a));
        if (l2 <= 0.0f || 4.0f * 1.7320508f * area / l2 < 0.05f) ++r.slivers;
    }
    // spikes: a vertex far from its ring's centre, in mean edges
    const float edge = meanEdge(m);
    std::vector<glm::vec3> sum(m.vertexCount(), glm::vec3(0.0f));
    std::vector<int> cnt(m.vertexCount(), 0);
    for (const glm::uvec3& t : m.triangles)
        for (int k = 0; k < 3; ++k) sum[t[k]] += m.positions[t[(k + 1) % 3]] + m.positions[t[(k + 2) % 3]], cnt[t[k]] += 2;
    for (uint32_t v = 0; v < m.vertexCount(); ++v)
        if (cnt[v] && glm::length(m.positions[v] - sum[v] / float(cnt[v])) > 2.5f * edge) ++r.spikes;
    return r;
}

// A capsule along Y (length 2, radius 0.5), pinched at y = 0: every vertex's x, z scaled to `neck` of itself over a band `width` wide.
Mesh pinched(int segments, float neck, float width) {
    Mesh m = makeCapsule(segments);
    for (glm::vec3& p : m.positions) {
        const float u = std::min(1.0f, std::abs(p.y) / width);
        const float k = neck + (1.0f - neck) * u * u * (3.0f - 2.0f * u);
        p.x *= k, p.z *= k;
    }
    m.recomputeAllNormals();
    return m;
}

Neck run(float neck, float width, float radius, int passes, bool print, bool* undone = nullptr) {
    const Mesh original = pinched(96, neck, width);
    Document d = makeDoc(original);
    d.sculptor.dyntopo.enabled = true;
    const Symmetry sym{false, false, false};
    Neck last = measure(d.mesh);
    const double startVolume = last.volume;
    if (print) std::printf("    start: %zu tris, %zu pieces, bad %zu\n", last.tris, last.pieces, last.bad);
    for (int pass = 0; pass < passes; ++pass) {
        // Smooth strokes the way the app places dabs (every 0.15 radii), crossing the neck along Y on the front, then across it.
        d.sculptor.beginStroke(d.mesh, "Smooth");
        DabParams p;
        p.viewDir = glm::vec3(0, 0, -1);
        p.radius = radius, p.strength = 1.0f, p.pressure = 1.0f;
        const int steps = std::max(1, int(1.2f / (radius * 0.15f)));
        p.strokeDelta = glm::vec3(0.0f, -1.2f / float(steps), 0.0f);
        for (int i = 0; i <= steps; ++i) {
            const glm::vec3 from(0.0f, 0.6f + p.strokeDelta.y * float(i), 3.0f);
            RayHit hit;
            if (!surfaceRaycast(d.mesh, d.bvh, from, glm::vec3(0, 0, -1), hit)) continue;
            p.center = hit.position;
            d.sculptor.dab(d.mesh, d.bvh, BrushType::Smooth, p, sym);
        }
        d.undo.push(d.sculptor.endStroke());
        last = measure(d.mesh);
        last.start = startVolume;
        if (print && std::getenv("SF_NECK_DIAG") && pass + 1 == passes) {
            const Mesh& m = d.mesh;
            const float tiny = 0.1f * meanEdge(m);
            size_t shortEdges = 0, tinyTris = 0;
            std::unordered_map<uint32_t, int> v;
            for (const glm::uvec3& t : m.triangles) {
                const float e[3] = {glm::length(m.positions[t.y] - m.positions[t.x]), glm::length(m.positions[t.z] - m.positions[t.y]), glm::length(m.positions[t.x] - m.positions[t.z])};
                int sh = 0;
                for (float x : e) sh += x < tiny;
                shortEdges += size_t(sh);
                if (sh == 3) ++tinyTris;
                if (sh >= 1 && std::abs(m.positions[t.x].y) < 0.3f) {
                    std::printf("      tri (%u %u %u) y=%.3f r=%.4f edges %.4f %.4f %.4f\n", t.x, t.y, t.z, m.positions[t.x].y,
                                std::hypot(m.positions[t.x].x, m.positions[t.x].z), e[0], e[1], e[2]);
                }
            }
            std::printf("    diag: mean edge %.4f, short edge slots %zu, tiny tris %zu\n", meanEdge(m), shortEdges, tinyTris);
        }
        if (print)
            std::printf("    pass %2d: %zu tris, %zu pieces (smaller %.4f of %.4f), bad %zu, slivers %zu, spikes %zu, nan %zu\n", pass + 1, last.tris,
                        last.pieces, last.smallest, last.volume, last.bad, last.slivers, last.spikes, last.nonFinite);
    }
    if (undone) { // Ctrl+Z through every stroke (a cut neck included) brings back the starting mesh, bit for bit
        while (d.undo.canUndo()) d.undo.undo(d.mesh, d.bvh);
        *undone = d.mesh.triangles == original.triangles && d.mesh.positions == original.positions;
    }
    return last;
}

} // namespace

TEST(dyn_neck_invariant_smooth_over_a_thinning_neck_leaves_a_clean_mesh) {
    for (float neck : {0.08f, 0.02f, 0.0f})
        for (float radius : {0.12f, 0.3f}) {
            std::printf("  neck %.2f smooth radius %.2f\n", neck, radius);
            bool undone = false;
            const Neck r = run(neck, 0.4f, radius, 6, true, &undone);
            CHECK(undone);
            CHECK(r.nonFinite == 0);
            CHECK(r.bad == 0);          // closed, consistently wound, no repeated corner
            CHECK(r.spikes == 0);
            CHECK(r.slivers == 0);
            CHECK(r.pieces == 1 || r.pieces == 2);
            if (r.pieces == 2) CHECK(r.smallest > 0.2 * r.start); // a cut: two real bodies, not a crumb
            CHECK(std::abs(volumeChange(r.start, r.volume)) < 0.2); // (smoothing a pinched shape gives some volume away; a cut loses none)
        }
}
