// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Polygon mode's Dissolve op (core/PolyDissolve.h) through the registry: a selected edge loop merges the strip of faces it
// ran through and leaves quads (the surface area and the outline stay, no zero-area faces, manifold), two triangles become
// one quad on the same surface, a mirror-symmetric selection stays symmetric, the refusals (borders, seams, hidden faces,
// a face that would get a hole, a Faces selection), one undo step, redo, and a saved and loaded project.
#include "TestHarness.h"

#include "GeomInvariants.h"

#include "core/Commands.h"
#include "core/Document.h"
#include "core/EdgeSelect.h"
#include "core/PolyMode.h"
#include "core/PolyOps.h"
#include "core/Primitives.h"
#include "core/Project.h"
#include "core/SurfaceQuery.h"
#include "core/Uv.h"

#include <cmath>
#include <cstdio>

using namespace sf;

namespace {

// The edge between two vertices.
uint32_t edgeOf(const EdgeTopology& topo, uint32_t a, uint32_t b) {
    for (uint32_t e = 0; e < topo.edgeCount(); ++e)
        if ((topo.ends[e].x == a && topo.ends[e].y == b) || (topo.ends[e].x == b && topo.ends[e].y == a)) return e;
    return kNoEdge;
}

void selectEdges(Document& doc, const std::vector<uint32_t>& edges) {
    PolySelection& sel = doc.polySelection;
    sel.sync(doc.mesh);
    sel.setElement(doc.mesh, PolyElement::Edges);
    polySelectAll(sel, doc.mesh, false);
    for (uint32_t e : edges) sel.setEdge(e, true);
}

// A sphere made of quads: a cube's grid pushed out onto the unit sphere (curved both ways, 6 n^2 quads).
Mesh cubeSphere(int n) {
    Mesh m = makeCube(n);
    for (glm::vec3& p : m.positions) p = glm::normalize(p);
    m.recomputeAllNormals();
    return m;
}

// The vertical grid line x = column of a plane(n): its n edges.
std::vector<uint32_t> gridLine(const EdgeTopology& topo, int n, int column) {
    std::vector<uint32_t> edges;
    for (int j = 0; j < n; ++j) edges.push_back(edgeOf(topo, uint32_t(j * (n + 1) + column), uint32_t((j + 1) * (n + 1) + column)));
    return edges;
}

size_t trianglesOnly(const Mesh& m) { return m.triangleCount() - 2 * m.quadCount(); }

} // namespace

TEST(poly_dissolve_an_edge_loop_merges_the_strip_and_keeps_the_surface) {
    Document doc;
    doc.setMesh(makePlane(6)); // 36 quads
    const EdgeTopology& topo = doc.polySelection.sync(doc.mesh);
    selectEdges(doc, gridLine(topo, 6, 3));
    CHECK(doc.polySelection.count() == 6);
    const double area = geom::meshArea(doc.mesh);
    const size_t steps = doc.undo.undoCount();
    const CommandResult r = runPolyOp(doc, "dissolve", {});
    std::printf("  %s\n", r.message.c_str());
    CHECK(r.ok);
    // Each row's two quads became one (the points left with two edges went, the border ones too: they lie in a line).
    CHECK(doc.mesh.quadCount() == 30 && trianglesOnly(doc.mesh) == 0);
    CHECK(doc.mesh.vertexCount() == 49 - 7);
    CHECK(std::abs(geom::meshArea(doc.mesh) - area) < 1e-6 * area);
    CHECK(geom::zeroAreaTriangles(doc.mesh) == 0);
    const geom::EdgeDefects d = geom::edgeDefects(doc.mesh);
    CHECK(d.nonManifold == 0 && d.open == 4 * 6 - 2); // the border lost its two straight points (one edge each)
    CHECK(doc.undo.undoCount() == steps + 1);
    CHECK(doc.polySelection.element == PolyElement::Faces && doc.polySelection.count() == 6); // the merged faces
    // Undo: the plane again. Redo: the dissolve again.
    CHECK(doc.undo.undo(doc.mesh, doc.bvh));
    CHECK(doc.mesh.quadCount() == 36 && doc.mesh.vertexCount() == 49);
    CHECK(doc.undo.redo(doc.mesh, doc.bvh));
    CHECK(doc.mesh.quadCount() == 30);
    // Saved and loaded.
    std::string err;
    const std::string path = tempPath("poly_dissolve.sfproj");
    CHECK(saveProject(path, doc, err));
    Document loaded;
    CHECK(loadProject(path, loaded, err));
    std::remove(path.c_str());
    CHECK(loaded.mesh.quadCount() == 30 && loaded.mesh.vertexCount() == doc.mesh.vertexCount());
    CHECK(std::abs(geom::meshArea(loaded.mesh) - area) < 1e-6 * area);
}

