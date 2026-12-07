// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// File > ArtCraft: models made in ArtCraft (an AI image to 3D app) reach SculptForge as FILES in a folder the user
// picks, and leave it the same way. Nothing else is shared: no ports, no MCP, no network, no process is started, and
// nothing in the folder is ever run. ArtCraft's own settings and credentials are never read.
//
// What comes in is hostile (any program, or a download, can put a file there). list() looks at ONE folder (and its
// direct sub-folders), never follows a link, and shows at most kMaxListed plain .glb / .gltf / .obj files under their
// size caps, newest first. Nothing is imported by itself: the user picks one, and stage() then reads it ONCE (size
// capped), checks it (a well-formed GLB, no external file references, a text OBJ) and writes the checked bytes into a
// private temporary folder the importer reads from, so the file can't change between the check and the import.
// The importer (io/GltfIO.cpp, io/ObjIO.cpp) has its own bounds on top of these.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace sf::ai::artcraft {

inline constexpr size_t kMaxListed = 200;                    // files shown
inline constexpr size_t kMaxScanned = 4000;                  // directory entries looked at, over the folder and its sub-folders
inline constexpr size_t kMaxSubFolders = 50;                 // sub-folders looked into
inline constexpr uint64_t kMaxGlbBytes = uint64_t(200) << 20; // the same cap as every generated GLB (ai/GlbFetch.h)
inline constexpr uint64_t kMaxGltfBytes = uint64_t(64) << 20; // a .gltf is JSON with data: URIs
inline constexpr uint64_t kMaxObjBytes = uint64_t(256) << 20;

enum class Kind { Glb, Gltf, Obj };

struct ModelFile {
    std::string path;     // UTF-8
    std::string name;     // as shown: the file name, "sub-folder/name" one level down
    Kind kind = Kind::Glb;
    uint64_t bytes = 0;
    int64_t modified = 0; // seconds since 1970 (UTC)
};

struct Listing {
    std::vector<ModelFile> files; // newest first
    size_t refused = 0;           // links and files over their cap, not shown
    bool truncated = false;       // more files than kMaxListed / kMaxScanned: the newest are shown
};

// The kind a file name's extension says (case does not matter); false for anything else.
bool kindOfName(const std::string& name, Kind& kind);
const char* kindName(Kind kind); // "GLB", "glTF", "OBJ"
uint64_t sizeCap(Kind kind);

// Where ArtCraft usually saves a generated model (<home>/Artcraft/downloads) or "". Only text: nothing is looked at, so
// it can start the folder dialog without SculptForge reading a folder the user has not chosen.
std::string suggestedFolder();

// The model files in FOLDER. False with ERROR when the folder can't be read.
bool list(const std::string& folder, Listing& out, std::string& error);

struct Staged {
    bool ok = false;
    std::string path;       // the checked copy to import
    std::string privateDir; // delete with discard() after the import
    std::string name;       // the file's name as the user saw it
    std::string error;
};

// Reads PATH (a plain file, not a link, within its size cap), checks it and writes it to a private folder. A file that
// fails any check gives ok = false and a plain message.
Staged stage(const std::string& path);
// Deletes the private folder (only when it is one stage() made).
void discard(Staged& staged);

// The checks stage() makes, on bytes already read (tests, fuzz): a well-formed GLB without external file references,
// a .gltf whose buffers and images are all data: URIs, an OBJ that is text. ERROR says why when false.
bool checkModelBytes(Kind kind, const std::string& bytes, std::string& error);

} // namespace sf::ai::artcraft
