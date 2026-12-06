// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Move and Elastic Grab on one connected mesh (a member's retest on a head sculpt: "the flattening and strong radius is
// still present", and a grab on the lower lip dragging the upper one).
//   - The reach: Elastic Grab ends at the brush circle (it used to carry the surface to 1.5 radii and more, 8% of the
//     move at the rim); Move already did.
//   - Surface distance: the falloff is measured along the surface from the grabbed point, so a sheet that lies close in
//     space but far along the surface (the other lip, joined to this one at the corner of the mouth) stays put, with
//     Connected only too, which cannot tell them apart on one mesh.
//   - What a grab keeps of the grabbed patch on a head: how far the tip stands out and the patch's total curvature.
#include "GeomInvariants.h"

#include "core/StarterMeshes.h"

#include <glm/gtc/constants.hpp>

#include <chrono>
#include <cstdlib>

using namespace sf;
using namespace sf::geom;

namespace {

constexpr Symmetry kNoSymmetry{false, false, false};

struct Grab {
    Document d;
    std::vector<glm::vec3> before, normals;
    glm::vec3 centre{0.0f}, drag{0.0f}, view{0.0f, 0.0f, -1.0f};
    float radius = 0.0f;
};

struct Options {
    bool connectedOnly = false, viewFalloff = false, surfaceDistance = false;
};

// A drag of `g.drag` (ten steps) from `g.centre` on the document's mesh, with Move (the app's own grab) or Elastic Grab
// (dabs along the drag).
void runGrab(Grab& g, BrushType type, const Options& o) {
    Mesh& m = g.d.mesh;
    g.before = m.positions;
    g.normals = m.normals;
    DabParams p;
    p.center = g.centre;
    p.viewDir = g.view;
    p.radius = g.radius;
    p.strength = 0.5f;
    p.connectedOnly = o.connectedOnly;
    p.viewFalloff = o.viewFalloff;
    p.surfaceDistance = o.surfaceDistance;
    g.d.sculptor.beginStroke(m, "grab");
    const int steps = 10;
    if (type == BrushType::Move) {
        g.d.sculptor.beginGrab(m, g.d.bvh, p, kNoSymmetry);
        for (int i = 0; i < steps; ++i) g.d.sculptor.grab(m, g.d.bvh, g.drag / float(steps));
    } else {
        for (int i = 0; i < steps; ++i) {
            p.strokeDelta = g.drag / float(steps);
            g.d.sculptor.dab(m, g.d.bvh, type, p, kNoSymmetry);
            p.center += p.strokeDelta;
        }
    }
    g.d.undo.push(g.d.sculptor.endStroke());
}

// A strip folded back on itself: an upper sheet (y = +gap/2) and a lower one (y = -gap/2), each `length` long and `width`
// wide, joined by a half-round at x = length (the corner of a mouth, a folded ear), one mesh. A point of the upper sheet is
// `gap` from the one under it in space, and the way round the bend along the surface.
struct Hairpin {
    Document d;
    std::vector<int> sheet; // 0: the upper sheet, 1: the lower, -1: the bend
};
Hairpin hairpin(float length, float gap, float width, float edge) {
    Hairpin h;
    Mesh m;
    const float bend = glm::pi<float>() * 0.5f * gap;
    const int nx = int(length / edge), nb = std::max(2, int(bend / edge)), nz = int(width / edge);
    // The profile as a polyline: upper sheet out to the bend, the bend, the lower sheet back.
    std::vector<glm::vec2> prof;
    std::vector<int> kind;
    for (int i = 0; i <= nx; ++i) prof.push_back({float(i) * length / float(nx), 0.5f * gap}), kind.push_back(0);
    for (int i = 1; i < nb; ++i) {
        const float a = glm::half_pi<float>() - glm::pi<float>() * float(i) / float(nb);
        prof.push_back({length + 0.5f * gap * std::cos(a), 0.5f * gap * std::sin(a)}), kind.push_back(-1);
    }
    for (int i = nx; i >= 0; --i) prof.push_back({float(i) * length / float(nx), -0.5f * gap}), kind.push_back(1);
    const int np = int(prof.size());
    for (int j = 0; j <= nz; ++j)
        for (int i = 0; i < np; ++i) {
            m.positions.push_back({prof[size_t(i)].x, prof[size_t(i)].y, float(j) * width / float(nz)});
            h.sheet.push_back(kind[size_t(i)]);
        }
    for (int j = 0; j < nz; ++j)
        for (int i = 0; i + 1 < np; ++i) {
            const uint32_t a = uint32_t(j * np + i), b = a + 1, c = uint32_t((j + 1) * np + i), e = c + 1;
            m.triangles.push_back({a, c, b});
            m.triangles.push_back({b, c, e});
        }
    m.rebuildTopology();
    m.recomputeAllNormals();
    BVH b;
    b.build(m);
    h.d.setMesh(std::move(m), "Sculpt", &b);
    return h;
}

size_t movedIn(const Grab& g, const Mesh& m, const std::vector<int>& sheet, int which) {
    size_t n = 0;
    for (uint32_t v = 0; v < m.vertexCount(); ++v)
        if (sheet[v] == which && glm::distance(m.positions[v], g.before[v]) > 1e-6f) ++n;
    return n;
}

// The starter head (one connected mesh): the nose, and the brush's radius a fraction of the head's height.
Grab headGrab(float radiusFraction, float dragRadii, const glm::vec3& dir) {
    Grab g;
    std::string error;
    CHECK(loadStarterMesh(*findStarterMesh("human-head"), g.d, -1, error));
    Mesh& m = g.d.mesh;
    glm::vec3 lo(1e9f), hi(-1e9f);
    for (const glm::vec3& p : m.positions) lo = glm::min(lo, p), hi = glm::max(hi, p);
    const float height = hi.y - lo.y;
    float best = -1e9f; // (the point of the middle strip, x near 0, y in the middle third, that sticks out furthest to the face's side)
    for (const glm::vec3& p : m.positions) {
        if (std::abs(p.x) > 0.04f * height || p.y < lo.y + 0.45f * height || p.y > lo.y + 0.75f * height) continue;
        if (p.z > best) best = p.z, g.centre = p;
    }
    g.radius = radiusFraction * height;
    g.drag = dir * dragRadii * g.radius;
    return g;
}

// The edges between the vertices that started within `radius` of `centre`: the normal turn across each, summed (the patch's
// total curvature: sliding it keeps it, flattening it loses it).
double totalTurn(const Mesh& m, const std::vector<glm::vec3>& n, const std::vector<glm::vec3>& start, const glm::vec3& centre, float radius) {
    double sum = 0.0;
    for (uint32_t v = 0; v < m.vertexCount(); ++v) {
        if (glm::distance(start[v], centre) > radius) continue;
        for (uint32_t u : m.neighbors(v))
            if (u > v && glm::distance(start[u], centre) <= radius) sum += std::acos(std::clamp(glm::dot(n[v], n[u]), -1.0f, 1.0f));
    }
    return sum;
}

// How far the grab vertex stands out of its surroundings along the view: its depth minus the mean depth of the vertices
// 0.8..1.0 radii from it (before the move): the nose's relief in the picture.
float relief(const std::vector<glm::vec3>& pos, const std::vector<glm::vec3>& start, const glm::vec3& centre, float radius,
             const glm::vec3& view, uint32_t tip) {
    double ring = 0.0;
    int n = 0;
    for (uint32_t v = 0; v < pos.size(); ++v) {
        const float d = glm::distance(start[v], centre) / radius;
        if (d < 0.8f || d > 1.0f) continue;
        ring += glm::dot(pos[v], -view), ++n;
    }
    return glm::dot(pos[tip], -view) - float(ring / std::max(n, 1));
}

const char* nameOf(BrushType t) { return t == BrushType::Move ? "Move" : "Elastic Grab"; }

} // namespace

