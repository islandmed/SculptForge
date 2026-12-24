// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The Blender bridge (io/BlenderBridge.h): manifest parsing, axes, and a round trip through the exchange
// folder with blender_receive / blender_send. tests/blender/test_exchange.py does the same from the add-on's
// side (its Python writer and reader against sculptforge-cli).
#include "TestHarness.h"

#include "core/Commands.h"
#include "core/Multires.h"
#include "core/Primitives.h"
#include "io/BlenderBridge.h"
#include "core/Parts.h"
#include "io/BridgeCommands.h"
#include "io/BridgeIO.h"
#include "io/BridgeProtocol.h"
#include "io/PlyIO.h"

#include <glm/gtc/matrix_transform.hpp>

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>

using namespace sf;

namespace {

namespace fs = std::filesystem;

void writeText(const fs::path& p, const std::string& text) {
    fs::create_directories(p.parent_path());
    std::ofstream f(p, std::ios::binary);
    f << text;
}

float maxDistance(const std::vector<glm::vec3>& a, const std::vector<glm::vec3>& b) {
    if (a.size() != b.size()) return 1e30f;
    float d = 0.0f;
    for (size_t i = 0; i < a.size(); ++i) d = std::max(d, glm::length(a[i] - b[i]));
    return d;
}

// A Blender matrix_world: rotation, non-uniform scale, translation (Z-up).
glm::dmat4 blenderMatrix(double sx) {
    glm::dmat4 m = glm::translate(glm::dmat4(1.0), glm::dvec3(1.5, -2.0, 0.75));
    m = glm::rotate(m, glm::radians(33.0), glm::normalize(glm::dvec3(1.0, 2.0, 0.5)));
    return glm::scale(m, glm::dvec3(sx, 0.5, 1.25));
}

std::string matrixJson(const glm::dmat4& m) {
    std::string s = "[";
    for (int r = 0; r < 4; ++r) {
        s += r ? ", [" : "[";
        for (int c = 0; c < 4; ++c) {
            char v[40];
            std::snprintf(v, sizeof v, "%.17g", m[c][r]);
            s += (c ? ", " : "") + std::string(v);
        }
        s += "]";
    }
    return s + "]";
}

} // namespace

TEST(blender_manifest_parse_and_write) {
    BridgeManifest m;
    std::string err;
    const std::string text = R"({"format": "sculptforge-bridge", "version": 1, "revision": 7, "sender": "blender",
        "sender_version": "4.2.3", "objects": [
          {"name": "Suzanne.001 ü", "file": "r7_000.Bridge",
           "matrix_world": [[1, 0, 0, 5], [0, 0, -1, 6], [0, 1, 0, 7], [0, 0, 0, 1]]},
          {"name": "Plain", "file": "r7_001.Bridge"}]})";
    CHECK(parseBridgeManifest(text, m, err));
    CHECK(m.revision == 7 && m.sender == "blender" && m.senderVersion == "4.2.3" && m.objects.size() == 2);
    CHECK(m.objects[0].name == "Suzanne.001 ü" && m.objects[0].hasMatrix && !m.objects[1].hasMatrix);
    // Rows as Blender prints them: the translation is the last column.
    CHECK(m.objects[0].matrix[3][0] == 5.0 && m.objects[0].matrix[3][1] == 6.0 && m.objects[0].matrix[3][2] == 7.0);
    CHECK(m.objects[0].matrix[2][1] == -1.0 && m.objects[0].matrix[1][2] == 1.0);

    // Written and read back unchanged (full double precision).
    m.objects[0].matrix[0][0] = 0.1234567890123456789;
    BridgeManifest back;
    CHECK(parseBridgeManifest(writeBridgeManifest(m), back, err));
    CHECK(back.revision == 7 && back.objects.size() == 2 && back.objects[0].name == m.objects[0].name);
    CHECK(back.objects[0].matrix == m.objects[0].matrix && back.objects[1].file == "r7_001.Bridge");

    // Refused: other JSON, newer versions, files outside the folder, broken matrices.
    CHECK(!parseBridgeManifest("{\"format\": \"other\"}", back, err));
    CHECK(!parseBridgeManifest("not json", back, err));
    // (Raw strings stay out of CHECK: MSVC can't stringize them inside a macro argument.)
    const std::string newer = R"({"format": "sculptforge-bridge", "version": 3, "objects": []})";
    CHECK(!parseBridgeManifest(newer, back, err));
    CHECK(err.find("newer") != std::string::npos);
    const std::string badStart = R"({"format": "sculptforge-bridge", "objects": [{"name": "x", "file": ")";
    for (const char* bad : {"../x.Bridge", "a/b.Bridge", "c:\\\\x.Bridge", ".."}) {
        const std::string text = badStart + bad + "\"}]}";
        CHECK(!parseBridgeManifest(text, back, err));
    }
    const std::string badMatrix =
        R"({"format": "sculptforge-bridge", "objects": [{"name": "x", "file": "a.Bridge", "matrix_world": [[1, 0, 0]]}]})";
    CHECK(!parseBridgeManifest(badMatrix, back, err));
}

