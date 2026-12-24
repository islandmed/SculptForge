// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Arrays (core/PartArray.h): a Part shown as copies placed by a rule (radial, linear, grid, spiral). The places are
// exact, the spec round-trips through projects and commands, every change is one undo step, Apply makes linked Parts
// (or one merged mesh) at exactly the shown places, exports write the copies, and the copies cost no mesh memory.
#include "TestHarness.h"

#include "core/Commands.h"
#include "core/PartArray.h"
#include "core/Parts.h"
#include "core/Project.h"
#include "core/UndoBatch.h"
#include "io/GltfIO.h"
#include "io/ObjIO.h"

#include <glm/gtc/matrix_transform.hpp>

#include <cmath>
#include <filesystem>

using namespace sf;

namespace {

bool near(const glm::vec3& a, const glm::vec3& b, float eps = 1e-4f) { return glm::length(a - b) < eps; }
glm::vec3 apply(const glm::mat4& m, const glm::vec3& p) { return glm::vec3(m * glm::vec4(p, 1.0f)); }

// A sphere "Ring" moved to (2,0,0) (its transform: the array goes before it).
Document sphereScene(CommandRegistry& reg) {
    Document doc;
    CHECK(reg.execute(doc, "new_sphere", {{"subdivisions", 3.0}}).ok);
    CHECK(reg.execute(doc, "part_rename", {{"to", std::string("Ring")}}).ok);
    doc.parts[0].transform = glm::translate(glm::mat4(1.0f), glm::vec3(2, 0, 0));
    return doc;
}

// Where each copy of Part `i` puts the Part's local origin.
std::vector<glm::vec3> copyCentres(const Document& doc, int i) {
    std::vector<glm::vec3> out;
    for (const glm::mat4& m : partArrayCopies(doc, i)) out.push_back(apply(m, glm::vec3(0.0f)));
    return out;
}

} // namespace

TEST(part_array_placements_exact) {
    ArraySpec s;
    s.rule = ArrayRule::Radial;
    s.count = 4;
    s.axis = 1;
    std::vector<glm::mat4> p = arrayPlacements(s);
    CHECK(p.size() == 4 && p[0] == glm::mat4(1.0f));
    // A closed ring about Y through the origin: (2,0,0) goes to 90, 180, 270 degrees (+90 about Y: +X -> -Z).
    CHECK(near(apply(p[1], {2, 0, 0}), {0, 0, -2}) && near(apply(p[2], {2, 0, 0}), {-2, 0, 0}) &&
          near(apply(p[3], {2, 0, 0}), {0, 0, 2}));
    // A half ring of 3: 0, 90 and 180 (the last item at the span's end).
    s.span = 180.0f;
    s.count = 3;
    p = arrayPlacements(s);
    CHECK(near(apply(p[1], {2, 0, 0}), {0, 0, -2}) && near(apply(p[2], {2, 0, 0}), {-2, 0, 0}));
    // Radius: the centre moves 1 away from the source (-X for a Y axis): a Part at the origin makes a ring of radius 1.
    s = ArraySpec();
    s.rule = ArrayRule::Radial;
    s.count = 2;
    s.radius = 1.0f;
    p = arrayPlacements(s);
    CHECK(near(apply(p[1], {0, 0, 0}), {-2, 0, 0}));
    // About Z through (0,0,5), radius moves the centre along -Y.
    s.axis = 2;
    s.center = {0, 0, 5};
    p = arrayPlacements(s);
    CHECK(near(apply(p[1], {0, 0, 5}), {0, -2, 5}));
    // Linear.
    s = ArraySpec();
    s.rule = ArrayRule::Linear;
    s.count = 3;
    s.offset = {1, 2, 3};
    p = arrayPlacements(s);
    CHECK(near(apply(p[2], {0, 0, 0}), {2, 4, 6}));
    // Grid 2 x 1 x 3: x fastest, then y, then z.
    s = ArraySpec();
    s.rule = ArrayRule::Grid;
    s.grid = {2, 1, 3};
    s.spacing = {1, 1, 2};
    p = arrayPlacements(s);
    CHECK(s.items() == 6 && p.size() == 6);
    CHECK(near(apply(p[1], {0, 0, 0}), {1, 0, 0}) && near(apply(p[2], {0, 0, 0}), {0, 0, 2}) &&
          near(apply(p[5], {0, 0, 0}), {1, 0, 4}));
    // Spiral: 5 items, 1 turn, rise 4 about Y: the last is all the way round and 4 up; the middle half way, 2 up.
    s = ArraySpec();
    s.rule = ArrayRule::Spiral;
    s.count = 5;
    s.turns = 1.0f;
    s.rise = 4.0f;
    p = arrayPlacements(s);
    CHECK(near(apply(p[4], {2, 0, 0}), {2, 4, 0}, 1e-3f) && near(apply(p[2], {2, 0, 0}), {-2, 2, 0}, 1e-3f));
    // No rule: just the source.
    CHECK(arrayPlacements(ArraySpec()).size() == 1 && !ArraySpec().active());
}

