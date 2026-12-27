// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "app/ItemNotes.h"

#include <algorithm>
#include <cstdio>

// Defined in the patched imgui.cpp (cmake/Dependencies.cmake, which has the same declarations); InstallItemNotes sets them. Null while
// nothing is installed (a test with no UI): ImGui then does nothing extra.
extern void (*g_SfItemAdd)(ImGuiContext*, ImGuiID, const ImRect&);
extern void (*g_SfItemLabel)(ImGuiID, const char*);

namespace sf::ui {
namespace {
void (*g_auditAdd)(ImGuiContext*, ImGuiID, const ImVec2&, const ImVec2&) = nullptr;
void (*g_auditLabel)(ImGuiID, const char*) = nullptr;

// A multi-line text box is its item and a child window with the item's own ID, which EndChild adds as an item too: one widget, not two.
bool isChildItem(ImGuiContext* ctx, ImGuiID id) {
    for (ImGuiWindow* w : ctx->Windows)
        if ((w->Flags & ImGuiWindowFlags_ChildWindow) && w->ChildId == id) return true;
    return false;
}

void itemAdded(ImGuiContext* ctx, ImGuiID id, const ImRect& bb) { NoteItem(ctx, id, bb.Min, bb.Max); }
} // namespace

ItemNotes& itemNotes() {
    static ItemNotes notes;
    return notes;
}

void InstallItemNotes() {
    g_SfItemAdd = itemAdded;
    g_SfItemLabel = NoteItemLabel;
}

void UninstallItemNotes() {
    g_SfItemAdd = nullptr;
    g_SfItemLabel = nullptr;
}

void SetAuditNotes(void (*add)(ImGuiContext*, ImGuiID, const ImVec2&, const ImVec2&), void (*label)(ImGuiID, const char*)) {
    g_auditAdd = add;
    g_auditLabel = label;
}

namespace {
bool g_strictDebugPopups = true;
}

void ConfigureDebugPopups(ImGuiIO& io, bool strict) {
    io.ConfigDebugHighlightIdConflicts = strict;
    io.ConfigErrorRecoveryEnableTooltip = strict; // (the recovery itself stays on: a mismatched End() still doesn't crash)
    io.ConfigErrorRecoveryEnableAssert = strict;
}

bool StrictDebugPopups() { return g_strictDebugPopups; }
void SetStrictDebugPopups(bool strict) { g_strictDebugPopups = strict; }

std::vector<std::string> TakeIdConflicts() {
    ItemNotes& n = itemNotes();
    std::vector<std::string> out;
    for (const IdConflict& c : n.conflicts) {
        const auto it = n.idLabel.find(c.id);
        std::string name = it == n.idLabel.end() ? "(no label)" : it->second;
        char at[48];
        std::snprintf(at, sizeof at, " at %.0f,%.0f", c.at.x, c.at.y);
        out.push_back(name + " [" + c.window + at + ", after \"" + c.after + "\"]");
    }
    n.conflicts.clear();
    return out;
}

void ResetItemNotes() {
    const bool check = itemNotes().checkIds; // (a setting of the run, not something noted)
    itemNotes() = ItemNotes{};
    itemNotes().checkIds = check;
}

void NoteItem(ImGuiContext* ctx, ImGuiID id, const ImVec2& min, const ImVec2& max) {
    if (!id || !ctx || !ctx->CurrentWindow) return;
    ItemNotes& n = itemNotes();
    n.prev = n.last; // (pinLastItem asks what stood before the item it marks)
    n.last = {ctx->CurrentWindow, ImRect(min, max)};
    if (n.checkIds) {
        if (n.idCtx != ctx || n.idFrame != ctx->FrameCount) {
            n.idCtx = ctx;
            n.idFrame = ctx->FrameCount;
            n.idCount.clear();
        }
        if (++n.idCount[id] == 2 && (ctx->LastItemData.ItemFlags & ImGuiItemFlags_AllowDuplicateId) == 0 && !isChildItem(ctx, id))
            n.conflicts.push_back({id, ctx->CurrentWindow->Name, n.lastLabel, min});
    }
    if (g_auditAdd) g_auditAdd(ctx, id, min, max);
    if (n.seenFrame != ctx->FrameCount) {
        n.seenFrame = ctx->FrameCount;
        n.seen.clear();
        n.noRing.clear();
    }
    // Cropped out of its window (a neighbour of a pinned control, PanelMyPanel.cpp drawPinnedControl): no ring, or the ring's
    // margin would show as a sliver at the crop's edge.
    if (!ctx->CurrentWindow->ClipRect.Overlaps(ImRect(min, max))) return;
    bool want = id == ctx->HoveredIdPreviousFrame || id == ctx->HoveredId || id == ctx->NavId || id == ctx->ActiveId;
    for (size_t i = 0; !want && i < n.rings.size(); ++i) want = n.rings[i] == id;
    if (!want) return;
    n.seen.push_back({id, ImRect(min, max), ctx->CurrentWindow->ClipRect, ctx->CurrentWindow, false});
}

void NoteItemLabel(ImGuiID id, const char* label) {
    if (g_auditLabel) g_auditLabel(id, label);
    ItemNotes& n = itemNotes();
    if (n.reach && label && *label) n.reach->insert(label);
    if ((n.checkIds || n.keepLabels) && label) n.idLabel[id] = n.lastLabel = label;
    for (auto it = n.seen.rbegin(); it != n.seen.rend(); ++it)
        if (it->id == id) {
            it->labelled = true;
            return;
        }
}

} // namespace sf::ui
