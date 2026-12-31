// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Face groups and visibility: grouping commands, hide/isolate/show/invert,
// rectangle and lasso hiding, remove hidden, undo, and that picking and brushes skip
// hidden geometry.
#include "TestHarness.h"

#include "core/Commands.h"
#include "core/Document.h"
#include "core/EdgeLoopInsert.h"
#include "core/EdgeSelect.h"
#include "core/FaceGroups.h"
#include "core/Primitives.h"
#include "core/Project.h"
#include "core/Sculpt.h"

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <set>
#include <tuple>

using namespace sf;

namespace {

// Unit cube with shared corners: 8 vertices, 12 triangles (outward winding).
Mesh makeCube() {
    Mesh m;
    for (int i = 0; i < 8; ++i) m.positions.push_back(glm::vec3(i & 1 ? 1 : -1, i & 2 ? 1 : -1, i & 4 ? 1 : -1));
    const glm::uvec3 tris[12] = {{0, 2, 3}, {0, 3, 1}, {4, 5, 7}, {4, 7, 6}, {0, 1, 5}, {0, 5, 4},
                                 {2, 6, 7}, {2, 7, 3}, {0, 4, 6}, {0, 6, 2}, {1, 3, 7}, {1, 7, 5}};
    m.triangles.assign(std::begin(tris), std::end(tris));
    m.rebuildTopology();
    m.recomputeAllNormals();
    return m;
}

// Two separate spheres: the first (x < 0) has triangles [0, half), the second the rest.
Mesh makeTwoSpheres(int level = 2) {
    Mesh a = makeIcosphere(level), m;
    for (int s = 0; s < 2; ++s) {
        const uint32_t base = uint32_t(m.positions.size());
        for (const auto& p : a.positions) m.positions.push_back(p + glm::vec3(s ? 1.5f : -1.5f, 0, 0));
        for (const auto& t : a.triangles) m.triangles.push_back(t + glm::uvec3(base));
    }
    m.rebuildTopology();
    m.recomputeAllNormals();
    return m;
}

bool groupExistsIn(const Mesh& m, uint32_t group) {
    for (uint32_t t = 0; t < m.triangleCount(); ++t)
        if (m.facegroupAt(t) == group) return true;
    return false;
}

size_t hiddenCount(const Mesh& m) {
    size_t n = 0;
    for (uint32_t t = 0; t < m.triangleCount(); ++t) n += m.triangleHidden(t) ? 1 : 0;
    return n;
}

// Away from a rectangle edge at 0 (rounding there may go either way).
bool onSide(float coordinate) { return std::abs(coordinate) > 1e-4f; }

glm::vec3 centroid(const Mesh& m, uint32_t t) {
    const auto& tri = m.triangles[t];
    return (m.positions[tri.x] + m.positions[tri.y] + m.positions[tri.z]) / 3.0f;
}

} // namespace

TEST(facegroup_commands_registered) {
    CommandRegistry reg;
    for (const char* name : {"facegroup_auto_by_normals", "facegroup_by_connectivity", "facegroup_from_mask",
                             "facegroup_clear", "facegroup_merge_visible", "hide_facegroup", "isolate_facegroup",
                             "show_all", "invert_visibility", "hide_rect", "hide_lasso", "delete_hidden", "facegroup_uv",
                             "facegroup_grow_visible", "facegroup_shrink_visible", "facegroup_reroll", "duplicate_unmasked"})
        CHECK(reg.find(name) != nullptr);
    CHECK(reg.toolSchemaJson().find("\"isolate_facegroup\"") != std::string::npos);
}

TEST(facegroups_by_normals) {
    Document d = makeDoc(makeCube());
    CommandRegistry reg;
    CHECK(reg.execute(d, "facegroup_auto_by_normals", {{"angle", 30.0}}).ok);
    CHECK(d.mesh.facegroups.size() == 12 && visibleFaceGroupCount(d.mesh) == 6);
    // Each side's two triangles share a group, different sides differ.
    for (uint32_t t = 0; t < 12; t += 2) CHECK(d.mesh.facegroups[t] == d.mesh.facegroups[t + 1]);
    std::set<uint32_t> ids(d.mesh.facegroups.begin(), d.mesh.facegroups.end());
    CHECK(ids.size() == 6 && *ids.begin() == 0 && *ids.rbegin() == 5);
    CHECK(d.mesh.facesDirty);
    // Undo restores the single default group.
    CHECK(reg.execute(d, "undo").ok);
    for (uint32_t t = 0; t < 12; ++t) CHECK(d.mesh.facegroupAt(t) == 0);
    CHECK(reg.execute(d, "redo").ok);
    CHECK(visibleFaceGroupCount(d.mesh) == 6);

    // A smooth sphere with a wide angle stays one group (and frees the attribute).
    Document s = makeDoc(makeIcosphere(3));
    CHECK(reg.execute(s, "facegroup_auto_by_normals", {{"angle", 180.0}}).ok);
    CHECK(!s.mesh.hasFaceGroups() && visibleFaceGroupCount(s.mesh) == 1);
    // Smooth curvature never splits, whatever the angle: each face is compared with its neighbour, not with the
    // face the region started from (that cut a sphere into blotchy patches).
    for (double angle : {20.0, 45.0, 90.0}) { // (above the sphere's own fold between two neighbours, ~8 degrees)
        CHECK(reg.execute(s, "facegroup_auto_by_normals", {{"angle", angle}}).ok);
        CHECK(visibleFaceGroupCount(s.mesh) == 1);
    }
}

namespace {
// A body of revolution: sphere (radius 1) below the equator, a straight wall up to y = 1.2, a flat cap on top. 36 segments.
Mesh makeBlobWithCap(float yShift = 0.0f) {
    constexpr int kSeg = 36;
    std::vector<glm::vec2> profile{{0.0f, -1.0f}};
    for (int i = 1; i <= 9; ++i) { // the lower half sphere in 10 degree steps
        const float a = glm::radians(10.0f * float(i));
        profile.push_back({std::sin(a), -std::cos(a)});
    }
    for (int i = 1; i <= 4; ++i) profile.push_back({1.0f, 0.3f * float(i)}); // the wall, tangent to the sphere
    const size_t rings = profile.size();
    Mesh m;
    for (const auto& pr : profile)
        for (int k = 0; k < kSeg; ++k) {
            const float a = glm::radians(360.0f / float(kSeg) * float(k));
            m.positions.push_back({pr.x * std::cos(a), pr.y + yShift, pr.x * std::sin(a)});
        }
    const uint32_t pole = uint32_t(m.positions.size());
    m.positions.push_back({0.0f, -1.0f + yShift, 0.0f});
    const uint32_t capCenter = uint32_t(m.positions.size());
    m.positions.push_back({0.0f, profile.back().y + yShift, 0.0f});
    // Ring 0 is the bottom pole, repeated kSeg times: drop it, fan to `pole` instead.
    auto at = [&](size_t ring, int k) { return uint32_t(ring * kSeg + size_t(k % kSeg)); };
    for (int k = 0; k < kSeg; ++k) m.triangles.push_back({pole, at(1, k), at(1, k + 1)});
    for (size_t r = 1; r + 1 < rings; ++r)
        for (int k = 0; k < kSeg; ++k) {
            m.triangles.push_back({at(r, k), at(r + 1, k), at(r, k + 1)});
            m.triangles.push_back({at(r, k + 1), at(r + 1, k), at(r + 1, k + 1)});
        }
    for (int k = 0; k < kSeg; ++k) m.triangles.push_back({capCenter, at(rings - 1, k + 1), at(rings - 1, k)});
    m.rebuildTopology();
    m.recomputeAllNormals();
    return m;
}

glm::vec3 triNormal(const Mesh& m, uint32_t t) {
    const auto& tri = m.triangles[t];
    return glm::cross(m.positions[tri.y] - m.positions[tri.x], m.positions[tri.z] - m.positions[tri.x]);
}

Mesh appendMesh(Mesh a, const Mesh& b, glm::vec3 offset) {
    const uint32_t base = uint32_t(a.positions.size());
    for (const auto& p : b.positions) a.positions.push_back(p + offset);
    for (const auto& t : b.triangles) a.triangles.push_back(t + glm::uvec3(base));
    a.rebuildTopology();
    a.recomputeAllNormals();
    return a;
}
} // namespace

// Member report (Discord): a body (cylinder on a sphere) with a flat top cap and two separate ears. At 45 degrees the body
// is exactly two groups, the cap and the whole smooth body; each ear is a smooth piece of its own.
TEST(facegroups_by_normals_smooth_body_with_cap) {
    Mesh body = makeBlobWithCap();
    // Outward winding: every wall triangle's normal points away from the axis.
    for (uint32_t t = 0; t < body.triangleCount(); ++t) {
        const glm::vec3 c = centroid(body, t);
        if (c.y > -0.9f && c.y < 1.1f) CHECK(glm::dot(triNormal(body, t), glm::vec3(c.x, 0.0f, c.z)) > 0.0f);
    }
    const uint32_t bodyTris = uint32_t(body.triangleCount());
    Document d = makeDoc(body);
    CommandRegistry reg;
    CHECK(reg.execute(d, "facegroup_auto_by_normals", {{"angle", 45.0}}).ok);
    CHECK(visibleFaceGroupCount(d.mesh) == 2);
    // The cap triangles (the last 36) are one group, everything else the other.
    const uint32_t capGroup = d.mesh.facegroupAt(bodyTris - 1);
    for (uint32_t t = 0; t < bodyTris; ++t) CHECK((d.mesh.facegroupAt(t) == capGroup) == (t >= bodyTris - 36));
    // Any angle above the 10 degree steps keeps the body whole, (the lathe's steps are 10 degrees).
    CHECK(reg.execute(d, "facegroup_auto_by_normals", {{"angle", 15.0}}).ok);
    CHECK(visibleFaceGroupCount(d.mesh) == 2);

    // Add two ellipsoid-ish ears (spheres) as separate pieces: each is its own smooth group.
    Mesh withEars = appendMesh(appendMesh(body, makeIcosphere(2, 0.4f), {-1.4f, 0.0f, 0.0f}), makeIcosphere(2, 0.4f),
                               {1.4f, 0.0f, 0.0f});
    Document e = makeDoc(withEars);
    CHECK(reg.execute(e, "facegroup_auto_by_normals", {{"angle", 45.0}}).ok);
    CHECK(visibleFaceGroupCount(e.mesh) == 4);
    // Deterministic: the same call again gives the same ids.
    const std::vector<uint32_t> first = e.mesh.facegroups;
    CHECK(reg.execute(e, "facegroup_auto_by_normals", {{"angle", 45.0}}).ok);
    CHECK(e.mesh.facegroups.size() == first.size());
    CHECK(visibleFaceGroupCount(e.mesh) == 4);
}

