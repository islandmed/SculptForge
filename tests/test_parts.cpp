// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Parts: the Document data model (select / add / remove / move, per-Part
// undo and unsaved-changes tracking), mesh merge and split, the cube
// primitive, and the part_* commands.
#include "TestHarness.h"

#include "core/Commands.h"
#include "core/ListAutoScroll.h"
#include "core/FaceGroups.h"
#include "core/Multires.h"
#include "core/Primitives.h"
#include "core/Project.h"
#include "core/VertexPaint.h"
#include "core/Parts.h"
#include "io/ObjIO.h"
#include "render/Camera.h"

#include <glm/gtc/matrix_transform.hpp>

#include <cmath>
#include <filesystem>
#include <set>

using namespace sf;

namespace {

size_t groupCount(const Mesh& m) {
    std::set<uint32_t> ids;
    for (uint32_t t = 0; t < m.triangleCount(); ++t) ids.insert(m.facegroupAt(t));
    return ids.size();
}

} // namespace

TEST(part_document_basics) {
    Document doc;
    CHECK(doc.partCount() == 1 && doc.activePartInfo().name == "Sculpt");
    CommandRegistry reg;
    CHECK(reg.execute(doc, "new_sphere", {{"subdivisions", 3.0}}).ok);
    CHECK(doc.partCount() == 1 && doc.activePartInfo().name == "Sphere");
    const size_t sphereTris = doc.mesh.triangleCount();
    CHECK(!doc.dirty());

    CHECK(reg.execute(doc, "part_append", {{"type", std::string("cube")}}).ok);
    CHECK(doc.partCount() == 2 && doc.activePart == 1);
    CHECK(doc.activePartInfo().name == "Cube");
    CHECK(doc.mesh.triangleCount() == 48u * 48u * 12u);
    CHECK(doc.partMesh(0).triangleCount() == sphereTris); // checked in, intact
    CHECK(doc.dirty());
    // Placed beside the sphere, not inside it.
    CHECK(doc.mesh.bounds().min.x > doc.partMesh(0).bounds().max.x);

    // Each Part keeps its own undo history.
    doc.markClean();
    CHECK(reg.execute(doc, "mask_all").ok);
    CHECK(doc.undo.canUndo());
    doc.selectPart(0);
    CHECK(doc.mesh.triangleCount() == sphereTris);
    CHECK(!doc.undo.canUndo());
    CHECK(doc.dirty()); // the cube's edit is still unsaved
    doc.selectPart(1);
    CHECK(doc.undo.canUndo() && doc.mesh.hasMask());
    CHECK(reg.execute(doc, "undo").ok);
    CHECK(doc.mesh.maskAt(0) == 0.0f); // undone (the attribute may stay allocated)

    // Picking needs the BVH of the selected Part.
    RayHit hit;
    const glm::vec3 c = doc.mesh.bounds().center();
    CHECK(doc.bvh.raycast(doc.mesh, c + glm::vec3(0, 0, 10), glm::vec3(0, 0, -1), hit));

    // Names stay unique; rename, move, visibility, solo.
    CHECK(reg.execute(doc, "part_append", {{"type", std::string("cube")}}).ok);
    CHECK(doc.activePartInfo().name == "Cube 2");
    CHECK(reg.execute(doc, "part_rename", {{"to", std::string("Cube")}}).ok);
    CHECK(doc.activePartInfo().name == "Cube 3"); // "Cube" is taken
    CHECK(reg.execute(doc, "part_rename", {{"to", std::string("Helmet")}}).ok);
    CHECK(reg.execute(doc, "part_move", {{"direction", std::string("up")}}).ok);
    CHECK(doc.activePart == 1 && doc.parts[1].name == "Helmet" && doc.parts[2].name == "Cube");
    CHECK(reg.execute(doc, "part_solo").ok);
    CHECK(!doc.parts[0].visible && doc.parts[1].visible && !doc.parts[2].visible);
    CHECK(reg.execute(doc, "part_solo").ok);
    CHECK(doc.parts[0].visible && doc.parts[2].visible);
    CHECK(reg.execute(doc, "part_visibility", {{"name", std::string("Cube")}, {"visible", false}}).ok);
    CHECK(!doc.parts[2].visible);
    CHECK(reg.execute(doc, "part_select", {{"name", std::string("Cube")}}).ok);
    CHECK(doc.activePart == 2 && doc.parts[2].visible); // selecting shows it
    CHECK(!reg.execute(doc, "part_select", {{"name", std::string("Nope")}}).ok);
    CHECK(reg.execute(doc, "part_list").message.find("2. Cube (") != std::string::npos);

    // Delete; the last one stays.
    CHECK(reg.execute(doc, "part_delete").ok);
    CHECK(doc.partCount() == 2 && doc.activePart == 1 && doc.activePartInfo().name == "Helmet");
    CHECK(reg.execute(doc, "part_delete", {{"index", 0.0}}).ok);
    CHECK(doc.partCount() == 1 && doc.activePart == 0);
    CHECK(!reg.execute(doc, "part_delete").ok);

    // A new scene goes back to one Part.
    CHECK(reg.execute(doc, "part_append").ok);
    CHECK(reg.execute(doc, "new_plane", {{"resolution", 4.0}}).ok);
    CHECK(doc.partCount() == 1 && doc.activePartInfo().name == "Plane");
}

// The eye's Alt+click is Solo on that Part (the active one stays), and a drag down the eye column sets a run at once.
TEST(part_eye_solo_by_index_and_run_set) {
    Document doc;
    CommandRegistry reg;
    doc.setMesh(makeCube(4, 2.0f), "A");
    for (const char* n : {"B", "C", "D"}) {
        CHECK(reg.execute(doc, "part_append", {{"type", std::string("cube")}}).ok);
        doc.activePartInfo().name = n;
    }
    CHECK(reg.execute(doc, "part_select", {{"name", std::string("A")}}).ok);
    CHECK(reg.execute(doc, "part_visibility", {{"index", 3.0}, {"visible", false}}).ok); // D hidden before
    // Alt+click C's eye: only C; A stays the active Part. Again: what was shown before comes back (D stays hidden).
    CHECK(reg.execute(doc, "part_solo", {{"index", 2.0}}).ok);
    CHECK(doc.activePart == 0);
    CHECK(!doc.parts[0].visible && !doc.parts[1].visible && doc.parts[2].visible && !doc.parts[3].visible);
    CHECK(reg.execute(doc, "part_solo", {{"index", 1.0}}).ok); // another eye while soloed: the memory stays
    CHECK(!doc.parts[0].visible && doc.parts[1].visible && !doc.parts[2].visible);
    CHECK(reg.execute(doc, "part_solo", {{"index", 1.0}}).ok);
    CHECK(doc.parts[0].visible && doc.parts[1].visible && doc.parts[2].visible && !doc.parts[3].visible);
    CHECK(!reg.execute(doc, "part_solo", {{"index", 9.0}}).ok);

    // A drag over rows 0..2 hides them in one command; one undo brings them back.
    CHECK(reg.execute(doc, "part_visibility_set", {{"indices", std::string("0,1,2")}, {"visible", false}}).ok);
    CHECK(!doc.parts[0].visible && !doc.parts[1].visible && !doc.parts[2].visible);
    CHECK(reg.execute(doc, "part_visibility_set", {{"indices", std::string("3,2")}, {"visible", true}}).ok);
    CHECK(!doc.parts[0].visible && !doc.parts[1].visible && doc.parts[2].visible && doc.parts[3].visible);
    // Undo takes the whole run back at once, redo does it again.
    CHECK(reg.execute(doc, "undo").ok);
    CHECK(!doc.parts[0].visible && !doc.parts[1].visible && !doc.parts[2].visible && !doc.parts[3].visible);
    CHECK(reg.execute(doc, "undo").ok);
    CHECK(doc.parts[0].visible && doc.parts[1].visible && doc.parts[2].visible && !doc.parts[3].visible);
    CHECK(reg.execute(doc, "redo").ok);
    CHECK(!doc.parts[0].visible && !doc.parts[1].visible && !doc.parts[2].visible);
    CHECK(reg.execute(doc, "redo").ok);
    CHECK(doc.parts[2].visible && doc.parts[3].visible);
    CHECK(!reg.execute(doc, "part_visibility_set", {{"indices", std::string("1,7")}, {"visible", true}}).ok);
    CHECK(!doc.parts[1].visible); // a bad index changes nothing
    CHECK(!reg.execute(doc, "part_visibility_set", {{"indices", std::string("")}, {"visible", true}}).ok);
}