TEST(poly_dissolve_the_leftover_points_stay_when_asked) {
    Document doc;
    doc.setMesh(makePlane(4));
    const EdgeTopology& topo = doc.polySelection.sync(doc.mesh);
    selectEdges(doc, gridLine(topo, 4, 2));
    // Without the cleanup every merged hexagon is cut back into the two quads it was made of: nothing changes, and it says so.
    CommandResult r = runPolyOp(doc, "dissolve", {{"cleanup", false}});
    CHECK(!r.ok && r.message.find("nothing would change") != std::string::npos);
    CHECK(doc.mesh.vertexCount() == 25 && doc.mesh.quadCount() == 16);
    // With it the line's points go: a quad per row, 12 quads (the two border rows lose their straight points too).
    r = runPolyOp(doc, "dissolve", {});
    CHECK(r.ok && r.message.find("triangle") == std::string::npos);
    CHECK(doc.mesh.quadCount() == 12 && trianglesOnly(doc.mesh) == 0 && doc.mesh.vertexCount() == 25 - 5);
    CHECK(std::abs(geom::meshArea(doc.mesh) - 4.0) < 1e-5); // plane(4) is 2 x 2
    CHECK(geom::zeroAreaTriangles(doc.mesh, 1e-3) == 0);
    CHECK(geom::edgeDefects(doc.mesh).nonManifold == 0);
}

TEST(poly_dissolve_on_a_curved_quad_mesh_stays_on_the_surface) {
    Document doc;
    doc.setMesh(cubeSphere(12)); // 864 quads on the unit sphere
    const Mesh before = doc.mesh;
    const EdgeTopology& topo = doc.polySelection.sync(doc.mesh);
    // The equator: an edge with both ends at y = 0, then the loop through it.
    uint32_t seed = kNoEdge;
    for (uint32_t e = 0; e < topo.edgeCount() && seed == kNoEdge; ++e)
        if (std::abs(before.positions[topo.ends[e].x].y) < 1e-6f && std::abs(before.positions[topo.ends[e].y].y) < 1e-6f) seed = e;
    CHECK(seed != kNoEdge);
    const std::vector<uint32_t> loop = edgeLoop(doc.mesh, topo, seed);
    CHECK(loop.size() == 48);
    selectEdges(doc, loop);
    const CommandResult r = runPolyOp(doc, "dissolve", {});
    std::printf("  %s\n", r.message.c_str());
    CHECK(r.ok);
    CHECK(doc.mesh.quadCount() == 864 - 48 && trianglesOnly(doc.mesh) == 0); // 48 pairs of quads merged into quads
    CHECK(doc.mesh.vertexCount() == before.vertexCount() - 48);              // the equator's points went
    // The silhouette and the area: a row of points is gone, the sphere is a little flatter there (its chord sag), nothing else.
    const double area0 = geom::meshArea(before), area1 = geom::meshArea(doc.mesh);
    std::printf("  area %.5f -> %.5f\n", area0, area1);
    CHECK(std::abs(area1 - area0) < 0.01 * area0);
    const SurfaceDeviation dev = measureDeviation(doc.mesh, before, true);
    std::printf("  deviation max %.5f mean %.6f\n", double(dev.max), double(dev.mean));
    CHECK(dev.max < 0.02f); // 2% of the radius: two rows of 7.5 degree quads become one row of 15, a chord sag of about 1.4%
    CHECK(geom::zeroAreaTriangles(doc.mesh) == 0);
    const geom::EdgeDefects d = geom::edgeDefects(doc.mesh);
    CHECK(d.nonManifold == 0 && d.open == 0); // still closed
    CHECK(geom::nonFinite(doc.mesh) == 0);
    // The loop was symmetric about the equator and about every axis: so is what is left.
    CHECK(geom::symmetryError(doc.mesh, geom::mirrorMapX(doc.mesh)) < 1e-4f);
}

