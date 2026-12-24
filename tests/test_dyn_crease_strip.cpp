// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Dynamic + Smooth over what a dense model gets knotted with (GitHub #244, @cheteron 12-17: a very dense cube, Smooth with Dynamic at
// Detail 45; the faces coarsened but a strip of tiny triangles stayed along the crease). SF_STRIP_PRINT=1 prints every scene.
#include "TestHarness.h"

#include "core/Dyntopo.h"
#include "core/Primitives.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

using namespace sf;

namespace {

// Distance from p to the line through `a` along unit `dir`.
float lineDistance(const glm::vec3& p, const glm::vec3& a, const glm::vec3& dir) {
    const glm::vec3 d = p - a;
    return glm::length(d - dir * glm::dot(d, dir));
}

struct Strip {
    size_t crease = 0, creaseSmall = 0, face = 0, faceSmall = 0;
};

// Edges whose midpoint lies within `reach` of the crease line (x from -span to span): `crease` within 0.15 of `reach` of
// it, `face` the rest; `...Small` those shorter than `small`.
Strip measure(const Mesh& m, const glm::vec3& a, const glm::vec3& dir, float span, float reach, float small) {
    Strip s;
    for (const glm::uvec3& t : m.triangles)
        for (int c = 0; c < 3; ++c) {
            const uint32_t u = t[c], v = t[(c + 1) % 3];
            if (u > v) continue; // (each edge once: a closed mesh has both directions)
            const glm::vec3 mid = (m.positions[u] + m.positions[v]) * 0.5f;
            if (std::abs(glm::dot(mid - a, dir)) > span) continue;
            const float d = lineDistance(mid, a, dir);
            if (d > reach) continue;
            const bool tiny = glm::distance(m.positions[u], m.positions[v]) < small;
            if (d < 0.15f * reach) s.crease++, s.creaseSmall += tiny;
            else s.face++, s.faceSmall += tiny;
        }
    return s;
}

// Smooth strokes along the cube's top front edge (y = z = h), seen from the front and above, as the app places dabs.
void smoothAlongEdge(Document& d, float h, float radius, float span, int strokes, float strength) {
    const glm::vec3 dir = glm::normalize(glm::vec3(0.0f, -1.0f, -1.0f));
    for (int s = 0; s < strokes; ++s) {
        d.sculptor.beginStroke(d.mesh, "Smooth");
        const int n = std::max(1, int(2.0f * span / (radius * 0.15f)));
        for (int i = 0; i <= n; ++i) {
            const float x = (s % 2 ? span : -span) + (s % 2 ? -1.0f : 1.0f) * 2.0f * span * float(i) / float(n);
            RayHit hit;
            if (!d.bvh.raycast(d.mesh, glm::vec3(x, h, h) - dir * 3.0f, dir, hit)) continue;
            DabParams p;
            p.center = hit.position;
            p.viewDir = dir;
            p.radius = radius;
            p.strength = strength;
            p.strokeDelta = glm::vec3(2.0f * span / float(n), 0.0f, 0.0f);
            d.sculptor.dab(d.mesh, d.bvh, BrushType::Smooth, p, Symmetry{false, false, false});
        }
        d.undo.push(d.sculptor.endStroke());
    }
}

// Strokes of `type` on the top face (y = h) from `from` to `to` (x, z), seen from above.
void strokeTop(Document& d, BrushType type, float h, glm::vec2 from, glm::vec2 to, float radius, float strength, bool dyn, float detail, bool symX = false) {
    d.sculptor.dyntopo.enabled = dyn;
    d.sculptor.dyntopo.detail = detail;
    const glm::vec3 dir(0.0f, -1.0f, 0.0f);
    d.sculptor.beginStroke(d.mesh, brushName(type));
    const int n = std::max(1, int(glm::length(to - from) / (radius * 0.15f)));
    for (int i = 0; i <= n; ++i) {
        const glm::vec2 q = glm::mix(from, to, float(i) / float(n));
        RayHit hit;
        if (!d.bvh.raycast(d.mesh, glm::vec3(q.x, h + 3.0f, q.y), dir, hit)) continue;
        DabParams p;
        p.center = hit.position;
        p.viewDir = dir;
        p.radius = radius;
        p.strength = strength;
        p.strokeDelta = glm::vec3((to - from).x, 0.0f, (to - from).y) / float(n);
        d.sculptor.dab(d.mesh, d.bvh, type, p, Symmetry{symX, false, false});
    }
    d.undo.push(d.sculptor.endStroke());
}

// Edges whose two triangles face more than 90 degrees apart, within `reach` of `at`.
size_t foldsNear(const Mesh& m, const glm::vec3& at, float reach) {
    size_t folds = 0;
    for (uint32_t t = 0; t < m.triangleCount(); ++t) {
        const glm::uvec3 a = m.triangles[t];
        if (glm::distance(m.positions[a.x], at) > reach) continue;
        const glm::vec3 na = glm::cross(m.positions[a.y] - m.positions[a.x], m.positions[a.z] - m.positions[a.x]);
        for (int c = 0; c < 3; ++c)
            for (uint32_t u : m.vertexTriangles(a[c])) {
                if (u <= t) continue;
                const glm::uvec3 b = m.triangles[u];
                int shared = 0;
                for (int i = 0; i < 3; ++i)
                    for (int j = 0; j < 3; ++j) shared += a[i] == b[j];
                if (shared != 2) continue;
                const glm::vec3 nb = glm::cross(m.positions[b.y] - m.positions[b.x], m.positions[b.z] - m.positions[b.x]);
                folds += glm::dot(na, nb) < 0.0f;
            }
    }
    return folds / 2; // (each pair is met from two shared vertices)
}

size_t smallNear(const Mesh& m, const glm::vec3& at, float reach, float small) {
    size_t n = 0;
    for (const glm::uvec3& t : m.triangles)
        for (int c = 0; c < 3; ++c) {
            const uint32_t u = t[c], v = t[(c + 1) % 3];
            if (u < v && glm::distance(m.positions[u], at) < reach && glm::distance(m.positions[u], m.positions[v]) < small) ++n;
        }
    return n;
}


} // namespace