// Solo remembers what was shown when it began and puts exactly that back (a hidden Part stays hidden).
TEST(part_solo_restores_hidden_parts) {
    Document doc;
    CommandRegistry reg;
    doc.setMesh(makeCube(4, 2.0f), "A");
    for (const char* n : {"B", "C", "D"}) {
        CHECK(reg.execute(doc, "part_append", {{"type", std::string("cube")}}).ok);
        doc.activePartInfo().name = n;
    }
    CHECK(reg.execute(doc, "part_visibility", {{"index", 0.0}, {"visible", false}}).ok); // hide A
    CHECK(reg.execute(doc, "part_select", {{"name", std::string("B")}}).ok);
    CHECK(reg.execute(doc, "part_solo").ok);
    CHECK(!doc.parts[0].visible && doc.parts[1].visible && !doc.parts[2].visible && !doc.parts[3].visible);

    // The project keeps Solo's memory (save / load while in Solo).
    const std::string path = (std::filesystem::temp_directory_path() / "sf_solo_hidden.sfproj").string();
    std::string err;
    CHECK(saveProject(path, doc, err));
    Document back;
    CHECK(loadProject(path, back, err));
    CHECK(reg.execute(back, "part_solo").ok);
    CHECK(!back.parts[0].visible && back.parts[1].visible && back.parts[2].visible && back.parts[3].visible);
    std::filesystem::remove(path);

    // During Solo: a new Part, a rename, a delete and a selection change keep the memory.
    CHECK(reg.execute(doc, "part_select", {{"name", std::string("C")}}).ok);
    CHECK(reg.execute(doc, "part_rename", {{"to", std::string("Cee")}}).ok);
    CHECK(reg.execute(doc, "part_delete", {{"name", std::string("D")}}).ok);
    CHECK(reg.execute(doc, "part_select", {{"name", std::string("B")}}).ok);
    CHECK(reg.execute(doc, "part_solo").ok); // soloing again after the selection moved: still B alone
    CHECK(doc.partCount() == 3 && doc.parts[1].visible && !doc.parts[0].visible && !doc.parts[2].visible);
    CHECK(reg.execute(doc, "part_solo").ok);
    CHECK(!doc.parts[0].visible && doc.parts[1].visible && doc.parts[2].visible); // A still hidden
    CHECK(reg.execute(doc, "part_solo").ok); // Solo again (A still hidden); Unhide all then ends its memory
    CHECK(reg.execute(doc, "part_show_all").ok);
    CHECK(reg.execute(doc, "part_solo").ok);
    CHECK(reg.execute(doc, "part_solo").ok);
    CHECK(doc.parts[0].visible && doc.parts[1].visible && doc.parts[2].visible); // "Unhide all" ended the old memory
}

TEST(part_cube_primitive) {
    Mesh cube = makeCube(4, 2.0f);
    CHECK(cube.triangleCount() == 4u * 4u * 12u);
    CHECK(cube.vertexCount() == 6u * 4u * 4u + 2u); // welded: V - E + F = 2
    CHECK(groupCount(cube) == 6);
    bool outward = true;
    for (size_t v = 0; v < cube.vertexCount(); ++v) outward &= glm::dot(cube.normals[v], cube.positions[v]) > 0.0f;
    CHECK(outward);
    CHECK(std::abs(cube.bounds().max.x - 1.0f) < 1e-5f);
    CHECK(splitIntoParts(cube).empty()); // one closed piece
}

TEST(part_merge_and_split) {
    Mesh a = makeIcosphere(2);
    Mesh b = makeCube(3);
    for (auto& p : b.positions) p.x += 4.0f;
    b.recomputeAllNormals();
    a.ensureMask(0.75f);
    b.ensureColors(glm::vec3(0.2f, 0.4f, 0.6f));
    a.addLayer("Smile");
    a.layers[0].delta.assign(a.vertexCount(), glm::vec3(0, 0.1f, 0));
    a.setLayerWeight(0, 0.5f);

    Mesh m = mergeMeshes({&a, &b});
    CHECK(m.vertexCount() == a.vertexCount() + b.vertexCount());
    CHECK(m.triangleCount() == a.triangleCount() + b.triangleCount());
    CHECK(m.hasMask() && m.mask.front() == 0.75f && m.mask.back() == 0.0f);
    CHECK(m.hasColors() && m.colors.front() == glm::vec3(1.0f) && m.colors.back() == glm::vec3(0.2f, 0.4f, 0.6f));
    CHECK(m.layers.size() == 1 && m.layers[0].name == "Smile" && m.layers[0].delta.back() == glm::vec3(0.0f));
    CHECK(std::abs(m.positions[0].y - a.positions[0].y) < 1e-5f); // layer at 0.5 survives the merge
    CHECK(groupCount(m) == 1 + 6); // sphere's one group + the cube's six, kept apart

    auto parts = splitIntoParts(m);
    CHECK(parts.size() == 2 && parts[0].triangleCount() == a.triangleCount() && parts[1].triangleCount() == b.triangleCount());
    auto groups = splitByFaceGroups(m);
    CHECK(groups.size() == 7 && groups[0].triangleCount() == a.triangleCount());
    CHECK(groups[0].layers.size() == 1 && groups[0].hasMask());
}

TEST(part_merge_split_commands) {
    Document doc;
    CommandRegistry reg;
    CHECK(reg.execute(doc, "new_sphere", {{"subdivisions", 2.0}}).ok);
    const size_t sphereTris = doc.mesh.triangleCount();
    CHECK(reg.execute(doc, "part_append", {{"type", std::string("cube")}}).ok);
    const size_t cubeTris = doc.mesh.triangleCount();
    CHECK(reg.execute(doc, "part_append", {{"type", std::string("sphere")}}).ok);
    CHECK(reg.execute(doc, "part_visibility", {{"visible", false}}).ok); // hide the last one

    // Exporters see only what's visible.
    CHECK(mergedVisibleMesh(doc).triangleCount() == sphereTris + cubeTris);

    CHECK(reg.execute(doc, "part_merge_visible").ok);
    CHECK(doc.partCount() == 2 && doc.activePart == 0 && doc.activePartInfo().name == "Merged");
    CHECK(doc.mesh.triangleCount() == sphereTris + cubeTris);
    CHECK(!doc.parts[1].visible); // the hidden one is untouched
    CHECK(!doc.undo.canUndo());

    CHECK(reg.execute(doc, "part_split_parts").ok);
    CHECK(doc.partCount() == 3 && doc.parts[0].name == "Merged 1" && doc.parts[1].name == "Merged 2");
    CHECK(doc.activePart == 0 && doc.mesh.triangleCount() == cubeTris); // largest piece first

    // Merge down, then split by groups gives the pieces back (cube has 6 groups).
    CHECK(reg.execute(doc, "part_merge_down").ok);
    CHECK(doc.partCount() == 2 && doc.mesh.triangleCount() == sphereTris + cubeTris);
    CHECK(reg.execute(doc, "part_split_groups").ok);
    CHECK(doc.partCount() == 1 + 7);
    CHECK(!reg.execute(doc, "part_split_parts").ok); // a cube side is one piece

    // Duplicate sits right below the original and is independent.
    CHECK(reg.execute(doc, "part_select", {{"index", 0.0}}).ok);
    CHECK(reg.execute(doc, "part_duplicate").ok);
    CHECK(doc.activePart == 1 && doc.parts[1].name == doc.parts[0].name + ".01");
    CHECK(reg.execute(doc, "mask_all").ok);
    CHECK(!doc.partMesh(0).hasMask());
}

TEST(part_split_keeps_look) { // Split Groups / Split Parts: every piece keeps the Part's glass and shading
    Document doc;
    CommandRegistry reg;
    CHECK(reg.execute(doc, "new_sphere", {{"subdivisions", 2.0}}).ok);
    CHECK(reg.execute(doc, "part_append", {{"type", std::string("cube")}}).ok);
    CHECK(reg.execute(doc, "part_glass", {{"preset", std::string("diamond")}}).ok);
    doc.activePartInfo().shading = Shading::Flat;
    const float ior = doc.activePartInfo().glass.ior;
    CHECK(doc.activePartInfo().glass.active());
    CHECK(reg.execute(doc, "part_split_groups").ok);
    CHECK(doc.partCount() == 1 + 6);
    CHECK(!doc.parts[0].glass.active() && doc.parts[0].shading == Shading::Default); // (the Part beside it is untouched)
    for (int i = 1; i < doc.partCount(); ++i) {
        CHECK(doc.parts[size_t(i)].glass.active() && doc.parts[size_t(i)].glass.ior == ior);
        CHECK(doc.parts[size_t(i)].shading == Shading::Flat);
    }
    // Split Parts: two cube sides merged into one glass Part come apart as two glass pieces.
    CHECK(reg.execute(doc, "part_select", {{"index", 1.0}}).ok);
    CHECK(reg.execute(doc, "part_merge_down").ok);
    CHECK(doc.partCount() == 6 && doc.activePart == 1 && doc.parts[1].glass.active());
    CHECK(reg.execute(doc, "part_split_parts").ok);
    CHECK(doc.partCount() == 7);
    CHECK(doc.parts[1].glass.active() && doc.parts[2].glass.active() && doc.parts[1].shading == Shading::Flat);
}

