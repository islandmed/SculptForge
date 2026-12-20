// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Smooth on a LOW-POLY mesh (Discord bug report, chet9999: "on a low-poly snout the Smooth brush almost does not change a spike;
// toggling Dynamic does not help"). A few hundred triangles, one sharp spike, Smooth at its default Intensity and a brush a few
// edges wide: a stroke across the spike must visibly round it.
#include "TestHarness.h"

#include "core/Primitives.h"
#include "core/Sculpt.h"

#include <cmath>
#include <cstdio>

using namespace sf;

namespace {

constexpr Symmetry kNoSym{false, false, false};

struct Spike {
    uint32_t v = 0;
    float edge = 0.0f; // the mesh's typical edge
};

// The vertex nearest +Z pulled out along its normal by `heights` edges.
Spike addSpike(Mesh& m, float heights) {
    Spike s;
    float best = 1e9f;
    for (uint32_t v = 0; v < m.vertexCount(); ++v) {
        const float d = glm::distance(m.positions[v], glm::vec3(0, 0, 1));
        if (d < best) best = d, s.v = v;
    }
    s.edge = glm::distance(m.positions[s.v], m.positions[m.neighbors(s.v)[0]]);
    m.positions[s.v] += glm::normalize(m.positions[s.v]) * (heights * s.edge);
    m.recomputeAllNormals();
    return s;
}

// How far v stands off its neighbours' mean, in edges.
float standOff(const Mesh& m, const Spike& s) {
    glm::vec3 mean(0.0f);
    for (uint32_t w : m.neighbors(s.v)) mean += m.positions[w];
    mean /= float(m.neighbors(s.v).size());
    return glm::distance(m.positions[s.v], mean) / s.edge;
}

// One stroke of Smooth across the spike, dabs 0.15 of the radius apart as the app places them; the spike's stand-off after, over
// its stand-off before.
float smoothAcross(int subdivisions, float radiusEdges, float strength, bool keepVolume, bool dyn, bool sym, bool draft = false) {
    Mesh src = makeIcosphere(subdivisions);
    const Spike s = addSpike(src, 3.0f);
    Document d = makeDoc(std::move(src));
    const float before = standOff(d.mesh, s);
    const float radius = radiusEdges * s.edge, spacing = 0.15f * radius;
    d.sculptor.dyntopo.enabled = dyn;
    d.sculptor.draftStrokes = draft;
    d.sculptor.beginStroke(d.mesh, "Smooth");
    glm::vec3 prev(0.0f);
    bool first = true;
    // The cursor drags across the spike (an orthographic view down -Z): each dab is centred where the ray meets the surface now.
    for (float x = -2.0f * radius; x <= 2.0f * radius; x += spacing) {
        RayHit hit;
        if (!d.bvh.raycast(d.mesh, glm::vec3(x, 0.0f, 5.0f), glm::vec3(0, 0, -1), hit)) continue;
        DabParams p;
        p.center = hit.position;
        p.viewDir = glm::vec3(0, 0, -1);
        p.radius = radius;
        p.strength = strength;
        p.keepVolume = keepVolume;
        p.strokeDelta = first ? glm::vec3(0.0f) : hit.position - prev;
        first = false;
        prev = hit.position;
        d.sculptor.dab(d.mesh, d.bvh, BrushType::Smooth, p, sym ? Symmetry{true, false, false} : kNoSym);
    }
    d.undo.push(d.sculptor.endStroke());
    d.mesh.recomputeAllNormals();
    const float after = standOff(d.mesh, s);
    std::printf("smooth lowpoly ico%d r=%.1f edges s=%.2f kv=%d: spike %.2f -> %.2f edges\n", subdivisions, radiusEdges, strength,
                keepVolume, before, after);
    std::fflush(stdout);
    return after / before;
}

// (the enclosed volume, from the triangles about the origin)
double meshVolume(const Mesh& m) {
    double v = 0.0;
    for (const glm::uvec3& t : m.triangles)
        v += double(glm::dot(m.positions[t.x], glm::cross(m.positions[t.y], m.positions[t.z]))) / 6.0;
    return v;
}

} // namespace

