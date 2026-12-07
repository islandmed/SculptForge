// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Benches (app/Benches.h): the built-ins, their layouts, the ui.json block and the shared file; the tab strip's room
// in the shell geometry.
#include "TestHarness.h"

#include "app/Benches.h"
#include "app/ShellGeometry.h"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <set>
#include <string>

using namespace sf;

TEST(benches_builtins_in_order) {
    BenchState s = defaultBenches();
    CHECK(s.active == "sculpt");
    CHECK(s.benches.size() == 5);
    const char* ids[] = {"sculpt", "paint", "pose", "topology", "render"};
    for (size_t i = 0; i < 5; ++i) {
        CHECK(s.benches[i].id == ids[i]);
        CHECK(s.benches[i].builtIn());
        CHECK(!s.benches[i].layout.isObject());
    }
    CHECK(findBuiltinBench("paint")->mode == std::string("paint"));
    CHECK(!findBuiltinBench("my.1"));
}

TEST(benches_sculpt_is_the_standard_layout) {
    UiLayout keep = standardLayout(1);
    for (int shell : {0, 1}) {
        const UiLayout standard = standardLayout(shell);
        const UiLayout sculpt = builtinBenchLayout("sculpt", shell, standard);
        CHECK(toJson(sculpt).dump() == toJson(standard).dump()); // existing users: no visible change
    }
    CHECK(builtinBenchLayout("sculpt", 1, keep, true).toolSections == beginnerSculptSections());
}

TEST(benches_keep_what_is_personal) {
    UiLayout keep = standardLayout(1);
    keep.leftHanded = true;
    keep.myPanel = {"action:edit.undo"};
    keep.consoleOpen = true;
    keep.rightTrayWidth = 380;
    keep.shelfTiles = 2;
    for (const char* id : {"paint", "pose", "topology", "render"}) {
        const UiLayout l = builtinBenchLayout(id, 1, keep);
        CHECK(l.leftHanded);
        CHECK(l.myPanel == keep.myPanel);
        CHECK(l.consoleOpen);
        CHECK(l.rightTrayWidth == 380.0f);
        CHECK(l.shelfTiles == 2);
        CHECK(!l.rightTray.empty());
        CHECK(!l.toolSections.empty()); // each stage keeps its trays short
        CHECK(std::find(l.toolSections.begin(), l.toolSections.end(), "tool.part") != l.toolSections.end()); // Parts always there
    }
    // Render has no brushes: its bottom shelf is empty (hidden, the canvas takes the room).
    CHECK(shelfEmpty(builtinBenchLayout("render", 1, keep).bottomShelf));
}

TEST(benches_json_round_trip) {
    BenchState s = defaultBenches();
    UiLayout paint = builtinBenchLayout("paint", 1, standardLayout(1));
    s.benches[1].layout = toJson(paint);
    s.benches.push_back({"my.1", "Hard surface", "sculpt", toJson(standardLayout(1))});
    s.active = "my.1";
    const BenchState back = benchesFromJson(benchesToJson(s));
    CHECK(back.known);
    CHECK(back.active == "my.1");
    CHECK(back.benches.size() == 6);
    CHECK(back.benches[1].layout.dump() == s.benches[1].layout.dump());
    CHECK(back.benches[5].name == "Hard surface");
    CHECK(back.benches[5].mode == "sculpt");
}

TEST(benches_json_hostile) {
    // An older file (no block) and junk: the built-ins, Sculpt active.
    CHECK(!benchesFromJson(Json()).known);
    CHECK(benchesFromJson(Json()).benches.size() == 5);
    Json j = Json::object();
    j.set("active", std::string("../etc"));
    Json list = Json::array();
    for (int i = 0; i < 40; ++i) {
        Json e = Json::object();
        e.set("id", "my." + std::to_string(i + 1));
        e.set("name", std::string(200, 'x'));
        e.set("mode", std::string("explode"));
        list.push(e);
    }
    Json bad = Json::object();
    bad.set("id", std::string("my.1")); // a repeat
    list.push(bad);
    Json evil = Json::object();
    evil.set("id", std::string("../../x"));
    list.push(evil);
    list.push(Json(3.0));
    j.set("list", list);
    const BenchState s = benchesFromJson(j);
    CHECK(s.active == "sculpt");
    CHECK(s.benches.size() == 5 + kBenchMax);
    std::set<std::string> ids;
    for (const Bench& b : s.benches) {
        CHECK(ids.insert(b.id).second);
        CHECK(b.name.size() <= 40);
        CHECK(b.mode.empty() || b.mode == "paint" || b.mode == "sculpt");
    }
}

