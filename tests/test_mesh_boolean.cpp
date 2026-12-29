// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Booleans between Parts (core/MeshBoolean.h): Union, Subtract and Intersect on cubes and spheres (closed, watertight,
// volumes right), coplanar faces, touching edges, open and self-intersecting input (a clear failure or the voxel
// path, never a crash), face groups and seams.
#include "TestHarness.h"

#include "core/Commands.h"
#include "core/Cut.h"
#include "core/MeshBoolean.h"
#include "core/PartBoolean.h"
#include "core/Parts.h"
#include "core/Primitives.h"
#include "core/Project.h"
#include "core/SurfaceQuery.h"
#include "core/UndoBatch.h"
#include "io/ObjIO.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <thread>
#include <cmath>
#include <limits>
#include <random>
#include <cstdio>
#include <cstdlib>

using namespace sf;

namespace {

Mesh moved(Mesh m, const glm::vec3& d) {
    for (glm::vec3& p : m.positions) p += d;
    m.recomputeAllNormals();
    return m;
}

bool near(double a, double b, double tol) { return std::abs(a - b) <= tol; }

const CommandRegistry& registry() {
    static CommandRegistry r;
    return r;
}

CommandResult run(Document& d, const std::string& name, const Args& args = {}) { return registry().execute(d, name, args); }

// Base (a cube), Bolt (a sphere through its corner) and Slot (a box through its middle).
Document makeScene() {
    Document doc;
    doc.setMesh(makeCube(4), "Base");
    doc.addPart(moved(makeIcosphere(3, 0.6f), {1.0f, 1.0f, 0.2f}), "Bolt", false);
    Mesh slot = makeCube(2, 1.0f);
    for (glm::vec3& p : slot.positions) p *= glm::vec3(0.4f, 3.0f, 0.4f);
    slot.recomputeAllNormals();
    doc.addPart(std::move(slot), "Slot", false);
    return doc;
}

} // namespace

TEST(boolean_cubes_offset) {
    const Mesh a = makeCube(4); // -1..1
    const Mesh b = moved(makeCube(4), {1.0f, 0.5f, 0.3f});
    const double overlap = 1.0 * 1.5 * 1.7;
    struct Case {
        BooleanOp op;
        double volume;
    } cases[] = {{BooleanOp::Union, 16.0 - overlap}, {BooleanOp::Subtract, 8.0 - overlap}, {BooleanOp::Intersect, overlap}};
    for (const Case& c : cases) {
        Mesh out;
        std::string error;
        BooleanInfo info;
        CHECK(booleanExact(a, b, c.op, out, error, {}, &info));
        CHECK(error.empty());
        CHECK(isWatertight(out));
        CHECK(near(meshVolume(out), c.volume, 1e-4));
        CHECK(info.cutTriangles > 0);
    }
}

TEST(boolean_coplanar_faces) {
    // B's top, bottom, front and back faces lie in A's planes: the nudge has to settle them, the output keeps them flat.
    const Mesh a = makeCube(3);
    const Mesh b = moved(makeCube(3), {1.0f, 0.0f, 0.0f});
    for (BooleanOp op : {BooleanOp::Union, BooleanOp::Subtract, BooleanOp::Intersect}) {
        Mesh out;
        std::string error;
        BooleanInfo info;
        CHECK(booleanExact(a, b, op, out, error, {}, &info));
        CHECK(isWatertight(out));
        const double want = op == BooleanOp::Union ? 12.0 : 4.0;
        CHECK(near(meshVolume(out), want, 1e-3));
        // Flat: every vertex stays inside the union's box (no step a nudge's size left standing out).
        const AABB box = out.bounds();
        CHECK(box.min.y >= -1.0f - 1e-5f && box.max.y <= 1.0f + 1e-5f && box.max.z <= 1.0f + 1e-5f);
    }
    // The same cube on itself: Union is the cube, Subtract leaves nothing.
    Mesh out;
    std::string error;
    CHECK(booleanExact(a, a, BooleanOp::Union, out, error));
    CHECK(isWatertight(out) && near(meshVolume(out), 8.0, 1e-3));
    CHECK(!booleanExact(a, a, BooleanOp::Subtract, out, error));
    CHECK(error.find("nothing") != std::string::npos);
}

TEST(boolean_flush_cutter_opens) {
    // A box cutter whose top lies exactly in the cube's top face: Subtract opens a pocket (no zero-thickness film left
    // across it), Union is the cube, Intersect the box.
    const Mesh a = makeCube(3);
    Mesh b = makeCube(2, 1.0f);
    for (glm::vec3& p : b.positions) p = glm::vec3(p.x * 0.8f, p.y + 0.5f, p.z * 0.8f); // x, z: +-0.4; y: 0..1
    b.recomputeAllNormals();
    Mesh out;
    std::string error;
    CHECK(booleanExact(a, b, BooleanOp::Subtract, out, error));
    CHECK(isWatertight(out));
    CHECK(near(meshVolume(out), 8.0 - 0.64, 1e-3));
    size_t film = 0; // triangles on the top plane over the pocket
    for (const glm::uvec3& t : out.triangles) {
        const glm::vec3 c = (out.positions[t.x] + out.positions[t.y] + out.positions[t.z]) / 3.0f;
        if (std::abs(c.y - 1.0f) < 1e-4f && std::abs(c.x) < 0.39f && std::abs(c.z) < 0.39f) ++film;
    }
    CHECK(film == 0);
    CHECK(booleanExact(a, b, BooleanOp::Union, out, error));
    CHECK(isWatertight(out) && near(meshVolume(out), 8.0, 1e-3));
    CHECK(booleanExact(a, b, BooleanOp::Intersect, out, error));
    CHECK(isWatertight(out) && near(meshVolume(out), 0.64, 1e-3));
}

TEST(boolean_touching_edges) {
    // B touches A along one edge only.
    const Mesh a = makeCube(2);
    const Mesh b = moved(makeCube(2), {2.0f, 2.0f, 0.0f});
    Mesh out;
    std::string error;
    CHECK(booleanExact(a, b, BooleanOp::Union, out, error));
    CHECK(near(meshVolume(out), 16.0, 1e-3));
    CHECK(booleanExact(a, b, BooleanOp::Subtract, out, error));
    CHECK(isWatertight(out) && near(meshVolume(out), 8.0, 1e-3));
    // Face against face: B sits on A's right side.
    const Mesh c = moved(makeCube(2), {2.0f, 0.0f, 0.0f});
    CHECK(booleanExact(a, c, BooleanOp::Union, out, error));
    CHECK(near(meshVolume(out), 16.0, 1e-3));
    CHECK(booleanExact(a, c, BooleanOp::Subtract, out, error));
    CHECK(isWatertight(out) && near(meshVolume(out), 8.0, 1e-3));
}

TEST(boolean_spheres_volumes) {
    const Mesh a = makeIcosphere(3, 1.0f);
    const Mesh b = moved(makeIcosphere(3, 0.8f), {0.9f, 0.2f, 0.1f});
    Mesh u, d, i;
    std::string error;
    CHECK(booleanExact(a, b, BooleanOp::Union, u, error));
    CHECK(booleanExact(a, b, BooleanOp::Subtract, d, error));
    CHECK(booleanExact(a, b, BooleanOp::Intersect, i, error));
    CHECK(isWatertight(u) && isWatertight(d) && isWatertight(i));
    const double va = meshVolume(a), vb = meshVolume(b);
    // Polyhedra: the identities hold exactly, up to rounding.
    CHECK(near(meshVolume(u) + meshVolume(i), va + vb, 1e-4));
    CHECK(near(meshVolume(d) + meshVolume(i), va, 1e-4));
    CHECK(meshVolume(i) > 0.1 && meshVolume(i) < vb);
}

TEST(boolean_inside_and_apart) {
    const Mesh a = makeIcosphere(2, 1.0f);
    const Mesh small = makeIcosphere(2, 0.5f);
    Mesh out;
    std::string error;
    // Entirely inside: Subtract makes a hollow (two shells), Intersect is the small one, Union the big one.
    CHECK(booleanExact(a, small, BooleanOp::Subtract, out, error));
    CHECK(isWatertight(out));
    CHECK(near(meshVolume(out), meshVolume(a) - meshVolume(small), 1e-5));
    CHECK(booleanExact(a, small, BooleanOp::Intersect, out, error));
    CHECK(near(meshVolume(out), meshVolume(small), 1e-5));
    CHECK(booleanExact(a, small, BooleanOp::Union, out, error));
    CHECK(near(meshVolume(out), meshVolume(a), 1e-5));
    // Apart: Union keeps both, Intersect has nothing to keep.
    const Mesh far = moved(makeIcosphere(2, 0.5f), {5.0f, 0.0f, 0.0f});
    CHECK(booleanExact(a, far, BooleanOp::Union, out, error));
    CHECK(near(meshVolume(out), meshVolume(a) + meshVolume(far), 1e-5));
    CHECK(!booleanExact(a, far, BooleanOp::Intersect, out, error));
    CHECK(error.find("don't overlap") != std::string::npos);
}