TEST(blender_axes) {
    // Blender Z-up -> SculptForge Y-up, metres both: up stays up, Blender's front (-Y) faces the SculptForge camera (+Z).
    CHECK(blenderToSculptForge({0, 0, 1}) == glm::dvec3(0, 1, 0));
    CHECK(blenderToSculptForge({0, -1, 0}) == glm::dvec3(0, 0, 1));
    CHECK(blenderToSculptForge({1, 0, 0}) == glm::dvec3(1, 0, 0));
    CHECK(sculptForgeToBlender(blenderToSculptForge({0.3, -0.7, 2.0})) == glm::dvec3(0.3, -0.7, 2.0));
    // Matrices convert so that converting then moving == moving then converting.
    const glm::dmat4 mb = blenderMatrix(2.0), ms = blenderMatrixToSculptForge(mb);
    const glm::dvec3 p(0.25, -1.5, 3.0);
    const glm::dvec3 a = blenderToSculptForge(glm::dvec3(mb * glm::dvec4(p, 1.0)));
    const glm::dvec3 b = glm::dvec3(ms * glm::dvec4(blenderToSculptForge(p), 1.0));
    CHECK(glm::length(a - b) < 1e-12);
    CHECK(std::abs(glm::determinant(ms) - glm::determinant(mb)) < 1e-12);
}

TEST(blender_bridge_round_trip) {
    const fs::path root = fs::temp_directory_path() / "sf_blender_bridge";
    fs::remove_all(root);
    const std::string folder = root.string();
    CommandRegistry reg;
    std::string err;

    // What the add-on writes: object-space meshes as Bridge (here written by SculptForge's own writer, whose
    // file holds Blender local coordinates for a mesh given in SculptForge axes) and each matrix_world.
    Mesh cube = makeCube(3); // quads
    Mesh ball = makeIcosphere(2);
    ball.ensureFaceGroups();
    for (uint32_t t = 0; t < ball.triangleCount(); ++t) ball.facegroups[t] = t % 3;
    ball.uvs.assign(ball.triangleCount() * 3, glm::vec2(0.25f, 0.75f));
    const fs::path inbox = root / "to_sculptforge";
    fs::create_directories(inbox);
    CHECK(saveBridge((inbox / "r3_000.Bridge").string(), cube, "Cube", err));
    CHECK(saveBridge((inbox / "r3_001.Bridge").string(), ball, "Ball", err));
    const glm::dmat4 mCube = blenderMatrix(1.0), mBall = blenderMatrix(-1.0); // the ball is mirrored
    writeText(inbox / "manifest.json",
              R"({"format": "sculptforge-bridge", "version": 1, "revision": 3, "sender": "blender", "objects": [
                 {"name": "Cube", "file": "r3_000.Bridge", "matrix_world": )" + matrixJson(mCube) + R"(},
                 {"name": "Ball ü", "file": "r3_001.Bridge", "matrix_world": )" + matrixJson(mBall) + "}]}");
    CHECK(bridgeRevision(inbox.string()) == 3);

    // Into a fresh scene: the cube replaces it (renamed after the object), the ball is added.
    Document doc = makeDoc(makeIcosphere(1));
    CommandResult r = reg.execute(doc, "blender_receive", {{"folder", folder}});
    CHECK(r.ok && r.message.find("Received 2 objects") != std::string::npos);
    CHECK(doc.partCount() == 2 && doc.activePart == 0);
    CHECK(doc.parts[0].name == "Cube" && doc.bridgeName == "Cube");
    CHECK(doc.parts[1].name == "Ball ü" && doc.parts[1].data->bridgeName == "Ball ü");
    CHECK(doc.mesh.quadCount() == cube.quadCount() && doc.mesh.quadCount() > 0);
    CHECK(doc.partMesh(1).facegroups.size() == ball.triangleCount() && doc.partMesh(1).hasUvs());
    // Placed as in Blender's scene: p_sf = A * M_blender * A^-1 * p.
    const glm::dmat4 placed = blenderMatrixToSculptForge(mCube);
    std::vector<glm::vec3> expect;
    for (const glm::vec3& p : cube.positions) expect.push_back(glm::vec3(placed * glm::dvec4(glm::dvec3(p), 1.0)));
    CHECK(maxDistance(doc.mesh.positions, expect) < 1e-5f);

    // Sculpt, then send back: world space, under the exact Blender names, faces exactly as they came.
    doc.mesh.positions[0] += glm::vec3(0.0f, 0.1f, 0.0f);
    r = reg.execute(doc, "blender_send", {{"folder", folder}});
    CHECK(r.ok);
    BridgeManifest sent;
    CHECK(readBridgeManifest(bridgeManifestPath(blenderOutbox(folder)), sent, err));
    CHECK(sent.revision == 1 && sent.sender == "sculptforge" && sent.objects.size() == 2);
    CHECK(sent.objects[0].name == "Cube" && sent.objects[1].name == "Ball ü" && !sent.objects[0].hasMatrix);
    Mesh cubeBack, ballBack;
    CHECK(loadBridge((root / "to_blender" / sent.objects[0].file).string(), cubeBack, err));
    CHECK(loadBridge((root / "to_blender" / sent.objects[1].file).string(), ballBack, err));
    CHECK(maxDistance(cubeBack.positions, doc.mesh.positions) < 1e-6f);
    // (Bridge quads come in split as (a,b,c) + (a,c,d): compare with the Part as it was received.)
    CHECK(cubeBack.triangles == doc.mesh.triangles && cubeBack.quadCount() == cube.quadCount());
    CHECK(ballBack.triangles == ball.triangles && ballBack.facegroups == ball.facegroups && ballBack.uvs == ball.uvs);
    // Undoing the placement gives the object-space mesh back (what the add-on does with matrix_world).
    const glm::dmat4 unplace = glm::inverse(blenderMatrixToSculptForge(mBall));
    std::vector<glm::vec3> local;
    for (const glm::vec3& p : ballBack.positions) local.push_back(glm::vec3(unplace * glm::dvec4(glm::dvec3(p), 1.0)));
    CHECK(maxDistance(local, ball.positions) < 1e-5f);

    // Blender sends the cube again: it updates its Part (undoably) instead of adding one.
    writeText(inbox / "manifest.json", R"({"format": "sculptforge-bridge", "revision": 4, "objects": [
                 {"name": "Cube", "file": "r3_000.Bridge"}]})");
    r = reg.execute(doc, "blender_receive", {{"folder", folder}});
    CHECK(r.ok && doc.partCount() == 2 && doc.activePart == 0);
    CHECK(maxDistance(doc.mesh.positions, cube.positions) < 1e-6f); // no matrix: as stored
    CHECK(doc.undo.canUndo());

    // A second send: the next revision, the first send's files removed.
    const std::string firstFile = sent.objects[0].file;
    CHECK(reg.execute(doc, "blender_send", {{"folder", folder}}).ok);
    CHECK(bridgeRevision(blenderOutbox(folder)) == 2);
    CHECK(!fs::exists(root / "to_blender" / firstFile));

    // Errors say what to do.
    fs::remove_all(root);
    r = reg.execute(doc, "blender_receive", {{"folder", folder}});
    CHECK(!r.ok && r.message.find("Nothing has been sent from Blender") != std::string::npos);
    writeText(inbox / "manifest.json", R"({"format": "sculptforge-bridge", "objects": [{"name": "Gone", "file": "r1_000.Bridge"}]})");
    r = reg.execute(doc, "blender_receive", {{"folder", folder}});
    CHECK(!r.ok && r.message.find("Gone") != std::string::npos);
    fs::remove_all(root);
}

