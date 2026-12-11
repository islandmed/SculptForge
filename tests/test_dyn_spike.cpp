// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Dynamic topology under Smooth over a spike and over overlapping shells (GitHub #244, cheteron: "knots and a long thin spike that
// Smooth won't remove", and a freeze where triangles cross). A spike stands out of a dense sphere (a Tendril pull, a cone, a one-vertex
// tent, a cone with a hair pulled off its tip); Smooth strokes run down it from the tip, Dynamic on, a brush about as wide as the spike.
// Promised after each pass: the spike's reach never grows (Smooth pulls it back in, never out); at the end nothing stands out of the
// sphere, no sliver is left, the mesh is valid. Two closed shells crossing in one mesh (what a bad boolean leaves) under fine Smooth
// dabs: no dab stalls, no vertex becomes a hub, no position is not-a-number.
// Measured (this scene, main at 64a59a178): the cases below are clear after 3-6 passes; a brush much narrower than the spike at the
// finest Detail refines the spike into tens of thousands of tiny triangles and pulls it back slowly (a diffusion, as Smooth is), which
// is the Detail the artist asked for, so it is not a promise here.
#include "GeomInvariants.h"

#include <chrono>
#include <cstdio>

using namespace sf;
using namespace sf::geom;

namespace {

struct Spike {
    size_t outside = 0, slivers = 0;
    float reach = 0.0f; // the highest vertex above the unit sphere, in spike radii
};

Spike measure(const Mesh& m, float radius) {
    Spike s;
    std::vector<uint8_t> out(m.vertexCount(), 0);
    for (uint32_t v = 0; v < m.vertexCount(); ++v) {
        const float h = glm::length(m.positions[v]) - 1.0f;
        if (h > 0.05f) out[v] = 1, ++s.outside, s.reach = std::max(s.reach, h / radius);
    }
    for (const glm::uvec3& t : m.triangles) {
        if (!(out[t.x] || out[t.y] || out[t.z])) continue;
        const glm::vec3 a = m.positions[t.x], b = m.positions[t.y], c = m.positions[t.z];
        const float l2 = glm::dot(b - a, b - a) + glm::dot(c - b, c - b) + glm::dot(a - c, a - c);
        const float area = 0.5f * glm::length(glm::cross(b - a, c - a));
        if (l2 <= 0.0f || 4.0f * 1.7320508f * area / l2 < 0.1f) ++s.slivers;
    }
    return s;
}

// Closed and consistently wound: every directed edge once, with its reverse once; no triangle with a repeated corner.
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

struct Scene {
    const char* name;
    float radius;      // the spike's base radius
    float length;      // its height in radii (a Tendril pull's length; a cone's apex)
    float cone;        // 0: a Tendril pull; else the cone's profile exponent, (1 - w / radius)^cone
    float hair;        // an extra pull of the vertices within 0.02 of the axis, the cone's tip drawn out to a hair
    float smoothRadius;
    float detail;
    int passes;
};

// One scene: the sphere, the spike, then `passes` Smooth strokes down the axis from above the tip, as the app places dabs.
// `reaches` gets the spike's reach after each pass.
Spike run(const Scene& sc, std::vector<float>& reaches, size_t& bad) {
    Mesh sphere = makeIcosphere(6, 1.0f);
    sphere.recomputeAllNormals();
    Document d = makeDoc(std::move(sphere));
    d.sculptor.dyntopo.enabled = true;
    d.sculptor.dyntopo.detail = sc.detail;
    const Symmetry sym{false, false, false};
    if (sc.cone > 0.0f) {
        for (glm::vec3& q : d.mesh.positions) {
            if (q.x < 0.0f) continue;
            const float w = std::sqrt(q.y * q.y + q.z * q.z);
            if (w < sc.radius) q += glm::normalize(q) * (sc.length * sc.radius * std::pow(1.0f - w / sc.radius, sc.cone));
            if (w < 0.02f) q += glm::vec3(1, 0, 0) * (sc.hair * (1.0f - w / 0.02f));
        }
        d.mesh.recomputeAllNormals();
        d.bvh.build(d.mesh);
    } else {
        glm::vec3 start(1.0f, 0.0f, 0.0f);
        RayHit hit;
        if (surfaceRaycast(d.mesh, d.bvh, start + glm::vec3(0, 0, 3), glm::vec3(0, 0, -1), hit)) start = hit.position;
        d.sculptor.beginStroke(d.mesh, "Tendril");
        DabParams p;
        p.viewDir = glm::vec3(0, 0, -1);
        p.radius = sc.radius, p.strength = 1.0f, p.pressure = 1.0f;
        const glm::vec3 target = start + glm::vec3(1, 0, 0) * (sc.length * sc.radius);
        const int steps = std::max(1, int(std::ceil(glm::length(target - start) / (sc.radius * 0.15f))));
        p.strokeDelta = (target - start) / float(steps);
        glm::vec3 tip = start;
        for (int i = 0; i < steps; ++i) {
            p.center = tip;
            d.sculptor.dab(d.mesh, d.bvh, BrushType::Tendril, p, sym);
            tip += p.strokeDelta;
        }
        d.undo.push(d.sculptor.endStroke());
    }
    reaches.assign(1, measure(d.mesh, sc.radius).reach);
    for (int pass = 0; pass < sc.passes; ++pass) {
        d.sculptor.beginStroke(d.mesh, "Smooth");
        DabParams p;
        p.viewDir = glm::vec3(0, 0, -1);
        p.radius = sc.smoothRadius, p.strength = 1.0f, p.pressure = 1.0f;
        float x0 = 0.0f;
        for (const glm::vec3& q : d.mesh.positions) x0 = std::max(x0, q.x);
        const float x1 = 0.9f;
        const int steps = std::max(1, int((x0 - x1) / (sc.smoothRadius * 0.15f)));
        p.strokeDelta = glm::vec3(-(x0 - x1) / float(steps), 0.0f, 0.0f);
        for (int i = 0; i <= steps; ++i) {
            p.center = glm::vec3(x0 + p.strokeDelta.x * float(i), 0.0f, 0.0f);
            d.sculptor.dab(d.mesh, d.bvh, BrushType::Smooth, p, sym);
        }
        d.undo.push(d.sculptor.endStroke());
        reaches.push_back(measure(d.mesh, sc.radius).reach);
    }
    bad = manifoldProblems(d.mesh) + nonFinite(d.mesh);
    return measure(d.mesh, sc.radius);
}

} // namespace