TEST(boolean_open_and_self_intersecting_input) {
    const Mesh a = makeCube(3);
    const Mesh open = makePlane(4, 1.5f); // an open sheet through the cube
    Mesh out;
    std::string error;
    CHECK(!booleanExact(a, open, BooleanOp::Subtract, out, error));
    CHECK(error.find("isn't closed") != std::string::npos);
    BooleanOptions noFallback;
    noFallback.voxelFallback = false;
    error.clear();
    CHECK(!booleanMeshes(a, open, BooleanOp::Subtract, out, error, noFallback));
    CHECK(!error.empty());
    // The voxel path: an open sheet has no inside, which it says.
    error.clear();
    CHECK(!booleanMeshes(a, open, BooleanOp::Subtract, out, error));
    CHECK(error.find("open") != std::string::npos);
    // Non-manifold: an edge shared by three faces (a fin glued onto the cube).
    Mesh fin = a;
    fin.positions.push_back({0.0f, 3.0f, 0.0f});
    fin.triangles.push_back({fin.triangles[0].x, fin.triangles[0].y, uint32_t(fin.positions.size() - 1)});
    fin.rebuildTopology();
    error.clear();
    CHECK(!booleanExact(fin, a, BooleanOp::Union, out, error));
    CHECK(error.find("isn't closed") != std::string::npos);
    // Self-intersecting: two overlapping cubes in one mesh. The exact path refuses it or stays closed; the voxel
    // path always gives a closed surface. Either way quickly.
    const Mesh c = moved(makeCube(3), {0.7f, 0.4f, 0.2f});
    const Mesh twice = mergeMeshes({&a, &c});
    const Mesh tool = moved(makeIcosphere(2, 0.8f), {1.2f, 0.6f, 0.0f});
    const auto t0 = std::chrono::steady_clock::now();
    error.clear();
    BooleanInfo info;
    const bool ok = booleanMeshes(twice, tool, BooleanOp::Subtract, out, error, {}, &info);
    CHECK(ok || !error.empty());
    if (ok) CHECK(out.triangleCount() > 0);
    const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    std::printf("  %.2f s\n", seconds);
    CHECK(seconds < (SF_SANITIZED_BUILD ? 200.0 : 20.0)); // timing-ok: 20 s as before; a sanitizer build runs several times slower
    // The voxel path directly: a closed result about the right size.
    CHECK(booleanVoxel(a, moved(makeCube(3), {1.0f, 0.5f, 0.3f}), BooleanOp::Union, 128, out, error));
    CHECK(isWatertight(out));
    CHECK(near(meshVolume(out), 16.0 - 2.55, 0.3));
}

TEST(boolean_voxel_invariant_operand_outside_the_first_grid) {
    // The voxel grid fits operand a for a Subtract and an Intersect; an operand b that sticks out of a's box must still
    // be solid in the grid (its shell cut at the border let the outside flood in and left a skin about a cell thick).
    const Mesh big = makeCube(4, 8.0f);   // [-4,4]^3, volume 512
    const Mesh c1 = moved(makeCube(2, 3.0f), {4.0f, 0.0f, 0.0f});   // half out of +x: 1.5*3*3 inside
    const Mesh c2 = moved(makeCube(2, 3.0f), {-4.0f, 1.0f, 1.0f});  // half out of -x
    const Mesh c3 = moved(makeCube(2, 3.0f), {0.0f, 4.0f, -1.0f});  // half out of +y
    const Mesh c4 = moved(makeCube(2, 3.0f), {-1.0f, -1.0f, -4.0f}); // half out of -z
    const Mesh cubes = mergeMeshes({&c1, &c2, &c3, &c4});
    const double overlap = 4 * 13.5;
    for (int res : {96, 160}) {
        Mesh out;
        std::string error;
        CHECK(booleanVoxel(big, cubes, BooleanOp::Subtract, res, out, error));
        CHECK(isWatertight(out));
        CHECK(near(meshVolume(out), 512.0 - overlap, 512.0 * 0.02));
        CHECK(booleanVoxel(big, cubes, BooleanOp::Intersect, res, out, error));
        CHECK(isWatertight(out));
        CHECK(near(meshVolume(out), overlap, overlap * 0.06));
    }
    // Entirely outside the first grid's reach on one side too: a long bar through the whole box, sticking out both ends.
    const Mesh bar = moved(makeCube(2, 2.0f), {0.0f, 0.0f, 0.0f});
    Mesh longBar = bar;
    for (glm::vec3& p : longBar.positions) p.x *= 6.0f; // [-6,6] x [-1,1] x [-1,1]
    Mesh out;
    std::string error;
    CHECK(booleanVoxel(big, longBar, BooleanOp::Subtract, 128, out, error));
    CHECK(near(meshVolume(out), 512.0 - 8.0 * 2.0 * 2.0, 512.0 * 0.02));
    // A curved base: a cut only takes away (no result vertex lies outside the base's bounds by more than a cell or two), the
    // volume drops by about the overlap, and the Intersect stays inside both.
    const Mesh ball = makeIcosphere(4, 4.0f);
    const Mesh poke = moved(makeCube(2, 3.0f), {4.0f, 0.5f, 0.0f});
    CHECK(booleanVoxel(ball, poke, BooleanOp::Subtract, 128, out, error));
    const double ballVol = meshVolume(ball);
    CHECK(meshVolume(out) < ballVol - 5.0);
    CHECK(meshVolume(out) > ballVol - 40.0);
    const AABB ballBox = ball.bounds();
    for (const glm::vec3& p : out.positions) CHECK(glm::all(glm::lessThanEqual(p, ballBox.max + glm::vec3(0.2f))) && glm::all(glm::greaterThanEqual(p, ballBox.min - glm::vec3(0.2f))));
    CHECK(booleanVoxel(ball, poke, BooleanOp::Intersect, 128, out, error));
    CHECK(meshVolume(out) > 4.0);
    CHECK(meshVolume(out) < 40.0);
    CHECK(meshVolume(out) + meshVolume(out) < ballVol);
    // b inside a's box: the same as before (a grid that fits a).
    const Mesh inner = moved(makeCube(2, 2.0f), {0.5f, 0.0f, 0.0f});
    CHECK(booleanVoxel(big, inner, BooleanOp::Subtract, 128, out, error));
    CHECK(near(meshVolume(out), 512.0 - 8.0, 512.0 * 0.02));
    CHECK(booleanVoxel(big, inner, BooleanOp::Intersect, 128, out, error));
    CHECK(near(meshVolume(out), 8.0, 8.0 * 0.08));
}

TEST(boolean_voxel_invariant_damaged_or_huge_cutter) {
    // A cutter far larger or farther than a grid may hold, or with a vertex at infinity or not a number: a clear failure
    // (the grid would be too big), never a crash, an overflow of the cell counts or a grid of billions of cells.
    const Mesh big = makeCube(4, 8.0f);
    Mesh out;
    std::string error;
    const Mesh huge = moved(makeCube(2, 2.0e6f), {1.0e6f, 0.0f, 0.0f});
    CHECK(!booleanVoxel(big, huge, BooleanOp::Subtract, 128, out, error));
    CHECK(error.find("too big") != std::string::npos);
    Mesh broken = moved(makeCube(2, 3.0f), {4.0f, 0.0f, 0.0f});
    broken.positions[0] = glm::vec3(std::numeric_limits<float>::infinity(), 0.0f, 0.0f);
    broken.positions[1] = glm::vec3(std::nanf(""), 0.0f, 0.0f);
    error.clear();
    CHECK(!booleanVoxel(big, broken, BooleanOp::Intersect, 128, out, error));
    CHECK(!error.empty());
}

TEST(boolean_face_groups_uvs_and_seams) {
    Mesh a = makeCube(4); // one group per side (0..5)
    Mesh b = moved(makeIcosphere(3, 0.7f), {1.0f, 0.0f, 0.0f});
    b.ensureFaceGroups(100);
    Mesh out;
    std::string error;
    CHECK(booleanExact(a, b, BooleanOp::Subtract, out, error));
    bool hasA = false, hasB = false;
    for (uint32_t g : out.facegroups) {
        hasA = hasA || g < 6;
        hasB = hasB || g == 100;
    }
    CHECK(hasA && hasB);
    // Unwelded: the same surface, but each operand's piece has its own copy of the seam (open along it).
    BooleanOptions o;
    o.weld = false;
    Mesh loose;
    CHECK(booleanExact(a, b, BooleanOp::Subtract, loose, error, o));
    CHECK(loose.triangleCount() == out.triangleCount());
    CHECK(loose.vertexCount() > out.vertexCount());
    CHECK(!isWatertight(loose));
    CHECK(near(meshVolume(loose), meshVolume(out), 1e-6));
}

