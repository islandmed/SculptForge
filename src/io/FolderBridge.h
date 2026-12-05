// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The folder bridge: SculptForge and a script inside another 3D app (the Maya shelf script, #42; the 3ds Max script,
// integrations/max) exchange meshes through ONE folder the user picks on both sides, the way Bridge apps do. Nothing
// else is shared: no sockets, ports or other IPC, and nothing in the folder is ever run. Meshes travel as OBJ (quads,
// UVs; one object per file, world space, Y-up, the other app's units as they are); a small JSON manifest per direction
// lists the objects, their names in the other app and a revision number so each side sees what is new.
// docs/guide/maya.md and docs/guide/max.md describe the folder and the manifest.
//
//   <folder>/<app>_to_sculptforge/manifest.json + r<rev>_<k>.obj   written by the other app
//   <folder>/sculptforge_to_<app>/manifest.json + r<rev>_<k>.obj   written by SculptForge
//
// What SculptForge reads is checked strictly (it may come from anything that can write to the folder): the
// manifest's size, version and every field's type; at most kFolderMaxObjects objects; names are reduced to the other
// app's characters; files must be plain *.obj names in the manifest's own folder (no folders, no "..", no absolute
// paths, no links) and regular files no bigger than kFolderMaxObjBytes.
//
// One FolderApp per partner: kMayaApp and kMaxApp. MayaBridge.h (Live: debounce, hashes) builds on this.
#pragma once

#include "io/MeshObject.h"

#include <cstdint>
#include <string>
#include <vector>

namespace sf {

inline constexpr size_t kFolderManifestMaxBytes = 256 * 1024;
inline constexpr size_t kFolderMaxObjects = 256;
inline constexpr size_t kFolderMaxNameBytes = 128;
inline constexpr size_t kFolderMaxFileNameBytes = 64;
inline constexpr unsigned long long kFolderMaxObjBytes = 8ull << 30; // 8 GiB: a 30M-triangle OBJ with UVs fits
inline constexpr unsigned long long kFolderPollNs = 250'000'000ull; // the manifest's cheap check, this often

// What differs between the partners: names and wording. The format, the folder layout and every check are the same.
struct FolderApp {
    const char* id;        // "maya": the folder names, the manifest's "sender"
    const char* name;      // "Maya", "3ds Max": what the status line says
    const char* format;    // the manifest's "format"
    const char* toDir;     // <folder>/<toDir>: what the partner wrote
    const char* fromDir;   // <folder>/<fromDir>: what SculptForge writes
    const char* menuPath;  // "File > Maya": where the exchange folder is chosen
    const char* script;    // "shelf script": what is run in the partner
    const char* getHint;   // after a send: how to load it there
};

inline constexpr FolderApp kMayaApp{"maya", "Maya", "sculptforge-maya", "maya_to_sculptforge", "sculptforge_to_maya",
                                    "File > Maya", "shelf script", "click Get from SculptForge on Maya's SculptForge shelf"};
inline constexpr FolderApp kMaxApp{"max", "3ds Max", "sculptforge-max", "max_to_sculptforge", "sculptforge_to_max",
                                   "File > 3ds Max", "script",
                                   "choose Get from SculptForge in 3ds Max's SculptForge menu (or let Watch load it)"};

struct FolderObject {
    std::string name; // the partner's node name (its characters only): the Part's bridgeName
    std::string file; // OBJ file name inside the manifest's folder
};

struct FolderManifest {
    int64_t revision = 0; // changes on every send (each side keeps the last one it loaded)
    std::string sender;   // the partner's id ("maya", "max") or "sculptforge"
    std::string senderVersion;
    std::string unit;     // the partner's linear unit when it sent; informational, OBJ is taken 1:1
    std::string writer;   // the sending app session's id (optional: "" from older versions)
    bool live = false;    // sent by Live (informational)
    std::vector<FolderObject> objects;
};

std::string folderInbox(const FolderApp& app, const std::string& folder);  // <folder>/<id>_to_sculptforge
std::string folderOutbox(const FolderApp& app, const std::string& folder); // <folder>/sculptforge_to_<id>
std::string folderManifestPath(const std::string& box);                    // <box>/manifest.json

// A name the partner accepts as is: letters, digits and '_' (anything else becomes '_'), not starting with a digit,
// at most kFolderMaxNameBytes; "" becomes "Part".
std::string folderSafeName(const std::string& name);
// A file name a manifest may list: 1..kFolderMaxFileNameBytes of [A-Za-z0-9_.-], not starting with '.', no "..",
// ending in ".obj".
bool folderFileNameOk(const std::string& file);

bool parseFolderManifest(const FolderApp& app, const std::string& text, FolderManifest& out, std::string& error);
std::string writeFolderManifest(const FolderApp& app, const FolderManifest& manifest);
// Reads at most kFolderManifestMaxBytes (a bigger file is refused unread).
bool readFolderManifest(const FolderApp& app, const std::string& path, FolderManifest& out, std::string& error);

// Loads what the partner sent (<folder>/<id>_to_sculptforge): every object's OBJ, named after its node.
bool folderReceive(const FolderApp& app, const std::string& folder, std::vector<MeshObject>& out,
                   FolderManifest* manifest, std::string& message);
// Writes the objects to <folder>/sculptforge_to_<id> with the next revision (names made safe and unique;
// `sentNames` receives them) and removes the files of earlier sends. `writer` and `live` go into the manifest.
// Each OBJ is written to a temporary name and renamed, then the manifest likewise: a reader never sees half a file.
bool folderSend(const FolderApp& app, const std::vector<MeshObjectRef>& objects, const std::string& folder,
                std::string& message, std::vector<std::string>* sentNames = nullptr, int64_t* revision = nullptr,
                const std::string& writer = "", bool live = false);

// The revision of the manifest in `box`, or -1 when there is none (or it is not valid).
int64_t folderRevision(const FolderApp& app, const std::string& box);
// The modification time and size of <box>/manifest.json in one number (0 when missing): the cheap check polling
// makes before reading it. (The size too: a copied file can keep its time, and some drives store it coarsely.)
long long folderManifestStamp(const std::string& box);

// A new random writer id (16 hex digits) for this app session.
std::string folderNewWriterId();
// The same faces and UVs, and every position within OBJ's 7 significant digits: what came back is what went out.
bool folderMeshesMatch(const Mesh& a, const Mesh& b);

} // namespace sf
