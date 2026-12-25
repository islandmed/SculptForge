// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Polygon mode follows the active symmetry (core/PolySymmetry.h): the vertex partners of X / Y / Z / Radial / Local
// copies, faces matched as polygons (a quad whichever way its diagonal runs), edges, a selection that touches its
// own mirror, and a mesh that isn't symmetric.
#include "TestHarness.h"

#include "core/Document.h"
#include "core/MeshTransform.h"
#include "core/UndoBatch.h"
#include "core/EdgeSelect.h"
#include "core/PolyOps.h"
#include "core/PolySymmetry.h"
#include "core/Cut.h"
#include "core/Primitives.h"
#include "core/Sculpt.h"

#include <cmath>
#include <cstdio>

using namespace sf;

namespace {

Symmetry only(bool x, bool y = false, bool z = false) {
    Symmetry s{x, y, z};
    return s;
}

// The polygons whose corners all satisfy `pick`, as polyOpSelection would hand them to an op.
template <class F>
PolyOpSelection selectCorners(const Mesh& m, F pick) {
    PolyOpSelection s;
    s.triangleFlags.assign(m.triangleCount(), 0);
    for (uint32_t t = 0; t < m.triangleCount(); ++t) {
        const glm::uvec3& tri = m.triangles[t];
        if (pick(m.positions[tri.x]) && pick(m.positions[tri.y]) && pick(m.positions[tri.z])) s.triangleFlags[t] = 1;
    }
    for (uint32_t t = 0; t < m.triangleCount(); ++t) {
        const uint32_t u = m.quadPartnerAt(t);
        if (s.triangleFlags[t] && u != Mesh::kNoQuad) s.triangleFlags[u] = 1;
    }
    std::vector<uint8_t> vert(m.vertexCount(), 0);
    for (uint32_t t = 0; t < m.triangleCount(); ++t)
        if (s.triangleFlags[t]) {
            s.triangles.push_back(t);
            for (uint32_t w : {m.triangles[t].x, m.triangles[t].y, m.triangles[t].z}) vert[w] = 1;
        }
    for (uint32_t v = 0; v < m.vertexCount(); ++v)
        if (vert[v]) s.vertices.push_back(v);
    return s;
}

size_t polygons(const Mesh& m, const std::vector<uint32_t>& tris) {
    size_t n = 0;
    for (uint32_t t : tris) {
        const uint32_t u = m.quadPartnerAt(t);
        n += u == Mesh::kNoQuad || t < u;
    }
    return n;
}

// Every selected vertex has its mirror image (under `c`) selected too.
bool closedUnder(const Mesh& m, const PolyMirrorIndex& idx, const std::vector<uint32_t>& verts) {
    std::vector<uint8_t> has(m.vertexCount(), 0);
    for (uint32_t v : verts) has[v] = 1;
    for (uint32_t v : verts)
        for (size_t c = 0; c < idx.copyCount(); ++c) {
            const uint32_t w = idx.partner(c, v);
            if (w == PolyMirrorIndex::kNone || !has[w]) return false;
        }
    return true;
}

// Polygon mode on `doc` with the faces whose corners all satisfy `pick` selected (the whole quads).
template <class F>
size_t selectFaces(Document& doc, F pick) {
    PolySelection& sel = doc.polySelection;
    sel.sync(doc.mesh);
    sel.setElement(doc.mesh, PolyElement::Faces);
    polySelectAll(sel, doc.mesh, false);
    const Mesh& m = doc.mesh;
    size_t n = 0;
    for (uint32_t t = 0; t < m.triangleCount(); ++t) {
        const glm::uvec3& tri = m.triangles[t];
        if (!(pick(m.positions[tri.x]) && pick(m.positions[tri.y]) && pick(m.positions[tri.z]))) continue;
        const uint32_t u = m.quadPartnerAt(t);
        if (u == Mesh::kNoQuad || t < u) ++n;
        sel.setFace(m, t, true);
    }
    return n;
}

// The polygon centres of `m` (a quad: the mean of its four corners).
std::vector<glm::vec3> centres(const Mesh& m) {
    std::vector<glm::vec3> out;
    for (uint32_t t = 0; t < m.triangleCount(); ++t) {
        const uint32_t u = m.quadPartnerAt(t);
        if (u != Mesh::kNoQuad && u < t) continue;
        const glm::uvec3 a = m.triangles[t];
        glm::vec3 c = m.positions[a.x] + m.positions[a.y] + m.positions[a.z];
        float n = 3.0f;
        if (u != Mesh::kNoQuad) { // the mean of the four corners (not of two triangle centres: that follows the diagonal)
            for (uint32_t w : {m.triangles[u].x, m.triangles[u].y, m.triangles[u].z})
                if (w != a.x && w != a.y && w != a.z) c += m.positions[w], n = 4.0f;
        }
        c /= n;
        out.push_back(c);
    }
    return out;
}

// Every polygon centre has the image of another (itself on the plane) under `flip` within 1e-4, one to one.
bool selfImage(const Mesh& m, const glm::vec3& flip) {
    const std::vector<glm::vec3> c = centres(m);
    std::vector<uint8_t> used(c.size(), 0);
    for (const glm::vec3& p : c) {
        bool found = false;
        for (size_t i = 0; i < c.size() && !found; ++i)
            if (!used[i] && glm::length(c[i] - p * flip) < 1e-4f) used[i] = found = true;
        if (!found) return false;
    }
    return true;
}
// The points alone (a strip cut into triangles may run its diagonals either way on the two sides).
bool symmetricPointsInX(const Mesh& m) {
    std::vector<uint8_t> used(m.vertexCount(), 0);
    for (const glm::vec3& p : m.positions) {
        bool found = false;
        for (size_t i = 0; i < m.positions.size() && !found; ++i)
            if (!used[i] && glm::length(m.positions[i] - p * glm::vec3(-1.0f, 1.0f, 1.0f)) < 1e-4f) used[i] = found = true;
        if (!found) return false;
    }
    return true;
}
// The worst distance from a point to the nearest point at its X mirror place (0 = symmetric).
float pointGapX(const Mesh& m) {
    float worst = 0.0f;
    for (const glm::vec3& p : m.positions) {
        float best = 1e9f;
        for (const glm::vec3& q : m.positions) best = std::min(best, glm::length(q - glm::vec3(-p.x, p.y, p.z)));
        worst = std::max(worst, best);
    }
    return worst;
}
bool symmetricInX(const Mesh& m) { return selfImage(m, glm::vec3(-1.0f, 1.0f, 1.0f)); }

Args symArgs(const char* axes) {
    Args a;
    a["symmetry"] = std::string(axes);
    return a;
}

} // namespace

