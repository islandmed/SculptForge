// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Import turns mixed triangle windings to one per connected piece (closed pieces outward), per object and without
// welding across Parts (Fenix, 0.14.7: an OBJ/glTF with mixed windings showed the background through the surface).
#include "TestHarness.h"

#include "core/Commands.h"
#include "core/Document.h"
#include "core/MeshCheck.h"
#include "core/Primitives.h"
#include "io/GltfIO.h"
#include "io/ObjIO.h"

#include <cmath>
#include <cstdio>
#include <chrono>
#include <fstream>
#include <iterator>

using namespace sf;

namespace {

size_t flipped(const Mesh& m) { return checkMesh(m).count[int(MeshIssue::Flipped)]; }

// Every `step`th triangle turned the other way (what a mixed-winding file has: scattered back faces).
Mesh scattered(Mesh m, size_t step) {
    for (size_t t = 1; t < m.triangleCount(); t += step) std::swap(m.triangles[t].y, m.triangles[t].z);
    m.rebuildTopology();
    m.recomputeAllNormals();
    return m;
}

// Signed volume: positive when the triangles face outward.
double volume(const Mesh& m) {
    double v = 0.0;
    for (const auto& t : m.triangles)
        v += glm::dot(glm::dvec3(m.positions[t.x]), glm::cross(glm::dvec3(m.positions[t.y]), glm::dvec3(m.positions[t.z]))) / 6.0;
    return v;
}

} // namespace

TEST(orient_winding_turns_minority_and_keeps_the_vertices) {
    Mesh m = makeIcosphere(3);
    m.positions.push_back(glm::vec3(5.0f)); // an isolated point stays (a file's vertex list is not rewritten)
    m.creases.assign(m.triangleCount() * 3, 0.0f);
    m.creases[0] = 1.0f; // edge 0 of triangle 0: x -> y
    const glm::uvec3 first = m.triangles[0];
    m.rebuildTopology();
    const std::vector<glm::vec3> before = m.positions;
    Mesh bad = scattered(m, 7);
    bad.positions = before;
    bad.triangles[0] = {first.x, first.z, first.y}; // and triangle 0 turned: its crease must stay on edge x - y
    bad.rebuildTopology();
    const size_t n = flipped(bad);
    CHECK(n > 10);
    CHECK(orientWinding(bad) == n);
    CHECK(flipped(bad) == 0);
    CHECK(bad.positions == before); // same vertices, same order
    CHECK(volume(bad) > 0.0);       // outward
    CHECK(bad.creases[2] == 1.0f && bad.creases[0] == 0.0f); // the crease went with its edge (x - y is now corner 2)
    CHECK(orientWinding(bad) == 0);                           // and a second pass finds nothing
}

TEST(orient_winding_turns_an_inside_out_closed_piece) {
    Mesh m = makeIcosphere(2);
    for (auto& t : m.triangles) std::swap(t.y, t.z);
    m.rebuildTopology();
    CHECK(volume(m) < 0.0);
    CHECK(orientWinding(m) == m.triangleCount());
    CHECK(volume(m) > 0.0);
}

TEST(open_obj_orients_each_object_and_welds_nothing_across_parts) {
    // Two spheres in one file on exactly the same points (coincident vertices between objects), both with mixed windings.
    Mesh a = scattered(makeIcosphere(2), 5), b = scattered(makeIcosphere(2), 3);
    const std::string path = tempPath("sf_import_winding.obj");
    std::string err;
    Mesh ca = makeIcosphere(2), cb = makeIcosphere(2);
    std::vector<MeshObjectRef> refs{{"First", &a}, {"Second", &b}};
    CHECK(saveObj(path, refs, err));

    CommandRegistry commands;
    Document doc;
    const CommandResult r = commands.execute(doc, "open", {{"path", path}});
    CHECK(r.ok);
    CHECK(r.message.find("Turned ") != std::string::npos && r.message.find(" triangles to face outward") != std::string::npos);
    CHECK(doc.partCount() == 2);
    for (int i = 0; i < doc.partCount(); ++i) {
        CHECK(flipped(doc.partMesh(i)) == 0);
        CHECK(doc.partMesh(i).vertexCount() == ca.vertexCount()); // nothing merged across the Parts
        CHECK(volume(doc.partMesh(i)) > 0.0);
    }
    // As-is: the file's windings stay.
    Document raw;
    const CommandResult r2 = commands.execute(raw, "open", {{"path", path}, {"keep_winding", true}});
    CHECK(r2.ok && r2.message.find("Turned") == std::string::npos);
    CHECK(flipped(raw.partMesh(0)) > 0);
    // open_obj says it too.
    Document viaObj;
    const CommandResult r3 = commands.execute(viaObj, "open_obj", {{"path", path}});
    CHECK(r3.ok && r3.message.find("Turned ") != std::string::npos && flipped(viaObj.partMesh(1)) == 0);
    std::remove(path.c_str());
}

