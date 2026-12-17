// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Smooth on a dense Part with grooved ridges (member chet9999, 0.16.14: Smooth Intensity 100, Dynamic off, Connected only, a Part
// of 3.5M triangles, "the strokes leave the ridges faceted/grooved"; his theory: Smooth computes its normal wrongly and presses in
// like a clay brush). Geometric invariants of a smoothing step: it does not change the volume of a ridged surface by more than the
// ridges' own share (the mean height stays), it moves vertices along the normal only where the surface is not flat (a ridge's
// lateral drift is small), and it lowers the ridges and fills the grooves.
#include "TestHarness.h"

#include "core/Primitives.h"
#include "core/Sculpt.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>

using namespace sf;

namespace {

constexpr float kPitch = 0.06f, kHeight = 0.012f, kGroove = 0.005f, kGrooveWidth = 0.004f;

float ridgeY(float x, bool groove) {
    const float t = std::fmod(std::fabs(x) / kPitch, 1.0f);   // 0 at a crest
    float y = kHeight * 0.5f * (1.0f + std::cos(2.0f * 3.14159265f * t));
    if (groove) y -= kGroove * std::exp(-(t * kPitch) * (t * kPitch) / (kGrooveWidth * kGrooveWidth)) + kGroove * std::exp(-((1.0f - t) * kPitch) * ((1.0f - t) * kPitch) / (kGrooveWidth * kGrooveWidth));
    return y;
}

Mesh ridgedSlab(int res, bool groove) {
    Mesh m = makePlane(res, 2.0f);
    for (glm::vec3& p : m.positions) p.y = ridgeY(p.x, groove);
    const uint32_t top = uint32_t(m.positions.size());
    std::map<std::pair<uint32_t, uint32_t>, int> used;
    for (const glm::uvec3& f : m.triangles)
        for (int k = 0; k < 3; ++k) ++used[{f[k], f[(k + 1) % 3]}];
    for (uint32_t v = 0; v < top; ++v) m.positions.push_back({m.positions[v].x, -0.4f, m.positions[v].z});
    const size_t tris = m.triangles.size();
    for (size_t t = 0; t < tris; ++t) {
        const glm::uvec3 f = m.triangles[t];
        m.triangles.push_back({f.x + top, f.z + top, f.y + top});
    }
    for (const auto& [e, n] : used)
        if (!used.count({e.second, e.first})) {
            const uint32_t a = e.first, b = e.second;
            m.triangles.push_back({b, a, a + top});
            m.triangles.push_back({b, a + top, b + top});
        }
    m.rebuildTopology();
    m.recomputeAllNormals();
    return m;
}

struct Zone { double mean = 0, sd = 0, grooveDepth = 0; size_t n = 0; };
Zone zoneOf(const Mesh& m, size_t top) {
    Zone z;
    double s = 0, s2 = 0, gs = 0; size_t gn = 0;
    for (size_t v = 0; v < top; ++v) {
        const glm::vec3 p = m.positions[v];
        if (std::abs(p.x) > 0.09f || std::abs(p.z) > 0.25f) continue;
        s += p.y, s2 += double(p.y) * p.y, ++z.n;
        const float t = std::fmod(std::fabs(p.x) / kPitch, 1.0f);
        if (t < 0.02f) gs += p.y, ++gn; // (the crest line, where the groove cuts)
    }
    z.mean = s / double(z.n);
    z.sd = std::sqrt(std::max(0.0, s2 / double(z.n) - z.mean * z.mean));
    z.grooveDepth = gn ? gs / double(gn) : 0.0;
    return z;
}

} // namespace

// One stroke along a ridged Part at Intensity 100 and 50 (Connected only on and off, mirror on and off): Smooth flattens the ridges
// (it does not leave them faceted), moves the surface along its normal toward its neighbours (the mean height stays: it does not
// press in like a clay brush), and with Connected only the mirror's copy on the plane is not a second stroke.
TEST(smooth_invariant_ridged_dense_part_flattens_and_keeps_its_volume) {
    const int res = 900; // (3.2M triangles, as the member's Part)
    for (bool groove : {false, true}) {
        const Mesh base = ridgedSlab(res, groove);
        const size_t top = base.vertexCount() / 2;
        const Zone z0 = zoneOf(base, top);
        std::vector<glm::vec3> reference;
        for (bool connected : {false, true})
            for (bool sym : {false, true}) {
                Document d = makeDoc(Mesh(base));
                const Symmetry s{sym, false, false};
                CHECK(d.sculptor.beginStroke(d.mesh, "Smooth"));
                for (float z = -0.35f; z <= 0.35f; z += 0.03f) {
                    DabParams p;
                    p.center = {0.0f, ridgeY(0.0f, groove), z};
                    p.viewDir = {0, -1, 0};
                    p.radius = 0.15f;
                    p.strength = 1.0f;
                    p.connectedOnly = connected;
                    p.strokeDelta = {0, 0, 0.03f};
                    d.sculptor.dab(d.mesh, d.bvh, BrushType::Smooth, p, s);
                }
                d.undo.push(d.sculptor.endStroke());
                d.mesh.recomputeAllNormals();
                const Zone z1 = zoneOf(d.mesh, top);
                std::printf("grooves %d connected %d mirror %d: ridge sd x%.2f, mean %+.2f%% of the ridge height\n", groove, connected, sym,
                            z1.sd / z0.sd, 100.0 * (z1.mean - z0.mean) / kHeight);
                CHECK(z1.sd < 0.4 * z0.sd);                              // (the ridges come down)
                CHECK(std::abs(z1.mean - z0.mean) < 0.03 * kHeight);     // (and the surface is not pressed in or pushed out)
                if (!sym) { reference = d.mesh.positions; continue; }
                float worst = 0.0f;                                      // (a dab on the plane is one dab, Connected only or not)
                for (size_t v = 0; v < top; ++v) worst = std::max(worst, glm::distance(reference[v], d.mesh.positions[v]));
                CHECK(worst < 1e-6f);
            }
    }
}