TEST(poly_symmetry_vertex_partners) {
    const Mesh cube = makeCube(4);
    const PolyMirrorIndex x(cube, only(true));
    CHECK(x.copyCount() == 1);
    for (uint32_t v = 0; v < cube.vertexCount(); ++v) {
        const uint32_t w = x.partner(0, v);
        CHECK(w != PolyMirrorIndex::kNone);
        CHECK(std::abs(cube.positions[w].x + cube.positions[v].x) < 1e-6f);
        CHECK(cube.positions[w].y == cube.positions[v].y && cube.positions[w].z == cube.positions[v].z);
        CHECK(x.partner(0, w) == v); // a mirror is its own inverse
        if (cube.positions[v].x == 0.0f) CHECK(w == v);
    }
    // X, Y and Z together: the seven other copies, each a whole mapping of the vertices.
    const PolyMirrorIndex xyz(cube, only(true, true, true));
    CHECK(xyz.copyCount() == 7);
    for (size_t c = 0; c < xyz.copyCount(); ++c)
        for (uint32_t v = 0; v < cube.vertexCount(); ++v) CHECK(xyz.partner(c, v) != PolyMirrorIndex::kNone);
    // No symmetry on: nothing to follow.
    CHECK(PolyMirrorIndex(cube, Symmetry{false, false, false}).copyCount() == 0);
}

TEST(poly_symmetry_radial_and_local) {
    const Mesh cube = makeCube(4);
    Symmetry r{false, false, false};
    r.radialEnabled = true;
    r.radial = 4;
    r.radialAxis = 1;
    const PolyMirrorIndex around(cube, r);
    CHECK(around.copyCount() == 3);
    for (size_t c = 0; c < around.copyCount(); ++c)
        for (uint32_t v = 0; v < cube.vertexCount(); ++v) CHECK(around.partner(c, v) != PolyMirrorIndex::kNone);
    // Eight turns do not fit a cube's grid (45 degrees): the corners have no partner.
    r.radial = 8;
    const PolyMirrorIndex eight(cube, r);
    size_t lost = 0;
    for (size_t c = 0; c < eight.copyCount(); ++c)
        for (uint32_t v = 0; v < cube.vertexCount(); ++v) lost += eight.partner(c, v) == PolyMirrorIndex::kNone;
    CHECK(lost > 0);

    // Local: a Part turned 30 degrees about Y mirrors across ITS x plane, not the world's.
    Mesh turned = makeCube(4);
    const glm::mat3 R = glm::mat3(glm::rotate(glm::mat4(1.0f), glm::radians(30.0f), glm::vec3(0, 1, 0)));
    for (glm::vec3& p : turned.positions) p = R * p;
    turned.frame.axes = R;
    Symmetry local = only(true);
    local.local = true;
    local.pivot = symmetryPivot(turned);
    local.frame = turned.frame.axes;
    const PolyMirrorIndex mine(turned, local);
    const PolyMirrorIndex world(turned, only(true));
    size_t lostWorld = 0;
    for (uint32_t v = 0; v < turned.vertexCount(); ++v) {
        CHECK(mine.partner(0, v) != PolyMirrorIndex::kNone);
        lostWorld += world.partner(0, v) == PolyMirrorIndex::kNone;
    }
    CHECK(lostWorld > 0);
}

TEST(poly_symmetry_faces_expand_to_the_other_side) {
    const Mesh cube = makeCube(4);
    const PolyMirrorIndex idx(cube, only(true));
    PolyOpSelection sel = selectCorners(cube, [](const glm::vec3& p) { return p.x > 0.2f && p.y > 0.9f; }); // the top, +X half
    const size_t before = polygons(cube, sel.triangles);
    CHECK(before == 4); // one column of 4 cells along z, x from 0.5 to 1
    const EdgeTopology topo = *buildEdgeTopology(cube);
    const PolyMirrorStats s = mirrorPolySelection(cube, topo, idx, PolyElement::Faces, sel);
    std::printf("  selected %zu, added %zu, unmatched %zu\n", s.selected, s.added, s.unmatched);
    CHECK(s.selected == 4 && s.added == 4 && s.unmatched == 0);
    CHECK(polygons(cube, sel.triangles) == 8);
    CHECK(closedUnder(cube, idx, sel.vertices));
    for (uint32_t t : sel.triangles) CHECK(sel.triangleFlags[t] == 1);
    size_t flags = 0;
    for (uint8_t f : sel.triangleFlags) flags += f;
    CHECK(flags == sel.triangles.size());
    // Expanding again changes nothing (the union is its own mirror).
    const size_t n = sel.triangles.size();
    const PolyMirrorStats again = mirrorPolySelection(cube, topo, idx, PolyElement::Faces, sel);
    CHECK(again.added == 0 && sel.triangles.size() == n);
    // One cell in a corner of the top face: four copies under X and Z.
    PolyOpSelection corner = selectCorners(cube, [](const glm::vec3& p) { return p.x > 0.2f && p.z > 0.2f && p.y > 0.9f; });
    const PolyMirrorIndex xz(cube, only(true, false, true));
    mirrorPolySelection(cube, topo, xz, PolyElement::Faces, corner);
    CHECK(polygons(cube, corner.triangles) == 4);
}

TEST(poly_symmetry_a_selection_on_the_plane_is_its_own_mirror) {
    const Mesh cube = makeCube(3); // an odd grid: the middle cells straddle the x = 0 plane
    const PolyMirrorIndex idx(cube, only(true));
    PolyOpSelection sel = selectCorners(cube, [](const glm::vec3& p) { return std::abs(p.x) < 0.5f && p.y > 0.9f && std::abs(p.z) < 0.5f; });
    CHECK(polygons(cube, sel.triangles) == 1);
    const EdgeTopology topo = *buildEdgeTopology(cube);
    const PolyMirrorStats s = mirrorPolySelection(cube, topo, idx, PolyElement::Faces, sel);
    CHECK(s.unmatched == 0 && s.added == 0);
    CHECK(polygons(cube, sel.triangles) == 1);
}

