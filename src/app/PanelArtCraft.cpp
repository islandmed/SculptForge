// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// File > ArtCraft: models made in ArtCraft come in, and go out, as FILES (ai/ArtCraft.h). Open from ArtCraft lists the
// .glb / .gltf / .obj files in the folder the user picked, newest first; one click on a row opens it (after the checks of
// ai/ArtCraft.h) and a Clean up step follows: mesh problems fixed, an even surface, centred, scaled to a new sphere's
// size, on the floor. Send to ArtCraft exports the visible Parts as a GLB into a second folder the user picked and shows
// it there. Nothing is listed or read before a folder is chosen, nothing is opened by itself, no process is started and
// there is no connection of any kind.
#include "app/App.h"
#include "app/NativeDialog.h"
#include "app/Ui.h"

#include "core/Json.h"
#include "core/MeshCheck.h"
#include "core/Utf8Path.h"

#include <cctype>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iterator>

namespace sf {

namespace {

bool isFolder(const std::string& path) {
    std::error_code ec;
    return !path.empty() && std::filesystem::is_directory(pathFromUtf8(path), ec);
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

// <prefs>/artcraft.json: {"folder": "...", "send_folder": "..."}. Read strictly: a small file, string paths to folders
// that exist (else the choice stays empty).
void loadPrefs(const std::string& configDir, UiPrefs& p) {
    if (configDir.empty()) return;
    std::ifstream f(pathFromUtf8(configDir + "artcraft.json"), std::ios::binary);
    if (!f) return;
    std::string text(std::istreambuf_iterator<char>(f), {});
    Json j;
    std::string err;
    if (text.size() > 16384 || !Json::parse(text, j, err) || !j.isObject()) return;
    if (j["folder"].isString() && j["folder"].asString().size() < 4096 && isFolder(j["folder"].asString()))
        p.artcraftFolder = j["folder"].asString();
    if (j["send_folder"].isString() && j["send_folder"].asString().size() < 4096 && isFolder(j["send_folder"].asString()))
        p.artcraftSendFolder = j["send_folder"].asString();
}

void savePrefs(const std::string& configDir, const UiPrefs& p) {
    if (configDir.empty()) return;
    Json j = Json::object();
    j.set("folder", p.artcraftFolder);
    j.set("send_folder", p.artcraftSendFolder);
    std::ofstream f(pathFromUtf8(configDir + "artcraft.json"), std::ios::binary | std::ios::trunc);
    f << j.dump(true) << "\n";
}

std::string folderUrl(std::string p) {
    for (char& c : p)
        if (c == '\\') c = '/';
    std::string url = p.rfind('/', 0) == 0 ? "file://" : "file:///";
    const char* hex = "0123456789ABCDEF";
    for (unsigned char c : p) {
        if (std::isalnum(c) || std::strchr("/:-_.~", c)) url += char(c);
        else url += {'%', hex[c >> 4], hex[c & 15]};
    }
    return url;
}

std::string sizeText(uint64_t bytes) {
    char buf[32];
    if (bytes >= (uint64_t(1) << 20)) std::snprintf(buf, sizeof buf, "%.1f MB", double(bytes) / double(1 << 20));
    else std::snprintf(buf, sizeof buf, "%.0f KB", std::max(1.0, double(bytes) / 1024.0));
    return buf;
}

std::string timeText(int64_t seconds) {
    const std::time_t t = std::time_t(seconds);
    std::tm local{};
#if defined(_WIN32)
    localtime_s(&local, &t);
#else
    localtime_r(&t, &local);
#endif
    char buf[32];
    std::strftime(buf, sizeof buf, "%Y-%m-%d %H:%M", &local);
    return buf;
}

} // namespace

void App::ensureArtCraftPrefs() {
    if (artcraftPrefsLoaded_) return;
    artcraftPrefsLoaded_ = true;
    if (!uiConfigDeterministic_) loadPrefs(configDir_, uiPrefs_);
}

void App::setArtCraftFolder(const std::string& folder) {
    ensureArtCraftPrefs();
    if (!isFolder(folder)) {
        status_ = "Not a folder: " + folder;
        return;
    }
    uiPrefs_.artcraftFolder = folder;
    if (!uiConfigDeterministic_) savePrefs(configDir_, uiPrefs_);
    status_ = "ArtCraft models folder: " + folder;
    artcraftWindow_ = true;
    refreshArtCraft();
}

void App::setArtCraftSendFolder(const std::string& folder) {
    ensureArtCraftPrefs();
    if (!isFolder(folder)) {
        status_ = "Not a folder: " + folder;
        return;
    }
    uiPrefs_.artcraftSendFolder = folder;
    if (!uiConfigDeterministic_) savePrefs(configDir_, uiPrefs_);
    status_ = "ArtCraft send folder: " + folder;
}

void App::refreshArtCraft() {
    artcraftPick_ = -1;
    artcraftError_.clear();
    artcraftListing_ = {};
    if (uiPrefs_.artcraftFolder.empty()) return;
    ai::artcraft::list(uiPrefs_.artcraftFolder, artcraftListing_, artcraftError_);
}

void App::openFromArtCraft() {
    ensureArtCraftPrefs();
    artcraftWindow_ = true;
    artcraftCompact_ = false;
    refreshArtCraft();
}

void App::importFromArtCraft(size_t index, bool replace) {
    if (waitsForStrokes("add model", [this, index, replace] { importFromArtCraft(index, replace); })) return;
    if (index >= artcraftListing_.files.size()) return;
    const ai::artcraft::ModelFile file = artcraftListing_.files[index];
    auto run = [this, file, replace] {
        ai::artcraft::Staged staged = ai::artcraft::stage(file.path);
        if (!staged.ok) {
            status_ = "ArtCraft: " + staged.error;
            return;
        }
        if (replace) runCommand("open", {{"path", staged.path}});
        else appendModelFile(staged.path);
        const bool ok = lastCommandOk_ && doc_.mesh.triangleCount() > 0;
        if (!ok) { // (the private copy's folder is not something to show)
            for (size_t at; !staged.privateDir.empty() && (at = status_.find(staged.privateDir)) != std::string::npos;)
                status_.replace(at, staged.privateDir.size() + (status_.compare(at + staged.privateDir.size(), 1, "/") == 0 ? 1 : 0), "");
            status_ = "ArtCraft: " + file.name + ": " + status_;
        }
        ai::artcraft::discard(staged);
        if (!ok) return;
        artcraftCompact_ = true;
        artcraftImported_ = file.name;
        const MeshReport report = checkMesh(doc_.mesh);
        artcraftProblems_ = report.total() == 0 ? std::string() : report.summary();
        artcraftFix_ = report.total() > 0;
        frameView(sceneBounds());
        updateTitle();
    };
    if (replace) confirmDiscard(run); // (Save / Don't Save / Cancel when there is unsaved work)
    else run();
}

void App::artCraftCleanUp() {
    if (waitsForStrokes("clean up", [this] { artCraftCleanUp(); })) return;
    UndoBatchScope batch; // (every step below is one undo step together)
    std::string done, left;
    auto did = [&](const std::string& what) { done += (done.empty() ? "" : ", ") + what; };
    auto lacks = [&](const std::string& what) { left += (left.empty() ? "" : "; ") + what; };
    auto holes = [&] { return checkMesh(doc_.mesh).count[int(MeshIssue::Holes)]; };
    auto trianglesText = [&] {
        const size_t n = doc_.mesh.triangleCount();
        return n >= 1000000 ? std::to_string(n / 100000 / 10.0).substr(0, 4) + "M" : std::to_string((n + 500) / 1000) + "k";
    };
    const std::string before = trianglesText();
    if (artcraftFix_ && !artcraftProblems_.empty()) {
        runCommand("mesh_fix", {{"issue", std::string("all")}});
        if (lastCommandOk_) did("mesh problems fixed");
        else lacks(status_);
    }
    // A remesh of an open surface tears its borders: close the holes first, and leave an open one as it is.
    bool open = false;
    if (artcraftRemesh_ || artcraftQuad_) {
        if (holes() > 0) {
            runCommand("mesh_fix", {{"issue", std::string("holes")}});
            if (lastCommandOk_) did("holes closed");
        }
        open = holes() > 0;
        if (open) lacks("the surface is still open, so it was not remeshed: close its holes first");
    }
    if (!open && artcraftRemesh_) {
        runCommand("remesh", {{"resolution", 200.0}});
        if (lastCommandOk_) did("remeshed (" + before + " to " + trianglesText() + " triangles)");
        else lacks(status_);
    }
    if (!open && artcraftQuad_) {
        runCommand("qremesh", {{"target", 5000.0}});
        if (lastCommandOk_) did("quad remeshed");
        else lacks(status_);
    }
    if (artcraftCentre_) {
        runCommand("center_on_origin", {{"all", true}});
        if (lastCommandOk_) did("centred");
    }
    if (artcraftScale_) {
        const AABB b = sceneBounds();
        const glm::vec3 size = b.max - b.min;
        const float longest = std::max({size.x, size.y, size.z});
        if (longest > 1e-6f && std::isfinite(longest)) {
            char factor[32];
            std::snprintf(factor, sizeof factor, "%.9g", 2.0f / longest); // (a new sphere is 2 across)
            runCommand("transform", {{"scale", std::string(factor)}, {"pivot", std::string("origin")}, {"all", true}});
            if (lastCommandOk_) did("scaled");
        }
    }
    if (artcraftCentre_) {
        runCommand("drop_to_floor", {{"all", true}});
        if (lastCommandOk_) did("on the floor");
    }
    frameView(sceneBounds());
    status_ = done.empty() ? "ArtCraft clean up: nothing changed" : "ArtCraft model cleaned up: " + done;
    if (!left.empty()) status_ += ". Not done: " + left;
    const MeshReport report = checkMesh(doc_.mesh);
    artcraftProblems_ = report.total() == 0 ? std::string() : report.summary();
    artcraftFix_ = false;
}

void App::sendToArtCraft() {
    if (waitsForStrokes("send", [this] { sendToArtCraft(); })) return;
    if (!settleStrokes()) return;
    ensureArtCraftPrefs();
    if (uiPrefs_.artcraftSendFolder.empty()) {
        status_ = "Choose the folder to send ArtCraft models to";
        chooseArtCraftSendFolder();
        return;
    }
    if (!isFolder(uiPrefs_.artcraftSendFolder)) {
        status_ = "The ArtCraft send folder is gone: choose it again";
        uiPrefs_.artcraftSendFolder.clear();
        chooseArtCraftSendFolder();
        return;
    }
    // UVs first, so ArtCraft's tools can texture it: an Auto UV on a Part without any (a dense one is sent as it is).
    std::string uvNote;
    if (doc_.mesh.triangleCount() > 0 && !doc_.mesh.hasUvs()) {
        if (doc_.mesh.triangleCount() <= 300000) {
            ++macros_.runDepth; // (the unwrap runs now, not on a worker: the export reads it next)
            runCommand("uv_auto");
            --macros_.runDepth;
            uvNote = lastCommandOk_ ? " (UVs made)" : "";
        } else {
            uvNote = " (no UVs: too dense for an automatic unwrap, run Auto UV first)";
        }
    }
    std::string stem = doc_.assetName();
    for (char& c : stem)
        if (uint8_t(c) < 0x20 || std::strchr("/\\:*?\"<>|", c)) c = '_';
    if (stem.empty() || stem.size() > 80) stem = "sculptforge";
    namespace fs = std::filesystem;
    const fs::path dir = pathFromUtf8(uiPrefs_.artcraftSendFolder);
    fs::path file = dir / pathFromUtf8(stem + ".glb");
    std::error_code ec;
    for (int n = 2; fs::exists(fs::symlink_status(file, ec)) && n < 1000; ++n) // (never over an earlier send)
        file = dir / pathFromUtf8(stem + "-" + std::to_string(n) + ".glb");
    const std::string path = pathToUtf8(file);
    runCommand("export_glb", {{"path", path}});
    if (!lastCommandOk_) return;
    artcraftSent_ = path;
    status_ = "Sent " + fileNameUtf8(path) + " to the ArtCraft folder" + uvNote + ": drop it into ArtCraft's 3D import";
    if (!sf::dialogs::openUrl(folderUrl(uiPrefs_.artcraftSendFolder).c_str()))
        status_ += " (could not open the folder: " + uiPrefs_.artcraftSendFolder + ")";
}

void App::drawArtCraftMenu() {
    ensureArtCraftPrefs();
    if (!ImGui::BeginMenu(tr("ArtCraft"))) return;
    menuAction(*this, "file.open_artcraft");
    menuAction(*this, "file.send_artcraft");
    ImGui::Separator();
    menuAction(*this, "file.artcraft_folder");
    if (!uiPrefs_.artcraftFolder.empty()) ImGui::TextDisabled(tr("Folder: %s"), uiPrefs_.artcraftFolder.c_str());
    menuAction(*this, "file.artcraft_send_folder");
    if (!uiPrefs_.artcraftSendFolder.empty()) ImGui::TextDisabled(tr("Folder: %s"), uiPrefs_.artcraftSendFolder.c_str());
    if ((!uiPrefs_.artcraftFolder.empty() || !uiPrefs_.artcraftSendFolder.empty()) &&
        ImGui::MenuItem(tr("Forget the ArtCraft folders##artcraft"))) {
        uiPrefs_.artcraftFolder.clear();
        uiPrefs_.artcraftSendFolder.clear();
        if (!uiConfigDeterministic_) savePrefs(configDir_, uiPrefs_);
        refreshArtCraft();
    }
    ImGui::TextDisabled("%s", tr("Files only: nothing is run and no connection is made."));
    ImGui::EndMenu();
}

void App::drawArtCraftWindow() {
    if (!artcraftWindow_) return;
    const float s = uiScale_;
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    // (top left, beside the tray: the model in the middle of the view stays in sight)
    ImGui::SetNextWindowPos(ImVec2(vp->WorkPos.x + 130 * s, vp->WorkPos.y + 160 * s), ImGuiCond_Appearing);
    bool open = true;
    if (!ImGui::Begin(tr("Open from ArtCraft"), &open, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings |
                                                          ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::End();
        if (!open) artcraftWindow_ = false;
        return;
    }
    if (ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) && ImGui::IsKeyPressed(ImGuiKey_Escape, false)) open = false;
    const bool compact = artcraftCompact_ && !artcraftImported_.empty() && doc_.mesh.triangleCount() > 0; // (after an open: only Clean up)
    ImGui::PushTextWrapPos((compact ? 400 : 540) * s);
    if (compact) {
        // the list is back with File > ArtCraft > Open from ArtCraft
    } else if (uiPrefs_.artcraftFolder.empty()) {
        ImGui::TextWrapped("%s", tr("Choose the folder ArtCraft saves your models in. Nothing is read until you choose it."));
        if (const std::string hint = ai::artcraft::suggestedFolder(); !hint.empty())
            ImGui::TextDisabled(tr("ArtCraft usually saves them in %s"), hint.c_str());
        if (ImGui::Button(tr("Choose folder...##artcraft"))) chooseArtCraftFolder();
    } else {
        ImGui::TextDisabled(tr("Folder: %s"), uiPrefs_.artcraftFolder.c_str());
        if (ImGui::Button(tr("Refresh##artcraft"))) refreshArtCraft();
        ImGui::SameLine();
        if (ImGui::Button(tr("Change folder...##artcraft"))) chooseArtCraftFolder();
        if (!artcraftError_.empty()) ImGui::TextWrapped("%s", artcraftError_.c_str());
        const auto& files = artcraftListing_.files;
        if (files.empty() && artcraftError_.empty()) ImGui::TextWrapped("%s", tr("No .glb, .gltf or .obj models here yet."));
        if (!files.empty() && ImGui::BeginChild("##artcraft_files", ImVec2(540 * s, std::min<float>(float(files.size()), 8.0f) * 22 * s + 8 * s),
                                                ImGuiChildFlags_Borders)) {
            for (size_t i = 0; i < files.size(); ++i) {
                const ai::artcraft::ModelFile& f = files[i];
                const std::string row = f.name + "##artcraft_" + f.name; // (the id is the name: stable when the order changes)
                if (ImGui::Selectable(row.c_str(), artcraftPick_ == int(i), ImGuiSelectableFlags_AllowDoubleClick)) {
                    artcraftPick_ = int(i);
                    if (ImGui::IsMouseDoubleClicked(0)) importFromArtCraft(i, true);
                }
                ImGui::SameLine(330 * s);
                ImGui::TextDisabled("%s  %s  %s", ai::artcraft::kindName(f.kind), sizeText(f.bytes).c_str(), timeText(f.modified).c_str());
            }
        }
        if (!files.empty()) ImGui::EndChild();
        if (artcraftListing_.refused > 0) ImGui::TextDisabled(tr("Not shown: %zu links or oversized files"), artcraftListing_.refused);
        const bool picked = artcraftPick_ >= 0 && size_t(artcraftPick_) < files.size();
        ImGui::BeginDisabled(!picked);
        if (ImGui::Button(tr("Open##artcraft"), ImVec2(120 * s, 0))) importFromArtCraft(size_t(artcraftPick_), true);
        ImGui::SameLine();
        if (ImGui::Button(tr("Add as Part##artcraft"), ImVec2(140 * s, 0))) importFromArtCraft(size_t(artcraftPick_), false);
        ImGui::EndDisabled();
    }
    if (!artcraftImported_.empty() && doc_.mesh.triangleCount() > 0) {
        ImGui::Separator();
        ImGui::Text("%s", artcraftImported_.c_str());
        if (!artcraftProblems_.empty()) ImGui::TextWrapped(tr("Problems found: %s"), artcraftProblems_.c_str());
        ImGui::BeginDisabled(artcraftProblems_.empty());
        ImGui::Checkbox(tr("Fix mesh problems##artcraft"), &artcraftFix_);
        ImGui::EndDisabled();
        ImGui::Checkbox(tr("Remesh to an even surface##artcraft"), &artcraftRemesh_);
        ImGui::Checkbox(tr("Quad Remesh##artcraft"), &artcraftQuad_);
        ImGui::Checkbox(tr("Centre on the origin and drop to the floor##artcraft"), &artcraftCentre_);
        ImGui::Checkbox(tr("Scale to the size of a new sphere##artcraft"), &artcraftScale_);
        if (ImGui::Button(tr("Clean up##artcraft"), ImVec2(140 * s, 0))) artCraftCleanUp();
        ImGui::TextDisabled("%s", tr("Generated models: check the terms of the model or service you used; SculptForge adds none."));
    }
    ImGui::PopTextWrapPos();
    ImGui::End();
    if (!open) artcraftWindow_ = false;
}

} // namespace sf
