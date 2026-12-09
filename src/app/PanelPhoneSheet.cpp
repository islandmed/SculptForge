// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The phone sheet (PhoneSheet.h): the first-run cards on a window too small for their painted layout.

#include "app/App.h"
#include "app/PhoneSheet.h"
#include "app/Theme.h"
#include "app/Ui.h"

#include <imgui.h>
#include <imgui_internal.h>

#include <algorithm>
#include <cmath>

namespace sf {

// A touch layout in a window a card's painted 920 px layout can't fit: a phone either way up (a landscape phone is wide but only
// about 390 px tall). An iPad (1024 x 768 and up) keeps the painted cards.
bool App::phoneCards() const {
    if (!touchLayout()) return false;
    const ImVec2 view = ImGui::GetIO().DisplaySize;
    return view.x < 700.0f || view.y < 560.0f;
}

int App::drawPhoneSheet(const PhoneSheet& sheet) {
    const float s = uiScale_;
    const ImGuiIO& io = ImGui::GetIO();
    const ImVec2 view = io.DisplaySize;
    if (!ImGui::IsPopupOpen(sheet.popup)) ImGui::OpenPopup(sheet.popup);
    redrawIn(0.0);

    ImGui::SetNextWindowPos(ImVec2(0, 0));
    ImGui::SetNextWindowSize(view);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    ImGui::PushStyleColor(ImGuiCol_ModalWindowDimBg, ImVec4(0, 0, 0, 0)); // (dimmed below)
    const ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
                                   ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoNav;
    const bool began = ImGui::BeginPopupModal(sheet.popup, nullptr, flags);
    ImGui::PopStyleColor();
    ImGui::PopStyleVar(2);
    if (!began) return kPhoneSheetNone;

    const ImVec4 accent = theme::rolePopups ? theme::edge(theme::Role::New) : theme::accent;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    // The sheet fills the safe area less a margin.
    const CanvasRect safe = safeRect();
    const float m = 8.0f * s, pad = 14.0f * s, gap = 8.0f * s;
    // A tablet held upright: the sheet is a panel in the middle (at most 640 x 760 logical), not the whole screen. A phone is
    // narrower than that, so it keeps the whole safe area.
    const float sheetW = std::min(safe.w - 2.0f * m, 640.0f * s), sheetH = std::min(safe.h - 2.0f * m, 760.0f * s);
    const ImVec2 r0(safe.x + (safe.w - sheetW) * 0.5f, safe.y + (safe.h - sheetH) * 0.5f);
    const ImVec2 r1(r0.x + sheetW, r0.y + sheetH);
    // (fingers: the text reads at arm's length; a phone is at its own, larger scale already and has no room to spare: tablets only)
    const float boost = std::min(safe.w, safe.h) >= 600.0f ? firstLoadTextBoost(touchLayout(), s) : 1.0f;
    if (boost != 1.0f) ImGui::SetWindowFontScale(boost);
    const float rounding = 14.0f * s, innerW = r1.x - r0.x - 2.0f * pad;
    dl->AddRectFilled(ImVec2(0, 0), view, IM_COL32(6, 6, 8, 204));
    dl->AddRectFilled(r0, r1, theme::u32(theme::shellBg), rounding);
    dl->AddRect(r0, r1, theme::u32(theme::text, 0.12f), rounding);
    dl->AddRectFilledMultiColor(ImVec2(r0.x + rounding, r0.y), ImVec2(r1.x - rounding, r0.y + 2.0f * s), theme::u32(accent, 0.0f),
                                theme::u32(accent, 0.9f), theme::u32(accent, 0.9f), theme::u32(accent, 0.0f));

    int result = kPhoneSheetNone;
    // The X, top right: a circle of 30 x the scale (45 px at 150 %), its glyph 24 px across.
    const float xd = ui::TouchHit(30.0f * s);
    const ImVec2 xc(r1.x - pad - xd * 0.5f + 4.0f * s, r0.y + pad + xd * 0.5f - 4.0f * s);
    ui::DismissHit("Close##phone_sheet.x", ImVec2(xc.x, xc.y), ImVec2(xd, xd));
    {
        const bool hot = ImGui::IsItemHovered();
        if (ImGui::IsItemClicked()) result = kPhoneSheetClose;
        dl->AddCircleFilled(xc, xd * 0.5f, theme::u32(hot ? theme::header : theme::shellBg, 0.9f));
        dl->AddCircle(xc, xd * 0.5f, theme::u32(theme::text, hot ? 0.40f : 0.18f));
        ui::DrawCloseGlyph(dl, xc, ui::CloseGlyphHalf(5.5f * s, s), theme::u32(theme::textBright, hot ? 1.0f : 0.8f), 1.6f * s);
    }

    // The header: the eyebrow and the title, wrapped short of the X.
    const float headW = innerW - xd - gap;
    float y = r0.y + pad;
    ImFont* bold = boldFont() ? boldFont() : ImGui::GetFont();
    if (!sheet.eyebrow.empty()) {
        ImGui::SetCursorScreenPos(ImVec2(r0.x + pad, y));
        ImGui::PushFont(bold);
        ImGui::PushStyleColor(ImGuiCol_Text, accent);
        ImGui::PushTextWrapPos(r0.x + pad + headW);
        ImGui::TextUnformatted(sheet.eyebrow.c_str());
        ImGui::PopTextWrapPos();
        ImGui::PopStyleColor();
        ImGui::PopFont();
        y = ImGui::GetItemRectMax().y + 2.0f * s;
    }
    ImGui::SetCursorScreenPos(ImVec2(r0.x + pad, y));
    ImGui::PushFont(bold);
    ImGui::PushTextWrapPos(r0.x + pad + headW);
    ImGui::TextUnformatted(sheet.title.c_str());
    ImGui::PopTextWrapPos();
    ImGui::PopFont();
    const float headBottom = std::max(ImGui::GetItemRectMax().y, xc.y + xd * 0.5f) + gap;

    // The footer: the buttons, in a row when they fit, else one under another; each as tall as a finger needs.
    const ImGuiStyle& st = ImGui::GetStyle();
    const float btnH = std::max(ui::kMinTouchTarget, 30.0f * s);
    float rowW = gap * float(std::max<int>(int(sheet.buttons.size()) - 1, 0));
    for (const PhoneSheet::Button& b : sheet.buttons)
        rowW += std::max(ui::kMinTouchTarget, ImGui::CalcTextSize(b.label.c_str(), nullptr, true).x + 4.0f * st.FramePadding.x);
    const bool oneRow = rowW <= innerW;
    const int rows = oneRow ? 1 : int(sheet.buttons.size());
    const float footH = sheet.buttons.empty() ? 0.0f : float(rows) * btnH + float(rows - 1) * gap;
    const float footTop = r1.y - pad - footH;

    // The body scrolls with a finger drag (a press that began on a button turns into a scroll, not a click).
    const float bodyTop = headBottom, bodyH = std::max(footTop - gap - bodyTop, 40.0f * s);
    ImGui::SetCursorScreenPos(ImVec2(r0.x + pad, bodyTop));
    ImGui::BeginChild("##phone_sheet.body", ImVec2(innerW, bodyH), ImGuiChildFlags_None, ImGuiWindowFlags_NoNav);
    if (boost != 1.0f) ImGui::SetWindowFontScale(boost);
    if (sheet.body) sheet.body();
    {
        ImGuiWindow* body = ImGui::GetCurrentWindow();
        if (body->ScrollMax.y > 0.0f && ImGui::IsWindowHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem) &&
            io.MouseSource == ImGuiMouseSource_TouchScreen && io.MouseDown[0] && ImGui::IsMouseDragging(0, 10.0f * s)) {
            ImGui::ClearActiveID();
            ImGui::SetScrollY(body, std::clamp(body->Scroll.y - io.MouseDelta.y, 0.0f, body->ScrollMax.y));
        }
        if (body->ScrollMax.y > 0.0f && ImGui::IsWindowHovered() && io.MouseWheel != 0.0f)
            ImGui::SetScrollY(body, std::clamp(body->Scroll.y - io.MouseWheel * 60.0f, 0.0f, body->ScrollMax.y));
    }
    ImGui::EndChild();