TEST(poly_symmetry_quads_match_whichever_way_the_diagonal_runs) {
    // Two quads mirrored across x = 0, cut along different diagonals.
    Mesh m;
    m.positions = {{-1, 0, 0}, {0, 0, 0}, {1, 0, 0}, {-1, 1, 0}, {0, 1, 0}, {1, 1, 0}};
    m.triangles = {{0, 1, 4}, {0, 4, 3},   // left quad, diagonal 0-4
                   {1, 2, 5}, {1, 5, 4}};  // right quad, diagonal 1-5 (the mirror image would be 2-4)
    m.normals.assign(m.positions.size(), glm::vec3(0, 0, 1));
    m.pairQuad(0, 1);
    m.pairQuad(2, 3);
    const PolyMirrorIndex idx(m, only(true));
    const EdgeTopology topo = *buildEdgeTopology(m);
    PolyOpSelection sel; // the right quad
    sel.triangles = {2, 3};
    sel.triangleFlags = {0, 0, 1, 1};
    sel.vertices = {1, 2, 4, 5};
    const PolyMirrorStats s = mirrorPolySelection(m, topo, idx, PolyElement::Faces, sel);
    CHECK(s.selected == 1 && s.added == 1 && s.unmatched == 0);
    CHECK((sel.triangles == std::vector<uint32_t>{0, 1, 2, 3}));
}

TEST(poly_symmetry_an_asymmetric_mesh_reports_what_has_no_partner) {
    Mesh cube = makeCube(4);
    // One vertex nudged far past the tolerance on the -X side: its +X partner's faces cannot find it.
    uint32_t nudged = ~0u;
    for (uint32_t v = 0; v < cube.vertexCount(); ++v)
        if (cube.positions[v].x < -0.9f && cube.positions[v].y > 0.9f && cube.positions[v].z > 0.4f) nudged = v;
    CHECK(nudged != ~0u);
    cube.positions[nudged].x -= 0.05f;
    const PolyMirrorIndex idx(cube, only(true));
    const EdgeTopology topo = *buildEdgeTopology(cube);
    PolyOpSelection sel = selectCorners(cube, [](const glm::vec3& p) { return p.x > 0.2f && p.y > 0.9f; });
    const size_t before = polygons(cube, sel.triangles);
    const PolyMirrorStats s = mirrorPolySelection(cube, topo, idx, PolyElement::Faces, sel);
    std::printf("  %s\n", s.text().c_str());
    CHECK(s.unmatched >= 1);
    CHECK(s.added == before - s.unmatched);
    CHECK(s.text().find("not found") != std::string::npos && s.text().find("mirror partner") != std::string::npos);
    // Within the tolerance (1e-4 of the diagonal) it still matches.
    Mesh near = makeCube(4);
    near.positions[nudged].x -= 1e-5f;
    const PolyMirrorIndex idx2(near, only(true));
    PolyOpSelection sel2 = selectCorners(near, [](const glm::vec3& p) { return p.x > 0.2f && p.y > 0.9f; });
    const PolyMirrorStats s2 = mirrorPolySelection(near, *buildEdgeTopology(near), idx2, PolyElement::Faces, sel2);
    CHECK(s2.unmatched == 0 && s2.added == before);
    CHECK(PolyMirrorStats{}.text().empty());
}

TEST(poly_symmetry_edges_and_points) {
    const Mesh cube = makeCube(4);
    const PolyMirrorIndex idx(cube, only(true));
    const EdgeTopology topo = *buildEdgeTopology(cube);
    // One edge on the top face, +X side.
    PolyOpSelection sel;
    for (uint32_t e = 0; e < topo.edgeCount() && sel.edges.empty(); ++e) {
        const glm::vec3 a = cube.positions[topo.ends[e].x], b = cube.positions[topo.ends[e].y];
        if (a.y > 0.9f && b.y > 0.9f && a.x > 0.2f && b.x > 0.2f) sel.edges.push_back(e), sel.edgePairs.push_back(topo.ends[e]);
    }
    CHECK(sel.edges.size() == 1);
    sel.vertices = {topo.ends[sel.edges[0]].x, topo.ends[sel.edges[0]].y};
    std::sort(sel.vertices.begin(), sel.vertices.end());
    sel.triangleFlags.assign(cube.triangleCount(), 0);
    const PolyMirrorStats s = mirrorPolySelection(cube, topo, idx, PolyElement::Edges, sel);
    CHECK(s.selected == 1 && s.added == 1 && s.unmatched == 0);
    CHECK(sel.edges.size() == 2 && sel.edgePairs.size() == 2 && sel.vertices.size() == 4);
    for (size_t i = 0; i < sel.edges.size(); ++i) CHECK(topo.ends[sel.edges[i]] == sel.edgePairs[i]);
    CHECK(closedUnder(cube, idx, sel.vertices));
    // Points.
    PolyOpSelection pts;
    pts.vertices = {sel.vertices[0]};
    pts.triangleFlags.assign(cube.triangleCount(), 0);
    const PolyMirrorStats p = mirrorPolySelection(cube, topo, idx, PolyElement::Points, pts);
    CHECK(p.selected == 1 && p.added + 1 == pts.vertices.size());
}