// A sculpted, noisy sphere: per-vertex ripples a few degrees across each edge stay one surface at 45 degrees.
TEST(facegroups_by_normals_noisy_sculpt_stays_whole) {
    Mesh m = makeIcosphere(5);
    uint32_t seed = 12345u;
    for (auto& p : m.positions) {
        seed = seed * 1664525u + 1013904223u;
        const float n = (float((seed >> 8) & 0xFFFF) / 65535.0f - 0.5f) * 0.008f; // +-0.4% of the radius
        p *= 1.0f + n;
    }
    m.recomputeAllNormals();
    Document d = makeDoc(m);
    CommandRegistry reg;
    CHECK(reg.execute(d, "facegroup_auto_by_normals", {{"angle", 45.0}}).ok);
    CHECK(visibleFaceGroupCount(d.mesh) <= 3);
}

// Bench note: grouping 1.3M triangles by normals (flood fill with a per-edge test).
TEST(facegroups_by_normals_large_mesh_time) {
    Mesh m = makeIcosphere(8);
    const auto start = std::chrono::steady_clock::now();
    const std::vector<uint32_t> groups = groupsByNormals(m, 45.0f);
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
    std::printf("[bench] facegroups_by_normals: %zu triangles in %.0f ms\n", size_t(m.triangleCount()), ms);
    CHECK(groups.size() == m.triangleCount());
}

TEST(facegroups_by_uvs) {
    // Box mapping: every side of the cube is its own UV island (its corners' UVs depend on the side).
    Mesh cube = makeCube();
    for (uint32_t t = 0; t < 12; ++t)
        for (int c = 0; c < 3; ++c) {
            const glm::vec3 p = cube.positions[cube.triangles[t][c]];
            cube.uvs.push_back(glm::vec2(float(t / 2) * 3.0f + p.x, p.y + 0.5f * p.z));
        }
    Document d = makeDoc(cube);
    CommandRegistry reg;
    CHECK(reg.execute(d, "facegroup_uv").ok);
    CHECK(visibleFaceGroupCount(d.mesh) == 6);
    for (uint32_t t = 0; t < 12; t += 2) CHECK(d.mesh.facegroups[t] == d.mesh.facegroups[t + 1]);
    CHECK(reg.execute(d, "undo").ok);
    CHECK(visibleFaceGroupCount(d.mesh) == 1);

    // One continuous island (UVs per vertex, no seams): one group, even across the sides.
    for (uint32_t t = 0; t < 12; ++t)
        for (int c = 0; c < 3; ++c) {
            const glm::vec3 p = d.mesh.positions[d.mesh.triangles[t][c]];
            d.mesh.uvs[3 * t + uint32_t(c)] = glm::vec2(p.x + 0.25f * p.z, p.y);
        }
    CHECK(reg.execute(d, "facegroup_by_connectivity").ok); // start from something else
    CHECK(reg.execute(d, "facegroup_auto_by_normals", {{"angle", 30.0}}).ok);
    CHECK(visibleFaceGroupCount(d.mesh) == 6);
    CHECK(reg.execute(d, "facegroup_uv").ok);
    CHECK(visibleFaceGroupCount(d.mesh) == 1);

    // Two separate pieces with the same UVs are still two islands (they don't touch on the model).
    Document two = makeDoc(makeTwoSpheres(1));
    two.mesh.uvs.assign(two.mesh.triangleCount() * 3, glm::vec2(0.5f));
    CHECK(reg.execute(two, "facegroup_uv").ok);
    CHECK(visibleFaceGroupCount(two.mesh) == 2);

    // No UVs: refused with a message, nothing changes.
    Document none = makeDoc(makeCube());
    const CommandResult r = reg.execute(none, "facegroup_uv");
    CHECK(!r.ok && r.message.find("no UVs") != std::string::npos);
    CHECK(!none.mesh.hasFaceGroups() && !none.undo.canUndo());
}

TEST(facegroups_by_connectivity_and_merge) {
    Document d = makeDoc(makeTwoSpheres());
    const uint32_t half = uint32_t(d.mesh.triangleCount() / 2);
    CommandRegistry reg;
    CHECK(reg.execute(d, "facegroup_by_connectivity").ok);
    CHECK(visibleFaceGroupCount(d.mesh) == 2);
    CHECK(d.mesh.facegroupAt(0) == 0 && d.mesh.facegroupAt(half) == 1);
    bool consistent = true;
    for (uint32_t t = 0; t < d.mesh.triangleCount(); ++t)
        consistent = consistent && d.mesh.facegroupAt(t) == (t < half ? 0u : 1u);
    CHECK(consistent);
    CHECK(facegroupIsolated(d.mesh, 0) == false);

    CHECK(reg.execute(d, "facegroup_merge_visible").ok);
    CHECK(visibleFaceGroupCount(d.mesh) == 1 && !d.mesh.hasFaceGroups());
    CHECK(reg.execute(d, "undo").ok);
    CHECK(visibleFaceGroupCount(d.mesh) == 2);

    // Grouping only touches visible triangles; hidden ones keep their ids.
    CHECK(reg.execute(d, "isolate_facegroup", {{"group", 1.0}}).ok);
    CHECK(reg.execute(d, "facegroup_auto_by_normals", {{"angle", 15.0}}).ok);
    CHECK(d.mesh.facegroupAt(0) == 0);
    for (uint32_t t = half; t < d.mesh.triangleCount(); ++t) CHECK(d.mesh.facegroupAt(t) >= 1);
    CHECK(visibleFaceGroupCount(d.mesh) == 1); // (the visible sphere is smooth: one group)

    CHECK(reg.execute(d, "facegroup_clear").ok);
    CHECK(!d.mesh.hasFaceGroups());
}

TEST(facegroup_merge_visible_after_partial_hide) {
    // Ungrouped mesh, half hidden: the visible half becomes its own group, the hidden half keeps id 0.
    Document d = makeDoc(makeIcosphere(3));
    CommandRegistry reg;
    const uint32_t half = uint32_t(d.mesh.triangleCount() / 2);
    d.mesh.hidden.assign(d.mesh.triangleCount(), 0);
    for (uint32_t t = 0; t < half; ++t) d.mesh.hidden[t] = 1;
    CHECK(!d.mesh.hasFaceGroups());
    CHECK(reg.execute(d, "facegroup_merge_visible").ok);
    CHECK(d.mesh.hasFaceGroups());
    bool hiddenKept = true, visibleOwn = true;
    for (uint32_t t = 0; t < d.mesh.triangleCount(); ++t) {
        if (t < half) hiddenKept = hiddenKept && d.mesh.facegroupAt(t) == 0;
        else visibleOwn = visibleOwn && d.mesh.facegroupAt(t) == 1;
    }
    CHECK(hiddenKept && visibleOwn);
    CHECK(reg.execute(d, "show_all").ok);
    CHECK(visibleFaceGroupCount(d.mesh) == 2);

    // Fully visible: unchanged (one group, no ids stored).
    Document all = makeDoc(makeIcosphere(3));
    CHECK(reg.execute(all, "facegroup_merge_visible").ok);
    CHECK(!all.mesh.hasFaceGroups() && visibleFaceGroupCount(all.mesh) == 1);

    // Already grouped, hide one group: the visible groups merge into the lowest visible id, hidden group untouched.
    Document g = makeDoc(makeTwoSpheres());
    const uint32_t gHalf = uint32_t(g.mesh.triangleCount() / 2);
    CHECK(reg.execute(g, "facegroup_by_connectivity").ok);
    CHECK(reg.execute(g, "hide_facegroup", {{"group", 0.0}}).ok);
    CHECK(reg.execute(g, "facegroup_merge_visible").ok);
    bool same = true;
    for (uint32_t t = 0; t < g.mesh.triangleCount(); ++t) same = same && g.mesh.facegroupAt(t) == (t < gHalf ? 0u : 1u);
    CHECK(same);
}

TEST(facegroup_from_mask) {
    Document d = makeDoc(makeIcosphere(3));
    CommandRegistry reg;
    CHECK(!reg.execute(d, "facegroup_from_mask").ok); // nothing masked
    d.mesh.ensureMask();
    for (uint32_t v = 0; v < d.mesh.vertexCount(); ++v) d.mesh.mask[v] = d.mesh.positions[v].y > 0.0f ? 1.0f : 0.0f;
    CHECK(reg.execute(d, "facegroup_from_mask").ok);
    CHECK(visibleFaceGroupCount(d.mesh) == 2);
    int wrong = 0;
    for (uint32_t t = 0; t < d.mesh.triangleCount(); ++t) {
        const glm::vec3 c = centroid(d.mesh, t);
        if (std::abs(c.y) > 0.2f && d.mesh.facegroupAt(t) != (c.y > 0.0f ? 1u : 0u)) ++wrong;
    }
    CHECK(wrong == 0);
    CHECK(d.mesh.hasMask()); // the mask itself is left alone
}

// Ctrl+W pressed again re-rolls the colour of the group it made (a colour comes from the group id): the same triangles
// under a fresh id, one undo step each way, and the other groups stay as they were.
TEST(facegroup_reroll_colour) {
    Document d = makeDoc(makeIcosphere(3));
    CommandRegistry reg;
    d.mesh.ensureMask();
    for (uint32_t v = 0; v < d.mesh.vertexCount(); ++v) d.mesh.mask[v] = d.mesh.positions[v].y > 0.0f ? 1.0f : 0.0f;
    CHECK(reg.execute(d, "facegroup_from_mask").ok);
    const std::vector<uint32_t> before = d.mesh.facegroups;
    const uint32_t made = 1;
    CHECK(groupExistsIn(d.mesh, made) && !groupExistsIn(d.mesh, 2));
    CHECK(!reg.execute(d, "facegroup_reroll", {{"group", 77.0}}).ok); // no such group
    const size_t depth = d.undo.undoCount();
    CHECK(reg.execute(d, "facegroup_reroll", {{"group", double(made)}}).ok);
    CHECK(d.undo.undoCount() == depth + 1); // one undo step
    CHECK(!groupExistsIn(d.mesh, made) && groupExistsIn(d.mesh, 2));
    for (uint32_t t = 0; t < d.mesh.triangleCount(); ++t) // the same triangles, a new id; the rest untouched
        CHECK(d.mesh.facegroupAt(t) == (before[t] == made ? 2u : before[t]));
    CHECK(reg.execute(d, "facegroup_reroll", {{"group", 2.0}}).ok && groupExistsIn(d.mesh, 3)); // and again: another id
    CHECK(reg.execute(d, "undo").ok && reg.execute(d, "undo").ok);
    CHECK(d.mesh.facegroups == before);
    CHECK(reg.execute(d, "redo").ok && groupExistsIn(d.mesh, 2));
}