TEST(open_glb_orients_each_node_and_keeps_coincident_parts_apart) {
    Mesh a = scattered(makeIcosphere(2), 4), b = scattered(makeIcosphere(2), 6);
    const std::string path = tempPath("sf_import_winding.glb");
    std::string err;
    std::vector<MeshObjectRef> refs{{"Head", &a}, {"Shell", &b}};
    CHECK(saveGlb(path, refs, "Scene", err));
    const size_t vertices = makeIcosphere(2).vertexCount();

    CommandRegistry commands;
    Document doc;
    const CommandResult r = commands.execute(doc, "open", {{"path", path}});
    CHECK(r.ok && r.message.find("Turned ") != std::string::npos);
    CHECK(doc.partCount() == 2);
    for (int i = 0; i < doc.partCount(); ++i) {
        CHECK(flipped(doc.partMesh(i)) == 0);
        CHECK(doc.partMesh(i).vertexCount() == vertices);
    }
    Document raw;
    CHECK(commands.execute(raw, "open", {{"path", path}, {"keep_winding", true}}).ok);
    CHECK(flipped(raw.partMesh(0)) > 0 && flipped(raw.partMesh(1)) > 0);
    std::remove(path.c_str());
}

TEST(open_leaves_a_consistent_file_unchanged) {
    // Round trip: a clean mesh opens with no "Turned" and exports the same OBJ it was read from.
    Mesh m = makeIcosphere(2);
    const std::string path = tempPath("sf_import_clean.obj"), again = tempPath("sf_import_clean2.obj");
    std::string err;
    CHECK(saveObj(path, m, err));
    CommandRegistry commands;
    Document doc;
    const CommandResult r = commands.execute(doc, "open", {{"path", path}});
    CHECK(r.ok && r.message.find("Turned") == std::string::npos);
    CHECK(doc.mesh.triangles == m.triangles && doc.mesh.vertexCount() == m.vertexCount()); // (positions go through %.7g text)
    CHECK(saveObj(again, doc.mesh, err));
    std::ifstream f1(path, std::ios::binary), f2(again, std::ios::binary);
    CHECK(std::string((std::istreambuf_iterator<char>(f1)), {}) == std::string((std::istreambuf_iterator<char>(f2)), {}));
    std::remove(path.c_str());
    std::remove(again.c_str());
}

TEST(orient_winding_dense_scan_sized_mesh) {
    // ~330k triangles with a back face every 3rd: the import step stays quick (the time shows in this line).
    Mesh m = scattered(makeIcosphere(7), 3);
    CHECK(m.triangleCount() > 300000);
    const size_t n = orientWinding(m);
    CHECK(n > 100000 && flipped(m) == 0 && volume(m) > 0.0);
}

