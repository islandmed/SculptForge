// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// File > 3ds Max: the file-exchange bridge to the SculptForge script for 3ds Max (io/FolderBridge.h,
// integrations/max), the Maya bridge's design (PanelMaya.cpp) without Live and the link. Off until the user picks an
// exchange folder with the native folder dialog; SculptForge then reads and writes only inside that folder, only when
// the user sends or gets, or (Get automatically, on once a folder is chosen) after a modification-time check of that
// folder's one manifest every 250 ms. No sockets, no ports, and nothing from the folder is ever run.
#include "app/App.h"
#include "app/Ui.h"

#include "core/Json.h"
#include "io/BridgeCommands.h"
#include "io/FolderBridge.h"

#include <filesystem>
#include <fstream>
#include <iterator>

namespace sf {

namespace {

std::filesystem::path fsPath(const std::string& utf8) { return std::filesystem::path(std::u8string(utf8.begin(), utf8.end())); }

bool isFolder(const std::string& path) {
    std::error_code ec;
    return !path.empty() && std::filesystem::is_directory(fsPath(path), ec);
}

void menuAction(App& app, const char* id) {
    const Action* a = app.actions().find(id);
    if (!a) return;
    const std::string shortcut = app.actions().shortcutText(id);
    const std::string label = std::string(trAction(a->id, a->label)) + "##" + a->id; // (the label in the chosen language)
    if (ImGui::MenuItem(label.c_str(), shortcut.empty() ? nullptr : shortcut.c_str(), false, !a->enabled || a->enabled()) &&
        a->run) {
        app.actions().touch(a->id);
        a->run();
    }
    ui::HelpAction(app, id);
}

// <prefs>/max.json: {"folder": "...", "auto_get": true}. Read strictly: a small file, a string path to an existing
// folder (else the bridge stays off).
void loadMaxPrefs(const std::string& configDir, UiPrefs& p) {
    if (configDir.empty()) return;
    std::ifstream f(fsPath(configDir + "max.json"), std::ios::binary);
    if (!f) return;
    std::string text(std::istreambuf_iterator<char>(f), {});
    Json j;
    std::string err;
    if (text.size() > 16384 || !Json::parse(text, j, err) || !j.isObject()) return;
    if (j["folder"].isString() && j["folder"].asString().size() < 4096 && isFolder(j["folder"].asString()))
        p.maxFolder = j["folder"].asString();
    p.maxAutoReceive = !p.maxFolder.empty() && j["auto_get"].asBool(true);
}

void saveMaxPrefs(const std::string& configDir, const UiPrefs& p) {
    if (configDir.empty()) return;
    Json j = Json::object();
    j.set("folder", p.maxFolder);
    j.set("auto_get", p.maxAutoReceive);
    std::ofstream f(fsPath(configDir + "max.json"), std::ios::binary | std::ios::trunc);
    f << j.dump(true) << "\n";
}

} // namespace

void App::noteMaxInboxSeen() {
    const std::string inbox = folderInbox(kMaxApp, uiPrefs_.maxFolder);
    maxSeenRevision_ = folderRevision(kMaxApp, inbox);
    maxManifestStamp_ = folderManifestStamp(inbox);
}

void App::setMaxFolder(const std::string& folder) {
    if (!isFolder(folder)) {
        status_ = "Not a folder: " + folder;
        return;
    }
    if (uiPrefs_.maxFolder.empty()) uiPrefs_.maxAutoReceive = true; // the bridge turns on with Get automatically
    uiPrefs_.maxFolder = folder;
    noteMaxInboxSeen(); // what is already there is old news: Get from 3ds Max loads it, Get automatically waits
    if (!uiConfigDeterministic_) saveMaxPrefs(configDir_, uiPrefs_);
    status_ = "3ds Max exchange folder: " + folder + " (choose the same one in 3ds Max's SculptForge script)";
}

void App::sendToMax() {
    if (uiPrefs_.maxFolder.empty()) {
        status_ = "Choose the folder to exchange meshes with 3ds Max through";
        chooseMaxFolder();
        return;
    }
    runCommand("max_send", {{"folder", uiPrefs_.maxFolder}});
}

void App::receiveFromMax() {
    if (waitsForStrokes("receive", [this] { receiveFromMax(); })) return;
    if (uiPrefs_.maxFolder.empty()) {
        status_ = "Choose the folder to exchange meshes with 3ds Max through";
        chooseMaxFolder();
        return;
    }
    noteMaxInboxSeen(); // a manual get counts as seen, so polling doesn't load it again
    runCommand("max_receive", {{"folder", uiPrefs_.maxFolder}});
    if (status_.rfind("Received", 0) == 0) frameView(sceneBounds());
}

void App::drawMaxMenu() {
    if (!ImGui::BeginMenu(tr("3ds Max"))) return;
    menuAction(*this, "file.send_max");
    menuAction(*this, "file.receive_max");
    const bool hasFolder = !uiPrefs_.maxFolder.empty();
    if (ImGui::MenuItem(tr("Get automatically##max"), nullptr, &uiPrefs_.maxAutoReceive, hasFolder)) {
        if (uiPrefs_.maxAutoReceive) noteMaxInboxSeen(); // from now on: what is there already waits for Get
        if (!uiConfigDeterministic_) saveMaxPrefs(configDir_, uiPrefs_);
    }
    ui::HelpText("Get automatically", nullptr,
                 "Load what 3ds Max sends as soon as it arrives: SculptForge checks the exchange folder's manifest every "
                 "250 ms (its modification time and size only). On once you choose the folder; off: use Get from 3ds Max.",
                 "File > 3ds Max");
    ImGui::Separator();
    menuAction(*this, "file.max_folder");
    if (hasFolder) {
        ImGui::TextDisabled(tr("Folder: %s"), uiPrefs_.maxFolder.c_str());
        if (ImGui::MenuItem(tr("Turn the 3ds Max bridge off##max"))) {
            uiPrefs_.maxFolder.clear();
            uiPrefs_.maxAutoReceive = false;
            if (!uiConfigDeterministic_) saveMaxPrefs(configDir_, uiPrefs_);
            status_ = "3ds Max bridge off: SculptForge no longer reads or writes the exchange folder";
        }
        ui::HelpText("Turn the 3ds Max bridge off", nullptr, "Forget the exchange folder; nothing in it is deleted.",
                     "File > 3ds Max");
    } else {
        ImGui::TextDisabled("%s", tr("Off: choose an exchange folder first."));
    }
    ImGui::TextDisabled("%s", tr("Needs the SculptForge script in 3ds Max\n(Help > User Guide > Working with 3ds Max)."));
    ImGui::EndMenu();
}

void App::pollMax() {
    if (!maxInitialised_) {
        maxInitialised_ = true;
        if (!uiConfigDeterministic_) loadMaxPrefs(configDir_, uiPrefs_);
        if (!uiPrefs_.maxFolder.empty()) noteMaxInboxSeen(); // what was sent before this start is old news
    }
    if (!uiPrefs_.maxAutoReceive || uiPrefs_.maxFolder.empty() || !modelMayChange(false)) return;
    // UI tests check every frame (their frames are simulated); the app every 250 ms.
    const Uint64 now = SDL_GetTicksNS();
    const Uint64 interval = options_.uiTest.empty() ? kFolderPollNs : 0;
    if (maxLastPollNs_ != 0 && now - maxLastPollNs_ < interval) return;
    maxLastPollNs_ = now;
    // The cheap check first: the manifest's modification time and size. Only when they changed is the (small,
    // size-capped) manifest read for its revision.
    const std::string inbox = folderInbox(kMaxApp, uiPrefs_.maxFolder);
    const long long t = folderManifestStamp(inbox);
    if (t == 0 || t == maxManifestStamp_) return;
    maxManifestStamp_ = t;
    FolderManifest m;
    std::string err;
    if (!readFolderManifest(kMaxApp, folderManifestPath(inbox), m, err)) return; // (half written: the next change is checked)
    if (m.revision == maxSeenRevision_) return;
    receiveFromMax();
}

} // namespace sf