TEST(poly_symmetry_delete_follows_x_in_one_undo_step) {
    Document doc;
    doc.setMesh(makeCube(4)); // 96 quads, mirror-symmetric
    const Mesh before = doc.mesh;
    CHECK(symmetricInX(before));
    CHECK(selectFaces(doc, [](const glm::vec3& p) { return p.x > 0.2f && p.y > 0.9f; }) == 4);
    const size_t steps = doc.undo.undoCount();
    CommandResult r = runPolyOp(doc, "delete", symArgs("x"));
    std::printf("  %s\n", r.message.c_str());
    CHECK(r.ok && r.message.find("Deleted 8 faces (mirrored)") == 0);
    CHECK(doc.mesh.triangleCount() == before.triangleCount() - 16);
    CHECK(symmetricInX(doc.mesh)); // both sides went
    CHECK(doc.undo.undoCount() == steps + 1);
    CHECK(doc.undo.undo(doc.mesh, doc.bvh));
    CHECK(doc.mesh.triangles == before.triangles && doc.mesh.positions == before.positions);
    // The same without symmetry deletes one side only (nothing changed for everyone not using it).
    doc.polySelection.clear();
    selectFaces(doc, [](const glm::vec3& p) { return p.x > 0.2f && p.y > 0.9f; });
    r = runPolyOp(doc, "delete", {});
    CHECK(r.ok && r.message.find("Deleted 4 faces:") == 0);
    CHECK(!symmetricInX(doc.mesh));
    // An empty symmetry (no axes, no radial) is no symmetry.
    CHECK(doc.undo.undo(doc.mesh, doc.bvh));
    doc.polySelection.clear();
    selectFaces(doc, [](const glm::vec3& p) { return p.x > 0.2f && p.y > 0.9f; });
    r = runPolyOp(doc, "delete", symArgs(""));
    CHECK(r.ok && r.message.find("Deleted 4 faces:") == 0);
}

TEST(poly_symmetry_delete_under_radial_and_xz) {
    Document doc;
    doc.setMesh(makeCube(4));
    selectFaces(doc, [](const glm::vec3& p) { return p.x > 0.2f && p.z > 0.2f && p.y > 0.9f; }); // one corner cell
    CommandResult r = runPolyOp(doc, "delete", symArgs("xz"));
    CHECK(r.ok && r.message.find("Deleted 4 faces (mirrored)") == 0);
    CHECK(doc.mesh.triangleCount() == makeCube(4).triangleCount() - 8);
    doc.setMesh(makeCube(4));
    selectFaces(doc, [](const glm::vec3& p) { return p.x > 0.2f && p.z > 0.2f && p.y > 0.9f; });
    Args around;
    around["radial"] = 4.0;
    around["radial_axis"] = std::string("y");
    r = runPolyOp(doc, "delete", around);
    CHECK(r.ok && r.message.find("Deleted 4 faces (mirrored)") == 0);
}

TEST(poly_symmetry_flip_follows_and_an_asymmetric_mesh_says_so) {
    Document doc;
    doc.setMesh(makeCube(4));
    const Mesh before = doc.mesh;
    selectFaces(doc, [](const glm::vec3& p) { return p.x > 0.2f && p.y > 0.9f; });
    CommandResult r = runPolyOp(doc, "flip", symArgs("x"));
    CHECK(r.ok && r.message.find("Flipped 8 faces (mirrored)") == 0);
    size_t turned = 0;
    for (uint32_t t = 0; t < before.triangleCount(); ++t) turned += doc.mesh.triangles[t] != before.triangles[t];
    CHECK(turned == 16);
    CHECK(doc.undo.undo(doc.mesh, doc.bvh) && doc.mesh.triangles == before.triangles);

    // A nudged vertex: its side's face has no partner; the rest still mirror, and the status says so.
    Mesh bent = makeCube(4);
    for (glm::vec3& p : bent.positions)
        if (p.x < -0.9f && p.y > 0.9f && p.z > 0.9f) p.x -= 0.05f;
    doc.setMesh(bent);
    selectFaces(doc, [](const glm::vec3& p) { return p.x > 0.2f && p.y > 0.9f; });
    r = runPolyOp(doc, "delete", symArgs("x"));
    std::printf("  %s\n", r.message.c_str());
    CHECK(r.ok && r.message.find("1 mirror partner not found: Deleted 7 faces") == 0);
}

namespace {

size_t polygonCount(const Mesh& m) { return m.triangleCount() - m.quadCount(); }

// The faces of the Part's selection, as polygons.
size_t selectedPolygons(Document& doc) {
    size_t n = 0;
    const Mesh& m = doc.mesh;
    for (uint32_t t : doc.polySelection.triangles(m)) {
        const uint32_t u = m.quadPartnerAt(t);
        n += u == Mesh::kNoQuad || t < u;
    }
    return n;
}

} // namespace

TEST(poly_symmetry_extrude_mirrors_regions_and_the_result_is_symmetric) {
    const auto side = [](const glm::vec3& p) { return p.x > 0.2f && p.y > 0.9f; }; // 4 cells of the top, +X
    Document one;
    one.setMesh(makeCube(4));
    selectFaces(one, side);
    CHECK(runPolyOp(one, "extrude", {}).ok);
    const size_t added = polygonCount(one.mesh) - polygonCount(makeCube(4));
    const size_t cap = selectedPolygons(one);
    CHECK(added > 0 && cap == 4);
    CHECK(!symmetricInX(one.mesh));

    Document doc;
    doc.setMesh(makeCube(4));
    const Mesh before = doc.mesh;
    selectFaces(doc, side);
    const size_t steps = doc.undo.undoCount();
    const CommandResult r = runPolyOp(doc, "extrude", symArgs("x"));
    std::printf("  %s\n", r.message.c_str());
    CHECK(r.ok && r.message.find("(mirrored)") != std::string::npos);
    CHECK(polygonCount(doc.mesh) == polygonCount(before) + 2 * added);
    CHECK(symmetricInX(doc.mesh));
    CHECK(selectedPolygons(doc) == 2 * cap); // both caps selected afterwards
    CHECK(doc.undo.undoCount() == steps + 1);
    CHECK(doc.undo.undo(doc.mesh, doc.bvh));
    CHECK(doc.mesh.triangles == before.triangles && doc.mesh.positions == before.positions);

    // Each way of extruding stays symmetric.
    struct Variant {
        const char* name;
        bool individual;
        double distance, inset;
        bool flat;
    };
    for (const Variant& v : {Variant{"inward", false, -0.1, 0.0, false}, Variant{"inset", false, 0.1, 0.1, false},
                             Variant{"individual", true, 0.1, 0.0, false}, Variant{"individual+inset", true, -0.1, 0.1, false},
                             Variant{"keep shape", false, 0.1, 0.0, true}}) {
        doc.polySelection.clear();
        selectFaces(doc, side);
        Args a = symArgs("x");
        a["individual"] = v.individual;
        a["distance"] = v.distance;
        a["inset"] = v.inset;
        a["flat"] = v.flat;
        CHECK(runPolyOp(doc, "extrude", a).ok);
        const bool sym = symmetricInX(doc.mesh);
        if (!sym) std::printf("  NOT symmetric: %s\n", v.name);
        CHECK(sym);
        CHECK(doc.undo.undo(doc.mesh, doc.bvh));
    }

    // A patch that touches the plane: its mirror image joins it into ONE region across the middle.
    doc.polySelection.clear();
    selectFaces(doc, [](const glm::vec3& p) { return p.x > -0.1f && p.x < 0.6f && p.y > 0.9f && p.z > 0.4f; });
    CHECK(runPolyOp(doc, "extrude", symArgs("x")).ok);
    CHECK(symmetricInX(doc.mesh));
    CHECK(doc.undo.undo(doc.mesh, doc.bvh));

    // X and Y: four copies of the patch (the bottom face gets its own), one undo step.
    doc.polySelection.clear();
    selectFaces(doc, side);
    CHECK(runPolyOp(doc, "extrude", symArgs("xy")).ok);
    CHECK(polygonCount(doc.mesh) == polygonCount(before) + 4 * added);
    CHECK(symmetricInX(doc.mesh));
    CHECK(doc.undo.undoCount() == steps + 1);
}

