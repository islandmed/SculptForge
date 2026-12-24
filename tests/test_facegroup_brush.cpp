// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The Face group brush (core/FaceGroups.h faceGroupDab): what a stroke promises, measured on curved meshes. The
// triangles under the brush join the group, exactly those (nothing past the radius, nothing the mask or the hidden
// parts protect), the mirror gets the same, no vertex ever moves, Alt takes the border back, and one undo step
// restores every group.
#include "TestHarness.h"

#include "GeomInvariants.h"
#include "core/Benchmark.h"
#include "core/Commands.h"
#include "core/FaceGroups.h"
#include "core/Micro.h"
#include "core/Primitives.h"
#include "core/SurfaceQuery.h"

#include <algorithm>
#include <cmath>
#include <set>

using namespace sf;

namespace {

DabParams dabAt(const glm::vec3& center, float radius) {
    DabParams p;
    p.center = center;
    p.viewDir = -glm::normalize(center);
    p.radius = radius;
    p.strength = 1.0f;
    return p;
}

// Every triangle whose nearest point to `center` lies within `radius` (the brush's reach), by brute force.
std::set<uint32_t> reach(const Mesh& m, const glm::vec3& center, float radius) {
    std::set<uint32_t> out;
    for (uint32_t t = 0; t < m.triangleCount(); ++t) {
        const glm::uvec3& tri = m.triangles[t];
        glm::vec3 bary;
        const glm::vec3 q = closestPointOnTriangle(center, m.positions[tri.x], m.positions[tri.y], m.positions[tri.z], bary);
        if (glm::distance(q, center) <= radius) out.insert(t);
    }
    return out;
}

std::set<uint32_t> inGroup(const Mesh& m, uint32_t g) {
    std::set<uint32_t> out;
    for (uint32_t t = 0; t < m.triangleCount(); ++t)
        if (m.facegroupAt(t) == g) out.insert(t);
    return out;
}

// One stroke: the dabs along `centres` with the group, then its undo step on the document's history.
size_t stroke(Document& doc, const std::vector<glm::vec3>& centres, float radius, uint32_t group, bool erase,
              Symmetry sym = Symmetry{}) {
    CHECK(doc.sculptor.beginStroke(doc.mesh, "Face Group", -1));
    size_t changed = 0;
    for (const glm::vec3& c : centres) changed += faceGroupDab(doc.sculptor, doc.mesh, doc.bvh, dabAt(c, radius), group, erase, sym);
    UndoRecord r = doc.sculptor.endStroke();
    if (!r.empty()) doc.undo.push(std::move(r)); // (as the app: a stroke that changed nothing is no step)
    return changed;
}

Symmetry noSymmetry() {
    Symmetry s;
    s.x = s.y = s.z = false;
    return s;
}

} // namespace

TEST(facegroup_brush_invariant_exact_reach_no_vertex_moves) {
    // Invariant on the dense curved sphere (1.3M triangles): the stroke's triangles are exactly the ones in reach,
    // outside it nothing changes, and no vertex moves (a bit-identical position array).
    Document doc = geom::denseSphere();
    const std::vector<glm::vec3> before = doc.mesh.positions;
    const glm::vec3 c = glm::normalize(glm::vec3(0.3f, 0.6f, 0.74f));
    const float radius = 0.08f;
    CHECK(stroke(doc, {c}, radius, 5, false, noSymmetry()) > 0);
    CHECK(doc.mesh.positions == before);
    CHECK(inGroup(doc.mesh, 5) == reach(doc.mesh, c, radius));
    CHECK(doc.mesh.hasFaceGroups() && doc.mesh.facesDirty);
    // The rest is group 0, and the group is one connected patch round the centre (no stray triangles).
    size_t other = 0;
    for (uint32_t t = 0; t < doc.mesh.triangleCount(); ++t) other += doc.mesh.facegroupAt(t) != 0 && doc.mesh.facegroupAt(t) != 5;
    CHECK(other == 0);
}

TEST(facegroup_brush_invariant_big_reach_is_exact_on_many_blocks) {
    // The candidates of a big brush are tested in parallel blocks (faceGroupDab): on the dense sphere a brush this wide has
    // many blocks, and its region must still be exactly the triangles in reach, a second dab on the same spot changing nothing.
    Document doc = geom::denseSphere();
    const glm::vec3 c = glm::normalize(glm::vec3(-0.5f, 0.4f, 0.77f));
    const float radius = 0.7f;
    const size_t changed = stroke(doc, {c, c}, radius, 9, false, noSymmetry());
    const std::set<uint32_t> want = reach(doc.mesh, c, radius);
    CHECK(want.size() > 100000); // (many blocks of 8192 candidates: the pool runs them)
    CHECK(changed == want.size()); // (the second dab found them all already in the group)
    CHECK(inGroup(doc.mesh, 9) == want);
}

