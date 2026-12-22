// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// A second launch hands over to the running copy (core/SingleInstance.h) instead of opening a second window with a
// Restore Autosave offer: the first copy holds the lock, the second finds it held, leaves a request and quits; the
// first takes the request (a file to open, or only to come to the front). A lock dies with its process, a request
// is only taken as a plain one-line file of ours.
#include "TestHarness.h"

#include "core/SingleInstance.h"

#include <filesystem>
#include <fstream>
#include <string>

using namespace sf;
namespace fs = std::filesystem;

namespace {

std::string freshDir(const char* name) {
    const fs::path d = fs::path(sf::test::tempPath("sculptforge_single_instance")) / name;
    std::error_code ec;
    fs::remove_all(d, ec);
    fs::create_directories(d, ec);
    return (d / "").string();
}

} // namespace

TEST(single_instance_second_launch_finds_the_lock_held) {
    const std::string dir = freshDir("single-instance-lock");
    CHECK(!single_instance::isHeld(dir));
    CHECK(single_instance::acquire(dir)); // the first copy
    CHECK(fs::exists(dir + "instance.lock"));
    CHECK(single_instance::isHeld(dir)); // a second launch (another open of the file) finds it held
    CHECK(single_instance::acquire(dir)); // asking again from the holder is still the holder
    single_instance::release();
    CHECK(!single_instance::isHeld(dir)); // gone with the first copy (a crash does the same): the next launch is the first
    CHECK(single_instance::acquire(dir));
    single_instance::release();
}

TEST(single_instance_request_reaches_the_running_copy) {
    const std::string dir = freshDir("single-instance-request");
    CHECK(single_instance::acquire(dir));
    std::string path;
    CHECK(!single_instance::takeRequest(dir, path)); // nothing waiting
    CHECK(single_instance::sendRequest(dir, "scene.sfproj"));
    CHECK(single_instance::requestPending(dir));
    CHECK(single_instance::takeRequest(dir, path));
    CHECK(fs::path(path).is_absolute()); // the first copy's folder is not the second's
    CHECK(fs::path(path).filename() == "scene.sfproj");
    CHECK(!single_instance::requestPending(dir)); // taken once
    CHECK(single_instance::sendRequest(dir, ""));  // only "come to the front"
    CHECK(single_instance::takeRequest(dir, path));
    CHECK(path.empty());
    single_instance::release();
}

TEST(single_instance_stale_request_and_hostile_files_are_not_acted_on) {
    const std::string dir = freshDir("single-instance-hostile");
    CHECK(single_instance::sendRequest(dir, "old.sfproj")); // left by a copy that died before anyone took it
    CHECK(single_instance::acquire(dir));                   // a new first copy does not open it
    CHECK(!single_instance::requestPending(dir));
    std::string path;
    { // a directory where the file belongs
        fs::create_directories(dir + "instance-request.txt");
        CHECK(!single_instance::takeRequest(dir, path));
        CHECK(!fs::exists(dir + "instance-request.txt"));
    }
    { // too long: dropped, the copy still comes to the front
        std::ofstream(dir + "instance-request.txt", std::ios::binary) << std::string(single_instance::kMaxRequestBytes + 10, 'a') << '\n';
        CHECK(single_instance::takeRequest(dir, path));
        CHECK(path.empty());
    }
    { // only the first line counts
        std::ofstream(dir + "instance-request.txt", std::ios::binary) << "a.sfproj\nb.sfproj\n";
        CHECK(single_instance::takeRequest(dir, path));
        CHECK(path == "a.sfproj");
    }
#if !defined(_WIN32)
    { // a link is never followed
        std::error_code ec;
        std::ofstream(dir + "target.txt") << "evil.sfproj\n";
        fs::create_symlink(dir + "target.txt", dir + "instance-request.txt", ec);
        CHECK(!single_instance::takeRequest(dir, path));
        CHECK(path.empty());
    }
#endif
    single_instance::release();
}

// The restart of an update starts without the lock. A file another launch hands over meanwhile is kept (not dropped,
// and not opened by two copies) and the copy takes it once the lock is its own.
TEST(single_instance_waiting_copy_queues_a_request_until_it_holds_the_lock) {
    const std::string dir = freshDir("single-instance-wait");
    static bool oldCopyHoldsLock;
    oldCopyHoldsLock = true; // (the old version, closing: another process, so a flag here)
    const auto tryLock = [](const std::string& d) { return !oldCopyHoldsLock && single_instance::acquire(d); };
    std::string queued;
    bool raise = true;
    CHECK(!single_instance::pollWithoutLock(dir, queued, raise, tryLock)); // the new one, waiting: nothing yet
    CHECK(!raise && queued.empty());
    CHECK(single_instance::sendRequest(dir, "a.sfproj")); // the user opens a file meanwhile
    CHECK(!single_instance::pollWithoutLock(dir, queued, raise, tryLock));
    CHECK(raise && !queued.empty() && !single_instance::requestPending(dir)); // taken: nobody else opens it
    CHECK(!single_instance::pollWithoutLock(dir, queued, raise, tryLock)); // still waiting: nothing opens yet
    CHECK(!raise && !queued.empty());
    oldCopyHoldsLock = false; // the old version has gone
    CHECK(single_instance::pollWithoutLock(dir, queued, raise, tryLock)); // the lock is taken ...
    CHECK(fs::path(queued).filename() == "a.sfproj");          // ... and the file is still there to open, once
    CHECK(!single_instance::requestPending(dir));
    single_instance::release();
}
