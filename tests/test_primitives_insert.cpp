// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
// New primitives (#31) and insert_primitive (#34).
#include "TestHarness.h"

#include "core/Commands.h"
#include "core/Document.h"
#include "core/Json.h"
#include "core/Parts.h"
#include "GeomInvariants.h"
#include "core/Primitives.h"
#include "io/GltfIO.h"
#include "io/ObjIO.h"
#include "io/PlyIO.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <map>

#include <algorithm>
#include <cmath>

using namespace sf;

TEST(primitives_closed_and_outward) {
    for (Mesh m : {makeCylinder(24), makeCone(24), makeTorus(32), makeCapsule(24), makeQuadSphere(8)}) {
        CHECK(m.vertexCount() > 0);
        double vol = 0.0;
        for (const auto& t : m.triangles)
            vol += glm::dot(glm::dvec3(m.positions[t[0]]), glm::cross(glm::dvec3(m.positions[t[1]]), glm::dvec3(m.positions[t[2]])));
        CHECK(vol > 0.0); // closed and facing outwards
        // Closed: every edge used exactly twice.
        std::map<std::pair<uint32_t, uint32_t>, int> edges;
        for (const auto& t : m.triangles)
            for (int e = 0; e < 3; ++e) {
                uint32_t a = t[e], b = t[(e + 1) % 3];
                if (a > b) std::swap(a, b);
                ++edges[{a, b}];
            }
        bool closed = true;
        for (const auto& [k, n] : edges) closed = closed && n == 2;
        CHECK(closed);
    }
}

TEST(insert_primitive_on_surface) {
    Document doc;
    CommandRegistry reg;
    CHECK(reg.execute(doc, "new_sphere", {{"subdivisions", 3.0}}).ok);
    const size_t before = doc.mesh.triangleCount();
    CommandResult r = reg.execute(doc, "insert_primitive", {{"type", std::string("cylinder")}, {"x", 1.0}, {"y", 0.0}, {"z", 0.0},
                                                             {"nx", 1.0}, {"ny", 0.0}, {"nz", 0.0}, {"size", 0.3}});
    CHECK(r.ok);
    CHECK(doc.mesh.triangleCount() > before);
    // The inserted part's axis follows the normal: it reaches out along +X.
    float maxX = 0.0f;
    for (const auto& p : doc.mesh.positions) maxX = std::max(maxX, p.x);
    CHECK(maxX > 1.1f);
    CHECK(reg.execute(doc, "undo", {}).ok);
    CHECK(doc.mesh.triangleCount() == before);
    CHECK(!reg.execute(doc, "insert_primitive", {{"type", std::string("teapot")}, {"x", 0.0}, {"y", 0.0}, {"z", 0.0}}).ok);
}

TEST(insert_primitive_mirrors_with_symmetry) {
    // #43: with symmetry on, Insert adds a mirrored copy across each plane, as one undo step.
    Document doc;
    CommandRegistry reg;
    CHECK(reg.execute(doc, "new_sphere", {{"subdivisions", 3.0}}).ok);
    const size_t before = doc.mesh.triangleCount();
    const Args at = {{"type", std::string("cone")}, {"x", 1.0}, {"y", 0.0}, {"z", 0.0},
                     {"nx", 1.0}, {"ny", 0.0}, {"nz", 0.0}, {"size", 0.3}, {"twist", 30.0}};
    CHECK(reg.execute(doc, "insert_primitive", at).ok);
    const size_t one = doc.mesh.triangleCount() - before;
    CHECK(reg.execute(doc, "undo", {}).ok);

    Args mirrored = at;
    mirrored["symmetry"] = std::string("x");
    CHECK(reg.execute(doc, "insert_primitive", mirrored).ok);
    CHECK(doc.mesh.triangleCount() == before + 2 * one);
    // The copy reaches out along -X, and is not inside out: the outermost point's normal faces away.
    size_t minI = 0, maxI = 0;
    for (size_t i = 0; i < doc.mesh.positions.size(); ++i) {
        if (doc.mesh.positions[i].x < doc.mesh.positions[minI].x) minI = i;
        if (doc.mesh.positions[i].x > doc.mesh.positions[maxI].x) maxI = i;
    }
    CHECK(doc.mesh.positions[minI].x < -1.1f);
    CHECK(std::abs(doc.mesh.positions[minI].x + doc.mesh.positions[maxI].x) < 1e-3f);
    CHECK(doc.mesh.normals[minI].x < 0.0f);
    CHECK(doc.mesh.normals[maxI].x > 0.0f);
    CHECK(reg.execute(doc, "undo", {}).ok); // one step takes both away
    CHECK(doc.mesh.triangleCount() == before);

    // Z symmetry on a point on the Z plane would copy it onto itself: only the X copy is added.
    mirrored["symmetry"] = std::string("xz");
    CHECK(reg.execute(doc, "insert_primitive", mirrored).ok);
    CHECK(doc.mesh.triangleCount() == before + 2 * one);
    CHECK(reg.execute(doc, "undo", {}).ok);
    mirrored["symmetry"] = std::string("q");
    CHECK(!reg.execute(doc, "insert_primitive", mirrored).ok);
}