// Surface distance on one mesh: the lower sheet of a hairpin lies 0.14 under the upper, inside the radius and joined to it
// through the bend (inside the radius too, so Connected only keeps it; by the surface the lower sheet is 0.32 away at best,
// more than the radius). Off, the grab carries it along; with Surface
// distance only the upper sheet moves, and the point under the cursor still follows the drag.
TEST(grab_surface_distance_keeps_the_other_sheet) {
    for (BrushType type : {BrushType::Move, BrushType::KelvinGrab}) {
        for (int mode = 0; mode < 3; ++mode) {
            Hairpin h = hairpin(0.35f, 0.14f, 0.5f, 0.01f);
            Grab g;
            g.d = std::move(h.d);
            g.centre = glm::vec3(0.25f, 0.07f, 0.25f);
            g.radius = 0.22f; // (the bend is 0.1 off: inside the sphere, so Connected only joins the sheets; round it the lower sheet is 0.32 away, more than the radius)
            g.view = glm::vec3(0.0f, -1.0f, 0.0f); // (looking down at the upper sheet)
            g.drag = glm::vec3(0.0f, 0.0f, 0.3f * g.radius);
            Options o;
            o.connectedOnly = mode >= 1;
            o.surfaceDistance = mode == 2;
            runGrab(g, type, o);
            const Mesh& m = g.d.mesh;
            const size_t upper = movedIn(g, m, h.sheet, 0), lower = movedIn(g, m, h.sheet, 1);
            std::printf("  %s, %s: %zu points of the upper sheet moved, %zu of the lower\n", nameOf(type),
                        mode == 0 ? "plain" : mode == 1 ? "Connected only" : "Surface distance", upper, lower);
            CHECK(upper > 100);
            if (mode < 2) {
                CHECK(lower > 100); // (in reach in space, and joined through the bend: it goes along)
            } else {
                // (the lower sheet's bend end may move a trace: the gate is smoothed over the neighbours; at most a few percent of the drag)
                float lowerMax = 0.0f;
                for (uint32_t v = 0; v < m.vertexCount(); ++v)
                    if (h.sheet[v] == 1) lowerMax = std::max(lowerMax, glm::distance(m.positions[v], g.before[v]) / glm::length(g.drag));
                std::printf("    the other sheet moves at most %.3f of the drag (%zu points)\n", lowerMax, lower);
                CHECK(lowerMax < 0.05f);
                uint32_t at = 0; // (the point under the cursor follows the drag: by the whole of it for Move, nearly for Elastic Grab)
                for (uint32_t v = 1; v < m.vertexCount(); ++v)
                    if (glm::distance(g.before[v], g.centre) < glm::distance(g.before[at], g.centre)) at = v;
                const float follow = glm::dot(m.positions[at] - g.before[at], g.drag) / glm::dot(g.drag, g.drag);
                std::printf("    the grabbed point follows %.2f of the drag\n", follow);
                CHECK(follow > 0.9f && follow < 1.05f);
            }
        }
    }
}

