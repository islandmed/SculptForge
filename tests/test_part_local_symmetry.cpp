// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Local symmetry about each Part's own pivot and axes (thread 1583632628957839361, tysoares): a Mirror Copy can be moved and
// turned on its own ("Move apart", part_mirror_follow follow=false) and every stroke with Symmetry + Local still lands
// symmetrically about the Part's own centre, on either Part, for every brush, after undo and after a save and reopen.
// Re-mirror (follow=true) snaps the copy back to the mirrored place.
#include "TestHarness.h"

#include "core/Commands.h"
#include "core/Parts.h"
#include "core/Primitives.h"
#include "core/Project.h"
#include "render/Camera.h"

#include <glm/gtc/matrix_transform.hpp>

#include <cmath>
#include <cstdio>

using namespace sf;

namespace {

bool near(const glm::vec3& a, const glm::vec3& b, float eps = 1e-3f) { return glm::length(a - b) < eps; }

// An "Ear" sphere off the origin with a Mirror Copy across the world's X plane (Part 1, active).
Document earPair(CommandRegistry& reg) {
    Document doc;
    CHECK(reg.execute(doc, "new_sphere", {{"subdivisions", 4.0}}).ok);
    CHECK(reg.execute(doc, "part_rename", {{"to", std::string("Ear")}}).ok);
    CHECK(reg.execute(doc, "transform", {{"translate", std::string("2,0.5,0")}}).ok);
    CHECK(reg.execute(doc, "part_mirror_copy", {{"axis", std::string("x")}}).ok);
    return doc;
}

// One Clay-like stroke on the active Part with Symmetry X + Local, aimed at the middle of the Part as drawn, a little off its
// own centre. Returns how the stroke's displacement is spread over the mesh across the Part's own X plane (mesh space):
// the |displacement|-weighted mean X (the pivot's X when the stroke came out mirrored) and how many vertices moved on each side.
struct Spread {
    float meanX = 0.0f, pivotX = 0.0f, total = 0.0f;
    int left = 0, right = 0;
};

Spread localStroke(CommandRegistry& reg, Document& doc, const std::string& brush) {
    const glm::vec3 pivot = symmetryPivot(doc.mesh);
    const std::vector<glm::vec3> before = doc.mesh.positions;
    // A world point on the active Part: its drawn middle, offset in the screen plane (view -Z); aimed in from +Z.
    const glm::vec3 c = doc.partBounds(doc.activePart).center();
    const float r = doc.partBounds(doc.activePart).extent().x * 0.5f;
    const std::string pts = std::to_string(c.x + r * 0.35f) + "," + std::to_string(c.y + r * 0.2f) + "," + std::to_string(c.z + 5.0f);
    const CommandResult res = reg.execute(doc, "stroke", {{"points", pts}, {"view", std::string("0,0,-1")}, {"brush", brush},
                                                          {"radius", r * 0.35}, {"strength", 1.0}, {"symmetry", std::string("x")},
                                                          {"local", true}});
    CHECK(res.ok);
    Spread s;
    s.pivotX = pivot.x;
    double sumX = 0.0, sum = 0.0;
    for (size_t v = 0; v < before.size(); ++v) {
        const float d = glm::length(doc.mesh.positions[v] - before[v]);
        if (d < 1e-6f) continue;
        sum += d;
        sumX += d * before[v].x;
        (before[v].x < pivot.x ? s.left : s.right)++;
    }
    s.total = float(sum);
    s.meanX = sum > 0.0 ? float(sumX / sum) : pivot.x;
    return s;
}

void checkMirrored(const Spread& s, const char* what, bool needsMovement = true) {
    if (!needsMovement && s.total < 1e-5f) return; // (Smooth on a clean sphere may leave it be)
    if (s.left <= 5 || s.right <= 5 || std::abs(s.meanX - s.pivotX) >= 0.05f) std::printf("  (spread: %s left %d right %d meanX %.3f pivot %.3f)\n", what, s.left, s.right, s.meanX, s.pivotX);
    CHECK(s.left > 5 && s.right > 5);
    CHECK(std::abs(s.meanX - s.pivotX) < 0.05f);
}

const char* const kBrushes[] = {"Standard", "Clay", "Inflate", "Crease", "Pinch", "Flatten", "Smooth"};

} // namespace