TEST(part_duplicate_numbered) { // Discord ask: "Head.01, Head.02", never "copy copy"
    Document doc;
    CommandRegistry reg;
    CHECK(reg.execute(doc, "new_sphere", {{"subdivisions", 2.0}}).ok);
    CHECK(reg.execute(doc, "part_rename", {{"to", std::string("Head")}}).ok);
    CHECK(reg.execute(doc, "part_duplicate").ok);
    CHECK(doc.parts[1].name == "Head.01");
    // The copy's copy counts from the base, not "Head.01.01".
    CHECK(reg.execute(doc, "part_duplicate").ok);
    CHECK(doc.activePart == 2 && doc.parts[2].name == "Head.02");
    // The original again: the next free number, right under it.
    CHECK(reg.execute(doc, "part_duplicate", {{"index", 0.0}}).ok);
    CHECK(doc.activePart == 1 && doc.parts[1].name == "Head.03");
    // A number freed by a delete is used again before a new one.
    CHECK(reg.execute(doc, "part_delete", {{"name", std::string("Head.02")}}).ok);
    CHECK(reg.execute(doc, "part_duplicate", {{"name", std::string("Head")}}).ok);
    CHECK(doc.parts[1].name == "Head.02");
    CHECK(doc.duplicatePartName("Head.99") == "Head.04"); // (a numbered source counts from its base)
    CHECK(doc.duplicatePartName("v1.2") == "v1.2.01");   // one digit after the dot is part of the name
    CHECK(doc.duplicatePartName("Mk.II") == "Mk.II.01");
    CHECK(doc.duplicatePartName(".01") == "Part.01");
    // A wider number (a Blender-style "Cube.001") keeps its width.
    doc.addPart(Mesh(), "Cube.001", false);
    CHECK(doc.duplicatePartName("Cube.001") == "Cube.002");
    // Past 99 the number just grows.
    Document many;
    CHECK(many.duplicatePartName("Eye") == "Eye.01");
    for (int n = 1; n <= 99; ++n) many.addPart(Mesh(), "Eye." + std::string(n < 10 ? "0" : "") + std::to_string(n), false);
    CHECK(many.duplicatePartName("Eye") == "Eye.100");
}

TEST(part_append_file) {
    Document doc;
    CommandRegistry reg;
    CHECK(reg.execute(doc, "new_sphere", {{"subdivisions", 2.0}}).ok);
    const std::string path = tempPath("sf_part_eye.obj");
    std::string err;
    CHECK(saveObj(path, makeIcosphere(1, 0.2f), err));
    CHECK(reg.execute(doc, "part_append", {{"path", path}}).ok);
    CHECK(doc.partCount() == 2 && doc.activePartInfo().name == "sf_part_eye");
    CHECK(doc.mesh.triangleCount() == makeIcosphere(1).triangleCount());
    CHECK(!reg.execute(doc, "part_append", {{"path", tempPath("sf_missing.obj")}}).ok);
    CHECK(!reg.execute(doc, "part_append", {{"type", std::string("teapot")}}).ok);
    std::filesystem::remove(path);
}

TEST(part_folders) {
    // #96: folders group Parts in the list; hide, show and move them together.
    Document doc;
    CommandRegistry reg;
    CHECK(reg.execute(doc, "new_sphere", {{"subdivisions", 2.0}}).ok);
    CHECK(reg.execute(doc, "part_rename", {{"to", std::string("Head")}}).ok);
    for (const char* name : {"Eye L", "Body", "Eye R"}) {
        CHECK(reg.execute(doc, "part_append", {{"type", std::string("sphere")}}).ok);
        CHECK(reg.execute(doc, "part_rename", {{"to", std::string(name)}}).ok);
    }
    doc.markClean();
    // A new folder takes the active Part (Eye R); a Part joining it goes right below the folder's last Part.
    CommandResult r = reg.execute(doc, "part_folder_new", {{"folder", std::string("Eyes")}});
    CHECK(r.ok && doc.partFolders.size() == 1 && doc.partFolders[0].name == "Eyes");
    CHECK(doc.activePartInfo().name == "Eye R" && doc.activePartInfo().folder == doc.partFolders[0].id);
    CHECK(doc.dirty());
    CHECK(reg.execute(doc, "part_set_folder", {{"name", std::string("Eye L")}, {"folder", std::string("Eyes")}}).ok);
    CHECK(doc.parts[0].name == "Head" && doc.parts[1].name == "Body" && doc.parts[2].name == "Eye R" &&
          doc.parts[3].name == "Eye L");
    CHECK(doc.activePartInfo().name == "Eye R"); // the active Part follows the move
    CHECK(!reg.execute(doc, "part_set_folder", {{"index", 0.0}, {"folder", std::string("Nope")}}).ok);
    // Names stay unique.
    CHECK(reg.execute(doc, "part_folder_new", {{"folder", std::string("Eyes")}, {"empty", true}}).ok);
    CHECK(doc.partFolders.size() == 2 && doc.partFolders[1].name == "Eyes 2");
    CHECK(reg.execute(doc, "part_folder_rename", {{"folder", std::string("Eyes 2")}, {"to", std::string("Props")}}).ok);
    CHECK(doc.partFolders[1].name == "Props");
    CHECK(reg.execute(doc, "part_list").message.find("Eye L (") != std::string::npos);
    CHECK(reg.execute(doc, "part_list").message.find("in Eyes") != std::string::npos);
    CHECK(reg.execute(doc, "part_list").message.find("Folder Eyes (2 Parts)") != std::string::npos);

    // Hide and show the whole folder.
    CHECK(reg.execute(doc, "part_folder_visibility", {{"folder", std::string("Eyes")}}).ok);
    CHECK(!doc.parts[2].visible && !doc.parts[3].visible && doc.parts[0].visible && doc.parts[1].visible);
    CHECK(reg.execute(doc, "part_folder_visibility", {{"folder", std::string("Eyes")}}).ok);
    CHECK(doc.parts[2].visible && doc.parts[3].visible);
    CHECK(!reg.execute(doc, "part_folder_visibility", {{"folder", std::string("Props")}}).ok); // empty
    CHECK(reg.execute(doc, "part_folder_collapse", {{"folder", std::string("Eyes")}}).ok && doc.partFolders[0].collapsed);

    // transform folder=true moves the folder's visible Parts, nothing else.
    const glm::vec3 head = doc.partMesh(0).bounds().center(), eyeL = doc.partMesh(3).bounds().center();
    const glm::vec3 eyeR = doc.mesh.bounds().center();
    r = reg.execute(doc, "transform", {{"translate", std::string("0,1,0")}, {"folder", true}});
    CHECK(r.ok && r.message.find("in 2 Parts") != std::string::npos);
    CHECK(std::abs(doc.mesh.bounds().center().y - eyeR.y - 1.0f) < 1e-4f);
    CHECK(std::abs(doc.partMesh(3).bounds().center().y - eyeL.y - 1.0f) < 1e-4f);
    CHECK(glm::length(doc.partMesh(0).bounds().center() - head) < 1e-6f);

    // Duplicates and split pieces stay in the folder; out of it, and removing the folder keeps the Parts.
    CHECK(reg.execute(doc, "part_duplicate").ok && doc.activePartInfo().folder == doc.partFolders[0].id);
    CHECK(reg.execute(doc, "part_set_folder", {{"folder", std::string()}}).ok && doc.activePartInfo().folder == 0);
    CHECK(reg.execute(doc, "part_folder_delete", {{"folder", std::string("Eyes")}}).ok);
    CHECK(doc.partFolders.size() == 1 && doc.partCount() == 5);
    for (const Part& s : doc.parts) CHECK(s.folder == 0);
    // A new scene has no folders.
    CHECK(reg.execute(doc, "new_sphere").ok && doc.partFolders.empty());
}

