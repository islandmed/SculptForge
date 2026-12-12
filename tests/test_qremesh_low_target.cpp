// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Quad Remesh at a very low Target Quads (20-100) for simple blockout meshes (member request, #member-requests): the layout
// must stay a clean quad shell down to the lowest target the Target Quads slider offers (kQRemeshMinTarget), on a sphere, a
// cube-ish blockout and a head blockout: closed and manifold, quad-dominant, no zero-area or NaN faces, the area of the source
// kept within a tolerance, the mirror symmetry exact, and the count near the target.
// SF_QREMESH_LOW_PROBE=1 prints the table for 16..100 on each fixture (how the floor was chosen).
#include "TestHarness.h"

#include "core/Commands.h"
#include "core/Primitives.h"
#include "core/MeshCheck.h"
#include "core/QRemesh.h"
#include "core/SurfaceQuery.h"
#include "core/Voxel.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

using namespace sf;

namespace {

double areaOf(const Mesh& m) {
    double a = 0.0;
    for (const glm::uvec3& t : m.triangles)
        a += 0.5 * double(glm::length(glm::cross(m.positions[t.y] - m.positions[t.x], m.positions[t.z] - m.positions[t.x])));
    return a;
}

// Triangles with (almost) no area, or a NaN / infinite corner: relative to the mean triangle.
size_t degenerateFaces(const Mesh& m) {
    const double mean = areaOf(m) / double(std::max<size_t>(m.triangles.size(), 1));
    size_t bad = 0;
    for (const glm::uvec3& t : m.triangles) {
        const glm::vec3 a = m.positions[t.x], b = m.positions[t.y], c = m.positions[t.z];
        const double area = 0.5 * double(glm::length(glm::cross(b - a, c - a)));
        if (!std::isfinite(area) || area < 1e-4 * mean) ++bad;
    }
    return bad;
}

float diag(const Mesh& m) { return glm::length(m.bounds().extent()); }

// A cube-ish blockout: a box with a smaller box stacked on it (a torso and a head, say), as one closed shell.
Mesh cubeBlockout() {
    Mesh m = makeCube(6, 2.0f);
    for (glm::vec3& p : m.positions) p = glm::vec3(p.x * 0.8f, p.y * 1.0f, p.z * 0.6f);
    m.recomputeAllNormals();
    return m;
}

// The template head as a closed blockout (the neck and eye sockets filled by a coarse voxel remesh): what a member blocks out.
Mesh headBlockout(bool closed = true) {
    CommandRegistry reg;
    Document doc;
    reg.execute(doc, "new_head", {});
    if (!closed) return doc.mesh;
    std::string err;
    return voxelRemesh(doc.mesh, 40, &err);
}

// The template head with its holes filled (Fill Holes First): a closed head blockout with the neck cap and eye sockets.
Mesh headFilled() {
    CommandRegistry reg;
    Document doc;
    reg.execute(doc, "new_head", {});
    HoleFixOptions ho;
    ho.newGroup = false;
    ho.refine = false;
    ho.dropStray = true;
    HoleFixStats hs;
    Mesh closed;
    return fixHoles(doc.mesh, closed, hs, ho) ? closed : doc.mesh;
}

struct Result {
    bool ok = false;
    QRemeshStats st;
    TopologyReport topo;
    size_t degenerate = 0;
    double areaRatio = 0.0;
    float mirror = 0.0f; // worst distance between a vertex and the nearest vertex to its mirror image, of the size
    double seconds = 0.0;
};

Result remeshLow(const Mesh& src, int target, int symmetry) {
    QRemeshOptions o;
    o.targetQuads = target;
    o.symmetryAxis = symmetry;
    Mesh out;
    std::string err;
    Result r;
    r.ok = qremesh(src, o, out, err, {}, &r.st);
    if (!r.ok) {
        std::printf("  QRemesh failed at %d: %s\n", target, err.c_str());
        return r;
    }
    r.seconds = r.st.seconds;
    r.topo = topologyReport(out);
    r.degenerate = degenerateFaces(out);
    r.areaRatio = areaOf(out) / areaOf(src);
    if (symmetry == 0 && r.st.symmetryUsed) {
        TriangleBVH points;
        std::vector<glm::uvec3> tri(out.vertexCount());
        for (uint32_t v = 0; v < out.vertexCount(); ++v) tri[v] = {v, v, v};
        points.build(out.positions, tri);
        for (const glm::vec3& p : out.positions) {
            SurfaceHit hit;
            points.closestPoint({2.0f * r.st.symmetryCenter - p.x, p.y, p.z}, 1.0f, hit);
            r.mirror = std::max(r.mirror, hit.distance / diag(out));
        }
    }
    return r;
}

void print(const char* name, int target, const Result& r) {
    std::printf("  %-6s target %3d: ok %d, quads %3zu tris %2zu (%.0f%%), boundary %zu, nonmanifold %zu/%zu, degenerate %zu, area %.3f, "
                "poles %zu, used %d, max %.1f%% mean %.1f%%, sym %d mirror %.1e, %.2f s\n",
                name, target, int(r.ok), r.topo.quads, r.topo.triangles, 100.0f * r.topo.quadFraction(), r.topo.boundaryEdges,
                r.topo.nonManifoldEdges, r.topo.nonManifoldVertices, r.degenerate, r.areaRatio, r.st.quality.poles,
                r.st.targetUsed, double(r.st.quality.hausdorff), double(r.st.quality.meanDistance), int(r.st.symmetryUsed), double(r.mirror), r.seconds);
}

} // namespace