TEST(insert_primitive_mask_option_masks_only_the_new_piece) {
    // A member request: Insert on the model can mask the piece, so you sculpt around it without touching it. Off (the default) the
    // mesh gets no mask at all; on, only the piece's vertices (and its mirrored copy) are masked and the sphere's stay free.
    Document doc;
    CommandRegistry reg;
    CHECK(reg.execute(doc, "new_sphere", {{"subdivisions", 3.0}}).ok);
    const size_t sphereVerts = doc.mesh.vertexCount();
    Args at = {{"type", std::string("cylinder")}, {"x", 1.0}, {"y", 0.0}, {"z", 0.0},
               {"nx", 1.0}, {"ny", 0.0}, {"nz", 0.0}, {"size", 0.3}};
    CHECK(reg.execute(doc, "insert_primitive", at).ok);
    CHECK(!doc.mesh.hasMask()); // the default: unchanged
    CHECK(reg.execute(doc, "undo", {}).ok);
    CHECK(!doc.mesh.hasMask());

    at["mask"] = true;
    CHECK(reg.execute(doc, "insert_primitive", at).ok);
    CHECK(doc.mesh.vertexCount() > sphereVerts);
    CHECK(doc.mesh.mask.size() == doc.mesh.vertexCount());
    size_t masked = 0, freeVerts = 0;
    for (size_t v = 0; v < doc.mesh.vertexCount(); ++v) {
        if (v < sphereVerts) freeVerts += doc.mesh.mask[v] == 0.0f;
        else masked += doc.mesh.mask[v] == 1.0f;
    }
    CHECK(freeVerts == sphereVerts);
    CHECK(masked == doc.mesh.vertexCount() - sphereVerts);
    CHECK(reg.execute(doc, "undo", {}).ok); // one step takes the piece and its mask away
    CHECK(doc.mesh.vertexCount() == sphereVerts);
    CHECK(!doc.mesh.hasMask());

    // Mirrored: the copy is masked too, and a mask the sphere already had is kept.
    doc.mesh.mask.assign(doc.mesh.vertexCount(), 0.0f);
    doc.mesh.mask[0] = 0.5f;
    at["symmetry"] = std::string("x");
    CHECK(reg.execute(doc, "insert_primitive", at).ok);
    CHECK(doc.mesh.mask[0] == 0.5f);
    size_t newMasked = 0;
    for (size_t v = sphereVerts; v < doc.mesh.vertexCount(); ++v) newMasked += doc.mesh.mask[v] == 1.0f;
    CHECK(newMasked == doc.mesh.vertexCount() - sphereVerts);
    CHECK(doc.mesh.vertexCount() - sphereVerts > 2); // (both pieces)
}

TEST(insert_primitive_mask_original_masks_the_model_and_leaves_the_piece_free) {
    // A member request: the opposite choice. The model that was there is masked, the new piece (and its mirrored copy) is not, so
    // it can be sculpted, split or given a face group at once. One undo takes the piece and the mask away.
    Document doc;
    CommandRegistry reg;
    CHECK(reg.execute(doc, "new_sphere", {{"subdivisions", 3.0}}).ok);
    const size_t sphereVerts = doc.mesh.vertexCount();
    Args at = {{"type", std::string("cylinder")}, {"x", 1.0}, {"y", 0.0}, {"z", 0.0},
               {"nx", 1.0}, {"ny", 0.0}, {"nz", 0.0}, {"size", 0.3}, {"mask_original", true}};
    CHECK(reg.execute(doc, "insert_primitive", at).ok);
    CHECK(doc.mesh.vertexCount() > sphereVerts);
    CHECK(doc.mesh.mask.size() == doc.mesh.vertexCount());
    size_t maskedOriginal = 0, freePiece = 0;
    for (size_t v = 0; v < doc.mesh.vertexCount(); ++v) {
        if (v < sphereVerts) maskedOriginal += doc.mesh.mask[v] == 1.0f;
        else freePiece += doc.mesh.mask[v] == 0.0f;
    }
    CHECK(maskedOriginal == sphereVerts);
    CHECK(freePiece == doc.mesh.vertexCount() - sphereVerts);
    CHECK(reg.execute(doc, "undo", {}).ok);
    CHECK(doc.mesh.vertexCount() == sphereVerts);
    CHECK(!doc.mesh.hasMask());

    // A mask the model had is replaced by a full one, and undo brings it back; a mirrored copy is free too.
    doc.mesh.mask.assign(sphereVerts, 0.0f);
    doc.mesh.mask[3] = 0.25f;
    at["symmetry"] = std::string("x");
    CHECK(reg.execute(doc, "insert_primitive", at).ok);
    size_t pieceFree = 0, originalMasked = 0;
    for (size_t v = 0; v < doc.mesh.vertexCount(); ++v) {
        if (v < sphereVerts) originalMasked += doc.mesh.mask[v] == 1.0f;
        else pieceFree += doc.mesh.mask[v] == 0.0f;
    }
    CHECK(originalMasked == sphereVerts);
    CHECK(doc.mesh.vertexCount() - sphereVerts > 2 && pieceFree == doc.mesh.vertexCount() - sphereVerts);
    CHECK(reg.execute(doc, "undo", {}).ok);
    CHECK(doc.mesh.mask.size() == sphereVerts && doc.mesh.mask[3] == 0.25f);

    // The two masks together say nothing sensible: refused, nothing changes.
    at["mask"] = true;
    CHECK(!reg.execute(doc, "insert_primitive", at).ok);
    CHECK(doc.mesh.vertexCount() == sphereVerts);

    // insert_mesh takes it too (a Part's copy).
    CHECK(reg.execute(doc, "part_append", {{"type", std::string("cube")}}).ok);
    doc.mesh.mask.assign(doc.mesh.vertexCount(), 1.0f); // (the source Part's own mask must not carry into the free piece)
    CHECK(reg.execute(doc, "part_select", {{"index", 0.0}}).ok);
    Args copy = {{"part", doc.parts[1].name}, {"x", 1.0}, {"y", 0.0}, {"z", 0.0}, {"nx", 1.0}, {"ny", 0.0}, {"nz", 0.0},
                 {"size", 0.3}, {"mask_original", true}};
    CHECK(reg.execute(doc, "insert_mesh", copy).ok);
    size_t masked = 0;
    for (size_t v = 0; v < doc.mesh.vertexCount(); ++v) masked += doc.mesh.mask[v] == 1.0f;
    CHECK(masked == sphereVerts);
}

TEST(insert_primitive_mask_original_leaves_a_levelled_part_alone) {
    // A Part with subdivision levels takes the piece as a Part of its own: no mask changes anywhere.
    Document doc;
    CommandRegistry reg;
    CHECK(reg.execute(doc, "new_sphere", {{"subdivisions", 2.0}}).ok);
    CHECK(reg.execute(doc, "subdiv_divide", {}).ok);
    const size_t parts = doc.partCount();
    CommandResult r = reg.execute(doc, "insert_primitive", {{"type", std::string("cube")}, {"x", 1.0}, {"y", 0.0}, {"z", 0.0},
                                                             {"nx", 1.0}, {"ny", 0.0}, {"nz", 0.0}, {"size", 0.3}, {"mask_original", true}});
    CHECK(r.ok);
    CHECK(size_t(doc.partCount()) == parts + 1);
    CHECK(!doc.partMesh(0).hasMask());
    CHECK(!r.placedCentre.has_value()); // (the piece is not in the active Part: nothing for the Gizmo to centre on)
}