TEST(part_reorder_drag) {
    // Drag-reorder: a Part lands above or below another and joins its folder; one undo step, redo puts it back.
    Document doc;
    CommandRegistry reg;
    CHECK(reg.execute(doc, "new_sphere", {{"subdivisions", 2.0}}).ok);
    CHECK(reg.execute(doc, "part_rename", {{"to", std::string("A")}}).ok);
    for (const char* name : {"B", "C", "D"}) {
        CHECK(reg.execute(doc, "part_append", {{"type", std::string("sphere")}}).ok);
        CHECK(reg.execute(doc, "part_rename", {{"to", std::string(name)}}).ok);
    }
    auto order = [&] {
        std::string s;
        for (const Part& p : doc.parts) s += p.name;
        return s;
    };
    CHECK(order() == "ABCD" && doc.activePartInfo().name == "D");
    CHECK(reg.execute(doc, "part_reorder", {{"index", 2.0}, {"target", 0.0}}).ok); // C above A
    CHECK(order() == "CABD" && doc.activePartInfo().name == "D");
    CHECK(reg.execute(doc, "part_reorder", {{"index", 0.0}, {"target", 3.0}, {"below", true}}).ok); // C below D
    CHECK(order() == "ABDC");
    CHECK(!reg.execute(doc, "part_reorder", {{"index", 3.0}, {"target", 2.0}, {"below", true}}).ok); // already there
    CHECK(!reg.execute(doc, "part_reorder", {{"index", 0.0}, {"target", 9.0}}).ok);
    CHECK(reg.execute(doc, "undo").ok && order() == "CABD");
    CHECK(reg.execute(doc, "redo").ok && order() == "ABDC");
    CHECK(doc.activePartInfo().name == "D");
    // Into a folder: dropped beside a member it joins; undo takes it out again.
    CHECK(reg.execute(doc, "part_folder_new", {{"folder", std::string("F")}}).ok); // D
    CHECK(reg.execute(doc, "part_reorder", {{"name", std::string("A")}, {"target", 2.0}, {"below", true}}).ok);
    CHECK(order() == "BDAC" && doc.parts[2].folder == doc.partFolders[0].id && doc.parts[3].folder == 0);
    CHECK(reg.execute(doc, "part_reorder", {{"name", std::string("D")}, {"target", 3.0}}).ok); // beside C: out of F
    CHECK(doc.parts[doc.findPart("D")].folder == 0);
    CHECK(reg.execute(doc, "undo").ok && doc.parts[doc.findPart("D")].folder == doc.partFolders[0].id);
    CHECK(reg.execute(doc, "undo").ok && order() == "ABDC" && doc.parts[doc.findPart("A")].folder == 0);
}

TEST(part_reorder_several) {
    // Shift+click a range, drag it: the Parts keep their order, land together beside the target and join its folder, one undo step.
    Document doc;
    CommandRegistry reg;
    CHECK(reg.execute(doc, "new_sphere", {{"subdivisions", 2.0}}).ok);
    CHECK(reg.execute(doc, "part_rename", {{"to", std::string("A")}}).ok);
    for (const char* name : {"B", "C", "D", "E", "F"}) {
        CHECK(reg.execute(doc, "part_append", {{"type", std::string("sphere")}}).ok);
        CHECK(reg.execute(doc, "part_rename", {{"to", std::string(name)}}).ok);
    }
    auto order = [&] {
        std::string s;
        for (const Part& p : doc.parts) s += p.name;
        return s;
    };
    CHECK(order() == "ABCDEF" && doc.activePartInfo().name == "F");
    const size_t undoBefore = doc.partUndo(doc.activePart).undoCount();
    // B, C, D (a range) below E: one step, in order; the active Part stays the active one.
    CHECK(reg.execute(doc, "part_reorder", {{"indices", std::string("1,2,3")}, {"target", 4.0}, {"below", true}}).ok);
    CHECK(order() == "AEBCDF" && doc.activePartInfo().name == "F");
    CHECK(doc.partUndo(doc.activePart).undoCount() == undoBefore + 1);
    CHECK(reg.execute(doc, "undo").ok && order() == "ABCDEF");
    CHECK(reg.execute(doc, "redo").ok && order() == "AEBCDF");
    CHECK(reg.execute(doc, "undo").ok && order() == "ABCDEF");
    // Scattered picks (Ctrl+click) come together, in list order, whatever order they are named.
    CHECK(reg.execute(doc, "part_reorder", {{"indices", std::string("4,0,2")}, {"target", 5.0}, {"below", true}}).ok);
    CHECK(order() == "BDFACE");
    CHECK(reg.execute(doc, "undo").ok && order() == "ABCDEF");
    // Beside one of themselves, or already there: nothing happens (and no undo step).
    CHECK(!reg.execute(doc, "part_reorder", {{"indices", std::string("1,2")}, {"target", 2.0}}).ok);
    CHECK(!reg.execute(doc, "part_reorder", {{"indices", std::string("1,2")}, {"target", 3.0}}).ok);
    CHECK(!reg.execute(doc, "part_reorder", {{"indices", std::string("1,x")}, {"target", 3.0}}).ok);
    CHECK(!reg.execute(doc, "part_reorder", {{"indices", std::string("1,9")}, {"target", 3.0}}).ok);
    CHECK(order() == "ABCDEF");
    // A folder: dropped beside one of its members they all join it; undo takes them all out again in one step.
    CHECK(reg.execute(doc, "part_folder_new", {{"folder", std::string("F1")}, {"index", 5.0}}).ok);
    CHECK(reg.execute(doc, "part_reorder", {{"indices", std::string("0,1")}, {"target", 5.0}}).ok);
    CHECK(order() == "CDEABF");
    const uint32_t f1 = doc.partFolders[0].id;
    CHECK(doc.parts[3].folder == f1 && doc.parts[4].folder == f1 && doc.parts[5].folder == f1 && doc.parts[2].folder == 0);
    CHECK(reg.execute(doc, "undo").ok && order() == "ABCDEF" && doc.parts[0].folder == 0 && doc.parts[1].folder == 0);
}

TEST(part_set_folder_several) {
    // Move to Folder for the whole selection: one undo step (and a single Part's move is undoable too).
    Document doc;
    CommandRegistry reg;
    CHECK(reg.execute(doc, "new_sphere", {{"subdivisions", 2.0}}).ok);
    CHECK(reg.execute(doc, "part_rename", {{"to", std::string("A")}}).ok);
    for (const char* name : {"B", "C", "D"}) {
        CHECK(reg.execute(doc, "part_append", {{"type", std::string("sphere")}}).ok);
        CHECK(reg.execute(doc, "part_rename", {{"to", std::string(name)}}).ok);
    }
    auto order = [&] {
        std::string s;
        for (const Part& p : doc.parts) s += p.name;
        return s;
    };
    CHECK(reg.execute(doc, "part_folder_new", {{"folder", std::string("Box")}, {"empty", true}}).ok);
    CHECK(reg.execute(doc, "part_set_folder", {{"indices", std::string("0,2")}, {"folder", std::string("Box")}}).ok);
    const uint32_t box = doc.partFolders[0].id;
    CHECK(doc.parts[doc.findPart("A")].folder == box && doc.parts[doc.findPart("C")].folder == box);
    CHECK(doc.parts[doc.findPart("B")].folder == 0 && doc.parts[doc.findPart("D")].folder == 0);
    CHECK(doc.findPart("C") == doc.findPart("A") + 1); // the folder's Parts stay together, in order
    CHECK(reg.execute(doc, "undo").ok);
    for (const Part& p : doc.parts) CHECK(p.folder == 0);
    CHECK(order() == "ABCD");
    CHECK(reg.execute(doc, "redo").ok && doc.parts[doc.findPart("A")].folder == box);
    // Out of the folder again, as one step.
    CHECK(reg.execute(doc, "part_set_folder", {{"indices", std::string("0,1")}, {"folder", std::string()}}).ok);
    for (const Part& p : doc.parts) CHECK(p.folder == 0);
    CHECK(reg.execute(doc, "undo").ok && doc.parts[doc.findPart("A")].folder == box && doc.parts[doc.findPart("C")].folder == box);
    CHECK(!reg.execute(doc, "part_set_folder", {{"indices", std::string("0,2")}, {"folder", std::string("Nope")}}).ok);
}