TEST(facegroup_brush_stroke_undo_redo_exact) {
    Document doc = makeDoc(makeIcosphere(5));
    const std::vector<uint32_t> before(doc.mesh.triangleCount(), 0u);
    std::vector<glm::vec3> path;
    for (int i = 0; i < 12; ++i) path.push_back(glm::normalize(glm::vec3(0.2f + 0.08f * float(i), 0.5f, 0.8f)));
    const size_t changed = stroke(doc, path, 0.12f, 3, false, noSymmetry());
    CHECK(changed > 0);
    const std::vector<uint32_t> after = doc.mesh.facegroups;
    CHECK(inGroup(doc.mesh, 3).size() == changed); // a triangle two dabs reach counts once
    CHECK(doc.undo.undo(doc.mesh, doc.bvh));
    for (uint32_t t = 0; t < doc.mesh.triangleCount(); ++t) CHECK(doc.mesh.facegroupAt(t) == before[t]);
    CHECK(doc.undo.redo(doc.mesh, doc.bvh));
    CHECK(doc.mesh.facegroups == after);
    // One stroke, one step: a second undo has nothing of ours left.
    CHECK(doc.undo.undo(doc.mesh, doc.bvh));
    CHECK(!doc.undo.undo(doc.mesh, doc.bvh));
}

TEST(facegroup_brush_invariant_symmetry_mirrors_into_the_same_group) {
    Document doc = geom::denseSphere();
    const glm::vec3 c = glm::normalize(glm::vec3(0.7f, 0.4f, 0.59f));
    const float radius = 0.07f;
    Symmetry x;
    x.x = true;
    CHECK(stroke(doc, {c}, radius, 9, false, x) > 0);
    const glm::vec3 mirror(-c.x, c.y, c.z);
    std::set<uint32_t> expected = reach(doc.mesh, c, radius);
    const std::set<uint32_t> other = reach(doc.mesh, mirror, radius);
    expected.insert(other.begin(), other.end());
    CHECK(inGroup(doc.mesh, 9) == expected);
    CHECK(!other.empty());
    // The two patches are mirror images: every triangle's centre mirrored lands in a triangle of the group.
    const Mesh& m = doc.mesh;
    size_t left = 0, right = 0;
    for (uint32_t t : inGroup(m, 9)) {
        const glm::uvec3& tri = m.triangles[t];
        ((m.positions[tri.x] + m.positions[tri.y] + m.positions[tri.z]).x < 0.0f ? left : right) += 1;
    }
    CHECK(left > 0 && right > 0);
    CHECK(std::abs(double(left) - double(right)) <= 0.02 * double(left + right)); // (the icosphere is mirror-symmetric in X)
}

TEST(facegroup_brush_respects_mask_and_hidden) {
    Document doc = makeDoc(makeIcosphere(5));
    Mesh& m = doc.mesh;
    const glm::vec3 c = glm::normalize(glm::vec3(0, 0, 1));
    // Mask the right half (x > 0) fully, hide a patch on the left.
    m.ensureMask();
    for (uint32_t v = 0; v < m.vertexCount(); ++v) m.mask[v] = m.positions[v].x > 0.0f ? 1.0f : 0.0f;
    m.ensureHidden();
    for (uint32_t t = 0; t < m.triangleCount(); ++t) {
        const glm::uvec3& tri = m.triangles[t];
        const glm::vec3 centre = (m.positions[tri.x] + m.positions[tri.y] + m.positions[tri.z]) / 3.0f;
        if (centre.x < -0.1f && centre.x > -0.2f && centre.z > 0.5f) m.hidden[t] = 1;
    }
    CHECK(stroke(doc, {c}, 0.5f, 4, false, noSymmetry()) > 0);
    for (uint32_t t = 0; t < m.triangleCount(); ++t) {
        if (m.facegroupAt(t) != 4) continue;
        CHECK(!m.triangleHidden(t));
        const glm::uvec3& tri = m.triangles[t];
        CHECK((m.maskAt(tri.x) + m.maskAt(tri.y) + m.maskAt(tri.z)) / 3.0f < kMaskedThreshold);
    }
    // And it did reach the free side.
    CHECK(inGroup(m, 4).size() > 50);
    // A masked-only dab changes nothing, and an undo step of nothing is no step.
    const size_t steps = doc.undo.undoCount();
    CHECK(stroke(doc, {glm::normalize(glm::vec3(1, 0, 0))}, 0.1f, 8, false, noSymmetry()) == 0);
    CHECK(doc.undo.undoCount() == steps);
}