TEST(poly_symmetry_extrude_under_radial_and_the_live_preview) {
    Document doc;
    doc.setMesh(makeCube(4));
    selectFaces(doc, [](const glm::vec3& p) { return p.x > 0.2f && p.z > 0.2f && p.y > 0.9f; }); // one cell
    Args around;
    around["radial"] = 4.0;
    around["radial_axis"] = std::string("y");
    PolyOpOutput out;
    std::string error;
    CHECK(previewPolyOp(doc, "extrude", around, out, error)); // the preview mirrors as the op will
    CHECK(polygonCount(out.mesh) == polygonCount(doc.mesh) + 4 * 4); // 4 cells, 4 walls each
    CHECK(doc.mesh.triangleCount() == makeCube(4).triangleCount()); // (the Part is untouched)
    CHECK(runPolyOp(doc, "extrude", around).ok);
    CHECK(polygonCount(doc.mesh) == polygonCount(out.mesh));
    CHECK(selfImage(doc.mesh, glm::vec3(-1.0f, 1.0f, -1.0f))); // a half turn about Y
}

// Edges of the Part whose two ends satisfy `pick` selected (Polygon mode, Edges).
template <class F>
size_t selectEdgesWhere(Document& doc, F pick) {
    PolySelection& sel = doc.polySelection;
    const EdgeTopology& topo = sel.sync(doc.mesh);
    sel.setElement(doc.mesh, PolyElement::Edges);
    polySelectAll(sel, doc.mesh, false);
    size_t n = 0;
    for (uint32_t e = 0; e < topo.edgeCount(); ++e)
        if (pick(doc.mesh.positions[topo.ends[e].x]) && pick(doc.mesh.positions[topo.ends[e].y])) sel.setEdge(e, true), ++n;
    return n;
}

TEST(poly_symmetry_inset_mirrors_and_is_one_undo_step) {
    const auto side = [](const glm::vec3& p) { return p.x > 0.2f && p.y > 0.9f; };
    Document one;
    one.setMesh(makeCube(4));
    selectFaces(one, side);
    CHECK(runPolyOp(one, "inset", {}).ok);
    const size_t added = polygonCount(one.mesh) - polygonCount(makeCube(4));
    CHECK(added > 0);

    Document doc;
    doc.setMesh(makeCube(4));
    const Mesh before = doc.mesh;
    const size_t steps = doc.undo.undoCount();
    for (bool each : {false, true})
        for (double depth : {0.0, -0.1}) {
            doc.polySelection.clear();
            selectFaces(doc, side);
            Args a = symArgs("x");
            a["individual"] = each;
            a["depth"] = depth;
            const CommandResult r = runPolyOp(doc, "inset", a);
            CHECK(r.ok && r.message.find("(mirrored)") != std::string::npos);
            const bool sym = symmetricInX(doc.mesh);
            if (!sym) std::printf("  NOT symmetric: inset each=%d depth=%g\n", int(each), depth);
            CHECK(sym);
            CHECK(doc.undo.undoCount() == steps + 1);
            CHECK(doc.undo.undo(doc.mesh, doc.bvh));
            CHECK(doc.mesh.triangles == before.triangles && doc.mesh.positions == before.positions);
        }
    doc.polySelection.clear();
    selectFaces(doc, side);
    CHECK(runPolyOp(doc, "inset", symArgs("x")).ok);
    CHECK(polygonCount(doc.mesh) == polygonCount(before) + 2 * added);
}

TEST(poly_symmetry_bevel_mirrors_its_edges) {
    const auto rim = [](const glm::vec3& p) { return p.x > 0.9f && p.y > 0.9f; }; // the cube's +X +Y edge
    Document one;
    one.setMesh(makeCube(4));
    CHECK(selectEdgesWhere(one, rim) == 4);
    CHECK(runPolyOp(one, "bevel", {}).ok);
    const size_t added = polygonCount(one.mesh) - polygonCount(makeCube(4));
    CHECK(added > 0 && !symmetricPointsInX(one.mesh));

    Document doc;
    doc.setMesh(makeCube(4));
    const Mesh before = doc.mesh;
    const size_t steps = doc.undo.undoCount();
    CHECK(selectEdgesWhere(doc, rim) == 4);
    Args a = symArgs("x");
    a["segments"] = 3.0;
    const CommandResult r = runPolyOp(doc, "bevel", a);
    std::printf("  %s\n", r.message.c_str());
    CHECK(r.ok && r.message.find("(mirrored)") != std::string::npos);
    CHECK(symmetricPointsInX(doc.mesh));
    CHECK(isWatertight(doc.mesh));
    CHECK(doc.undo.undoCount() == steps + 1);
    CHECK(doc.undo.undo(doc.mesh, doc.bvh));
    CHECK(doc.mesh.triangles == before.triangles && doc.mesh.positions == before.positions);
    // Both bevels at the default settings carry the same count of new faces as two single ones.
    selectEdgesWhere(doc, rim);
    CHECK(runPolyOp(doc, "bevel", symArgs("x")).ok);
    CHECK(polygonCount(doc.mesh) == polygonCount(before) + 2 * added);
    // X and Y: the four top and bottom rims.
    CHECK(doc.undo.undo(doc.mesh, doc.bvh));
    doc.polySelection.clear();
    selectEdgesWhere(doc, rim);
    CHECK(runPolyOp(doc, "bevel", symArgs("xy")).ok);
    CHECK(polygonCount(doc.mesh) == polygonCount(before) + 4 * added);
}

