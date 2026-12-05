// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// File > Watch USD file (io/UsdWatch.h): a saved USD file reloads the Parts it made, after a quiet moment, as an undoable
// step; a Part changed here is asked about; a broken file changes nothing.
#include "TestHarness.h"

#include "core/Document.h"
#include "core/Primitives.h"
#include "io/UsdIO.h"
#include "io/UsdWatch.h"

#include <chrono>
#include <filesystem>
#include <fstream>

using namespace sf;

namespace {

namespace fs = std::filesystem;

// A USD file with the objects A (an icosphere of `a` subdivisions) and B (`b`), then a time later than any earlier write
// (a quick test can write twice inside one file-time tick, so the time is set).
std::string writeScene(const fs::path& file, int a, int b, int extra = 0) {
    Mesh ma = makeIcosphere(a), mb = makeIcosphere(b), mc = makeIcosphere(1);
    std::vector<MeshObjectRef> objects{{"A", &ma}, {"B", &mb}};
    if (extra) objects.push_back({"C", &mc});
    std::string error;
    fs::create_directories(file.parent_path());
    const bool ok = saveUsd(file.string(), objects, nullptr, "Root", error);
    static int tick = 0;
    fs::last_write_time(file, fs::file_time_type::clock::now() + std::chrono::seconds(10 * ++tick));
    return ok ? std::string() : error;
}

fs::path fresh(const char* name) {
    const fs::path dir = fs::temp_directory_path() / "sf_usd_watch" / name;
    fs::remove_all(dir);
    return dir / "scene.usda";
}

size_t trisOf(const Document& doc, const char* name) { return doc.partMesh(doc.findPart(name)).triangleCount(); }

} // namespace

TEST(usd_watch_reloads_a_saved_file_after_a_quiet_moment) {
    const fs::path file = fresh("reload");
    CHECK(writeScene(file, 1, 1).empty());
    Document doc;
    UsdWatch watch;
    std::string msg;
    CHECK(watch.start(doc, file.string(), false, msg));
    CHECK(doc.partCount() == 3 && doc.findPart("A") >= 0 && doc.findPart("B") >= 0);
    const size_t before = trisOf(doc, "A");
    CHECK(watch.poll(doc, 0.0, false).event == UsdWatch::Event::Idle);
    CHECK(watch.poll(doc, 5.0, false).event == UsdWatch::Event::Idle); // unchanged: nothing, however long

    CHECK(writeScene(file, 3, 1).empty());
    CHECK(watch.poll(doc, 10.0, false).event == UsdWatch::Event::Idle); // seen: settling
    CHECK(watch.poll(doc, 10.2, false).event == UsdWatch::Event::Idle); // not yet quiet for long enough
    CHECK(trisOf(doc, "A") == before);
    const auto r = watch.poll(doc, 10.5, false);
    CHECK(r.event == UsdWatch::Event::Reloaded);
    CHECK(trisOf(doc, "A") > before * 4); // two more subdivisions
    CHECK(watch.poll(doc, 11.5, false).event == UsdWatch::Event::Idle); // read once

    // One undo step on that Part brings the old mesh back.
    doc.selectPart(doc.findPart("A"));
    CHECK(doc.undo.undo(doc.mesh, doc.bvh));
    CHECK(doc.mesh.triangleCount() == before);
}

TEST(usd_watch_waits_while_the_file_is_still_changing) {
    const fs::path file = fresh("settle");
    CHECK(writeScene(file, 1, 1).empty());
    Document doc;
    UsdWatch watch;
    std::string msg;
    CHECK(watch.start(doc, file.string(), false, msg));
    const size_t before = trisOf(doc, "A");
    CHECK(writeScene(file, 2, 1).empty());
    CHECK(watch.poll(doc, 1.0, false).event == UsdWatch::Event::Idle);
    CHECK(writeScene(file, 3, 1).empty()); // saved again before it settled: the quiet time starts over
    CHECK(watch.poll(doc, 1.3, false).event == UsdWatch::Event::Idle);
    CHECK(watch.poll(doc, 1.6, false).event == UsdWatch::Event::Idle);
    CHECK(trisOf(doc, "A") == before);
    CHECK(watch.poll(doc, 1.8, false).event == UsdWatch::Event::Reloaded);
    CHECK(trisOf(doc, "A") == makeIcosphere(3).triangleCount()); // the last save, read once
}