TEST(dyn_spike_invariant_smooth_pulls_a_spike_back_in_and_leaves_no_sliver) {
    const Scene scenes[] = {
        {"tendril pull", 0.1f, 8.0f, 0.0f, 0.0f, 0.1f, 0.8f, 8},
        {"cone with a hair", 0.08f, 4.0f, 2.0f, 0.5f, 0.08f, 0.5f, 8},
        {"one-vertex tent", 0.02f, 15.0f, 1.0f, 0.0f, 0.025f, 0.5f, 8},
    };
    for (const Scene& sc : scenes) {
        std::vector<float> reaches;
        size_t bad = 0;
        const Spike end = run(sc, reaches, bad);
        std::printf("  %-16s reach in radii:", sc.name);
        for (float r : reaches) std::printf(" %.2f", r);
        std::printf(" | out %zu, slivers %zu\n", end.outside, end.slivers);
        for (size_t i = 1; i < reaches.size(); ++i) CHECK(reaches[i] <= reaches[i - 1] + 1e-3f); // (never grows)
        CHECK(reaches.front() > 4.0f);                                                               // (a real spike to begin with)
        CHECK(end.outside == 0);
        CHECK(end.slivers == 0);
        CHECK(bad == 0);
    }
}

TEST(dyn_spike_invariant_crossing_shells_under_fine_smooth_dabs_stay_bounded) {
    for (float detail : {0.7f, 1.0f}) {
        Mesh a = makeIcosphere(5, 1.0f);
        const Mesh b = makeIcosphere(4, 0.7f);
        const uint32_t base = uint32_t(a.positions.size());
        for (const glm::vec3& q : b.positions) a.positions.push_back(q + glm::vec3(0.15f, 0.1f, 0.0f));
        for (const glm::uvec3& t : b.triangles) a.triangles.push_back(t + glm::uvec3(base));
        a.rebuildTopology();
        a.recomputeAllNormals();
        Document d = makeDoc(std::move(a));
        d.sculptor.dyntopo.enabled = true;
        d.sculptor.dyntopo.detail = detail;
        double worst = 0.0;
        for (int pass = 0; pass < 3; ++pass) {
            d.sculptor.beginStroke(d.mesh, "Smooth");
            for (int i = 0; i < 60; ++i) {
                DabParams p;
                p.viewDir = glm::vec3(0, 0, -1);
                p.radius = 0.03f, p.strength = 1.0f, p.pressure = 1.0f;
                p.center = glm::vec3(-0.4f + 1.4f * float(i) / 59.0f, 0.1f * float(pass), 0.0f);
                RayHit hit;
                if (surfaceRaycast(d.mesh, d.bvh, p.center + glm::vec3(0, 0, 3), glm::vec3(0, 0, -1), hit)) p.center = hit.position;
                const auto t0 = std::chrono::steady_clock::now();
                d.sculptor.dab(d.mesh, d.bvh, BrushType::Smooth, p, Symmetry{false, false, false});
                worst = std::max(worst, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
            }
            d.undo.push(d.sculptor.endStroke());
        }
        size_t hub = 0;
        for (uint32_t v = 0; v < d.mesh.vertexCount(); ++v) hub = std::max(hub, d.mesh.vertexTriangles(v).size());
        std::printf("  detail %.1f: worst dab %.0f ms, most triangles at a vertex %zu, %zu triangles\n", detail, worst, hub, d.mesh.triangleCount());
        CHECK(worst < 1000.0); // (measured 8-12 ms: a stall is seconds)
        CHECK(hub <= 24);      // (measured 16-20; the fans of #244 were thousands)
        CHECK(nonFinite(d.mesh) == 0);
        CHECK(manifoldProblems(d.mesh) == 0);
    }
}