TEST(part_array_spec_clamp_and_json) {
    ArraySpec s;
    s.rule = ArrayRule::Grid;
    s.grid = {64, 64, 64};
    clampArraySpec(s);
    CHECK(s.items() <= kMaxArrayItems && s.items() >= 1);
    s.rule = ArrayRule::Radial;
    s.count = 100000;
    s.span = 999.0f;
    s.turns = NAN;
    clampArraySpec(s);
    CHECK(s.count == kMaxArrayItems && s.span == 360.0f && s.turns == ArraySpec().turns);
    // Round trip, every field.
    ArraySpec a;
    a.rule = ArrayRule::Spiral;
    a.count = 9;
    a.axis = 2;
    a.center = {1, 2, 3};
    a.span = 90.0f;
    a.radius = 0.5f;
    a.offset = {0, 1, 0};
    a.grid = {2, 3, 4};
    a.spacing = {0.5f, 1.5f, 2.5f};
    a.turns = 3.0f;
    a.rise = -2.0f;
    CHECK(arraySpecFromJson(arraySpecJson(a)) == a);
    // A newer rule, garbage or nothing: no array.
    Json j = arraySpecJson(a);
    j.set("rule", "hexagonal");
    CHECK(arraySpecFromJson(j).rule == ArrayRule::None);
    CHECK(arraySpecFromJson(Json()).rule == ArrayRule::None);
    CHECK(arraySpecFromJson(Json(3.0)).rule == ArrayRule::None);
    // A file's numbers out of any range: clamped or the defaults, never past the limits.
    j = arraySpecJson(a);
    j.set("count", 1e300);
    j.set("span", -1e300);
    j.set("grid", Json::array());
    Json huge = Json::array();
    for (int c = 0; c < 3; ++c) huge.push(Json(1e300));
    j.set("spacing", huge);
    const ArraySpec h = arraySpecFromJson(j);
    CHECK(h.count == kMaxArrayItems && h.span == 360.0f && h.grid == ArraySpec().grid && h.spacing == ArraySpec().spacing);
}

TEST(part_array_command_and_undo) {
    CommandRegistry reg;
    Document doc = sphereScene(reg);
    CHECK(reg.execute(doc, "part_array", {{"rule", std::string("radial")}, {"count", 4.0}}).ok);
    CHECK(doc.parts[0].array.rule == ArrayRule::Radial && doc.parts[0].array.count == 4);
    std::vector<glm::vec3> c = copyCentres(doc, 0);
    CHECK(c.size() == 3 && near(c[0], {0, 0, -2}) && near(c[1], {-2, 0, 0}) && near(c[2], {0, 0, 2}));
    // A second edit keeps the rest, then each undoes on its own.
    CHECK(reg.execute(doc, "part_array", {{"count", 8.0}, {"axis", std::string("z")}}).ok);
    CHECK(doc.parts[0].array.count == 8 && doc.parts[0].array.axis == 2);
    CHECK(reg.execute(doc, "undo").ok);
    CHECK(doc.parts[0].array.count == 4 && doc.parts[0].array.axis == 1);
    CHECK(reg.execute(doc, "redo").ok);
    CHECK(doc.parts[0].array.count == 8);
    CHECK(reg.execute(doc, "part_array_remove").ok);
    CHECK(!doc.parts[0].array.active() && partArrayCopies(doc, 0).empty());
    CHECK(!reg.execute(doc, "part_array_remove").ok); // nothing to remove
    CHECK(reg.execute(doc, "undo").ok);
    CHECK(doc.parts[0].array.count == 8);
    CHECK(reg.execute(doc, "undo").ok);
    CHECK(reg.execute(doc, "undo").ok);
    CHECK(doc.parts[0].array.rule == ArrayRule::None);
    // Bad input says why and changes nothing.
    CHECK(!reg.execute(doc, "part_array", {{"rule", std::string("hex")}}).ok);
    CHECK(!reg.execute(doc, "part_array", {{"rule", std::string("linear")}, {"offset", std::string("1,2")}}).ok);
    CHECK(!reg.execute(doc, "part_array", {{"axis", std::string("w")}}).ok);
    CHECK(doc.parts[0].array.rule == ArrayRule::None);
    // Same settings again: no new step.
    CHECK(reg.execute(doc, "part_array", {{"rule", std::string("linear")}, {"count", 3.0}}).ok);
    const size_t steps = doc.undo.undoCount();
    CHECK(reg.execute(doc, "part_array", {{"rule", std::string("linear")}, {"count", 3.0}}).ok);
    CHECK(doc.undo.undoCount() == steps);
}

