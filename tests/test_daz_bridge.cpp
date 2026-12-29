// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The DAZ Studio and Poser bridge (io/DazBridge.h): a figure arrives, is sculpted and goes back with the same points
// in the same order and at the same size; an old trip is never read twice; changed points are refused; and the set-up
// never replaces a file someone changed. The scripts themselves can't run here (neither app is available).
#include "TestHarness.h"

#include "core/Commands.h"
#include "core/Primitives.h"
#include "core/Project.h"
#include "io/DazBridge.h"

#include <filesystem>
#include <fstream>
#include <iterator>
#include <sstream>

using namespace sf;

namespace {

namespace fs = std::filesystem;

void writeText(const fs::path& p, const std::string& text) {
    fs::create_directories(p.parent_path());
    std::ofstream f(p, std::ios::binary);
    f << text;
}

std::string readText(const fs::path& p) {
    std::ifstream f(p, std::ios::binary);
    return {std::istreambuf_iterator<char>(f), {}};
}

// A figure as the DAZ Studio script writes it: metres, surfaces as `g` groups, quads, one point no face uses.
const char* const kFigure = "v -0.2 0 -0.2\nv 0.2 0 -0.2\nv 0.2 1.75 -0.2\nv -0.2 1.75 -0.2\n"
                            "v -0.2 0 0.2\nv 0.2 0 0.2\nv 0.2 1.75 0.2\nv -0.2 1.75 0.2\nv 0.9 0.9 0.9\n"
                            "g Skin\nusemtl Skin\nf 1 4 3 2\nf 5 6 7 8\nf 1 2 6 5\n"
                            "g Nails\nusemtl Nails\nf 2 3 7 6\nf 3 4 8 7\nf 4 1 5 8\n";

void send(const fs::path& root, const FolderApp& app, const std::string& name = "Genesis_9", const std::string& obj = kFigure) {
    const fs::path inbox = root / app.toDir;
    writeText(inbox / "figure.obj", obj);
    writeText(inbox / "manifest.json", std::string(R"({"format": ")") + app.format +
                                           R"(", "version": 1, "revision": 5, "sender": ")" + app.id +
                                           R"(", "objects": [{"name": ")" + name + R"(", "file": "figure.obj"}]})");
}

std::vector<glm::vec3> objPoints(const fs::path& p) {
    std::vector<glm::vec3> out;
    std::istringstream in(readText(p));
    for (std::string line; std::getline(in, line);) {
        std::istringstream s(line);
        std::string v;
        glm::vec3 q;
        if (s >> v && v == "v" && s >> q.x >> q.y >> q.z) out.push_back(q);
    }
    return out;
}

fs::path freshRoot(const char* name) {
    const fs::path root = fs::temp_directory_path() / name;
    fs::remove_all(root);
    fs::create_directories(root);
    return root;
}

} // namespace

TEST(daz_round_trip_keeps_points_order_and_size) {
    const fs::path root = freshRoot("sf_daz_round_trip");
    const std::string folder = root.string();
    CommandRegistry reg;
    Document doc = makeDoc(makeCube(3));
    doc.modified = false;
    CHECK(!reg.execute(doc, "daz_send", {{"folder", folder}}).ok); // nothing came from there
    CHECK(!reg.execute(doc, "daz_receive", {{"folder", folder}}).ok);
    writeText(root / "sculptforge_to_daz" / "FromSculptForge.obj", "v 0 0 0\n"); // an earlier trip's
    send(root, kDazApp);
    CommandResult r = reg.execute(doc, "daz_receive", {{"folder", folder}});
    CHECK(r.ok && r.message.find("Genesis_9 from DAZ Studio") != std::string::npos);
    CHECK(doc.partCount() == 1 && doc.parts[0].name == "Genesis_9" && doc.parts[0].morph);
    CHECK(doc.mesh.positions.size() == 9 && doc.mesh.quadCount() == 6 && doc.mesh.hasFaceGroups());
    CHECK(!fs::exists(root / "daz_to_sculptforge" / "manifest.json") && !fs::exists(root / "daz_to_sculptforge" / "figure.obj"));
    CHECK(!fs::exists(root / "sculptforge_to_daz" / "FromSculptForge.obj")); // never taken for this figure's
    CHECK(!reg.execute(doc, "daz_receive", {{"folder", folder}}).ok);       // read once

    // Sculpt (move points), then back: the same 9 points in the same order, metres as they came.
    std::vector<glm::vec3> want = doc.mesh.positions;
    want[2] += glm::vec3(0.01f, 0.02f, 0.03f);
    doc.mesh.positions[2] = want[2];
    r = reg.execute(doc, "daz_send", {{"folder", folder}});
    CHECK(r.ok && r.message.find("Get from SculptForge in DAZ Studio") != std::string::npos);
    const std::vector<glm::vec3> got = objPoints(root / "sculptforge_to_daz" / "FromSculptForge.obj");
    CHECK(got.size() == want.size());
    for (size_t i = 0; i < got.size() && i < want.size(); ++i) CHECK(glm::length(got[i] - want[i]) < 1e-6f);

    // Divide for detail: the base level still goes back, point for point.
    CHECK(reg.execute(doc, "subdiv_divide", {}).ok);
    CHECK(doc.mesh.positions.size() > 9 && dazPointsKept(doc, 0));
    CHECK(reg.execute(doc, "daz_send", {{"folder", folder}}).ok);
    CHECK(objPoints(root / "sculptforge_to_daz" / "FromSculptForge.obj").size() == 9);

    // A saved and reopened project still knows where it came from.
    const std::string project = (root / "figure.sfproj").string();
    std::string err;
    CHECK(saveProject(project, doc, err, false, false));
    Document back;
    CHECK(reg.execute(back, "open", {{"path", project}}).ok);
    CHECK(back.parts[0].morph && back.parts[0].morph->app == "daz" && back.parts[0].morph->points == 9);
    CHECK(dazPointsKept(back, 0) && reg.execute(back, "daz_send", {{"folder", folder}}).ok);
    fs::remove_all(root);
}

