// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Which arguments of a command name files, for live mode: a tool gives them as text, the app gives them one full path
// and knows whether the command reads or writes there. What this table doesn't know, the user is asked about.
#pragma once

#include "core/Commands.h"

#include <string>
#include <vector>

namespace sf::link {

enum class AiFileUse {
    None,        // not a file: a name, a description, a list of points...
    Read,        // a file or folder the command reads
    Write,       // a file it writes (and perhaps others beside it: filesBeside)
    WriteFolder, // a folder it writes files into
    Unknown,     // not in the table: a value that looks like a path is asked about
};

AiFileUse aiFileUse(const std::string& command, const std::string& param, const Args& args);

// Text that could be a path: a separator, a leading "~" or "..", a drive, or the name of something in the current folder.
bool looksLikePath(const std::string& text);

// Text that names a preset or a file (an export preset, an alpha, an insert set): true when it is one of the names.
bool isPlainName(const std::string& param, const std::string& text);

// Windows reads some file names as something else: a colon after the drive's, a dot or space at the end, a short name ("~1"), a
// device (con, com1.txt), * ? " < > | and control characters. True when no part of `path` is such a name. By the text alone, on
// every system; "/" and "\\" both separate. Leading parts that are one of `known` (a folder or file) are not judged.
bool plainFileNames(const std::string& path, const std::vector<std::string>& known = {});

// The same for text that is perhaps no file name at all: true, too, for JSON, lists, sentences and ratios ("16:9").
bool plainText(const std::string& text);

// The files that `command`, writing `path`, also writes and that are there already ("" when none): the first one found.
std::string existingBeside(const std::string& command, const std::string& path);

// "command.param" of every text parameter whose help speaks of a file, folder or path and that is Unknown here.
std::vector<std::string> unknownFileParams(const CommandRegistry& registry);

} // namespace sf::link
