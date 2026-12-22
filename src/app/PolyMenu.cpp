// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The Polygon menu: a card at the pointer (its key, a right click, or a finger or the pen held still, in Polygon mode) with
// the element row, the selection helpers and the operations for the picked element. No ring, one level, every button an
// action of Tool > Polygon (the operations use the settings there).
#include "app/App.h"
#include "app/I18n.h"
#include "app/Ui.h"
#include "core/PolyMode.h"

#include <IconsLucide.h>
#include <imgui_internal.h>

#include <algorithm>
#include <initializer_list>

namespace sf {

namespace {
constexpr double kPolyHold = 0.5; // seconds, as a long press on a control (Ui.cpp)
}

void App::openPolyMenu(float x, float y) {
    if (polyMenu_.open) {
        polyMenu_.open = false;
        return;
    }
    if (!polyMode_) setPolyMode(true);
    if (!polyMode_) return; // (the status line says why)
    closeStrokePopup();
    closeRadialMenu();
    quickMenu_.open = false;
    polyMenu_.open = true;
    polyMenu_.at = ImVec2(x, y);
    polyMenu_.openedFrame = ImGui::GetFrameCount();
}

void App::drawPolyMenu() {
    const float s = uiScale_;
    if (polyMenu_.pressAt >= 0.0) { // a press on the view: still held, still in place, by a finger or the pen
        const bool held = polyMode_ && (drag_ == Drag::Orbit || (drag_ == Drag::Select && selectTarget_ == SelectTarget::Poly));
        const float dx = mouseX_ - polyMenu_.press.x, dy = mouseY_ - polyMenu_.press.y;
        const double age = ImGui::GetTime() - polyMenu_.pressAt;
        if (!held || dx * dx + dy * dy > 64.0f * s * s || (age > 0.1 && !ui::PointerIsFingerOrPen())) { // a mouse never holds
            polyMenu_.pressAt = -1.0;
        } else if (age >= kPolyHold) {
            polyMenu_.pressAt = -1.0;
            drag_ = Drag::None; // the press is the menu's: no click, box or turn on the release
            selectPath_.clear();
            polyOrbitPending_ = false;
            polyMenu_.open = false;
            openPolyMenu(polyMenu_.press.x, polyMenu_.press.y);
        } else {
            redrawIn(0.05); // (a still finger sends nothing)
        }
    }
    if (!polyMenu_.open) return;
    if (!polyMode_) {
        polyMenu_.open = false;
        return;
    }
    const bool touch = ui::TouchLayout() || ui::PointerIsFingerOrPen();
    const float row = (touch ? 44.0f : 28.0f) * s, width = 320.0f * s;
    const char* name = "Polygon menu##polymenu"; // (never drawn: the card has no title bar)
    ImGuiWindow* self = ImGui::FindWindowByName(name);
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    const ImVec2 size = self ? self->Size : ImVec2(width, 360.0f * s);
    const float margin = 6.0f * s;
    ImGui::SetNextWindowPos(ImVec2(std::clamp(polyMenu_.at.x + 12.0f * s, margin, std::max(margin, vp->Size.x - size.x - margin)),
                                   std::clamp(polyMenu_.at.y - row, margin, std::max(margin, vp->Size.y - size.y - margin))));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 6.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(8, 8));
    ImGui::PushStyleColor(ImGuiCol_WindowBg, theme::u32(theme::panelBg));
    bool close = false;
    if (ImGui::Begin(name, nullptr,
                     ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
                         ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoFocusOnAppearing)) {
        const float gap = ImGui::GetStyle().ItemSpacing.x;
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(tr("Polygon menu"));
        ImGui::SameLine(ImGui::GetStyle().WindowPadding.x + width - row);
        close = ui::GlyphButton("##polymenu.close", ICON_LC_X, ImVec2(row, row));
        ui::DelayedTooltip("Close (Esc)");
        // One row of buttons, equal widths, over the card's width.
        auto buttons = [&](std::initializer_list<const char*> ids) {
            const float w = (ImGui::GetContentRegionAvail().x - gap * float(ids.size() - 1)) / float(ids.size());
            bool clicked = false, first = true;
            for (const char* id : ids) {
                if (!first) ImGui::SameLine();
                first = false;
                clicked |= ui::ActionButton(*this, id, ImVec2(w, row));
            }
            return clicked;
        };
        buttons({"polygon.points", "polygon.edges", "polygon.faces"});
        ImGui::TextDisabled("%s", polySelectionText(doc_.polySelection, doc_.mesh).c_str());
        const PolyElement e = doc_.polySelection.element;
        // The rest scrolls when the window is too low for it; the title, the close button and the element row stay.
        const float room = vp->Size.y - 2.0f * margin - ImGui::GetCursorPosY() - ImGui::GetStyle().WindowPadding.y;
        ImGui::SetNextWindowSizeConstraints(ImVec2(width, 0), ImVec2(width, std::max(2.0f * row, room)));
        ImGui::BeginChild("##polymenu.body", ImVec2(width, 0), ImGuiChildFlags_AutoResizeY);
        ImGui::SeparatorText(tr("Select"));
        buttons({"polygon.select_all", "polygon.select_none", "polygon.invert"});
        buttons({"polygon.grow", "polygon.shrink"});
        if (e == PolyElement::Edges) buttons({"polygon.loop", "polygon.ring"});
        buttons({"polygon.group", "polygon.path"});
        ImGui::SeparatorText(tr("Operations"));
        bool ran = false; // an operation ran: out of the way of its result
        if (e == PolyElement::Faces) {
            ran |= buttons({"polygon.op.extrude", "polygon.op.inset"});
            ran |= buttons({"polygon.op.bevel", "polygon.op.span"});
            ran |= buttons({"polygon.op.merge", "polygon.op.collapse"});
            ran |= buttons({"polygon.op.flip", "polygon.op.delete"});
            ran |= buttons({"polygon.op.dissolve"});
        } else if (e == PolyElement::Edges) {
            ran |= buttons({"polygon.op.extrude", "polygon.op.bevel"});
            ran |= buttons({"polygon.op.edge_loop", "polygon.op.span"});
            ran |= buttons({"polygon.op.dissolve", "polygon.op.collapse"});
            ran |= buttons({"polygon.op.merge", "polygon.op.delete"});
        } else {
            ran |= buttons({"polygon.op.merge", "polygon.op.collapse"});
            ran |= buttons({"polygon.op.bevel", "polygon.op.delete"});
        }
        ImGui::TextDisabled("%s", tr("Settings: Tool > Polygon"));
        ImGui::EndChild();
        close |= ran;
        const bool clicked = ImGui::IsMouseClicked(ImGuiMouseButton_Left) || ImGui::IsMouseClicked(ImGuiMouseButton_Right);
        const bool hovered = ImGui::IsWindowHovered(ImGuiHoveredFlags_ChildWindows | ImGuiHoveredFlags_AllowWhenBlockedByActiveItem);
        if (clicked && !hovered && ImGui::GetFrameCount() > polyMenu_.openedFrame + 1) close = true;
        ImGui::BringWindowToDisplayFront(ImGui::GetCurrentWindow());
    }
    ImGui::End();
    ImGui::PopStyleColor();
    ImGui::PopStyleVar(2);
    if (close) polyMenu_.open = false;
}

} // namespace sf
