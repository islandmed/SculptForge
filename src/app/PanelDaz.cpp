// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// File > DAZ Studio and Poser (io/DazBridge.h): set up the two scripts, load the figure they send, Send back, and
// say so before the points a morph needs are lost. Off until the scripts are set up (the exchange folder exists);
// SculptForge then checks it once a second and writes its heartbeat there. No sockets, ports or other IPC.
#include "app/App.h"
#include "app/I18n.h"
#include "app/Theme.h"
#include "app/Ui.h"

#include "core/Multires.h"
#include "io/DazBridge.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>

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
    const std::string label = std::string(trAction(a->id, a->label)) + "##" + a->id;
    if (ImGui::MenuItem(label.c_str(), shortcut.empty() ? nullptr : shortcut.c_str(), false, !a->enabled || a->enabled()) &&
        a->run) {
        app.actions().touch(a->id);
        a->run();
    }
    ui::HelpAction(app, id);
}

std::string named(const char* format, const char* name) {
    char text[1024];
    std::snprintf(text, sizeof text, tr(format), name);
    return text;
}

// What the scripts start: the AppImage itself (not its temporary mount), the .app bundle on macOS, else this program.
std::string scriptsProgram() {
    if (const char* appimage = std::getenv("APPIMAGE"); appimage && *appimage) return appimage;
    const char* base = SDL_GetBasePath();
    if (!base) return {};
    std::string dir = base;
#ifdef __APPLE__
    if (const size_t app = dir.find(".app/"); app != std::string::npos) return dir.substr(0, app + 4);
#endif
#ifdef _WIN32
    return dir + "sculptforge.exe";
#else
    return dir + "sculptforge";
#endif
}

void centreNext() {
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(ImVec2(vp->WorkPos.x + vp->WorkSize.x * 0.5f, vp->WorkPos.y + vp->WorkSize.y * 0.5f),
                            ImGuiCond_Always, ImVec2(0.5f, 0.5f));
}

} // namespace

bool App::dazLinked() const {
#if defined(__ANDROID__) || defined(SF_IOS)
    return false; // no desktop app to send back to
#endif
    for (const Part& p : doc_.parts)
        if (p.morph) return true;
    return false;
}

std::string App::dazBackLabel() const {
    std::string err;
    const int i = dazSendPart(doc_, err);
    const FolderApp* app = i >= 0 ? dazAppById(doc_.parts[size_t(i)].morph->app) : nullptr;
    return app ? named("Send back to %s", app->name) : std::string(tr("Send back"));
}

void App::sendDazBack() {
    std::string err;
    const int i = dazSendPart(doc_, err);
    if (i >= 0 && !dazPointsKept(doc_, i)) {
        if (const FolderApp* app = dazAppById(doc_.parts[size_t(i)].morph->app)) {
            dazAlert_ = DazAlert::NotSent;
            dazAlertApp_ = app->name;
        }
    }
    viewportToast_.clear(); // (an earlier "Sent back" note must not stand over a send that is refused)
    runCommand("daz_send"); // (refuses changed points too, and says why on the status line)
    // The next step is in the other app: a note over the 3D view, whole at any size (the top bar cuts it).
    const FolderApp* app = i >= 0 ? dazAppById(doc_.parts[size_t(i)].morph->app) : nullptr;
    if (lastCommandOk_ && app) toastInViewport(named("Sent back: now run Get from SculptForge in %s", app->name), 8.0);
}

void App::receiveFromDaz() {
    runCommand("daz_receive");
    if (lastCommandOk_) frameView(sceneBounds());
}

void App::setDazLibraryFolder(const std::string& appId, const std::string& folder) {
    const FolderApp* app = dazAppById(appId);
    if (!app || !isFolder(folder)) {
        status_ = "Not a folder: " + folder;
        return;
    }
    DazSetup setup;
    setup.app = appId;
    setup.folder = folder;
    setup.files = dazPlanScripts(*app, folder, dazExchangeRoot(), scriptsProgram());
    dazSetup_ = std::move(setup);
}

bool App::dazWaiting() const {
    const std::string root = dazExchangeRoot();
    if (root.empty()) return false;
    for (const FolderApp* app : {&kDazApp, &kPoserApp})
        if (folderManifestStamp(folderInbox(*app, root)) != 0) return true;
    return false;
}

