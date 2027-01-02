// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Tool > Reshape > Displacement Map (core/DisplaceMap.h): the window picks a height map (PNG, EXR, TIFF; up to 16K or 32K a
// side), its strength in scene units and its midlevel, and Apply runs displace_map on the active Part through its UVs (one
// undo step). A mesh with too few triangles for the map is warned about, with a Subdivide button.
#include "app/App.h"
#include "app/Demo.h"
#include "app/I18n.h"
#include "app/NativeDialog.h"
#include "app/Palettes.h"
#include "app/Ui.h"
#include "core/BigImage.h"
#include "core/DisplaceMap.h"

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <string>

namespace sf {

namespace {

const SDL_DialogFileFilter kMapFilters[] = {{"Height maps", "png;exr;tif;tiff;jpg;jpeg;bmp;tga"}, {"All files", "*"}};

} // namespace

void SDLCALL App::onDisplaceChosen(void* userdata, const char* const* files, int) {
    wakeMainLoop(); // a file dialog answered (maybe on another thread): redraw now
    if (!files || !files[0]) return;
    auto* app = static_cast<App*>(userdata);
    std::lock_guard lock(app->alphaMutex_);
    app->pendingDisplacePath_ = files[0];
}

void App::drawDisplaceSection() {
    Demo::pushScope("Displacement Map");
    tray::GroupLabel(*this, "Displacement Map");
    if (ImGui::Button(tr("Apply Displacement Map...##displace_open"), ImVec2(-1, 0))) {
        displace_.open = !displace_.open;
        if (displace_.strength == 0.0f) displace_.strength = 0.02f * glm::length(doc_.mesh.bounds().extent());
    }
    ui::HelpText("Apply Displacement Map", nullptr,
                 "Opens the Displacement Map window: moves the Part along its normals by a height map (PNG, EXR or TIFF, up to "
                 "16K or 32K a side) read through the Part's UVs. A UDIM set takes one map per tile.",
                 "Tool > Reshape > Displacement Map");
    Demo::popScope();
}

void App::drawDisplaceWindow() {
    DisplaceUi& dp = displace_;
    {
        std::string chosen;
        {
            std::lock_guard lock(alphaMutex_);
            chosen.swap(pendingDisplacePath_);
        }
        if (!chosen.empty()) dp.path = chosen, dp.open = true, dp.note.clear(), dp.coarse = false;
    }
    if (!dp.open) return;
    const float s = uiScale_;
    ImGui::SetNextWindowSize(ImVec2(360.0f * s, 0.0f), ImGuiCond_Appearing);
    const CanvasRect cr = wholeCanvasRect();
    ImGui::SetNextWindowPos(ImVec2(cr.x + cr.w - 380.0f * s, cr.y + 60.0f * s), ImGuiCond_Appearing);
    if (!ImGui::Begin(tr("Displacement Map##displace_window"), &dp.open, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::End();
        return;
    }
    Demo::pushScope("Displacement Map");
    const float full = 340.0f * s;
    ImGui::SetNextItemWidth(full - 90.0f * s);
    char buf[1024];
    std::snprintf(buf, sizeof buf, "%s", dp.path.c_str());
    if (ImGui::InputTextWithHint("##displace_path", tr("Map file"), buf, sizeof buf)) dp.path = buf;
    ImGui::SameLine();
    if (ImGui::Button(tr("Choose...##displace_choose"), ImVec2(-1, 0)))
        sf::dialogs::openFile(App::onDisplaceChosen, this, window_, kMapFilters, 2, nullptr, false);
    if (dp.mapInfoPath != dp.path) { // (the header only: no pixels are read here)
        dp.mapInfoPath = dp.path;
        dp.mapInfo.clear();
        int w = 0, h = 0, c = 0;
        std::string err;
        if (!dp.path.empty() && probeBigImage(dp.path, w, h, c, err)) {
            const auto name = std::filesystem::path(std::u8string(dp.path.begin(), dp.path.end())).filename().u8string();
            dp.mapInfo = std::string(name.begin(), name.end()) + "  " + std::to_string(w) + " x " + std::to_string(h); // (the field cuts a long path)
        }
    }
    if (!dp.mapInfo.empty()) ImGui::TextDisabled("%s", dp.mapInfo.c_str());
    ImGui::SetNextItemWidth(full);
    ui::SliderInside("##displace_strength", &dp.strength, -0.5f * glm::length(doc_.mesh.bounds().extent()),
                     0.5f * glm::length(doc_.mesh.bounds().extent()), tr("Strength %.3f"));
    ui::HelpText("Strength", nullptr, "How far white moves the surface, in scene units (negative: inside out).", "Tool > Reshape > Displacement Map");
    ImGui::SetNextItemWidth(full);
    ui::SliderInside("##displace_mid", &dp.midlevel, 0.0f, 1.0f, tr("Midlevel %.2f"));
    ui::HelpText("Midlevel", nullptr, "The map value that does not move the surface: 0.5, or 0 for a 0 to 1 map that only rises.",
                 "Tool > Reshape > Displacement Map");
    const bool ready = !dp.path.empty() && !doc_.mesh.uvs.empty();
    if (doc_.mesh.uvs.empty()) ImGui::TextDisabled("%s", tr("The Part needs UVs: UV Editor > Unwrap first."));
    ImGui::BeginDisabled(!ready);
    if (ImGui::Button(tr("Apply##displace_apply"), ImVec2(dp.coarse ? full * 0.5f - 4.0f * s : -1.0f, 0))) {
        const Args asSet{{"path", dp.path}, {"strength", double(dp.strength)}, {"midlevel", double(dp.midlevel)}};
        afterStrokes("displace", [this, &dp, asSet] {
            runCommand("displace_map", asSet);
            dp.note = status_;
            dp.coarse = lastCommandOk_ && dp.note.find("Subdivide") != std::string::npos;
        });
    }
    ImGui::EndDisabled();
    if (dp.coarse) {
        ImGui::SameLine();
        if (ImGui::Button(tr("Subdivide first##displace_subdivide"), ImVec2(-1, 0))) {
            afterStrokes("subdivide", [this, &dp] {
                runCommand("undo"); // the displacement just applied: subdivide the flat Part, then Apply again
                runCommand("subdivide", {{"levels", 1.0}});
                dp.note = status_;
                dp.coarse = false;
            });
        }
    }
    if (!dp.note.empty()) {
        ImGui::PushTextWrapPos(full);
        ImGui::TextDisabled("%s", dp.note.c_str());
        ImGui::PopTextWrapPos();
    }
    Demo::popScope();
    ImGui::End();
}

} // namespace sf