TEST(insert_primitive_reports_the_centre_of_the_piece_not_of_its_copies) {
    // The app's Pivot on the inserted piece reads this: the middle of the first piece's box, where it was put, whatever symmetry added.
    Document doc;
    CommandRegistry reg;
    CHECK(reg.execute(doc, "new_sphere", {{"subdivisions", 3.0}}).ok);
    const size_t sphereVerts = doc.mesh.vertexCount();
    Args at = {{"type", std::string("cube")}, {"x", 1.0}, {"y", 0.2}, {"z", 0.1}, {"nx", 1.0}, {"ny", 0.0}, {"nz", 0.0}, {"size", 0.3}};
    CommandResult one = reg.execute(doc, "insert_primitive", at);
    CHECK(one.ok && one.placedCentre.has_value());
    AABB box;
    for (size_t v = sphereVerts; v < doc.mesh.vertexCount(); ++v) box.expand(doc.mesh.positions[v]);
    CHECK(glm::length(box.center() - *one.placedCentre) < 1e-4f);
    CHECK(glm::length(*one.placedCentre - glm::vec3(1.0f, 0.2f, 0.1f)) < 0.01f); // (a primitive is centred on its point)
    CHECK(reg.execute(doc, "undo", {}).ok);
    at["symmetry"] = std::string("y");
    CommandResult two = reg.execute(doc, "insert_primitive", at);
    CHECK(two.ok && two.placedCentre.has_value());
    CHECK(glm::length(*two.placedCentre - *one.placedCentre) < 1e-4f); // not the pair's middle
}

// insert_mesh (#34): your own mesh, placed like a primitive.
namespace {
size_t groupTriangles(const Mesh& m, uint32_t g) {
    size_t n = 0;
    for (uint32_t t = 0; t < m.triangleCount(); ++t) n += m.facegroupAt(t) == g;
    return n;
}
uint32_t topGroup(const Mesh& m) {
    uint32_t g = 0;
    for (uint32_t x : m.facegroups) g = std::max(g, x);
    return g;
}
} // namespace

TEST(insert_mesh_from_part) {
    Document doc;
    CommandRegistry reg;
    CHECK(reg.execute(doc, "new_sphere", {{"subdivisions", 3.0}}).ok);
    // A tall, off-centre box Part to insert: it's centred and scaled so its largest side is `size`.
    CHECK(reg.execute(doc, "part_append", {{"type", std::string("cube")}, {"name", std::string("Stud")}}).ok);
    for (auto& p : doc.mesh.positions) p = glm::vec3(p.x, p.y * 4.0f, p.z) + glm::vec3(5.0f, 3.0f, 0.0f);
    const size_t studTris = doc.mesh.triangleCount();
    CHECK(reg.execute(doc, "part_select", {{"index", 0.0}}).ok);
    const size_t before = doc.mesh.triangleCount();
    CommandResult r = reg.execute(doc, "insert_mesh", {{"part", std::string("Stud")}, {"x", 1.0}, {"y", 0.0}, {"z", 0.0},
                                                        {"nx", 1.0}, {"ny", 0.0}, {"nz", 0.0}, {"size", 0.4}});
    CHECK(r.ok);
    CHECK(doc.mesh.triangleCount() == before + studTris);
    CHECK(doc.partCount() == 2); // the source Part stays
    // Its long (Y) axis lies along the normal (+X): it reaches 0.2 out from the surface point, 0.05 to the sides.
    const uint32_t g = topGroup(doc.mesh);
    CHECK(groupTriangles(doc.mesh, g) == studTris);
    AABB box;
    for (uint32_t t = 0; t < doc.mesh.triangleCount(); ++t)
        if (doc.mesh.facegroupAt(t) == g)
            for (int k = 0; k < 3; ++k) box.expand(doc.mesh.positions[doc.mesh.triangles[t][k]]);
    CHECK(std::abs(box.max.x - 1.2f) < 0.01f);
    CHECK(std::abs(box.min.x - 0.8f) < 0.01f);
    CHECK(std::abs(box.max.y - 0.05f) < 0.01f);
    CHECK(reg.execute(doc, "undo", {}).ok);
    CHECK(doc.mesh.triangleCount() == before);
    // Symmetry makes a mirrored copy, as with the primitives.
    CHECK(reg.execute(doc, "insert_mesh", {{"part", std::string("Stud")}, {"symmetry", std::string("x")}, {"x", 1.0},
                                           {"y", 0.0}, {"z", 0.0}, {"nx", 1.0}, {"ny", 0.0}, {"nz", 0.0}, {"size", 0.4}}).ok);
    CHECK(doc.mesh.triangleCount() == before + 2 * studTris);
    float minX = 0.0f;
    for (const auto& p : doc.mesh.positions) minX = std::min(minX, p.x);
    CHECK(minX < -1.1f);
    // Errors: nothing named, both named, an unknown Part.
    CHECK(!reg.execute(doc, "insert_mesh", {{"x", 0.0}, {"y", 0.0}, {"z", 0.0}}).ok);
    CHECK(!reg.execute(doc, "insert_mesh", {{"part", std::string("Stud")}, {"file", std::string("a.obj")}, {"x", 0.0},
                                            {"y", 0.0}, {"z", 0.0}}).ok);
    CHECK(!reg.execute(doc, "insert_mesh", {{"part", std::string("Nope")}, {"x", 0.0}, {"y", 0.0}, {"z", 0.0}}).ok);
}

