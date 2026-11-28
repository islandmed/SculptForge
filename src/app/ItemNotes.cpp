// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "app/ItemNotes.h"

#include <algorithm>

// Defined in the patched imgui.cpp (cmake/Dependencies.cmake, which has the same declarations); InstallItemNotes sets them. Null while
// nothing is installed (a test with no UI): ImGui then does nothing extra.
extern void (*g_SfItemAdd)(ImGuiContext*, ImGuiID, const ImRect&);
extern void (*g_SfItemLabel)(ImGuiID, const char*);

namespace sf::ui {
namespace {
void (*g_auditAdd)(ImGuiContext*, ImGuiID, const ImVec2&, const ImVec2&) = nullptr;
void (*g_auditLabel)(ImGuiID, const char*) = nullptr;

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

void ResetItemNotes() { itemNotes() = ItemNotes{}; }

void NoteItem(ImGuiContext* ctx, ImGuiID id, const ImVec2& min, const ImVec2& max) {
    if (!id || !ctx || !ctx->CurrentWindow) return;
    ItemNotes& n = itemNotes();
    n.prev = n.last; // (pinLastItem asks what stood before the item it marks)
    n.last = {ctx->CurrentWindow, ImRect(min, max)};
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
    for (auto it = n.seen.rbegin(); it != n.seen.rend(); ++it)
        if (it->id == id) {
            it->labelled = true;
            return;
        }
}

} // namespace sf::ui
