// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Dynamic topology at a fine Detail over a coarse thin wall (GitHub #244 follow-up, @cheteron: a thin surface at low detail, then
// Smooth with Dynamic at high detail, knotted it). A split bent its midpoint along a rim's tilted normal and the relax slid rim
// vertices off both faces; the slivers that grew there crossed each other. The promise, on closed thin slabs:
//   flat      with the brush moving nothing, no vertex strays from the slab's faces by more than a fifth of its thickness
//   crossings triangles that cross another: none to speak of (before: thousands)
//   topology  closed, manifold, the same Euler characteristic
//   round     a coarse sphere refined by the same strokes still rounds out
// (At a coarse Detail the edges wanted are longer than the wall is thick; that case is better, not clean, and is not promised.)
#include "CreaseProbe.h"
#include "GeomInvariants.h"

#include "core/Dyntopo.h"

#include <cstdio>
#include <map>

using namespace sf;
using namespace sf::geom;

namespace {

// A closed slab of one face group (as Extract or Voxel Remesh leave it), `res` cells along every edge.
Mesh slab(int res, glm::vec3 size) {
    Mesh m = makeCube(res, 1.0f);
    for (glm::vec3& p : m.positions) p *= size;
    m.facegroups.clear();
    m.recomputeAllNormals();
    return m;
}

// Two Smooth strokes along the front face, as the app places dabs (every 0.15 of the radius), over both rims of a slab.
void smoothAcross(Document& d, float radius, float strength, float halfWidth, float secondY) {
    for (float y : {0.0f, secondY}) {
        d.sculptor.beginStroke(d.mesh, "Smooth");
        const float x0 = -halfWidth, x1 = halfWidth;
        const int n = std::max(1, int((x1 - x0) / (radius * 0.15f)));
        for (int i = 0; i <= n; ++i) {
            RayHit hit;
            const glm::vec3 dir(0.0f, 0.0f, -1.0f);
            if (!d.bvh.raycast(d.mesh, glm::vec3(x0 + (x1 - x0) * float(i) / float(n), y, 3.0f), dir, hit)) continue;
            DabParams p;
            p.center = hit.position;
            p.viewDir = dir;
            p.radius = radius;
            p.strength = strength;
            p.strokeDelta = glm::vec3((x1 - x0) / float(n), 0.0f, 0.0f);
            d.sculptor.dab(d.mesh, d.bvh, BrushType::Smooth, p, Symmetry{false, false, false});
        }
        d.undo.push(d.sculptor.endStroke());
    }
}

// V - E + F; `bad` counts directed edges without exactly one reverse (an open or non-manifold edge).
long euler(const Mesh& m, size_t& bad) {
    std::map<std::pair<uint32_t, uint32_t>, int> directed;
    std::vector<uint8_t> used(m.vertexCount(), 0);
    for (const glm::uvec3& t : m.triangles)
        for (int c = 0; c < 3; ++c) ++directed[{t[c], t[(c + 1) % 3]}], used[t[c]] = 1;
    bad = 0;
    for (const auto& [e, n] : directed)
        if (n != 1 || directed.count({e.second, e.first}) == 0) ++bad;
    long v = 0;
    for (uint8_t u : used) v += u;
    return v - long(directed.size() / 2) + long(m.triangleCount());
}

// The farthest any vertex is from the surface of the box `size`.
float offBox(const Mesh& m, glm::vec3 size) {
    float worst = 0.0f;
    for (const glm::vec3& p : m.positions) {
        const glm::vec3 q = glm::abs(p) - size * 0.5f;
        worst = std::max(worst, std::abs(glm::length(glm::max(q, glm::vec3(0.0f))) + std::min(0.0f, std::max(q.x, std::max(q.y, q.z)))));
    }
    return worst;
}

struct Wall {
    const char* name;
    int res;
    glm::vec3 size;
};
const Wall kWalls[] = {{"r8 t.06", 8, {1.2f, 0.8f, 0.06f}}, {"r8 t.02", 8, {1.2f, 0.8f, 0.02f}}};

void runWalls(float strength) {
    for (const Wall& w : kWalls)
        for (float radius : {0.08f, 0.2f}) {
            Document d = makeDoc(slab(w.res, w.size));
            d.sculptor.dyntopo.enabled = true;
            d.sculptor.dyntopo.detail = 1.0f;
            size_t bad = 0;
            const long chi = euler(d.mesh, bad);
            const double volume = meshVolume(d.mesh);
            smoothAcross(d, radius, strength, 0.55f * w.size.x, 0.3f * w.size.y);
            const size_t crossings = crease::selfIntersections(d.mesh);
            const float off = offBox(d.mesh, w.size) / w.size.z;
            const long chiAfter = euler(d.mesh, bad);
            const double kept = meshVolume(d.mesh) / volume;
            std::printf("  %s r %.2f strength %.0f: %zu tris, %zu crossings, off the faces %.1f%% of the thickness, volume %.0f%%\n", w.name,
                        radius, strength, d.mesh.triangleCount(), crossings, 100.0f * off, 100.0 * kept);
            CHECK(bad == 0);
            CHECK(chiAfter == chi);
            CHECK(crossings < d.mesh.triangleCount() / 200); // (before: 1400 to 5800 on the walls that knotted)
            if (strength == 0.0f) CHECK(off < 0.2f);          // (collapses cut the rim by a little; before: up to 29%)
            CHECK(kept > 0.8);
        }
}

} // namespace

TEST(dyn_thin_invariant_fine_detail_leaves_a_coarse_thin_wall_flat) { runWalls(0.0f); }

TEST(dyn_thin_invariant_smooth_at_fine_detail_does_not_knot_a_coarse_thin_wall) { runWalls(1.0f); }

TEST(dyn_thin_invariant_a_coarse_sphere_still_rounds_out) {
    for (int level : {2, 3}) {
        Mesh ball = makeIcosphere(level, 1.0f);
        ball.recomputeAllNormals();
        Document d = makeDoc(std::move(ball));
        d.sculptor.dyntopo.enabled = true;
        d.sculptor.dyntopo.detail = 1.0f;
        for (int k = 0; k < 2; ++k) smoothAcross(d, 0.2f, 0.0f, 0.5f, 0.1f);
        double sum = 0.0;
        float least = 9.0f;
        size_t n = 0;
        for (const glm::vec3& p : d.mesh.positions)
            if (p.z > 0.6f && std::abs(p.x) < 0.4f && std::abs(p.y) < 0.15f)
                sum += glm::length(p), least = std::min(least, glm::length(p)), ++n;
        std::printf("  icosphere %d refined: radius mean %.4f, least %.4f (%zu vertices)\n", level, sum / double(n), least, n);
        CHECK(n > 500);
        CHECK(sum / double(n) > 0.99);
        CHECK(least > 0.98f);
    }
}