TEST(poly_dissolve_two_triangles_make_one_quad_on_the_same_surface) {
    Document doc;
    doc.setMesh(makeIcosphere(2)); // triangles only, 320 of them
    const Mesh before = doc.mesh;
    const EdgeTopology& topo = doc.polySelection.sync(doc.mesh);
    // A mirror pair of edges (x > 0 and x < 0): the result must stay symmetric.
    const std::vector<uint32_t> mirror = geom::mirrorMapX(before);
    uint32_t e0 = kNoEdge, e1 = kNoEdge;
    for (uint32_t e = 0; e < topo.edgeCount() && e1 == kNoEdge; ++e) {
        const glm::uvec2 ends = topo.ends[e];
        if (topo.open(e) || before.positions[ends.x].x < 0.3f || before.positions[ends.y].x < 0.3f) continue;
        if (mirror[ends.x] == ~0u || mirror[ends.y] == ~0u) continue;
        const uint32_t m = edgeOf(topo, mirror[ends.x], mirror[ends.y]);
        if (m == kNoEdge) continue;
        e0 = e, e1 = m;
    }
    CHECK(e0 != kNoEdge && e1 != kNoEdge && e0 != e1);
    selectEdges(doc, {e0, e1});
    const CommandResult r = runPolyOp(doc, "dissolve", {});
    std::printf("  %s\n", r.message.c_str());
    CHECK(r.ok);
    CHECK(doc.mesh.quadCount() == 2 && doc.mesh.triangleCount() == 320 && doc.mesh.vertexCount() == before.vertexCount());
    // The same triangles, so the very same surface.
    CHECK(std::abs(geom::meshArea(doc.mesh) - geom::meshArea(before)) < 1e-9);
    CHECK(measureDeviation(doc.mesh, before, true).max < 1e-6f);
    CHECK(geom::edgeDefects(doc.mesh).nonManifold == 0 && geom::edgeDefects(doc.mesh).open == 0);
    CHECK(geom::symmetryError(doc.mesh, geom::mirrorMapX(doc.mesh)) < 1e-5f);
}

TEST(poly_dissolve_one_edge_between_regular_quads_changes_nothing_and_says_so) {
    Document doc;
    doc.setMesh(makePlane(4));
    const Mesh before = doc.mesh;
    const EdgeTopology& topo = doc.polySelection.sync(doc.mesh);
    // An inner edge: the vertical one between the two middle quads of the middle row. The six-sided face has no better cut
    // than the edge just dissolved, so the op refuses instead of reporting a dissolve that changed nothing.
    selectEdges(doc, {edgeOf(topo, 2 * 5 + 2, 3 * 5 + 2)});
    const CommandResult r = runPolyOp(doc, "dissolve", {{"cleanup", false}});
    std::printf("  %s\n", r.message.c_str());
    CHECK(!r.ok && r.message.find("nothing would change") != std::string::npos);
    CHECK(doc.mesh.triangles == before.triangles && doc.mesh.quadPartners == before.quadPartners);
}

