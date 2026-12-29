// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// File > DAZ Studio and Poser: a morph round trip through files in one folder, SculptForge's own (io/FolderBridge.h's
// manifest and checks). The scripts in integrations/daz and integrations/poser (RAMWorks & Claude, CC BY 4.0) write a
// figure there; SculptForge loads it, remembers on its Part which app it came from and which points it had, and
// Send back writes the base level, same points in the same order. Nothing else is shared: no ports or other IPC, and
// nothing in the folder is ever run.
//
//   <root>/<app>_to_sculptforge/manifest.json + figure.obj   written by the script, removed once read
//   <root>/sculptforge_to_<app>/FromSculptForge.obj          written by Send back, read by "Get from SculptForge"
//   <root>/alive.txt                                         SculptForge's time in seconds while it is open
#pragma once

#include "core/Commands.h"
#include "core/Document.h"
#include "io/FolderBridge.h"

#include <cstdint>
#include <string>
#include <vector>

namespace sf {

inline constexpr FolderApp kDazApp{"daz", "DAZ Studio", "sculptforge-daz", "daz_to_sculptforge", "sculptforge_to_daz",
                                   "File > DAZ Studio and Poser", "script", "run Get from SculptForge in DAZ Studio"};
inline constexpr FolderApp kPoserApp{"poser", "Poser", "sculptforge-poser", "poser_to_sculptforge", "sculptforge_to_poser",
                                     "File > DAZ Studio and Poser", "script", "run Get from SculptForge in Poser"};
inline constexpr const char* kDazReturnName = "FromSculptForge.obj";

const FolderApp* dazAppById(const std::string& id); // "daz" or "poser", else null

// $SCULPTFORGE_DAZ_EXCHANGE, else <app data>/daz. It exists once the scripts were set up.
std::string dazExchangeRoot();
void dazWriteHeartbeat(const std::string& root);

// The faces of a mesh by their point numbers, whatever their order or diagonal: what a morph depends on besides the
// number of points.
uint64_t dazPointsKey(const Mesh& mesh);
// Part `i` came through this bridge and its base level still has the points it arrived with.
bool dazPointsKept(const Document& doc, int i);
// The Part Send back writes: the active one when it came through the bridge, else the only one that did; -1 = none
// (`error` says why).
int dazSendPart(const Document& doc, std::string& error);

// Loads the waiting figure of `app`: replaces the Part it came from before (undoable) or a fresh scene, else adds a
// Part. The manifest and its OBJ are removed (so an old trip is never read twice), and so is an earlier Send back.
bool dazReceive(Document& doc, const FolderApp& app, const std::string& root, std::string& message);
// Writes the base level of dazSendPart to <root>/sculptforge_to_<app>/FromSculptForge.obj. Refuses changed points.
bool dazSendBack(Document& doc, const std::string& root, std::string& message);

// ---- Setting up the scripts ----

struct PoseFile {
    enum class State { New, Same, Ours, Changed }; // Ours: differs only in the folder and program lines
    std::string path; // UTF-8, under the folder the user picked
    std::string data;
    State state = State::New;
};
// What setting up `app` writes into `folder` (a DAZ Studio library, or Poser's own folder), against what is there.
std::vector<PoseFile> dazPlanScripts(const FolderApp& app, const std::string& folder, const std::string& root,
                                          const std::string& program);
// Writes them (New and Ours always, Changed only with `replaceChanged`) and makes the exchange folder.
bool dazWriteScripts(const std::vector<PoseFile>& files, const std::string& root, bool replaceChanged,
                     std::string& message);

void registerDazCommands(CommandRegistry& registry);

} // namespace sf