TEST(daz_changed_points_are_refused_until_undone) {
    const fs::path root = freshRoot("sf_daz_changed");
    const std::string folder = root.string();
    CommandRegistry reg;
    Document doc = makeDoc(makeCube(3));
    doc.modified = false;
    send(root, kPoserApp, "Figure");
    CHECK(reg.execute(doc, "daz_receive", {{"folder", folder}}).ok);
    CHECK(doc.parts[0].morph && doc.parts[0].morph->app == "poser");

    // Same number of points, other faces: refused too.
    Mesh turned = doc.mesh;
    std::swap(turned.triangles[0].x, turned.triangles.back().x);
    CHECK(dazPointsKey(turned) != doc.parts[0].morph->key);

    Mesh more = makeCube(4);
    doc.replaceMeshUndoable(std::move(more), "remesh");
    CommandResult r = reg.execute(doc, "daz_send", {{"folder", folder}});
    CHECK(!r.ok && r.message.find("Not sent: Poser needs the same points") != std::string::npos);
    CHECK(!fs::exists(root / "sculptforge_to_poser" / "FromSculptForge.obj"));
    CHECK(reg.execute(doc, "undo", {}).ok);
    CHECK(reg.execute(doc, "daz_send", {{"folder", folder}}).ok);
    fs::remove_all(root);
}

TEST(daz_second_send_replaces_its_part_and_leaves_other_work) {
    const fs::path root = freshRoot("sf_daz_second");
    const std::string folder = root.string();
    CommandRegistry reg;
    Document doc = makeDoc(makeCube(3));
    doc.modified = true; // the user's own unsaved work is never replaced
    send(root, kDazApp);
    CHECK(reg.execute(doc, "daz_receive", {{"folder", folder}}).ok);
    CHECK(doc.partCount() == 2 && doc.activePart == 1 && !doc.parts[0].morph && doc.parts[1].morph);
    doc.mesh.positions[0].x -= 0.05f;
    send(root, kDazApp);
    CHECK(reg.execute(doc, "daz_receive", {{"folder", folder}}).ok);
    CHECK(doc.partCount() == 2 && doc.mesh.positions[0].x == -0.2f);
    CHECK(reg.execute(doc, "undo", {}).ok);
    CHECK(doc.mesh.positions[0].x < -0.24f); // one undo step
    fs::remove_all(root);
}

TEST(daz_setup_never_replaces_a_changed_script_unasked) {
    const fs::path root = freshRoot("sf_daz_setup");
    const std::string exchange = (root / "exchange").string(), library = (root / "My Library").string();
    fs::create_directories(library);
    using State = PoseFile::State;
    for (const FolderApp* app : {&kDazApp, &kPoserApp}) {
        const std::string program = "C:\\Program Files\\Sculpt\"Forge\\bin\\sculptforge.exe";
        std::vector<PoseFile> plan = dazPlanScripts(*app, library, exchange, program);
        CHECK(plan.size() == (app == &kDazApp ? 6u : 2u));
        for (const PoseFile& f : plan) {
            CHECK(f.state == State::New);
            CHECK(f.data.find("@SF_") == std::string::npos); // filled in
        }
        // The values can't end their string literal, and Windows paths go in with forward slashes.
        CHECK(plan[0].data.find("C:/Program Files/Sculpt\\\"Forge/bin/sculptforge.exe\"") != std::string::npos);
        std::string msg;
        CHECK(dazWriteScripts(plan, exchange, false, msg));
        for (const PoseFile& f : dazPlanScripts(*app, library, exchange, program)) CHECK(f.state == State::Same);
        // SculptForge moved: only our own two lines differ, so it is updated without asking.
        plan = dazPlanScripts(*app, library, exchange, "D:/elsewhere/sculptforge.exe");
        CHECK(plan[0].state == State::Ours);
        // Someone's own change stays unless they say so.
        const fs::path script = fs::path(std::u8string(plan[0].path.begin(), plan[0].path.end()));
        writeText(script, readText(script) + "// mine\n");
        plan = dazPlanScripts(*app, library, exchange, program);
        CHECK(plan[0].state == State::Changed);
        CHECK(dazWriteScripts(plan, exchange, false, msg) && msg.find("left as they were") != std::string::npos);
        CHECK(readText(script).find("// mine") != std::string::npos);
        CHECK(dazWriteScripts(plan, exchange, true, msg));
        CHECK(readText(script).find("// mine") == std::string::npos);
    }
    CHECK(fs::is_directory(exchange));
    CHECK(fs::exists(fs::path(library) / "Scripts" / "RAMWorks" / "RAMWorks SculptForge Bridge" / "Send to SculptForge.dsa"));
    CHECK(fs::exists(fs::path(library) / "Runtime" / "Python" / "poserScripts" / "ScriptsMenu" / "RAMWorks SculptForge Bridge" /
                     "Get from SculptForge.py"));
    fs::remove_all(root);
}