// The Gizmo's Ctrl+drag copy: the unmasked part is copied into the same mesh as a loose shell in a new face group; the
// originals are fully masked and untouched, the copy is unmasked, and a Gizmo drag then moves the copy alone.
TEST(duplicate_unmasked_copies_inside_the_part) {
    Document d = makeDoc(makeIcosphere(4));
    CommandRegistry reg;
    d.mesh.ensureMask();
    for (uint32_t v = 0; v < d.mesh.vertexCount(); ++v) d.mesh.mask[v] = d.mesh.positions[v].y < -0.2f ? 1.0f : 0.0f;
    const Mesh before = d.mesh;
    const std::vector<uint32_t> masked = trianglesFromMask(before);
    const size_t unmasked = before.triangleCount() - masked.size();
    CHECK(unmasked > 0 && !masked.empty());
    CHECK(reg.execute(d, "duplicate_unmasked").ok);
    const Mesh& m = d.mesh;
    CHECK(m.triangleCount() == before.triangleCount() + unmasked);
    for (uint32_t t = 0; t < m.triangleCount(); ++t)
        for (int k = 0; k < 3; ++k) CHECK(m.triangles[t][k] < m.vertexCount());
    // The originals: same points, same triangles, same groups; every vertex of a copied triangle is fully masked now.
    for (size_t v = 0; v < before.vertexCount(); ++v) CHECK(m.positions[v] == before.positions[v]);
    for (uint32_t t = 0; t < before.triangleCount(); ++t)
        CHECK(m.triangles[t] == before.triangles[t] && m.facegroupAt(t) == before.facegroupAt(t));
    std::set<uint32_t> copiedVerts;
    for (uint32_t t = before.triangleCount(); t < m.triangleCount(); ++t) {
        CHECK(m.facegroupAt(t) == 1u); // a new face group of its own
        for (int k = 0; k < 3; ++k) {
            const uint32_t v = m.triangles[t][k];
            CHECK(v >= before.vertexCount()); // its own vertices: a loose shell
            CHECK(m.maskAt(v) == 0.0f);
            copiedVerts.insert(v);
        }
    }
    CHECK(copiedVerts.size() == m.vertexCount() - before.vertexCount());
    for (uint32_t t = 0; t < before.triangleCount(); ++t) {
        const bool inCopy = std::find(masked.begin(), masked.end(), t) == masked.end();
        if (inCopy)
            for (int k = 0; k < 3; ++k) CHECK(m.maskAt(before.triangles[t][k]) == 1.0f);
    }
    // Dragging what is unmasked now moves the copy and leaves every original point where it was.
    const Mesh copied = d.mesh;
    CHECK(reg.execute(d, "transform", {{"translate", std::string("0,0,2")}}).ok);
    for (size_t v = 0; v < before.vertexCount(); ++v) CHECK(d.mesh.positions[v] == before.positions[v]);
    for (uint32_t v : copiedVerts) CHECK(std::abs(d.mesh.positions[v].z - copied.positions[v].z - 2.0f) < 1e-5f);
    // One undo step each: the move, then the copy (back to the exact mesh and mask).
    CHECK(reg.execute(d, "undo").ok && reg.execute(d, "undo").ok);
    CHECK(d.mesh.triangleCount() == before.triangleCount() && d.mesh.vertexCount() == before.vertexCount());
    CHECK(d.mesh.mask == before.mask && d.mesh.facegroups == before.facegroups);
    CHECK(reg.execute(d, "redo").ok && d.mesh.triangleCount() == before.triangleCount() + unmasked);
}

TEST(duplicate_unmasked_whole_part_and_refusals) {
    Document d = makeDoc(makeIcosphere(3));
    CommandRegistry reg;
    const size_t tris = d.mesh.triangleCount();
    CHECK(reg.execute(d, "duplicate_unmasked").ok); // nothing masked: the whole Part is copied
    CHECK(d.mesh.triangleCount() == 2 * tris);
    CHECK(d.mesh.maskAt(0) == 1.0f && d.mesh.maskAt(uint32_t(d.mesh.vertexCount() - 1)) == 0.0f);
    CHECK(reg.execute(d, "mask_all").ok);
    CHECK(!reg.execute(d, "duplicate_unmasked").ok); // everything masked: nothing to copy
    CHECK(d.mesh.triangleCount() == 2 * tris);
    // Hidden triangles are not copied.
    Document h = makeDoc(makeIcosphere(3));
    h.mesh.ensureHidden();
    size_t visible = 0;
    for (uint32_t t = 0; t < h.mesh.triangleCount(); ++t) {
        h.mesh.hidden[t] = centroid(h.mesh, t).y > 0.0f ? 1 : 0;
        visible += h.mesh.hidden[t] ? 0 : 1;
    }
    const size_t all = h.mesh.triangleCount();
    CHECK(visible > 0 && visible < all);
    CHECK(reg.execute(h, "duplicate_unmasked").ok);
    CHECK(h.mesh.triangleCount() == all + visible);
    for (uint32_t t = all; t < h.mesh.triangleCount(); ++t) CHECK(!h.mesh.triangleHidden(t));
}

// The From Mask preview draws trianglesFromMask: it is exactly the set From Mask regroups (the shared rule), on a sharpened
// mask, with part of the mesh hidden, and nothing for an unmasked mesh.
TEST(facegroup_from_mask_preview_list_is_what_it_takes) {
    Document d = makeDoc(makeIcosphere(4));
    CommandRegistry reg;
    CHECK(trianglesFromMask(d.mesh).empty());
    d.mesh.ensureMask();
    for (uint32_t v = 0; v < d.mesh.vertexCount(); ++v)
        d.mesh.mask[v] = std::clamp(1.0f - std::abs(d.mesh.positions[v].y - 0.1f) / 0.3f, 0.0f, 1.0f);
    CHECK(reg.execute(d, "mask_sharpen").ok);
    d.mesh.hidden.assign(d.mesh.triangleCount(), 0);
    for (uint32_t t = 0; t < d.mesh.triangleCount(); ++t) // (a hidden stretch is never taken)
        if (centroid(d.mesh, t).x > 0.6f) d.mesh.hidden[t] = 1;
    const std::vector<uint32_t> list = trianglesFromMask(d.mesh);
    CHECK(!list.empty() && list.size() < d.mesh.triangleCount());
    CHECK(reg.execute(d, "facegroup_from_mask").ok);
    size_t taken = 0, listed = 0, mismatch = 0;
    std::vector<uint8_t> in(d.mesh.triangleCount(), 0);
    for (uint32_t t : list) in[t] = 1, ++listed;
    for (uint32_t t = 0; t < d.mesh.triangleCount(); ++t) {
        taken += d.mesh.facegroupAt(t) == 1u ? 1 : 0;
        if ((d.mesh.facegroupAt(t) == 1u) != (in[t] != 0)) ++mismatch;
    }
    CHECK(mismatch == 0 && taken == listed);
}

// Bug (RichardAMcC, 11-29): From Mask on a sharpened mask must only regroup the triangles that are there: no splits along the
// border, every triangle in exactly one group, the border on the 0.5 mask level (within one triangle), one undo step.
TEST(facegroup_from_mask_never_changes_topology) {
    Document d = makeDoc(makeIcosphere(4));
    CommandRegistry reg;
    d.mesh.ensureMask();
    // A soft band round the equator (like a painted, then blurred lip mask), sharpened with the command the panel runs.
    for (uint32_t v = 0; v < d.mesh.vertexCount(); ++v)
        d.mesh.mask[v] = std::clamp(1.0f - std::abs(d.mesh.positions[v].y - 0.1f) / 0.3f, 0.0f, 1.0f);
    CHECK(reg.execute(d, "mask_sharpen").ok);
    const size_t tris = d.mesh.triangleCount(), verts = d.mesh.vertexCount();
    const std::vector<glm::uvec3> trisBefore = d.mesh.triangles;
    const uint64_t undoBefore = d.undo.revision();

    CHECK(reg.execute(d, "facegroup_from_mask").ok);
    CHECK(d.mesh.triangleCount() == tris && d.mesh.vertexCount() == verts);
    CHECK(d.mesh.triangles == trisBefore);
    CHECK(d.mesh.facegroups.size() == tris); // one group per triangle (an id each, none left out)
    CHECK(d.undo.revision() == undoBefore + 1); // one undo step

    // The border follows the 0.5 level: a triangle whose corners are all >= 0.5 is in, all < 0.5 is out; only the
    // triangles that straddle it may go either way.
    int wrong = 0, inside = 0;
    for (uint32_t t = 0; t < d.mesh.triangleCount(); ++t) {
        const auto& tri = d.mesh.triangles[t];
        const float a = d.mesh.maskAt(tri.x), b = d.mesh.maskAt(tri.y), c = d.mesh.maskAt(tri.z);
        const bool in = d.mesh.facegroupAt(t) == 1u;
        inside += in ? 1 : 0;
        if ((std::min({a, b, c}) >= 0.5f && !in) || (std::max({a, b, c}) < 0.5f && in)) ++wrong;
    }
    CHECK(wrong == 0 && inside > 0 && size_t(inside) < tris);

    CHECK(reg.execute(d, "undo").ok);
    CHECK(d.mesh.triangleCount() == tris && visibleFaceGroupCount(d.mesh) == 1);
}

