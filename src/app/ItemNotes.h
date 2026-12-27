// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// What the UI keeps about the items drawn this frame, for every user: where the hovered and keyboard-focused ones are (the hover
// and focus rings, Ui.cpp DrawHover), whether they carry a label, and the last two items drawn (My Panel's neighbour test).
// Dear ImGui hands items only to its test-engine hook, which is off outside recordings and tests; so cmake/Dependencies.cmake
// patches two small always-on callbacks into ImGui (ItemAdd, and the label of ITEM_INFO) that call NoteItem and NoteItemLabel.
// Nothing here may change ImGui's state: tools/ci/check_test_hook.py and tests/test_hooks_off.cpp keep it so.
#pragma once

#include <set>
#include <imgui.h>
#include <imgui_internal.h>

#include <string>
#include <unordered_map>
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
// Two items of one frame with the same ID (a UI test's check, on while ItemNotes::checkIds is set).
struct IdConflict {
    ImGuiID id = 0;
    std::string window;
    std::string after; // the label of the item drawn just before the second one
    ImVec2 at;         // where the second one is
};
struct ItemNotes {
    bool checkIds = false;                      // UI tests: note items that share an ID (ImGui's own check needs the mouse over one)
    ImGuiContext* idCtx = nullptr;              // (the frame the ids below belong to)
    int idFrame = -1;
    std::unordered_map<ImGuiID, int> idCount;   // this frame: how many items had each id
    std::set<std::string>* reach = nullptr; // UI tests (reach_start): every label drawn since
    bool keepLabels = false;                    // idLabel is filled (checkIds, or the phone menu naming a sub-list)
    std::string lastLabel;                      // the label given last
    std::unordered_map<ImGuiID, std::string> idLabel; // the label each id was given last
    std::vector<IdConflict> conflicts;          // noted, until TakeIdConflicts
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
// ImGui's debug popups ("Programmer error: 2 visible items with conflicting ID!", the error-recovery tooltip) are for people who
// write the UI: strict = a developer's build or a UI test. A release build never shows them to a user (tpqz.draw, 0.14.5).
void ConfigureDebugPopups(ImGuiIO& io, bool strict);
bool StrictDebugPopups(); // what App chose for this run (detached panels' contexts follow it)
void SetStrictDebugPopups(bool strict);
// The id conflicts noted since the last call, each named by its label ("Front faces only"); empty unless checkIds is on.
std::vector<std::string> TakeIdConflicts();
// Forgets everything noted (a new UI, a test).
void ResetItemNotes();

} // namespace sf::ui
