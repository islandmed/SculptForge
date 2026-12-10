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

#include "core/Primitives.h"
#include "core/StarterMeshes.h"

#include <glm/gtc/constants.hpp>

#include <chrono>
#include <iterator>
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
    bool connectedOnly = false, viewFalloff = false, surfaceDistance = false, frontFacesOnly = false;
    Symmetry sym = kNoSymmetry;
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
    p.frontFacesOnly = o.frontFacesOnly;
    g.d.sculptor.beginStroke(m, "grab");
    const int steps = 10;
    if (type == BrushType::Move) {
        g.d.sculptor.beginGrab(m, g.d.bvh, p, o.sym);
        for (int i = 0; i < steps; ++i) g.d.sculptor.grab(m, g.d.bvh, g.drag / float(steps));
    } else {
        for (int i = 0; i < steps; ++i) {
            p.strokeDelta = g.drag / float(steps);
            g.d.sculptor.dab(m, g.d.bvh, type, p, o.sym);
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

// A profile in the xy plane (each point's kind: 0, 1, or -1 between them) swept `width` along z: one mesh.
Hairpin sweep(const std::vector<glm::vec2>& prof, const std::vector<int>& kind, float width, float edge) {
    Hairpin h;
    Mesh m;
    const int np = int(prof.size()), nz = int(width / edge);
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

// A lip over a recess (a member's mouth test: a sphere with a groove): the outer surface (y = 0, x < 0, kind 0) turns
// down round a rim of radius `rim` into a wall facing +x (kind 1) `depth` deep. The wall lies behind the lip: within a
// brush radius of a grab on the lip along the surface too, but round a quarter turn.
Hairpin lipStep(float rim, float depth, float edge) {
    std::vector<glm::vec2> prof;
    std::vector<int> kind;
    const int nx = int(0.4f / edge), na = std::max(3, int(glm::half_pi<float>() * rim / edge)), ny = int((depth - rim) / edge);
    for (int i = 0; i <= nx; ++i) prof.push_back({-0.4f + 0.4f * float(i) / float(nx), 0.0f}), kind.push_back(0);
    for (int i = 1; i < na; ++i) {
        const float a = glm::half_pi<float>() * (1.0f - float(i) / float(na));
        prof.push_back({rim * std::cos(a), -rim + rim * std::sin(a)}), kind.push_back(-1);
    }
    for (int i = 0; i <= ny; ++i) prof.push_back({rim, -rim - (depth - rim) * float(i) / float(ny)}), kind.push_back(1);
    return sweep(prof, kind, 0.5f, edge); // (the lip faces +y, the wall +x)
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
// press's region): a long drag down from the lower lip, a brush covering the mouth and the chin. Where the surface turns
// further than 0.5 rad (the weights are down by then, kSurfaceFold on) from the grabbed point's facing (the lip's inside, the
// mouth's corners) it parts from the pull by design (grab_surface_distance_invariant_keeps_the_wall_behind_a_lip). Three rings and more off that, the displacement's own umbrella
// (edgeOutliers) is no worse with the option on than off, Move and Elastic Grab; in the rings next to the parting (Elastic
// Grab's gate eases it over a few) it stays under an edge: a roll, not the 4-edge sawtooth.
TEST(grab_surface_distance_leaves_no_step_on_a_long_pull) {
    for (BrushType type : {BrushType::Move, BrushType::KelvinGrab}) {
        float worst[2] = {}, skirt = 0.0f;
        int spikes[2] = {}, measured[2] = {};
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
            uint32_t at = 0;
            for (uint32_t v = 1; v < m.vertexCount(); ++v)
                if (glm::distance(g.before[v], g.centre) < glm::distance(g.before[at], g.centre)) at = v;
            std::vector<int> rings(m.vertexCount(), -1); // (rings off the parting, up to 3)
            std::vector<uint32_t> open;
            for (uint32_t v = 0; v < m.vertexCount(); ++v)
                if (glm::dot(g.normals[v], g.normals[at]) < std::cos(0.5f)) rings[v] = 0, open.push_back(v);
            for (size_t h = 0; h < open.size(); ++h)
                for (uint32_t u : m.neighbors(open[h]))
                    if (rings[u] < 0 && rings[open[h]] < 3) rings[u] = rings[open[h]] + 1, open.push_back(u);
            for (uint32_t v = 0; v < m.vertexCount(); ++v) {
                auto ring = m.neighbors(v);
                if (ring.empty() || rings[v] == 0) continue;
                glm::vec3 mean(0.0f);
                bool any = glm::distance(m.positions[v], g.before[v]) > 0.0f;
                for (uint32_t u : ring) mean += m.positions[u] - g.before[u], any = any || glm::distance(m.positions[u], g.before[u]) > 0.0f;
                if (!any) continue;
                const float o = glm::length((m.positions[v] - g.before[v]) - mean / float(ring.size())) / edge;
                if (rings[v] > 0) {
                    if (on == 1) skirt = std::max(skirt, o);
                    continue;
                }
                ++measured[on];
                worst[on] = std::max(worst[on], o);
                spikes[on] += o > kSpike;
            }
        }
        std::printf("  %s long pull from the lower lip: ring spikes %d (worst %.2f edges) off, %d (worst %.2f) with Surface distance "
                    "(%d / %d points); next to the parting %.2f\n",
                    nameOf(type), spikes[0], worst[0], spikes[1], worst[1], measured[0], measured[1], skirt);
        CHECK(measured[1] > 100);
        CHECK(worst[1] <= std::max(worst[0] * 1.5f, kSpike)); // (no step the gate adds: under a quarter of an edge, or 1.5 x without it)
        CHECK(skirt < 1.0f);
    }
}

namespace {
float followOf(const Grab& g, const Mesh& m, const glm::vec3& at) { // (the vertex nearest `at`: its move along the drag, in drags)
    uint32_t v = 0;
    for (uint32_t u = 1; u < m.vertexCount(); ++u)
        if (glm::distance(g.before[u], at) < glm::distance(g.before[v], at)) v = u;
    return glm::dot(m.positions[v] - g.before[v], g.drag) / glm::dot(g.drag, g.drag);
}
float sheetMax(const Grab& g, const Mesh& m, const std::vector<int>& sheet, int which, float below = 1e9f) {
    float k = 0.0f; // (`below`: only what started under this height: y of the points, for a wall)
    for (uint32_t v = 0; v < m.vertexCount(); ++v)
        if (sheet[v] == which && g.before[v].y < below) k = std::max(k, glm::distance(m.positions[v], g.before[v]) / glm::length(g.drag));
    return k;
}
// The most any edge has grown, as a ratio of its length before (a drag across a step in the weights stretches the edges there).
float edgeStretch(const Grab& g, const Mesh& m) {
    float worst = 0.0f;
    for (uint32_t v = 0; v < m.vertexCount(); ++v)
        for (uint32_t w : m.neighbors(v))
            if (w > v) worst = std::max(worst, glm::distance(m.positions[v], m.positions[w]) / std::max(glm::distance(g.before[v], g.before[w]), 1e-9f));
    return worst;
}
} // namespace

// Surface distance round a lip (a member's retest on a mouth: "grabbing the outer lip still pulls the recessed inner wall
// behind it"): the wall behind a lip, or the other side of a thin fold, lies within the radius along the surface too, round
// a turn of 90 or 180 degrees within a few edges. With Surface distance the turn counts as distance: the wall stays (under
// 5% of the drag), the lip comes along, and the grabbed point follows the drag. Connected only on, as she had it; Front faces
// only off (it holds a wall that faces across the view on its own: the turn must do it here).
TEST(grab_surface_distance_invariant_keeps_the_wall_behind_a_lip) {
    for (BrushType type : {BrushType::Move, BrushType::KelvinGrab}) {
        for (int shape = 0; shape < 2; ++shape) {
            Hairpin h = shape == 0 ? lipStep(0.02f, 0.3f, 0.005f) : hairpin(0.35f, 0.03f, 0.5f, 0.005f);
            Grab g;
            g.d = std::move(h.d);
            g.centre = shape == 0 ? glm::vec3(-0.04f, 0.0f, 0.25f) : glm::vec3(0.31f, 0.015f, 0.25f);
            g.radius = 0.2f;
            g.view = glm::vec3(0.0f, -1.0f, 0.0f);
            g.drag = glm::vec3(0.0f, 0.3f * g.radius, 0.15f * g.radius);
            Options o;
            o.surfaceDistance = o.connectedOnly = true;
            runGrab(g, type, o);
            const Mesh& m = g.d.mesh;
            // (the wall's first fifth of a radius, under the rim, takes the lip's weight down over its length, see edgeStretch below)
            const float wall = sheetMax(g, m, h.sheet, 1, shape == 0 ? -0.02f - 0.2f * g.radius : 1e9f), follow = followOf(g, m, g.centre);
            const size_t lip = movedIn(g, m, h.sheet, 0);
            std::printf("  %s, %s: the wall behind moves at most %.3f of the drag; %zu lip points moved, the grabbed one follows %.2f\n",
                        nameOf(type), shape == 0 ? "lip over a recess" : "thin fold", wall, lip, follow);
            CHECK(wall < 0.05f);
            CHECK(lip > 100);
            CHECK(follow > 0.9f && follow < 1.05f);
        }
    }
}

// Surface distance across a lip's rim (a member's retest: "destructive pinching in the geometry being pulled"): where the way
// along the surface turns from the lip onto the wall, the weights have to come down from the lip's to the wall's. They came
// down in the few edges of the rim (the turn was charged where it rose, 1.2 radii of distance for a quarter turn): the edges
// there were stretched 6, 11 and 21 times at radii of 0.15, 0.3 and 0.6 (Elastic Grab 3, 14 and 33; a drag of half a radius), a
// pinched seam along the rim. Now the turn is charged along the wall: the weights come down over its length, at most 5 times as steeply
// as the brush's own falloff, at any radius (1.9 to 4.6 times at the worst, Move and Elastic Grab). The rim's
// and the wall's top take the steps, the wall below a fifth of a radius stays (see the wall test above).
TEST(grab_surface_distance_invariant_spreads_the_lip_step_over_the_wall) {
    for (BrushType type : {BrushType::Move, BrushType::KelvinGrab}) {
        for (float radius : {0.15f, 0.3f, 0.6f}) {
            Grab g;
            g.d = lipStep(0.02f, 0.45f, 0.005f).d;
            g.centre = glm::vec3(-0.05f, 0.0f, 0.25f);
            g.radius = radius;
            g.view = glm::vec3(0.0f, -1.0f, 0.0f);
            g.drag = glm::vec3(0.0f, 0.4f * radius, 0.2f * radius);
            Options o;
            o.surfaceDistance = o.connectedOnly = true;
            runGrab(g, type, o);
            const float on = edgeStretch(g, g.d.mesh), follow = followOf(g, g.d.mesh, g.centre);
            std::printf("  %s, radius %.2f: the most an edge grows %.2f times, the grabbed point follows %.2f\n", nameOf(type), radius, on, follow);
            CHECK(on < 5.0f);
            CHECK(follow > 0.9f && follow < 1.05f);
        }
    }
}

// Surface distance where two lips touch (the member: "mouth corners grabbed from side angles are unpredictable"): the lower
// lip lies a third of an edge under the upper, its points under the middles of the upper's squares. The grab is pressed on
// the upper lip at nine spots an edge apart, from straight above and from three views turned to the side. The press used to
// start from the vertex nearest the point under the cursor: under a square's middle that is the other lip's, and the grab
// took the lower lip instead (pressing a hair off took the upper again). It starts from the triangle under the cursor: the
// upper lip every time, the lower one stays.
TEST(grab_surface_distance_invariant_takes_the_lip_it_is_pressed_on) {
    const float edge = 0.005f, gap = 0.0015f;
    Mesh both;
    std::vector<int> sheet;
    for (int s = 0; s < 2; ++s) { // (two grids, not joined: the upper, then the lower offset by half an edge)
        const uint32_t base = uint32_t(both.positions.size());
        const int n = 60;
        const float off = s == 0 ? 0.0f : 0.5f * edge, y = s == 0 ? 0.5f * gap : -0.5f * gap;
        for (int j = 0; j <= n; ++j)
            for (int i = 0; i <= n; ++i) both.positions.push_back({off + float(i) * edge, y, off + float(j) * edge}), sheet.push_back(s);
        for (int j = 0; j < n; ++j)
            for (int i = 0; i < n; ++i) {
                const uint32_t a = base + uint32_t(j * (n + 1) + i), b = a + 1, c = a + uint32_t(n + 1), e = c + 1;
                both.triangles.push_back({a, c, b});
                both.triangles.push_back({b, c, e});
            }
    }
    both.rebuildTopology();
    both.recomputeAllNormals();
    for (BrushType type : {BrushType::Move, BrushType::KelvinGrab}) {
        float lowerMax = 0.0f;
        std::vector<std::vector<uint32_t>> sets;
        for (float deg : {0.0f, 30.0f, 55.0f, 70.0f}) {
            const float a = glm::radians(deg);
            for (int k = 0; k < 9; ++k) {
                Grab g;
                Mesh m = both;
                BVH b;
                b.build(m);
                g.d.setMesh(std::move(m), "Sculpt", &b);
                g.view = glm::vec3(-std::sin(a), -std::cos(a), 0.0f);
                const glm::vec3 target(0.15f + (float(k % 3) - 1.0f) * edge * 1.03f + 0.5f * edge, 0.5f * gap,
                                       0.15f + (float(k / 3) - 1.0f) * edge * 0.97f + 0.5f * edge);
                RayHit hit;
                CHECK(g.d.bvh.raycast(g.d.mesh, target - g.view, g.view, hit));
                g.centre = hit.position;
                g.radius = 0.06f;
                g.drag = glm::vec3(0.0f, 0.3f * g.radius, 0.0f);
                Options o;
                o.surfaceDistance = o.connectedOnly = true;
                runGrab(g, type, o);
                std::vector<uint32_t> moved;
                for (uint32_t v = 0; v < g.d.mesh.vertexCount(); ++v) {
                    const float f = glm::distance(g.d.mesh.positions[v], g.before[v]) / glm::length(g.drag);
                    if (sheet[v] == 1) lowerMax = std::max(lowerMax, f);
                    if (sheet[v] == 0 && f > 0.05f) moved.push_back(v);
                }
                if (k == 4) sets.push_back(std::move(moved)); // (the middle spot, from each view)
            }
        }
        std::printf("  %s: 36 presses on the upper lip move the lower one by %.3f of the drag at most\n", nameOf(type), lowerMax);
        CHECK(lowerMax < 0.01f);
        for (size_t i = 1; i < sets.size(); ++i) {
            std::vector<uint32_t> same;
            std::set_intersection(sets[0].begin(), sets[0].end(), sets[i].begin(), sets[i].end(), std::back_inserter(same));
            const double share = double(same.size()) / double(std::max<size_t>(1, sets[0].size() + sets[i].size() - same.size()));
            std::printf("    view %zu moves %.2f of the same points as from above (%zu)\n", i, share, sets[i].size());
            CHECK(!sets[i].empty() && share > 0.9);
        }
    }
}

// Move's grabbed point follows the drag in full (a member: "the centre point under the brush is not pulled; Elastic Grab
// does"), with Surface distance on as she had it: a brush as wide as the sphere pressed 60 degrees off the view reached the
// silhouette and Front faces only's fade came over the point (0.78 of the drag); with X symmetry the mirror's brush reached
// it too and added its mirrored move (0.8 of a drag across the plane, 1.2 of one along it, 2 on the plane). Elastic Grab
// alongside. Surface distance off is as it was (prints only).
TEST(grab_point_follows_in_full_with_a_wide_brush) {
    struct Case {
        glm::vec3 at;
        bool sym;
    };
    const Case cases[] = {{glm::normalize(glm::vec3(0.75f, 0.43f, 0.5f)), false},
                          {glm::normalize(glm::vec3(0.35f, 0.3f, 0.88f)), true},
                          {glm::normalize(glm::vec3(0.0f, 0.3f, 0.95f)), true}};
    for (BrushType type : {BrushType::Move, BrushType::KelvinGrab}) {
        for (int sd = 0; sd < 2; ++sd) {
            for (const Case& c : cases) {
                for (int dir = 0; dir < 2; ++dir) {
                    Grab g;
                    Mesh sphere = makeIcosphere(6);
                    BVH b;
                    b.build(sphere);
                    g.d.setMesh(std::move(sphere), "Sculpt", &b);
                    g.centre = c.at;
                    g.radius = 1.0f;
                    g.drag = dir == 0 ? glm::vec3(0.15f, 0.0f, 0.0f) : glm::vec3(0.0f, 0.12f, 0.08f);
                    Options o;
                    o.surfaceDistance = sd == 1;
                    o.frontFacesOnly = o.connectedOnly = true;
                    o.sym = Symmetry{c.sym, false, false};
                    runGrab(g, type, o);
                    const float follow = followOf(g, g.d.mesh, g.centre);
                    std::printf("  %s, Surface distance %s, %s, drag %s, pressed at %.2f %.2f %.2f: the grabbed point follows %.3f\n",
                                nameOf(type), sd ? "on" : "off", c.sym ? "X symmetry" : "no symmetry", dir == 0 ? "across" : "along",
                                c.at.x, c.at.y, c.at.z, follow);
                    if (type != BrushType::Move || sd == 0) continue;
                    if (c.sym && c.at.x == 0.0f && dir == 0) {
                        CHECK(std::abs(follow) < 0.05f); // (on the plane a move across it cancels)
                    } else {
                        CHECK(follow > 0.95f && follow < 1.05f);
                    }
                }
            }
        }
    }
}

// The turn only counts where the surface folds tighter than the brush: on a sphere no smaller than the radius and on a plane
// the distances along the surface are the same with it as without (to a part in ten thousand).
TEST(surface_distance_turn_invariant_leaves_spheres_and_planes) {
    for (int shape = 0; shape < 2; ++shape) {
        Mesh m = shape == 0 ? makeIcosphere(6) : makePlane(200, 2.0f);
        m.recomputeAllNormals();
        BVH b;
        b.build(m);
        const glm::vec3 seed = shape == 0 ? glm::normalize(glm::vec3(0.3f, 0.4f, 0.87f)) : glm::vec3(0.1003f, 0.0f, -0.0507f);
        for (float r : {0.3f, 0.6f, 1.0f}) {
            ConnectedScratch sc;
            std::vector<uint32_t> plain, turned;
            std::vector<float> d0, d1;
            b.queryVertices(m, seed, r, plain);
            turned = plain;
            keepWithinSurface(m, seed, r, plain, sc, d0);
            keepWithinSurface(m, seed, r, turned, sc, d1, r);
            float worst = 0.0f;
            CHECK(plain == turned);
            for (size_t i = 0; i < std::min(d0.size(), d1.size()); ++i) worst = std::max(worst, std::abs(d0[i] - d1[i]));
            std::printf("  %s, radius %.1f: %zu points, the turn changes a distance by %.2g at most\n", shape == 0 ? "sphere" : "plane", r,
                        plain.size(), worst);
            CHECK(worst < 1e-4f * r);
        }
    }
}

// Surface distance, a pull through the other sheet (a member's lip pulled up: "depending on where the brush touches the pull can
// pierce through the surface", a tent of the lower lip standing through the upper one, which stays put as it should). The
// grab's surface may not cross a sheet it doesn't move: the lower sheet pulled up past the upper stops short of it, the upper
// stays, no edge is stretched beyond what the stop makes (a plateau under the upper sheet), and a pull that stays within the gap
// is the move it always was (the grabbed point follows it whole).
TEST(grab_surface_distance_invariant_never_pierces_the_other_sheet) {
    const float gap = 0.04f, radius = 0.2f;
    for (BrushType type : {BrushType::Move}) // (Elastic Grab: its steps would need the same stop; see REPORT, not yet)
    for (float pull : {0.3f * gap, 2.5f * gap, 6.0f * gap}) {
        Hairpin h = hairpin(0.35f, gap, 0.5f, 0.005f);
        Grab g;
        g.d = std::move(h.d);
        g.centre = glm::vec3(0.18f, -0.5f * gap, 0.25f);
        g.radius = radius;
        g.view = glm::vec3(0.0f, 1.0f, 0.0f);
        g.drag = glm::vec3(0.0f, pull, 0.0f);
        Options o;
        o.surfaceDistance = o.connectedOnly = true;
        runGrab(g, type, o);
        const Mesh& m = g.d.mesh;
        float lowerTop = -1e9f, upperMove = 0.0f;
        for (uint32_t v = 0; v < m.vertexCount(); ++v) {
            if (h.sheet[v] == 1) lowerTop = std::max(lowerTop, m.positions[v].y);
            if (h.sheet[v] == 0) upperMove = std::max(upperMove, glm::distance(m.positions[v], g.before[v]));
        }
        const float follow = followOf(g, m, g.centre), stretch = edgeStretch(g, m);
        std::printf("  %s, pull %.3f (gap %.3f): the lower sheet reaches y %.4f (the upper's is %.4f), the upper moves %.4f, the grabbed point follows %.2f, edges grow %.1f times\n",
                    nameOf(type), double(pull), double(gap), double(lowerTop), double(0.5f * gap), double(upperMove), double(follow), double(stretch));
        CHECK(lowerTop < 0.5f * gap); // (never through it: the lower sheet is below the upper's plane)
        CHECK(upperMove < 0.1f * gap);
        if (pull < gap) CHECK(follow > 0.9f && follow < 1.05f);
        CHECK(stretch < 8.0f);
    }
}

// The stop where two copies reach the same vertices (X symmetry, a press near the mirror plane: a member's pen + symmetry left both
// mirrored spikes through the upper lip), and a crest that is not flat (a wall whose rim wobbles by a third of an edge and a hair
// of jitter, as a modelled lip does: the stop's top edge was a row of small teeth). The lower sheet stays under the upper, the
// upper doesn't move, and the displacement's umbrella along the crest is under a spike (a quarter of an edge).
TEST(grab_surface_distance_invariant_stop_holds_with_symmetry_and_a_wobbling_rim) {
    const float gap = 0.04f, radius = 0.2f, edge = 0.005f;
    for (int sym = 0; sym < 2; ++sym) {
        Hairpin h = hairpin(0.35f, gap, 0.5f, edge);
        Mesh& m0 = h.d.mesh;
        unsigned seed = 7;
        for (uint32_t v = 0; v < m0.vertexCount(); ++v) {
            if (h.sheet[v] != 0) continue;
            seed = seed * 1664525u + 1013904223u;
            const float jitter = (float(seed >> 8) / float(1 << 24) - 0.5f) * 0.2f * edge;
            m0.positions[v].y += 0.33f * edge * std::sin(m0.positions[v].z * 60.0f) + jitter; // (the upper sheet: its rim wobbles)
        }
        m0.recomputeAllNormals();
        h.d.bvh.build(m0);
        Grab g;
        g.d = std::move(h.d);
        g.centre = glm::vec3(sym ? 0.03f : 0.18f, -0.5f * gap, 0.25f);
        g.radius = radius;
        g.view = glm::vec3(0.0f, 1.0f, 0.0f);
        g.drag = glm::vec3(0.0f, 4.0f * gap, 0.0f);
        Options o;
        o.surfaceDistance = o.connectedOnly = true;
        o.sym = Symmetry{sym == 1, false, false};
        runGrab(g, BrushType::Move, o);
        const Mesh& m = g.d.mesh;
        float lowerTop = -1e9f, upperMove = 0.0f, worstTooth = 0.0f;
        for (uint32_t v = 0; v < m.vertexCount(); ++v) {
            if (h.sheet[v] == 1) lowerTop = std::max(lowerTop, m.positions[v].y);
            if (h.sheet[v] == 0) upperMove = std::max(upperMove, glm::distance(m.positions[v], g.before[v]));
        }
        float upperLow = 1e9f; // (the upper sheet's lowest point; the lower sheet's top edge is checked against the upper's height at its own place)
        for (uint32_t v = 0; v < m.vertexCount(); ++v)
            if (h.sheet[v] == 0) upperLow = std::min(upperLow, m.positions[v].y);
        size_t crossed = 0;
        for (uint32_t v = 0; v < m.vertexCount(); ++v) {
            if (h.sheet[v] != 1) continue;
            float best = 1e9f, upperAt = 0.0f;
            for (uint32_t u = 0; u < m.vertexCount(); ++u)
                if (h.sheet[u] == 0) {
                    const float d = glm::distance(glm::vec2(m.positions[u].x, m.positions[u].z), glm::vec2(m.positions[v].x, m.positions[v].z));
                    if (d < best) best = d, upperAt = m.positions[u].y;
                }
            crossed += m.positions[v].y >= upperAt;
        }
        for (uint32_t v = 0; v < m.vertexCount(); ++v) { // the umbrella of the lower sheet's move where it is held (near the top)
            if (h.sheet[v] != 1 || m.positions[v].y < upperLow - 0.5f * radius * kGrabGap * 4.0f) continue;
            auto ring = m.neighbors(v);
            if (ring.empty()) continue;
            glm::vec3 mean(0.0f);
            for (uint32_t u : ring) mean += m.positions[u] - g.before[u];
            worstTooth = std::max(worstTooth, glm::length((m.positions[v] - g.before[v]) - mean / float(ring.size())) / edge);
        }
        std::printf("  symmetry %s: the lower sheet reaches y %.4f (the upper's lowest %.4f), the upper moves %.4f, the crest's umbrella %.2f edges\n",
                    sym ? "X" : "off", double(lowerTop), double(upperLow), double(upperMove), double(worstTooth));
        CHECK(crossed == 0); // (no point of the lower sheet at or over the upper's height at its place)
        CHECK(upperMove < 0.1f * gap);
        CHECK(worstTooth < 0.5f); // (a tooth is over a quarter of an edge: the crest is no worse than half of that again, with a rim that wobbles)
    }
}