TEST(part_array_apply_as_parts) {
    CommandRegistry reg;
    Document doc = sphereScene(reg);
    CHECK(reg.execute(doc, "part_array", {{"rule", std::string("grid")}, {"grid", std::string("2,1,3")},
                                          {"spacing", std::string("3,3,3")}}).ok);
    const std::vector<glm::mat4> shown = partArrayCopies(doc, 0);
    CHECK(shown.size() == 5);
    const CommandResult r = reg.execute(doc, "part_array_apply");
    CHECK(r.ok);
    CHECK(doc.partCount() == 6 && doc.linkCount(0) == 6 && !doc.parts[0].array.active());
    for (int k = 1; k < 6; ++k) {
        CHECK(doc.parts[size_t(k)].transform == shown[size_t(k - 1)]); // exactly where they were shown
        CHECK(doc.parts[size_t(k)].name == "Ring " + std::to_string(k + 1));
        CHECK(doc.meshKey(k) == doc.meshKey(0));
    }
    // One undo takes every Part away and brings the array back; redo makes them again.
    CHECK(reg.execute(doc, "undo").ok);
    CHECK(doc.partCount() == 1 && doc.parts[0].array.rule == ArrayRule::Grid && partArrayCopies(doc, 0) == shown);
    CHECK(reg.execute(doc, "redo").ok);
    CHECK(doc.partCount() == 6 && !doc.parts[0].array.active());
    for (int k = 1; k < 6; ++k) CHECK(doc.parts[size_t(k)].transform == shown[size_t(k - 1)]);
    CHECK(!reg.execute(doc, "part_array_apply").ok); // nothing to apply now
}

TEST(part_array_apply_merge) {
    CommandRegistry reg;
    Document doc = sphereScene(reg);
    const size_t tris = doc.mesh.triangleCount();
    const Mesh before = doc.mesh;
    CHECK(reg.execute(doc, "part_array", {{"rule", std::string("linear")}, {"count", 3.0}, {"offset", std::string("0,3,0")}}).ok);
    CHECK(reg.execute(doc, "part_array_apply", {{"merge", true}}).ok);
    CHECK(doc.partCount() == 1 && doc.mesh.triangleCount() == 3 * tris && !doc.parts[0].array.active());
    // In the Part's own space (its transform kept): the third item's top is 6 up.
    CHECK(doc.parts[0].transform == glm::translate(glm::mat4(1.0f), glm::vec3(2, 0, 0)));
    CHECK(std::abs(doc.mesh.bounds().max.y - (before.bounds().max.y + 6.0f)) < 1e-3f);
    CHECK(std::abs(doc.mesh.bounds().min.y - before.bounds().min.y) < 1e-3f);
    CHECK(reg.execute(doc, "undo").ok);
    CHECK(doc.mesh.triangleCount() == tris && doc.mesh.positions == before.positions && doc.parts[0].array.count == 3);
    // A linked Part can't merge (the other Parts share its mesh).
    CHECK(reg.execute(doc, "part_duplicate_linked").ok);
    doc.selectPart(0);
    CHECK(!reg.execute(doc, "part_array_apply", {{"index", 0.0}, {"merge", true}}).ok);
    CHECK(doc.mesh.triangleCount() == tris);
}

