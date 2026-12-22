// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// A row of labelled choice buttons (the turntable's and Record video's windows).
#pragma once

#include "app/Theme.h"

#include <imgui.h>

#include <initializer_list>

namespace sf {

// A row of labelled buttons, the chosen one in the accent colour (a radio dot is too faint on the dark look: ui-ux.md "visible at a
// glance"). `disabled` greys one that can't be chosen now. True when the choice changed.
inline float g_rowIndent = 0.0f; // where a row that breaks starts its next line (the label column)
inline float g_rowRight = 1e9f; // the screen x a row of choices may reach (the window's width, capped to the screen: a phone is narrow)
inline bool choiceRow(const char* id, std::initializer_list<const char*> labels, int& value, int disabled = -1) {
    bool changed = false;
    int i = 0;
    ImGui::PushID(id);
    for (const char* label : labels) {
        if (i) {
            const float w = ImGui::CalcTextSize(label).x + 2.0f * ImGui::GetStyle().FramePadding.x;
            if (ImGui::GetItemRectMax().x + ImGui::GetStyle().ItemSpacing.x + w <= g_rowRight) ImGui::SameLine();
            else ImGui::SetCursorPosX(g_rowIndent); // (else the next line, under the first button)
        }
        const bool on = value == i;
        ImGui::BeginDisabled(i == disabled);
        if (on) {
            ImGui::PushStyleColor(ImGuiCol_Button, theme::accent);
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, theme::accentHover);
            ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.08f, 0.08f, 0.08f, 1.0f));
        }
        if (ImGui::Button(label) && !on) {
            value = i;
            changed = true;
        }
        if (on) ImGui::PopStyleColor(3);
        ImGui::EndDisabled();
        ++i;
    }
    ImGui::PopID();
    return changed;
}

} // namespace sf