namespace {

CommandResult runTransform(Document& doc, const std::string& name, const Args& a) {
    CommandRegistry reg;
    return reg.execute(doc, name, a);
}

Args moveArgs(const char* translate, const char* rotate, const char* pivot, const char* axes) {
    Args a;
    a["selection"] = true;
    if (translate) a["translate"] = std::string(translate);
    if (rotate) a["rotate"] = std::string(rotate);
    if (pivot) a["pivot"] = std::string(pivot);
    if (axes) a["symmetry"] = std::string(axes);
    return a;
}

} // namespace

TEST(poly_symmetry_gizmo_moves_of_the_selection_follow_x) {
    const auto side = [](const glm::vec3& p) { return p.x > 0.2f && p.y > 0.9f; };
    Document one;
    one.setMesh(makeCube(4));
    selectFaces(one, side);
    CHECK(runTransform(one, "transform", moveArgs("0.1,0.2,0.05", nullptr, "0.75,1,0", nullptr)).ok);
    CHECK(!symmetricPointsInX(one.mesh)); // one side alone moved

    // Move, turn and scale: the other side makes the mirrored move; one undo step; undo gives the mesh back.
    struct Case {
        const char* name;
        Args args;
    };
    const Case cases[] = {{"move", moveArgs("0.1,0.2,0.05", nullptr, "0.75,1,0", "x")},
                          {"turn", moveArgs(nullptr, "0,25,10", "0.75,1,0", "x")},
                          {"turn about the middle", moveArgs(nullptr, "15,0,0", "0,1,0", "x")}};
    for (const Case& c : cases) {
        Document doc;
        doc.setMesh(makeCube(4));
        const Mesh before = doc.mesh;
        selectFaces(doc, side);
        const size_t steps = doc.undo.undoCount();
        const CommandResult r = runTransform(doc, "transform", c.args);
        std::printf("  %s: %s\n", c.name, r.message.c_str());
        CHECK(r.ok);
        const bool sym = symmetricPointsInX(doc.mesh);
        if (!sym) std::printf("  NOT symmetric: %s\n", c.name);
        CHECK(sym);
        CHECK(doc.undo.undoCount() == steps + 1);
        size_t moved = 0;
        for (uint32_t v = 0; v < before.vertexCount(); ++v) moved += doc.mesh.positions[v] != before.positions[v];
        CHECK(moved > 0);
        CHECK(doc.undo.undo(doc.mesh, doc.bvh) && doc.mesh.positions == before.positions);
    }
    // A selection touching the plane, moved across it: the middle stays on the plane (no tear).
    Document doc;
    doc.setMesh(makeCube(4));
    selectFaces(doc, [](const glm::vec3& p) { return p.x > -0.1f && p.x < 0.6f && p.y > 0.9f; });
    const Mesh before = doc.mesh;
    CHECK(runTransform(doc, "transform", moveArgs("0.2,0.1,0", nullptr, "0.25,1,0", "x")).ok);
    CHECK(symmetricPointsInX(doc.mesh));
    for (uint32_t v = 0; v < before.vertexCount(); ++v)
        if (before.positions[v].x == 0.0f) CHECK(doc.mesh.positions[v].x == 0.0f);
    // Not symmetric where it was asked to be: the message says how many points found no partner.
    Mesh bent = makeCube(4);
    for (glm::vec3& p : bent.positions)
        if (p.x < -0.9f && p.y > 0.9f && p.z > 0.9f) p.x -= 0.05f;
    doc.setMesh(bent);
    selectFaces(doc, side);
    const CommandResult r = runTransform(doc, "transform", moveArgs("0,0.1,0", nullptr, "0.75,1,0", "x"));
    CHECK(r.ok && r.message.find("mirror partner") != std::string::npos && r.message.find(" not found: Moved") != std::string::npos);
}

// A cube's grid pushed out onto the unit sphere: curved quads, and the diagonals run the same way on every side, so
// a quad and its mirror image are cut along different diagonals.
Mesh curvedCage(int n) {
    Mesh m = makeCube(n);
    for (glm::vec3& p : m.positions) p = glm::normalize(p);
    m.recomputeAllNormals();
    return m;
}

TEST(poly_symmetry_ops_on_a_curved_cage_stay_symmetric) {
    struct Case {
        const char* op;
        Args args;
        bool edges;
    };
    Args ind;
    ind["individual"] = true;
    Args inward;
    inward["distance"] = -0.1;
    Args withInset;
    withInset["inset"] = 0.1;
    Args deep;
    deep["depth"] = 0.1;
    Args seg;
    seg["segments"] = 3.0;
    const Case cases[] = {{"delete", {}, false},  {"flip", {}, false},      {"extrude", {}, false}, {"extrude", ind, false},
                          {"extrude", inward, false}, {"extrude", withInset, false}, {"inset", {}, false}, {"inset", deep, false},
                          {"inset", ind, false},  {"bevel", {}, true},    {"bevel", seg, true}};
    for (const Case& c : cases) {
        Document doc;
        doc.setMesh(curvedCage(4));
        if (c.edges) CHECK(selectEdgesWhere(doc, [](const glm::vec3& p) { return p.x > 0.3f && p.y > 0.3f; }) > 0);
        else CHECK(selectFaces(doc, [](const glm::vec3& p) { return p.x > 0.5f; }) > 0);
        Args a = c.args;
        a["symmetry"] = std::string("x");
        const CommandResult r = runPolyOp(doc, c.op, a);
        const float gap = pointGapX(doc.mesh);
        std::printf("  %s%s: gap %g  %s\n", c.op, c.args.empty() ? "" : " (variant)", gap, r.ok ? "" : r.message.c_str());
        CHECK(r.ok);
        CHECK(gap < 1e-4f);
    }
}