TEST(part_array_project_round_trip) {
    CommandRegistry reg;
    Document doc = sphereScene(reg);
    CHECK(reg.execute(doc, "part_array", {{"rule", std::string("spiral")}, {"count", 7.0}, {"turns", 1.5},
                                          {"rise", 2.0}, {"radius", 0.25}, {"center", std::string("0,1,0")}}).ok);
    CHECK(reg.execute(doc, "part_duplicate_linked").ok); // a linked copy without an array
    CHECK(reg.execute(doc, "part_append", {{"type", std::string("cube")}}).ok);
    CHECK(reg.execute(doc, "part_array", {{"rule", std::string("linear")}, {"count", 2.0}}).ok);
    const std::string path = tempPath("sf_array.sfproj");
    std::string err;
    CHECK(saveProject(path, doc, err));
    Document back;
    CHECK(loadProject(path, back, err));
    CHECK(back.partCount() == 3);
    for (int i = 0; i < 3; ++i) CHECK(back.parts[size_t(i)].array == doc.parts[size_t(i)].array);
    CHECK(partArrayCopies(back, 0) == partArrayCopies(doc, 0));
    std::filesystem::remove(path);
    // A project without arrays has no array key (opens the same in older versions).
    Document plain = sphereScene(reg);
    CHECK(saveProject(path, plain, err));
    Document plainBack;
    CHECK(loadProject(path, plainBack, err));
    CHECK(plainBack.parts[0].array.rule == ArrayRule::None);
    std::filesystem::remove(path);
}

TEST(part_array_exports_write_copies) {
    CommandRegistry reg;
    Document doc = sphereScene(reg);
    doc.path = tempPath("Ring.sfproj");
    const size_t tris = doc.mesh.triangleCount();
    CHECK(reg.execute(doc, "part_array", {{"rule", std::string("radial")}, {"count", 4.0}}).ok);
    // OBJ: every item as geometry, where it is shown.
    const std::string obj = tempPath("sf_array.obj");
    CHECK(reg.execute(doc, "save_obj", {{"path", obj}}).ok);
    Mesh merged;
    std::string err;
    CHECK(loadObj(obj, merged, err));
    CHECK(merged.triangleCount() == 4 * tris);
    CHECK(near(merged.bounds().center(), {0, 0, 0}, 1e-2f)); // a ring round the origin
    // glTF: four nodes, one mesh.
    const std::string glb = tempPath("sf_array.glb");
    CHECK(reg.execute(doc, "export_glb", {{"path", glb}}).ok);
    std::vector<MeshObject> objects;
    CHECK(loadGltf(glb, objects, err) && objects.size() == 4);
    if (objects.size() == 4) CHECK(near(objects[2].mesh.bounds().center(), {-2, 0, 0}, 1e-3f));
    // Merged visible (single-mesh exporters): all four.
    CHECK(mergedVisibleMesh(doc).triangleCount() == 4 * tris);
    for (const std::string& p : {obj, glb}) std::filesystem::remove(p);
}

TEST(part_array_live_and_memory_flat) {
    CommandRegistry reg;
    Document doc = sphereScene(reg);
    const size_t one = doc.mesh.memoryBytes();
    CHECK(reg.execute(doc, "part_array", {{"rule", std::string("grid")}, {"grid", std::string("8,1,8")}}).ok);
    // 64 items: still one Part, one PartData, the same mesh bytes.
    CHECK(doc.partCount() == 1 && doc.mesh.memoryBytes() == one && partArrayCopies(doc, 0).size() == 63);
    // Bounds take in the copies (Frame shows them all).
    CHECK(doc.visibleBounds().max.x > 2.0f + 7.0f - 1e-3f && doc.visibleBounds().max.z > 7.0f - 1e-3f);
    // Live: the copies are the source's mesh, so an edit to it shows in each (exported copy follows the edit).
    for (glm::vec3& p : doc.mesh.positions) p *= 1.5f;
    const Mesh m = mergedVisibleMesh(doc);
    CHECK(std::abs(m.bounds().max.y - doc.mesh.bounds().max.y) < 1e-3f);
    CHECK(m.triangleCount() == 64 * doc.mesh.triangleCount());
    // The scene hash sees an array change (checkpoints and batch rollbacks).
    const uint64_t h = sceneHash(doc);
    CHECK(reg.execute(doc, "part_array", {{"spacing", std::string("2,2,2")}}).ok);
    CHECK(sceneHash(doc) != h);
}