// A dense cube (86,700 triangles, as in the report), Smooth with Dynamic at Detail 45 along one edge: the strip along the edge
// coarsens as the faces beside it do. (With and without the cube's six face groups: a group border is a feature edge.)
TEST(dyn_crease_strip_invariant_smooth_coarsens_along_a_sharp_edge) {
    for (bool groups : {false, true}) {
        Mesh cube = makeCube(85, 2.0f);
        if (!groups) cube.facegroups.clear();
        cube.recomputeAllNormals();
        Document d = makeDoc(std::move(cube));
        d.sculptor.dyntopo.enabled = true;
        d.sculptor.dyntopo.detail = 0.45f;
        const float radius = 0.4f, span = 0.5f, cell = 2.0f / 85.0f;
        const glm::vec3 a(0.0f, 1.0f, 1.0f), axis(1.0f, 0.0f, 0.0f);
        const Strip before = measure(d.mesh, a, axis, span, 0.5f * radius, 1.5f * cell);
        smoothAlongEdge(d, 1.0f, radius, span, 4, 0.6f);
        const Strip after = measure(d.mesh, a, axis, span, 0.5f * radius, 1.5f * cell);
        if (std::getenv("SF_STRIP_PRINT"))
            std::printf("  edge, groups %d: small edges at the crease %zu -> %zu, beside it %zu -> %zu\n", int(groups), before.creaseSmall, after.creaseSmall,
                        before.faceSmall, after.faceSmall);
        CHECK(before.creaseSmall > 200);
        CHECK(after.faceSmall * 10 < before.faceSmall);
        CHECK(after.creaseSmall * 10 < before.creaseSmall);
        CHECK(foldsNear(d.mesh, glm::vec3(0.0f, 1.0f, 1.0f), 0.6f) == 0);
    }
}