TEST(boolean_commands_registered) {
    for (const char* name : {"part_boolean", "boolean_parts", "make_boolean_mesh"}) {
        CHECK(registry().find(name) != nullptr);
        CHECK(registry().toolSchemaJson().find(std::string("\"") + name + "\"") != std::string::npos);
    }
    BooleanOp op;
    CHECK(parseBooleanOp("subtract", op) && op == BooleanOp::Subtract);
    PartBoolean mode;
    CHECK(parsePartBoolean("Intersect", mode) && mode == PartBoolean::Intersect);
    CHECK(!parsePartBoolean("xor", mode));
}

TEST(boolean_make_mesh_and_undo) {
    Document doc = makeScene();
    CHECK(!run(doc, "make_boolean_mesh").ok); // (nobody takes part yet)
    CHECK(run(doc, "part_boolean", {{"name", std::string("Base")}, {"mode", std::string("add")}}).ok);
    CHECK(run(doc, "part_boolean", {{"name", std::string("Bolt")}, {"mode", std::string("subtract")}}).ok);
    CHECK(run(doc, "part_boolean", {{"name", std::string("Slot")}, {"mode", std::string("subtract")}}).ok);
    CHECK(booleanPartIndices(doc).size() == 3);
    const size_t before = doc.partCount();
    const CommandResult r = run(doc, "make_boolean_mesh");
    CHECK(r.ok);
    CHECK(r.message.find("exact") != std::string::npos);
    CHECK(doc.partCount() == int(before) + 1);
    CHECK(doc.activePartInfo().name == "Boolean");
    CHECK(doc.activePart == 3);
    CHECK(isWatertight(doc.mesh));
    // Sources untouched, hidden; the result takes no part itself.
    CHECK(!doc.parts[0].visible && !doc.parts[1].visible && !doc.parts[2].visible);
    CHECK(doc.partMesh(0).triangleCount() == makeCube(4).triangleCount());
    CHECK(doc.activePartInfo().boolean == PartBoolean::None);
    CHECK(booleanPartIndices(doc).empty());
    // The volume: the cube less the slot through it, less the bolt's share outside the slot (positive, below 8 - slot).
    const double v = meshVolume(doc.mesh);
    CHECK(v > 1.0 && v < 8.0 - 0.4 * 0.4 * 2.0);
    // Groups: the cube's six, plus one per cutter.
    uint32_t top = 0;
    for (uint32_t g : doc.mesh.facegroups) top = std::max(top, g);
    CHECK(top == 8); // (the cube's are 1-6, the bolt's 7, the slot's 8)
    // One undo step: the result goes, the sources show again.
    CHECK(run(doc, "undo").ok);
    CHECK(doc.partCount() == int(before));
    CHECK(doc.parts[0].visible && doc.parts[1].visible && doc.parts[2].visible);
    CHECK(doc.findPart("Boolean") < 0);
}

// Redo after undoing a made Boolean Part: the Part comes back (active, sources hidden, same mesh), over and over.
TEST(boolean_make_mesh_undo_redo) {
    for (const char* how : {"make_boolean_mesh", "boolean_parts"}) {
        Document doc = makeScene();
        const bool pair = std::string(how) == "boolean_parts";
        if (pair) {
            CHECK(run(doc, how, {{"op", std::string("subtract")}, {"a", std::string("Base")}, {"b", std::string("Bolt")}}).ok);
        } else {
            CHECK(run(doc, "part_boolean", {{"name", std::string("Base")}, {"mode", std::string("add")}}).ok);
            CHECK(run(doc, "part_boolean", {{"name", std::string("Bolt")}, {"mode", std::string("subtract")}}).ok);
            CHECK(run(doc, how).ok);
        }
        const int count = doc.partCount();
        const uint32_t id = doc.activePartInfo().id;
        const Mesh made = doc.mesh;
        const uint64_t hash = sceneHash(doc, HashScope::Mesh);
        for (int round = 0; round < 3; ++round) {
            CHECK(run(doc, "undo").ok);
            CHECK(doc.partCount() == count - 1);
            CHECK(doc.findPart("Boolean") < 0);
            CHECK(doc.parts[0].visible && doc.parts[1].visible);
            CHECK(run(doc, "redo").ok);
            CHECK(doc.partCount() == count);
            CHECK(doc.activePartInfo().id == id && doc.activePartInfo().name == "Boolean");
            CHECK(!doc.parts[0].visible && !doc.parts[1].visible);
            CHECK(doc.mesh.positions == made.positions && doc.mesh.triangles == made.triangles);
            CHECK(sceneHash(doc, HashScope::Mesh) == hash);
        }
        // It is still one undo step of the Part itself after the redo.
        CHECK(run(doc, "undo").ok);
        CHECK(doc.partCount() == count - 1);
        // A new edit on the Part that is active now ends the redo.
        CHECK(run(doc, "mask_all").ok);
        CHECK(!run(doc, "redo").ok || doc.partCount() == count - 1);
        CHECK(doc.findPart("Boolean") < 0);
    }
}

TEST(boolean_parts_pair_and_options) {
    Document doc = makeScene();
    CHECK(!run(doc, "boolean_parts", {{"op", std::string("xor")}, {"a", std::string("Base")}, {"b", std::string("Bolt")}}).ok);
    CHECK(!run(doc, "boolean_parts", {{"op", std::string("union")}, {"a", std::string("Base")}, {"b", std::string("Nope")}}).ok);
    const CommandResult r = run(doc, "boolean_parts", {{"op", std::string("intersect")}, {"a", std::string("0")}, {"b", std::string("Bolt")}, {"cut_group", false}});
    CHECK(r.ok);
    CHECK(isWatertight(doc.mesh));
    CHECK(doc.partMesh(doc.findPart("Slot")).triangleCount() > 0 && doc.parts[size_t(doc.findPart("Slot"))].visible);
    CHECK(!doc.parts[0].visible && !doc.parts[1].visible);
    // Without the cut group the bolt keeps its own (single) group, after the cube's 1-6.
    bool bolt = false;
    for (uint32_t g : doc.mesh.facegroups) bolt = bolt || g == 7;
    CHECK(bolt);
    // Unwelded seams: an open result.
    CHECK(run(doc, "undo").ok);
    CHECK(run(doc, "boolean_parts", {{"op", std::string("union")}, {"a", std::string("Base")}, {"b", std::string("Bolt")}, {"weld", false}}).ok);
    CHECK(!isWatertight(doc.mesh));
    CHECK(!run(doc, "boolean_parts", {{"op", std::string("union")}, {"a", std::string("Base")}, {"b", std::string("Base")}}).ok);
    CHECK(!run(doc, "make_boolean_mesh", {{"resolution", 4.0}}).ok);
}

TEST(boolean_open_part_command) {
    // An open Part: the exact path can't run; without the fallback that's a clear failure, with it the voxel path
    // still has no inside to work with (a flat sheet), which it says. Nothing changes either way.
    Document doc;
    doc.setMesh(makeCube(3), "Base");
    doc.addPart(makePlane(4, 1.5f), "Sheet", false);
    const int parts = doc.partCount();
    const CommandResult r = run(doc, "boolean_parts", {{"op", std::string("subtract")}, {"a", std::string("Base")}, {"b", std::string("Sheet")}, {"voxel_fallback", false}});
    CHECK(!r.ok);
    CHECK(r.message.find("isn't closed") != std::string::npos);
    CHECK(!run(doc, "boolean_parts", {{"op", std::string("subtract")}, {"a", std::string("Base")}, {"b", std::string("Sheet")}}).ok);
    CHECK(doc.partCount() == parts);
    CHECK(doc.parts[0].visible && doc.parts[1].visible);
}

TEST(boolean_modes_saved_in_project) {
    Document doc = makeScene();
    doc.parts[0].boolean = PartBoolean::Add;
    doc.parts[1].boolean = PartBoolean::Intersect;
    doc.parts[2].boolean = PartBoolean::Subtract;
    const std::string path = sf::test::tempPath("sf_boolean_modes.sfproj");
    std::string err;
    CHECK(saveProject(path, doc, err));
    Document back;
    CHECK(loadProject(path, back, err));
    CHECK(back.partCount() == 3);
    CHECK(back.parts[0].boolean == PartBoolean::Add);
    CHECK(back.parts[1].boolean == PartBoolean::Intersect);
    CHECK(back.parts[2].boolean == PartBoolean::Subtract);
    // And the result Part saves like any other.
    CHECK(run(back, "make_boolean_mesh").ok);
    const size_t tris = back.mesh.triangleCount();
    CHECK(saveProject(path, back, err));
    Document again;
    CHECK(loadProject(path, again, err));
    const int i = again.findPart("Boolean");
    CHECK(i >= 0);
    CHECK(again.partMesh(i).triangleCount() == tris);
    CHECK(!again.parts[0].visible);
}