    float bx = r0.x + pad, by = footTop;
    const float fillW = oneRow ? 0.0f : innerW;
    for (size_t i = 0; i < sheet.buttons.size(); ++i) {
        const PhoneSheet::Button& b = sheet.buttons[i];
        const float w = oneRow ? std::max(ui::kMinTouchTarget, ImGui::CalcTextSize(b.label.c_str(), nullptr, true).x + 4.0f * st.FramePadding.x)
                               : fillW;
        ImGui::SetCursorScreenPos(ImVec2(bx, by));
        if (b.primary) {
            ImGui::PushStyleColor(ImGuiCol_Button, theme::accent);
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, theme::accentHover);
            ImGui::PushStyleColor(ImGuiCol_Text, theme::textOnAccent);
        }
        const bool clicked = ImGui::Button(b.label.c_str(), ImVec2(w, btnH));
        if (b.primary) ImGui::PopStyleColor(3);
        ui::NoteDismiss(b.label.c_str()); // (every control of the card is filed: the tests check them against the window)
        if (clicked) result = int(i);
        if (oneRow) bx += w + gap;
        else by += btnH + gap;
    }

    if (ImGui::IsKeyPressed(ImGuiKey_Escape, false)) result = kPhoneSheetClose;
    ImGui::EndPopup();
    return result;
}

} // namespace sf