TEST(insert_mesh_from_file) {
    Document doc;
    CommandRegistry reg;
    CHECK(reg.execute(doc, "new_sphere", {{"subdivisions", 3.0}}).ok);
    const size_t before = doc.mesh.triangleCount();
    // A small tetrahedron written as OBJ text (quads aren't needed).
    const std::string obj = tempPath("sf_insert_mesh.obj");
    if (FILE* f = std::fopen(obj.c_str(), "w")) {
        std::fputs("v 0 0 0\nv 1 0 0\nv 0 1 0\nv 0 0 1\nf 1 3 2\nf 1 2 4\nf 1 4 3\nf 2 3 4\n", f);
        std::fclose(f);
    }
    CHECK(reg.execute(doc, "insert_mesh", {{"file", obj}, {"x", 0.0}, {"y", 1.0}, {"z", 0.0}, {"size", 0.3}}).ok);
    CHECK(doc.mesh.triangleCount() == before + 4);
    float maxY = 0.0f;
    for (const auto& p : doc.mesh.positions) maxY = std::max(maxY, p.y);
    CHECK(std::abs(maxY - 1.15f) < 0.01f);
    // The same mesh as PLY and GLB, through their exporters.
    Mesh tet;
    std::string err;
    CHECK(loadObj(obj, tet, err));
    const std::string ply = tempPath("sf_insert_mesh.ply"), glb = tempPath("sf_insert_mesh.glb");
    CHECK(savePlyMesh(ply, tet, err));
    CHECK(saveGlb(glb, tet, "tet", err));
    CHECK(reg.execute(doc, "insert_mesh", {{"file", ply}, {"x", 0.0}, {"y", 1.0}, {"z", 0.0}}).ok);
    CHECK(reg.execute(doc, "insert_mesh", {{"file", glb}, {"x", 0.0}, {"y", 1.0}, {"z", 0.0}}).ok);
    CHECK(doc.mesh.triangleCount() == before + 12);
    // Only OBJ, PLY and GLB; a missing file is an error and changes nothing.
    CHECK(!reg.execute(doc, "insert_mesh", {{"file", tempPath("sf_insert_mesh.stl")}, {"x", 0.0}, {"y", 1.0}, {"z", 0.0}}).ok);
    CHECK(!reg.execute(doc, "insert_mesh", {{"file", tempPath("sf_insert_mesh_missing.obj")}, {"x", 0.0}, {"y", 1.0}, {"z", 0.0}}).ok);
    CHECK(doc.mesh.triangleCount() == before + 12);
    for (const std::string& p : {obj, ply, glb}) std::remove(p.c_str());
}