TEST(list_auto_scroll_speed) {
    // The Parts list scrolls by itself while a row is dragged near its top or bottom edge: nothing away from the edge,
    // faster the closer the pointer is to it, the most at and past it.
    const float edge = 40.0f;
    CHECK(sf::listAutoScrollSpeed(edge + 1.0f, edge) == 0.0f);
    CHECK(sf::listAutoScrollSpeed(edge, edge) == 0.0f);
    CHECK(sf::listAutoScrollSpeed(1000.0f, edge) == 0.0f);
    float last = 0.0f;
    for (float inside = edge - 1.0f; inside >= 0.0f; inside -= 4.0f) {
        const float v = sf::listAutoScrollSpeed(inside, edge);
        CHECK(v > 0.0f && v >= last); // grows toward the edge
        last = v;
    }
    CHECK(sf::listAutoScrollSpeed(0.0f, edge) == sf::listAutoScrollSpeed(-300.0f, edge)); // past the edge: the top speed
    CHECK(sf::listAutoScrollSpeed(edge * 0.5f, edge) < sf::listAutoScrollSpeed(0.0f, edge));
    CHECK(sf::listAutoScrollSpeed(0.0f, 0.0f) == 0.0f);
}

namespace {
// Three spheres in one mesh: one on the +X side, its mirror image on the -X side, and one in the middle (its own mirror image).
Mesh mirroredTwinsMesh() {
    Mesh centre = makeIcosphere(1, 0.5f), right = makeIcosphere(1, 0.5f), left = makeIcosphere(1, 0.5f);
    for (glm::vec3& p : right.positions) p.x += 1.5f;
    for (glm::vec3& p : left.positions) p.x -= 1.5f;
    return mergeMeshes({&centre, &right, &left});
}
} // namespace

TEST(part_split_keeps_mirrored_twins) {
    // Split parts / masked: a piece and its mirror image across a plane through the origin stay in one Part (default); off splits
    // every piece apart. A cap on a single sphere is not a twin (the far side of one piece).
    {
        Document doc;
        CommandRegistry reg;
        doc.setMesh(mirroredTwinsMesh(), "Twins");
        const size_t one = makeIcosphere(1, 0.5f).triangleCount();
        CHECK(reg.execute(doc, "part_split_parts", {{"keep_mirrored", false}}).ok);
        CHECK(doc.partCount() == 3);
        for (int i = 0; i < 3; ++i) CHECK(doc.partMesh(i).triangleCount() == one);
    }
    {
        Document doc;
        CommandRegistry reg;
        doc.setMesh(mirroredTwinsMesh(), "Twins");
        const size_t one = makeIcosphere(1, 0.5f).triangleCount();
        const CommandResult r = reg.execute(doc, "part_split_parts");
        CHECK(r.ok && doc.partCount() == 2);
        CHECK(r.message.find("1 mirrored pair") != std::string::npos);
        size_t pair = 0, single = 0;
        for (int i = 0; i < doc.partCount(); ++i) {
            pair += doc.partMesh(i).triangleCount() == 2 * one;
            single += doc.partMesh(i).triangleCount() == one;
        }
        CHECK(pair == 1 && single == 1);
    }
    {   // Split masked: the right sphere is masked, the left one comes along.
        const size_t one = makeIcosphere(1, 0.5f).triangleCount();
        for (const bool together : {true, false}) {
            Document doc;
            CommandRegistry reg;
            doc.setMesh(mirroredTwinsMesh(), "Twins");
            doc.mesh.mask.assign(doc.mesh.positions.size(), 0.0f);
            for (size_t v = 0; v < doc.mesh.positions.size(); ++v) doc.mesh.mask[v] = doc.mesh.positions[v].x > 0.5f ? 1.0f : 0.0f;
            CHECK(reg.execute(doc, "part_split_masked", {{"keep_mirrored", together}}).ok);
            CHECK(doc.partCount() == 2);
            CHECK(doc.partMesh(1).triangleCount() == (together ? 2 * one : one));
            CHECK(reg.execute(doc, "undo").ok && doc.partCount() == 1 && doc.mesh.triangleCount() == 3 * one);
        }
    }
    {   // One sphere, a cap masked: its mirror image is the same piece, so nothing is added.
        Document doc;
        CommandRegistry reg;
        doc.setMesh(makeIcosphere(3, 1.0f), "Ball");
        doc.mesh.mask.assign(doc.mesh.positions.size(), 0.0f);
        size_t masked = 0;
        for (size_t v = 0; v < doc.mesh.positions.size(); ++v)
            if (doc.mesh.positions[v].x > 0.7f) doc.mesh.mask[v] = 1.0f, ++masked;
        CHECK(masked > 0);
        const size_t total = doc.mesh.triangleCount();
        CHECK(reg.execute(doc, "part_split_masked").ok && doc.partCount() == 2);
        CHECK(doc.partMesh(1).triangleCount() > 0 && doc.partMesh(1).triangleCount() < total / 4);
    }
}

TEST(merge_overlap_hint) {
    // Two Parts that nearly coincide are noticed (Merge's hint), a Part standing apart is not; Nudge apart moves the coinciding
    // surface off the other so the merged surfaces no longer sit in one place.
    Document doc;
    CommandRegistry reg;
    CHECK(reg.execute(doc, "new_sphere", {{"subdivisions", 3.0}}).ok);
    CHECK(reg.execute(doc, "part_duplicate").ok && doc.partCount() == 2);
    CHECK(partsOverlapFraction(doc, 0, 1) > 0.9f);
    {
        Mesh far = doc.partMesh(1);
        for (glm::vec3& p : far.positions) p.x += 5.0f;
        CHECK(surfaceOverlapFraction(far, doc.partMesh(0), 0.002f) == 0.0f);
        CHECK(surfaceOverlapFraction(doc.partMesh(0), doc.partMesh(1), 0.002f) > 0.99f);
        // A sphere half sunk into another touches along a ring only: not a near-coincidence.
        Mesh side = makeIcosphere(3, 0.5f);
        for (glm::vec3& p : side.positions) p.x += 1.2f;
        CHECK(surfaceOverlapFraction(side, doc.partMesh(0), 0.002f) < 0.05f);
        // Nudge: every coinciding vertex moves off its surface.
        Mesh copy = doc.partMesh(1);
        const Mesh& base = doc.partMesh(0);
        const size_t moved = nudgeApart(copy, base, 0.002f * 2.0f, 0.004f * 2.0f);
        CHECK(moved == copy.positions.size());
        CHECK(surfaceOverlapFraction(copy, base, 0.002f) < 0.05f);
    }
    // Merge down with overlap=nudge: the merged mesh has both spheres, and no vertex of the second sits on the first.
    const size_t both = doc.partMesh(0).triangleCount() + doc.partMesh(1).triangleCount();
    doc.selectPart(0);
    const CommandResult r = reg.execute(doc, "part_merge_down", {{"overlap", std::string("nudge")}});
    CHECK(r.ok && doc.partCount() == 1 && doc.mesh.triangleCount() == both);
    CHECK(r.message.find("nudged") != std::string::npos);
}

TEST(part_split_by_selection) {
    // Split Hidden / Masked / Unmasked (foirgairwolf on Discord): the triangles leave for a new Part below, one undo
    // step.
    Document doc;
    CommandRegistry reg;
    CHECK(reg.execute(doc, "new_sphere", {{"subdivisions", 3.0}}).ok);
    const size_t total = doc.mesh.triangleCount();
    CHECK(!reg.execute(doc, "part_split_masked").ok);   // nothing masked
    CHECK(!reg.execute(doc, "part_split_unmasked").ok); // everything unmasked: nothing would stay
    CHECK(!reg.execute(doc, "part_split_hidden").ok);
    doc.mesh.mask.assign(doc.mesh.vertexCount(), 0.0f);
    for (size_t v = 0; v < doc.mesh.vertexCount(); ++v) doc.mesh.mask[v] = doc.mesh.positions[v].x > 0.0f ? 1.0f : 0.0f;
    doc.mesh.colors.assign(doc.mesh.vertexCount(), glm::vec3(0.2f, 0.4f, 0.6f));
    size_t masked = 0;
    trianglesIn(doc.mesh, TriangleSet::Masked, &masked);
    CHECK(masked > 0 && masked < total);
    CHECK(reg.execute(doc, "part_split_masked").ok);
    CHECK(doc.partCount() == 2 && doc.activePart == 0);
    CHECK(doc.mesh.triangleCount() == total - masked);
    CHECK(doc.partMesh(1).triangleCount() == masked && !doc.partMesh(1).hasMask()); // the new Part starts unmasked
    CHECK(doc.partMesh(1).hasColors() && doc.partMesh(1).colors[0] == glm::vec3(0.2f, 0.4f, 0.6f));
    CHECK(doc.parts[1].name == doc.parts[0].name + " masked");
    // One undo brings the source back whole and takes the new Part away; redo does both again.
    CHECK(reg.execute(doc, "undo").ok);
    CHECK(doc.partCount() == 1 && doc.mesh.triangleCount() == total);
    CHECK(reg.execute(doc, "redo").ok);
    CHECK(doc.partCount() == 2 && doc.mesh.triangleCount() == total - masked && doc.partMesh(1).triangleCount() == masked);
    CHECK(reg.execute(doc, "undo").ok);

    // Unmasked: the masked side stays.
    CHECK(reg.execute(doc, "part_split_unmasked").ok);
    CHECK(doc.mesh.triangleCount() == masked && doc.partMesh(1).triangleCount() == total - masked);
    CHECK(reg.execute(doc, "undo").ok);

    // Hidden: the new Part shows them.
    doc.mesh.hidden.assign(total, uint8_t(0));
    for (size_t t = 0; t < total / 4; ++t) doc.mesh.hidden[t] = 1;
    CHECK(reg.execute(doc, "part_split_hidden").ok);
    CHECK(doc.partMesh(1).triangleCount() == total / 4 && !doc.partMesh(1).hasHidden());
    CHECK(doc.mesh.triangleCount() == total - total / 4 && !doc.mesh.hasHidden());
    CHECK(reg.execute(doc, "undo").ok);
    CHECK(doc.partCount() == 1 && doc.mesh.triangleCount() == total);

    // Delete Masked: the mirror of Remove Hidden.
    CHECK(reg.execute(doc, "delete_masked").ok);
    CHECK(doc.mesh.triangleCount() == total - masked);
    CHECK(reg.execute(doc, "undo").ok && doc.mesh.triangleCount() == total);
    doc.mesh.mask.assign(doc.mesh.vertexCount(), 1.0f);
    CHECK(!reg.execute(doc, "delete_masked").ok); // everything masked
    CHECK(!reg.execute(doc, "part_split_masked").ok);
}