// Divide levels go to Blender as a base mesh, a level count, the top level and its smooth twin (the key for pairing the
// two programs' vertex numbering), and a Multires modifier's levels come back the same way.
TEST(blender_multires_levels_round_trip) {
    const fs::path root = fs::temp_directory_path() / "sf_blender_multires";
    fs::remove_all(root);
    const std::string folder = root.string();
    CommandRegistry reg;
    std::string err;
    Document doc = makeDoc(makeCube(2));
    const size_t baseVertices = doc.mesh.vertexCount();
    CHECK(subdivDivide(doc.mesh, true, err) && subdivDivide(doc.mesh, true, err));
    for (size_t i = 0; i < doc.mesh.positions.size(); ++i) { // detail at the top level
        glm::vec3& p = doc.mesh.positions[i];
        p += 0.04f * glm::vec3(std::sin(5.0f * p.y), std::cos(4.0f * p.z), std::sin(6.0f * p.x));
    }
    CHECK(subdivCommit(doc.mesh));
    const Mesh topSent = subdivLevelMesh(doc.mesh, 2);

    CommandResult r = reg.execute(doc, "blender_send", {{"folder", folder}});
    CHECK(r.ok && r.message.find("Divide levels not sent") == std::string::npos);
    BridgeManifest sent;
    CHECK(readBridgeManifest(bridgeManifestPath(blenderOutbox(folder)), sent, err));
    CHECK(sent.objects.size() == 1 && sent.objects[0].levels == 2 && !sent.objects[0].levelsTop.empty());
    const fs::path outbox = root / "to_blender";
    Mesh base, top, pure;
    CHECK(loadBridge((outbox / sent.objects[0].file).string(), base, err));
    CHECK(loadBridge((outbox / sent.objects[0].levelsTop).string(), top, err));
    CHECK(loadBridge((outbox / sent.objects[0].levelsPure).string(), pure, err));
    CHECK(base.vertexCount() == baseVertices && top.vertexCount() == topSent.vertexCount() && pure.vertexCount() == top.vertexCount());
    CHECK(maxDistance(top.positions, topSent.positions) < 1e-5f); // the detail is in the top level, not the pure one
    CHECK(maxDistance(pure.positions, top.positions) > 0.01f);

    // Blender's numbering is its own, and its limit surface is not the control mesh: a shuffle and a nudge.
    std::vector<uint32_t> blenderIndex(top.vertexCount());
    for (uint32_t i = 0; i < blenderIndex.size(); ++i) blenderIndex[i] = uint32_t((size_t(i) * 7919u + 13u) % blenderIndex.size());
    auto asBlender = [&](const Mesh& m, float nudge) {
        Mesh out = m;
        for (uint32_t i = 0; i < m.positions.size(); ++i) out.positions[blenderIndex[i]] = m.positions[i] * (1.0f - nudge);
        for (glm::uvec3& t : out.triangles)
            for (int c = 0; c < 3; ++c) t[c] = blenderIndex[t[c]];
        return out;
    };
    const fs::path inbox = root / "to_sculptforge";
    fs::create_directories(inbox);
    CHECK(saveBridge((inbox / "r1_000.Bridge").string(), base, "Cube", err));
    CHECK(saveBridge((inbox / "r1_000.top.Bridge").string(), asBlender(top, 0.0f), "Cube", err));
    CHECK(saveBridge((inbox / "r1_000.pure.Bridge").string(), asBlender(pure, 0.02f), "Cube", err));
    writeText(inbox / "manifest.json", R"({"format": "sculptforge-bridge", "version": 1, "revision": 1, "sender": "blender", "objects": [
               {"name": "Cube", "file": "r1_000.Bridge", "multires": {"levels": 2, "top": "r1_000.top.Bridge", "pure": "r1_000.pure.Bridge"}}]})");
    Document back = makeDoc(makeIcosphere(1));
    r = reg.execute(back, "blender_receive", {{"folder", folder}});
    CHECK(r.ok && r.message.find("skipped") == std::string::npos);
    CHECK(subdivLevelCount(back.mesh) == 3 && subdivCurrentLevel(back.mesh) == 2);
    CHECK(maxDistance(back.mesh.positions, topSent.positions) < 1e-5f); // the top level is carried exactly
    CHECK(subdivLevelMesh(back.mesh, 0).vertexCount() == baseVertices);

    // Levels that do not pair arrive as the base alone, with the reason.
    CHECK(saveBridge((inbox / "r1_000.pure.Bridge").string(), asBlender(pure, 0.5f), "Cube", err));
    Document apart = makeDoc(makeIcosphere(1));
    r = reg.execute(apart, "blender_receive", {{"folder", folder}});
    CHECK(r.ok && r.message.find("Multires levels skipped") != std::string::npos && subdivLevelCount(apart.mesh) == 0);
    CHECK(apart.mesh.vertexCount() == baseVertices);

    // A triangle-only Part (Loop levels), and one with sculpt layers, keep going as their current level.
    Document tris = makeDoc(makeIcosphere(1));
    CHECK(subdivDivide(tris.mesh, true, err));
    r = reg.execute(tris, "blender_send", {{"folder", folder}});
    CHECK(r.ok && r.message.find("Divide levels not sent as Multires") != std::string::npos);
    CHECK(readBridgeManifest(bridgeManifestPath(blenderOutbox(folder)), sent, err) && sent.objects[0].levels == 0);
    fs::remove_all(root);
}