// Insert sets: one item at a time from a multi-object file or a folder of files.
TEST(insert_mesh_from_set) {
    Document doc;
    CommandRegistry reg;
    CHECK(reg.execute(doc, "new_sphere", {{"subdivisions", 3.0}}).ok);
    const size_t before = doc.mesh.triangleCount();
    const Mesh tet = [] {
        Mesh m;
        m.positions = {{0, 0, 0}, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
        m.triangles = {{0, 2, 1}, {0, 1, 3}, {0, 3, 2}, {1, 2, 3}};
        m.sanitizeAttributes();
        return m;
    }();
    const Mesh cube = makeCube(2, 1.0f);
    std::string err;
    const std::string glb = tempPath("sf_insert_set.glb");
    CHECK(saveGlb(glb, {{"Tet", &tet}, {"Box", &cube}}, "kit", err));
    std::vector<InsertSetItem> items;
    CHECK(listInsertSet(glb, items, err));
    CHECK(items.size() == 2 && items[0].name == "Tet" && items[1].name == "Box");
    const Args at{{"x", 0.0}, {"y", 1.0}, {"z", 0.0}, {"size", 0.3}};
    Args a = at;
    a["set"] = glb;
    CHECK(reg.execute(doc, "insert_mesh", a).ok);
    CHECK(doc.mesh.triangleCount() == before + 4);
    a["index"] = 1.0;
    CommandResult r = reg.execute(doc, "insert_mesh", a);
    CHECK(r.ok && r.message.find("Box") != std::string::npos);
    CHECK(doc.mesh.triangleCount() == before + 4 + cube.triangleCount());
    a["index"] = 2.0;
    CHECK(!reg.execute(doc, "insert_mesh", a).ok);
    CHECK(reg.execute(doc, "insert_set_items", {{"set", glb}}).message.find("1. Box") != std::string::npos);

    // A folder: its model files by name, not its other files or subfolders.
    const std::filesystem::path dir = std::filesystem::temp_directory_path() / "sf_insert_set_dir";
    std::filesystem::remove_all(dir);
    std::filesystem::create_directories(dir / "sub");
    std::filesystem::create_directories(dir / "empty");
    CHECK(saveObj((dir / "b_box.obj").string(), cube, err));
    CHECK(saveGlb((dir / "a_tet.glb").string(), tet, "tet", err));
    CHECK(saveObj((dir / "sub" / "c.obj").string(), cube, err));
    if (FILE* f = std::fopen((dir / "notes.txt").string().c_str(), "w")) std::fclose(f);
    CHECK(listInsertSet(dir.string(), items, err));
    CHECK(items.size() == 2 && items[0].name == "a_tet" && items[1].name == "b_box");
    const size_t now = doc.mesh.triangleCount();
    a["set"] = dir.string();
    a["index"] = 0.0;
    CHECK(reg.execute(doc, "insert_mesh", a).ok);
    CHECK(doc.mesh.triangleCount() == now + 4);
    CHECK(reg.execute(doc, "undo", {}).ok);
    CHECK(doc.mesh.triangleCount() == now);
    // Not a set: a file type Insert doesn't read, an empty folder, a missing file.
    CHECK(!listInsertSet((dir / "notes.txt").string(), items, err));
    CHECK(!listInsertSet((dir / "empty").string(), items, err));
    CHECK(!listInsertSet((dir / "missing.glb").string(), items, err));
    std::filesystem::remove_all(dir);
    std::remove(glb.c_str());
}

// The built-in sets (Creature bones #154, Eyes, Ears and fins, Hard-surface bits): no file to pick, every piece inserts as quads, one
// undo step each.
TEST(insert_builtin_sets) {
#if defined(_WIN32)
    const char* var = "APPDATA";
#else
    const char* var = "XDG_DATA_HOME";
#endif
    // the per-user data folder in a temp folder (the set is written there once per run)
    const std::filesystem::path data = std::filesystem::temp_directory_path() / "sf_builtin_sets";
    std::filesystem::remove_all(data);
    const char* had = std::getenv(var);
    const std::string old = had ? had : "";
    auto setVar = [&](const std::string& v) {
#if defined(_WIN32)
        _putenv_s(var, v.c_str());
#else
        if (v.empty() && !had) unsetenv(var);
        else setenv(var, v.c_str(), 1);
#endif
    };
    setVar(data.string());
    const std::vector<std::pair<std::string, std::vector<std::string>>> expected = {
        {"creature-bones", {"Skull", "Jaw", "Fang", "Blade tooth", "Swept horn", "Spiral horn", "Claw", "Vertebra",
                            "Tail vertebrae", "Rib", "Limb bone", "Wing bone", "Wing finger"}},
        {"eyes", {"Round eye", "Slit eye", "Lidded eye", "Eye stalk", "Bulging eye", "Compound eye"}},
        {"ears-and-fins", {"Pointed ear", "Round ear", "Cat ear", "Bat ear", "Frill", "Dorsal fin"}},
        {"hard-surface-bits", {"Hex bolt", "Rivet", "Gear", "Pipe elbow", "Vent", "Piston"}}};
    CHECK(builtinInsertSets().size() == expected.size());
    for (size_t k = 0; k < expected.size() && k < builtinInsertSets().size(); ++k) CHECK(std::string(builtinInsertSets()[k].id) == expected[k].first);
    std::string err;
    for (const auto& [id, names] : expected) {
        const std::string set = std::string(kBuiltinInsertSetPrefix) + id;
        std::vector<InsertSetItem> items;
        CHECK(listInsertSet(set, items, err));
        CHECK(items.size() == names.size());
        for (size_t i = 0; i < items.size() && i < names.size(); ++i) CHECK(items[i].name == names[i]);
        std::string file;
        CHECK(resolveInsertSetPath(set, file, err) && std::filesystem::exists(std::filesystem::path(std::u8string(file.begin(), file.end()))));
        CHECK(file.find("insert-sets") != std::string::npos);

        Document doc;
        CommandRegistry reg;
        CHECK(reg.execute(doc, "new_sphere", {{"subdivisions", 3.0}}).ok);
        const size_t before = doc.mesh.triangleCount();
        for (size_t i = 0; i < names.size(); ++i) {
            Mesh piece;
            std::string name;
            CHECK(loadInsertSetItem(set, int(i), piece, name, err) && name == names[i]);
            // clean starting pieces: closed, low-to-mid poly, nearly all quads, standing on y = 0
            size_t quads = 0;
            for (size_t t = 0; t < piece.triangles.size(); ++t)
                if (piece.hasQuads() && piece.quadPartners[t] != Mesh::kNoQuad) ++quads;
            if (piece.triangleCount() < 400 || piece.triangleCount() > 12000) std::printf("  %s / %s: %zu triangles\n", id.c_str(), name.c_str(), piece.triangleCount());
            CHECK(piece.triangleCount() >= 400 && piece.triangleCount() <= 12000);
            CHECK(quads >= piece.triangleCount() * 9 / 10);
            const CommandResult r = reg.execute(doc, "insert_mesh", {{"set", set}, {"index", double(i)}, {"x", 0.0}, {"y", 1.0}, {"z", 0.0}, {"size", 0.4}});
            CHECK(r.ok && r.message.find(names[i]) != std::string::npos);
            CHECK(doc.mesh.triangleCount() == before + piece.triangleCount());
            CHECK(reg.execute(doc, "undo", {}).ok);
            CHECK(doc.mesh.triangleCount() == before);
        }
        CHECK(reg.execute(doc, "insert_set_items", {{"set", set}}).message.find(std::to_string(names.size() - 1) + ". " + names.back()) != std::string::npos);
    }
    std::vector<InsertSetItem> none;
    CHECK(!listInsertSet(std::string(kBuiltinInsertSetPrefix) + "nothing", none, err));
    setVar(old);
}

// Append > Place at origin: the new Part's box centre lands on 0,0,0, so symmetry works at once; off, it sits beside the model on +X.
TEST(append_at_origin) {
    Document doc;
    CommandRegistry reg;
    CHECK(reg.execute(doc, "new_sphere", {{"subdivisions", 3.0}}).ok);
    auto centre = [&](int part) { return doc.partMesh(part).bounds().center(); };
    // Default: unchanged, beside the visible model on +X.
    CHECK(reg.execute(doc, "part_append", {{"type", std::string("cube")}}).ok);
    CHECK(centre(doc.activePart).x > doc.partMesh(0).bounds().max.x);
    // Every primitive, dense and low-poly, with each axis: the box centre is the origin and the box is symmetric about it.
    for (const char* t : {"sphere", "cube", "plane", "cylinder", "cone", "torus", "capsule", "pipe", "icosphere", "quadsphere"})
        for (bool low : {false, true})
            for (const char* ax : {"y", "x", "z"}) {
                CHECK(reg.execute(doc, "part_append", {{"type", std::string(t)}, {"low_poly", low}, {"axis", std::string(ax)}, {"at_origin", true}}).ok);
                const AABB b = doc.partMesh(doc.activePart).bounds();
                CHECK(glm::length(b.center()) < 1e-3f);
                CHECK(b.extent().x > 0.0f || b.extent().y > 0.0f || b.extent().z > 0.0f);
            }
    // Editing the fresh primitive's settings keeps it on the origin (part_primitive regenerates it where it is).
    CHECK(reg.execute(doc, "part_append", {{"type", std::string("cylinder")}, {"at_origin", true}}).ok);
    CHECK(reg.execute(doc, "part_primitive", {{"segments", 12.0}}).ok);
    CHECK(glm::length(centre(doc.activePart)) < 1e-3f);

    // A file (an off-centre tetrahedron) lands centred; a file with two objects keeps how they sit to each other.
    const std::string obj = tempPath("sf_append_origin.obj"), two = tempPath("sf_append_origin_two.obj");
    if (FILE* f = std::fopen(obj.c_str(), "w")) {
        std::fputs("v 10 20 30\nv 12 20 30\nv 10 24 30\nv 10 20 36\nf 1 3 2\nf 1 2 4\nf 1 4 3\nf 2 3 4\n", f);
        std::fclose(f);
    }
    if (FILE* f = std::fopen(two.c_str(), "w")) {
        std::fputs("o A\nv 10 0 0\nv 12 0 0\nv 10 2 0\nv 10 0 2\nf 1 3 2\nf 1 2 4\nf 1 4 3\nf 2 3 4\n"
                   "o B\nv 18 0 0\nv 20 0 0\nv 18 2 0\nv 18 0 2\nf 5 7 6\nf 5 6 8\nf 5 8 7\nf 6 7 8\n", f);
        std::fclose(f);
    }
    CHECK(reg.execute(doc, "part_append", {{"path", obj}}).ok);
    CHECK(centre(doc.activePart).x > 10.0f); // default: the file's own place
    CHECK(reg.execute(doc, "part_append", {{"path", obj}, {"at_origin", true}}).ok);
    CHECK(glm::length(centre(doc.activePart)) < 1e-3f);
    const int before = doc.partCount();
    CHECK(reg.execute(doc, "part_append", {{"path", two}, {"at_origin", true}}).ok);
    if (doc.partCount() == before + 2) {
        const AABB a = doc.partMesh(before).bounds(), b = doc.partMesh(before + 1).bounds();
        AABB all = a;
        all.expand(b.min);
        all.expand(b.max);
        CHECK(glm::length(all.center()) < 1e-3f);
        CHECK(std::abs((b.center().x - a.center().x) - 8.0f) < 1e-3f); // still 8 apart
    }
    for (const std::string& p : {obj, two}) std::remove(p.c_str());
}

TEST(insert_preview_places_the_piece_the_release_inserts) {
    // The live preview (app/InsertPreview.cpp) draws what placeInsertPieces returns; the release inserts the same pieces. For every
    // primitive, with a twist and with X symmetry (a mirrored copy), the previewed pieces ARE the vertices insert_primitive appends,
    // and previewing leaves the Part untouched. The preview builds the piece once at size 1 and scales it: that must match too.
    Document doc;
    CommandRegistry reg;
    CHECK(reg.execute(doc, "new_sphere", {{"subdivisions", 3.0}}).ok);
    for (const char* type : {"sphere", "cube", "cylinder", "cone", "torus", "capsule", "pipe", "quadsphere"}) {
        const Args at = {{"type", std::string(type)}, {"x", 0.6}, {"y", 0.5}, {"z", 0.3}, {"nx", 0.3}, {"ny", 0.8}, {"nz", 0.5},
                         {"size", 0.37}, {"twist", 25.0}, {"symmetry", std::string("x")}};
        Mesh unit, whole;
        std::string error;
        CHECK(makeInsertPrimitive(type, 1.0f, unit, error));
        CHECK(makeInsertPrimitive(type, 0.37f, whole, error));
        CHECK(unit.positions.size() == whole.positions.size());
        float worst = 0.0f;
        for (size_t i = 0; i < unit.positions.size(); ++i) worst = std::max(worst, glm::length(unit.positions[i] * 0.37f - whole.positions[i]));
        CHECK(worst < 1e-5f); // (linear in size)

        for (glm::vec3& p : unit.positions) p *= 0.37f;
        std::vector<Mesh> pieces;
        bool radial = false;
        const size_t trisBefore = doc.mesh.triangleCount(), vertsBefore = doc.mesh.vertexCount();
        const uint64_t revision = doc.undo.revision();
        CHECK(placeInsertPieces(doc, std::move(unit), at, pieces, radial, error));
        CHECK(pieces.size() == 2); // the piece and its X mirror
        CHECK(doc.mesh.triangleCount() == trisBefore && doc.mesh.vertexCount() == vertsBefore && doc.undo.revision() == revision);

        CHECK(reg.execute(doc, "insert_primitive", at).ok);
        size_t v = vertsBefore;
        float off = 0.0f;
        for (const Mesh& piece : pieces)
            for (const glm::vec3& p : piece.positions) {
                CHECK(v < doc.mesh.positions.size());
                off = std::max(off, glm::length(doc.mesh.positions[v++] - p));
            }
        CHECK(v == doc.mesh.positions.size());
        CHECK(off < 1e-5f);
        CHECK(reg.execute(doc, "undo", {}).ok);
        CHECK(doc.mesh.triangleCount() == trisBefore);
    }
}

TEST(insert_as_new_part_is_its_own_part_and_one_undo_step) {
    Document doc;
    CommandRegistry reg;
    CHECK(reg.execute(doc, "new_sphere", {{"subdivisions", 3.0}}).ok);
    const size_t before = doc.mesh.triangleCount();
    const Args at{{"type", std::string("cylinder")}, {"x", 1.0}, {"y", 0.0}, {"z", 0.0}, {"nx", 1.0}, {"ny", 0.0},
                  {"nz", 0.0}, {"size", 0.4}, {"symmetry", std::string("x")}, {"new_part", true}};
    const CommandResult r = reg.execute(doc, "insert_primitive", at);
    CHECK(r.ok);
    CHECK(doc.partCount() == 2); // both ears are one new Part
    CHECK(doc.activePart == 1);  // and it is the active one
    CHECK(doc.partMesh(0).triangleCount() == before);
    // The pivot choices: the point pressed, the centre of the piece, and its foot along the normal (centre - half height).
    CHECK(r.placedCentre.has_value());
    CHECK(glm::length(r.placedPoint - glm::vec3(1, 0, 0)) < 1e-6f);
    CHECK(glm::length(*r.placedCentre - glm::vec3(1, 0, 0)) < 1e-4f);
    CHECK(glm::length(r.placedBase - glm::vec3(0.8f, 0, 0)) < 1e-4f);
    CHECK(glm::length(r.placedFrame[1] - glm::vec3(1, 0, 0)) < 1e-5f); // its up is the normal
    // Mirror exact: every vertex has its twin.
    float worst = 0.0f;
    for (const glm::vec3& p : doc.mesh.positions) {
        float best = 1e9f;
        for (const glm::vec3& q : doc.mesh.positions) best = std::min(best, glm::length(q - glm::vec3(-p.x, p.y, p.z)));
        worst = std::max(worst, best);
    }
    CHECK(worst < 1e-4f);
    CHECK(reg.execute(doc, "undo", {}).ok);
    CHECK(doc.partCount() == 1);
    CHECK(doc.mesh.triangleCount() == before);
}

TEST(part_append_dropped_on_a_point_stands_there_mirrored) {
    Document doc;
    CommandRegistry reg;
    CHECK(reg.execute(doc, "new_sphere", {{"subdivisions", 3.0}}).ok);
    const glm::vec3 point = glm::normalize(glm::vec3(1.0f, 1.0f, 0.0f)), n = point;
    const Args drop{{"type", std::string("cube")}, {"x", double(point.x)}, {"y", double(point.y)}, {"z", double(point.z)},
                    {"nx", double(n.x)}, {"ny", double(n.y)}, {"nz", double(n.z)}, {"symmetry", std::string("x")}};
    const CommandResult r = reg.execute(doc, "part_append", drop);
    CHECK(r.ok);
    CHECK(doc.partCount() == 2);
    CHECK(glm::length(r.placedBase - point) < 1e-5f);
    // Nothing of either cube dips under the surface plane at its drop point; its foot touches it.
    const glm::vec3 mn(-n.x, n.y, n.z), mp(-point.x, point.y, point.z);
    float low = 1e9f, lowMirror = 1e9f;
    for (const glm::vec3& v : doc.mesh.positions) {
        if (v.x > 0.0f) low = std::min(low, glm::dot(v - point, n));
        else lowMirror = std::min(lowMirror, glm::dot(v - mp, mn));
    }
    CHECK(std::abs(low) < 1e-4f);
    CHECK(std::abs(lowMirror) < 1e-4f);
    CHECK(reg.execute(doc, "undo", {}).ok);
    CHECK(doc.partCount() == 1);

    // On the mirror plane it isn't doubled, and a plain append still goes beside the model.
    const Args top{{"type", std::string("cube")}, {"x", 0.0}, {"y", 1.0}, {"z", 0.0}, {"symmetry", std::string("x")}};
    CHECK(reg.execute(doc, "part_append", top).ok);
    const size_t one = doc.mesh.triangleCount();
    CHECK(reg.execute(doc, "undo", {}).ok);
    CHECK(reg.execute(doc, "part_append", {{"type", std::string("cube")}}).ok);
    CHECK(doc.mesh.triangleCount() == one);
    CHECK(doc.mesh.bounds().min.x > 0.9f);
}

// Insert's Conform and Sink depth, on a dense sphere of radius 5 times the piece.
TEST(insert_conform_and_sink_hold_their_promises) {
    Document doc;
    CommandRegistry reg;
    CHECK(reg.execute(doc, "new_sphere", {{"subdivisions", 6.0}}).ok);
    float radius = 0.0f;
    for (const glm::vec3& p : doc.mesh.positions) radius = std::max(radius, glm::length(p));
    const float size = radius / 5.0f;
    const Args at{{"x", 0.0}, {"y", double(radius)}, {"z", 0.0}, {"nx", 0.0}, {"ny", 1.0}, {"nz", 0.0}, {"size", double(size)}};
    auto piece = [&](Args extra) {
        Args a = at;
        for (const auto& [k, v] : extra) a[k] = v;
        Mesh m;
        std::string error;
        CHECK(makeInsertPrimitive("cylinder", size, m, error));
        std::vector<Mesh> out;
        bool radial = false;
        CHECK(placeInsertPieces(doc, std::move(m), a, out, radial, error));
        return out.front();
    };
    // Conform 0 and the default sink: exactly the rigid insert.
    const Mesh rigid = piece({}), same = piece({{"conform", 0.0}, {"sink", -0.5}});
    CHECK(rigid.positions == same.positions);
    // Sink 0 rests it on the surface; -0.5 leaves half under.
    CHECK(std::abs(piece({{"sink", 0.0}}).bounds().min.y - radius) < size * 0.01f);
    CHECK(std::abs(rigid.bounds().min.y - (radius - size * 0.5f)) < size * 0.02f);
    // Conform 1, resting: the base vertices lie on the sphere, the top keeps its height over it.
    const Mesh flat = piece({{"sink", 0.0}}), bent = piece({{"sink", 0.0}, {"conform", 1.0}});
    float low = 1e9f, high = -1e9f;
    for (const glm::vec3& p : flat.positions) low = std::min(low, p.y), high = std::max(high, p.y);
    float worstBase = 0.0f, worstTop = 0.0f;
    for (size_t i = 0; i < flat.positions.size(); ++i) {
        const float h = glm::length(bent.positions[i]) - radius;
        if (flat.positions[i].y < low + 1e-5f) worstBase = std::max(worstBase, std::abs(h));
        if (flat.positions[i].y > high - 1e-5f) worstTop = std::max(worstTop, std::abs(h - (high - low)));
    }
    CHECK(worstBase < size * 0.005f);
    CHECK(worstTop < (high - low) * 0.02f);
}

// A command that moves the Part's points leaves its raycast tree for later: a conformed insert right after it (as over
// MCP) still lands on the new surface.
TEST(insert_conform_sees_the_shape_a_command_just_made) {
    // A sphere with a layer that carries it one radius along X, switched on by command.
    const auto run = [](double conform, bool synced) {
        Document doc;
        CommandRegistry reg;
        CHECK(reg.execute(doc, "new_sphere", {{"subdivisions", 5.0}}).ok);
        float radius = 0.0f;
        for (const glm::vec3& p : doc.mesh.positions) radius = std::max(radius, glm::length(p));
        const int layer = doc.mesh.addLayer("Shift");
        for (glm::vec3& d : doc.mesh.layers[size_t(layer)].delta) d = glm::vec3(radius, 0.0f, 0.0f);
        doc.mesh.layers[size_t(layer)].weight = 0.0f;
        doc.syncBvh(); // (the tree of the sphere where it is now)
        CHECK(reg.execute(doc, "layer_set_weight", {{"index", double(layer)}, {"weight", 1.0}}).ok);
        if (synced) doc.syncBvh();
        const size_t before = doc.mesh.positions.size();
        CHECK(reg.execute(doc, "insert_primitive",
                          {{"type", std::string("cube")}, {"x", double(radius)}, {"y", double(radius)}, {"z", 0.0}, {"nx", 0.0},
                           {"ny", 1.0}, {"nz", 0.0}, {"size", double(radius / 3.0f)}, {"sink", 0.0}, {"conform", conform}})
                  .ok);
        return std::vector<glm::vec3>(doc.mesh.positions.begin() + std::ptrdiff_t(before), doc.mesh.positions.end());
    };
    const std::vector<glm::vec3> bent = run(1.0, false);
    CHECK(bent == run(1.0, true));
    CHECK(bent != run(0.0, false)); // (it did bend to the model)
}

// Symmetry mirrors a conformed piece exactly.
TEST(insert_conformed_twin_is_an_exact_mirror) {
    Document doc;
    CommandRegistry reg;
    CHECK(reg.execute(doc, "new_sphere", {{"subdivisions", 6.0}}).ok);
    float radius = 0.0f;
    for (const glm::vec3& p : doc.mesh.positions) radius = std::max(radius, glm::length(p));
    const glm::vec3 at = glm::normalize(glm::vec3(0.6f, 0.5f, 0.6f)) * radius, n = glm::normalize(at);
    const Args a{{"type", std::string("cylinder")}, {"x", double(at.x)}, {"y", double(at.y)}, {"z", double(at.z)},
                 {"nx", double(n.x)}, {"ny", double(n.y)}, {"nz", double(n.z)}, {"size", double(radius / 5.0f)},
                 {"conform", 1.0}, {"sink", 0.0}, {"symmetry", std::string("x")}};
    const size_t before = doc.mesh.positions.size();
    CHECK(reg.execute(doc, "insert_primitive", a).ok);
    const auto& p = doc.mesh.positions;
    CHECK(p.size() > before && (p.size() - before) % 2 == 0);
    for (size_t i = before; i < p.size(); ++i) {
        float nearest = 1e9f;
        for (size_t k = before; k < p.size(); ++k)
            nearest = std::min(nearest, glm::length(p[k] - glm::vec3(-p[i].x, p[i].y, p[i].z)));
        CHECK(nearest < radius * 2e-4f);
    }
}

// Conform on a coarse and on a dense model: the model itself is untouched, and no face of the piece flips or breaks.
TEST(insert_conform_keeps_the_model_and_flips_no_face) {
    for (const double subdivisions : {3.0, 7.0}) {
        Document doc;
        CommandRegistry reg;
        CHECK(reg.execute(doc, "new_sphere", {{"subdivisions", subdivisions}}).ok);
        float radius = 0.0f;
        for (const glm::vec3& p : doc.mesh.positions) radius = std::max(radius, glm::length(p));
        const std::vector<glm::vec3> before = doc.mesh.positions;
        const float size = radius / 3.0f;
        Args a{{"x", 0.0}, {"y", double(radius)}, {"z", 0.0}, {"nx", 0.0}, {"ny", 1.0}, {"nz", 0.0},
               {"size", double(size)}, {"sink", 0.0}};
        auto piece = [&](double conform) {
            a["conform"] = conform;
            Mesh m;
            std::string error;
            CHECK(makeInsertPrimitive("cube", size, m, error));
            std::vector<Mesh> out;
            bool radial = false;
            CHECK(placeInsertPieces(doc, std::move(m), a, out, radial, error));
            return out.front();
        };
        const Mesh rigid = piece(0.0), bent = piece(1.0);
        CHECK(doc.mesh.positions == before);
        CHECK(geom::nonFinite(bent) == 0);
        CHECK(bent.triangles == rigid.triangles);
        const auto face = [](const Mesh& m, const glm::uvec3& t) {
            return glm::cross(m.positions[t.y] - m.positions[t.x], m.positions[t.z] - m.positions[t.x]);
        };
        int flipped = 0;
        for (const glm::uvec3& t : bent.triangles)
            if (glm::dot(face(bent, t), face(rigid, t)) <= 0.0f) ++flipped;
        CHECK(flipped == 0);
    }
}

TEST(insert_invariant_masked_and_hidden_faces_hold_still) {
    // Insert on a model with a mask and hidden faces: what was there keeps its place, mask and hiding, and one undo takes the
    // piece away again.
    Document doc;
    CommandRegistry reg;
    CHECK(reg.execute(doc, "new_sphere", {{"subdivisions", 5.0}}).ok);
    float radius = 0.0f;
    for (const glm::vec3& p : doc.mesh.positions) radius = std::max(radius, glm::length(p));
    doc.mesh.mask.assign(doc.mesh.vertexCount(), 0.0f);
    for (size_t v = 0; v < doc.mesh.vertexCount(); ++v)
        if (doc.mesh.positions[v].y > 0.0f) doc.mesh.mask[v] = 1.0f;
    doc.mesh.hidden.assign(doc.mesh.triangleCount(), 0);
    for (size_t t = 0; t < doc.mesh.triangleCount(); t += 7) doc.mesh.hidden[t] = 1;
    const std::vector<glm::vec3> positions = doc.mesh.positions;
    const std::vector<glm::uvec3> triangles = doc.mesh.triangles;
    const std::vector<float> mask = doc.mesh.mask;
    const std::vector<uint8_t> hidden = doc.mesh.hidden;
    const Args at{{"type", std::string("cube")}, {"x", 0.0}, {"y", double(radius)}, {"z", 0.0}, {"nx", 0.0}, {"ny", 1.0},
                  {"nz", 0.0}, {"size", double(radius) / 3.0}, {"conform", 1.0}, {"symmetry", std::string("x")}};
    CHECK(reg.execute(doc, "insert_primitive", at).ok);
    CHECK(doc.mesh.triangleCount() > triangles.size());
    CHECK(geom::nonFinite(doc.mesh) == 0);
    CHECK(std::equal(positions.begin(), positions.end(), doc.mesh.positions.begin()));
    CHECK(std::equal(triangles.begin(), triangles.end(), doc.mesh.triangles.begin()));
    CHECK(std::equal(mask.begin(), mask.end(), doc.mesh.mask.begin()));
    CHECK(std::equal(hidden.begin(), hidden.end(), doc.mesh.hidden.begin()));
    for (size_t t = triangles.size(); t < doc.mesh.triangleCount(); ++t) CHECK(!doc.mesh.triangleHidden(uint32_t(t)));
    CHECK(reg.execute(doc, "undo", {}).ok);
    CHECK(doc.mesh.positions == positions);
    CHECK(doc.mesh.triangles == triangles);
    CHECK(doc.mesh.mask == mask);
    CHECK(doc.mesh.hidden == hidden);
}
