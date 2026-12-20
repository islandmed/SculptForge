// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Mirror Copy (thread 1583632628957839361): a linked copy of a Part standing as its mirror image across a plane. It follows
// the Part live (a stroke on either changes both, a move of either moves the other mirrored, undo and redo keep them in
// step), it is drawn and exported as a proper outward-facing mirror image, Apply makes it real geometry, projects keep
// it, deleting the Part lets it go. Local symmetry about a Part's own centre works for every brush, not only Insert.
#include "TestHarness.h"

#include "core/Commands.h"
#include "core/Parts.h"
#include "core/Primitives.h"
#include "core/Project.h"
#include "render/Camera.h"

#include <glm/gtc/matrix_transform.hpp>

#include <cmath>
#include <cstdio>
#include <limits>

using namespace sf;

namespace {

bool near(const glm::vec3& a, const glm::vec3& b, float eps = 1e-4f) { return glm::length(a - b) < eps; }

// The volume a closed mesh's winding encloses: positive when the triangles face outward.
double signedVolume(const Mesh& m) {
    double v = 0.0;
    for (const glm::uvec3& t : m.triangles) {
        const glm::dvec3 a(m.positions[t.x]), b(m.positions[t.y]), c(m.positions[t.z]);
        v += glm::dot(a, glm::cross(b, c)) / 6.0;
    }
    return v;
}

// A sphere "Ear" with the centre off the origin: 2 units out on +X, a little up.
Document earScene(CommandRegistry& reg) {
    Document doc;
    CHECK(reg.execute(doc, "new_sphere", {{"subdivisions", 3.0}}).ok);
    CHECK(reg.execute(doc, "part_rename", {{"to", std::string("Ear")}}).ok);
    CHECK(reg.execute(doc, "transform", {{"translate", std::string("2,0.5,0")}}).ok); // (a sphere: the mesh moves)
    return doc;
}

} // namespace

TEST(mirror_copy_stands_across_the_plane_and_follows_moves) {
    CommandRegistry reg;
    Document doc = earScene(reg);
    // Linked first, so moving it later is a transform (a one-Part scene moves the vertices).
    const glm::vec3 earCentre = doc.partBounds(0).center();
    const CommandResult r = reg.execute(doc, "part_mirror_copy", {{"axis", std::string("x")}});
    CHECK(r.ok);
    CHECK(doc.partCount() == 2 && doc.activePart == 1);
    CHECK(doc.activePartInfo().name == "Ear mirror");
    CHECK(doc.linkCount(0) == 2 && doc.meshKey(0) == doc.meshKey(1)); // one mesh, one GPU mesh
    CHECK(doc.parts[1].reflected() && !doc.parts[0].reflected());
    CHECK(near(doc.partBounds(1).center(), glm::vec3(-earCentre.x, earCentre.y, earCentre.z), 1e-3f));
    CHECK(reg.execute(doc, "part_list").message.find("mirror of Ear") != std::string::npos);

    // The source moves (up and out): the copy moves mirrored, the same frame.
    doc.selectPart(0);
    CHECK(reg.execute(doc, "transform", {{"translate", std::string("1,2,3")}}).ok);
    CHECK(near(doc.partBounds(0).center(), earCentre + glm::vec3(1, 2, 3), 1e-3f));
    CHECK(near(doc.partBounds(1).center(), glm::vec3(-(earCentre.x + 1), earCentre.y + 2, earCentre.z + 3), 1e-3f));
    // The copy moves: the source follows, mirrored.
    doc.selectPart(1);
    CHECK(reg.execute(doc, "transform", {{"translate", std::string("-1,0,0")}}).ok);
    CHECK(near(doc.partBounds(1).center(), glm::vec3(-(earCentre.x + 2), earCentre.y + 2, earCentre.z + 3), 1e-3f));
    CHECK(near(doc.partBounds(0).center(), earCentre + glm::vec3(2, 2, 3), 1e-3f));
    // A turn of the source turns the copy the other way about its own centre.
    doc.selectPart(0);
    CHECK(reg.execute(doc, "transform", {{"rotate", std::string("0,0,90")}}).ok);
    const glm::mat3 a(doc.parts[0].transform), b(doc.parts[1].transform);
    CHECK(std::abs(glm::determinant(a) - 1.0f) < 1e-3f && std::abs(glm::determinant(b) + 1.0f) < 1e-3f);

    // Undo each step: both go back together (one history), redo brings them forward again.
    const glm::vec3 turnedCopy = doc.partBounds(1).center();
    CHECK(reg.execute(doc, "undo").ok);
    CHECK(near(doc.partBounds(0).center(), earCentre + glm::vec3(2, 2, 3), 1e-3f));
    CHECK(near(doc.partBounds(1).center(), glm::vec3(-(earCentre.x + 2), earCentre.y + 2, earCentre.z + 3), 1e-3f));
    CHECK(reg.execute(doc, "undo").ok);
    CHECK(near(doc.partBounds(1).center(), glm::vec3(-(earCentre.x + 1), earCentre.y + 2, earCentre.z + 3), 1e-3f));
    CHECK(near(doc.partBounds(0).center(), earCentre + glm::vec3(1, 2, 3), 1e-3f));
    CHECK(reg.execute(doc, "redo").ok && reg.execute(doc, "redo").ok);
    CHECK(near(doc.partBounds(1).center(), turnedCopy, 1e-3f));

    // Undo all the way: the copy goes, the source is where it began.
    for (int i = 0; i < 4; ++i) CHECK(reg.execute(doc, "undo").ok);
    CHECK(doc.partCount() == 1 && near(doc.partBounds(0).center(), earCentre, 1e-3f));
}