// The shell a low target must give (the invariants the check inside qremesh() enforces, measured here independently).
static void checkShell(const char* name, const Mesh& src, const Result& r, int target) {
    const bool closed = topologyReport(src).boundaryEdges == 0;
    CHECK(r.ok);
    CHECK(r.topo.manifold());
    CHECK(!closed || r.topo.boundaryEdges == 0);
    CHECK(r.topo.quadFraction() > 0.999f); // quad-dominant: all quads
    CHECK(r.degenerate == 0);
    CHECK(r.st.quality.measured && r.st.quality.hausdorff <= kQRemeshLowMaxDistance); // no mask with prongs or a creased seam: within 9% of the sculpt
    CHECK(r.areaRatio > 0.7 && r.areaRatio < 1.3);
    CHECK(r.topo.quads <= 3 * size_t(r.st.targetUsed) + 4);
    CHECK(r.st.targetUsed >= target && r.st.targetUsed <= kQRemeshRaiseCap);
    if (r.st.symmetryUsed) CHECK(r.mirror < 1e-4f);
    if (!(r.ok && r.topo.manifold() && r.degenerate == 0 && r.areaRatio > 0.7 && r.areaRatio < 1.3 && r.st.quality.measured &&
          r.st.quality.hausdorff <= kQRemeshLowMaxDistance))
        std::printf("  %s target %d FAILED: used %d notClean %d quads %zu degenerate %zu area %.3f boundary %zu max %.1f%%\n", name, target,
                    r.st.targetUsed, int(r.st.targetNotClean), r.topo.quads, r.degenerate, r.areaRatio, r.topo.boundaryEdges,
                    double(r.st.quality.hausdorff));
}

// Targets from the floor to 99 on a fixture: a clean, closed, quad-only, mirrored shell with about the source's area, within 9% of
// the sculpt, at the target or (head) the lowest count that holds. (100 and up is as it was before: taken as it comes; the filled
// head's 104 quads at 100 are a known weak layout.) Heads take a spread of targets (each try is a quad remesh of 4k triangles).
// `first` (0 .. step - 1) starts the sweep that many targets up: a sweep split in parts (one case each, so they run in different
// test processes) covers the same targets as the whole one.
static void sweepLowTargets(const char* name, const Mesh& mesh, int step, int first = 0) {
    for (int target = kQRemeshMinTarget + first; target < kQRemeshCheckedTarget; target += step) {
        const Result r = remeshLow(mesh, target, 0);
        checkShell(name, mesh, r, target);
        CHECK(r.st.symmetryUsed);
    }
}