// Opt-in bench (labels bench + nightly): SF_BOOLEAN_BENCH=1 times Union / Subtract / Intersect of two quad spheres of
// 100k and of 1M triangles each, overlapping by half a radius (best of 3), and the live preview's path (shapes only).
TEST(nightly_boolean_bench) {
    if (!std::getenv("SF_BOOLEAN_BENCH")) return;
    for (int res : {91, 289}) { // 6 * 2 * res^2 triangles: ~100k, ~1M
        const Mesh a = makeQuadSphere(res, 2.0f);
        Mesh b = makeQuadSphere(res, 2.0f);
        for (glm::vec3& p : b.positions) p = p * 0.8f + glm::vec3(0.55f, 0.21f, 0.13f);
        b.recomputeAllNormals();
        std::printf("operands: 2 x %zu triangles\n", a.triangleCount());
        for (BooleanOp op : {BooleanOp::Union, BooleanOp::Subtract, BooleanOp::Intersect}) {
            double best = 1e30;
            size_t tris = 0;
            BooleanInfo info;
            for (int k = 0; k < 3; ++k) {
                Mesh out;
                std::string error;
                const auto t0 = std::chrono::steady_clock::now();
                CHECK(booleanExact(a, b, op, out, error, {}, &info));
                best = std::min(best, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
                tris = out.triangleCount();
                CHECK(isWatertight(out));
            }
            std::printf("  %-9s %8.1f ms  -> %zu triangles, %zu cut, %d run(s)\n", booleanOpName(op), best, tris,
                        info.cutTriangles, info.attempts);
        }
        // The blend (core/BooleanBlend.h): a Subtract with a fillet a tenth of the radius, as Make Boolean Mesh and the
        // preview (4 segments) run it.
        for (const int segments : {6, 4}) {
            double bestBlend = 1e30;
            size_t tris = 0, moved = 0;
            for (int k = 0; k < 3; ++k) {
                Mesh out;
                std::string error;
                BooleanOptions o;
                o.blend = 0.2;
                o.blendSegments = segments;
                BooleanInfo info;
                const auto t0 = std::chrono::steady_clock::now();
                CHECK(booleanExact(a, b, BooleanOp::Subtract, out, error, o, &info));
                bestBlend = std::min(bestBlend, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
                tris = out.triangleCount();
                moved = info.blendMoved;
                CHECK(isWatertight(out));
            }
            std::printf("  blend/%d   %8.1f ms  -> %zu triangles, %zu vertices moved\n", segments, bestBlend, tris, moved);
        }
        // Cancel latency (Make Boolean Mesh's Cancel): the blend is stopped from another thread at two points of its progress,
        // and the time from the flag to the return is the answer a user waits for (the aim: about a second).
        for (const float at : {0.2f, 0.4f, 0.6f, 0.9f}) {
            std::atomic<float> progress{0.0f};
            std::atomic<bool> cancel{false}, done{false};
            std::chrono::steady_clock::time_point flagged;
            std::thread watcher([&] {
                while (!done.load() && progress.load() < at) std::this_thread::yield();
                flagged = std::chrono::steady_clock::now();
                cancel = true;
            });
            BooleanOptions o;
            o.blend = 0.2;
            o.progress = &progress;
            o.cancel = &cancel;
            Mesh out;
            std::string error;
            BooleanInfo info;
            const bool ok = booleanExact(a, b, BooleanOp::Subtract, out, error, o, &info);
            const auto returned = std::chrono::steady_clock::now();
            done = true;
            watcher.join();
            const double ms = std::chrono::duration<double, std::milli>(returned - flagged).count();
            std::printf("  cancel at %.0f%%  %s after %8.1f ms\n", double(at) * 100.0, ok ? "(finished first)" : "stopped", ms);
            CHECK(ok || info.cancelled);
            if (!ok) CHECK(ms < timeLimit(1500.0));
        }
        // The preview's path: copies of the shapes, combined (Subtract), without the touching-input clean-up.
        BooleanSceneOptions previewOptions;
        previewOptions.cleanTouching = false;
        double best = 1e30;
        for (int k = 0; k < 3; ++k) {
            const auto t0 = std::chrono::steady_clock::now();
            std::vector<BooleanOperand> ops(2);
            ops[0].mesh.positions = a.positions;
            ops[0].mesh.triangles = a.triangles;
            ops[1].mesh.positions = b.positions;
            ops[1].mesh.triangles = b.triangles;
            ops[1].mode = PartBoolean::Subtract;
            Mesh out;
            std::string error;
            CHECK(combineOperands(std::move(ops), previewOptions, out, error));
            best = std::min(best, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
        }
        std::printf("  preview   %8.1f ms  (copy + Subtract + topology)\n", best);
    }
}

namespace {

// Triangles with (almost) no area, or two corners a hair apart (a needle): twice the area against the longest side
// squared, and the shortest side against the Part's size.
size_t degenerateTriangles(const Mesh& m) {
    const double size = glm::length(glm::dvec3(m.bounds().extent()));
    size_t n = 0;
    for (const glm::uvec3& t : m.triangles) {
        const glm::dvec3 p0(m.positions[t.x]), p1(m.positions[t.y]), p2(m.positions[t.z]);
        const double a = glm::length(p1 - p0), b = glm::length(p2 - p1), c = glm::length(p0 - p2);
        const double l = std::max({a, b, c});
        if (!(l > 0.0) || std::min({a, b, c}) < 3e-6 * size || glm::length(glm::cross(p1 - p0, p2 - p0)) < 1e-6 * l * l) ++n;
    }
    return n;
}

// A box (a cube of `res` cells a side, stretched) from lo to hi.
Mesh boxAt(int res, const glm::vec3& lo, const glm::vec3& hi) {
    Mesh b = makeCube(res, 1.0f); // -0.5..0.5
    for (glm::vec3& p : b.positions) p = lo + (p + glm::vec3(0.5f)) * (hi - lo);
    b.recomputeAllNormals();
    return b;
}

// All three operations: closed, no zero-area triangle, and the volume when `volumes` gives it (Union, Subtract,
// Intersect; a negative entry skips the check, zero means nothing is left).
void checkCoincident(const char* label, const Mesh& a, const Mesh& b, const double (&volumes)[3]) {
    const BooleanOp ops[] = {BooleanOp::Union, BooleanOp::Subtract, BooleanOp::Intersect};
    for (int k = 0; k < 3; ++k) {
        Mesh out;
        std::string error;
        if (volumes[k] == 0.0) {
            CHECK(!booleanExact(a, b, ops[k], out, error));
            CHECK(error.find("overlap") != std::string::npos || error.find("nothing") != std::string::npos);
            continue;
        }
        CHECK(booleanExact(a, b, ops[k], out, error));
        CHECK(isWatertight(out));
        const size_t flat = degenerateTriangles(out);
        if (flat != 0) std::printf("  %s, %s: %zu zero-area triangles\n", label, booleanOpName(ops[k]), flat);
        CHECK(flat == 0);
        if (volumes[k] >= 0.0) CHECK(near(meshVolume(out), volumes[k], 1e-4));
    }
}

} // namespace

// Reported by fnord23: inputs that line up exactly left zero-area triangles (the nudge that tells them apart put each
// crossing a hair from the vertex or the crossing it really is).
TEST(boolean_invariant_coincident_no_degenerate_triangles) {
    // A cutter whose end face lies in the plane of a ring of the surface's vertices: the cube's grid has vertex lines
    // every 0.25, the box ends at x = 0.5, and its edges run through grid vertices of the cube's faces.
    {
        const Mesh a = makeCube(8); // -1..1
        const Mesh b = boxAt(2, {0.5f, -0.25f, -0.25f}, {3.0f, 0.5f, 0.5f});
        const double inside = 0.5 * 0.75 * 0.75, all = 2.5 * 0.75 * 0.75;
        checkCoincident("cutter on a vertex line", a, b, {8.0 + all - inside, 8.0 - inside, inside});
    }
    // The same on a round surface: a quad sphere's vertices on the cutter's walls, its end at a vertex ring's height.
    {
        const Mesh a = makeQuadSphere(8, 2.0f);
        float ring = 1e30f;
        for (const glm::vec3& p : a.positions)
            if (p.y > 0.2f) ring = std::min(ring, p.y);
        const Mesh b = boxAt(2, {-0.3f, ring, -0.3f}, {0.3f, 3.0f, 0.3f});
        checkCoincident("cutter on a ring of the sphere", a, b, {-1.0, -1.0, -1.0});
    }
    // Raised lettering: a stroke whose walls run through the surface's grid vertices.
    {
        const Mesh a = makeCube(8);
        const Mesh b = boxAt(1, {0.25f, 0.75f, -0.5f}, {0.75f, 1.25f, 0.5f});
        checkCoincident("lettering", a, b, {8.125, 7.875, 0.125});
    }
    // A peak whose tip rests on a vertex of the surface.
    {
        const Mesh a = makeCube(8);
        Mesh tip = makeCone(8, 1.0f);
        float lowest = 1e30f;
        glm::vec3 low(0.0f);
        for (const glm::vec3& p : tip.positions)
            if (p.y < lowest) lowest = p.y, low = p;
        for (glm::vec3& p : tip.positions) p += glm::vec3(0.25f - low.x, 1.0f - lowest, 0.25f - low.z);
        checkCoincident("peak tip on a vertex", a, tip, {-1.0, 8.0, 0.0});
        // A four-sided pyramid on the top's centre vertex: a point contact leaves the cube as it was.
        {
            Mesh pyramid = makeCone(4, 1.0f); // (apex up: turned over, its apex down)
            for (glm::vec3& p : pyramid.positions) p.y = -p.y;
            for (glm::uvec3& tri : pyramid.triangles) std::swap(tri.y, tri.z);
            float low = 1e30f;
            for (const glm::vec3& p : pyramid.positions) low = std::min(low, p.y);
            for (glm::vec3& p : pyramid.positions) p += glm::vec3(0.0f, 1.0f - low, 0.0f);
            Mesh out;
            std::string error;
            checkCoincident("pyramid tip on the top's centre", a, pyramid, {-1.0, 8.0, 0.0});
            CHECK(booleanExact(a, pyramid, BooleanOp::Subtract, out, error));
            CHECK(out.triangleCount() == a.triangleCount());
        }
        // The same tip on the middle of an edge, and in the middle of a face.
        for (const glm::vec3& at : {glm::vec3(0.125f, 1.0f, 0.25f), glm::vec3(0.125f, 1.0f, 0.125f)}) {
            Mesh t2 = tip;
            for (glm::vec3& p : t2.positions) p += glm::vec3(at.x - 0.25f, 0.0f, at.z - 0.25f);
            checkCoincident("peak tip on an edge or a face", a, t2, {-1.0, 8.0, 0.0});
        }
    }
}

// Cutters apart from each other go into one step (PartBoolean.cpp cutterSteps): the result is closed, with the same
// volume and surface (Hausdorff, both ways) as one cutter at a time, in list order, with cutters apart, cutters of one mode that meet, an Add that meets a later
// Subtract (order matters there), and an Intersect (everything after it waits for it).
TEST(boolean_invariant_scene_steps_match_one_at_a_time) {
    const Mesh base = makeQuadSphere(40, 2.0f);
    auto ball = [](const glm::vec3& at, float r) {
        Mesh m = makeIcosphere(2, r);
        for (glm::vec3& p : m.positions) p += at;
        return m;
    };
    struct Cut {
        Mesh mesh;
        PartBoolean mode;
    };
    const std::vector<std::vector<Cut>> scenes = {
        // apart: four Subtracts and two Adds around the sphere
        {{ball({1, 0, 0}, 0.3f), PartBoolean::Subtract}, {ball({-1, 0, 0}, 0.3f), PartBoolean::Subtract},
         {ball({0, 1, 0}, 0.3f), PartBoolean::Add}, {ball({0, -1, 0}, 0.3f), PartBoolean::Subtract},
         {ball({0, 0, 1}, 0.3f), PartBoolean::Add}, {ball({0, 0, -1}, 0.3f), PartBoolean::Subtract}},
        // two Subtracts that meet, then an Add over the hole they made and a Subtract through that Add
        {{ball({1, 0, 0}, 0.35f), PartBoolean::Subtract}, {ball({1, 0.25f, 0}, 0.35f), PartBoolean::Subtract},
         {ball({1.05f, 0.1f, 0}, 0.2f), PartBoolean::Add}, {ball({1.1f, 0.1f, 0}, 0.1f), PartBoolean::Subtract},
         {ball({-1, 0, 0}, 0.3f), PartBoolean::Add}},
        // an Intersect in the middle
        {{ball({1, 0, 0}, 0.3f), PartBoolean::Subtract}, {makeCube(4, 1.8f), PartBoolean::Intersect},
         {ball({0, 1, 0}, 0.3f), PartBoolean::Add}, {ball({-1, 0, 0}, 0.3f), PartBoolean::Subtract}},
    };
    for (const auto& cuts : scenes) {
        std::vector<BooleanOperand> ops(1);
        ops[0].mesh = base;
        Mesh oneByOne = base;
        for (size_t k = 0; k < cuts.size(); ++k) {
            BooleanOperand o;
            o.mesh = cuts[k].mesh;
            o.mode = cuts[k].mode;
            o.name = "cut " + std::to_string(k);
            ops.push_back(o);
            Mesh next;
            std::string error;
            const BooleanOp op = cuts[k].mode == PartBoolean::Add ? BooleanOp::Union
                               : cuts[k].mode == PartBoolean::Subtract ? BooleanOp::Subtract
                                                                       : BooleanOp::Intersect;
            CHECK(booleanExact(oneByOne, cuts[k].mesh, op, next, error));
            oneByOne = std::move(next);
        }
        Mesh grouped;
        std::string error;
        BooleanInfo info;
        CHECK(combineOperands(std::move(ops), BooleanSceneOptions{}, grouped, error, &info));
        CHECK(!info.voxel);
        CHECK(isWatertight(grouped));
        CHECK(near(meshVolume(grouped), meshVolume(oneByOne), 1e-6 * std::abs(meshVolume(oneByOne))));
        CHECK(measureDeviation(grouped, oneByOne).max < 1e-5f); // (the same surface, both ways)
    }
}

// The region run (BooleanOptions::region: triangles out of the other operand's box are kept as they are, the passes look
// at the rest) gives the result the full run gives: closed, the same volume and surface, no needles, on a bumpy sculpt
// with cutters around it and on flush plates over a box (shapes that touch).
TEST(boolean_invariant_region_run_matches_full_run) {
    Mesh bumpy = makeQuadSphere(60, 2.0f);
    for (glm::vec3& p : bumpy.positions) {
        const glm::vec3 n = glm::normalize(p);
        p = n * (1.0f + 0.06f * std::sin(7.0f * n.x) * std::sin(5.0f * n.y) + 0.02f * std::sin(23.0f * n.z + 3.0f * n.x));
    }
    Mesh plate = boxAt(1, {-0.2f, 0.5f, -0.2f}, {0.2f, 0.7f, 0.2f}); // its bottom face on the box's top face
    std::vector<std::pair<Mesh, std::vector<std::pair<Mesh, BooleanOp>>>> scenes;
    {
        std::vector<std::pair<Mesh, BooleanOp>> cuts;
        for (int k = 0; k < 6; ++k) {
            const float a = 1.047f * float(k);
            Mesh c = makeIcosphere(2, 0.25f);
            for (glm::vec3& p : c.positions) p += glm::vec3(std::cos(a), 0.3f * float(k % 2), std::sin(a));
            cuts.push_back({c, k % 3 == 2 ? BooleanOp::Union : BooleanOp::Subtract});
        }
        Mesh box = boxAt(2, {-0.15f, 0.8f, -0.15f}, {0.15f, 1.3f, 0.15f});
        cuts.push_back({box, BooleanOp::Subtract});
        scenes.push_back({bumpy, cuts});
    }
    scenes.push_back({boxAt(8, {-1, -0.5f, -1}, {1, 0.5f, 1}), {{plate, BooleanOp::Union},
                                                                 {boxAt(1, {0.5f, -0.2f, -0.1f}, {1.2f, 0.5f, 0.1f}), BooleanOp::Subtract}}});
    for (const auto& [base, cuts] : scenes) {
        Mesh region = base, full = base;
        for (const auto& [cut, op] : cuts) {
            BooleanOptions on, off;
            off.region = false;
            Mesh r, f;
            std::string error;
            BooleanInfo ri, fi;
            CHECK(booleanExact(region, cut, op, r, error, on, &ri));
            CHECK(booleanExact(full, cut, op, f, error, off, &fi));
            region = std::move(r);
            full = std::move(f);
        }
        CHECK(isWatertight(region));
        CHECK(near(meshVolume(region), meshVolume(full), 1e-6 * std::abs(meshVolume(full))));
        CHECK(measureDeviation(region, full).max < 1e-5f);
        CHECK(degenerateTriangles(region) <= degenerateTriangles(full));
    }
}

// Shapes that touch, in one run (MeshBoolean.cpp: the snapping run first): flush plates on a box and cutters ending on a
// vertex ring of a dense sphere come out closed, with the volume they must have, and with no more needle triangles
// than the plain run leaves.
TEST(boolean_invariant_touching_one_run) {
    // Twelve plates standing on the top face of a dense box, side by side, and twelve slots cut down from it.
    Mesh box = makeCube(24); // -1..1
    double volume = 8.0;
    for (int k = 0; k < 12; ++k) {
        const float x0 = -0.9f + 0.15f * float(k), x1 = x0 + 0.1f;
        const BooleanOp op = k % 2 ? BooleanOp::Subtract : BooleanOp::Union;
        const Mesh cut = op == BooleanOp::Union ? boxAt(1, {x0, 1.0f, -0.5f}, {x1, 1.2f, 0.5f})   // standing on the face
                                                : boxAt(1, {x0, 0.8f, -0.5f}, {x1, 1.0f, 0.5f}); // ending in it
        volume += (op == BooleanOp::Union ? 1.0 : -1.0) * 0.1 * 0.2 * 1.0;
        BooleanOptions plain;
        plain.cleanTouching = false;
        Mesh out, ref;
        std::string error;
        CHECK(booleanExact(box, cut, op, out, error));
        CHECK(booleanExact(box, cut, op, ref, error, plain));
        CHECK(isWatertight(out));
        CHECK(degenerateTriangles(out) <= degenerateTriangles(ref));
        box = std::move(out);
    }
    CHECK(near(meshVolume(box), volume, 1e-4));
    // A dense sphere with cutters whose ends lie on its vertex rings.
    Mesh sphere = makeQuadSphere(48, 2.0f);
    std::vector<float> rings;
    for (const glm::vec3& p : sphere.positions)
        if (p.y > 0.3f && p.y < 0.9f && std::abs(p.x) < 0.02f) rings.push_back(p.y);
    std::sort(rings.begin(), rings.end());
    CHECK(!rings.empty());
    const double before = meshVolume(sphere);
    Mesh cut = boxAt(2, {-0.2f, rings.front(), -0.2f}, {0.2f, 2.0f, 0.2f});
    BooleanOptions plain;
    plain.cleanTouching = false;
    Mesh out, ref;
    std::string error;
    CHECK(booleanExact(sphere, cut, BooleanOp::Subtract, out, error));
    CHECK(booleanExact(sphere, cut, BooleanOp::Subtract, ref, error, plain));
    CHECK(isWatertight(out));
    CHECK(degenerateTriangles(out) <= degenerateTriangles(ref));
    CHECK(meshVolume(out) < before);
    CHECK(near(meshVolume(out), meshVolume(ref), 1e-6 * before));
}

// A cutter with a blend takes a step of its own among cutters that are grouped (its fillet rounds its own seam): the
// scene Boolean gives what one cutter at a time gives.
TEST(boolean_invariant_scene_steps_blend_alone) {
    const Mesh base = makeQuadSphere(24, 2.0f);
    std::vector<BooleanOperand> ops(1);
    ops[0].mesh = base;
    Mesh oneByOne = base;
    const glm::vec3 at[3] = {{1, 0, 0}, {-1, 0, 0}, {0, 0, 1}};
    for (int k = 0; k < 3; ++k) {
        BooleanOperand o;
        o.mesh = makeIcosphere(2, 0.3f);
        for (glm::vec3& p : o.mesh.positions) p += at[k];
        o.mode = PartBoolean::Subtract;
        o.blend = k == 1 ? 0.05f : 0.0f;
        o.name = "cut " + std::to_string(k);
        BooleanOptions step;
        step.blend = o.blend;
        Mesh next;
        std::string error;
        CHECK(booleanExact(oneByOne, o.mesh, BooleanOp::Subtract, next, error, step));
        oneByOne = std::move(next);
        ops.push_back(std::move(o));
    }
    Mesh grouped;
    std::string error;
    CHECK(combineOperands(std::move(ops), BooleanSceneOptions{}, grouped, error));
    CHECK(isWatertight(grouped));
    CHECK(near(meshVolume(grouped), meshVolume(oneByOne), 1e-5 * std::abs(meshVolume(oneByOne))));
    CHECK(measureDeviation(grouped, oneByOne).max < 1e-4f);
}

// #256: the quads of the Parts a Boolean combines stay quads away from the cut (Mesh::quadPartners, which the exporters
// and the Blender bridge read; a result without pairs came out as scattered triangles). Union, Subtract and a blended
// Union, through the scene Boolean, the exact run alone, and the OBJ file the result is written to.
TEST(boolean_invariant_quads_stay_quads) {
    auto quadFaces = [](const Mesh& m) {
        size_t quads = 0, tris = 0;
        for (uint32_t t = 0; t < m.triangleCount(); ++t) {
            glm::uvec4 q;
            const int corners = m.exportFace(t, q);
            quads += corners == 4;
            tris += corners == 3;
        }
        return std::pair<size_t, size_t>(quads, tris);
    };
    size_t sharpQuads = 0;
    for (int variant = 0; variant < 4; ++variant) {
        const PartBoolean mode = variant == 1 ? PartBoolean::Subtract : PartBoolean::Add;
        Document doc;
        doc.setMesh(makeQuadSphere(24, 2.0f), "Base");
        doc.addPart(moved(makeCube(6, 0.8f), {0.9f, 0.2f, 0.1f}), "Block", false);
        CHECK(doc.partMesh(0).quadCount() * 2 == doc.partMesh(0).triangleCount());
        doc.parts[0].boolean = PartBoolean::Add;
        doc.parts[1].boolean = mode;
        if (variant == 3) doc.parts[1].booleanBlend = 0.08f;
        CHECK(makeBooleanMesh(doc, BooleanSceneOptions{}).ok);
        const Mesh& r = doc.partMesh(doc.activePart);
        CHECK(isWatertight(r));
        const auto [quads, tris] = quadFaces(r);
        // (a cut touches a few hundred triangles of 7000: the rest are quads, in pairs that share an edge; the fillet of a
        // blend adds triangles of its own, so there the quads that stay are counted against the sharp result's)
        if (variant == 0) sharpQuads = quads;
        CHECK(variant == 3 ? quads * 100 >= sharpQuads * 80 : quads * 2 >= r.triangleCount() * 8 / 10);
        CHECK(quads * 2 + tris == r.triangleCount());
        if (variant == 0) {
            const std::string path = "boolean_quads_256.obj";
            std::string error;
            CHECK(saveObj(path, r, error));
            Mesh back;
            CHECK(loadObj(path, back, error));
            std::remove(path.c_str());
            CHECK(back.quadCount() == quads);
        }
    }
    // The exact run alone, and a chain: the result of one step is the base of the next.
    Mesh base = makeCube(10, 2.0f);
    Mesh chain = base;
    for (int k = 0; k < 3; ++k) {
        Mesh next;
        std::string error;
        const Mesh cutter = moved(makeCube(2, 0.5f), {0.8f * float(k) - 0.8f, 0.9f, 0.0f});
        CHECK(booleanExact(chain, cutter, BooleanOp::Subtract, next, error));
        chain = std::move(next);
    }
    CHECK(chain.quadCount() * 2 >= chain.triangleCount() * 7 / 10);
}

// The result's vertices are numbered in the order its triangles first use them (MeshBoolean.cpp, the mesh): later steps
// read that order (Quad Remesh's Fuse Overlapping Pieces left a folded edge on macOS when it changed), so the parallel
// numbering must give what a scan of the triangles would, the region run and the whole run alike.
TEST(boolean_invariant_vertices_in_first_use_order) {
    const Mesh a = makeQuadSphere(40, 2.0f);
    for (BooleanOp op : {BooleanOp::Subtract, BooleanOp::Union, BooleanOp::Intersect})
        for (bool region : {true, false}) {
            const Mesh b = moved(makeIcosphere(3, 0.5f), {0.8f, 0.3f, 0.2f});
            BooleanOptions o;
            o.region = region;
            Mesh out;
            std::string error;
            CHECK(booleanExact(a, b, op, out, error, o));
            uint32_t next = 0;
            bool inOrder = true;
            std::vector<uint8_t> seen(out.positions.size(), 0);
            for (const glm::uvec3& t : out.triangles)
                for (int k = 0; k < 3; ++k) {
                    if (seen[t[k]]) continue;
                    seen[t[k]] = 1;
                    inOrder = inOrder && t[k] == next++;
                }
            CHECK(inOrder);
            CHECK(next == out.positions.size());
        }
}

// The view's orbit and Frame bounds (member report 12-10): the cutters of a Boolean (Subtract, Intersect) don't count; Adds
// do (they are in the result); a cutter that sticks out beyond the base never moves the bounds or the Frame sphere.
// Two far cutters, one of them picked to work on: only that one counts; the other stays out of the bounds (the base's own
// with the picked cutter's reach added, never the whole spread).
TEST(boolean_cutters_bounds_with_one_cutter_picked) {
    Document doc;
    doc.setMesh(makeCube(4), "Base");
    doc.addPart(moved(makeCube(2, 1.0f), {5.0f, 0.0f, 0.0f}), "East", false);
    doc.addPart(moved(makeCube(2, 1.0f), {-9.0f, 0.0f, 0.0f}), "West", false);
    CHECK(run(doc, "part_boolean", {{"name", std::string("Base")}, {"mode", std::string("add")}}).ok);
    CHECK(run(doc, "part_boolean", {{"name", std::string("East")}, {"mode", std::string("subtract")}}).ok);
    CHECK(run(doc, "part_boolean", {{"name", std::string("West")}, {"mode", std::string("subtract")}}).ok);
    std::vector<int> skip = booleanCutterParts(doc);
    CHECK(skip.size() == 2);
    const AABB base = doc.visibleBounds(skip); // (no cutter picked: the base's own)
    CHECK(base.min.x > -2.0f && base.max.x < 2.0f);
    skip.erase(std::remove(skip.begin(), skip.end(), 1), skip.end()); // East picked
    const AABB east = doc.visibleBounds(skip);
    CHECK(east.max.x > 5.0f && east.min.x > -2.0f); // (West stays out)
}

// The camera's pick (orbit pivot, centre on the pointer): a ray over a cutter the view leaves out meets the base behind it,
// not the cutter; with nothing skipped the cutter is the nearest.
TEST(boolean_cutters_skipped_by_the_camera_pick) {
    Document doc;
    doc.setMesh(makeCube(4), "Base");
    doc.addPart(moved(makeCube(2, 0.5f), {0.0f, 0.0f, 1.0f}), "Cutter", false);
    CHECK(run(doc, "part_boolean", {{"name", std::string("Base")}, {"mode", std::string("add")}}).ok);
    CHECK(run(doc, "part_boolean", {{"name", std::string("Cutter")}, {"mode", std::string("subtract")}}).ok);
    doc.syncBvh();
    const std::vector<int> cutters = booleanCutterParts(doc);
    CHECK(cutters.size() == 1);
    const glm::vec3 origin(0.0f, 0.0f, 10.0f), dir(0.0f, 0.0f, -1.0f);
    RayHit hit;
    CHECK(nearestPartOnRayExcept(doc, origin, dir, {}, hit) == cutters[0]);
    CHECK(hit.position.z > 1.2f); // (the cutter's face, in front of the base)
    CHECK(nearestPartOnRayExcept(doc, origin, dir, cutters, hit) == 0);
    CHECK(hit.position.z < 1.2f);
}

TEST(boolean_cutters_left_out_of_view_bounds) {
    Document doc;
    doc.setMesh(makeCube(4), "Base");
    doc.addPart(moved(makeCube(2, 1.0f), {5.0f, 0.0f, 0.0f}), "Far cutter", false);
    doc.addPart(moved(makeCube(2, 1.0f), {0.0f, 5.0f, 0.0f}), "Wing", false);
    CHECK(booleanCutterParts(doc).empty()); // (nobody takes part yet)
    CHECK(run(doc, "part_boolean", {{"name", std::string("Base")}, {"mode", std::string("add")}}).ok);
    CHECK(run(doc, "part_boolean", {{"name", std::string("Far cutter")}, {"mode", std::string("subtract")}}).ok);
    const std::vector<int> cutters = booleanCutterParts(doc);
    CHECK(cutters.size() == 1 && cutters[0] == 1);
    const AABB all = doc.visibleBounds();
    const AABB own = doc.visibleBounds(cutters);
    CHECK(all.max.x > 5.0f);                 // (every shown Part: the cutter's reach)
    CHECK(own.max.x < 2.0f && own.min.x > -2.0f); // (the base's own)
    glm::vec3 centre;
    float radius = 0.0f;
    doc.shownSphere(-1, centre, radius);
    CHECK(centre.x > 1.0f);
    doc.shownSphere(-1, centre, radius, cutters);
    CHECK(std::abs(centre.x) < 0.05f && radius < 4.0f);
    // An Add Part is part of the result: it stays in the bounds. Intersect is a cutter again.
    CHECK(run(doc, "part_boolean", {{"name", std::string("Wing")}, {"mode", std::string("add")}}).ok);
    CHECK(booleanCutterParts(doc).size() == 1);
    CHECK(doc.visibleBounds(booleanCutterParts(doc)).max.y > 5.0f);
    CHECK(run(doc, "part_boolean", {{"name", std::string("Wing")}, {"mode", std::string("intersect")}}).ok);
    CHECK(booleanCutterParts(doc).size() == 2);
    // The base alone with a cutter hidden: not a Boolean, nothing left out.
    doc.parts[1].visible = false;
    doc.parts[2].visible = false;
    CHECK(booleanCutterParts(doc).empty());
}

// A piece inserted into a Part is a shell of its own that runs through the Part's surface. Where a cutter met it, the exact Boolean
// said "runs through itself" and the voxel fallback remeshed the whole result as blocky voxels. The Part's shells are united first
// now: the result stays exact, at the base's own resolution, the same surface as base + piece - cutter done by hand.
namespace {

struct InsertScene {
    Document doc;
    size_t baseTriangles = 0;
};

// Base (Add) with a Subtract ball at (1, 0, 0), then a sphere inserted at `at` (the surface, normal along `at`) into the Part `into`.
InsertScene insertScene(const glm::vec3& at, float size, const char* into) {
    InsertScene s;
    s.doc.setMesh(makeQuadSphere(60, 2.0f), "Base");
    Mesh cut = makeIcosphere(2, 0.3f);
    for (glm::vec3& p : cut.positions) p += glm::vec3(1.0f, 0.0f, 0.0f);
    s.doc.addPart(std::move(cut), "Cutter", false);
    CHECK(run(s.doc, "part_boolean", {{"name", std::string("Base")}, {"mode", std::string("add")}}).ok);
    CHECK(run(s.doc, "part_boolean", {{"name", std::string("Cutter")}, {"mode", std::string("subtract")}}).ok);
    s.baseTriangles = s.doc.partMesh(0).triangleCount();
    s.doc.selectPart(s.doc.findPart(into));
    const glm::vec3 n = glm::normalize(at);
    CHECK(run(s.doc, "insert_primitive",
              {{"type", std::string("sphere")}, {"x", double(at.x)}, {"y", double(at.y)}, {"z", double(at.z)}, {"nx", double(n.x)},
               {"ny", double(n.y)}, {"nz", double(n.z)}, {"size", double(size)}}).ok);
    return s;
}

// The Part's shells united by hand (largest first), as the reference.
Mesh unitedShells(const Mesh& m) {
    std::vector<Mesh> shells = splitIntoParts(m);
    CHECK(shells.size() == 2);
    Mesh out = shells[0];
    for (size_t k = 1; k < shells.size(); ++k) {
        Mesh next;
        std::string error;
        CHECK(booleanExact(out, shells[k], BooleanOp::Union, next, error));
        out = std::move(next);
    }
    return out;
}

void checkInsertedPieceStaysExact(const glm::vec3& at, float size, const char* into, bool preview) {
    InsertScene s = insertScene(at, size, into);
    Document& doc = s.doc;
    CHECK(splitIntoParts(doc.partMesh(doc.findPart(into))).size() == 2); // (the piece is a shell of the Part, running through it)
    BooleanSceneOptions options;
    if (preview) { // (the live preview: welded, quick, a coarse voxel fallback; the shapes only)
        options.weld = true;
        options.cleanTouching = false;
        options.voxelResolution = 128;
    }
    Mesh out;
    std::string error;
    BooleanInfo info;
    CHECK(combineOperands(booleanOperands(doc, preview), options, out, error, &info));
    CHECK(!info.voxel);
    CHECK(isWatertight(out));
    // Not a voxel surface: the base's own triangles (a voxel result at 128 or 256 cells is several times as many), no coarse facets.
    CHECK(out.triangleCount() > s.baseTriangles * 9 / 10 && out.triangleCount() < s.baseTriangles * 11 / 10);
    // The same surface as the shells united, then the cutter taken out, by hand.
    Mesh base = doc.partMesh(0), cutter = doc.partMesh(1);
    if (std::string(into) == "Base") base = unitedShells(base);
    else cutter = unitedShells(cutter);
    Mesh expected;
    CHECK(booleanExact(base, cutter, BooleanOp::Subtract, expected, error));
    CHECK(near(meshVolume(out), meshVolume(expected), 1e-4 * std::abs(meshVolume(expected))));
    CHECK(measureDeviation(out, expected).max < 1e-4f);
}

} // namespace

TEST(boolean_invariant_insert_into_base_at_a_cutter_stays_exact) {
    checkInsertedPieceStaysExact({0.95f, 0.3f, 0.0f}, 0.2f, "Base", false); // (over the cutter's rim)
    checkInsertedPieceStaysExact({0.95f, 0.3f, 0.0f}, 0.2f, "Base", true);
}

TEST(boolean_invariant_insert_into_cutter_stays_exact) {
    checkInsertedPieceStaysExact({1.0f, 0.3f, 0.0f}, 0.2f, "Cutter", false);
    checkInsertedPieceStaysExact({1.0f, 0.3f, 0.0f}, 0.2f, "Cutter", true);
}

// Make Boolean Mesh says exact, and a cutter that is hidden takes no part (the base is as it was, never a voxel surface).
TEST(boolean_invariant_insert_at_a_cutter_make_mesh_and_hidden_cutter) {
    InsertScene s = insertScene({0.95f, 0.3f, 0.0f}, 0.2f, "Base");
    Document& doc = s.doc;
    CHECK(booleanPartIndices(doc).size() == 2);
    doc.parts[1].visible = false; // (hidden: only the base takes part, nothing to combine)
    CHECK(booleanPartIndices(doc).size() == 1);
    CHECK(!makeBooleanMesh(doc, BooleanSceneOptions{}).ok);
    doc.parts[1].visible = true;
    const CommandResult r = makeBooleanMesh(doc, BooleanSceneOptions{});
    CHECK(r.ok);
    CHECK(r.message.find("(exact") != std::string::npos);
    CHECK(r.message.find("voxel") == std::string::npos);
    CHECK(doc.partMesh(doc.activePart).triangleCount() < s.baseTriangles * 11 / 10);
}

// Geometric invariant for Parts with two faces in one plane: every result is closed, has the exact volume, and no
// edge is longer than the inputs' longest.
TEST(boolean_flush_faces_invariant) {
    auto box = [](glm::vec3 lo, glm::vec3 hi) {
        Mesh m = makeCube(4);
        const AABB b = m.bounds();
        for (glm::vec3& p : m.positions) p = lo + (p - b.min) / b.extent() * (hi - lo);
        m.recomputeAllNormals();
        return m;
    };
    auto longest = [](const Mesh& m) {
        float l = 0;
        for (const glm::uvec3& t : m.triangles)
            for (int k = 0; k < 3; ++k) l = std::max(l, glm::distance(m.positions[t[k]], m.positions[t[(k + 1) % 3]]));
        return l;
    };
    const Mesh a = box({-1, -1, -1}, {1, 1, 1}), b = box({0.3f, 0.4f, -1}, {1.7f, 1.6f, 1});
    const float limit = std::max(longest(a), longest(b)) * 1.001f;
    const struct { BooleanOp op; double volume; } want[] = {
        {BooleanOp::Union, 10.52}, {BooleanOp::Subtract, 7.16}, {BooleanOp::Intersect, 0.84}};
    for (const auto& w : want) {
        Mesh out;
        std::string error;
        CHECK(booleanExact(a, b, w.op, out, error));
        CHECK(isWatertight(out));
        CHECK(near(meshVolume(out), w.volume, 1e-3));
        CHECK(longest(out) <= limit);
    }
}

// Three faces of the second box lie in planes of the first one's cage, and edges lying in such a plane cross it nowhere in particular. Two of
// those were taken for one crossing (both marked "no place", so no distance apart): Intersect came out closed with 0.573 of its 0.75.
TEST(boolean_flush_faces_invariant_edges_in_a_plane_are_not_one_crossing) {
    const Mesh a = makeCube(1);
    Mesh b = makeCube(2);
    for (glm::vec3& p : b.positions) p = p * glm::vec3(0.5f, 0.75f, 1.0f) + glm::vec3(0.5f, 1.0f, 1.0f);
    b.recomputeAllNormals();
    const struct { BooleanOp op; double volume; } want[] = {{BooleanOp::Union, 10.25}, {BooleanOp::Subtract, 7.25}, {BooleanOp::Intersect, 0.75}};
    for (const auto& w : want) {
        Mesh out;
        std::string error;
        BooleanOptions exact;
        exact.voxelFallback = false;
        CHECK(booleanExact(a, b, w.op, out, error, exact));
        CHECK(isWatertight(out));
        std::printf("  volume %.5f, wanted %.5f\n", meshVolume(out), w.volume);
        CHECK(near(meshVolume(out), w.volume, 1e-4));
    }
}

// A shape standing on the other Part's flat face touches it and no more: Intersect leaves nothing, Union and Subtract the whole volumes.
// At a cone's rim the tall sides outweighed the base, the nudge pushed the rim into the face, and Intersect left a skin without thickness.
// The rim's points a hair to the side (a float's smallest steps, as another system's sin and cos give them), both Parts turned, either one first, and base on base.
TEST(boolean_invariant_a_shape_standing_on_a_face_only_touches_it) {
    std::mt19937 rng(11);
    constexpr int kShifts = 40;
    int wrong[3] = {}, runs = 0;
    auto check = [&](const Mesh& a, const Mesh& b, double va, double vb) { // (either of the two can be the one that is nudged)
        const BooleanOp ops[] = {BooleanOp::Union, BooleanOp::Subtract, BooleanOp::Intersect};
        const double volumes[] = {va + vb, va, 0.0};
        ++runs;
        for (int k = 0; k < 3; ++k) {
            Mesh out;
            std::string error;
            BooleanOptions exact;
            exact.voxelFallback = false;
            const bool some = booleanExact(a, b, ops[k], out, error, exact);
            if (k == 2 ? some : !some || !isWatertight(out) || !near(meshVolume(out), volumes[k], 1e-4)) ++wrong[k];
        }
    };
    const Mesh a = makeCube(8); // -1..1
    // A cone on the plane y = 1, its points a hair to the side.
    auto standing = [&](int segments, const glm::vec2& at) {
        Mesh c = makeCone(segments, 1.0f);
        const float low = c.bounds().min.y;
        for (glm::vec3& p : c.positions) {
            for (int k : {0, 2})
                if (const int step = int(rng() % 3) - 1; step != 0) p[k] = std::nextafter(p[k], float(step) * 9.0f);
            p += glm::vec3(at.x, 1.0f - low, at.y);
        }
        return c;
    };
    for (const glm::vec2& at : {glm::vec2(0.25f, 0.25f), glm::vec2(0.125f, 0.25f), glm::vec2(0.125f, 0.125f)}) // on a vertex, an edge, a face
        for (int i = 0; i < kShifts; ++i) {
            const Mesh b = standing(8, at);
            check(a, b, 8.0, meshVolume(b));
            check(b, a, meshVolume(b), 8.0);
        }
    // Two cones base to base: the same rim (but for the hair), another number of sides, and set off to the side.
    for (int kind = 0; kind < 3; ++kind)
        for (int i = 0; i < kShifts; ++i) {
            const Mesh up = standing(8, {0.0f, 0.0f});
            Mesh down = standing(kind == 1 ? 12 : 8, kind == 2 ? glm::vec2(0.2f, 0.1f) : glm::vec2(0.0f));
            for (glm::vec3& p : down.positions) p.y = 2.0f - p.y;
            for (glm::uvec3& t : down.triangles) std::swap(t.y, t.z);
            check(up, down, meshVolume(up), meshVolume(down));
            check(down, up, meshVolume(down), meshVolume(up));
        }
    for (int i = 0; i < 60; ++i) {
        Mesh turnedA = a, b = i % 3 == 0 ? makeCone(16, 1.0f) : i % 3 == 1 ? makeCylinder(12, 1.0f) : makeCone(5, 1.3f);
        const float low = b.bounds().min.y;
        for (glm::vec3& p : b.positions) p += glm::vec3(0.1f * float(i % 7) - 0.3f, 1.0f - low, 0.13f * float(i % 5) - 0.2f);
        const double vb = meshVolume(b), angle = 0.37 * (i + 1);
        const glm::dvec3 axis = glm::normalize(glm::dvec3(1.0 + i % 4, 2.0 - i % 3, 0.5 + i % 5));
        for (Mesh* m : {&turnedA, &b})
            for (glm::vec3& p : m->positions) {
                const glm::dvec3 q(p);
                p = glm::vec3(q * std::cos(angle) + glm::cross(axis, q) * std::sin(angle) + axis * glm::dot(axis, q) * (1.0 - std::cos(angle)));
            }
        check(turnedA, b, 8.0, vb);
        check(b, turnedA, vb, 8.0);
    }
    std::printf("  of %d: wrong Union %d, Subtract %d, Intersect %d\n", runs, wrong[0], wrong[1], wrong[2]);
    CHECK(wrong[0] == 0);
    CHECK(wrong[1] == 0);
    CHECK(wrong[2] == 0);
}

// A sheet only a few times thicker than what counts as one place (1e-5 of the size) is a real one: all three operations keep it.
TEST(boolean_invariant_a_thin_sheet_stays) {
    const Mesh a = makeCube(4); // -1..1
    for (const double thickness : {8e-5, 1.3e-4, 2.1e-4, 4e-3}) { // (2, 3, 5 and 100 times)
        const float bottom = float(1.0 - thickness);
        const Mesh b = boxAt(3, {-0.5f, bottom, -0.5f}, {0.5f, bottom + 1.0f, 0.5f});
        const double sheet = 1.0 - double(bottom);
        const struct { BooleanOp op; double volume; } want[] = {
            {BooleanOp::Union, 9.0 - sheet}, {BooleanOp::Subtract, 8.0 - sheet}, {BooleanOp::Intersect, sheet}};
        for (const auto& w : want) {
            Mesh out;
            std::string error;
            BooleanOptions exact;
            exact.voxelFallback = false;
            CHECK(booleanExact(a, b, w.op, out, error, exact));
            CHECK(isWatertight(out));
            CHECK(near(meshVolume(out), w.volume, 0.05 * sheet));
        }
    }
}