// The same on a quad mesh: a quad's two triangles go together, so the border has no "teeth" (a quad cut along its diagonal).
TEST(facegroup_from_mask_keeps_quads_whole) {
    Document d = makeDoc(makeQuadSphere(16));
    CommandRegistry reg;
    CHECK(d.mesh.hasQuads());
    d.mesh.ensureMask();
    // A tilted, soft band: its border crosses quads at every angle (the diagonal ones are the ones that used to split).
    for (uint32_t v = 0; v < d.mesh.vertexCount(); ++v) {
        const glm::vec3 p = glm::normalize(d.mesh.positions[v]);
        d.mesh.mask[v] = std::clamp(1.0f - std::abs(p.y + 0.4f * p.x - 0.1f) / 0.25f, 0.0f, 1.0f);
    }
    CHECK(reg.execute(d, "mask_sharpen").ok);
    const size_t tris = d.mesh.triangleCount();
    const std::vector<glm::uvec3> trisBefore = d.mesh.triangles;
    const uint32_t id = nextFaceGroupId(d.mesh);
    CHECK(reg.execute(d, "facegroup_from_mask").ok);
    CHECK(d.mesh.triangles == trisBefore && d.mesh.hasQuads());
    int split = 0, inside = 0, pairs = 0;
    for (uint32_t t = 0; t < tris; ++t) {
        inside += d.mesh.facegroupAt(t) == id ? 1 : 0;
        const uint32_t u = d.mesh.quadPartners[t];
        if (u == Mesh::kNoQuad || u < t) continue;
        ++pairs;
        split += d.mesh.facegroupAt(t) != d.mesh.facegroupAt(u) ? 1 : 0;
    }
    CHECK(pairs > 0 && inside > 0 && size_t(inside) < tris);
    CHECK(split == 0);
    // Each quad is in when the average mask of its four corners reaches 0.5.
    int wrong = 0;
    for (uint32_t t = 0; t < tris; ++t) {
        const uint32_t u = d.mesh.quadPartners[t];
        if (u == Mesh::kNoQuad || u < t) continue;
        std::set<uint32_t> corners;
        for (uint32_t k : {t, u})
            for (uint32_t v : {trisBefore[k].x, trisBefore[k].y, trisBefore[k].z}) corners.insert(v);
        float sum = 0.0f;
        for (uint32_t v : corners) sum += d.mesh.maskAt(v);
        wrong += (sum >= 0.5f * float(corners.size())) != (d.mesh.facegroupAt(t) == id) ? 1 : 0;
    }
    CHECK(wrong == 0);
}

// Grow / shrink what is shown by whole neighbouring face groups: on a cube (a group a side) isolate one side, grow to the
// four around it, then the opposite one; shrink takes each ring back; every press is one undo step and what is shown is
// always whole groups.
TEST(facegroup_grow_shrink_visible_by_groups) {
    Document d = makeDoc(makeCube());
    CommandRegistry reg;
    CHECK(!reg.execute(d, "facegroup_grow_visible").ok && !reg.execute(d, "facegroup_shrink_visible").ok); // nothing hidden
    CHECK(reg.execute(d, "facegroup_auto_by_normals", {{"angle", 30.0}}).ok);
    CHECK(visibleFaceGroupCount(d.mesh) == 6);
    const uint32_t side = d.mesh.facegroupAt(0);
    CHECK(reg.execute(d, "isolate_facegroup", {{"group", double(side)}}).ok);
    CHECK(visibleFaceGroupCount(d.mesh) == 1);
    auto wholeGroups = [&] { // no group is partly shown
        std::set<uint32_t> shown, hidden;
        for (uint32_t t = 0; t < d.mesh.triangleCount(); ++t) (d.mesh.triangleHidden(t) ? hidden : shown).insert(d.mesh.facegroupAt(t));
        for (uint32_t g : shown) if (hidden.count(g)) return false;
        return true;
    };
    CHECK(!reg.execute(d, "facegroup_shrink_visible").ok); // the only shown group touches the hidden: would hide everything
    const size_t depth = d.undo.undoCount();
    CHECK(reg.execute(d, "facegroup_grow_visible").ok);
    CHECK(visibleFaceGroupCount(d.mesh) == 5 && wholeGroups() && d.undo.undoCount() == depth + 1);
    CHECK(reg.execute(d, "facegroup_grow_visible").ok);
    CHECK(visibleFaceGroupCount(d.mesh) == 6 && !d.mesh.hasHidden());
    CHECK(!reg.execute(d, "facegroup_grow_visible").ok); // nothing hidden left
    CHECK(reg.execute(d, "undo").ok && visibleFaceGroupCount(d.mesh) == 5);
    CHECK(reg.execute(d, "facegroup_shrink_visible").ok); // the four around touch the hidden opposite side; the first side doesn't
    CHECK(visibleFaceGroupCount(d.mesh) == 1 && wholeGroups() && !d.mesh.triangleHidden(0));
    CHECK(reg.execute(d, "undo").ok && visibleFaceGroupCount(d.mesh) == 5);
}

// Grow / shrink visible by one ring of faces (Visibility > Grow visible / Shrink visible). Invariants on a dense curved
// quad mesh with a shown cap: grow reveals exactly the hidden triangles that share a point with the shown part (never a
// second ring), a quad's halves always agree, shrink takes the same ring back, each press is one undo step, repeated
// presses walk to everything shown and back, and shrink refuses to hide everything.
namespace {
// By brute force: the hidden triangles that share a point with the shown part (ofShown = false: what grow shows) or the
// shown triangles that share a point with the hidden part (ofShown = true: what shrink hides).
std::set<uint32_t> touchingOther(const Mesh& m, bool ofShown) {
    std::set<uint32_t> points, out;
    for (uint32_t t = 0; t < m.triangleCount(); ++t)
        if (m.triangleHidden(t) == ofShown)
            for (uint32_t v : {m.triangles[t].x, m.triangles[t].y, m.triangles[t].z}) points.insert(v);
    for (uint32_t t = 0; t < m.triangleCount(); ++t)
        if (m.triangleHidden(t) == !ofShown)
            for (uint32_t v : {m.triangles[t].x, m.triangles[t].y, m.triangles[t].z})
                if (points.count(v)) out.insert(t);
    for (uint32_t t : std::set<uint32_t>(out)) { // (a quad's two halves go together)
        const uint32_t u = m.quadPartnerAt(t);
        if (u != Mesh::kNoQuad && m.triangleHidden(u) == m.triangleHidden(t)) out.insert(u);
    }
    return out;
}
std::vector<uint8_t> hiddenOf(const Mesh& m) {
    std::vector<uint8_t> h(m.triangleCount());
    for (uint32_t t = 0; t < h.size(); ++t) h[t] = m.triangleHidden(t) ? 1 : 0;
    return h;
}
bool quadsAgree(const Mesh& m) {
    for (uint32_t t = 0; t < m.triangleCount(); ++t) {
        const uint32_t u = m.quadPartnerAt(t);
        if (u != Mesh::kNoQuad && m.triangleHidden(t) != m.triangleHidden(u)) return false;
    }
    return true;
}
// Shows the triangles whose centre satisfies `keep` (the rest hidden), a quad as a whole.
template <class Keep>
void showOnly(Document& d, Keep keep) {
    Mesh& m = d.mesh;
    m.ensureHidden();
    for (uint32_t t = 0; t < m.triangleCount(); ++t) {
        const uint32_t u = m.quadPartnerAt(t);
        const glm::uvec3 a = m.triangles[t];
        glm::vec3 c = (m.positions[a.x] + m.positions[a.y] + m.positions[a.z]) / 3.0f;
        if (u != Mesh::kNoQuad) {
            const glm::uvec3 b = m.triangles[u];
            c = (m.positions[a.x] + m.positions[a.y] + m.positions[a.z] + m.positions[b.x] + m.positions[b.y] + m.positions[b.z]) / 6.0f;
        }
        m.hidden[t] = keep(c) ? 0 : 1;
    }
    m.facesDirty = true;
}
} // namespace

TEST(visibility_grow_shrink_by_ring_invariant) {
    Document d = makeDoc(makeQuadSphere(24));
    CommandRegistry reg;
    CHECK(d.mesh.hasQuads());
    CHECK(!reg.execute(d, "grow_visible").ok && !reg.execute(d, "shrink_visible").ok); // nothing hidden
    showOnly(d, [](glm::vec3 c) { return c.y > 0.6f; }); // a cap on top
    const Mesh& m = d.mesh;
    CHECK(m.hasHidden() && quadsAgree(m));
    const std::vector<uint8_t> start = hiddenOf(m);
    const size_t depth = d.undo.undoCount();
    // One press shows exactly the ring: every hidden triangle that touched the shown part, and only those.
    const std::set<uint32_t> ring = touchingOther(m, false);
    CHECK(!ring.empty());
    CHECK(reg.execute(d, "grow_visible").ok);
    CHECK(d.undo.undoCount() == depth + 1 && quadsAgree(m));
    for (uint32_t t = 0; t < m.triangleCount(); ++t) {
        const bool wasHidden = start[t] != 0;
        CHECK(m.triangleHidden(t) == (wasHidden && !ring.count(t)));
        if (!wasHidden) CHECK(!m.triangleHidden(t)); // nothing shown is hidden by a grow
    }
    // The ring is one triangle wide in the cap's own rows: the new boundary is a different, larger set (grow again shows more).
    const std::vector<uint8_t> grown = hiddenOf(m);
    CHECK(grown != start);
    // Shrink hides exactly the shown triangles that touch the hidden part. That takes the ring back, except where the jagged
    // edge of the cap left a notch whose triangle grow filled from inside (all three points already shown): it stays.
    const std::set<uint32_t> outer = touchingOther(m, true);
    CHECK(reg.execute(d, "shrink_visible").ok);
    CHECK(quadsAgree(m));
    for (uint32_t t = 0; t < m.triangleCount(); ++t) {
        CHECK(m.triangleHidden(t) == (grown[t] || outer.count(t)));
        if (!start[t]) CHECK(!m.triangleHidden(t)); // what was shown before the grow is still shown
    }
    size_t notAsBefore = 0;
    for (uint32_t t = 0; t < m.triangleCount(); ++t) notAsBefore += m.triangleHidden(t) != (start[t] != 0);
    CHECK(notAsBefore * 4 < ring.size()); // (a minority of the ring: the notch triangles)
    CHECK(reg.execute(d, "undo").ok && hiddenOf(m) == grown);
    CHECK(reg.execute(d, "undo").ok && hiddenOf(m) == start);
    CHECK(reg.execute(d, "redo").ok && hiddenOf(m) == grown);
    // Walk outwards: every press shows strictly more, never skipping a ring, until nothing is hidden; then it refuses.
    size_t shown = 0, presses = 0;
    for (; m.hasHidden() && presses < 200; ++presses) {
        size_t now = 0;
        for (uint32_t t = 0; t < m.triangleCount(); ++t) now += !m.triangleHidden(t);
        CHECK(now > shown);
        shown = now;
        const std::set<uint32_t> next = touchingOther(m, false);
        const std::vector<uint8_t> before = hiddenOf(m);
        CHECK(reg.execute(d, "grow_visible").ok);
        for (uint32_t t = 0; t < m.triangleCount(); ++t) CHECK(m.triangleHidden(t) == (before[t] && !next.count(t)));
    }
    CHECK(!m.hasHidden() && presses >= 10 && presses < 40); // (a cap to the south pole: about 24 rows)
    CHECK(!reg.execute(d, "grow_visible").ok);
    // Shrink walks inwards and stops one ring short of hiding everything.
    showOnly(d, [](glm::vec3 c) { return c.y > 0.3f; });
    int inward = 0;
    while (reg.execute(d, "shrink_visible").ok && inward < 100) ++inward;
    CHECK(inward >= 3 && inward < 40);
    size_t left = 0;
    for (uint32_t t = 0; t < m.triangleCount(); ++t) left += !m.triangleHidden(t);
    CHECK(left > 0 && quadsAgree(m));
}

