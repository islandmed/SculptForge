// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The last step of every "write next to it, then replace": put a finished temp file over the target. On Windows the
// rename fails with "Access is denied" when the target is read-only or something else has it open without delete
// sharing (a virus scanner, a sync client, an indexer); it is gone a moment later. So: try again for about a second,
// clear a read-only flag, and as a last resort copy over it. Either the target holds the new bytes or the caller gets
// an error that names the file, to show the user.
#pragma once

#include <filesystem>
#include <string>

namespace sf {

// Creates `path` as an empty file, only if nothing is there (one step for the system, so two programs can't both get it).
// False when something is there or it can't be made.
bool claimNewFile(const std::filesystem::path& path);

// Replaces `target` with `temp` (which is removed on success). On failure `temp` is removed too and `error` says why.
bool replaceFile(const std::filesystem::path& temp, const std::filesystem::path& target, std::string& error);

// The same for a project, whose old file is worth as much as the new one: never copied over. When the target can't be replaced it
// stays as it was, and the finished `temp` is kept beside it as NAME-unsaved-1.EXT (the first free number; a later failure in this
// session writes over its own one, never over a file it didn't write or that somebody has changed since). False then, and `error` names both files.
bool replaceFileOrKeepBoth(const std::filesystem::path& temp, const std::filesystem::path& target, std::string& error);

// A name beside `target` that nothing has, to write the new file under: NAME.tmp, else NAME.2.tmp and so on; empty if there is none.
// Never one that is there: it may be the only copy of somebody's work (the last resort of replaceFileOrKeepBoth, this session's or
// an earlier one's). So a half file a crash left is not reused either, and not deleted.
std::filesystem::path freeTemp(const std::filesystem::path& target);

// Where the last failed replaceFileOrKeepBoth of this session put the new version of `target`; empty if there is none.
std::filesystem::path keptBeside(const std::filesystem::path& target);

// The same for an autosave: the old one stays, `temp` goes (nobody would look for a copy beside it).
bool replaceFileOrKeepOld(const std::filesystem::path& temp, const std::filesystem::path& target, std::string& error);

} // namespace sf