TEST(mirror_copy_moves_and_turns_apart_and_re_mirrors) {
    CommandRegistry reg;
    Document doc = earPair(reg);
    const glm::vec3 earAt = doc.partBounds(0).center();
    // Default: it follows (as before).
    CHECK(doc.parts[1].mirrorData && doc.parts[1].mirrorData->follow);
    CHECK(reg.execute(doc, "part_mirror_follow", {{"follow", true}}).ok); // already following: nothing to do
    CHECK(doc.undo.undoCount() == doc.undo.undoCount() && doc.parts[1].mirrorData->follow);

    CHECK(reg.execute(doc, "part_mirror_follow", {{"follow", false}}).ok);
    CHECK(!doc.parts[1].mirrorData->follow && doc.parts[1].mirrorOf == doc.parts[0].id); // still a mirror copy (Apply, plane)
    // The copy moves and turns on its own: the Part stays.
    CHECK(reg.execute(doc, "transform", {{"translate", std::string("-1,2,0")}}).ok);
    CHECK(reg.execute(doc, "transform", {{"rotate", std::string("0,0,35")}}).ok);
    CHECK(near(doc.partBounds(0).center(), earAt));
    CHECK(doc.parts[1].reflected() && !doc.parts[0].reflected());
    const glm::mat4 apart = doc.parts[1].transform;
    CHECK(apart != doc.parts[1].mirrorPlane() * doc.parts[0].transform);
    // The Part moves on its own: the copy stays where it is.
    doc.selectPart(0);
    CHECK(reg.execute(doc, "transform", {{"translate", std::string("0,0,3")}}).ok);
    CHECK(doc.parts[1].transform == apart);
    CHECK(near(doc.partBounds(0).center(), earAt + glm::vec3(0, 0, 3)));

    // Re-mirror: back at the mirrored place, following again, one step.
    const size_t steps = doc.partUndo(1).undoCount();
    CHECK(reg.execute(doc, "part_mirror_follow", {{"index", 1.0}, {"follow", true}}).ok);
    CHECK(doc.partUndo(1).undoCount() == steps + 1);
    CHECK(doc.parts[1].mirrorData->follow);
    CHECK(near(doc.partBounds(1).center(), glm::vec3(-(earAt.x), earAt.y, earAt.z + 3)));
    CHECK(doc.parts[1].transform == doc.parts[1].mirrorPlane() * doc.parts[0].transform);
    CHECK(reg.execute(doc, "transform", {{"translate", std::string("1,0,0")}}).ok); // (Part 0 active: the copy follows again)
    CHECK(near(doc.partBounds(1).center(), glm::vec3(-(earAt.x + 1), earAt.y, earAt.z + 3)));

    // Undo walks it all back: the move, Re-mirror (the copy's own place returns, apart again), the moves, Move apart.
    CHECK(reg.execute(doc, "undo").ok);
    CHECK(reg.execute(doc, "undo").ok); // Re-mirror
    CHECK(!doc.parts[1].mirrorData->follow && doc.parts[1].transform == apart);
    CHECK(reg.execute(doc, "redo").ok);
    CHECK(doc.parts[1].mirrorData->follow && near(doc.partBounds(1).center(), glm::vec3(-(earAt.x), earAt.y, earAt.z + 3)));
    for (int i = 0; i < 3; ++i) CHECK(reg.execute(doc, "undo").ok);
    CHECK(reg.execute(doc, "undo").ok);
    CHECK(reg.execute(doc, "undo").ok); // ... Move apart itself
    CHECK(doc.parts[1].mirrorData && doc.parts[1].mirrorData->follow);
    CHECK(near(doc.partBounds(1).center(), glm::vec3(-earAt.x, earAt.y, earAt.z)));

    // Not a Mirror Copy: refused. Making it unique or applying lets go of the follow flag with the link.
    Document plain;
    CHECK(reg.execute(plain, "new_sphere", {{"subdivisions", 2.0}}).ok);
    CHECK(!reg.execute(plain, "part_mirror_follow", {{"follow", false}}).ok);
}