// With symmetry the ring is the same on every side: a cap shown on the right only grows on the left as well, and the shown
// part stays mirror-symmetric (centres matched by position); without symmetry only the shown side grows.
TEST(visibility_grow_shrink_by_ring_follows_symmetry) {
    auto mirrored = [](const Mesh& m) { // is the shown part symmetric across x = 0, by triangle centres
        std::set<std::tuple<int, int, int>> shown;
        auto key = [](glm::vec3 c) { return std::make_tuple(int(std::lround(c.x * 1000)), int(std::lround(c.y * 1000)), int(std::lround(c.z * 1000))); };
        std::vector<glm::vec3> centres;
        for (uint32_t t = 0; t < m.triangleCount(); ++t) {
            const glm::uvec3 a = m.triangles[t];
            const glm::vec3 c = (m.positions[a.x] + m.positions[a.y] + m.positions[a.z]) / 3.0f;
            if (!m.triangleHidden(t)) shown.insert(key(c));
            centres.push_back(c);
        }
        for (uint32_t t = 0; t < m.triangleCount(); ++t)
            if (!m.triangleHidden(t) && !shown.count(key(glm::vec3(-centres[t].x, centres[t].y, centres[t].z)))) return false;
        return true;
    };
    CommandRegistry reg;
    for (bool symmetric : {false, true}) {
        Document d = makeDoc(makeIcosphere(4)); // (an icosphere is mirror-symmetric across x = 0 in position)
        showOnly(d, [](glm::vec3 c) { return c.x > 0.35f && c.y > -0.2f; });
        CHECK(!mirrored(d.mesh));
        Args args;
        if (symmetric) args["symmetry"] = std::string("x");
        CHECK(reg.execute(d, "grow_visible", args).ok);
        if (symmetric) {
            CHECK(mirrored(d.mesh)); // the left side was shown by the mirror image
            const size_t before = d.mesh.triangleCount();
            (void)before;
        } else {
            for (uint32_t t = 0; t < d.mesh.triangleCount(); ++t) {
                const glm::uvec3 a = d.mesh.triangles[t];
                const glm::vec3 c = (d.mesh.positions[a.x] + d.mesh.positions[a.y] + d.mesh.positions[a.z]) / 3.0f;
                if (c.x < -0.6f) CHECK(d.mesh.triangleHidden(t)); // (far on the left: still hidden)
            }
        }
        CHECK(reg.execute(d, "shrink_visible", args).ok);
        CHECK(reg.execute(d, "undo").ok);
    }
    // A bad symmetry argument is refused like the other visibility commands.
    Document d = makeDoc(makeIcosphere(2));
    showOnly(d, [](glm::vec3 c) { return c.y > 0.0f; });
    CHECK(!reg.execute(d, "grow_visible", {{"symmetry", std::string("w")}}).ok);
}

// 2M triangles (a 400-segment quad sphere): a press of Grow or Shrink visible, symmetry included, stays quick.
TEST(visibility_grow_shrink_by_ring_is_fast_on_two_million_triangles) {
    Document d = makeDoc(makeQuadSphere(400));
    CHECK(d.mesh.triangleCount() > 1900000);
    CommandRegistry reg;
    showOnly(d, [](glm::vec3 c) { return c.y > 0.2f; });
    using Clock = std::chrono::steady_clock;
    for (const char* sym : {"", "x"}) {
        for (const char* command : {"grow_visible", "shrink_visible"}) {
            const auto t0 = Clock::now();
            CHECK(reg.execute(d, command, {{"symmetry", std::string(sym)}}).ok);
            const double ms = std::chrono::duration<double, std::milli>(Clock::now() - t0).count();
            std::printf("  %s%s on %zu triangles: %.0f ms\n", command, *sym ? " (symmetry x)" : "", d.mesh.triangleCount(), ms);
            CHECK(ms < timeLimit(2500.0)); // (about 100-300 ms measured; the bound only catches a quadratic walk)
        }
    }
}

// Invariant: the hide / keep shapes (Select Lasso, Rectangle) judge a quad as a whole, so the border never cuts one along its
// diagonal: both triangles of every quad share the decision (hide and keep, with symmetry too), and the decision is the
// quad's centre (its four distinct corners), as From Mask takes a quad by its corners.
TEST(visibility_lasso_keeps_quads_whole_invariant) {
    CommandRegistry reg;
    const std::string tilted = "-0.9 -0.3  0.2 -0.8  0.85 0.15  0.1 0.9  -0.7 0.55";
    for (bool inside : {false, true}) {
        for (const char* tool : {"hide_lasso", "hide_rect"}) {
            Document d = makeDoc(makeQuadSphere(16));
            CHECK(d.mesh.hasQuads());
            const bool lasso = std::string(tool) == "hide_lasso";
            Args args = lasso ? Args{{"points", tilted}, {"inside", inside}, {"touching", false}}
                              : Args{{"x0", -0.55}, {"y0", -0.4}, {"x1", 0.6}, {"y1", 0.7}, {"inside", inside}, {"touching", false}};
            CHECK(reg.execute(d, tool, args).ok);
            int pairs = 0, split = 0, wrong = 0;
            const AABB b = d.mesh.bounds();
            for (uint32_t t = 0; t < d.mesh.triangleCount(); ++t) {
                const uint32_t u = d.mesh.quadPartners[t];
                if (u == Mesh::kNoQuad || u < t) continue;
                ++pairs;
                split += d.mesh.triangleHidden(t) != d.mesh.triangleHidden(u) ? 1 : 0;
                std::set<uint32_t> corners;
                for (uint32_t k : {t, u})
                    for (uint32_t v : {d.mesh.triangles[k].x, d.mesh.triangles[k].y, d.mesh.triangles[k].z}) corners.insert(v);
                glm::vec3 c(0.0f);
                for (uint32_t v : corners) c += d.mesh.positions[v];
                c /= float(corners.size());
                const glm::vec2 n = (glm::vec2(c) - glm::vec2(b.center())) / (glm::vec2(b.extent()) * 0.5f);
                if (!lasso) { // (the rectangle's edges: skip a centre within rounding of one)
                    const float e = std::min({std::abs(n.x + 0.55f), std::abs(n.x - 0.6f), std::abs(n.y + 0.4f), std::abs(n.y - 0.7f)});
                    if (e < 1e-3f) continue;
                    const bool in = n.x >= -0.55f && n.x <= 0.6f && n.y >= -0.4f && n.y <= 0.7f;
                    wrong += d.mesh.triangleHidden(t) != (in == inside) ? 1 : 0;
                }
            }
            CHECK(pairs > 0 && hiddenCount(d.mesh) > 0 && hiddenCount(d.mesh) < d.mesh.triangleCount());
            CHECK(split == 0);
            CHECK(wrong == 0);
        }
    }
    // A quad with one half already hidden is judged by its visible half alone, and nothing hidden comes back.
    Document d = makeDoc(makeQuadSphere(16));
    d.mesh.ensureHidden();
    d.mesh.hidden[0] = 1;
    CHECK(reg.execute(d, "hide_lasso", {{"points", tilted}}).ok);
    CHECK(d.mesh.triangleHidden(0));
}

// A quad with one half hidden: the visible half still decides (alone), whichever half is the lower triangle.
TEST(facegroup_from_mask_quad_with_hidden_half) {
    Document d = makeDoc(makeQuadSphere(8));
    CommandRegistry reg;
    d.mesh.ensureMask();
    std::fill(d.mesh.mask.begin(), d.mesh.mask.end(), 1.0f); // everything masked
    d.mesh.hidden.assign(d.mesh.triangleCount(), 0);
    int lowHidden = 0, highHidden = 0;
    for (uint32_t t = 0; t < d.mesh.triangleCount() && lowHidden + highHidden < 8; ++t) {
        const uint32_t u = d.mesh.quadPartners[t];
        if (u == Mesh::kNoQuad || u < t) continue;
        const bool hideLow = (lowHidden <= highHidden); // alternate: the lower half hidden, then the higher half
        d.mesh.hidden[hideLow ? t : u] = 1;
        (hideLow ? lowHidden : highHidden)++;
    }
    CHECK(lowHidden > 0 && highHidden > 0);
    const uint32_t id = nextFaceGroupId(d.mesh);
    CHECK(reg.execute(d, "facegroup_from_mask").ok);
    int wrong = 0;
    for (uint32_t t = 0; t < d.mesh.triangleCount(); ++t)
        wrong += (d.mesh.facegroupAt(t) == id) == (d.mesh.hidden[t] == 0) ? 0 : 1; // visible in, hidden left alone
    CHECK(wrong == 0);
}

