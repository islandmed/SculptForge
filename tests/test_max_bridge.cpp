// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The 3ds Max bridge (io/FolderBridge.h, kMaxApp): the folder protocol Maya uses, with Max's own names. A Max
// manifest is not a Maya one (and the other way round), the folders are separate, and max_send -> max_receive
// round-trips through a temporary exchange folder. tests/max/test_sculptforge_max.py does the script's side
// with a mocked pymxs; tests/test_maya_bridge.cpp covers the shared checks (traversal, sizes, links) in depth.
#include "TestHarness.h"

#include "core/Commands.h"
#include "core/Primitives.h"
#include "io/FolderBridge.h"
#include "io/ObjIO.h"

#include <filesystem>
#include <fstream>

using namespace sf;

namespace {

namespace fs = std::filesystem;

void writeText(const fs::path& p, const std::string& text) {
    fs::create_directories(p.parent_path());
    std::ofstream f(p, std::ios::binary);
    f << text;
}

} // namespace

TEST(max_manifest_is_its_own_format) {
    CHECK(fs::path(folderInbox(kMaxApp, "/x")) == fs::path("/x") / "max_to_sculptforge");
    CHECK(fs::path(folderOutbox(kMaxApp, "/x")) == fs::path("/x") / "sculptforge_to_max");
    const std::string maxText = R"({"format": "sculptforge-max", "version": 1, "revision": 4, "sender": "max",
        "unit": "centimeters", "objects": [{"name": "Box 01", "file": "r4_000.obj"}]})";
    FolderManifest m;
    std::string err;
    CHECK(parseFolderManifest(kMaxApp, maxText, m, err));
    CHECK(m.revision == 4 && m.sender == "max" && m.unit == "centimeters" && m.objects.size() == 1);
    CHECK(m.objects[0].name == "Box_01"); // the characters 3ds Max node names are reduced to in the folder
    // One partner's manifest is no other's.
    CHECK(!parseFolderManifest(kMayaApp, maxText, m, err) && err.find("Not a SculptForge Maya") != std::string::npos);
    CHECK(!parseFolderManifest(kMaxApp, R"({"format": "sculptforge-maya", "version": 1, "revision": 1, "objects": []})", m, err) &&
          err.find("Not a SculptForge 3ds Max") != std::string::npos);
    FolderManifest back;
    CHECK(parseFolderManifest(kMaxApp, writeFolderManifest(kMaxApp, m = FolderManifest{4, "sculptforge", "1", "", "w", false,
                                                                                       {{"A", "r4_000.obj"}}}),
                              back, err));
    CHECK(back.revision == 4 && back.writer == "w" && back.objects.size() == 1);
    CHECK(writeFolderManifest(kMaxApp, back).find("\"sculptforge-max\"") != std::string::npos);
    CHECK(!parseFolderManifest(kMaxApp, R"({"format": "sculptforge-max", "version": 2, "revision": 1, "objects": []})", m, err) &&
          err.find("newer script") != std::string::npos);
}

TEST(max_bridge_round_trip) {
    const fs::path root = fs::temp_directory_path() / "sf_max_bridge";
    fs::remove_all(root);
    fs::create_directories(root);
    const std::string folder = root.string();
    CommandRegistry reg;
    std::string err;

    Document doc = makeDoc(makeCube(3));
    doc.parts[0].name = "Box 01";
    CHECK(!reg.execute(doc, "max_send", {{"folder", std::string()}}).ok);
    CHECK(reg.execute(doc, "max_send", {{"folder", std::string()}}).message.find("File > 3ds Max") != std::string::npos);
    const size_t quads = doc.mesh.quadCount();
    CHECK(quads > 0);
    CommandResult r = reg.execute(doc, "max_send", {{"folder", folder}});
    CHECK(r.ok && r.message.find("Sent 1 object to 3ds Max") != std::string::npos);
    // Maya's folders stay untouched, and Maya's receive finds nothing.
    CHECK(fs::exists(root / "sculptforge_to_max" / "manifest.json") && !fs::exists(root / "sculptforge_to_maya"));
    CHECK(!reg.execute(doc, "maya_receive", {{"folder", folder}}).ok);
    FolderManifest sent;
    CHECK(readFolderManifest(kMaxApp, folderManifestPath(folderOutbox(kMaxApp, folder)), sent, err));
    CHECK(sent.revision == 1 && sent.sender == "sculptforge" && sent.objects.size() == 1 && sent.objects[0].name == "Box_01");
    Mesh obj;
    CHECK(loadObj((root / "sculptforge_to_max" / sent.objects[0].file).string(), obj, err));
    CHECK(obj.quadCount() == quads);

    // "3ds Max" sends it back moved, plus a new object.
    const fs::path inbox = root / "max_to_sculptforge";
    fs::create_directories(inbox);
    for (glm::vec3& p : obj.positions) p.y += 1.0f;
    CHECK(saveObj((inbox / "r2_000.obj").string(), obj, err));
    CHECK(saveObj((inbox / "r2_001.obj").string(), makeIcosphere(1), err));
    writeText(inbox / "manifest.json", R"({"format": "sculptforge-max", "version": 1, "revision": 2, "sender": "max",
        "objects": [{"name": "Box_01", "file": "r2_000.obj"}, {"name": "Teapot", "file": "r2_001.obj"}]})");
    CHECK(folderRevision(kMaxApp, inbox.string()) == 2 && folderRevision(kMayaApp, inbox.string()) == -1);
    r = reg.execute(doc, "max_receive", {{"folder", folder}});
    CHECK(r.ok && r.message.find("Received 2 objects from 3ds Max") != std::string::npos);
    CHECK(doc.partCount() == 2 && doc.parts[0].name == "Box 01" && doc.mesh.quadCount() == quads && doc.undo.canUndo());
    CHECK(doc.parts[1].name == "Teapot" && doc.parts[1].data->bridgeName == "Teapot");
    // The same objects again: unchanged, no new step.
    r = reg.execute(doc, "max_receive", {{"folder", folder}});
    CHECK(r.ok && r.message.find("3ds Max sent them back unchanged") != std::string::npos);

    // A traversal attempt: nothing outside the folder is read.
    writeText(root / "outside.obj", "v 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 3\n");
    writeText(inbox / "manifest.json", R"({"format": "sculptforge-max", "version": 1, "revision": 3,
        "objects": [{"name": "x", "file": "../outside.obj"}]})");
    const int before = doc.partCount();
    r = reg.execute(doc, "max_receive", {{"folder", folder}});
    CHECK(!r.ok && doc.partCount() == before && r.message.find("3ds Max") != std::string::npos);
    fs::remove_all(root);
}