TEST(part_split_keep_original) {
    // Keep original (_tfx on Discord): keep=true copies the triangles into the new Part; the source stays untouched,
    // mask, levels and all; one undo takes the copy away.
    Document doc;
    CommandRegistry reg;
    CHECK(reg.execute(doc, "new_sphere", {{"subdivisions", 2.0}}).ok);
    CHECK(reg.execute(doc, "subdiv_divide").ok);
    const int levels = subdivLevelCount(doc.mesh);
    CHECK(levels == 2);
    const size_t total = doc.mesh.triangleCount();
    doc.mesh.mask.assign(doc.mesh.vertexCount(), 0.0f);
    for (size_t v = 0; v < doc.mesh.vertexCount(); ++v) doc.mesh.mask[v] = doc.mesh.positions[v].x > 0.0f ? 1.0f : 0.0f;
    doc.mesh.colors.assign(doc.mesh.vertexCount(), glm::vec3(0.7f, 0.1f, 0.3f));
    size_t masked = 0;
    trianglesIn(doc.mesh, TriangleSet::Masked, &masked);
    CHECK(reg.execute(doc, "part_split_masked", {{"keep", true}}).ok);
    CHECK(doc.partCount() == 2 && doc.activePart == 0);
    CHECK(doc.mesh.triangleCount() == total && doc.mesh.hasMask() && subdivLevelCount(doc.mesh) == levels);
    CHECK(doc.partMesh(1).triangleCount() == masked && !doc.partMesh(1).hasMask());
    CHECK(doc.partMesh(1).hasColors() && doc.partMesh(1).colors[0] == glm::vec3(0.7f, 0.1f, 0.3f));
    CHECK(doc.parts[1].name == doc.parts[0].name + " masked");
    CHECK(reg.execute(doc, "undo").ok);
    CHECK(doc.partCount() == 1 && doc.mesh.triangleCount() == total && doc.mesh.hasMask());
    CHECK(reg.execute(doc, "redo").ok);
    CHECK(doc.partCount() == 2 && doc.partMesh(1).triangleCount() == masked && doc.mesh.triangleCount() == total);
    CHECK(reg.execute(doc, "undo").ok);
    CHECK(reg.execute(doc, "part_split_unmasked", {{"keep", true}}).ok);
    CHECK(doc.partMesh(1).triangleCount() == total - masked && doc.mesh.triangleCount() == total);
    CHECK(reg.execute(doc, "undo").ok);
    // Everything masked: a plain split refuses (nothing would stay); keep copies it all.
    doc.mesh.mask.assign(doc.mesh.vertexCount(), 1.0f);
    CHECK(!reg.execute(doc, "part_split_masked").ok);
    CHECK(reg.execute(doc, "part_split_masked", {{"keep", true}}).ok);
    CHECK(subdivLevelCount(doc.partMesh(1)) == 0 && subdivLevelCount(doc.mesh) == levels); // cut on the copy only
    CHECK(doc.partMesh(1).triangleCount() == total && doc.mesh.triangleCount() == total);
}

TEST(part_split_linked_copy) {
    // Splitting a moved linked copy (#94): the new Part stays where the copy is, not at the shared mesh's place.
    Document doc;
    CommandRegistry reg;
    CHECK(reg.execute(doc, "new_sphere", {{"subdivisions", 3.0}}).ok);
    CHECK(reg.execute(doc, "part_duplicate_linked", {{"offset", std::string("3,0,0")}}).ok);
    const int copy = doc.activePart;
    CHECK(doc.parts[size_t(copy)].moved());
    doc.mesh.mask.assign(doc.mesh.vertexCount(), 0.0f);
    for (size_t v = 0; v < doc.mesh.vertexCount(); ++v) doc.mesh.mask[v] = doc.mesh.positions[v].x > 0.0f ? 1.0f : 0.0f;
    CHECK(reg.execute(doc, "part_split_masked").ok);
    CHECK(doc.parts[size_t(copy + 1)].transform == doc.parts[size_t(copy)].transform);
}

TEST(part_split_mask_threshold) {
    // A triangle is masked when its corners' average mask is above 0.5 (kMaskedThreshold), not at it.
    Mesh m;
    m.positions = {{0, 0, 0}, {1, 0, 0}, {0, 1, 0}, {1, 1, 0}};
    m.triangles = {{0, 1, 2}, {1, 3, 2}};
    m.mask = {0.5f, 0.5f, 0.5f, 1.0f};
    size_t n = 0;
    const auto in = trianglesIn(m, TriangleSet::Masked, &n);
    CHECK(n == 1 && in[0] == 0 && in[1] == 1);
    CHECK(trianglesIn(m, TriangleSet::Unmasked)[0] == 1);
}

// Alt+click on a Part (Discord, macOS: it often missed until the user zoomed in close): a thin Part a few points off
// the pointer still counts, near or far, and a click that wobbles a few points is still a click.
TEST(part_pick_near_thin_part) {
    Document doc;
    CommandRegistry reg;
    CHECK(reg.execute(doc, "new_sphere", {{"subdivisions", 4.0}}).ok);
    CHECK(reg.execute(doc, "part_append", {{"type", std::string("cube")}}).ok);
    doc.selectPart(0); // the sphere is the Part being sculpted; the cube becomes a thin wire (a Part's mesh, not a
                       // scaled Part transform: those are similarities)
    const float W = 800.0f, H = 800.0f;
    Camera cam;
    // A wire 2 points wide on screen at the given camera distance (a Part about as thin as a visible one gets).
    auto placeWire = [&](float z) {
        const float pxPerUnit = H / (2.0f * std::max(cam.distance - 1.6f, 0.5f) * std::tan(cam.fovY * 0.5f));
        const float half = 1.0f / pxPerUnit;
        doc.partMesh(1) = placedMesh(makeCube(2, 2.0f), glm::scale(glm::mat4(1.0f), glm::vec3(half, 0.5f, half)));
        doc.parts[1].data->bvhDirty = true;
        doc.parts[1].transform = glm::translate(glm::mat4(1.0f), glm::vec3(0.3f, 0.0f, z));
        doc.syncBvh();
    };

    for (float distance : {4.0f, 12.0f}) {
        cam.distance = distance;
        cam.aspect = W / H;
        placeWire(1.6f);
        CHECK(doc.parts[1].moved());
        const PartRayFn rayAt = [&](float x, float y, glm::vec3& o, glm::vec3& d) { cam.screenRay(x, y, W, H, o, d); };
        const glm::vec4 clip = cam.projection() * cam.view() * glm::vec4(0.3f, 0.0f, 1.6f, 1.0f);
        const float px = (clip.x / clip.w * 0.5f + 0.5f) * W, py = (0.5f - clip.y / clip.w * 0.5f) * H;
        const int sphere = pickPartAt(doc, rayAt, px + 40.0f, py, kPartPickTolerance, 0);
        CHECK(sphere == 0); // well off the wire: the sphere under the pointer
        CHECK(pickPartAt(doc, rayAt, px, py, 0.0f, 0) == 1); // dead on the wire: the exact pick finds it
        // 4 points off the wire: the exact pick sees the sphere (the active Part), the tolerant one the wire.
        RayHit hit;
        CHECK(pickPartAt(doc, rayAt, px + 4.0f, py, 0.0f, 0) == 0);
        CHECK(pickPartAt(doc, rayAt, px + 4.0f, py, kPartPickTolerance, 0, &hit) == 1);
        CHECK(hit.position.z > 1.5f);
        CHECK(pickPartAt(doc, rayAt, px - 5.0f, py + 30.0f, kPartPickTolerance, 0) == 1);
        // Behind the sphere's edge a Part is not picked through it: hide-and-seek stays honest.
        placeWire(-2.5f);
        CHECK(pickPartAt(doc, rayAt, px + 4.0f, py, kPartPickTolerance, 0) == 0);
        placeWire(1.6f);
    }

    // The press-to-release wobble that is still a click, and the drag that is not.
    CHECK(!partClickIsDrag(3.0f, 3.0f)); // 4.2 points: a trackpad click
    CHECK(!partClickIsDrag(5.0f, 0.0f));
    CHECK(partClickIsDrag(6.0f, 0.0f));
    CHECK(partClickIsDrag(4.5f, 4.5f));
}