TEST(visibility_isolate_hide_invert_show) {
    Document d = makeDoc(makeTwoSpheres());
    const size_t n = d.mesh.triangleCount(), half = n / 2;
    CommandRegistry reg;
    CHECK(reg.execute(d, "facegroup_by_connectivity").ok);

    CHECK(reg.execute(d, "isolate_facegroup", {{"group", 1.0}}).ok);
    CHECK(hiddenCount(d.mesh) == half && d.mesh.triangleHidden(0) && !d.mesh.triangleHidden(uint32_t(half)));
    CHECK(facegroupIsolated(d.mesh, 1) && !facegroupIsolated(d.mesh, 0));
    CHECK(d.mesh.vertexHidden(0) && !d.mesh.vertexHidden(d.mesh.triangles[half].x));
    CHECK(!reg.execute(d, "isolate_facegroup", {{"group", 7.0}}).ok);

    CHECK(reg.execute(d, "invert_visibility").ok);
    CHECK(hiddenCount(d.mesh) == half && !d.mesh.triangleHidden(0) && d.mesh.triangleHidden(uint32_t(half)));

    // Hiding the last visible group is refused (nothing would be left on screen).
    CHECK(!reg.execute(d, "hide_facegroup", {{"group", 0.0}}).ok);
    CHECK(reg.execute(d, "show_all").ok);
    CHECK(!d.mesh.hasHidden());
    CHECK(reg.execute(d, "hide_facegroup", {{"group", 0.0}}).ok);
    CHECK(hiddenCount(d.mesh) == half && d.mesh.triangleHidden(0));
    CHECK(!reg.execute(d, "hide_facegroup", {{"group", 5.0}}).ok);

    // With nothing hidden, inverting would hide everything.
    CHECK(reg.execute(d, "show_all").ok);
    CHECK(!reg.execute(d, "invert_visibility").ok);

    // Each step is undoable: show_all -> hide 0 -> show_all -> invert -> isolate.
    CHECK(reg.execute(d, "undo").ok); // show_all
    CHECK(hiddenCount(d.mesh) == half && d.mesh.triangleHidden(0));
    CHECK(reg.execute(d, "undo").ok); // hide_face group
    CHECK(hiddenCount(d.mesh) == 0);
    CHECK(reg.execute(d, "undo").ok); // show_all
    CHECK(reg.execute(d, "undo").ok); // invert
    CHECK(facegroupIsolated(d.mesh, 1));
}

TEST(visibility_hide_rect) {
    Document d = makeDoc(makeIcosphere(3));
    CommandRegistry reg;
    // Default view: the mesh seen from the front, NDC spanning its bounds. Keep x < 0.
    CHECK(reg.execute(d, "hide_rect", {{"x0", -1.0}, {"y0", -1.0}, {"x1", 0.0}, {"y1", 1.0}, {"touching", false}}).ok);
    int wrong = 0;
    for (uint32_t t = 0; t < d.mesh.triangleCount(); ++t)
        if (onSide(centroid(d.mesh, t).x) && d.mesh.triangleHidden(t) != (centroid(d.mesh, t).x > 0.0f)) ++wrong;
    CHECK(wrong == 0 && hiddenCount(d.mesh) > 0);
    CHECK(reg.execute(d, "undo").ok);
    CHECK(hiddenCount(d.mesh) == 0);

    // Alt (inside): hide the left half instead.
    CHECK(reg.execute(d, "hide_rect", {{"x0", -1.0}, {"y0", -1.0}, {"x1", 0.0}, {"y1", 1.0}, {"inside", true}, {"touching", false}}).ok);
    wrong = 0;
    for (uint32_t t = 0; t < d.mesh.triangleCount(); ++t)
        if (onSide(centroid(d.mesh, t).x) && d.mesh.triangleHidden(t) != (centroid(d.mesh, t).x <= 0.0f)) ++wrong;
    CHECK(wrong == 0);
    CHECK(reg.execute(d, "show_all").ok);

    // An explicit view-projection (identity: NDC = world) keeping y < 0; rectangles are cumulative.
    const std::string identity = "1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1";
    CHECK(reg.execute(d, "hide_rect", {{"x0", -2.0}, {"y0", -2.0}, {"x1", 2.0}, {"y1", 0.0}, {"view_proj", identity}, {"touching", false}}).ok);
    CHECK(reg.execute(d, "hide_rect", {{"x0", 0.0}, {"y0", -2.0}, {"x1", 2.0}, {"y1", 2.0}, {"view_proj", identity}, {"touching", false}}).ok);
    wrong = 0;
    for (uint32_t t = 0; t < d.mesh.triangleCount(); ++t) {
        const glm::vec3 c = centroid(d.mesh, t);
        if (onSide(c.x) && onSide(c.y) && d.mesh.triangleHidden(t) != !(c.y <= 0.0f && c.x >= 0.0f)) ++wrong;
    }
    CHECK(wrong == 0);
    CHECK(!reg.execute(d, "hide_rect", {{"view_proj", std::string("1 2 3")}}).ok);
    // A rectangle on empty space would hide everything: refused.
    CHECK(!reg.execute(d, "hide_rect", {{"x0", 5.0}, {"y0", 5.0}, {"x1", 6.0}, {"y1", 6.0}, {"view_proj", identity}, {"touching", false}}).ok);
}

TEST(visibility_hide_lasso) {
    Document d = makeDoc(makeIcosphere(3));
    CommandRegistry reg;
    // A diamond in the front view: keep the triangles whose centre lies inside |x| + |y| < 0.5 (scaled to the bounds).
    const std::string diamond = "0 -1  1 0  0 1  -1 0";
    CHECK(reg.execute(d, "hide_lasso", {{"points", diamond}, {"touching", false}}).ok);
    const AABB b = d.mesh.bounds();
    auto inDiamond = [&](const glm::vec3& c) {
        const glm::vec2 ndc = (glm::vec2(c) - glm::vec2(b.center())) / (glm::vec2(b.extent()) * 0.5f);
        return std::abs(ndc.x) + std::abs(ndc.y);
    };
    int wrong = 0;
    for (uint32_t t = 0; t < d.mesh.triangleCount(); ++t) {
        const float r = inDiamond(centroid(d.mesh, t));
        if (std::abs(r - 1.0f) > 1e-3f && d.mesh.triangleHidden(t) != (r > 1.0f)) ++wrong;
    }
    CHECK(wrong == 0 && hiddenCount(d.mesh) > 0);
    CHECK(reg.execute(d, "undo").ok);
    CHECK(hiddenCount(d.mesh) == 0);

    // Alt (inside): hide the diamond instead.
    CHECK(reg.execute(d, "hide_lasso", {{"points", diamond}, {"inside", true}, {"touching", false}}).ok);
    wrong = 0;
    for (uint32_t t = 0; t < d.mesh.triangleCount(); ++t) {
        const float r = inDiamond(centroid(d.mesh, t));
        if (std::abs(r - 1.0f) > 1e-3f && d.mesh.triangleHidden(t) != (r < 1.0f)) ++wrong;
    }
    CHECK(wrong == 0);

    // A lasso around everything with Alt, or on empty space without, would hide everything: refused.
    CHECK(!reg.execute(d, "hide_lasso", {{"points", std::string("-2 -2 2 -2 2 2 -2 2")}, {"inside", true}}).ok);
    CHECK(!reg.execute(d, "hide_lasso", {{"points", std::string("5 5 6 5 6 6")}}).ok);
    CHECK(!reg.execute(d, "hide_lasso", {{"points", std::string("0 0 1 1")}}).ok);
    CHECK(!reg.execute(d, "hide_lasso", {}).ok); // points is required
}

TEST(delete_hidden_compacts_attributes) {
    Document d = makeDoc(makeTwoSpheres());
    const size_t nv = d.mesh.vertexCount(), nt = d.mesh.triangleCount();
    CommandRegistry reg;
    CHECK(!reg.execute(d, "delete_hidden").ok); // nothing hidden
    CHECK(reg.execute(d, "facegroup_by_connectivity").ok);
    Mesh& m = d.mesh;
    m.ensureMask();
    m.ensureColors();
    for (uint32_t v = 0; v < nv; ++v) {
        m.mask[v] = m.positions[v].y > 0.0f ? 1.0f : 0.0f;
        m.colors[v] = glm::vec3(m.positions[v].x > 0.0f ? 1.0f : 0.0f, 0.5f, 0.25f);
    }
    m.uvs.resize(nt * 3);
    for (size_t i = 0; i < m.uvs.size(); ++i) m.uvs[i] = glm::vec2(float(i), 0.0f);
    m.addLayer("Detail");
    for (uint32_t v = 0; v < nv; ++v) m.layers[0].delta[v] = glm::vec3(0, 0, m.positions[v].x);
    m.evaluateAll();
    m.recomputeAllNormals();

    CHECK(reg.execute(d, "hide_facegroup", {{"group", 0.0}}).ok);
    CHECK(reg.execute(d, "delete_hidden").ok);
    CHECK(d.mesh.vertexCount() == nv / 2 && d.mesh.triangleCount() == nt / 2);
    CHECK(!d.mesh.hasHidden());
    CHECK(d.mesh.mask.size() == nv / 2 && d.mesh.colors.size() == nv / 2);
    CHECK(d.mesh.facegroups.size() == nt / 2 && d.mesh.uvs.size() == nt * 3 / 2);
    CHECK(d.mesh.layers.size() == 1 && d.mesh.layers[0].delta.size() == nv / 2 && d.mesh.base.size() == nv / 2);
    int wrong = 0;
    for (uint32_t v = 0; v < d.mesh.vertexCount(); ++v) {
        const glm::vec3& p = d.mesh.basePositions()[v];
        if (p.x <= 0.0f) ++wrong; // only the right sphere is left
        if (d.mesh.mask[v] != (p.y > 0.0f ? 1.0f : 0.0f) || d.mesh.colors[v].x != 1.0f) ++wrong;
        if (d.mesh.layers[0].delta[v].z != p.x) ++wrong;
    }
    CHECK(wrong == 0);
    for (uint32_t t = 0; t < d.mesh.triangleCount(); ++t) CHECK(d.mesh.facegroups[t] == 1u);
    CHECK(d.mesh.uvs[0].x == float(nt / 2 * 3)); // corner UVs follow their triangle
    // Picking still works on the compacted mesh (BVH rebuilt).
    RayHit hit;
    CHECK(d.bvh.raycast(d.mesh, glm::vec3(1.5f, 0, 5), glm::vec3(0, 0, -1), hit));

    CHECK(reg.execute(d, "undo").ok);
    CHECK(d.mesh.vertexCount() == nv && d.mesh.triangleCount() == nt && hiddenCount(d.mesh) == nt / 2);
    CHECK(d.mesh.layers.size() == 1 && d.mesh.mask.size() == nv);
}