TEST(fill_holes_invariant_flipped_pits_hint_changes_no_geometry) {
    // On a dense curved mesh: the hint is a message only, Fill Holes and Find Problems leave every vertex and triangle as it was.
    Document doc;
    doc.setMesh(scattered(makeIcosphere(5), 9), "Pits");
    const std::vector<glm::vec3> positions = doc.mesh.positions;
    const std::vector<glm::uvec3> triangles = doc.mesh.triangles;
    CommandRegistry commands;
    const CommandResult holes = commands.execute(doc, "close_holes");
    CHECK(doc.mesh.positions == positions && doc.mesh.triangles == triangles);
    CHECK(holes.ok && holes.message.find("no holes") != std::string::npos);
    CHECK(holes.message.find("show as pits, not holes") != std::string::npos);
    CHECK(holes.message.find("Find Problems > Flipped triangles > Fix") != std::string::npos);
    const CommandResult check = commands.execute(doc, "mesh_check");
    CHECK(doc.mesh.positions == positions && doc.mesh.triangles == triangles);
    CHECK(check.ok && check.message.find("Flipped triangles > Fix turns the ones it can") != std::string::npos);
    // A clean mesh gets no hint.
    Document clean;
    clean.setMesh(makeIcosphere(3), "Clean");
    CHECK(commands.execute(clean, "close_holes").message.find("pit") == std::string::npos);
    CHECK(commands.execute(clean, "mesh_check").message.find("pit") == std::string::npos);
}

TEST(orient_winding_reports_nothing_left_on_a_manifold_mesh) {
    size_t left = 99;
    Mesh ok = scattered(makeIcosphere(2), 4);
    CHECK(orientWinding(ok, &left) > 0 && left == 0);
    CHECK(orientWinding(ok, &left) == 0 && left == 0); // (and a second pass: untouched, nothing left)
}

namespace {

// A closed shell (radius 10) with `pieces` small closed pieces inside it, wound inward when `inverted`.
Mesh hullWithPieces(int shellSub, int pieces, bool inverted, bool inside = true) {
    Mesh m = makeIcosphere(shellSub);
    for (glm::vec3& p : m.positions) p *= 10.0f;
    Mesh small = makeIcosphere(0);
    if (inverted)
        for (auto& t : small.triangles) std::swap(t.y, t.z);
    for (int i = 0; i < pieces; ++i) {
        // a spiral of points inside the hull, none touching another piece
        const float a = float(i) * 2.399963f, r = 7.0f * std::sqrt(float(i + 1) / float(pieces + 1));
        const glm::vec3 at = inside ? glm::vec3(r * std::cos(a), r * std::sin(a), 6.0f * std::cos(float(i) * 0.7f))
                                    : glm::vec3(r * std::cos(a) + 30.0f, r * std::sin(a), 0.0f); // (clear of the hull)
        const uint32_t base = uint32_t(m.positions.size());
        for (const glm::vec3& p : small.positions) m.positions.push_back(p * 0.1f + at);
        for (const auto& t : small.triangles) m.triangles.push_back({t.x + base, t.y + base, t.z + base});
    }
    m.rebuildTopology();
    return m;
}

} // namespace

TEST(orient_winding_turns_inverted_loose_pieces_outward_but_not_those_inside_a_hull) {
    // Loose pieces wound inward are turned out; ones inside a closed hull keep their winding (an eye in a head, a wall of a hollow).
    Mesh inside = hullWithPieces(3, 50, true, true);
    size_t n = 0;
    OrientInfo in;
    CHECK(orientWinding(inside, &n, &in) == 0 && !in.nestSkipped);
    Mesh m = hullWithPieces(3, 50, true, false);
    size_t left = 0;
    OrientInfo info;
    CHECK(orientWinding(m, &left, &info) == 50 * 20); // each piece turned, the hull (outward) kept
    CHECK(!info.nestSkipped && left == 0 && flipped(m) == 0);
}

TEST(orient_winding_many_inverted_pieces_in_a_hull_stays_bounded) {
    // 10,000 inverted pieces in a 82k-triangle hull is ~8e8 ray tests unbounded; the budget stops the containment step
    // and says so, and the import stays in seconds (about 1 s here; the limit is for slow CI machines).
    Mesh m = hullWithPieces(6, 10000, true);
    const auto start = std::chrono::steady_clock::now();
    size_t left = 0;
    OrientInfo info;
    orientWinding(m, &left, &info);
    const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    CHECK(info.nestSkipped);
    CHECK(seconds < timeLimit(20.0));
    // Consistent pieces never pay for the containment test at all.
    Mesh ok = hullWithPieces(6, 10000, false);
    const auto start2 = std::chrono::steady_clock::now();
    CHECK(orientWinding(ok, &left, &info) == 0 && !info.nestSkipped);
    CHECK(std::chrono::duration<double>(std::chrono::steady_clock::now() - start2).count() < 10.0);
}
