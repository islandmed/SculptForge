// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Polygon mode's Merge and Collapse ops (core/PolyMerge.h) through the registry: an edge or a face collapses to its centre
// (the faces around it keep the surface closed and manifold, a quad becomes a triangle), separate groups collapse on their
// own, Merge joins them all into one point, the mask and paint average, a mirror-symmetric selection stays symmetric, the
// refusals (a pinch, a lone point), one undo step, redo, and a saved and loaded project.
#include "TestHarness.h"

#include "GeomInvariants.h"

#include "core/Commands.h"
#include "core/Document.h"
#include "core/EdgeSelect.h"
#include "core/PolyMode.h"
#include "core/PolyOps.h"
#include "core/Primitives.h"
#include "core/Project.h"

#include <cmath>
#include <cstdio>

using namespace sf;

namespace {

Mesh cubeSphere(int n) {
    Mesh m = makeCube(n);
    for (glm::vec3& p : m.positions) p = glm::normalize(p);
    m.recomputeAllNormals();
    return m;
}

uint32_t edgeOf(const EdgeTopology& topo, uint32_t a, uint32_t b) {
    for (uint32_t e = 0; e < topo.edgeCount(); ++e)
        if ((topo.ends[e].x == a && topo.ends[e].y == b) || (topo.ends[e].x == b && topo.ends[e].y == a)) return e;
    return kNoEdge;
}

void selectPoints(Document& doc, const std::vector<uint32_t>& points) {
    PolySelection& sel = doc.polySelection;
    sel.sync(doc.mesh);
    sel.setElement(doc.mesh, PolyElement::Points);
    polySelectAll(sel, doc.mesh, false);
    for (uint32_t v : points) sel.setPoint(v, true);
}

void selectEdges(Document& doc, const std::vector<uint32_t>& edges) {
    PolySelection& sel = doc.polySelection;
    sel.sync(doc.mesh);
    sel.setElement(doc.mesh, PolyElement::Edges);
    polySelectAll(sel, doc.mesh, false);
    for (uint32_t e : edges) sel.setEdge(e, true);
}

size_t trianglesOnly(const Mesh& m) { return m.triangleCount() - 2 * m.quadCount(); }

// An edge of the mesh whose ends are both above x = `minX`, away from `not` (a vertex it must not touch).
uint32_t someEdgeAt(const EdgeTopology& topo, const Mesh& m, float minX, uint32_t skip = ~0u) {
    for (uint32_t e = 0; e < topo.edgeCount(); ++e) {
        const glm::uvec2 ends = topo.ends[e];
        if (e == skip || topo.open(e) || m.positions[ends.x].x < minX || m.positions[ends.y].x < minX) continue;
        return e;
    }
    return kNoEdge;
}

} // namespace

