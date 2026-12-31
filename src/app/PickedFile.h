// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// What a file from Android's file list is opened as (NativeDialog.cpp copies it in first). The app that offers the file gives
// its name, or none: then the first bytes tell, for the formats we open. Never a guess: unknown is refused in plain words.
#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <vector>

namespace sf::dialogs {

inline constexpr size_t kPickedHeadBytes = 64 * 1024; // how much of the file pickedFile wants to see

inline constexpr const char* kPickedUnknown = "SculptForge can't open this kind of file.";
inline constexpr const char* kPickedEmpty = "This file is empty.";
inline constexpr const char* kPickedUnread = "This file couldn't be read. If it is in the cloud, download it to this device first.";

struct PickedFile {
    std::string name;              // a safe file name whose ending says the kind; empty when refused
    const char* refusal = nullptr; // one of the texts above
};

// `shown`: the name the offering app gives ("" = none), not to be trusted. `head`: the first bytes, `size`: the whole file's.
// `patterns`: the dialog's endings ("obj;glb;*"), "" = any file.
PickedFile pickedFile(const std::string& shown, std::span<const uint8_t> head, uint64_t size, const std::string& patterns);

inline constexpr const char* kPickedKeptSaved =
    "This is the file as it was picked. The version you saved in SculptForge is still under File > Open Recent.";

// A file being copied in has this name until it is kept; no picked file is ever called so (a name never starts with a dot).
inline constexpr const char* kPickedIncoming = ".incoming.part";

// What becomes of a picked file whose name is in use in the folder of picked files.
enum class Keep {
    Same,    // the copy there has the same content: use it
    Number,  // keep both: the new one is called "2 name"
    Replace, // the new one takes its place
};
// `sameContent`: with the copy there. `saveWritesBack`: the copy may hold work (a project: Save writes to it). `takenNow`: the
// copy is another file of this very pick.
Keep keepChoice(bool sameContent, bool saveWritesBack, bool takenNow);
bool saveWritesBack(const std::string& name); // by its ending

struct KeptFile {
    std::string path;           // UTF-8; "" = it couldn't be kept
    const char* note = nullptr; // kPickedKeptSaved when a different version stays beside it
};
// Moves the copied-in file into `dir` as `name`. Never over a project that differs: Save writes an opened project back to its
// copy there, and picking the original again took that work's place (12-31). `taken`: what this pick has kept already.
KeptFile keepPicked(const std::filesystem::path& incoming, const std::filesystem::path& dir, const std::string& name,
                    const std::vector<std::string>& taken = {});

} // namespace sf::dialogs