// Elastic Grab ends at the brush circle: on a head, a small pull moves nothing beyond the radius and the rim (0.9 to 1 radius)
// keeps a few percent of the move at most (8% before). Move did already (its curve is 0 at the radius). A big pull
// keeps the patch what it had: the nose still stands out of its surroundings and the patch's total curvature holds.
TEST(grab_reach_matches_the_circle_on_a_head) {
    for (BrushType type : {BrushType::Move, BrushType::KelvinGrab}) {
        for (const glm::vec3 dir : {glm::vec3(1, 0, 0), glm::vec3(0, 1, 0)}) {
            {
                Grab g = headGrab(0.18f, 0.05f, dir);
                runGrab(g, type, {});
                const Mesh& m = g.d.mesh;
                const float dragLen = glm::length(g.drag);
                float beyond = 0.0f, rim = 0.0f;
                int rimN = 0;
                for (uint32_t v = 0; v < m.vertexCount(); ++v) {
                    const float d = glm::distance(g.before[v], g.centre) / g.radius;
                    const float k = glm::distance(m.positions[v], g.before[v]) / dragLen;
                    if (d > 1.0f + 0.05f + 1e-3f) beyond = std::max(beyond, k); // (the load point has moved 0.05 radii)
                    if (d > 0.9f && d <= 1.0f) rim += k, ++rimN;
                }
                std::printf("  %s drag %s on the head: beyond the radius %.3f of the drag, the rim's mean %.3f\n", nameOf(type),
                            dir.x != 0.0f ? "x" : "y", beyond, rimN ? rim / float(rimN) : 0.0f);
                CHECK(beyond < 0.005f);
                CHECK(rimN > 0 && rim / float(rimN) < 0.02f);
            }
            {
                Grab g = headGrab(0.18f, 0.5f, dir);
                runGrab(g, type, {});
                const Mesh& m = g.d.mesh;
                uint32_t tip = 0;
                for (uint32_t v = 1; v < m.vertexCount(); ++v)
                    if (glm::distance(g.before[v], g.centre) < glm::distance(g.before[tip], g.centre)) tip = v;
                const float r0 = relief(g.before, g.before, g.centre, g.radius, g.view, tip);
                const float r1 = relief(m.positions, g.before, g.centre, g.radius, g.view, tip);
                const double t0 = totalTurn(m, g.normals, g.before, g.centre, 0.5f * g.radius);
                const double t1 = totalTurn(m, m.normals, g.before, g.centre, 0.5f * g.radius);
                std::printf("  %s drag %s on the head, half a radius: tip relief %.3f -> %.3f R, patch curvature kept %.2f\n", nameOf(type),
                            dir.x != 0.0f ? "x" : "y", r0 / g.radius, r1 / g.radius, t1 / t0);
                CHECK(r1 > 0.95f * r0); // the nose has not flattened against its surroundings
                CHECK(t1 > 0.9 * t0);   // the grabbed patch keeps its curvature
                CHECK(foldedFaces(g.before, m) == 0);
            }
        }
    }
}