// C (pick colour) picks from the nearest visible Part under the pointer, not only the active one (Discord, macOS 0.13.1:
// "it used to pick from everything"), and every miss says why.
TEST(part_pick_colour_any_visible_part) {
    Document doc;
    CommandRegistry reg;
    CHECK(reg.execute(doc, "new_sphere", {{"subdivisions", 4.0}}).ok);
    CHECK(reg.execute(doc, "part_append", {{"type", std::string("cube")}}).ok);
    CHECK(doc.activePart == 1); // the cube is the active Part, and unpainted
    const glm::vec3 red(1.0f, 0.0f, 0.0f), base(0.62f, 0.58f, 0.53f);
    paintFill(doc.partMesh(0), red); // the inactive sphere is painted
    doc.syncBvh();
    const glm::vec3 sphereC = doc.partMesh(0).bounds().center(), cubeC = doc.mesh.bounds().center();
    // A camera looking down -z at a scene point (x, y): "screen" coordinates here are the scene's x and y.
    const PartRayFn rayAt = [](float x, float y, glm::vec3& o, glm::vec3& d) {
        o = glm::vec3(x, y, 10.0f);
        d = glm::vec3(0.0f, 0.0f, -1.0f);
    };

    // Over the inactive, painted sphere: its colour, and the Part it came from.
    PartColorPick p = pickPartColor(doc, rayAt, sphereC.x, sphereC.y, base);
    CHECK(p.part == 0 && p.from == PartColorPick::From::VertexPaint);
    CHECK(glm::distance(p.colour, red) < 1e-3f);
    // Over the active, unpainted cube: the colour the view shows it in.
    p = pickPartColor(doc, rayAt, cubeC.x, cubeC.y, base);
    CHECK(p.part == 1 && p.from == PartColorPick::From::Base && p.colour == base);

    // Off the model: nothing, with a message.
    p = pickPartColor(doc, rayAt, 50.0f, 50.0f, base);
    CHECK(p.part < 0 && p.from == PartColorPick::From::None && p.message.find("visible Part") != std::string::npos);

    // A hidden Part is not picked, and the message says it is hidden.
    doc.parts[0].visible = false;
    p = pickPartColor(doc, rayAt, sphereC.x, sphereC.y, base);
    CHECK(p.part < 0 && p.message.find("hidden") != std::string::npos);
    doc.parts[0].visible = true;

    // A Part moved on its own (a linked copy's transform) still gives its own colour.
    doc.parts[0].transform = glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, 5.0f, 0.0f));
    p = pickPartColor(doc, rayAt, sphereC.x, sphereC.y + 5.0f, base);
    CHECK(p.part == 0 && glm::distance(p.colour, red) < 1e-3f);
    doc.parts[0].transform = glm::mat4(1.0f);

    // The nearest Part wins: a painted sphere behind the cube is not picked through it.
    doc.parts[0].transform = glm::translate(glm::mat4(1.0f), cubeC - sphereC - glm::vec3(0.0f, 0.0f, 20.0f));
    p = pickPartColor(doc, rayAt, cubeC.x, cubeC.y, base);
    CHECK(p.part == 1 && p.colour == base);
}

// A Part inside another (an eyeball in its socket): the point is inside a Part only when its closed surface wraps it
// (Frame Part says so when the camera ends up there). Negative controls: outside, inside an open mesh, hidden Part.
TEST(part_enclosing_finds_the_head_around_a_point) {
    Document doc;
    doc.setMesh(makeIcosphere(4, 3.5f), "Head");
    Mesh eye = makeIcosphere(3, 0.6f);
    for (auto& p : eye.positions) p += glm::vec3(0.0f, 0.0f, 2.6f);
    eye.recomputeAllNormals();
    doc.addPart(std::move(eye), "Eye");
    doc.selectPart(1);
    doc.syncBvh();
    CHECK(partEnclosing(doc, glm::vec3(0.0f, 0.0f, 0.7f), 1) == 0);   // the camera behind the eye: inside the head
    CHECK(partEnclosing(doc, glm::vec3(0.0f, 0.0f, 0.7f), 0) == -1);  // (the head itself is not "another" Part)
    CHECK(partEnclosing(doc, glm::vec3(0.0f, 0.0f, 6.0f), 1) == -1);  // in front of the face, outside both
    CHECK(partEnclosing(doc, glm::vec3(0.0f, 0.0f, 2.6f)) == 1);      // inside the eye, and the head: the innermost
    CHECK(partEnclosing(doc, glm::vec3(0.0f, 0.0f, 2.6f), 1) == 0);
    doc.parts[0].visible = false;
    CHECK(partEnclosing(doc, glm::vec3(0.0f, 0.0f, 0.7f), 1) == -1);  // Solo / hide: nothing around it any more
    doc.parts[0].visible = true;
    doc.addPart(makePlane(8, 20.0f), "Floor");                         // an open sheet wraps nothing
    doc.syncBvh();
    CHECK(partEnclosing(doc, glm::vec3(0.0f, 0.0f, 6.0f), 1) == -1);
}

// Duplicate Part for several Parts at once and for a whole folder (member requests: blocking out characters and
// assemblies): the copies sit right below their sources, keep everything the one-Part copy keeps and survive a save and
// load.
TEST(part_duplicate_several_and_folder) {
    Document doc;
    CommandRegistry reg;
    CHECK(reg.execute(doc, "new_sphere", {{"subdivisions", 1.0}}).ok);
    CHECK(reg.execute(doc, "part_rename", {{"to", std::string("Head")}}).ok);
    for (const char* name : {"EyeL", "EyeR", "Hat"}) {
        CHECK(reg.execute(doc, "part_append", {{"type", std::string("sphere")}, {"name", std::string(name)}}).ok);
    }
    CHECK(doc.partCount() == 4);
    CHECK(reg.execute(doc, "part_folder_new", {{"folder", std::string("Eyes")}, {"index", 1.0}}).ok);
    CHECK(reg.execute(doc, "part_set_folder", {{"folder", std::string("Eyes")}, {"index", 2.0}}).ok);
    CHECK(reg.execute(doc, "part_shading", {{"index", 1.0}, {"mode", std::string("flat")}}).ok);
    auto order = [&] {
        std::string s;
        for (const Part& p : doc.parts) s += p.name + ",";
        return s;
    };
    CHECK(order() == "Head,EyeL,EyeR,Hat,");

    // Several selected Parts at once: each copy right below its source, the last copy active.
    CHECK(reg.execute(doc, "part_duplicate", {{"indices", std::string("0,3")}}).ok);
    CHECK(order() == "Head,Head.01,EyeL,EyeR,Hat,Hat.01,");
    CHECK(doc.activePartInfo().name == "Hat.01");
    CHECK(!reg.execute(doc, "part_duplicate", {{"indices", std::string("0,9")}}).ok && doc.partCount() == 6);
    CHECK(reg.execute(doc, "part_delete", {{"name", std::string("Head.01")}}).ok);
    CHECK(reg.execute(doc, "part_delete", {{"name", std::string("Hat.01")}}).ok);
    CHECK(order() == "Head,EyeL,EyeR,Hat,");

    // A folder: its Parts in a new folder named after it, kept in order, below the original's; the original is untouched.
    const uint32_t eyes = doc.partFolders[0].id;
    CHECK(reg.execute(doc, "part_duplicate", {{"folder", std::string("Eyes")}}).ok);
    CHECK(doc.partFolders.size() == 2 && doc.partFolders[1].name == "Eyes 2");
    CHECK(order() == "Head,EyeL,EyeR,EyeL.01,EyeR.01,Hat,");
    const uint32_t eyes2 = doc.partFolders[1].id;
    CHECK(doc.parts[1].folder == eyes && doc.parts[2].folder == eyes);
    CHECK(doc.parts[3].folder == eyes2 && doc.parts[4].folder == eyes2 && doc.parts[5].folder == 0);
    CHECK(doc.parts[3].shading == Shading::Flat); // what the one-Part copy keeps
    CHECK(doc.parts[3].data != doc.parts[1].data); // independent meshes, not links
    CHECK(!reg.execute(doc, "part_duplicate", {{"folder", std::string("Nothing")}}).ok);

    // Save and load keep the copies and their folder.
    const std::string path = (std::filesystem::temp_directory_path() / "sf_part_duplicate_folder.sfproj").string();
    std::string err;
    CHECK(saveProject(path, doc, err));
    Document back;
    CHECK(loadProject(path, back, err));
    CHECK(back.partCount() == 6 && back.partFolders.size() == 2);
    CHECK(back.parts[3].name == "EyeL.01" && back.parts[3].folder == back.partFolders[1].id);
    std::filesystem::remove(path);
}