// (The sphere and the filled head are swept in three cases each: one case took 26-38 s on the PC under load.)
TEST(quad_remesh_invariant_low_target_clean_shell_sphere) { sweepLowTargets("sphere", makeIcosphere(5), 3, 0); }
TEST(quad_remesh_invariant_low_target_clean_shell_sphere_b) { sweepLowTargets("sphere", makeIcosphere(5), 3, 1); }
TEST(quad_remesh_invariant_low_target_clean_shell_sphere_c) { sweepLowTargets("sphere", makeIcosphere(5), 3, 2); }
TEST(quad_remesh_invariant_low_target_clean_shell_box) { sweepLowTargets("box", cubeBlockout(), 1); }
TEST(quad_remesh_invariant_low_target_clean_shell_head) { sweepLowTargets("head", headBlockout(), 5); }
TEST(quad_remesh_invariant_low_target_clean_shell_filled_head) { sweepLowTargets("filled", headFilled(), 21, 0); }
TEST(quad_remesh_invariant_low_target_clean_shell_filled_head_b) { sweepLowTargets("filled", headFilled(), 21, 7); }
TEST(quad_remesh_invariant_low_target_clean_shell_filled_head_c) { sweepLowTargets("filled", headFilled(), 21, 14); }

// The floor itself: a ball and a box really take 16-ish quads (not silently 100), and a head asked for 20 says it was raised.
TEST(quad_remesh_invariant_low_target_floor) {
    const Mesh sphere = makeIcosphere(5);
    const Result s = remeshLow(sphere, kQRemeshMinTarget, 0);
    CHECK(s.ok && s.topo.quads <= 36);
    const Result b = remeshLow(cubeBlockout(), kQRemeshMinTarget, 0);
    CHECK(b.ok && b.topo.quads <= 24);
    const Result h = remeshLow(headBlockout(), 20, 0);
    CHECK(h.ok && h.st.targetAsked == 20 && h.st.targetUsed > 20);
    const Result f = remeshLow(headFilled(), 40, 0); // artist-qa: 40 once passed as a pointed mask 21% off the sculpt
    CHECK(f.ok && f.st.targetUsed > 40 && !f.st.targetNotClean && f.st.quality.hausdorff <= kQRemeshLowMaxDistance);
    CommandRegistry reg;
    Document doc;
    reg.execute(doc, "new_head", {});
    const CommandResult cr = reg.execute(doc, "qremesh", {{"target", 20.0}});
    CHECK(cr.ok && cr.message.find("raised to") != std::string::npos);
    Document ball;
    reg.execute(ball, "new_sphere", {});
    const CommandResult lo = reg.execute(ball, "qremesh", {{"target", 4.0}}); // below the floor: clamped to 16, not an error
    CHECK(lo.ok);
}

// Without symmetry and with a cancel at any point the low-target loop still behaves.
TEST(quad_remesh_invariant_low_target_cancel_and_no_symmetry) {
    const Mesh head = headBlockout();
    QRemeshOptions o;
    o.targetQuads = 30;
    Mesh out;
    std::string err;
    int calls = 0;
    CHECK(!qremesh(head, o, out, err, [&](float) { return ++calls < 3; }) && out.triangleCount() == 0);
    const Result r = remeshLow(head, 30, -1);
    CHECK(r.ok && r.topo.manifold() && r.topo.boundaryEdges == 0 && r.degenerate == 0);
}

TEST(qremesh_low_target_probe) {
    if (!std::getenv("SF_QREMESH_LOW_PROBE")) return;
    const struct { const char* name; Mesh mesh; bool closed; } fixtures[] = {
        {"sphere", makeIcosphere(5), true}, {"cube", cubeBlockout(), true}, {"head", headBlockout(), true}, {"filled", headFilled(), true}, {"opnhd", headBlockout(false), false}};
    for (const auto& f : fixtures)
        for (int target = 16; target <= 400; target += (target < 60 ? 1 : target < 120 ? 4 : 20)) {
            const Result r = remeshLow(f.mesh, target, 0);
            const bool bad = !r.ok || r.degenerate || r.topo.nonManifoldEdges || r.topo.nonManifoldVertices || r.topo.triangles || (r.topo.boundaryEdges && f.closed) ||
                             r.topo.quads > 3 * size_t(target) || r.topo.quads * 3 < size_t(target);
            if (bad || std::getenv("SF_QREMESH_LOW_PROBE_ALL")) print(f.name, target, r);
        }
    {
        const Mesh head = headBlockout();
        const TopologyReport t = topologyReport(head);
        std::printf("  head source: %zu faces, boundary %zu, degenerate %zu, area %.4f\n", t.faces, t.boundaryEdges,
                    degenerateFaces(head), areaOf(head));
    }
}