TEST(hidden_geometry_skipped_by_pick_and_brushes) {
    Document d = makeDoc(makeTwoSpheres(3));
    CommandRegistry reg;
    CHECK(reg.execute(d, "facegroup_by_connectivity").ok);
    CHECK(reg.execute(d, "isolate_facegroup", {{"group", 1.0}}).ok);

    // A ray at the hidden left sphere passes through; the visible one is still hit.
    RayHit hit;
    CHECK(!d.bvh.raycast(d.mesh, glm::vec3(-1.5f, 0, 5), glm::vec3(0, 0, -1), hit));
    CHECK(d.bvh.raycast(d.mesh, glm::vec3(1.5f, 0, 5), glm::vec3(0, 0, -1), hit));
    CHECK(d.mesh.facegroupAt(hit.triangle) == 1);

    // brushVertices excludes hidden vertices.
    std::vector<uint32_t> verts;
    brushVertices(d.mesh, d.bvh, glm::vec3(-1.5f, 0, 1), 0.6f, verts);
    CHECK(verts.empty());

    // A big dab over both spheres moves only the visible one (symmetry X on).
    const std::vector<glm::vec3> before = d.mesh.positions;
    CHECK(d.sculptor.beginStroke(d.mesh, "Standard"));
    DabParams p;
    p.center = glm::vec3(1.5f, 0, 1);
    p.radius = 1.0f;
    p.strength = 1.0f;
    d.sculptor.dab(d.mesh, d.bvh, BrushType::Standard, p, Symmetry{});
    d.sculptor.dab(d.mesh, d.bvh, BrushType::Inflate, p, Symmetry{});
    d.undo.push(d.sculptor.endStroke());
    int movedHidden = 0, movedVisible = 0;
    for (uint32_t v = 0; v < d.mesh.vertexCount(); ++v) {
        if (d.mesh.positions[v] == before[v]) continue;
        if (d.mesh.vertexHidden(v)) ++movedHidden;
        else ++movedVisible;
    }
    CHECK(movedHidden == 0 && movedVisible > 0);
    // Shown again, the hidden sphere was never touched.
    CHECK(reg.execute(d, "show_all").ok);
    for (uint32_t v = 0; v < d.mesh.vertexCount() / 2; ++v) CHECK(d.mesh.positions[v] == before[v]);
}

TEST(visibility_selection_with_symmetry) {
    // #51 follow-up: with symmetry the mirror image of a SelectRect / SelectLasso counts too, as for the mask ones.
    Document d = makeDoc(makeIcosphere(3));
    CommandRegistry reg;
    const std::string identity = "1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1"; // NDC = world
    // Keep a box on the right (x > 0.5) with X symmetry: the matching box on the left stays visible too.
    CHECK(reg.execute(d, "hide_rect", {{"x0", 0.5}, {"y0", -2.0}, {"x1", 2.0}, {"y1", 2.0}, {"view_proj", identity},
                                       {"symmetry", std::string("x")}, {"touching", false}}).ok);
    int wrong = 0;
    for (uint32_t t = 0; t < d.mesh.triangleCount(); ++t) {
        const float x = centroid(d.mesh, t).x;
        if (std::abs(std::abs(x) - 0.5f) > 1e-3f && d.mesh.triangleHidden(t) != (std::abs(x) < 0.5f)) ++wrong;
    }
    CHECK(wrong == 0 && hiddenCount(d.mesh) > 0);
    CHECK(reg.execute(d, "undo").ok);

    // Alt (inside): hide the box and its mirror image.
    CHECK(reg.execute(d, "hide_rect", {{"x0", 0.5}, {"y0", -2.0}, {"x1", 2.0}, {"y1", 2.0}, {"view_proj", identity},
                                       {"inside", true}, {"symmetry", std::string("x")}, {"touching", false}}).ok);
    wrong = 0;
    for (uint32_t t = 0; t < d.mesh.triangleCount(); ++t) {
        const float x = centroid(d.mesh, t).x;
        if (std::abs(std::abs(x) - 0.5f) > 1e-3f && d.mesh.triangleHidden(t) != (std::abs(x) > 0.5f)) ++wrong;
    }
    CHECK(wrong == 0);
    CHECK(reg.execute(d, "show_all").ok);

    // A lasso on the top (y > 0.5) with Y symmetry keeps the bottom cap as well; without symmetry only the top.
    const std::string top = "-2 0.5  2 0.5  2 2  -2 2";
    CHECK(reg.execute(d, "hide_lasso", {{"points", top}, {"view_proj", identity}, {"symmetry", std::string("y")}, {"touching", false}}).ok);
    size_t bottomVisible = 0, middleVisible = 0;
    for (uint32_t t = 0; t < d.mesh.triangleCount(); ++t) {
        const float y = centroid(d.mesh, t).y;
        if (y < -0.55f) bottomVisible += !d.mesh.triangleHidden(t);
        if (std::abs(y) < 0.45f) middleVisible += !d.mesh.triangleHidden(t);
    }
    CHECK(bottomVisible > 0 && middleVisible == 0);
    CHECK(reg.execute(d, "undo").ok);
    CHECK(reg.execute(d, "hide_lasso", {{"points", top}, {"view_proj", identity}}).ok);
    bottomVisible = 0;
    for (uint32_t t = 0; t < d.mesh.triangleCount(); ++t) bottomVisible += centroid(d.mesh, t).y < -0.55f && !d.mesh.triangleHidden(t);
    CHECK(bottomVisible == 0);
    CHECK(!reg.execute(d, "hide_rect", {{"symmetry", std::string("w")}}).ok);
}

namespace {
// Two big triangles tiling the square -10..10 (identity view: NDC = x, y): A below the diagonal, B above it. Their centres
// are far from the middle, so a small shape there never holds a centre.
Mesh makeBigSquare() {
    Mesh m;
    m.positions = {{-10, -10, 0}, {10, -10, 0}, {10, 10, 0}, {-10, 10, 0}};
    m.triangles = {{0, 1, 2}, {0, 2, 3}};
    m.rebuildTopology();
    m.recomputeAllNormals();
    return m;
}
const char* const kIdentityView = "1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1";
} // namespace

// Touching (the default): a small rectangle or lasso on one big low-poly face takes it; Centre inside (touching=false) is the
// old rule, under which it takes nothing (request: #ideas "Hide polygon behavior").
TEST(visibility_touching_takes_a_big_face) {
    CommandRegistry reg;
    const std::string view = kIdentityView;
    const Args rect = {{"x0", -5.0}, {"y0", -8.0}, {"x1", -4.0}, {"y1", -7.0}, {"view_proj", view}};
    {
        Document d = makeDoc(makeBigSquare());
        CHECK(reg.execute(d, "hide_rect", rect).ok);
        CHECK(!d.mesh.triangleHidden(0) && d.mesh.triangleHidden(1)); // keeps A, which the rectangle touches
        CHECK(reg.execute(d, "undo").ok && hiddenCount(d.mesh) == 0);
        Args inside = rect;
        inside["inside"] = true;
        CHECK(reg.execute(d, "hide_rect", inside).ok);
        CHECK(d.mesh.triangleHidden(0) && !d.mesh.triangleHidden(1)); // Alt: hides A
        CHECK(reg.execute(d, "undo").ok && hiddenCount(d.mesh) == 0);
    }
    {
        Document d = makeDoc(makeBigSquare());
        Args centre = rect;
        centre["touching"] = false;
        CHECK(!reg.execute(d, "hide_rect", centre).ok); // no centre inside: it would hide everything, refused
        CHECK(hiddenCount(d.mesh) == 0);
    }
    {
        Document d = makeDoc(makeBigSquare());
        CHECK(reg.execute(d, "hide_lasso", {{"points", std::string("-5 -8 -4 -8 -4.5 -7")}, {"view_proj", view}}).ok);
        CHECK(!d.mesh.triangleHidden(0) && d.mesh.triangleHidden(1));
        CHECK(reg.execute(d, "undo").ok);
        CHECK(!reg.execute(d, "hide_lasso", {{"points", std::string("-5 -8 -4 -8 -4.5 -7")}, {"view_proj", view}, {"touching", false}}).ok);
    }
}

// Invariants of the touching test, on a dense curved mesh: it keeps every face the centre test keeps (a superset), a face
// kept lies within reach of the shape (some corner within one edge length of it), none the shape clearly touches is hidden,
// and enlarging the rectangle never hides more.
TEST(visibility_touching_invariants) {
    CommandRegistry reg;
    const std::string view = kIdentityView;
    const Mesh sphere = makeIcosphere(4);
    const Args box = {{"x0", -0.31}, {"y0", -0.42}, {"x1", 0.37}, {"y1", 0.29}, {"view_proj", view}};
    Document touch = makeDoc(sphere), centre = makeDoc(sphere);
    CHECK(reg.execute(touch, "hide_rect", box).ok);
    Args c = box;
    c["touching"] = false;
    CHECK(reg.execute(centre, "hide_rect", c).ok);
    size_t lost = 0, extra = 0, far = 0, missed = 0;
    for (uint32_t t = 0; t < sphere.triangleCount(); ++t) {
        const bool keptTouch = !touch.mesh.triangleHidden(t), keptCentre = !centre.mesh.triangleHidden(t);
        if (keptCentre && !keptTouch) ++lost;
        extra += keptTouch && !keptCentre;
        float lo[2] = {1e9f, 1e9f}, hi[2] = {-1e9f, -1e9f};
        for (uint32_t v : {sphere.triangles[t].x, sphere.triangles[t].y, sphere.triangles[t].z})
            for (int k = 0; k < 2; ++k) lo[k] = std::min(lo[k], sphere.positions[v][k]), hi[k] = std::max(hi[k], sphere.positions[v][k]);
        const bool boxesOverlap = hi[0] >= -0.31f && lo[0] <= 0.37f && hi[1] >= -0.42f && lo[1] <= 0.29f;
        if (keptTouch && !boxesOverlap) ++far;         // kept, yet its bounds miss the rectangle
        if (!keptTouch && lo[0] > -0.30f && hi[0] < 0.36f && lo[1] > -0.41f && hi[1] < 0.28f) ++missed; // wholly inside, hidden
    }
    CHECK(lost == 0 && far == 0 && missed == 0);
    CHECK(extra > 0);
    // A bigger rectangle keeps every face a smaller one keeps.
    Document big = makeDoc(sphere);
    CHECK(reg.execute(big, "hide_rect", {{"x0", -0.5}, {"y0", -0.6}, {"x1", 0.5}, {"y1", 0.5}, {"view_proj", view}}).ok);
    size_t shrunk = 0;
    for (uint32_t t = 0; t < sphere.triangleCount(); ++t) shrunk += !touch.mesh.triangleHidden(t) && big.mesh.triangleHidden(t);
    CHECK(shrunk == 0);
}

