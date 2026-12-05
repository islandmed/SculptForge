// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Grab brushes keep what they grab (a member's report on a sphere split into two separate halves with a thin slit
// between them: Move flattened the surface as it pulled, and Elastic Grab pulled the other half along although
// Connected only was on).
//   - Connected only: with it on, only the shell under the grab point moves, for Move and Elastic Grab alike; the
//     other shell inside the radius stays bit for bit where it was. (With it off, the other shell goes along.)
//   - Move's falloff is the brush curve from the grab point (smooth bell, the cursor's inner ring at half), the move
//     stays in the view plane, nothing beyond the radius moves, and the grabbed patch keeps its curvature: its normals
//     turn only by the falloff's own gentle bend.
#include "GeomInvariants.h"

#include <glm/gtc/constants.hpp>

using namespace sf;
using namespace sf::geom;

namespace {

constexpr Symmetry kNoSymmetry{false, false, false};

// A unit icosphere cut through the middle by a slit `gap` wide: two separate shells, an upper and a lower cap.
Document slitSphere(int level, float gap) {
    Mesh m = makeIcosphere(level);
    std::vector<glm::uvec3> keep;
    for (const glm::uvec3& t : m.triangles) {
        const float y = (m.positions[t.x].y + m.positions[t.y].y + m.positions[t.z].y) / 3.0f;
        if (std::abs(y) >= gap * 0.5f) keep.push_back(t);
    }
    m.triangles = std::move(keep);
    m.rebuildTopology();
    m.recomputeAllNormals();
    BVH b;
    b.build(m);
    Document d;
    d.setMesh(std::move(m), "Sculpt", &b);
    return d;
}

// The shell each vertex is in (0: the upper cap, 1: the lower; -1: left over by the cut).
std::vector<int> shellOf(const Mesh& m) {
    std::vector<int> shell(m.vertexCount(), -1);
    for (const glm::uvec3& t : m.triangles) shell[t.x] = shell[t.y] = shell[t.z] = m.positions[t.x].y >= 0.0f ? 0 : 1;
    return shell;
}

// The vertex of the upper cap nearest the lip above the front of the slit, where the grab lands.
glm::vec3 lipPoint(const Mesh& m, const std::vector<int>& shell) {
    glm::vec3 best(0.0f);
    float bestDist = 1e9f;
    const glm::vec3 want(0.4f, 0.0f, 0.9f);
    for (uint32_t v = 0; v < m.vertexCount(); ++v) {
        if (shell[v] != 0) continue;
        const float d = glm::distance(glm::vec2(m.positions[v].x, m.positions[v].z), glm::vec2(want.x, want.z)) + m.positions[v].y;
        if (d < bestDist) bestDist = d, best = m.positions[v];
    }
    return best;
}

struct GrabRun {
    std::vector<glm::vec3> before;
    std::vector<int> shell;
    glm::vec3 centre{0.0f}, drag{0.0f};
};

// One grab drag (up, or down with up = -1: through the other shell, in the view plane, 0.3 radii in ten steps) on the lip of the upper shell; `type` Move or Elastic Grab.
GrabRun grabDrag(Document& d, BrushType type, float radius, bool connectedOnly, float up = 1.0f) {
    GrabRun run;
    run.before = d.mesh.positions;
    run.shell = shellOf(d.mesh);
    run.centre = lipPoint(d.mesh, run.shell);
    run.drag = glm::vec3(0.0f, up * 0.3f * radius, 0.0f);
    DabParams p;
    p.center = run.centre;
    p.viewDir = glm::vec3(0.0f, 0.0f, -1.0f);
    p.radius = radius;
    p.strength = 0.5f;
    p.connectedOnly = connectedOnly;
    d.sculptor.beginStroke(d.mesh, "grab");
    if (type == BrushType::Move) {
        d.sculptor.beginGrab(d.mesh, d.bvh, p, kNoSymmetry);
        for (int i = 0; i < 10; ++i) d.sculptor.grab(d.mesh, d.bvh, run.drag / 10.0f);
    } else {
        for (int i = 0; i < 10; ++i) {
            p.strokeDelta = run.drag / 10.0f;
            d.sculptor.dab(d.mesh, d.bvh, type, p, kNoSymmetry);
            p.center += p.strokeDelta;
        }
    }
    d.undo.push(d.sculptor.endStroke());
    return run;
}

size_t movedInShell(const GrabRun& r, const Mesh& m, int shell) {
    size_t n = 0;
    for (uint32_t v = 0; v < m.vertexCount(); ++v)
        if (r.shell[v] == shell && m.positions[v] != r.before[v]) ++n;
    return n;
}

} // namespace