// A small capture with spherical harmonics up to degree 3, every value distinct.
static SplatCloud testSplats(size_t n) {
    SplatCloud c;
    c.resize(n, 3);
    for (size_t i = 0; i < n; ++i) {
        const float f = float(i);
        c.positions[i] = {0.1f * f, -0.2f * f + 1.0f, 0.05f * f * f};
        c.rotations[i] = glm::normalize(glm::quat(1.0f + 0.1f * f, 0.2f, -0.3f * f, 0.1f));
        c.scales[i] = {0.01f + 0.001f * f, 0.02f, 0.03f + 0.002f * f};
        c.opacities[i] = 0.1f + 0.8f * float(i % 7) / 6.0f;
        for (int k = 0; k < c.shCount(); ++k) c.sh[i * size_t(c.shCount()) + size_t(k)] = glm::vec3(0.01f * float(k) + 0.02f * f, -0.3f + 0.01f * float(k), 0.1f * float(k % 3));
    }
    return c;
}

TEST(blender_splats_round_trip) {
    const fs::path root = fs::temp_directory_path() / "sf_blender_splats";
    fs::remove_all(root);
    const std::string folder = root.string();
    CommandRegistry reg;
    std::string err;
    const fs::path inbox = root / "to_sculptforge";
    fs::create_directories(inbox);

    // What the add-on writes: the splats as they are in the object, the object's matrix_world beside them.
    const SplatCloud sent = testSplats(40);
    CHECK(saveSplatPly((inbox / "r1_splats.ply").string(), sent, err, false));
    glm::dmat4 mb = glm::translate(glm::dmat4(1.0), glm::dvec3(1.5, -2.0, 0.75));
    mb = glm::rotate(mb, glm::radians(33.0), glm::normalize(glm::dvec3(1.0, 2.0, 0.5)));
    mb = glm::scale(mb, glm::dvec3(2.0)); // uniform
    writeText(inbox / "manifest.json",
              R"({"format": "sculptforge-bridge", "version": 1, "revision": 1, "sender": "blender", "objects": [],
                 "splats": [{"name": "Capture ü", "file": "r1_splats.ply", "matrix_world": )" + matrixJson(mb) + "}]}");

    Document doc = makeDoc(makeIcosphere(1));
    CommandResult r = reg.execute(doc, "blender_receive", {{"folder", folder}});
    CHECK(r.ok && r.message.find("Received 40 Gaussian splats") != std::string::npos);
    CHECK(doc.splats.size() == 40 && doc.splats.shDegree == 3 && doc.splats.name == "Capture ü");
    CHECK(doc.partCount() == 1); // splats alone leave the sculpt as it is
    // Nothing is baked: the splats are as stored, the placement turns the object into the scene (Z up -> Y up).
    CHECK(glm::length(doc.splats.positions[5] - sent.positions[5]) < 1e-6f);
    CHECK(glm::length(doc.splats.sh[5 * 16 + 9] - sent.sh[5 * 16 + 9]) < 1e-6f); // SH intact
    const glm::dvec3 world = glm::dvec3(doc.splats.worldPosition(5));
    const glm::dvec3 expect = blenderToSculptForge(glm::dvec3(mb * glm::dvec4(glm::dvec3(sent.positions[5]), 1.0)));
    CHECK(glm::length(world - expect) < 1e-4);
    CHECK(std::abs(doc.splats.transformScale() - 2.0f) < 1e-5f);
    // An object at the origin: Blender's up (+Z) is SculptForge's up (+Y).
    SplatCloud up = testSplats(1);
    up.positions[0] = {0, 0, 1};
    CHECK(saveSplatPly((inbox / "r2_splats.ply").string(), up, err, false));
    writeText(inbox / "manifest.json", R"({"format": "sculptforge-bridge", "revision": 2, "splats": [{"name": "Up", "file": "r2_splats.ply"}]})");
    CHECK(reg.execute(doc, "blender_receive", {{"folder", folder}}).ok);
    CHECK(glm::length(doc.splats.worldPosition(0) - glm::vec3(0, 1, 0)) < 1e-6f);

    // Back to Blender: the splats unbaked, the matrix as it came; Flip in SculptForge changes the matrix, not the data.
    writeText(inbox / "manifest.json",
              R"({"format": "sculptforge-bridge", "revision": 3, "splats": [{"name": "Capture ü", "file": "r1_splats.ply", "matrix_world": )" +
                  matrixJson(mb) + "}]}");
    CHECK(reg.execute(doc, "blender_receive", {{"folder", folder}}).ok);
    rotateSplats(doc.splats, {180.0f, 0.0f, 0.0f});
    const glm::mat4 flipped = doc.splats.transform;
    CHECK(reg.execute(doc, "blender_send", {{"folder", folder}}).ok);
    BridgeManifest back;
    CHECK(readBridgeManifest(bridgeManifestPath(blenderOutbox(folder)), back, err));
    CHECK(back.splats.size() == 1 && back.splats[0].name == "Capture ü" && back.splats[0].hasMatrix);
    Mesh unused;
    SplatCloud loaded;
    PlyContent content;
    CHECK(loadPly((root / "to_blender" / back.splats[0].file).string(), unused, loaded, content, err) && content == PlyContent::Splats);
    CHECK(loaded.size() == 40 && loaded.shDegree == 3);
    float worst = 0.0f;
    for (size_t i = 0; i < 40; ++i) {
        worst = std::max(worst, glm::length(loaded.positions[i] - sent.positions[i]));
        worst = std::max(worst, glm::length(loaded.scales[i] / sent.scales[i] - glm::vec3(1.0f)));
        worst = std::max(worst, std::abs(loaded.opacities[i] - sent.opacities[i]));
        for (int k = 0; k < 16; ++k) worst = std::max(worst, glm::length(loaded.sh[i * 16 + size_t(k)] - sent.sh[i * 16 + size_t(k)]));
    }
    CHECK(worst < 1e-5f); // nothing baked, nothing lost
    CHECK(glm::length(glm::vec3(splatPlacementFromBlender(back.splats[0].matrix)[3]) - glm::vec3(flipped[3])) < 1e-4f);
    CHECK(glm::length(splatPlacementFromBlender(back.splats[0].matrix)[0] - flipped[0]) < 1e-4f);
    // Sent with a sculpt: the Parts and the splats in one manifest.
    CHECK(back.objects.size() == 1);

    // A manifest from an older add-on (no "splats") and one that is only splats both parse.
    BridgeManifest old;
    CHECK(parseBridgeManifest(R"({"format": "sculptforge-bridge", "objects": [{"name": "A", "file": "a.Bridge"}]})", old, err));
    CHECK(old.splats.empty());
    const std::string badSplat = R"({"format": "sculptforge-bridge", "splats": [{"name": "x", "file": "../x.ply"}]})";
    CHECK(!parseBridgeManifest(badSplat, old, err));
    // The splats alone, with no splat target (an app that cannot hold them), are said so.
    std::vector<MeshObject> objects;
    std::string message;
    CHECK(!blenderReceive(folder, objects, nullptr, message) && message.find("only Gaussian splats") != std::string::npos);

    // A PLY that is not splats is refused with the file's name, not loaded as a mesh.
    CHECK(savePlyMesh((inbox / "r4_mesh.ply").string(), makeIcosphere(1), err));
    writeText(inbox / "manifest.json", R"({"format": "sculptforge-bridge", "revision": 4, "splats": [{"name": "Flat", "file": "r4_mesh.ply"}]})");
    r = reg.execute(doc, "blender_receive", {{"folder", folder}});
    CHECK(!r.ok && r.message.find("Flat") != std::string::npos);
    fs::remove_all(root);
}