// Duplicate Part, several Parts and a folder are each ONE undo step (redo too): undo leaves the scene exactly as it was
// (Part count, ids, names, order, folders, the active Part); redo brings every copy back.
TEST(part_duplicate_is_one_undo_step) {
    Document doc;
    CommandRegistry reg;
    CHECK(reg.execute(doc, "new_sphere", {{"subdivisions", 1.0}}).ok);
    CHECK(reg.execute(doc, "part_rename", {{"to", std::string("Head")}}).ok);
    for (const char* name : {"EyeL", "EyeR", "Hat"})
        CHECK(reg.execute(doc, "part_append", {{"type", std::string("sphere")}, {"name", std::string(name)}}).ok);
    CHECK(reg.execute(doc, "part_folder_new", {{"folder", std::string("Eyes")}, {"index", 1.0}}).ok);
    CHECK(reg.execute(doc, "part_set_folder", {{"folder", std::string("Eyes")}, {"index", 2.0}}).ok);
    CHECK(reg.execute(doc, "part_select", {{"index", 0.0}}).ok);
    // (Part id:name:folder in list order, the folders, the active Part's id: what "exactly as before" means)
    auto scene = [&] {
        std::string s;
        for (const Part& p : doc.parts) s += std::to_string(p.id) + ":" + p.name + ":" + std::to_string(p.folder) + ",";
        s += "|";
        for (const PartFolder& f : doc.partFolders) s += std::to_string(f.id) + ":" + f.name + ",";
        return s + "|" + std::to_string(doc.activePartInfo().id);
    };
    const std::string start = scene();

    struct Case {
        const char* what;
        Args args;
        size_t parts;
    };
    const Case cases[] = {{"one Part", {{"index", 3.0}}, 5},
                          {"three Parts", {{"indices", std::string("0,2,3")}}, 7},
                          {"a folder", {{"folder", std::string("Eyes")}}, 6}};
    for (const Case& c : cases) {
        CHECK(reg.execute(doc, "part_duplicate", c.args).ok);
        CHECK(doc.parts.size() == c.parts);
        const std::string made = scene();
        CHECK(made != start);
        CHECK(reg.execute(doc, "undo").ok); // one Ctrl+Z
        CHECK(scene() == start);
        CHECK(reg.execute(doc, "redo").ok);
        CHECK(scene() == made);
        CHECK(reg.execute(doc, "undo").ok);
        CHECK(scene() == start);
    }

    // The steps stack: duplicate twice, undo twice (redo brings back the newest undone one).
    CHECK(reg.execute(doc, "part_duplicate", {{"index", 0.0}}).ok);
    const std::string one = scene();
    CHECK(reg.execute(doc, "part_duplicate", {{"folder", std::string("Eyes")}}).ok);
    const std::string two = scene();
    CHECK(reg.execute(doc, "undo").ok && scene() == one);
    CHECK(reg.execute(doc, "undo").ok && scene() == start);
    CHECK(reg.execute(doc, "redo").ok && scene() == one);
}

// The same scene, Split parts as it is by default (Keep mirrored pieces together): the two Insert twins stay in one Part.
TEST(part_split_keeps_inserted_mirrored_cubes_together) {
    Document doc;
    CommandRegistry reg;
    CHECK(reg.execute(doc, "new_sphere", {{"subdivisions", 2.0}}).ok);
    const AABB sphereBox = doc.partBounds(0);
    CHECK(reg.execute(doc, "insert_primitive", {{"type", std::string("cube")}, {"x", double(sphereBox.max.x)}, {"y", 0.0}, {"z", 0.0},
                                                {"nx", 1.0}, {"ny", 0.0}, {"nz", 0.0}, {"size", 0.4}, {"symmetry", std::string("x")},
                                                {"mask_original", true}}).ok);
    CHECK(reg.execute(doc, "part_split_unmasked").ok && doc.partCount() == 2);
    const size_t cubes = doc.partMesh(1).triangleCount();
    CHECK(reg.execute(doc, "part_select", {{"index", 1.0}}).ok);
    CHECK(reg.execute(doc, "part_split_parts").ok);
    CHECK(doc.partCount() == 2); // (the sphere, then both cubes together)
    CHECK(doc.partMesh(1).triangleCount() == cubes);
    CHECK(reg.execute(doc, "part_select", {{"index", 1.0}}).ok);
    CHECK(reg.execute(doc, "part_split_parts", {{"keep_mirrored", false}}).ok && doc.partCount() == 3); // off: apart
}

// wacom (#members, beta.1): two mirrored cubes split off a sphere, Merge Down, then a Linked Duplicate of the merged Part:
// the scene must hold exactly the triangles it had (no extra piece), whatever the Part order and symmetry.
TEST(part_merge_down_then_linked_duplicate_adds_nothing) {
    Document doc;
    CommandRegistry reg;
    CHECK(reg.execute(doc, "new_sphere", {{"subdivisions", 2.0}}).ok);
    const AABB sphereBox = doc.partBounds(0);
    CHECK(reg.execute(doc, "insert_primitive", {{"type", std::string("cube")}, {"x", double(sphereBox.max.x)}, {"y", 0.0}, {"z", 0.0},
                                                {"nx", 1.0}, {"ny", 0.0}, {"nz", 0.0}, {"size", 0.4}, {"symmetry", std::string("x")},
                                                {"mask_original", true}}).ok);
    CHECK(reg.execute(doc, "part_split_unmasked").ok);
    CHECK(doc.partCount() == 2);
    CHECK(reg.execute(doc, "part_select", {{"index", 1.0}}).ok); // (the new Part: both cubes)
    CHECK(reg.execute(doc, "part_split_parts", {{"keep_mirrored", false}}).ok); // (the pieces apart: the twins would stay together)
    const int n = doc.partCount();
    CHECK(n == 3);
    size_t total = 0;
    for (int i = 0; i < n; ++i) total += doc.partMesh(i).triangleCount();
    // Merge the two cubes (the pieces are the last two Parts).
    CHECK(reg.execute(doc, "part_select", {{"index", double(n - 2)}}).ok);
    CHECK(reg.execute(doc, "part_merge_down").ok);
    CHECK(doc.partCount() == n - 1);
    size_t after = 0;
    for (int i = 0; i < doc.partCount(); ++i) after += doc.partMesh(i).triangleCount();
    CHECK(after == total);
    const AABB mergedBox = doc.partBounds(doc.activePart);
    CHECK(reg.execute(doc, "part_duplicate_linked", {{"offset", std::string("5,0,0")}}).ok);
    CHECK(doc.partCount() == n);
    CHECK(doc.linkCount(doc.activePart) == 2);
    const AABB linkBox = doc.partBounds(doc.activePart);
    CHECK(std::abs((linkBox.max.x - linkBox.min.x) - (mergedBox.max.x - mergedBox.min.x)) < 1e-4f);
    CHECK(std::abs((linkBox.min.x - mergedBox.min.x) - 5.0f) < 1e-4f);
    CHECK(doc.partMesh(doc.activePart).triangleCount() == doc.partMesh(doc.activePart - 1).triangleCount());
}