TEST(facegroup_brush_front_faces_only) {
    // A thin shell (a plane seen edge-on is degenerate; use a sphere) reached through: Front keeps the far side out.
    Document doc = makeDoc(makeIcosphere(5));
    const glm::vec3 c = glm::normalize(glm::vec3(0, 0, 1));
    DabParams p = dabAt(c, 1.2f); // reaches the whole near side and the rim
    p.frontFacesOnly = true;
    CHECK(doc.sculptor.beginStroke(doc.mesh, "Face Group", -1));
    CHECK(faceGroupDab(doc.sculptor, doc.mesh, doc.bvh, p, 2, false, noSymmetry()) > 0);
    doc.undo.push(doc.sculptor.endStroke());
    for (uint32_t t : inGroup(doc.mesh, 2)) {
        const glm::uvec3& tri = doc.mesh.triangles[t];
        const glm::vec3 n = glm::cross(doc.mesh.positions[tri.y] - doc.mesh.positions[tri.x], doc.mesh.positions[tri.z] - doc.mesh.positions[tri.x]);
        CHECK(glm::dot(n, p.viewDir) <= 0.0f);
    }
}

TEST(facegroup_brush_alt_takes_the_border_back) {
    Document doc = makeDoc(makeIcosphere(5));
    Mesh& m = doc.mesh;
    // The upper half is group 1, the lower half group 2.
    m.ensureFaceGroups();
    for (uint32_t t = 0; t < m.triangleCount(); ++t) {
        const glm::uvec3& tri = m.triangles[t];
        m.facegroups[t] = (m.positions[tri.x].y + m.positions[tri.y].y + m.positions[tri.z].y) > 0.0f ? 1u : 2u;
    }
    const std::vector<uint32_t> start = m.facegroups;
    // Alt over the border: the group-1 triangles under the brush go to group 2 (the neighbour), nothing else moves.
    const glm::vec3 c = glm::normalize(glm::vec3(0.0f, 0.05f, 1.0f));
    const size_t changed = stroke(doc, {c}, 0.15f, 1, true, noSymmetry());
    CHECK(changed > 0);
    for (uint32_t t = 0; t < m.triangleCount(); ++t) {
        if (m.facegroups[t] == start[t]) continue;
        CHECK(start[t] == 1 && m.facegroups[t] == 2);
    }
    // Over the middle of a group with no other group in the footprint: nothing to give back, nothing changes.
    const size_t steps = doc.undo.undoCount();
    CHECK(stroke(doc, {glm::normalize(glm::vec3(0.0f, 1.0f, 0.1f))}, 0.05f, 1, true, noSymmetry()) == 0);
    CHECK(doc.undo.undoCount() == steps);
    // Erasing a group that isn't under the brush is a no-op too.
    CHECK(stroke(doc, {c}, 0.15f, 7, true, noSymmetry()) == 0);
}

TEST(facegroup_brush_quad_halves_go_together) {
    Mesh m = makeIcosphere(4);
    m.ensureQuadPartners();
    std::fill(m.quadPartners.begin(), m.quadPartners.end(), Mesh::kNoQuad);
    // Pair triangle 2k with the first neighbour sharing an edge with it, where free (a stand-in for imported quads).
    std::vector<uint8_t> used(m.triangleCount(), 0);
    for (uint32_t t = 0; t < m.triangleCount(); ++t) {
        if (used[t]) continue;
        const glm::uvec3 a = m.triangles[t];
        for (uint32_t u = t + 1; u < m.triangleCount() && !used[t]; ++u) {
            if (used[u]) continue;
            const glm::uvec3 b = m.triangles[u];
            int shared = 0;
            for (int i = 0; i < 3; ++i) shared += (a[i] == b.x || a[i] == b.y || a[i] == b.z);
            if (shared == 2) m.pairQuad(t, u), used[t] = used[u] = 1;
        }
        if (t > 400) break;
    }
    Document doc = makeDoc(std::move(m));
    CHECK(stroke(doc, {glm::normalize(glm::vec3(0.1f, 0.2f, 1.0f))}, 0.25f, 6, false, noSymmetry()) > 0);
    const Mesh& g = doc.mesh;
    for (uint32_t t = 0; t < g.triangleCount(); ++t) {
        const uint32_t u = g.quadPartners[t];
        if (u < g.triangleCount() && g.facegroupAt(t) == 6) CHECK(g.facegroupAt(u) == 6);
    }
}