// Surface distance is worked out once, at the press: on a 1.3M-triangle sphere with a brush a fifth of its width, how long the
// press takes with it on and off (the numbers print; SF_BENCH_LIMITS=1 holds the press under 0.25 s on this machine's tier).
TEST(grab_surface_distance_press_cost) {
    Document d = denseSphere();
    DabParams p;
    p.center = glm::normalize(glm::vec3(0.5f, 0.1f, 0.86f));
    p.viewDir = glm::vec3(0.0f, 0.0f, -1.0f);
    p.radius = 0.4f;
    p.strength = 0.5f;
    double ms[2] = {};
    size_t moved[2] = {};
    for (int on = 0; on < 2; ++on) {
        p.surfaceDistance = on == 1;
        d.sculptor.beginStroke(d.mesh, "grab");
        const auto t0 = std::chrono::steady_clock::now();
        d.sculptor.beginGrab(d.mesh, d.bvh, p, kNoSymmetry);
        ms[on] = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        moved[on] = d.sculptor.grabVertices();
        d.undo.push(d.sculptor.endStroke());
    }
    std::printf("  press on %zu vertices: %.1f ms, Surface distance on (%zu vertices): %.1f ms\n", d.mesh.vertexCount(), ms[0], moved[1], ms[1]);
    CHECK(moved[1] > 0 && moved[1] <= moved[0]);
    if (std::getenv("SF_BENCH_LIMITS")) CHECK(ms[1] < 250.0);
}

// Surface distance on a pull that travels (artist-qa: a sawtooth step across the chin with Elastic Grab, from a gate fixed on the
// press's region): a long drag down from the lower lip, a brush covering the mouth and the chin. The displacement's own
// umbrella (edgeOutliers) in the head's rim ring is no worse with the option on than off, and Move too.
TEST(grab_surface_distance_leaves_no_step_on_a_long_pull) {
    for (BrushType type : {BrushType::Move, BrushType::KelvinGrab}) {
        float worst[2] = {};
        int spikes[2] = {};
        for (int on = 0; on < 2; ++on) {
            Grab g = headGrab(0.2f, 1.0f, glm::normalize(glm::vec3(0.25f, -1, 0)));
            // the lower lip: below the nose, a fifth of the head's height down
            glm::vec3 lo(1e9f), hi(-1e9f);
            for (const glm::vec3& p : g.d.mesh.positions) lo = glm::min(lo, p), hi = glm::max(hi, p);
            g.centre.y -= 0.17f * (hi.y - lo.y);
            Options o;
            o.surfaceDistance = on == 1;
            runGrab(g, type, o);
            // the displacement's umbrella (a vertex's move less the mean of its ring's), in mean edges, over every vertex that moved or has a neighbour that did
            const Mesh& m = g.d.mesh;
            const float edge = meanEdge(m);
            for (uint32_t v = 0; v < m.vertexCount(); ++v) {
                auto ring = m.neighbors(v);
                if (ring.empty()) continue;
                glm::vec3 mean(0.0f);
                bool any = glm::distance(m.positions[v], g.before[v]) > 0.0f;
                for (uint32_t u : ring) mean += m.positions[u] - g.before[u], any = any || glm::distance(m.positions[u], g.before[u]) > 0.0f;
                if (!any) continue;
                const float o = glm::length((m.positions[v] - g.before[v]) - mean / float(ring.size())) / edge;
                worst[on] = std::max(worst[on], o);
                spikes[on] += o > kSpike;
            }
        }
        std::printf("  %s long pull from the lower lip: ring spikes %d (worst %.2f edges) off, %d (worst %.2f) with Surface distance\n",
                    nameOf(type), spikes[0], worst[0], spikes[1], worst[1]);
        CHECK(worst[1] <= std::max(worst[0] * 1.5f, kSpike)); // (no step the gate adds: under a quarter of an edge, or 1.5 x without it)
    }
}
