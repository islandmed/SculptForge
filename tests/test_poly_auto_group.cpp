// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Polygon mode's Auto Face group (poly_op auto_group=true; Tool > Polygon): every op that makes faces gives them one face
// group of their own. Off (the default) each op keeps its own setting. One undo step, a mirror-symmetric selection gets one
// group on both sides, and the groups survive a saved and loaded project.
#include "TestHarness.h"

#include "GeomInvariants.h"

#include "core/Commands.h"
#include "core/Document.h"
#include "core/FaceGroups.h"
#include "core/PolyMode.h"
#include "core/PolyOps.h"
#include "core/Primitives.h"
#include "core/Project.h"

#include <set>

using namespace sf;

namespace {

uint32_t sideFace(const Mesh& m, bool front) { // a quad of the +Z (or -Z) side of a cube
    for (uint32_t t = 0; t < m.triangleCount(); ++t) {
        const glm::uvec3& tri = m.triangles[t];
        if (edgePolygon(m, t) != t) continue;
        const float z = front ? 1.0f : -1.0f;
        if (m.positions[tri.x].z * z > 0.9f && m.positions[tri.y].z * z > 0.9f && m.positions[tri.z].z * z > 0.9f) return t;
    }
    return 0;
}

std::set<uint32_t> groupsOf(const Mesh& m) {
    std::set<uint32_t> g;
    for (uint32_t t = 0; t < m.triangleCount(); ++t) g.insert(m.facegroupAt(t));
    return g;
}

} // namespace

TEST(poly_auto_group_gives_the_inset_rim_and_the_bevel_a_group_of_their_own) {
    for (const bool on : {false, true}) {
        Document doc;
        doc.setMesh(makeCube(1)); // 6 sides, one face group each
        const size_t groups0 = groupsOf(doc.mesh).size();
        CHECK(groups0 == 6);
        doc.polySelection.sync(doc.mesh);
        doc.polySelection.setElement(doc.mesh, PolyElement::Faces);
        doc.polySelection.setFace(doc.mesh, sideFace(doc.mesh, true), true);
        Args args;
        if (on) args["auto_group"] = true;
        const size_t steps = doc.undo.undoCount();
        CHECK(runPolyOp(doc, "inset", args).ok);
        CHECK(doc.undo.undoCount() == steps + 1);
        // Off: the rim keeps the side's group (today). On: one new group for the whole rim, the cap keeps its own.
        CHECK(groupsOf(doc.mesh).size() == groups0 + (on ? 1 : 0));
        if (on) {
            size_t inNew = 0;
            const uint32_t fresh = *groupsOf(doc.mesh).rbegin();
            for (uint32_t t = 0; t < doc.mesh.triangleCount(); ++t) inNew += doc.mesh.facegroupAt(t) == fresh;
            CHECK(inNew == 8); // 4 rim quads
        }
        // A bevel with its own "New face group" box off: Auto Face group still gives its faces a group.
        Document d2;
        d2.setMesh(makeCube(1));
        d2.polySelection.sync(d2.mesh);
        d2.polySelection.setElement(d2.mesh, PolyElement::Edges);
        const EdgeTopology& topo = *d2.polySelection.topo;
        for (uint32_t e = 0; e < topo.edgeCount(); ++e)
            if (d2.mesh.positions[topo.ends[e].x].x == d2.mesh.positions[topo.ends[e].y].x &&
                d2.mesh.positions[topo.ends[e].x].z == d2.mesh.positions[topo.ends[e].y].z) {
                d2.polySelection.setEdge(e, true);
                break;
            }
        Args b = {{"new_group", false}};
        if (on) b["auto_group"] = true;
        CHECK(runPolyOp(d2, "bevel", b).ok);
        CHECK(groupsOf(d2.mesh).size() == 6 + (on ? 1 : 0));
    }
}

TEST(poly_auto_group_is_one_group_on_both_sides_and_survives_save_and_load) {
    Document doc;
    doc.setMesh(makeCube(2));
    doc.polySelection.sync(doc.mesh);
    doc.polySelection.setElement(doc.mesh, PolyElement::Faces);
    doc.polySelection.setFace(doc.mesh, sideFace(doc.mesh, true), true);
    doc.polySelection.setFace(doc.mesh, sideFace(doc.mesh, false), true); // the mirror image across z
    CHECK(runPolyOp(doc, "inset", {{"auto_group", true}}).ok);
    CHECK(groupsOf(doc.mesh).size() == 7); // one new group for both rims
    CHECK(geom::edgeDefects(doc.mesh).nonManifold == 0 && geom::edgeDefects(doc.mesh).open == 0);
    std::string err;
    const std::string path = tempPath("poly_auto_group.sfproj");
    CHECK(saveProject(path, doc, err));
    Document loaded;
    CHECK(loadProject(path, loaded, err));
    std::remove(path.c_str());
    CHECK(groupsOf(loaded.mesh) == groupsOf(doc.mesh));
    for (uint32_t t = 0; t < doc.mesh.triangleCount(); ++t) CHECK(loaded.mesh.facegroupAt(t) == doc.mesh.facegroupAt(t));
    CHECK(doc.undo.undo(doc.mesh, doc.bvh));
    CHECK(groupsOf(doc.mesh).size() == 6);
}