TEST(mirror_copy_changes_with_the_mesh_and_exports_outward) {
    CommandRegistry reg;
    Document doc = earScene(reg);
    CHECK(reg.execute(doc, "part_mirror_copy", {{"axis", std::string("x")}}).ok);
    // A stroke on either Part changes the one mesh both show.
    const std::vector<glm::vec3> before = doc.mesh.positions;
    CHECK(reg.execute(doc, "stroke", {{"points", std::string("-2,2,0 -1.5,2,0")}, {"view", std::string("0,-1,0")},
                                      {"brush", std::string("Clay")}, {"radius", 0.4}, {"strength", 1.0}}).ok);
    CHECK(doc.mesh.positions != before);
    CHECK(&doc.partMesh(0) == &doc.partMesh(1));
    // The geometry of the copy as exported: the mirror image, its winding turned (it stays outward), the same size.
    const Mesh placed = placedMesh(doc.partMesh(1), doc.parts[1].transform);
    const Mesh plain = placedMesh(doc.partMesh(0), doc.parts[0].transform);
    CHECK(signedVolume(placed) > 0.0 && signedVolume(plain) > 0.0);
    CHECK(std::abs(signedVolume(placed) - signedVolume(plain)) < 1e-3 * std::abs(signedVolume(plain)));
    // Every vertex of the copy is where the source's mirror image puts it.
    float worst = 0.0f;
    for (size_t v = 0; v < plain.positions.size(); ++v)
        worst = std::max(worst, glm::length(placed.positions[v] - glm::vec3(-plain.positions[v].x, plain.positions[v].y, plain.positions[v].z)));
    CHECK(worst < 1e-4f);
}

TEST(mirror_copy_about_the_part_centre_and_other_axes) {
    CommandRegistry reg;
    Document doc = earScene(reg);
    const glm::vec3 c = doc.partBounds(0).center();
    CHECK(reg.execute(doc, "part_mirror_copy", {{"axis", std::string("y")}, {"about", std::string("part")}}).ok);
    CHECK(near(doc.partBounds(1).center(), c, 1e-3f)); // through its own centre: it stands on top of it, flipped
    CHECK(doc.parts[1].reflected());
    CHECK(reg.execute(doc, "part_mirror_copy", {{"index", 0.0}, {"axis", std::string("z")}}).ok);
    CHECK(near(doc.partBounds(doc.activePart).center(), glm::vec3(c.x, c.y, -c.z), 1e-3f));
    CHECK(!reg.execute(doc, "part_mirror_copy", {{"axis", std::string("w")}}).ok);
    CHECK(!reg.execute(doc, "part_mirror_copy", {{"about", std::string("moon")}}).ok);
}