TEST(benches_file_round_trip) {
    Bench b{"pose", "", "sculpt", toJson(builtinBenchLayout("pose", 1, standardLayout(1)))};
    const Json f = benchFileJson(b, "Pose");
    Bench back;
    std::string err;
    CHECK(benchFromFile(f, back, err));
    CHECK(back.name == "Pose");
    CHECK(back.layout.dump() == b.layout.dump());
    CHECK(!benchFromFile(Json::object(), back, err));
    Json noLayout = Json::object();
    noLayout.set("sculptforgeBench", 1.0);
    CHECK(!benchFromFile(noLayout, back, err));
}

TEST(benches_new_ids) {
    BenchState s = defaultBenches();
    CHECK(newBenchId(s) == "my.1");
    s.benches.push_back({"my.1", "A", "", Json()});
    CHECK(newBenchId(s) == "my.2");
}

TEST(benches_tool_sections_in_layout_json) {
    UiLayout l = standardLayout(1);
    CHECK(toJson(l)["toolSections"].isNull()); // all of them: not written
    l.toolSections = {"tool.part", "tool.remesh"};
    UiLayout back;
    std::string err;
    CHECK(fromJson(toJson(l), back, err, 1));
    CHECK(back.toolSections == l.toolSections);
}

TEST(benches_bar_takes_its_room) {
    ShellMetrics m = sculptForgeMetrics(0.0f);
    const ShellGeometry without = computeShell(standardLayout(1), 1600, 960, 1.0f, 0.0f, m);
    m.benchBarH = shell::kBenchBarH;
    const ShellGeometry with = computeShell(standardLayout(1), 1600, 960, 1.0f, 0.0f, m);
    CHECK(without.benchBar.h == 0.0f);
    CHECK(std::abs(with.benchBar.h - shell::kBenchBarH) < 0.01f);
    CHECK(std::abs(with.benchBar.y - (with.title.y + with.title.h)) < 0.01f);
    CHECK(std::abs(with.canvas.y - without.canvas.y - shell::kBenchBarH) < 0.01f);
    CHECK(std::abs(with.rightTray.y - (with.benchBar.y + with.benchBar.h)) < 0.01f);
    // Tiled looks: inside the gaps too, nothing overlaps the bar.
    m.gap = 6.0f;
    const ShellGeometry tiled = computeShell(standardLayout(1), 1600, 960, 1.0f, 0.0f, m);
    CHECK(tiled.benchBar.y >= tiled.title.y + tiled.title.h);
    CHECK(tiled.topShelf.y >= tiled.benchBar.y + tiled.benchBar.h);
}

TEST(benches_read_file_bounded) {
    // A shared .sfbench: read through the layout reader and back; a file over the cap is refused before it is read.
    const std::string good = tempPath("sf_bench_good.sfbench"), big = tempPath("sf_bench_big.sfbench"), dup = tempPath("sf_bench_dup.sfbench");
    Bench b;
    b.name = "Hard surface";
    b.mode = "paint";
    UiLayout l = builtinBenchLayout("topology", 1, standardLayout(1));
    b.layout = toJson(l);
    std::ofstream(good, std::ios::binary) << benchFileJson(b, b.name).dump();
    Bench in;
    std::string err;
    CHECK(readBenchFile(good, 1, in, err));
    CHECK(in.name == "Hard surface");
    CHECK(in.mode == "paint");
    UiLayout back;
    CHECK(fromJson(in.layout, back, err, 1));
    CHECK(back.rightTray == l.rightTray);
    CHECK(back.toolSections == l.toolSections);
    {
        std::ofstream f(big, std::ios::binary);
        f << "{\"sculptforgeBench\": 1, \"layout\": {}, \"name\": \"";
        f << std::string(kBenchFileMax, 'x') << "\"}";
    }
    err.clear();
    CHECK(!readBenchFile(big, 1, in, err));
    CHECK(err.find("too big") != std::string::npos);
    std::ofstream(dup, std::ios::binary) << "{\"sculptforgeBench\": 1, \"sculptforgeBench\": 1, \"layout\": {}}";
    CHECK(!readBenchFile(dup, 1, in, err)); // (a repeated key: the strict reader refuses it)
    CHECK(!readBenchFile(tempPath("sf_bench_missing.sfbench"), 1, in, err));
    for (const std::string& p : {good, big, dup}) std::filesystem::remove(p);
}