TEST(poly_collapse_an_edge_makes_a_point_and_two_triangles) {
    Document doc;
    doc.setMesh(cubeSphere(8)); // 384 quads, closed
    const Mesh before = doc.mesh;
    const EdgeTopology& topo = doc.polySelection.sync(doc.mesh);
    const uint32_t e = someEdgeAt(topo, before, 0.3f);
    CHECK(e != kNoEdge);
    const glm::uvec2 ends = topo.ends[e];
    const glm::vec3 centre = (before.positions[ends.x] + before.positions[ends.y]) * 0.5f;
    selectEdges(doc, {e});
    const size_t steps = doc.undo.undoCount();
    const CommandResult r = runPolyOp(doc, "collapse", {});
    std::printf("  %s\n", r.message.c_str());
    CHECK(r.ok);
    CHECK(doc.mesh.vertexCount() == before.vertexCount() - 1);
    // The two quads beside the edge had both its ends: they are triangles now.
    CHECK(doc.mesh.quadCount() == before.quadCount() - 2 && trianglesOnly(doc.mesh) == 2);
    const geom::EdgeDefects d = geom::edgeDefects(doc.mesh);
    CHECK(d.nonManifold == 0 && d.open == 0);
    CHECK(geom::zeroAreaTriangles(doc.mesh) == 0);
    CHECK(geom::nonFinite(doc.mesh) == 0);
    // The point sits at the edge's centre and is what is selected.
    CHECK(doc.polySelection.element == PolyElement::Points && doc.polySelection.count() == 1);
    const uint32_t v = doc.polySelection.vertices(doc.mesh)[0];
    CHECK(glm::distance(doc.mesh.positions[v], centre) < 1e-6f);
    // The surface barely changes (one edge of 384 quads).
    CHECK(std::abs(geom::meshArea(doc.mesh) - geom::meshArea(before)) < 0.005 * geom::meshArea(before));
    CHECK(doc.undo.undoCount() == steps + 1);
    CHECK(doc.undo.undo(doc.mesh, doc.bvh));
    CHECK(doc.mesh.vertexCount() == before.vertexCount() && doc.mesh.quadCount() == before.quadCount());
    CHECK(doc.undo.redo(doc.mesh, doc.bvh));
    CHECK(doc.mesh.vertexCount() == before.vertexCount() - 1);
    std::string err;
    const std::string path = tempPath("poly_collapse.sfproj");
    CHECK(saveProject(path, doc, err));
    Document loaded;
    CHECK(loadProject(path, loaded, err));
    std::remove(path.c_str());
    CHECK(loaded.mesh.vertexCount() == doc.mesh.vertexCount() && loaded.mesh.quadCount() == doc.mesh.quadCount());
}

TEST(poly_collapse_a_face_and_separate_groups) {
    Document doc;
    doc.setMesh(cubeSphere(8));
    const Mesh before = doc.mesh;
    const EdgeTopology& topo = doc.polySelection.sync(doc.mesh);
    // One face: its four points become one, the quad is gone and its four neighbours are triangles.
    doc.polySelection.setElement(doc.mesh, PolyElement::Faces);
    uint32_t t = 0;
    for (; t < before.triangleCount(); ++t)
        if (edgePolygon(before, t) == t && before.positions[before.triangles[t].x].x > 0.3f) break;
    doc.polySelection.setFace(doc.mesh, t, true);
    CommandResult r = runPolyOp(doc, "collapse", {});
    std::printf("  %s\n", r.message.c_str());
    CHECK(r.ok);
    CHECK(doc.mesh.vertexCount() == before.vertexCount() - 3);
    CHECK(doc.mesh.quadCount() == before.quadCount() - 5 && trianglesOnly(doc.mesh) == 4);
    CHECK(geom::edgeDefects(doc.mesh).nonManifold == 0 && geom::edgeDefects(doc.mesh).open == 0);
    CHECK(geom::zeroAreaTriangles(doc.mesh) == 0);
    // Two edges far apart: two groups, each to its own centre (Merge would join the lot).
    doc.setMesh(Mesh(before));
    const EdgeTopology& topo2 = doc.polySelection.sync(doc.mesh);
    const uint32_t e0 = someEdgeAt(topo2, before, 0.3f);
    uint32_t e1 = kNoEdge;
    for (uint32_t e = 0; e < topo2.edgeCount() && e1 == kNoEdge; ++e)
        if (!topo2.open(e) && before.positions[topo2.ends[e].x].x < -0.3f && before.positions[topo2.ends[e].y].x < -0.3f) e1 = e;
    CHECK(e0 != kNoEdge && e1 != kNoEdge);
    selectEdges(doc, {e0, e1});
    r = runPolyOp(doc, "collapse", {});
    CHECK(r.ok && r.message.find("2 groups") != std::string::npos);
    CHECK(doc.mesh.vertexCount() == before.vertexCount() - 2);
    CHECK(geom::edgeDefects(doc.mesh).nonManifold == 0 && geom::edgeDefects(doc.mesh).open == 0);
    // A lone point has nothing to collapse into.
    doc.setMesh(Mesh(before));
    doc.polySelection.sync(doc.mesh);
    selectPoints(doc, {5});
    r = runPolyOp(doc, "collapse", {});
    CHECK(!r.ok && r.message.find("joined") != std::string::npos);
    (void)topo;
}