TEST(poly_dissolve_carries_uvs_and_leaves_seams_alone) {
    Document doc;
    Mesh plane = makePlane(4);
    plane.uvs.resize(plane.triangleCount() * 3);
    for (size_t t = 0; t < plane.triangleCount(); ++t)
        for (int k = 0; k < 3; ++k) {
            const glm::vec3 p = plane.positions[plane.triangles[t][k]];
            plane.uvs[t * 3 + size_t(k)] = {p.x * 0.5f + 0.5f, p.z * 0.5f + 0.5f};
        }
    doc.setMesh(std::move(plane));
    const EdgeTopology& topo = doc.polySelection.sync(doc.mesh);
    selectEdges(doc, gridLine(topo, 4, 2));
    CHECK(runPolyOp(doc, "dissolve", {}).ok);
    CHECK(doc.mesh.hasUvs() && doc.mesh.uvs.size() == doc.mesh.triangleCount() * 3);
    for (size_t t = 0; t < doc.mesh.triangleCount(); ++t)
        for (int k = 0; k < 3; ++k) {
            const glm::vec3 p = doc.mesh.positions[doc.mesh.triangles[t][k]];
            CHECK(std::abs(doc.mesh.uvs[t * 3 + size_t(k)].x - (p.x * 0.5f + 0.5f)) < 1e-5f);
            CHECK(std::abs(doc.mesh.uvs[t * 3 + size_t(k)].y - (p.z * 0.5f + 0.5f)) < 1e-5f);
        }
    // A marked seam is not dissolved: it would stretch the texture.
    Mesh seamed = makePlane(4);
    seamed.uvs.assign(seamed.triangleCount() * 3, glm::vec2(0.0f));
    seamed.uvFlags.assign(seamed.triangleCount() * 3, 0);
    doc.setMesh(std::move(seamed));
    const EdgeTopology& topo2 = doc.polySelection.sync(doc.mesh);
    const std::vector<uint32_t> line = gridLine(topo2, 4, 2);
    for (uint32_t e : line) {
        doc.mesh.uvFlags[topo2.edgeCorner[e]] |= kUvSeam;
        doc.mesh.uvFlags[topo2.twin[topo2.edgeCorner[e]]] |= kUvSeam;
    }
    selectEdges(doc, line);
    const CommandResult r = runPolyOp(doc, "dissolve", {});
    CHECK(!r.ok && r.message.find("UV seam") != std::string::npos);
}

TEST(poly_dissolve_refuses_what_it_cannot_do_and_says_why) {
    Document doc;
    doc.setMesh(makePlane(3));
    const EdgeTopology& topo = doc.polySelection.sync(doc.mesh);
    // A border edge has no face on the other side.
    selectEdges(doc, {edgeOf(topo, 0, 1)});
    CommandResult r = runPolyOp(doc, "dissolve", {});
    CHECK(!r.ok && r.message.find("border") != std::string::npos);
    CHECK(doc.mesh.quadCount() == 9);
    // The eight edges between the ring of faces around the middle quad: merged they would have the middle quad as a hole.
    const uint32_t n = 4; // vertices per row
    auto v = [&](int i, int j) { return uint32_t(j * int(n) + i); };
    std::vector<uint32_t> ring = {edgeOf(topo, v(1, 0), v(1, 1)), edgeOf(topo, v(2, 0), v(2, 1)),  // bottom row: between its quads
                                  edgeOf(topo, v(1, 2), v(1, 3)), edgeOf(topo, v(2, 2), v(2, 3)),  // top row
                                  edgeOf(topo, v(0, 1), v(1, 1)), edgeOf(topo, v(0, 2), v(1, 2)),  // left column
                                  edgeOf(topo, v(2, 1), v(3, 1)), edgeOf(topo, v(2, 2), v(3, 2))}; // right column
    selectEdges(doc, ring);
    r = runPolyOp(doc, "dissolve", {});
    std::printf("  %s\n", r.message.c_str());
    CHECK(!r.ok && r.message.find("hole") != std::string::npos);
    CHECK(doc.mesh.quadCount() == 9 && doc.mesh.vertexCount() == 16);
    // A hidden face on one side: left alone.
    selectEdges(doc, {edgeOf(topo, v(1, 1), v(1, 2))});
    doc.mesh.hidden.assign(doc.mesh.triangleCount(), 0);
    const uint32_t middle = 4 * 2; // the quad at (1, 1): quad index 4 of the row-major grid, 2 triangles each
    doc.mesh.hidden[middle] = doc.mesh.hidden[middle + 1] = 1;
    r = runPolyOp(doc, "dissolve", {});
    CHECK(!r.ok && r.message.find("hidden") != std::string::npos);
    // Faces selected instead of edges: it says what it needs.
    doc.mesh.hidden.clear();
    doc.polySelection.sync(doc.mesh);
    doc.polySelection.setElement(doc.mesh, PolyElement::Faces);
    polySelectAll(doc.polySelection, doc.mesh, true);
    r = runPolyOp(doc, "dissolve", {});
    CHECK(!r.ok && r.message.find("Edges") != std::string::npos);
}