TEST(usd_watch_asks_before_replacing_a_part_changed_here) {
    const fs::path file = fresh("conflict");
    CHECK(writeScene(file, 1, 1).empty());
    Document doc;
    UsdWatch watch;
    std::string msg;
    CHECK(watch.start(doc, file.string(), false, msg));
    const size_t aBefore = trisOf(doc, "A");

    // A is edited here (an undoable step in its history); B is not.
    doc.selectPart(doc.findPart("A"));
    doc.replaceMeshUndoable(makeIcosphere(2), "Edit");
    const size_t aEdited = trisOf(doc, "A");
    CHECK(aEdited != aBefore);

    CHECK(writeScene(file, 3, 3).empty());
    watch.poll(doc, 0.0, false);
    const auto r = watch.poll(doc, 1.0, false);
    CHECK(r.event == UsdWatch::Event::Conflict);
    CHECK(trisOf(doc, "B") == makeIcosphere(3).triangleCount()); // B was not changed here: reloaded at once
    CHECK(trisOf(doc, "A") == aEdited);                          // A waits for the answer
    CHECK(watch.conflicted() && watch.conflicts(doc) == std::vector<std::string>{"A"});
    CHECK(watch.poll(doc, 2.0, false).event == UsdWatch::Event::Idle);

    // Keep mine: A stays, and is asked about again only at the next save.
    watch.resolve(doc, false);
    CHECK(!watch.conflicted() && trisOf(doc, "A") == aEdited);
    CHECK(watch.poll(doc, 3.0, false).event == UsdWatch::Event::Idle);
    CHECK(trisOf(doc, "A") == aEdited);

    CHECK(writeScene(file, 3, 3, 1).empty()); // saved again, with a new object C
    watch.poll(doc, 4.0, false);
    CHECK(watch.poll(doc, 5.0, false).event == UsdWatch::Event::Conflict);
    CHECK(doc.findPart("C") >= 0); // a prim that is new in the file becomes a Part
    watch.resolve(doc, true);
    CHECK(trisOf(doc, "A") == makeIcosphere(3).triangleCount());
    doc.selectPart(doc.findPart("A")); // the file's version is one undo step: yours comes back
    CHECK(doc.undo.undo(doc.mesh, doc.bvh));
    CHECK(doc.mesh.triangleCount() == aEdited);
}

TEST(usd_watch_keeps_the_parts_when_the_file_is_broken) {
    const fs::path file = fresh("broken");
    CHECK(writeScene(file, 1, 1).empty());
    Document doc;
    UsdWatch watch;
    std::string msg;
    CHECK(watch.start(doc, file.string(), false, msg));
    const size_t before = trisOf(doc, "A");
    {
        std::ofstream f(file, std::ios::binary | std::ios::trunc);
        f << "#usda 1.0\n(\n"; // cut off in the middle
    }
    fs::last_write_time(file, fs::file_time_type::clock::now() + std::chrono::seconds(500));
    watch.poll(doc, 0.0, false);
    CHECK(watch.poll(doc, 1.0, false).event == UsdWatch::Event::Failed);
    CHECK(trisOf(doc, "A") == before);
    CHECK(watch.poll(doc, 2.0, false).event == UsdWatch::Event::Idle); // told once, not every second
    CHECK(writeScene(file, 2, 2).empty());
    watch.poll(doc, 3.0, false);
    CHECK(watch.poll(doc, 4.0, false).event == UsdWatch::Event::Reloaded);
    CHECK(trisOf(doc, "A") == makeIcosphere(2).triangleCount());
}

TEST(usd_watch_stops_when_its_parts_are_gone) {
    const fs::path file = fresh("gone");
    CHECK(writeScene(file, 1, 1).empty());
    Document doc;
    UsdWatch watch;
    std::string msg;
    CHECK(watch.start(doc, file.string(), false, msg));
    CHECK(watch.active());
    while (doc.partCount() > 1) doc.removePart(doc.partCount() - 1);
    CHECK(watch.poll(doc, 0.0, false).event == UsdWatch::Event::Stopped);
    CHECK(!watch.active());
    CHECK(!watch.start(doc, (file.parent_path() / "missing.usda").string(), false, msg));
}