TEST(mirror_copy_apply_makes_real_geometry) {
    CommandRegistry reg;
    Document doc = earScene(reg);
    CHECK(reg.execute(doc, "part_mirror_copy", {{"axis", std::string("x")}}).ok);
    const std::vector<glm::vec3> source = doc.partMesh(0).positions;
    const Mesh placed = placedMesh(doc.partMesh(1), doc.parts[1].transform);
    CHECK(!reg.execute(doc, "part_mirror_apply", {{"index", 0.0}}).ok); // the Part itself isn't a mirror copy
    CHECK(reg.execute(doc, "part_mirror_apply").ok);
    CHECK(doc.linkCount(0) == 1 && doc.linkCount(1) == 1 && doc.meshKey(0) != doc.meshKey(1));
    CHECK(doc.parts[1].mirrorOf == 0 && !doc.parts[1].moved() && !doc.parts[1].reflected());
    CHECK(doc.mesh.positions == placed.positions && doc.mesh.triangles == placed.triangles);
    CHECK(signedVolume(doc.mesh) > 0.0);
    CHECK(doc.partMesh(0).positions == source); // the source is as it was
    // They go their own ways now: moving one leaves the other.
    const glm::vec3 other = doc.partBounds(0).center();
    CHECK(reg.execute(doc, "transform", {{"translate", std::string("0,5,0")}}).ok);
    CHECK(near(doc.partBounds(0).center(), other, 1e-4f));
}

TEST(mirror_copy_lets_go_when_the_part_is_deleted_or_made_unique) {
    CommandRegistry reg;
    Document doc = earScene(reg);
    CHECK(reg.execute(doc, "part_mirror_copy", {{"axis", std::string("x")}}).ok);
    // Make Unique on the copy: it keeps its mirrored place and stops following.
    CHECK(reg.execute(doc, "part_make_unique").ok);
    const glm::vec3 where = doc.partBounds(1).center();
    CHECK(doc.parts[1].mirrorOf == 0 && doc.parts[1].reflected()); // (it let go at once, still drawn mirrored)
    CHECK(near(doc.partBounds(1).center(), where, 1e-4f));
    CHECK(signedVolume(placedMesh(doc.partMesh(1), doc.parts[1].transform)) > 0.0); // and still exports outward
    doc.selectPart(0);
    CHECK(reg.execute(doc, "transform", {{"translate", std::string("0,4,0")}}).ok);
    CHECK(near(doc.partBounds(1).center(), where, 1e-4f)); // the Part moved alone

    Document two = earScene(reg);
    CHECK(reg.execute(two, "part_mirror_copy", {{"axis", std::string("x")}}).ok);
    const glm::vec3 copyAt = two.partBounds(1).center();
    two.removePart(0); // the source goes: the copy stays where it stands, moves alone
    two.syncMirrors();
    CHECK(two.partCount() == 1 && two.parts[0].mirrorOf == 0 && near(two.partBounds(0).center(), copyAt, 1e-4f));
}

TEST(mirror_copy_project_round_trip) {
    CommandRegistry reg;
    Document doc = earScene(reg);
    CHECK(reg.execute(doc, "part_mirror_copy", {{"axis", std::string("y")}, {"about", std::string("part")}}).ok);
    doc.selectPart(0);
    CHECK(reg.execute(doc, "transform", {{"translate", std::string("0,3,1")}}).ok);
    const std::string path = sf::test::tempPath("sf_mirror_copy.sfproj");
    std::string err;
    CHECK(saveProject(path, doc, err));
    Document back;
    CHECK(loadProject(path, back, err));
    CHECK(back.partCount() == 2 && back.linkCount(0) == 2);
    CHECK(back.parts[1].mirrorOf == back.parts[0].id && back.parts[1].transform == doc.parts[1].transform);
    CHECK(back.parts[1].mirrorPlane() == doc.parts[1].mirrorPlane() && back.parts[1].reflected());
    // Still live after the load: move the source, the copy follows.
    const glm::vec3 was = back.partBounds(1).center();
    back.selectPart(0);
    CHECK(reg.execute(back, "transform", {{"translate", std::string("4,0,0")}}).ok);
    CHECK(near(back.partBounds(1).center(), was + glm::vec3(4, 0, 0), 1e-3f)); // (a Y mirror leaves X alone)
}