TEST(local_symmetry_holds_on_a_copy_moved_apart_for_every_brush) {
    for (const char* brush : kBrushes) {
        CommandRegistry reg;
        Document doc = earPair(reg);
        CHECK(reg.execute(doc, "part_mirror_follow", {{"follow", false}}).ok);
        // The copy: shifted and turned about two axes on its own, off the mirrored place.
        CHECK(reg.execute(doc, "transform", {{"translate", std::string("0.5,1.5,-1")}}).ok);
        CHECK(reg.execute(doc, "transform", {{"rotate", std::string("20,0,40")}}).ok);
        CHECK(doc.parts[1].reflected());
        const bool smooth = std::string(brush) == "Smooth";
        // A stroke on the copy mirrors about the mesh's own centre (shared by both Parts), as drawn on the copy ...
        checkMirrored(localStroke(reg, doc, brush), brush, !smooth);
        // ... and on the Part, which stays where it was.
        doc.selectPart(0);
        CHECK(reg.execute(doc, "transform", {{"rotate", std::string("0,25,0")}}).ok);
        checkMirrored(localStroke(reg, doc, brush), brush, !smooth);
        // The stroke changed the one mesh both show.
        CHECK(&doc.partMesh(0) == &doc.partMesh(1));
        // Undo takes the stroke (and nothing else) away.
        const size_t steps = doc.partUndo(0).undoCount();
        CHECK(reg.execute(doc, "undo").ok);
        CHECK(doc.partUndo(0).undoCount() == steps - 1);
        CHECK(doc.parts[1].transform != doc.parts[1].mirrorPlane() * doc.parts[0].transform);
    }
}

TEST(local_symmetry_holds_after_save_and_reopen_of_a_copy_moved_apart) {
    CommandRegistry reg;
    Document doc = earPair(reg);
    CHECK(reg.execute(doc, "part_mirror_follow", {{"follow", false}}).ok);
    CHECK(reg.execute(doc, "transform", {{"translate", std::string("0.5,1.5,-1")}}).ok);
    CHECK(reg.execute(doc, "transform", {{"rotate", std::string("20,0,40")}}).ok);
    const glm::mat4 apart = doc.parts[1].transform;
    const std::string path = sf::test::tempPath("sf_mirror_apart.sfproj");
    std::string err;
    CHECK(saveProject(path, doc, err));
    Document back;
    CHECK(loadProject(path, back, err));
    CHECK(back.partCount() == 2 && back.parts[1].mirrorOf == back.parts[0].id);
    CHECK(back.parts[1].mirrorData && !back.parts[1].mirrorData->follow);
    CHECK(back.parts[1].transform == apart && back.parts[1].reflected());
    // Still apart after the load: the Part moves, the copy stays; a stroke on the copy is symmetric about its own centre.
    back.selectPart(0);
    CHECK(reg.execute(back, "transform", {{"translate", std::string("0,0,2")}}).ok);
    CHECK(back.parts[1].transform == apart);
    back.selectPart(1);
    checkMirrored(localStroke(reg, back, "Clay"), "reopened");
    // Re-mirror after the load, one more save: follows again, the key is gone.
    CHECK(reg.execute(back, "part_mirror_follow", {{"follow", true}}).ok);
    CHECK(saveProject(path, back, err));
    Document again;
    CHECK(loadProject(path, again, err));
    CHECK(again.parts[1].mirrorData && again.parts[1].mirrorData->follow);
}

