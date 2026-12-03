// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The Maya bridge (#42): SculptForge and the SculptForge shelf script for Maya (integrations/maya) exchange
// meshes through ONE folder the user picks on both sides. The folder protocol itself (manifest, OBJ files, the
// strict reading) is io/FolderBridge.h, shared with the 3ds Max bridge; this file is Maya's names for it, plus
// Live. docs/guide/maya.md describes the folder and the manifest.
//
// Live (opt-in on both sides): each side sends its changed objects by itself once it has been still for
// kMayaLiveIdleNs, still through files only. The manifest's "writer" (a random id per app session) and each
// side's own state keep an app from loading back what it just wrote; mayaMeshesMatch() drops an object that
// comes back unchanged, so an echo never becomes an undo step, let alone a loop.
#pragma once

#include "io/FolderBridge.h"

namespace sf {

inline constexpr size_t kMayaManifestMaxBytes = kFolderManifestMaxBytes;
inline constexpr size_t kMayaMaxObjects = kFolderMaxObjects;
inline constexpr size_t kMayaMaxNameBytes = kFolderMaxNameBytes;
inline constexpr size_t kMayaMaxFileNameBytes = kFolderMaxFileNameBytes;
inline constexpr unsigned long long kMayaMaxObjBytes = kFolderMaxObjBytes;
inline constexpr unsigned long long kMayaLiveIdleNs = 300'000'000ull;  // Live sends once the scene is this still
inline constexpr unsigned long long kMayaPollNs = kFolderPollNs;

using MayaObject = FolderObject;
using MayaManifest = FolderManifest;

inline std::string mayaInbox(const std::string& folder) { return folderInbox(kMayaApp, folder); }
inline std::string mayaOutbox(const std::string& folder) { return folderOutbox(kMayaApp, folder); }
inline std::string mayaManifestPath(const std::string& box) { return folderManifestPath(box); }
inline std::string mayaSafeName(const std::string& name) { return folderSafeName(name); }
inline bool mayaFileNameOk(const std::string& file) { return folderFileNameOk(file); }
inline bool parseMayaManifest(const std::string& text, MayaManifest& out, std::string& error) {
    return parseFolderManifest(kMayaApp, text, out, error);
}
inline std::string writeMayaManifest(const MayaManifest& manifest) { return writeFolderManifest(kMayaApp, manifest); }
inline bool readMayaManifest(const std::string& path, MayaManifest& out, std::string& error) {
    return readFolderManifest(kMayaApp, path, out, error);
}
inline bool mayaReceive(const std::string& folder, std::vector<MeshObject>& out, MayaManifest* manifest,
                        std::string& message) {
    return folderReceive(kMayaApp, folder, out, manifest, message);
}
inline bool mayaSend(const std::vector<MeshObjectRef>& objects, const std::string& folder, std::string& message,
                     std::vector<std::string>* sentNames = nullptr, int64_t* revision = nullptr,
                     const std::string& writer = "", bool live = false) {
    return folderSend(kMayaApp, objects, folder, message, sentNames, revision, writer, live);
}
inline int64_t mayaRevision(const std::string& box) { return folderRevision(kMayaApp, box); }
inline long long mayaManifestStamp(const std::string& box) { return folderManifestStamp(box); }
inline std::string mayaNewWriterId() { return folderNewWriterId(); }
inline bool mayaMeshesMatch(const Mesh& a, const Mesh& b) { return folderMeshesMatch(a, b); }

// A hash of what an OBJ send carries (positions, triangles, quads, UVs): Live skips Parts whose hash is unchanged.
uint64_t mayaMeshHash(const Mesh& mesh);
// Only what an OBJ send writes (positions, triangles, quads, UVs, vertex paint), so Live can write it off the
// main thread while sculpting goes on.
Mesh mayaSendCopy(const Mesh& mesh);

// Live's wait: changed() at every edit, due() once nothing changed for kMayaLiveIdleNs and no stroke is on.
struct MayaLiveDebounce {
    unsigned long long since = 0; // the last change (ns); 0 = nothing waits
    void changed(unsigned long long now) { since = now ? now : 1; }
    bool pending() const { return since != 0; }
    bool due(unsigned long long now, bool stroking) const {
        return since != 0 && !stroking && now >= since && now - since >= kMayaLiveIdleNs;
    }
    void clear() { since = 0; }
};

} // namespace sf