// cto: a damaged or hand-edited project must not feed a bad plane (NaN, singular, not a reflection) into both Parts' transforms.
TEST(mirror_copy_load_drops_a_plane_that_is_not_a_reflection) {
    struct Bad {
        const char* what;
        void (*spoil)(glm::mat4&);
    };
    const Bad cases[] = {
        {"nan", [](glm::mat4& m) { m[0][0] = std::numeric_limits<float>::quiet_NaN(); }},
        {"huge", [](glm::mat4& m) { m[3][1] = 1.0e30f; }}, // (a non-finite number reads back as a default, so a finite out-of-range one stands for it)
        {"singular", [](glm::mat4& m) { m = glm::mat4(0.0f); m[3][3] = 1.0f; }},
        {"proper rotation, not a mirror", [](glm::mat4& m) { m = glm::mat4(1.0f); }},
        {"scaled", [](glm::mat4& m) { m[0][0] *= 2.0f; }},
        {"bottom row", [](glm::mat4& m) { m[1][3] = 0.5f; }},
    };
    for (const Bad& bad : cases) {
        CommandRegistry reg;
        Document doc = earScene(reg);
        CHECK(reg.execute(doc, "part_mirror_copy", {{"axis", std::string("x")}}).ok);
        CHECK(doc.parts[1].mirrorData != nullptr);
        bad.spoil(doc.parts[1].mirrorData->plane);
        const std::string path = sf::test::tempPath("sf_mirror_bad_plane.sfproj");
        std::string err;
        CHECK(saveProject(path, doc, err));
        Document back;
        const bool loaded = loadProject(path, back, err);
        CHECK(loaded);
        if (!loaded) continue;
        CHECK(back.partCount() == 2 && back.linkCount(0) == 2);         // still a linked copy where it stands
        if (back.parts[1].mirrorOf != 0) std::printf("  (plane case: %s)\n", bad.what);
        CHECK(back.parts[1].mirrorOf == 0 && back.parts[1].mirrorData == nullptr); // but no mirror link: nothing to feed bad numbers
        back.selectPart(0);
        CHECK(reg.execute(back, "transform", {{"translate", std::string("2,0,0")}}).ok);
        CHECK(back.parts[1].transform == doc.parts[1].transform);       // the copy did not move with it
    }
}

// cto: a crafted cycle (each copy says it mirrors the other) would swap transforms every frame and keep the document modified.
TEST(mirror_copy_load_drops_a_cycle_of_mirrors) {
    CommandRegistry reg;
    Document doc = earScene(reg);
    CHECK(reg.execute(doc, "part_mirror_copy", {{"axis", std::string("x")}}).ok);
    doc.selectPart(0);
    CHECK(reg.execute(doc, "part_duplicate_linked").ok);
    CHECK(doc.partCount() == 3 && doc.linkCount(0) == 3);
    // Copies 1 and 2 (both linked to Part 0) each claim to mirror the other, with a valid plane.
    const glm::mat4 plane = doc.parts[1].mirrorPlane();
    const uint32_t id1 = doc.parts[1].id, id2 = doc.parts[2].id;
    doc.parts[1].mirrorOf = id2;
    doc.parts[2].mirrorOf = id1;
    doc.parts[2].mirrorData = std::make_unique<Part::MirrorData>();
    doc.parts[2].mirrorData->plane = plane;
    const std::string path = sf::test::tempPath("sf_mirror_cycle.sfproj");
    std::string err;
    CHECK(saveProject(path, doc, err));
    Document back;
    CHECK(loadProject(path, back, err));
    CHECK(back.partCount() == 3 && back.linkCount(0) == 3);
    CHECK(back.parts[1].mirrorOf == 0 && back.parts[2].mirrorOf == 0);
    const glm::mat4 t1 = back.parts[1].transform, t2 = back.parts[2].transform;
    back.syncMirrors();
    back.syncMirrors();
    CHECK(back.parts[1].transform == t1 && back.parts[2].transform == t2); // nothing trades places
}