// Connected only: the other shell, 0.06 below the one grabbed and well inside the radius, stays byte-identical; with it
// off it is carried along (so the check sees the difference). Kelvin's far field is gathered on a lattice for big
// regions: the shells here are a small mesh, the dense path has its own test in test_kelvinlet.
TEST(grab_brushes_connected_only_invariant) {
    for (BrushType type : {BrushType::Move, BrushType::KelvinGrab}) {
        const char* name = type == BrushType::Move ? "Move" : "Elastic Grab";
        {
            Document d = slitSphere(6, 0.06f);
            const GrabRun r = grabDrag(d, type, 0.5f, false);
            const size_t upper = movedInShell(r, d.mesh, 0), lower = movedInShell(r, d.mesh, 1);
            std::printf("  %s, Connected only off: %zu vertices of the grabbed shell moved, %zu of the other\n", name, upper, lower);
            CHECK(upper > 100);
            CHECK(lower > 100); // (in reach: it goes along)
        }
        {
            Document d = slitSphere(6, 0.06f);
            const GrabRun r = grabDrag(d, type, 0.5f, true);
            const size_t upper = movedInShell(r, d.mesh, 0), lower = movedInShell(r, d.mesh, 1);
            std::printf("  %s, Connected only on: %zu vertices of the grabbed shell moved, %zu of the other\n", name, upper, lower);
            CHECK(upper > 100);
            if (lower != 0) std::printf("  FAILED: %s with Connected only moved %zu vertices of the shell it did not grab\n", name, lower);
            CHECK(lower == 0);
        }
        { // (pulled down through the other shell: the grab keeps the piece it took hold of, not the nearest one to the pulled point)
            Document d = slitSphere(6, 0.06f);
            const GrabRun r = grabDrag(d, type, 0.5f, true, -1.0f);
            const size_t upper = movedInShell(r, d.mesh, 0), lower = movedInShell(r, d.mesh, 1);
            std::printf("  %s, Connected only on, pulled through the other shell: %zu of the grabbed shell moved, %zu of the other\n", name, upper, lower);
            CHECK(upper > 100);
            CHECK(lower == 0);
        }
    }
}

// Move's falloff and what it keeps, on one unbroken sphere (the app's own grab: Sculptor::beginGrab / grab): every
// vertex moves by the drag times the brush curve of its distance from the grab point, in the view plane, none beyond the
// radius; the profile falls from 1 at the grab point through one half at half the radius to 0 at the radius, never
// climbing (no plateau, no step); the patch round the grab keeps its curvature (its normals turn by a few degrees at
// most for a drag of 0.3 radii), and the surface has not folded.
TEST(move_falloff_invariant) {
    Document d = denseSphere();
    const float radius = 0.4f;
    const glm::vec3 centre = glm::normalize(glm::vec3(0.5f, 0.1f, 0.86f));
    const glm::vec3 drag(0.0f, 0.3f * radius, 0.0f);
    const std::vector<glm::vec3> before = d.mesh.positions, normals = d.mesh.normals;
    DabParams p;
    p.center = centre;
    p.viewDir = glm::vec3(0.0f, 0.0f, -1.0f);
    p.radius = radius;
    p.strength = 0.5f;
    d.sculptor.beginStroke(d.mesh, "move");
    d.sculptor.beginGrab(d.mesh, d.bvh, p, kNoSymmetry);
    for (int i = 0; i < 10; ++i) d.sculptor.grab(d.mesh, d.bvh, drag / 10.0f);
    d.undo.push(d.sculptor.endStroke());

    float worstCurve = 0.0f, worstDepth = 0.0f, outside = 0.0f, worstTurn = 0.0f;
    constexpr int kBins = 10;
    double along[kBins] = {};
    int count[kBins] = {};
    for (uint32_t v = 0; v < before.size(); ++v) {
        const float dist = glm::distance(before[v], centre);
        const glm::vec3 moved = d.mesh.positions[v] - before[v];
        if (dist >= radius) {
            outside = std::max(outside, glm::length(moved));
            continue;
        }
        const float want = brushFalloff(dist, radius);
        worstCurve = std::max(worstCurve, glm::length(moved - drag * want));
        worstDepth = std::max(worstDepth, std::abs(moved.z));
        const int b = std::min(kBins - 1, int(dist / radius * kBins));
        along[b] += glm::dot(moved, drag) / glm::dot(drag, drag), ++count[b];
        if (dist < 0.2f * radius)
            worstTurn = std::max(worstTurn, std::acos(std::clamp(glm::dot(normals[v], d.mesh.normals[v]), -1.0f, 1.0f)));
    }
    float climb = 0.0f;
    for (int b = 0; b < kBins; ++b) {
        if (count[b]) along[b] /= count[b];
        if (b && count[b] && count[b - 1]) climb = std::max(climb, float(along[b] - along[b - 1]));
    }
    std::printf("  Move: off the brush curve by %.2g (drag %.3f), depth change %.2g, beyond the radius %.2g, "
                "normals within 0.2 radii turn up to %.1f deg, profile 0.1: %.2f  0.5: %.2f  0.9: %.2f\n",
                worstCurve, glm::length(drag), worstDepth, outside, worstTurn * 57.2958f, along[0], along[5], along[9]);
    CHECK(worstCurve < 1e-4f * radius);   // each vertex by its brush weight
    CHECK(worstDepth < 1e-6f);            // (in the view plane: no squashing of depth)
    CHECK(outside == 0.0f);               // nothing beyond the radius
    CHECK(climb <= 1e-4f);                // the profile only comes down: no ring, no step
    CHECK(along[0] > 0.9f && along[0] <= 1.0f);
    CHECK(along[5] > 0.35f && along[5] < 0.5f); // (the bin from 0.5 to 0.6 radii: round the half-way point)
    CHECK(worstTurn < 5.0f * 0.0174533f); // the grabbed patch keeps its curvature
    CHECK(foldedFaces(before, d.mesh) == 0);
}