// Crease (a fine groove, Dynamic on or off; and along the X mirror plane with symmetry on), then Smooth with Dynamic at Detail 45
// along it: inside the brush no edge stays under a quarter of the length asked for, and nothing is folded.
TEST(dyn_crease_strip_invariant_crease_then_smooth_leaves_no_strip) {
    for (int scene = 0; scene < 4; ++scene) {
        Mesh cube = makeCube(85, 2.0f);
        cube.recomputeAllNormals();
        Document d = makeDoc(std::move(cube));
        const bool creaseDyn = scene % 2, sym = scene >= 2;
        const float r = 0.4f;
        // (along x at z = 0 without symmetry; along z on the plane x = 0 with it)
        auto at = [&](float t) { return sym ? glm::vec2(0.0f, t) : glm::vec2(t, 0.0f); };
        strokeTop(d, BrushType::Crease, 1.0f, at(-0.8f), at(0.8f), 0.08f, 0.8f, creaseDyn, 0.6f, sym);
        d.sculptor.dyntopo.detail = 0.45f;
        const float small = 0.25f * dyntopoEdgeLength(d.sculptor.dyntopo, r, 2.0f * std::sqrt(3.0f)) * dyntopoSmoothScale(d.sculptor.dyntopo);
        const size_t before = smallNear(d.mesh, glm::vec3(0.0f, 1.0f, 0.0f), 0.3f, small);
        for (int k = 0; k < 4; ++k) strokeTop(d, BrushType::Smooth, 1.0f, at(k % 2 ? 0.6f : -0.6f), at(k % 2 ? -0.6f : 0.6f), r, 1.0f, true, 0.45f, sym);
        const size_t after = smallNear(d.mesh, glm::vec3(0.0f, 1.0f, 0.0f), 0.3f, small);
        const size_t folds = foldsNear(d.mesh, glm::vec3(0.0f, 1.0f, 0.0f), 0.6f);
        if (std::getenv("SF_STRIP_PRINT"))
            std::printf("  crease (Dynamic %d, symmetry %d): small edges %zu -> %zu, folds %zu, mesh %zu\n", int(creaseDyn), int(sym), before, after, folds,
                        d.mesh.triangleCount());
        CHECK(before > 100);
        CHECK(after == 0);
        CHECK(folds == 0);
    }
}

// A knot of folded, crossing triangles (each vertex of a patch thrown up to 1.5 cells), then Smooth with Dynamic at a Detail
// from coarse to the mesh's own: after two strokes nothing is folded.
TEST(dyn_crease_strip_invariant_a_folded_knot_clears_at_any_detail) {
    for (float detail : {0.45f, 0.7f, 1.0f}) {
        Mesh cube = makeCube(85, 2.0f);
        cube.facegroups.clear();
        const float cell = 2.0f / 85.0f;
        uint32_t s = 12345u;
        auto rnd = [&]() { s = s * 1664525u + 1013904223u; return float(s >> 8) / float(1 << 24) - 0.5f; };
        const glm::vec3 at(0.1f, 1.0f, 0.05f);
        for (glm::vec3& p : cube.positions)
            if (glm::distance(p, at) < 0.15f) p += glm::vec3(rnd(), rnd(), rnd()) * (3.0f * cell);
        cube.recomputeAllNormals();
        Document d = makeDoc(std::move(cube));
        const size_t before = foldsNear(d.mesh, at, 0.25f);
        for (int k = 0; k < 2; ++k) strokeTop(d, BrushType::Smooth, 1.0f, {-0.3f, 0.05f}, {0.5f, 0.05f}, 0.25f, 0.5f, true, detail);
        const size_t after = foldsNear(d.mesh, at, 0.25f);
        if (std::getenv("SF_STRIP_PRINT")) std::printf("  knot at Detail %.2f: folds %zu -> %zu\n", detail, before, after);
        CHECK(before > 100);
        CHECK(after == 0);
    }
}