// kMaxArrayTriangles: a dense Part with 1024 items shows (draws, exports, bounds) only the copies inside the limit,
// and Apply / Merge refuse it with a message instead of building billions of triangles.
TEST(part_array_triangle_limit) {
    CommandRegistry reg;
    Document doc;
    CHECK(reg.execute(doc, "new_sphere", {{"subdivisions", 7.0}}).ok);
    const uint64_t tris = doc.mesh.triangleCount();
    CHECK(tris * 1024 > kMaxArrayTriangles);
    CHECK(reg.execute(doc, "part_array", {{"rule", std::string("linear")}, {"count", 1024.0}}).ok);
    CHECK(doc.parts[0].array.items() == 1024);
    const int shown = partArrayShownItems(doc, 0);
    CHECK(shown == 1 + int(kMaxArrayTriangles / tris));
    CHECK(shown < 1024);
    CHECK(int(partArrayCopies(doc, 0).size()) == shown - 1);
    CHECK(int(visiblePartObjects(doc, true).size()) == shown);
    // An export says the limit cut it (the console, macros and the AI link read the message, not the panel).
    const std::string glb = tempPath("sf_array_limit.glb");
    const CommandResult exported = reg.execute(doc, "export_glb", {{"path", glb}});
    CHECK(exported.ok);
    CHECK(exported.message.find(std::to_string(shown) + " of 1024 array items exported (triangle limit)") != std::string::npos);
    std::filesystem::remove(glb);
    const int steps = int(doc.undo.undoCount());
    CHECK(!reg.execute(doc, "part_array_apply", {}).ok);
    CHECK(!reg.execute(doc, "part_array_apply", {{"merge", true}}).ok);
    std::string message;
    CHECK(!applyPartArray(doc, 0, true, message));
    CHECK(message.find("lower the count") != std::string::npos);
    CHECK(doc.partCount() == 1 && doc.mesh.triangleCount() == tris && int(doc.undo.undoCount()) == steps);
    // Under the limit again: every item shows.
    CHECK(reg.execute(doc, "part_array", {{"count", 8.0}}).ok);
    CHECK(partArrayShownItems(doc, 0) == 8);
    // Merge has its own, lower limit (one real mesh): 8 x 327k is fine; 200 x 327k (65M, inside the view's 100M) isn't.
    CHECK(reg.execute(doc, "part_array", {{"count", 200.0}}).ok);
    CHECK(partArrayShownItems(doc, 0) == 200);
    // A glass Part's copies draw as glass up to kGlassArrayTriangles worth (each is its own glass pass), the rest solid; the
    // shown items, Apply, Merge and exports are untouched.
    CHECK(partArrayGlassItems(doc, 0) == 200);
    CHECK(reg.execute(doc, "part_glass", {{"preset", "glass"}}).ok);
    CHECK(partArrayGlassItems(doc, 0) == int(std::max<uint64_t>(1, kGlassArrayTriangles / tris)) && partArrayShownItems(doc, 0) == 200);
    CHECK(partArrayGlassItems(doc, 0) < 200);
    CHECK(reg.execute(doc, "part_glass", {{"preset", "none"}}).ok);
    CHECK(partArrayGlassItems(doc, 0) == 200);
    message.clear();
    CHECK(!applyPartArray(doc, 0, true, message));
    CHECK(message.find("apply the array as Parts instead") != std::string::npos);
    CHECK(doc.partCount() == 1 && doc.mesh.triangleCount() == tris);
    CHECK(reg.execute(doc, "part_array", {{"count", 8.0}}).ok);
    const CommandResult whole = reg.execute(doc, "export_glb", {{"path", glb}});
    CHECK(whole.ok && whole.message.find("triangle limit") == std::string::npos);
    std::filesystem::remove(glb);
}