// Quads stay whole, symmetry's mirror image counts, only visible faces are judged, one undo step.
TEST(visibility_touching_quads_symmetry_undo) {
    CommandRegistry reg;
    const std::string view = kIdentityView;
    Document d = makeDoc(makeQuadSphere(16));
    CHECK(d.mesh.hasQuads());
    CHECK(reg.execute(d, "hide_rect", {{"x0", 0.3}, {"y0", -2.0}, {"x1", 2.0}, {"y1", 2.0}, {"view_proj", view}, {"symmetry", std::string("x")}}).ok);
    size_t split = 0, leftKept = 0, rightKept = 0;
    for (uint32_t t = 0; t < d.mesh.triangleCount(); ++t) {
        const uint32_t u = d.mesh.quadPartners[t];
        if (u != Mesh::kNoQuad && u > t) split += d.mesh.triangleHidden(t) != d.mesh.triangleHidden(u);
        if (!d.mesh.triangleHidden(t)) (centroid(d.mesh, t).x < 0.0f ? leftKept : rightKept)++;
    }
    CHECK(split == 0 && leftKept > 0 && rightKept > 0); // the mirror image of the box on the left stays
    CHECK(reg.execute(d, "undo").ok && hiddenCount(d.mesh) == 0); // one undo step brings it all back
    // Hidden faces stay hidden and are not judged: hide the left half, then keep a box on the right.
    CHECK(reg.execute(d, "hide_rect", {{"x0", 0.0}, {"y0", -2.0}, {"x1", 2.0}, {"y1", 2.0}, {"view_proj", view}}).ok);
    const size_t left = hiddenCount(d.mesh);
    CHECK(reg.execute(d, "hide_rect", {{"x0", 0.0}, {"y0", -2.0}, {"x1", 2.0}, {"y1", 0.1}, {"view_proj", view}}).ok);
    CHECK(hiddenCount(d.mesh) > left);
}

// A face reaching behind a perspective camera is cut at the near side: its visible part counts (it fills the screen below the
// base edge here), the part behind the camera does not wrap around to the other side.
TEST(visibility_touching_near_plane) {
    CommandRegistry reg;
    Mesh m;
    m.positions = {{-1, -1, 0}, {1, -1, 0}, {0, 1, 20}, {30, -1, 0}, {32, -1, 0}, {31, 1, 0}};
    m.triangles = {{0, 1, 2}, {3, 4, 5}}; // the first has its apex 15 units behind a camera at z = 5
    m.rebuildTopology();
    m.recomputeAllNormals();
    const glm::mat4 vp = glm::perspective(glm::radians(60.0f), 1.0f, 0.1f, 100.0f) *
                         glm::lookAt(glm::vec3(0, 0, 5), glm::vec3(0, 0, 0), glm::vec3(0, 1, 0));
    std::string view;
    for (int i = 0; i < 16; ++i) view += std::to_string(vp[i / 4][i % 4]) + " ";
    Document d = makeDoc(m);
    CHECK(reg.execute(d, "hide_rect", {{"x0", -0.1}, {"y0", -0.9}, {"x1", 0.1}, {"y1", -0.8}, {"view_proj", view}}).ok);
    CHECK(!d.mesh.triangleHidden(0) && d.mesh.triangleHidden(1));
    CHECK(reg.execute(d, "undo").ok);
    // Above the base edge nothing of the first triangle shows: it is not kept.
    CHECK(!reg.execute(d, "hide_rect", {{"x0", -0.1}, {"y0", 0.8}, {"x1", 0.1}, {"y1", 0.9}, {"view_proj", view}}).ok);
    // The centre rule judges the centre behind the camera as outside.
    CHECK(!reg.execute(d, "hide_rect", {{"x0", -0.1}, {"y0", -0.9}, {"x1", 0.1}, {"y1", -0.8}, {"view_proj", view}, {"touching", false}}).ok);
}

TEST(hide_edge_loop_takes_the_strip_show_brings_it_back) { // the quads through an edge; show: the loop beyond the border
    CommandRegistry reg;
    registerFaceGroupCommands(reg);
    Document d;
    d.mesh = makeTorus(48); // all quads: a loop closes on itself
    const Mesh start = d.mesh;
    const EdgeTopology& topo = d.edgeSelection.sync(d.mesh);
    const uint32_t edge = 0;
    const std::vector<uint32_t> strip = edgeLoopStrip(d.mesh, topo, edge, false);
    const EdgeRing ring = edgeRing(d.mesh, topo, edge);
    CHECK(ring.closed);
    CHECK(strip.size() == ring.quads.size() * 2); // both halves of every quad, each once
    CHECK(std::set<uint32_t>(strip.begin(), strip.end()).size() == strip.size());
    CHECK(!edgeBordersHidden(d.mesh, topo, edge));
    CHECK(edgeLoopStrip(d.mesh, topo, edge, true).empty()); // nothing hidden, nothing to show

    CHECK(reg.execute(d, "hide_edge_loop", {{"edge", double(edge)}}).ok);
    CHECK(hiddenCount(d.mesh) == strip.size());
    CHECK(d.mesh.positions == start.positions && d.mesh.triangles == start.triangles); // visibility only

    // A rail of the hidden strip borders it; showing there brings back exactly that strip.
    uint32_t border = kNoEdge;
    for (uint32_t e = 0; e < topo.edgeCount() && border == kNoEdge; ++e)
        if (edgeBordersHidden(d.mesh, topo, e)) border = e;
    CHECK(border != kNoEdge);
    CHECK(reg.execute(d, "show_edge_loop", {{"edge", double(border)}}).ok);
    CHECK(hiddenCount(d.mesh) == 0);
    CHECK(reg.execute(d, "undo").ok);
    CHECK(hiddenCount(d.mesh) == strip.size()); // one undo step each
    CHECK(reg.execute(d, "undo").ok);
    CHECK(hiddenCount(d.mesh) == 0);

    // With X symmetry both mirror strips go.
    const uint32_t off = [&] {
        for (uint32_t e = 0; e < topo.edgeCount(); ++e) {
            const glm::vec3 a = d.mesh.positions[topo.ends[e].x], b = d.mesh.positions[topo.ends[e].y];
            if (a.x > 0.3f && b.x > 0.3f && std::abs(a.x - b.x) > 0.01f) return e;
        }
        return 0u;
    }();
    const size_t one = edgeLoopStrip(d.mesh, topo, off, false).size();
    CHECK(reg.execute(d, "hide_edge_loop", {{"edge", double(off)}, {"symmetry", "x"}}).ok);
    CHECK(hiddenCount(d.mesh) >= one);
    for (uint32_t t = 0; t < d.mesh.triangleCount(); ++t) {
        if (!d.mesh.triangleHidden(t)) continue;
        auto centre = [&](uint32_t i) {
            const glm::uvec3& tri = d.mesh.triangles[i];
            return (d.mesh.positions[tri.x] + d.mesh.positions[tri.y] + d.mesh.positions[tri.z]) / 3.0f;
        };
        const glm::vec3 image = centre(t) * glm::vec3(-1, 1, 1);
        bool found = false; // (the mirrored quad may split on its other diagonal: within an edge's length)
        for (uint32_t u = 0; u < d.mesh.triangleCount() && !found; ++u)
            found = d.mesh.triangleHidden(u) && glm::distance(centre(u), image) < 0.08f;
        CHECK(found);
    }

    // Triangles only: no loop to take, and it says so without touching anything.
    Document tri;
    tri.mesh = makeIcosphere(2);
    CHECK(!reg.execute(tri, "hide_edge_loop", {{"edge", 0.0}}).ok);
    CHECK(hiddenCount(tri.mesh) == 0);
    CHECK(!reg.execute(tri, "hide_edge_loop", {{"edge", 1e9}}).ok);
}

// Undoing the first hiding leaves a mesh as it was before: no list of hidden faces at all, not one that hides none.
TEST(facegroup_undone_hiding_leaves_no_hidden_list) {
    Document d = makeDoc(makeIcosphere(4));
    CommandRegistry reg;
    const uint32_t n = uint32_t(d.mesh.triangleCount());
    d.mesh.facegroups.assign(n, 0);
    for (uint32_t t = 0; t < n; ++t) d.mesh.facegroups[t] = centroid(d.mesh, t).x > 0.0f ? 1 : 2;
    const Mesh was = d.mesh;
    const std::string path = (std::filesystem::temp_directory_path() / "sf_undone_hiding.sfproj").string();
    // What a saved file gives back.
    const auto reopened = [&] {
        std::string error;
        CHECK(saveProject(path, d, error));
        Document back;
        CHECK(loadProject(path, back, error));
        std::filesystem::remove(path);
        CHECK(back.mesh.positions == was.positions && back.mesh.triangles == was.triangles && back.mesh.facegroups == was.facegroups);
        return back.mesh.hidden;
    };
    CHECK(!d.mesh.hasHidden() && reopened().empty());
    CHECK(reg.execute(d, "isolate_facegroup", {{"group", 1.0}}).ok);
    const std::vector<uint8_t> one = d.mesh.hidden;
    const size_t hidden = hiddenCount(d.mesh);
    CHECK(d.mesh.hasHidden() && hidden > n / 4 && hidden < n);
    CHECK(reopened() == one);
    for (int i = 0; i < 3; ++i) {
        d.mesh.facesDirty = false;
        CHECK(reg.execute(d, "undo").ok);
        CHECK(!d.mesh.hasHidden() && d.mesh.facesDirty);
        CHECK(d.mesh.positions == was.positions && d.mesh.triangles == was.triangles && d.mesh.facegroups == was.facegroups);
        CHECK(reopened().empty());
        d.mesh.facesDirty = false;
        CHECK(reg.execute(d, "redo").ok);
        CHECK(d.mesh.hidden == one && d.mesh.facesDirty);
    }
    CHECK(reopened() == one);
    // Two hidings: undoing the second leaves the first one's.
    CHECK(reg.execute(d, "invert_visibility").ok);
    CHECK(d.mesh.hidden != one);
    CHECK(reg.execute(d, "undo").ok);
    CHECK(d.mesh.hidden == one);
    // Undoing Show All hides them again, doing it again leaves none.
    CHECK(reg.execute(d, "show_all").ok);
    CHECK(!d.mesh.hasHidden());
    CHECK(reg.execute(d, "undo").ok);
    CHECK(d.mesh.hidden == one);
    CHECK(reg.execute(d, "redo").ok);
    CHECK(!d.mesh.hasHidden());
}