TEST(local_symmetry_works_for_every_brush_about_the_part_centre) {
    // The thread's question: is Local symmetry only for Insert? No: every brush mirrors through the Part's own centre.
    Mesh m = makeIcosphere(4, 1.0f);
    for (glm::vec3& p : m.positions) p += glm::vec3(5.0f, 1.0f, -2.0f); // far from the world origin
    m.markAllDirty();
    for (BrushType brush : {BrushType::Standard, BrushType::Clay, BrushType::Inflate, BrushType::Crease, BrushType::Pinch,
                            BrushType::Flatten, BrushType::Smooth}) {
        Document d = makeDoc(m);
        Symmetry s{true, false, false};
        s.local = true;
        s.pivot = symmetryPivot(d.mesh);
        s.frame = d.mesh.frame.axes;
        const SymCopy mirror = Sculptor::copies(s)[1];
        DabParams p;
        p.center = s.pivot + glm::normalize(glm::vec3(1.0f, 0.4f, 0.2f));
        p.viewDir = glm::normalize(s.pivot - p.center);
        p.radius = 0.4f;
        p.strength = 0.6f;
        const Mesh before = d.mesh;
        CHECK(d.sculptor.beginStroke(d.mesh, "Stroke"));
        d.sculptor.dab(d.mesh, d.bvh, brush, p, s);
        d.undo.push(d.sculptor.endStroke());
        // The mirrored side moved too, by the mirrored amount, about the Part's centre (x = 5), not the world's.
        int moved = 0, mirroredMoved = 0;
        for (uint32_t v = 0; v < before.vertexCount(); ++v) {
            if (glm::length(d.mesh.positions[v] - before.positions[v]) < 1e-6f) continue;
            ++moved;
            if (before.positions[v].x < s.pivot.x) ++mirroredMoved;
        }
        // A brush that needs a surface to relax (Smooth on a clean sphere) may move little; the rest must touch both sides.
        if (brush != BrushType::Smooth) CHECK(moved > 20 && mirroredMoved > 5);
    }
}

// A pointer over the copy: the camera in a mirrored Part's space sees what the world camera sees, so a click on the copy's
// surface casts a ray that meets the Part's own (unmirrored) mesh where it is drawn (artist-qa: strokes did nothing there).
TEST(mirror_copy_pointer_rays_in_the_mirrored_space_hit_the_drawn_surface) {
    Camera cam;
    cam.target = glm::vec3(0.4f, 0.2f, 0.1f);
    cam.distance = 7.0f;
    cam.aspect = 1.6f;
    cam.yaw = 0.5f;
    cam.pitch = 0.3f;
    const glm::mat4 place = glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, 0.3f, -0.2f)) * glm::scale(glm::mat4(1.0f), glm::vec3(-1.0f, 1.0f, 1.0f)) *
                            glm::translate(glm::mat4(1.0f), glm::vec3(-1.5f, 0.0f, 0.0f));
    const Camera local = cam.inSpaceOf(place);
    CHECK(local.mirrored);
    CHECK(!cam.inSpaceOf(glm::translate(glm::mat4(1.0f), glm::vec3(1.0f, 0.0f, 0.0f))).mirrored);
    for (const glm::vec3 p : {glm::vec3(0.1f, 0.2f, 0.3f), glm::vec3(-0.6f, 0.4f, 0.1f), glm::vec3(0.5f, -0.5f, -0.2f)}) {
        // The same screen point from the world camera (the Part's point placed) and from the local camera.
        const glm::vec4 w = cam.projection() * cam.view() * place * glm::vec4(p, 1.0f);
        const glm::vec4 l = local.projection() * local.view() * glm::vec4(p, 1.0f);
        CHECK(std::abs(w.x / w.w - l.x / l.w) < 1e-4f);
        CHECK(std::abs(w.y / w.w - l.y / l.w) < 1e-4f);
        // The ray through that screen point passes through p.
        const float width = 1600.0f, height = 1000.0f;
        const float sx = (l.x / l.w * 0.5f + 0.5f) * width, sy = (0.5f - l.y / l.w * 0.5f) * height;
        glm::vec3 o, d;
        local.screenRay(sx, sy, width, height, o, d);
        const glm::vec3 closest = o + d * glm::dot(p - o, d);
        CHECK(glm::length(closest - p) < 1e-3f);
        CHECK(glm::dot(d, local.forward()) > 0.0f);
    }
}
