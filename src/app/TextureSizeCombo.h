// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The texture / bake size choice (1K to 16K). 16K is opt-in: it is listed always, greyed out with the reason in its
// tooltip (core/Texture.h textureSizeProblem) where the card or the memory can't carry it.
#pragma once

#include "app/I18n.h"
#include "core/Texture.h"

#include <imgui.h>

#include <functional>
#include <string>

namespace sf::ui {

inline constexpr int kTextureSizes[] = {1024, 2048, 4096, 8192, 16384};
inline constexpr const char* kTextureSizeLabels[] = {"1K", "2K", "4K", "8K", "16K"};
inline constexpr int kTextureSizeCount = 5;

// A combo over the sizes; `problem(size)` says why a size is unavailable ("" = fine), `note(size)` what a size is for
// and costs (shown in its tooltip, whether or not it is available). Returns true when changed.
inline bool TextureSizeCombo(const char* id, int* choice, const std::function<std::string(int)>& problem, int count = kTextureSizeCount,
                             const std::function<std::string(int)>& note = {}) {
    *choice = *choice < 0 ? 0 : *choice >= count ? count - 1 : *choice;
    bool changed = false;
    if (ImGui::BeginCombo(id, kTextureSizeLabels[*choice])) {
        for (int i = 0; i < count; ++i) {
            const std::string why = problem ? problem(kTextureSizes[i]) : std::string();
            if (!why.empty()) ImGui::BeginDisabled();
            if (ImGui::Selectable(kTextureSizeLabels[i], *choice == i) && why.empty()) *choice = i, changed = true;
            if (!why.empty()) ImGui::EndDisabled();
            const std::string extra = note ? note(kTextureSizes[i]) : std::string();
            if ((!why.empty() || !extra.empty()) && ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
                ImGui::SetTooltip("%s", (extra.empty() ? why : why.empty() ? extra : extra + "\n" + why).c_str());
        }
        ImGui::EndCombo();
    }
    return changed;
}

} // namespace sf::ui
