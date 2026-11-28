// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// What the UI keeps about the items drawn this frame, for every user: where the hovered and keyboard-focused ones are (the hover
// and focus rings, Ui.cpp DrawHover), whether they carry a label, and the last two items drawn (My Panel's neighbour test).
// Dear ImGui hands items only to its test-engine hook, which is off outside recordings and tests; so cmake/Dependencies.cmake
// patches two small always-on callbacks into ImGui (ItemAdd, and the label of ITEM_INFO) that call NoteItem and NoteItemLabel.
// Nothing here may change ImGui's state: tools/ci/check_test_hook.py and tests/test_hooks_off.cpp keep it so.
#pragma once

#include <imgui.h>
#include <imgui_internal.h>

#include <vector>

namespace sf::ui {

struct SeenItem {
    ImGuiID id = 0;
    ImRect bb, clip;
    ImGuiWindow* window = nullptr;
    bool labelled = false;
};
struct NotedItem {
    ImGuiWindow* window = nullptr;
    ImRect rect;
};
struct ItemNotes {
    std::vector<SeenItem> seen;  // this frame: the items that are or were hovered or focused
    std::vector<ImGuiID> rings;  // the ids with a ring showing or fading (DrawHover)
    std::vector<ImGuiID> noRing; // ids that draw their own hover (DrawHover)
    int seenFrame = -1;
    NotedItem last, prev; // the last two items with an id
};
ItemNotes& itemNotes();

// The ImGui callbacks (always on, installed once by InstallItemNotes): an item was added; the label an item was given.
void NoteItem(ImGuiContext* ctx, ImGuiID id, const ImVec2& min, const ImVec2& max);
void NoteItemLabel(ImGuiID id, const char* label);
void InstallItemNotes();
void UninstallItemNotes(); // (a test that installed them)

// UI-test audit (Ui.cpp PinAuditBegin): called from the notes while it is on; null otherwise.
void SetAuditNotes(void (*add)(ImGuiContext*, ImGuiID, const ImVec2&, const ImVec2&), void (*label)(ImGuiID, const char*));
// Forgets everything noted (a new UI, a test).
void ResetItemNotes();

} // namespace sf::ui