void App::drawDazMenu() {
    if (!ImGui::BeginMenu(tr("DAZ Studio and Poser"))) return;
    menuAction(*this, "file.send_daz");
    menuAction(*this, "file.receive_daz");
    ImGui::MenuItem(tr("Get automatically##daz"), nullptr, &dazAutoReceive_);
    ui::HelpText("Get automatically", nullptr,
                 "Load the figure as soon as the Send to SculptForge script writes it (checked once a second). Off: use "
                 "Get from DAZ Studio or Poser.",
                 "File > DAZ Studio and Poser");
    ImGui::Separator();
    menuAction(*this, "file.setup_daz");
    menuAction(*this, "file.setup_poser");
    ImGui::TextDisabled("%s", tr("Set up once, then use Send to SculptForge\nthere (Help > User Guide > DAZ Studio and Poser)."));
    ImGui::EndMenu();
}

void App::pollDaz() {
    watchDazPoints();
    const std::string root = dazExchangeRoot();
    if (root.empty()) return;
    if (uiConfigDeterministic_ && !std::getenv("SCULPTFORGE_DAZ_EXCHANGE")) return; // (tests never read the user's folder)
    // UI tests check every frame (their frames are simulated); the app once a second.
    const Uint64 now = SDL_GetTicksNS();
    const Uint64 interval = options_.uiTest.empty() ? 1'000'000'000ull : 0;
    if (dazLastPollNs_ != 0 && now - dazLastPollNs_ < interval) return;
    dazLastPollNs_ = now;
    if (!isFolder(root)) return; // never set up
    if (dazLastBeatNs_ == 0 || now - dazLastBeatNs_ >= 2'000'000'000ull) {
        dazLastBeatNs_ = now;
        dazWriteHeartbeat(root);
    }
    if (!dazAutoReceive_ || doc_.sculptor.strokeActive() || drag_ != Drag::None || solverBusy()) return;
    // A script removes its manifest first and writes it last; reading removes it. A manifest that doesn't parse yet
    // may be half written: it is left until it changes.
    int k = 0;
    for (const FolderApp* app : {&kDazApp, &kPoserApp}) {
        const std::string inbox = folderInbox(*app, root);
        const long long t = folderManifestStamp(inbox);
        long long& seen = dazManifestStamp_[k++];
        if (t == 0 || t == seen) continue;
        seen = t;
        FolderManifest m;
        std::string err;
        if (!readFolderManifest(*app, folderManifestPath(inbox), m, err)) continue;
        seen = 0; // read and removed: the next one is new whatever its time and size
        receiveFromDaz();
        return;
    }
}

// Says, once per Part, when something is about to lose or has lost the points Send back needs.
void App::watchDazPoints() {
    if (doc_.sculptor.strokeActive() || solverBusy()) return;
    const int i = doc_.activePart;
    if (i < 0 || i >= doc_.partCount()) return;
    const Part& part = doc_.parts[size_t(i)];
    if (!part.morph) return;
    const FolderApp* app = dazAppById(part.morph->app);
    if (!app) return;
    if (doc_.sculptor.dyntopo.enabled && dazWarnedDyntopo_.insert(part.id).second) {
        dazAlert_ = DazAlert::Dyntopo;
        dazAlertApp_ = app->name;
        return;
    }
    const uint64_t revision = doc_.undo.revision();
    if (dazCheckedPart_ == part.id && dazCheckedRevision_ == revision) return;
    dazCheckedPart_ = part.id;
    dazCheckedRevision_ = revision;
    if (subdivLevelCount(doc_.mesh) > 0) return; // (Divide keeps the base level, and checking it would rebuild it)
    if (!dazPointsKept(doc_, i) && dazWarnedPoints_.insert(part.id).second) {
        dazAlert_ = DazAlert::Changed;
        dazAlertApp_ = app->name;
    }
}

