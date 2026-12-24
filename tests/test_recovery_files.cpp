// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// app/RecoveryFiles.h: which autosave a start offers, and that an unanswered one is never rotated away; core/Project.h: a
// recovery copy opens as untitled work and no save command writes over it. Real files; the app itself is
// tests/recovery/check_recovery_card.py.
#include "TestHarness.h"

#include "app/RecoveryFiles.h"
#include "core/Commands.h"
#include "core/Project.h"

#include <chrono>
#include <iterator>

using namespace sf::recovery;

namespace {

struct Folder {
    std::filesystem::path path;
    std::string dir;
    explicit Folder(const char* name) : path(std::filesystem::temp_directory_path() / name) {
        std::filesystem::remove_all(path);
        std::filesystem::create_directories(path);
        dir = sf::pathToUtf8(path) + "/";
    }
    ~Folder() { std::filesystem::remove_all(path); }
};

// A file holding `text`, written `age` seconds ago.
void put(const std::string& file, const std::string& text, int age) {
    std::ofstream(sf::pathFromUtf8(file), std::ios::binary | std::ios::trunc) << text;
    std::filesystem::last_write_time(sf::pathFromUtf8(file), std::filesystem::file_time_type::clock::now() - std::chrono::seconds(age));
}

std::string bytes(const std::string& file) {
    std::ifstream in(sf::pathFromUtf8(file), std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

} // namespace

TEST(an_autosave_newer_than_the_clean_exit_is_offered) {
    Folder f("sf_recovery_offered");
    CHECK(offered(f.dir).empty());
    put(autosaveFile(f.dir), "work", 60);
    CHECK(offered(f.dir) == autosaveFile(f.dir)); // no quit yet: a crash
    markCleanExit(f.dir);
    CHECK(offered(f.dir).empty());
    std::filesystem::remove(sf::pathFromUtf8(autosaveFile(f.dir)));
    put(previousFile(f.dir), "older work", 30);
    put(cleanExitFile(f.dir), "", 90);
    CHECK(offered(f.dir) == previousFile(f.dir));
}

TEST(the_offered_autosave_outlives_later_sessions_autosaves) {
    Folder f("sf_recovery_held");
    put(autosaveFile(f.dir), "crashed work", 60);
    put(infoPath(autosaveFile(f.dir)), "Dragon\n", 60);
    put(previousFile(f.dir), "older", 120);
    std::string file = offered(f.dir);
    CHECK(setAside(f.dir, file));
    CHECK(file == heldFile(f.dir));
    CHECK(bytes(infoPath(file)) == "Dragon\n");
    CHECK(bytes(previousFile(f.dir)) == "older"); // the rotation's own files are not touched
    for (const char* session : {"second", "third"}) { // each: its autosave over the one before, then a crash
        file = offered(f.dir);
        CHECK(file == heldFile(f.dir));
        CHECK(setAside(f.dir, file));
        if (isFile(autosaveFile(f.dir))) CHECK(moveAutosave(autosaveFile(f.dir), previousFile(f.dir)));
        put(autosaveFile(f.dir), session, 1);
        CHECK(bytes(heldFile(f.dir)) == "crashed work");
    }
    takeBack(f.dir, file); // Restore my work
    CHECK(file == autosaveFile(f.dir));
    CHECK(bytes(file) == "crashed work");
    CHECK(bytes(infoPath(file)) == "Dragon\n");
    CHECK(bytes(previousFile(f.dir)) == "third");
    CHECK(!isFile(heldFile(f.dir)));
}

TEST(an_answered_held_autosave_is_not_offered_and_newer_work_still_is) {
    Folder f("sf_recovery_answered");
    put(heldFile(f.dir), "declined", 60);
    markCleanExit(f.dir); // Start fresh
    CHECK(offered(f.dir).empty());
    put(cleanExitFile(f.dir), "", 30);
    put(autosaveFile(f.dir), "newer crash", 1);
    CHECK(offered(f.dir) == autosaveFile(f.dir));
}

TEST(a_recovery_copy_opens_untitled_and_is_never_saved_over) {
    Folder f("sf_recovery_copies");
    sf::setProjectAutosaveFolder(f.dir);
    sf::CommandRegistry reg;
    sf::Document doc;
    CHECK(reg.execute(doc, "new_sphere", {{"subdivisions", 1.0}}).ok);
    const std::string mine = f.dir + "mine.sfproj";
    CHECK(reg.execute(doc, "save_project", {{"path", mine}}).ok);
    for (const char* name : {"autosave", "autosave.prev", "autosave.unanswered", "ai-replaced", "ai-replaced.1", "ai-replaced.2"}) {
        const std::string bare = f.dir + name, copy = bare + ".sfproj";
        std::filesystem::copy_file(sf::pathFromUtf8(mine), sf::pathFromUtf8(copy));
        const std::string before = bytes(copy);
        for (const char* command : {"open_project", "open"}) {
            CHECK(reg.execute(doc, command, {{"path", copy}}).ok);
            CHECK(doc.path.empty() && doc.dirty());
            CHECK(!reg.execute(doc, "save_project").ok); // (no path: one has to be given)
        }
        CHECK(!reg.execute(doc, "save_project", {{"path", copy}}).ok);
        CHECK(!reg.execute(doc, "save_project", {{"path", bare}}).ok); // (the extension is added first)
        CHECK(!reg.execute(doc, "save_visible_parts", {{"path", copy}}).ok);
        CHECK(bytes(copy) == before);
        std::filesystem::remove(sf::pathFromUtf8(copy));
        CHECK(!reg.execute(doc, "save_project", {{"path", copy}}).ok); // (not there yet: still the app's)
        CHECK(!isFile(copy));
    }
    CHECK(reg.execute(doc, "save_project", {{"path", mine}}).ok);
    CHECK(reg.execute(doc, "open_project", {{"path", mine}}).ok);
    CHECK(doc.path == mine && !doc.dirty()); // an ordinary project keeps its name
    std::filesystem::create_directories(f.path / "elsewhere");
    const std::string theirs = f.dir + "elsewhere/autosave.sfproj"; // the same name in a folder of the person's own
    CHECK(reg.execute(doc, "save_project", {{"path", theirs}}).ok);
    CHECK(reg.execute(doc, "open_project", {{"path", theirs}}).ok);
    CHECK(doc.path == theirs);
    sf::setProjectAutosaveFolder("");
}