namespace {
// A flat slab whose top is faceted by waves of `wavelength` (both ways): the facets of a scan or a boolean's grooved surface.
Mesh wavySlab(int res, float wavelength, float amplitude) {
    Mesh m = ridgedSlab(res, false);
    const size_t top = m.vertexCount() / 2;
    const float k = 2.0f * 3.14159265f / wavelength;
    for (size_t v = 0; v < top; ++v) m.positions[v].y = amplitude * std::sin(k * m.positions[v].x) * std::sin(k * m.positions[v].z);
    m.recomputeAllNormals();
    return m;
}
double rippleSd(const Mesh& m, size_t top) {
    double s = 0, s2 = 0; size_t n = 0;
    for (size_t v = 0; v < top && v < m.vertexCount(); ++v) {
        const glm::vec3 p = m.positions[v];
        if (std::abs(p.x) > 0.09f || std::abs(p.z) > 0.25f) continue;
        s += p.y, s2 += double(p.y) * p.y, ++n;
    }
    const double mean = s / double(n);
    return std::sqrt(std::max(0.0, s2 / double(n) - mean * mean));
}
}

// The member's report (0.16.14, Dynamic off, Smooth Intensity 100, a 3.5M-triangle Part with faceted, grooved ridges): the stroke left
// the surface as it was, while with Dynamic on the same surface relaxed. Waves about the grid cell's size (the facets of a scan or a
// boolean) leave the grid's cells with normals that cancel; those vertices took no step at all (and with the fold step added,
// none past 40000 vertices of a dab, which a big brush on a dense Part passes). Now every size of brush relaxes them.
TEST(smooth_invariant_faceted_dense_part_relaxes_under_any_brush_size) {
    const int res = 900;
    const float wavelength = 0.012f; // (5.4 edges: the grid's cell is 5.2)
    const Mesh base = wavySlab(res, wavelength, 0.8f * wavelength);
    const size_t top = base.vertexCount() / 2;
    const double sd0 = rippleSd(base, top);
    for (float radius : {0.15f, 0.3f, 0.5f}) {
        Document d = makeDoc(Mesh(base));
        CHECK(d.sculptor.beginStroke(d.mesh, "Smooth"));
        const auto t0 = std::chrono::steady_clock::now();
        int dabs = 0;
        for (float z = -0.35f; z <= 0.35f; z += 0.03f, ++dabs) {
            DabParams p;
            p.center = {0.0f, 0.0f, z};
            p.viewDir = {0, -1, 0};
            p.radius = radius;
            p.strength = 1.0f;
            p.connectedOnly = true;
            p.strokeDelta = {0, 0, 0.03f};
            d.sculptor.dab(d.mesh, d.bvh, BrushType::Smooth, p, Symmetry{false, false, false});
        }
        const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count() / dabs;
        d.undo.push(d.sculptor.endStroke());
        d.mesh.recomputeAllNormals();
        size_t still = 0, zone = 0;
        for (size_t v = 0; v < top; ++v) {
            const glm::vec3 a = base.positions[v];
            if (std::abs(a.x) > 0.09f || std::abs(a.z) > 0.25f) continue;
            ++zone, still += glm::distance(a, d.mesh.positions[v]) < 1e-7f;
        }
        const double after = rippleSd(d.mesh, top) / sd0;
        std::printf("radius %.2f: ripple sd x%.3f, unmoved %zu%%, %.1f ms a dab on %zu triangles\n", radius, after, 100 * still / std::max<size_t>(zone, 1), ms, base.triangleCount());
        CHECK(after < 0.35);                 // (the facets come down)
        CHECK(still * 10 < zone);            // (no vertex of the brush's reach is skipped)
    }
}