TEST(smooth_lowpoly_invariant_rounds_a_spike_whatever_the_brush_size_or_mode) {
    // A few hundred to a few thousand triangles, the brush 1.5 to 4 edges wide, Smooth at its default Intensity: one stroke across
    // a spike three edges tall takes it down to a third or less. (Keep volume, the lambda | mu smooth, left 60% of it.)
    for (int sub : {1, 2, 3})
        for (float edges : {1.5f, 2.5f, 4.0f})
            for (bool keepVolume : {false, true}) {
                const float left = smoothAcross(sub, edges, 0.5f, keepVolume, false, false);
                CHECK(left < 0.35f);
            }
}

TEST(smooth_lowpoly_invariant_spike_with_symmetry_dynamic_topology_and_draft_strokes) {
    CHECK(smoothAcross(2, 2.5f, 0.5f, false, false, true) < 0.35f);
    CHECK(smoothAcross(2, 2.5f, 0.5f, true, false, true) < 0.35f);
    CHECK(smoothAcross(2, 2.5f, 0.5f, false, true, false) < 0.35f);
    CHECK(smoothAcross(2, 2.5f, 0.5f, true, true, false) < 0.35f);
    CHECK(smoothAcross(2, 2.5f, 0.5f, true, false, false, true) < 0.35f);
}

TEST(smooth_lowpoly_invariant_keep_volume_still_keeps_the_form) {
    // The spike goes over to the plain step, the rest of the form still keeps its volume: a stroke over a smooth low-poly sphere
    // changes its volume no more than it did.
    Document d = makeDoc(makeIcosphere(2));
    const double before = meshVolume(d.mesh);
    d.sculptor.beginStroke(d.mesh, "Smooth");
    for (float x = -0.4f; x <= 0.4f; x += 0.03f) {
        const glm::vec3 hit = glm::normalize(glm::vec3(x, 0.0f, 1.0f));
        DabParams p;
        p.center = hit;
        p.viewDir = -hit;
        p.radius = 0.3f;
        p.strength = 0.5f;
        p.keepVolume = true;
        d.sculptor.dab(d.mesh, d.bvh, BrushType::Smooth, p, kNoSym);
    }
    d.undo.push(d.sculptor.endStroke());
    const double change = (meshVolume(d.mesh) - before) / before;
    std::printf("smooth lowpoly keep volume on a sphere: volume %+.2f%%\n", 100.0 * change);
    std::fflush(stdout);
    CHECK(change > -0.03);
}

TEST(smooth_dense_invariant_keep_volume_leaves_a_curved_surface_alone_outside_the_brush) {
    // A dense curved mesh (no spike): the spike rule must not fire on ordinary curvature. Volume stays, and nothing outside the
    // brush moves.
    Document d = makeDoc(makeIcosphere(5));
    const std::vector<glm::vec3> before = d.mesh.positions;
    const double v0 = meshVolume(d.mesh);
    const float radius = 0.25f;
    d.sculptor.beginStroke(d.mesh, "Smooth");
    for (float x = -0.4f; x <= 0.4f; x += 0.04f) {
        const glm::vec3 hit = glm::normalize(glm::vec3(x, 0.0f, 1.0f));
        DabParams p;
        p.center = hit;
        p.viewDir = -hit;
        p.radius = radius;
        p.strength = 0.5f;
        p.keepVolume = true;
        d.sculptor.dab(d.mesh, d.bvh, BrushType::Smooth, p, kNoSym);
    }
    d.undo.push(d.sculptor.endStroke());
    const double change = (meshVolume(d.mesh) - v0) / v0;
    float outside = 0.0f, rise = 0.0f;
    for (uint32_t v = 0; v < d.mesh.vertexCount(); ++v) {
        const glm::vec3 c = glm::normalize(glm::vec3(std::clamp(before[v].x, -0.4f, 0.4f), 0.0f, 1.0f));
        if (glm::distance(before[v], c) > radius * 1.05f) outside = std::max(outside, glm::distance(before[v], d.mesh.positions[v]));
        rise = std::max(rise, glm::length(d.mesh.positions[v]) - glm::length(before[v]));
    }
    std::printf("smooth dense keep volume: volume %+.3f%%, moved outside %.2e, max rise %.2e\n", 100.0 * change, double(outside), double(rise));
    std::fflush(stdout);
    CHECK(std::abs(change) < 0.01);
    CHECK(outside == 0.0f);
    CHECK(rise < 0.002f);
}
