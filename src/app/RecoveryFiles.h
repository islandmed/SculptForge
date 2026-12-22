// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Which autosave the Welcome back card gives back, and where it waits until the person answers. In the settings folder:
//   autosave.sfproj             this session's recovery copy
//   autosave.prev.sfproj        the one before it
//   autosave.unanswered.sfproj  an offered one that a later session's autosave would otherwise have rotated away (one, never more)
//   clean_exit                  written by a normal quit and by "Start fresh": anything older than it is not offered
// A quit with the card unanswered writes no clean_exit, so the next start offers the same work again. No window system in here.
#pragma once

#include "app/CrashSummary.h"
#include "core/Utf8Path.h"

#include <filesystem>
#include <fstream>
#include <string>
#include <system_error>

namespace sf::recovery {

// (`dir` ends in a separator, as the app's settings folder does)
inline std::string autosaveFile(const std::string& dir) { return dir + "autosave.sfproj"; }
inline std::string previousFile(const std::string& dir) { return dir + "autosave.prev.sfproj"; }
inline std::string heldFile(const std::string& dir) { return dir + "autosave.unanswered.sfproj"; }
inline std::string cleanExitFile(const std::string& dir) { return dir + "clean_exit"; }

inline bool isFile(const std::string& file) {
    std::error_code ec;
    return std::filesystem::is_regular_file(pathFromUtf8(file), ec);
}

// The autosave a start gives back ("": none): the one set aside, else this folder's autosave (the one before it when there is
// none), if it is newer than the last clean_exit.
inline std::string offered(const std::string& dir) {
    auto newer = [&](const std::string& file) {
        if (!isFile(file)) return false;
        std::error_code ec, ec2;
        const auto saved = std::filesystem::last_write_time(pathFromUtf8(file), ec);
        const auto exited = std::filesystem::last_write_time(pathFromUtf8(cleanExitFile(dir)), ec2);
        return !ec && (ec2 || saved > exited);
    };
    if (newer(heldFile(dir))) return heldFile(dir);
    const std::string file = isFile(autosaveFile(dir)) ? autosaveFile(dir) : previousFile(dir);
    return newer(file) ? file : std::string();
}

// An autosave and the name beside it, moved over whatever stood at `to`. False: the autosave is still at `from`.
inline bool moveAutosave(const std::string& from, const std::string& to) {
    std::error_code ec, ignored;
    std::filesystem::rename(pathFromUtf8(from), pathFromUtf8(to), ec);
    if (ec) return false;
    std::filesystem::remove(pathFromUtf8(infoPath(to)), ignored);
    std::filesystem::rename(pathFromUtf8(infoPath(from)), pathFromUtf8(infoPath(to)), ignored);
    return true;
}

inline void removeAutosave(const std::string& file) {
    std::error_code ec;
    std::filesystem::remove(pathFromUtf8(file), ec);
    std::filesystem::remove(pathFromUtf8(infoPath(file)), ec);
}

// Before a session's first autosave with the card unanswered: `file` (the offered one) moves out of the rotation's way.
// False: it couldn't, so nothing may be written over it.
inline bool setAside(const std::string& dir, std::string& file) {
    if (file == heldFile(dir) || !isFile(file)) return true;
    if (!moveAutosave(file, heldFile(dir))) return false;
    file = heldFile(dir);
    return true;
}

// "Restore my work": the offered file takes the autosave's place (only that name may point at a Focus Detail file,
// core/Project.h), so a crash before the next autosave offers it again. An autosave already there becomes the previous one.
inline void takeBack(const std::string& dir, std::string& file) {
    const std::string autosave = autosaveFile(dir);
    if (file == autosave || !isFile(file)) return;
    if (isFile(autosave) && !moveAutosave(autosave, previousFile(dir))) return;
    if (moveAutosave(file, autosave)) file = autosave;
}

// What a normal quit and "Start fresh" leave: nothing saved before this moment is offered again.
inline void markCleanExit(const std::string& dir) {
    std::ofstream(pathFromUtf8(cleanExitFile(dir)), std::ios::binary | std::ios::trunc) << "SculptForge exited normally\n";
}

} // namespace sf::recovery