// A blade: a cone pulled out of a dense sphere along +x, squashed flat in z to `flat` of its width (two sheets a hair apart, the
// "long thin spike"). Smooth strokes down it with Dynamic on: its reach never grows and is at most half of it after 8 strokes; then
// a stroke down each side rim (they were at the edge of the brush, where Smooth barely moves anything) and nothing is folded.
TEST(dyn_crease_strip_invariant_smooth_pulls_a_flat_blade_back_in) {
    for (float flat : {0.3f, 0.05f, 0.01f})
        for (float detail : {0.5f, 0.8f}) {
            Mesh sphere = makeIcosphere(6, 1.0f);
            const float radius = 0.1f, length = 5.0f;
            for (glm::vec3& q : sphere.positions) {
                if (q.x < 0.0f) continue;
                const float w = std::sqrt(q.y * q.y + q.z * q.z);
                if (w < radius) {
                    q += glm::normalize(q) * (length * radius * (1.0f - w / radius));
                    q.z *= flat + (1.0f - flat) * std::clamp((1.05f - q.x) / 0.05f, 0.0f, 1.0f);
                }
            }
            sphere.recomputeAllNormals();
            Document d = makeDoc(std::move(sphere));
            d.sculptor.dyntopo.enabled = true;
            d.sculptor.dyntopo.detail = detail;
            auto reach = [&]() {
                float x = 0.0f;
                for (const glm::vec3& q : d.mesh.positions) x = std::max(x, glm::length(q) - 1.0f);
                return x / radius;
            };
            std::vector<float> reaches{reach()};
            for (int pass = 0; pass < 8; ++pass) {
                d.sculptor.beginStroke(d.mesh, "Smooth");
                DabParams p;
                p.viewDir = glm::vec3(0, 0, -1);
                p.radius = 0.1f, p.strength = 1.0f, p.pressure = 1.0f;
                float x0 = 0.0f;
                for (const glm::vec3& q : d.mesh.positions) x0 = std::max(x0, q.x);
                const int steps = std::max(1, int((x0 - 0.9f) / 0.015f));
                p.strokeDelta = glm::vec3(-(x0 - 0.9f) / float(steps), 0.0f, 0.0f);
                for (int i = 0; i <= steps; ++i) {
                    p.center = glm::vec3(x0 + p.strokeDelta.x * float(i), 0.0f, 0.0f);
                    d.sculptor.dab(d.mesh, d.bvh, BrushType::Smooth, p, Symmetry{false, false, false});
                }
                d.undo.push(d.sculptor.endStroke());
                reaches.push_back(reach());
            }
            if (std::getenv("SF_STRIP_PRINT")) {
                std::printf("  blade %.2f thick, Detail %.1f, reach in radii:", flat, detail);
                for (float r : reaches) std::printf(" %.2f", r);
                std::printf("\n");
            }
            // The blade's side rims were at the brush's edge: one stroke down each side, as an artist would go over what is left.
            for (float y : {0.08f, -0.08f}) {
                d.sculptor.beginStroke(d.mesh, "Smooth");
                for (int i = 0; i <= 20; ++i) {
                    DabParams p;
                    p.viewDir = glm::vec3(0, 0, -1);
                    p.radius = 0.1f, p.strength = 1.0f, p.pressure = 1.0f;
                    p.center = glm::vec3(1.15f - 0.01f * float(i), y, 0.0f);
                    p.strokeDelta = glm::vec3(-0.01f, 0.0f, 0.0f);
                    d.sculptor.dab(d.mesh, d.bvh, BrushType::Smooth, p, Symmetry{false, false, false});
                }
                d.undo.push(d.sculptor.endStroke());
            }
            for (size_t i = 1; i < reaches.size(); ++i) CHECK(reaches[i] <= reaches[i - 1] + 1e-3f);
            CHECK(reaches.back() < 0.5f * reaches.front());
            CHECK(foldsNear(d.mesh, glm::vec3(1.0f, 0.0f, 0.0f), 0.3f) == 0);
        }
}