TEST(poly_merge_joins_points_and_averages_mask_and_paint) {
    Document doc;
    Mesh m = cubeSphere(6);
    m.ensureMask(0.0f);
    m.ensureColors(glm::vec3(0.0f));
    doc.setMesh(std::move(m));
    const EdgeTopology& topo = doc.polySelection.sync(doc.mesh);
    const uint32_t e = someEdgeAt(topo, doc.mesh, 0.3f);
    const glm::uvec2 ends = topo.ends[e];
    doc.mesh.mask[ends.x] = 1.0f;
    doc.mesh.colors[ends.y] = glm::vec3(1.0f, 0.0f, 0.0f);
    const size_t n = doc.mesh.vertexCount();
    selectPoints(doc, {ends.x, ends.y});
    const CommandResult r = runPolyOp(doc, "merge", {});
    std::printf("  %s\n", r.message.c_str());
    CHECK(r.ok && doc.mesh.vertexCount() == n - 1);
    const uint32_t v = doc.polySelection.vertices(doc.mesh)[0];
    CHECK(std::abs(doc.mesh.mask[v] - 0.5f) < 1e-6f);
    CHECK(glm::distance(doc.mesh.colors[v], glm::vec3(0.5f, 0.0f, 0.0f)) < 1e-6f);
    CHECK(doc.mesh.mask.size() == doc.mesh.vertexCount() && doc.mesh.colors.size() == doc.mesh.vertexCount());
    CHECK(geom::edgeDefects(doc.mesh).nonManifold == 0 && geom::edgeDefects(doc.mesh).open == 0);
}

TEST(poly_merge_refuses_a_pinch_and_a_lone_point) {
    Document doc;
    doc.setMesh(cubeSphere(8));
    const Mesh before = doc.mesh;
    // Two points on opposite sides of a closed model: joined, the model would pinch in two there.
    uint32_t far = 0;
    for (uint32_t v = 1; v < before.vertexCount(); ++v)
        if (glm::distance(before.positions[v], before.positions[0]) > glm::distance(before.positions[far], before.positions[0])) far = v;
    doc.polySelection.sync(doc.mesh);
    selectPoints(doc, {0, far});
    CommandResult r = runPolyOp(doc, "merge", {});
    std::printf("  %s\n", r.message.c_str());
    CHECK(!r.ok && r.message.find("pinch") != std::string::npos);
    CHECK(doc.mesh.vertexCount() == before.vertexCount() && doc.mesh.triangles == before.triangles);
    selectPoints(doc, {3});
    r = runPolyOp(doc, "merge", {});
    CHECK(!r.ok && r.message.find("two points") != std::string::npos);
}

TEST(poly_collapse_keeps_a_mirror_symmetric_selection_symmetric) {
    Document doc;
    doc.setMesh(cubeSphere(8));
    const Mesh before = doc.mesh;
    const EdgeTopology& topo = doc.polySelection.sync(doc.mesh);
    const std::vector<uint32_t> mirror = geom::mirrorMapX(before);
    const uint32_t e0 = someEdgeAt(topo, before, 0.3f);
    CHECK(e0 != kNoEdge);
    const uint32_t e1 = edgeOf(topo, mirror[topo.ends[e0].x], mirror[topo.ends[e0].y]);
    CHECK(e1 != kNoEdge && e1 != e0);
    selectEdges(doc, {e0, e1});
    CHECK(runPolyOp(doc, "collapse", {}).ok);
    CHECK(doc.mesh.vertexCount() == before.vertexCount() - 2);
    CHECK(geom::symmetryError(doc.mesh, geom::mirrorMapX(doc.mesh)) < 1e-5f);
    CHECK(geom::edgeDefects(doc.mesh).nonManifold == 0 && geom::edgeDefects(doc.mesh).open == 0);
}