// Linked Duplicates (#94) and moved Parts reach Blender with their transforms: the mesh once in its own space, each copy
// by name and matrix (Blender shares the data among them). Reported by a member: 4 linked cubes round a sphere all
// arrived at the origin.
namespace {

glm::mat4 similarity(float scale, float degrees, const glm::vec3& axis, const glm::vec3& at) {
    glm::mat4 m = glm::translate(glm::mat4(1.0f), at);
    m = glm::rotate(m, glm::radians(degrees), glm::normalize(axis));
    return glm::scale(m, glm::vec3(scale));
}

// Where the add-on puts vertex p (the Bridge file's, SculptForge axes) of an object: matrix_world * local, in Blender's axes.
glm::dvec3 blenderWorld(const BridgeObject& o, const glm::vec3& p) {
    const glm::dvec3 local = sculptForgeToBlender(glm::dvec3(p));
    return glm::dvec3((o.hasMatrix ? o.matrix : glm::dmat4(1.0)) * glm::dvec4(local, 1.0));
}

} // namespace

TEST(blender_send_keeps_linked_duplicate_transforms) {
    const fs::path root = fs::temp_directory_path() / "sf_blender_linked";
    fs::remove_all(root);
    const std::string folder = root.string();
    CommandRegistry reg;
    std::string err;

    Document doc = makeDoc(makeIcosphere(2));
    doc.parts[0].name = "Sphere";
    const int cube = doc.addPart(makeCube(2), "Cube", true);
    std::map<std::string, glm::mat4> expected; // each Part's transform, by name
    const glm::vec3 spots[4] = {{2.0f, 0.0f, 0.0f}, {-2.0f, 0.0f, 0.5f}, {0.0f, 0.0f, 2.0f}, {0.0f, 0.3f, -2.0f}};
    for (int k = 0; k < 4; ++k) {
        const int i = doc.linkedDuplicate(cube, glm::vec3(1.0f, 0.0f, 0.0f));
        doc.parts[size_t(i)].name = "Cube link " + std::to_string(k + 1);
        doc.parts[size_t(i)].transform = similarity(0.5f + 0.25f * float(k), 30.0f * float(k + 1), {1.0f, 2.0f, 0.5f}, spots[k]);
        expected[doc.parts[size_t(i)].name] = doc.parts[size_t(i)].transform;
    }
    doc.parts[0].transform = similarity(2.0f, 15.0f, {0.0f, 1.0f, 0.0f}, {0.0f, 1.0f, 0.0f}); // a moved Part that is not linked
    expected["Sphere"] = doc.parts[0].transform;
    expected["Cube"] = glm::mat4(1.0f);
    const Mesh cubeLocal = doc.partMesh(cube), sphereLocal = doc.partMesh(0);
    CHECK(doc.partCount() == 6 && doc.linkCount(cube) == 5);

    // Send twice: the second send must keep the same names (linked copies share their mesh's Bridge name).
    for (int round = 0; round < 2; ++round) {
        CommandResult r = reg.execute(doc, "blender_send", {{"folder", folder}});
        CHECK(r.ok);
        BridgeManifest sent;
        CHECK(readBridgeManifest(bridgeManifestPath(blenderOutbox(folder)), sent, err));
        CHECK(sent.objects.size() == 6);
        std::set<std::string> files, instanceFiles;
        int instances = 0;
        for (const BridgeObject& o : sent.objects) {
            CHECK(expected.count(o.name) == 1); // Sphere, Cube, Cube link 1-4: no ".001" suffixes
            if (!expected.count(o.name)) continue;
            const glm::mat4& t = expected[o.name];
            files.insert(o.file);
            // The matrix is the Part's transform in Blender's axes (identity: none written).
            const glm::dmat4 want = sculptForgeMatrixToBlender(t);
            const glm::dmat4 got = o.hasMatrix ? o.matrix : glm::dmat4(1.0);
            double worst = 0.0;
            for (int c = 0; c < 4; ++c)
                for (int rr = 0; rr < 4; ++rr) worst = std::max(worst, std::abs(want[c][rr] - got[c][rr]));
            CHECK(worst < 1e-5);
            if (o.name.rfind("Cube link", 0) == 0) {
                ++instances;
                CHECK(o.instanceOf == "Cube");
                instanceFiles.insert(o.file);
                CHECK(o.hasMatrix);
            } else {
                CHECK(o.instanceOf.empty());
            }
            // Where each vertex lands in Blender's world equals where it is in the scene (SculptForge's axes turned).
            Mesh sentMesh;
            CHECK(loadBridge((root / "to_blender" / o.file).string(), sentMesh, err));
            const Mesh& local = o.name == "Sphere" ? sphereLocal : cubeLocal;
            CHECK(sentMesh.positions.size() == local.positions.size());
            double far = 0.0;
            for (size_t v = 0; v < sentMesh.positions.size() && v < local.positions.size(); ++v) {
                const glm::dvec3 world = blenderWorld(o, sentMesh.positions[v]);
                const glm::dvec3 scene = sculptForgeToBlender(glm::dvec3(t * glm::vec4(local.positions[v], 1.0f)));
                far = std::max(far, glm::length(world - scene));
            }
            CHECK(far < 1e-5);
        }
        CHECK(instances == 4);
        CHECK(files.size() == 2);                     // the sphere's file, and the cube's: one mesh for all five
        CHECK(instanceFiles.size() == 1);
        size_t onDisk = 0;
        for (const auto& e : fs::directory_iterator(root / "to_blender"))
            if (e.path().extension() == bridgefile::kExt) ++onDisk;
        CHECK(onDisk == 2);
    }

    // What a partner without instances (Maya, 3ds Max, the Bridge) gets: every moved Part as a placed mesh.
    std::vector<int> indices;
    const auto placed = bridgeObjects(doc, indices);
    CHECK(placed.size() == 6 && indices.size() == 6);
    for (size_t k = 0; k < placed.size(); ++k) {
        const Part& part = doc.parts[size_t(indices[k])];
        CHECK(placed[k].instanceOf < 0 && placed[k].transform == glm::mat4(1.0f));
        const Mesh expectMesh = placedMesh(doc.partMesh(indices[k]), part.transform);
        CHECK(maxDistance(placed[k].mesh->positions, expectMesh.positions) < 1e-6f);
    }

    // The way back: Blender returns each object placed (world space, here as the add-on sends them). Every Part keeps its
    // transform and the shared mesh stays as it was, instead of the placement being applied twice.
    const fs::path inbox = root / "to_sculptforge";
    fs::create_directories(inbox);
    std::string manifest = R"({"format": "sculptforge-bridge", "version": 1, "revision": 9, "sender": "blender", "objects": [)";
    int n = 0;
    for (const auto& [name, t] : expected) {
        const Mesh world = placedMesh(name == "Sphere" ? sphereLocal : cubeLocal, t);
        const std::string file = "r9_00" + std::to_string(n) + ".Bridge";
        CHECK(saveBridge((inbox / file).string(), world, name, err));
        manifest += std::string(n ? ", " : "") + "{\"name\": \"" + name + "\", \"file\": \"" + file + "\"}";
        ++n;
    }
    writeText(inbox / "manifest.json", manifest + "]}");
    const uint32_t partsBefore = uint32_t(doc.partCount());
    CommandResult back = reg.execute(doc, "blender_receive", {{"folder", folder}});
    CHECK(back.ok);
    CHECK(uint32_t(doc.partCount()) == partsBefore);
    for (int i = 0; i < doc.partCount(); ++i) {
        const Part& part = doc.parts[size_t(i)];
        CHECK(expected.count(part.name) == 1 && part.transform == expected[part.name]);
        const Mesh& local = part.name == "Sphere" ? sphereLocal : cubeLocal;
        CHECK(maxDistance(doc.partMesh(i).positions, local.positions) < 1e-4f);
    }
    // (Hand-made, not sent by the app: a copy placed with a mirroring matrix reaches Blender with its negative scale.)
    Mesh flip = makeCube(1);
    std::vector<std::string> names;
    std::string msg;
    MeshObjectRef mirrored{"Flipped", &flip};
    mirrored.transform = glm::scale(glm::mat4(1.0f), glm::vec3(-1.0f, 1.0f, 1.0f));
    MeshObjectRef mirroredCopy{"Flipped copy", &flip};
    mirroredCopy.transform = glm::translate(glm::scale(glm::mat4(1.0f), glm::vec3(1.0f, 1.0f, -1.0f)), glm::vec3(3.0f, 0.0f, 0.0f));
    mirroredCopy.instanceOf = 0;
    CHECK(blenderSend({mirrored, mirroredCopy}, folder, msg, &names));
    BridgeManifest mm;
    CHECK(readBridgeManifest(bridgeManifestPath(blenderOutbox(folder)), mm, err));
    CHECK(mm.objects.size() == 2 && mm.objects[0].hasMatrix && glm::determinant(glm::dmat3(mm.objects[0].matrix)) < 0.0);
    CHECK(mm.objects[1].instanceOf == "Flipped" && glm::determinant(glm::dmat3(mm.objects[1].matrix)) < 0.0);
    fs::remove_all(root);
}

