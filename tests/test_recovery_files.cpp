// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// app/RecoveryFiles.h: which autosave a start offers, and that an unanswered one is never rotated away. Real files; the app
// itself is tests/recovery/check_recovery_card.py.
#include "TestHarness.h"

#include "app/RecoveryFiles.h"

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