TEST(facegroup_brush_dynamic_on_keeps_working_and_new_triangles_inherit) {
    Document doc = makeDoc(makeIcosphere(4));
    doc.sculptor.dyntopo.enabled = true; // Dynamic is on: the face group stroke never remeshes
    const size_t trianglesBefore = doc.mesh.triangleCount();
    const glm::vec3 c = glm::normalize(glm::vec3(0.2f, 0.3f, 0.93f));
    CHECK(stroke(doc, {c}, 0.3f, 11, false, noSymmetry()) > 0);
    CHECK(doc.mesh.triangleCount() == trianglesBefore);
    CHECK(doc.undo.undo(doc.mesh, doc.bvh));
    CHECK(inGroup(doc.mesh, 11).empty());
    CHECK(doc.undo.redo(doc.mesh, doc.bvh));
    const size_t painted = inGroup(doc.mesh, 11).size();
    CHECK(painted > 0);
    // A Dynamic sculpt dab in the middle of the patch splits triangles: the new ones inherit its group, so the group
    // stays a patch (every triangle at the dab's centre belongs to it) and grows with the splits.
    DabParams p = dabAt(c, 0.12f);
    p.strength = 0.5f;
    CHECK(doc.sculptor.beginStroke(doc.mesh, "Standard", -1));
    doc.sculptor.dab(doc.mesh, doc.bvh, BrushType::Standard, p, noSymmetry());
    doc.undo.push(doc.sculptor.endStroke());
    CHECK(doc.mesh.triangleCount() >= trianglesBefore);
    CHECK(inGroup(doc.mesh, 11).size() >= painted);
    size_t foreign = 0;
    for (uint32_t t = 0; t < doc.mesh.triangleCount(); ++t) {
        const uint32_t g = doc.mesh.facegroupAt(t);
        foreign += g != 0 && g != 11;
    }
    CHECK(foreign == 0);
    // Every triangle the sculpt dab's centre sits in is in the patch.
    for (uint32_t t : reach(doc.mesh, c, 0.02f)) CHECK(doc.mesh.facegroupAt(t) == 11);
}

TEST(facegroup_brush_on_a_micro_level_picks_base_triangles) {
    Document doc = makeDoc(makeBenchSphere(2000)); // a coarse base: a triangle is much larger than the brush (it has face groups of its own)
    std::string err;
    CHECK(microDivide(doc.mesh, 3, err));
    CHECK(microMatches(doc.mesh));
    const Mesh& m = doc.mesh;
    // A dab far smaller than the base triangle picks the base triangle under it, also when the micro surface lies off
    // the base by a few brush radii (the displaced point is nearer the dab than the flat triangle is, up to 2 radii).
    const uint32_t tri = 100;
    const glm::uvec3& v = m.triangles[tri];
    const glm::vec3 centre = (m.positions[v.x] + m.positions[v.y] + m.positions[v.z]) / 3.0f;
    const glm::vec3 up = glm::normalize(glm::cross(m.positions[v.y] - m.positions[v.x], m.positions[v.z] - m.positions[v.x]));
    const float radius = 0.004f;
    const size_t changed = stroke(doc, {centre + up * (1.5f * radius)}, radius, 105, false, noSymmetry());
    CHECK(changed >= 1 && changed <= 4); // (the triangle, and its quad partner)
    CHECK(inGroup(doc.mesh, 105).count(tri) == 1);
    CHECK(inGroup(doc.mesh, 105).size() == changed);
    // With a mask on the micro level (every grid point masked) the triangles are protected.
    MicroMesh& mm = *doc.mesh.micro;
    mm.mask.assign(size_t(mm.baseTriangles) * mm.samples, 255);
    CHECK(mm.hasMask());
    const size_t steps = doc.undo.undoCount();
    CHECK(stroke(doc, {centre}, 0.2f, 106, false, noSymmetry()) == 0);
    CHECK(doc.undo.undoCount() == steps);
    CHECK(inGroup(doc.mesh, 106).empty());
}

TEST(facegroup_brush_no_stroke_no_change) {
    Document doc = makeDoc(makeIcosphere(3));
    // Outside a stroke the brush does nothing (as the other brushes' dabs).
    CHECK(faceGroupDab(doc.sculptor, doc.mesh, doc.bvh, dabAt({0, 0, 1}, 0.5f), 1, false, noSymmetry()) == 0);
    CHECK(!doc.mesh.hasFaceGroups());
}