TEST(poly_symmetry_an_op_that_does_not_mirror_runs_on_the_selection_and_says_so) {
    Document doc;
    doc.setMesh(makeCube(4));
    // The line of edges at x = 0.5 across the top: Dissolve (not mirrored yet) merges the strip on that side only.
    CHECK(selectEdgesWhere(doc, [](const glm::vec3& p) { return p.y > 0.9f && std::abs(p.x - 0.5f) < 1e-4f; }) == 4);
    const Mesh before = doc.mesh;
    const CommandResult r = runPolyOp(doc, "dissolve", symArgs("x"));
    std::printf("  %s\n", r.message.c_str());
    CHECK(r.ok && r.message.find("Not mirrored (selection only): ") == 0);
    CHECK(doc.mesh.triangleCount() < before.triangleCount() && !symmetricInX(doc.mesh)); // one side only
    CHECK(doc.undo.undo(doc.mesh, doc.bvh) && doc.mesh.triangles == before.triangles);
}

// Symmetry on: Merge welds the selection on its side and its mirror image on the other, Collapse shrinks both.
TEST(poly_symmetry_merge_and_collapse_mirror) {
    for (const char* op : {"merge", "collapse"}) {
        Document doc;
        doc.setMesh(makeCube(4));
        // One edge on the top, on the +x side.
        CHECK(selectEdgesWhere(doc, [](const glm::vec3& p) {
                  return p.y > 0.9f && std::abs(p.x - 0.5f) < 1e-4f && p.z > -0.1f && p.z < 0.6f;
              }) == 1);
        const Mesh before = doc.mesh;
        const size_t steps = doc.undo.undoCount();
        const CommandResult r = runPolyOp(doc, op, symArgs("x"));
        std::printf("  %s: %s\n", op, r.message.c_str());
        CHECK(r.ok && r.message.find("(mirrored)") != std::string::npos);
        CHECK(symmetricPointsInX(doc.mesh));
        CHECK(doc.mesh.vertexCount() == before.vertexCount() - 2); // a point fewer on each side, none at the middle
        CHECK(doc.polySelection.pointCount == 2);
        CHECK(doc.undo.undoCount() == steps + 1);
        CHECK(doc.undo.undo(doc.mesh, doc.bvh) && doc.mesh.positions == before.positions);
    }
    // A selection across the middle is one set: it merges on the plane.
    Document doc;
    doc.setMesh(makeCube(4));
    CHECK(selectEdgesWhere(doc, [](const glm::vec3& p) {
              return p.y > 0.9f && std::abs(p.x) < 0.6f && std::abs(p.z - 0.5f) < 1e-4f;
          }) == 2);
    const size_t points = doc.mesh.vertexCount();
    const CommandResult r = runPolyOp(doc, "merge", symArgs("x"));
    CHECK(r.ok);
    CHECK(doc.mesh.vertexCount() == points - 2);
    CHECK(doc.polySelection.pointCount == 1);
    CHECK(symmetricPointsInX(doc.mesh));
}

// A point moved toward the other side stops on the symmetry plane; its partner does the same from there.
TEST(poly_symmetry_gizmo_points_stop_at_the_middle) {
    const auto side = [](const glm::vec3& p) { return p.x > 0.2f && p.y > 0.9f; };
    Document doc;
    doc.setMesh(makeCube(4));
    selectFaces(doc, side);
    const Mesh before = doc.mesh;
    CHECK(runTransform(doc, "transform", moveArgs("-0.8,0.1,0", nullptr, "0.75,1,0", "x")).ok);
    CHECK(symmetricPointsInX(doc.mesh));
    size_t stopped = 0;
    for (uint32_t v = 0; v < before.vertexCount(); ++v) {
        const float x0 = before.positions[v].x, x1 = doc.mesh.positions[v].x;
        CHECK(x0 > 0.0f ? x1 >= 0.0f : x0 < 0.0f ? x1 <= 0.0f : x1 == 0.0f); // nobody crossed
        stopped += x0 != 0.0f && x1 == 0.0f;
    }
    CHECK(stopped > 0);
    // Without symmetry the selection goes where it is sent.
    Document free;
    free.setMesh(makeCube(4));
    selectFaces(free, side);
    CHECK(runTransform(free, "transform", moveArgs("-0.8,0,0", nullptr, "0.75,1,0", nullptr)).ok);
    bool crossed = false;
    for (uint32_t v = 0; v < before.vertexCount(); ++v) crossed |= before.positions[v].x > 0.0f && free.mesh.positions[v].x < 0.0f;
    CHECK(crossed);
}

// The gizmo's flatten and inflate (applyDisplace) stop there too.
TEST(poly_symmetry_gizmo_inflate_stops_at_the_middle) {
    Mesh m = makeCube(4);
    const Mesh before = m;
    TransformSession s;
    CHECK(s.begin(m, std::vector<float>(m.vertexCount(), 1.0f), Symmetry{true, false, false}, symmetryPivot(m), -1));
    s.stopAtPlanes();
    s.applyDisplace(m, [](const glm::vec3& p, const glm::vec3& n) { return p - n * 1.5f; });
    size_t stopped = 0;
    for (uint32_t v = 0; v < before.vertexCount(); ++v) {
        const float x0 = before.positions[v].x, x1 = m.positions[v].x;
        CHECK(x0 > 0.0f ? x1 >= 0.0f : x0 < 0.0f ? x1 <= 0.0f : x1 == 0.0f);
        stopped += x0 != 0.0f && x1 == 0.0f;
    }
    CHECK(stopped > 0);
}