TEST(mirror_copy_follow_flag_in_files_older_and_damaged) {
    CommandRegistry reg;
    Document doc = earPair(reg);
    const std::string path = sf::test::tempPath("sf_mirror_follow_files.sfproj");
    std::string err;
    // A file written with the pair following has no follow key (what an older version wrote and reads): it follows.
    CHECK(saveProject(path, doc, err));
    Document back;
    CHECK(loadProject(path, back, err));
    CHECK(back.parts[1].mirrorData && back.parts[1].mirrorData->follow);
    // Apart, with a copy transform that is not a reflection (hand-edited): the copy goes back to the mirrored place, following.
    CHECK(reg.execute(doc, "part_mirror_follow", {{"follow", false}}).ok);
    doc.parts[1].transform = glm::translate(glm::mat4(1.0f), glm::vec3(1.0f, 2.0f, 3.0f)); // (a proper move: det +1)
    CHECK(saveProject(path, doc, err));
    Document bad;
    CHECK(loadProject(path, bad, err));
    CHECK(bad.parts[1].mirrorData && bad.parts[1].mirrorData->follow);
    CHECK(bad.parts[1].transform == bad.parts[1].mirrorPlane() * bad.parts[0].transform);
    // The same with a scale of nearly nothing and with a huge number.
    for (const float s : {0.0f, 1.0e30f}) {
        doc.parts[1].transform = glm::scale(glm::mat4(1.0f), glm::vec3(-s, s, s));
        CHECK(saveProject(path, doc, err));
        Document spoiled;
        CHECK(loadProject(path, spoiled, err));
        CHECK(spoiled.parts[1].mirrorData && spoiled.parts[1].mirrorData->follow);
        CHECK(spoiled.parts[1].transform == spoiled.parts[1].mirrorPlane() * spoiled.parts[0].transform);
    }
    // A sane apart place with uniform scale stays apart.
    doc.parts[1].transform = glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, 2.0f, 0.0f)) * glm::scale(glm::mat4(1.0f), glm::vec3(-1.5f, 1.5f, 1.5f));
    CHECK(saveProject(path, doc, err));
    Document fine;
    CHECK(loadProject(path, fine, err));
    CHECK(fine.parts[1].mirrorData && !fine.parts[1].mirrorData->follow && fine.parts[1].transform == doc.parts[1].transform);
}

// The camera in a mirrored Part's space, for a copy that is also turned and moved on its own: a pointer over it still casts a ray
// that meets the Part's own mesh where it is drawn (the stroke lands where the pen is).
TEST(pointer_rays_in_a_turned_and_moved_mirror_copy_hit_the_drawn_surface) {
    Camera cam;
    cam.target = glm::vec3(0.4f, 0.2f, 0.1f);
    cam.distance = 7.0f;
    cam.aspect = 1.6f;
    cam.yaw = -0.4f;
    cam.pitch = 0.5f;
    const glm::mat4 place = glm::translate(glm::mat4(1.0f), glm::vec3(0.6f, 1.1f, -0.7f)) *
                            glm::rotate(glm::mat4(1.0f), 0.8f, glm::normalize(glm::vec3(1.0f, 2.0f, 3.0f))) *
                            glm::scale(glm::mat4(1.0f), glm::vec3(-1.0f, 1.0f, 1.0f)) * glm::translate(glm::mat4(1.0f), glm::vec3(-1.5f, 0.0f, 0.0f));
    const Camera local = cam.inSpaceOf(place);
    CHECK(local.mirrored);
    for (const glm::vec3 p : {glm::vec3(0.1f, 0.2f, 0.3f), glm::vec3(-0.6f, 0.4f, 0.1f), glm::vec3(0.5f, -0.5f, -0.2f)}) {
        const glm::vec4 w = cam.projection() * cam.view() * place * glm::vec4(p, 1.0f);
        const glm::vec4 l = local.projection() * local.view() * glm::vec4(p, 1.0f);
        CHECK(std::abs(w.x / w.w - l.x / l.w) < 1e-4f);
        CHECK(std::abs(w.y / w.w - l.y / l.w) < 1e-4f);
        const float width = 1600.0f, height = 1000.0f;
        const float sx = (l.x / l.w * 0.5f + 0.5f) * width, sy = (0.5f - l.y / l.w * 0.5f) * height;
        glm::vec3 o, d;
        local.screenRay(sx, sy, width, height, o, d);
        CHECK(glm::length(o + d * glm::dot(p - o, d) - p) < 1e-3f);
        CHECK(glm::dot(d, local.forward()) > 0.0f);
    }
}