void App::drawDazDialogs() {
    const float sc = uiScale_;
    constexpr ImGuiWindowFlags kFlags =
        ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_AlwaysAutoResize;
    const ImVec2 button(160.0f * sc, 0);
    if (dazAlert_ != DazAlert::None) {
        const DazAlert alert = dazAlert_;
        const char* app = dazAlertApp_.c_str();
        bool act = false, close = false;
        centreNext();
        if (ImGui::Begin((std::string(tr("Send back needs the same points")) + "###dazpoints").c_str(), nullptr, kFlags)) {
            ImGui::PushTextWrapPos(440.0f * sc);
            if (alert == DazAlert::Dyntopo) {
                ImGui::TextWrapped("%s", named("Dynamic topology adds and removes points. %s can only take back the same "
                                               "points, in the same order, that it sent.", app).c_str());
            } else {
                if (alert == DazAlert::NotSent) ImGui::TextColored(theme::danger, "%s", tr("Nothing was sent."));
                ImGui::TextWrapped("%s", named("This Part's points are not the ones %s sent: dynamic topology, a remesh, "
                                               "decimate or a cut changes them.", app).c_str());
                ImGui::Spacing();
                ImGui::TextWrapped("%s", tr("Way back: Undo until before that step. If the step is gone: duplicate this "
                                            "Part, send the figure again, then use Project Detail from the copy."));
            }
            ImGui::PopTextWrapPos();
            ImGui::Spacing();
            act = ImGui::Button(alert == DazAlert::Dyntopo ? tr("Turn it off##daz") : tr("Undo##daz"), button);
            ImGui::SameLine();
            close = ImGui::Button(alert == DazAlert::Dyntopo ? tr("Keep it on##daz") : tr("Close##daz"), button) ||
                    ImGui::IsKeyPressed(ImGuiKey_Escape);
        }
        ImGui::End();
        if (act || close) dazAlert_ = DazAlert::None;
        if (act && alert == DazAlert::Dyntopo) doc_.sculptor.dyntopo.enabled = false;
        if (act && alert != DazAlert::Dyntopo) {
            runCommand("undo");
            dazWarnedPoints_.clear(); // (still changed after that step: say so again)
        }
    }
    if (!dazSetup_) return;
    const FolderApp* app = dazAppById(dazSetup_->app);
    const bool daz = dazSetup_->app == kDazApp.id;
    bool go = false, cancel = false;
    centreNext();
    if (app && ImGui::Begin((named("Set up %s", app->name) + "###dazsetup").c_str(), nullptr, kFlags)) {
        ImGui::PushTextWrapPos(520.0f * sc);
        const bool inPlace = std::all_of(dazSetup_->files.begin(), dazSetup_->files.end(),
                                         [](const PoseFile& f) { return f.state == PoseFile::State::Same; });
        ImGui::TextUnformatted(inPlace ? tr("Already set up: these files are in place.") : tr("SculptForge will write these files:"));
        ImGui::TextDisabled("%s", dazSetup_->folder.c_str());
        bool changed = false;
        for (const PoseFile& f : dazSetup_->files) {
            using State = PoseFile::State;
            const char* state = f.state == State::New    ? "new file"
                                : f.state == State::Same ? "already there"
                                : f.state == State::Ours ? "will be updated"
                                                         : "changed by someone";
            changed = changed || f.state == State::Changed;
            std::string rel = f.path.size() > dazSetup_->folder.size() ? f.path.substr(dazSetup_->folder.size()) : f.path;
            while (!rel.empty() && rel.front() == '/') rel.erase(rel.begin());
            ImGui::Bullet();
            ImGui::TextWrapped("%s  (%s)", rel.c_str(), tr(state));
        }
        if (changed) {
            ImGui::Spacing();
            ImGui::Checkbox(tr("Replace the changed files##daz"), &dazSetup_->replace);
        }
        ImGui::Spacing();
        ImGui::TextWrapped("%s", daz ? tr("Then in DAZ Studio: Content Library > Scripts > RAMWorks > RAMWorks SculptForge Bridge > Send to SculptForge.")
                                     : tr("Then restart Poser: Scripts > RAMWorks SculptForge Bridge > Send to SculptForge."));
        ImGui::TextDisabled("%s", tr("Scripts by RAMWorks & Claude (CC BY 4.0)."));
        ImGui::PopTextWrapPos();
        ImGui::Spacing();
        go = ImGui::Button(tr("Set up##daz"), button);
        ImGui::SameLine();
        cancel = ImGui::Button(tr("Cancel##daz"), button) || ImGui::IsKeyPressed(ImGuiKey_Escape);
    }
    if (app) ImGui::End();
    if (go) {
        std::string message;
        lastCommandOk_ = dazWriteScripts(dazSetup_->files, dazExchangeRoot(), dazSetup_->replace, message);
        status_ = message;
    }
    if (go || cancel || !app) dazSetup_.reset();
}

} // namespace sf