// Flatten (a clip plane, am . p > dm lands on it) is mirrored: both halves alike, the middle stays on the middle.
TEST(poly_symmetry_gizmo_flatten_is_mirrored) {
    // Two faces across the middle, then one side only (its mirror points follow, as the gizmo weighs them).
    const float spans[][2] = {{-0.6f, 0.6f}, {0.2f, 2.0f}};
    // Short of the middle, past it (they stop on it), and from the far end (Ctrl+Alt).
    const std::pair<glm::vec3, float> planes[] = {{{1, 0, 0}, 0.3f}, {{1, 0, 0}, -0.25f}, {{-1, 0, 0}, -0.75f}};
    const Symmetry sym{true, false, false};
    for (const auto& span : spans)
        for (const auto& [am, dm] : planes) {
            Document doc;
            doc.setMesh(makeCube(4));
            selectFaces(doc, [&](const glm::vec3& p) { return p.x > span[0] && p.x < span[1] && p.y > 0.9f; });
            const Mesh before = doc.mesh;
            std::vector<float> weights =
                mirrorPolyWeights(doc.mesh, doc.polySelection.weights(doc.mesh), PolyMirrorIndex(doc.mesh, sym), nullptr);
            TransformSession s;
            CHECK(s.begin(doc.mesh, std::move(weights), sym, glm::vec3(span[0] < 0.0f ? 0.0f : 0.5f, 1, 0), -1));
            s.stopAtPlanes();
            s.towards({1, 0, 0}); // the ball that is dragged
            s.applyDisplace(doc.mesh, [&](const glm::vec3& p, const glm::vec3&) {
                const float over = glm::dot(am, p) - dm;
                return over > 0.0f ? p - am * over : p;
            });
            CHECK(doc.mesh.positions != before.positions);
            CHECK(symmetricPointsInX(doc.mesh));
            for (uint32_t v = 0; v < before.vertexCount(); ++v) {
                const float x0 = before.positions[v].x, x1 = doc.mesh.positions[v].x;
                CHECK(x0 > 0.0f ? x1 >= 0.0f : x0 < 0.0f ? x1 <= 0.0f : x1 == 0.0f);
            }
        }
}

// Edge Extrude's live preview has lines to draw: the strip it would add.
TEST(poly_preview_draws_an_edge_extrude) {
    Document doc;
    doc.setMesh(makePlane(4));
    CHECK(selectEdgesWhere(doc, [](const glm::vec3& p) { return p.x > 0.99f; }) == 4);
    const Mesh before = doc.mesh;
    PolyOpOutput out;
    std::string error;
    Args args;
    args["distance"] = 0.2;
    CHECK(previewPolyOp(doc, "extrude", args, out, error));
    const auto lines = polyPreviewLines(doc.mesh, out);
    CHECK(!lines.empty());
    bool beyond = false;
    for (const auto& [a, b] : lines) beyond |= a.x > 1.01f || b.x > 1.01f;
    CHECK(beyond); // the lines reach where the new edge will be
    CHECK(doc.mesh.positions == before.positions && doc.mesh.triangles == before.triangles);
}

// The selection's own steps of undo: taken between the Part's steps in the order they were made.
TEST(poly_selection_history_steps_between_the_ops) {
    Document doc;
    doc.setMesh(makeCube(4));
    PolySelection& sel = doc.polySelection;
    sel.sync(doc.mesh);
    sel.setElement(doc.mesh, PolyElement::Faces);
    PolySelHistory history;
    auto pick = [&](uint32_t t) {
        PolySelSnapshot before = polySelectionSnapshot(doc);
        polySelectAll(doc.polySelection, doc.mesh, false);
        doc.polySelection.setFace(doc.mesh, t, true);
        history.record(doc, std::move(before));
    };
    const auto faces = [&] { return polySelectionSnapshot(doc).faces; };
    CHECK(!history.canUndo(doc) && !history.canRedo(doc));
    pick(0);
    CHECK(history.canUndo(doc));
    const auto first = faces();
    pick(2);
    const auto second = faces();
    CHECK(runPolyOp(doc, "flip", {}).ok);
    pick(4);
    const auto third = faces();

    CHECK(history.undo(doc) && faces() == second); // the newest step: the pick after the op
    CHECK(!history.undo(doc));                     // now the op is the newest
    CHECK(undoOnce(doc));
    CHECK(history.undo(doc) && faces() == first);
    CHECK(history.undo(doc) && faces().empty());
    CHECK(!history.undo(doc));

    CHECK(history.redo(doc) && faces() == first);
    CHECK(history.redo(doc) && faces() == second);
    CHECK(!history.redo(doc)); // the op comes first
    CHECK(redoOnce(doc));
    CHECK(history.redo(doc) && faces() == third);
    CHECK(!history.redo(doc));

    // A new pick drops what could be redone, and the same selection again is no step.
    CHECK(history.undo(doc));
    pick(6);
    CHECK(!history.redo(doc));
    pick(6);
    CHECK(history.undo(doc) && faces() == second);
}

// A selection step made on an edit that was then replaced must not hide the older ones.
TEST(poly_selection_history_forgets_a_replaced_edit) {
    Document doc;
    doc.setMesh(makeCube(4));
    doc.polySelection.sync(doc.mesh);
    doc.polySelection.setElement(doc.mesh, PolyElement::Faces);
    PolySelHistory history;
    auto pick = [&](uint32_t t) {
        PolySelSnapshot before = polySelectionSnapshot(doc);
        polySelectAll(doc.polySelection, doc.mesh, false);
        doc.polySelection.setFace(doc.mesh, t, true);
        history.record(doc, std::move(before));
    };
    doc.polySelection.setFace(doc.mesh, 4, true); // (Flip needs a selection; not the quad picked first)
    CHECK(runPolyOp(doc, "flip", {}).ok);
    const auto start = polySelectionSnapshot(doc).faces;
    pick(0);
    CHECK(runPolyOp(doc, "flip", {}).ok);
    pick(2);
    CHECK(undoOnce(doc)); // not through the selection's steps
    CHECK(runPolyOp(doc, "flip", {}).ok);
    CHECK(!history.canUndo(doc)); // that flip is the newest
    CHECK(undoOnce(doc));
    CHECK(history.undo(doc) && polySelectionSnapshot(doc).faces == start);
}