TEST(blender_bridge_names_and_app_info) {
    const fs::path root = fs::temp_directory_path() / "sf_blender_names";
    fs::remove_all(root);
    const std::string folder = root.string();
    // Duplicate names get Blender's .001 suffixes.
    Mesh a = makeIcosphere(0), b = makeIcosphere(0);
    std::vector<std::string> names;
    std::string msg;
    CHECK(blenderSend({{"Rock", &a}, {"Rock", &b}}, folder, msg, &names));
    CHECK(names.size() == 2 && names[0] == "Rock" && names[1] == "Rock.001");
    CHECK(!blenderSend({}, folder, msg) && msg.find("Nothing") != std::string::npos);

    writeBridgeAppInfo(folder, "/opt/SculptForge/bin/sculptforge", "1.2.3");
    std::string text;
    { // closed before the folder is removed (Windows can't delete open files)
        std::ifstream f(root / "app.json");
        text.assign(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
    }
    CHECK(text.find("\"/opt/SculptForge/bin/sculptforge\"") != std::string::npos && text.find("1.2.3") != std::string::npos);
    CHECK(text.find(std::string("\"addon_version\": \"") + kBlenderAddonVersion + "\"") != std::string::npos);
    writeBridgeHeartbeat(folder);
    CHECK(fs::exists(root / "alive.json"));
    writeBridgeHeartbeat(folder, true);
    CHECK(!fs::exists(root / "alive.json"));
    fs::remove_all(root);
}

// Format 2 exactly when an object is placed by its matrix or shares a mesh: add-ons before 1.3.0 refuse it instead of
// stacking such objects at the origin; plain sends stay readable by every add-on.
TEST(blender_manifest_version_for_placement) {
    BridgeManifest m;
    m.objects.push_back({});
    m.objects[0].name = "Plain";
    m.objects[0].file = "r1_000.Bridge";
    m.addonVersion = "1.3.1";
    std::string err;
    CHECK(writeBridgeManifest(m).find("\"version\": 1,") != std::string::npos);
    BridgeManifest back;
    CHECK(parseBridgeManifest(writeBridgeManifest(m), back, err) && back.addonVersion == "1.3.1");
    m.objects[0].hasMatrix = true;
    CHECK(writeBridgeManifest(m).find("\"version\": 2,") != std::string::npos);
    CHECK(parseBridgeManifest(writeBridgeManifest(m), back, err));
    m.objects[0].hasMatrix = false;
    m.objects.push_back(m.objects[0]);
    m.objects[1].name = "Copy";
    m.objects[1].instanceOf = "Plain";
    CHECK(writeBridgeManifest(m).find("\"version\": 2,") != std::string::npos);
}

// The notice when Blender's add-on is older than the one this SculptForge comes with, and silence otherwise.
TEST(blender_addon_notice) {
    const fs::path root = fs::temp_directory_path() / "sf_blender_addon_notice";
    fs::remove_all(root);
    fs::create_directories(root / "to_sculptforge");
    const std::string folder = root.string();
    CHECK(blenderAddonNotice(folder).empty()); // never used: nothing to say
    // A send from an add-on before 1.3.1 (no addon.json, no addon_version).
    writeText(root / "to_sculptforge" / "manifest.json",
              R"({"format": "sculptforge-bridge", "version": 1, "revision": 1, "sender": "blender", "objects": []})");
    std::string notice = blenderAddonNotice(folder);
    CHECK(notice.find("older than 1.3.1") != std::string::npos && notice.find("sculptforge_bridge.zip") != std::string::npos);
    writeText(root / "addon.json", R"({"version": "1.2.1", "blender": "5.3.0"})");
    notice = blenderAddonNotice(folder);
    CHECK(notice.find("is 1.2.1") != std::string::npos && notice.find(kBlenderAddonVersion) != std::string::npos);
    writeText(root / "addon.json", std::string("{\"version\": \"") + kBlenderAddonVersion + "\"}");
    CHECK(blenderAddonNotice(folder).empty());
    writeText(root / "addon.json", R"({"version": "9.0.0"})"); // a newer add-on reads older sends
    CHECK(blenderAddonNotice(folder).empty());
    writeText(root / "addon.json", R"({"version": "1.10.0"})"); // numbers, not text
    CHECK(blenderAddonNotice(folder).empty());
    writeText(root / "addon.json", "{not json"); // unreadable: nothing rather than something wrong
    CHECK(blenderAddonNotice(folder).empty());
    writeText(root / "addon.json", R"({"blender": "5.3.0"})");
    CHECK(blenderAddonNotice(folder).empty());
    // No addon.json, but the add-on's own manifest says its version.
    fs::remove(root / "addon.json");
    writeText(root / "to_sculptforge" / "manifest.json", std::string(R"({"format": "sculptforge-bridge", "version": 1, "revision": 1, )") +
              "\"sender\": \"blender\", \"addon_version\": \"" + kBlenderAddonVersion + "\", \"objects\": []}");
    CHECK(blenderAddonNotice(folder).empty());
    // Sends and receives carry it.
    writeText(root / "addon.json", R"({"version": "1.2.1"})");
    Mesh a = makeIcosphere(0);
    std::string msg;
    CHECK(blenderSend({{"Rock", &a}}, folder, msg));
    CHECK(msg.find("sculptforge_bridge.zip") != std::string::npos);
    // (a receive of what was just sent, as if Blender had sent it)
    fs::remove_all(root / "to_sculptforge");
    fs::rename(root / "to_blender", root / "to_sculptforge");
    std::vector<MeshObject> got;
    BridgeManifest received;
    CHECK(blenderReceive(folder, got, &received, msg) && msg.find("sculptforge_bridge.zip") != std::string::npos);
    fs::remove_all(root);
}

TEST(blender_bridge_flatpak_launcher) {
    // A per-user install: the add-on starts ~/.local/share/flatpak/exports/bin/<id>.
    const std::string user = "[Application]\nname=org.sculptforge.SculptForge\nruntime=runtime/org.freedesktop.Platform/x86_64/26.08\n\n"
                             "[Instance]\ninstance-id=12345\n"
                             "app-path=/home/ana/.local/share/flatpak/app/org.sculptforge.SculptForge/x86_64/master/abc123/files\n"
                             "branch=master\n";
    CHECK(flatpakHostLauncher(user) == "/home/ana/.local/share/flatpak/exports/bin/org.sculptforge.SculptForge");
    // System-wide, with Windows line ends for good measure.
    const std::string system = "[Application]\r\nname=org.sculptforge.SculptForge\r\n[Instance]\r\n"
                               "app-path=/var/lib/flatpak/app/org.sculptforge.SculptForge/aarch64/stable/def/files\r\n";
    CHECK(flatpakHostLauncher(system) == "/var/lib/flatpak/exports/bin/org.sculptforge.SculptForge");
    // Not a Flatpak, or a path that doesn't name the app: nothing.
    CHECK(flatpakHostLauncher("").empty());
    CHECK(flatpakHostLauncher("[Application]\nname=org.sculptforge.SculptForge\n").empty());
    CHECK(flatpakHostLauncher("[Application]\nname=org.other.App\n[Instance]\napp-path=/var/lib/flatpak/app/x/files\n").empty());

#if !defined(_WIN32) && !defined(__APPLE__)
    // Inside the sandbox the exchange folder is the host's, where the Blender add-on looks.
    const char* oldCustom = std::getenv("SCULPTFORGE_BLENDER_EXCHANGE");
    const std::string keepCustom = oldCustom ? oldCustom : "";
    unsetenv("SCULPTFORGE_BLENDER_EXCHANGE");
    setenv("FLATPAK_ID", "org.sculptforge.SculptForge", 1);
    setenv("HOST_XDG_DATA_HOME", "/home/ana/.local/share", 1);
    CHECK(blenderExchangeRoot() == "/home/ana/.local/share/SculptForge/SculptForge/blender");
    unsetenv("HOST_XDG_DATA_HOME");
    unsetenv("FLATPAK_ID");
    if (oldCustom) setenv("SCULPTFORGE_BLENDER_EXCHANGE", keepCustom.c_str(), 1);
#endif
}
