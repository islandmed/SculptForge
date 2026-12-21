// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The 2027 preview on a phone (a touch window whose short side is under 600 logical px, either way up). The model owns the screen:
// the shell draws no shelf at all (ShellMetrics::noShelves; the saved layout is not touched) and everything a thumb needs is here:
//
//  * the Stroke pill along the bottom: the brush (a tap: the brush picker), Add / Sub, X, Size, Intensity, Falloff with its curve
//    and More;
//  * the Tools pill above it on the thumb's side: a tap opens the Tools sheet (the families, Mask, the family's brushes, Library);
//  * Undo, Redo, Frame and View above the pill on the other side;
//  * the More sheet: the transform tools, stroke / alpha / material, symmetry, dynamic topology, the Tool panel and History.
//
// The sheets are ImGui popups, so a tap outside, Esc and Android's Back close them as they close every other popup, and each has
// its labeled Close. Camera gestures are unchanged: the canvas is the whole view between the bars.
#include "app/App.h"
#include "app/I18n.h"
#include "app/Shell.h"
#include "app/StartPick.h"
#include "app/Theme.h"
#include "app/ToolFamilies.h"
#include "app/Ui.h"
#include "app/Ui2027Parts.h"
#include "app/UiLayout.h"
#include "app/ValueReset.h"

#include <IconsLucide.h>
#include <imgui_internal.h>

#include <algorithm>
#include <cmath>
#include <string>

namespace sf {

namespace {

using ui2027::Family;

constexpr ImGuiWindowFlags kPhonePanel = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize |
                                         ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing |
                                         ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoScrollbar |
                                         ImGuiWindowFlags_NoScrollWithMouse;

// A flat button of the pill and the sheets: filled, one label, `on` = the raised state with the Ember mark.
bool phoneButton(const char* id, const char* label, ImVec2 size, bool on, float s) {
    ImGui::InvisibleButton(id, size);
    const bool hv = ImGui::IsItemHovered(), act = ImGui::IsItemActive();
    const ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(a, b, theme::u32(act ? theme::buttonPressed : on ? theme::toggleOn : hv ? theme::buttonHover : theme::button, 0.95f), 8.0f * s);
    if (on) ui::DrawOnMark(dl, a, b);
    const ImVec2 ts = ImGui::CalcTextSize(label);
    ImGui::PushClipRect(a, b, true);
    dl->AddText(ImVec2(std::max(a.x + 4.0f * s, (a.x + b.x - ts.x) * 0.5f), (a.y + b.y - ts.y) * 0.5f), theme::u32(on ? theme::textBright : theme::text), label);
    ImGui::PopClipRect();
    return ImGui::IsItemDeactivated() && hv;
}

// A sheet's first row: its name, and Close on the far side (a tap, or a drag down).
void sheetHeader(const char* title, const char* closeId, float inner, ImFont* bold, float s) {
    const ImVec2 at = ImGui::GetCursorScreenPos();
    const float h = 44.0f * s;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImFont* font = bold ? bold : ImGui::GetFont();
    dl->AddText(font, font->FontSize, ImVec2(at.x + 4.0f * s, at.y + (h - font->FontSize) * 0.5f), theme::u32(theme::text), title);
    const float w = std::max(96.0f * s, ImGui::CalcTextSize(tr("Close")).x + 44.0f * s);
    ImGui::SetCursorScreenPos(ImVec2(at.x + inner - w, at.y));
    if (ui2027::handle(closeId, ImVec2(w, h), tr("Close"), 3, ImVec2(0, 1), s, true)) ImGui::CloseCurrentPopup();
    ImGui::SetCursorScreenPos(ImVec2(at.x, at.y));
    ImGui::Dummy(ImVec2(inner, h));
}

} // namespace

bool App::phone2027() const { return kPhoneLayout2027 && calm2027() && touchLayout() && phoneSizedWindow() && !layout_.customize; }

void App::drawPhone2027(const CanvasRect& canvas) {
    const float s = uiScale_;
    const float margin = 8.0f * s, pad = 8.0f * s, gap = 8.0f * s, rowH = 44.0f * s;
    const ImGuiIO& io = ImGui::GetIO();
    // The room: the view, clear of the camera cut-out and the system's gesture margins.
    const SafeInsets in = safeInsets(), g = gestureInsets();
    const float left = std::max(canvas.x, std::max(in.l, g.l)), right = std::min(canvas.x + canvas.w, io.DisplaySize.x - std::max(in.r, g.r));
    const float floorY = std::min(canvas.y + canvas.h, io.DisplaySize.y - std::max(in.b, g.b));
    const float bottom = std::min(floorY - margin, canvas.y + canvas.h - ui2027::firstStartReserve(canvas) - 6.0f * s);
    const bool mirrored = layout_.leftHanded;
    p27_.flyout = -1;
    p27_.shelfT = p27_.dockT = 0.0f;
    p27_.pillT = 1.0f;
    p27_.hintDrawn = false;

    // ---- the Stroke pill --------------------------------------------------------------------------------------------------
    const float pillW = std::max(std::min(right - left - 2.0f * margin, 720.0f * s), 200.0f * s); // (a budget phone is about 240 wide)
    const float inner = pillW - 2.0f * pad;
    const bool wide = inner >= 600.0f * s; // a phone on its side: one row
    const bool squat = !wide && inner >= 400.0f * s && canvas.h < 420.0f * s; // a short view (on its side with the Tool panel out): two rows, Falloff in More, Tools in the pill
    // (and wide enough for Tools, More, Undo, Redo, Frame and View on one thumb row)
    const bool brief = !wide && !squat && canvas.h < 600.0f * s && right - left >= 270.0f * s; // a short upright phone: two rows, Falloff in More, More beside Tools
    const bool slim = brief && inner >= 340.0f * s; // (room for one row: brush, Size, Intensity, More; a small tablet)
    const float brushH = wide ? 52.0f * s : 2.0f * rowH + gap;
    const float pillH = 2.0f * pad + (squat || slim ? rowH : wide || brief ? brushH : 3.0f * rowH + 2.0f * gap);
    const CanvasRect pill{std::floor((left + right - pillW) * 0.5f), std::floor(bottom - pillH), pillW, pillH};

    // While the first start's question and hint line take the bottom of a small phone there is no room for the pill: one thumb row (Tools,
    // Undo, Redo, Frame, View) stands above them, and the pill is back as soon as they are closed.
    const float cellH = 48.0f * s, cg = 4.0f * s, thumbH = cellH + 2.0f * cg;
    const CanvasRect axis = p27_.axisRect, back = p27_.back;
    const float toolsW = std::max(96.0f * s, ImGui::CalcTextSize(tr("Tools")).x + 56.0f * s);
    const bool notesUp = bottom < floorY - margin - 0.5f;
    const float ceiling0 = std::max({canvas.y + 4.0f * s, axis.w > 0.0f ? axis.y + axis.h + gap : 0.0f, back.y + back.h + gap});
    const bool showPill = !(notesUp && pill.y - gap - thumbH < ceiling0);
    const bool toolsInPill = showPill && squat;
    // Undo, Redo, Frame, View: a column above the pill; a short screen (or the corner gizmo on this side) makes it a row. A row too wide to
    // share its line with the Tools pill takes Tools in as its first button.
    float cellW = 52.0f * s;
    const bool axisHere = axis.w > 0.0f && (axis.x + axis.w * 0.5f > canvas.x + canvas.w * 0.5f) != mirrored;
    const float columnH = 4.0f * cellH + 3.0f * cg + 2.0f * cg;
    const float ceiling = std::max({canvas.y + 56.0f * s, axisHere ? axis.y + axis.h + gap : 0.0f, mirrored ? 0.0f : back.y + back.h + gap});
    const bool column = showPill && !brief && pill.y - gap - columnH >= ceiling;
    const bool thumbRow = !showPill || brief || (!toolsInPill && !column && pill.w < toolsW + gap + 4.0f * cellW + 5.0f * cg);
    const bool square = showPill && !column && !thumbRow && canvas.w > canvas.h && pill.y - gap - (2.0f * cellH + 3.0f * cg) >= canvas.y + 40.0f * s;
    const int rowCells = brief && !slim && showPill ? 6 : 5; // (a short phone's row holds More too: the pill has no room for it)
    CanvasRect rail{};
    if (thumbRow) {
        const float y = showPill ? pill.y - gap - thumbH : bottom - thumbH;
        float lo = left + margin, hi = right - margin;
        if (!showPill) { // beside the gizmo and Back to my layout, where a short screen puts them on the row's line
            const float mid = canvas.x + canvas.w * 0.5f;
            for (const CanvasRect& o : {axis, back})
                if (o.w > 0.0f && o.y < y + thumbH && o.y + o.h > y) {
                    if (o.x + o.w * 0.5f < mid) lo = std::max(lo, o.x + o.w + gap);
                    else hi = std::min(hi, o.x - gap);
                }
        }
        cellW = std::min(cellW, std::floor((hi - lo - float(rowCells + 1) * cg) / float(rowCells)));
        const float w = float(rowCells) * cellW + float(rowCells + 1) * cg;
        if (cellW >= 36.0f * s && y >= canvas.y) rail = {mirrored ? lo : hi - w, y, w, thumbH};
    } else {
        const float w = column ? cellW + 2.0f * cg : square ? 2.0f * cellW + 3.0f * cg : 4.0f * cellW + 5.0f * cg;
        const float h = column ? columnH : square ? 2.0f * cellH + 3.0f * cg : thumbH;
        rail = {mirrored ? pill.x : pill.x + pill.w - w, pill.y - gap - h, w, h};
    }
    p27_.rail = rail;
    p27_.dock = showPill ? pill : rail;
    p27_.floorY = showPill ? (rail.w >= 0.6f * canvas.w && rail.h > 0.0f ? std::min(rail.y, pill.y) : pill.y) : rail.y; // (the model stands above this)
    p27_.dockRows = !showPill ? 0 : wide || squat || slim ? 1 : brief ? 2 : 3;
    const bool pillFalloff = !wide && !squat && !brief; // (else More has it)
    const Action* drawTool = actions_.find("tool.draw");
    const bool transforming = drawTool && drawTool->checked && !drawTool->checked(); // Move / Scale / Rotate / All holds the pointer: name it, and the way out

    bool openMore = false, openTools = false;
    CanvasRect tools{};
    if (showPill) {
        ImGui::SetNextWindowPos(ImVec2(pill.x, pill.y));
        ImGui::SetNextWindowSize(ImVec2(pill.w, pill.h));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(pad, pad));
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(ImGui::GetStyle().FramePadding.x, std::max(ImGui::GetStyle().FramePadding.y, (rowH - ImGui::GetFontSize()) * 0.5f)));
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(gap, gap));
        if (ImGui::Begin("##phone2027.pill", nullptr, kPhonePanel)) {
            ui::KeepUnderFloatingWindows();
            ImDrawList* dl = ImGui::GetWindowDrawList();
            ui2027::glass(dl, ImVec2(pill.x, pill.y), ImVec2(pill.x + pill.w, pill.y + pill.h), 14.0f * s, s, uiPrefs_.preview2027Solid, uiPrefs_.preview2027Light, glassBlurTexture());
            const float x0 = pill.x + pad, y0 = pill.y + pad, brushW = (squat || slim ? 48.0f : 64.0f) * s;
            ImGui::SetCursorScreenPos(ImVec2(x0, y0));
            drawBrushTile("##phone2027.brush", ImVec2(brushW, squat || slim ? rowH : brushH));

            auto direction = [&](float x, float y, float w) { // Add | Sub, or the transform tool's way out
                ImGui::SetCursorScreenPos(ImVec2(x, y));
                if (transforming) {
                    if (phoneButton("##phone2027.done", tr("Done"), ImVec2(w, rowH), false, s) && drawTool->run) drawTool->run();
                } else {
                    ui::Segmented(*this, {"draw.raise", "draw.lower"}, w);
                }
            };
            auto sizeSlider = [&](float x, float y, float w) {
                ImGui::SetCursorScreenPos(ImVec2(x, y));
                ImGui::SetNextItemWidth(w);
                drawSizeSlider("##phone2027.size", "Stroke Dock", "Brush radius in screen pixels (0.5 to 800). [ and ] change it by 10 percent. Drag, or Ctrl+click to type.", false);
            };
            auto strengthSlider = [&](float x, float y, float w) {
                ImGui::SetCursorScreenPos(ImVec2(x, y));
                ImGui::SetNextItemWidth(w);
                drawZIntensitySlider("##phone2027.strength");
            };
            const float moreW = std::max(72.0f * s, ImGui::CalcTextSize(tr("More")).x + 32.0f * s);
            auto moreButton = [&](float x, float y) {
                ImGui::SetCursorScreenPos(ImVec2(x, y));
                if (phoneButton("##phone2027.more_btn", tr("More"), ImVec2(moreW, rowH), false, s)) openMore = true;
            };
            const float x1 = x0 + brushW + gap, rest = inner - brushW - gap;
            const float dirW = 112.0f * s, symW = 44.0f * s;
            p27_.dirInMore = false;
            if (slim) {
                p27_.dirInMore = true;
                const float slider = std::floor((rest - moreW - 2.0f * gap) * 0.5f);
                sizeSlider(x1, y0, slider);
                strengthSlider(x1 + slider + gap, y0, slider);
                moreButton(x0 + inner - moreW, y0);
            } else if (squat) { // a very short view (a small phone on its side): one row, the rest in More
                const bool dir = rest - toolsW - moreW - 3.0f * gap - dirW - gap >= 200.0f * s;
                p27_.dirInMore = !dir;
                const float slider = std::floor((rest - toolsW - moreW - 3.0f * gap - (dir ? dirW + gap : 0.0f)) * 0.5f);
                float x = x1;
                if (dir) {
                    direction(x, y0, dirW);
                    x += dirW + gap;
                }
                sizeSlider(x, y0, slider);
                strengthSlider(x + slider + gap, y0, slider);
                tools = {x0 + inner - moreW - gap - toolsW, y0, toolsW, rowH};
                ImGui::SetCursorScreenPos(ImVec2(tools.x, tools.y));
                if (phoneButton("##phone2027.tools_btn", tr("Tools"), ImVec2(toolsW, rowH), false, s)) openTools = true;
                moreButton(x0 + inner - moreW, y0);
            } else if (wide) {
                const float y = y0 + (brushH - rowH) * 0.5f;
                const float slider = std::floor((rest - dirW - symW - moreW - 4.0f * gap) * 0.5f);
                direction(x1, y, dirW);
                ImGui::SetCursorScreenPos(ImVec2(x1 + dirW + gap, y));
                ui::Segmented(*this, {"transform.symmetry_x"}, symW);
                sizeSlider(x1 + dirW + symW + 2.0f * gap, y, slider);
                strengthSlider(x1 + dirW + symW + 3.0f * gap + slider, y, slider);
                moreButton(x0 + inner - moreW, y);
            } else {
                const float fill = rest - symW - gap; // (the first row runs to the pill's edge)
                direction(x1, y0, fill);
                ImGui::SetCursorScreenPos(ImVec2(x1 + fill + gap, y0));
                ui::Segmented(*this, {"transform.symmetry_x"}, symW);
                const float half = std::floor((rest - gap) * 0.5f);
                sizeSlider(x1, y0 + rowH + gap, half);
                strengthSlider(x1 + half + gap, y0 + rowH + gap, half);
                const float y2 = y0 + 2.0f * (rowH + gap);
                const float curveW = std::floor(72.0f * s), falloffW = inner - curveW - moreW - 2.0f * gap;
                if (pillFalloff) {
                    ImGui::SetCursorScreenPos(ImVec2(x0, y2));
                    ImGui::SetNextItemWidth(falloffW);
                    drawFalloffSlider2027("##phone2027.falloff");
                    ImGui::SetCursorScreenPos(ImVec2(x0 + falloffW + gap, y2));
                    drawFalloffCurve2027("##phone2027.curve", ImVec2(curveW, rowH));
                    moreButton(x0 + inner - moreW, y2);
                }
            }
        }
        ImGui::End();
        ImGui::PopStyleVar(3);
    }

    // ---- Tools, on the thumb's side -----------------------------------------------------------------------------------------
    if (!toolsInPill && !thumbRow) tools = {mirrored ? pill.x + pill.w - toolsW : pill.x, pill.y - gap - rowH, toolsW, rowH};
    if (!toolsInPill && !thumbRow) {
        ImGui::SetNextWindowPos(ImVec2(tools.x, tools.y));
        ImGui::SetNextWindowSize(ImVec2(tools.w, tools.h));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
        if (ImGui::Begin("##phone2027.tools_pill", nullptr, kPhonePanel)) {
            ui::KeepUnderFloatingWindows();
            ImDrawList* dl = ImGui::GetWindowDrawList();
            if (ui2027::handle("##phone2027.tools_btn", ImVec2(tools.w, tools.h), tr("Tools"), 2, ImVec2(0, -1), s, true)) openTools = true;
            dl->AddRect(ImVec2(tools.x + 1.0f, tools.y + 1.0f), ImVec2(tools.x + tools.w - 1.0f, tools.y + tools.h - 1.0f), theme::u32(theme::accent, 0.6f), 6.0f * s, 0, 1.0f);
        }
        ImGui::End();
        ImGui::PopStyleVar();
    }

    // ---- Undo, Redo, Frame, View (and Tools, in the one thumb row) -----------------------------------------------------------
    bool openView = false;
    if (rail.w > 0.0f) {
        ImGui::SetNextWindowPos(ImVec2(rail.x, rail.y));
        ImGui::SetNextWindowSize(ImVec2(rail.w, rail.h));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(cg, cg));
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(cg, cg));
        if (ImGui::Begin("##phone2027.rail", nullptr, kPhonePanel)) {
            ui::KeepUnderFloatingWindows();
            ImDrawList* dl = ImGui::GetWindowDrawList();
            ui2027::glass(dl, ImVec2(rail.x, rail.y), ImVec2(rail.x + rail.w, rail.y + rail.h), 12.0f * s, s, uiPrefs_.preview2027Solid, uiPrefs_.preview2027Light, glassBlurTexture());
            const ImVec2 cell(cellW, cellH);
            auto tile = [&](const char* id, const char* icon, const char* label) {
                ImGui::InvisibleButton(id, cell);
                const bool hv = ImGui::IsItemHovered(), act = ImGui::IsItemActive();
                const ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
                dl->AddRectFilled(a, b, theme::u32(act ? theme::buttonPressed : hv ? theme::buttonHover : theme::button), 6.0f * s);
                ImFont* small = fontSmall_ ? fontSmall_ : ImGui::GetFont();
                ImFont* icons = fontIcons_ ? fontIcons_ : ImGui::GetFont();
                const ImVec2 is = icons->CalcTextSizeA(icons->FontSize, FLT_MAX, 0.0f, icon);
                const ImVec2 ts = small->CalcTextSizeA(small->FontSize, FLT_MAX, 0.0f, label);
                dl->AddText(icons, icons->FontSize, ImVec2((a.x + b.x - is.x) * 0.5f, a.y + 8.0f * s), theme::u32(theme::text), icon);
                dl->AddText(small, small->FontSize, ImVec2((a.x + b.x - ts.x) * 0.5f, b.y - small->FontSize - 5.0f * s), theme::u32(theme::text), label);
                return ImGui::IsItemDeactivated() && hv;
            };
            if (thumbRow) {
                const ImVec2 at = ImGui::GetCursorScreenPos();
                tools = {at.x, at.y, cell.x, cell.y};
                if (tile("##phone2027.tools_btn", ICON_LC_BRUSH, tr("Tools"))) openTools = true;
                ImGui::SameLine();
                if (brief && !slim && showPill) {
                    if (tile("##phone2027.more_btn", ICON_LC_ELLIPSIS, tr("More"))) openMore = true;
                    ImGui::SameLine();
                }
            }
            int cellAt = 0;
            for (const char* id : {"edit.undo", "edit.redo", "view.frame"}) {
                ui::ActionButton(*this, id, cell, ui::Look::Tile);
                if (!column && !(square && cellAt == 1)) ImGui::SameLine(); // (the square: two and two)
                ++cellAt;
            }
            if (tile("##phone2027.view_btn", ICON_LC_EYE, tr("View"))) openView = true;
        }
        ImGui::End();
        ImGui::PopStyleVar(2);
    }
    p27_.shelf = tools;

    // ---- the sheets ------------------------------------------------------------------------------------------------------------
    if (openTools) ImGui::OpenPopup("##phone2027.tools");
    if (openMore) ImGui::OpenPopup("##phone2027.more");
    if (openView) ImGui::OpenPopup("##phone2027.view");
    p27_.sheet = 0;
    p27_.sheetRect = {};
    // (a sheet is over everything, the Tool panel too: the whole safe width and height of the window)
    const float sheetLeft = std::max(in.l, g.l), sheetRight = io.DisplaySize.x - std::max(in.r, g.r), sheetFloor = io.DisplaySize.y - std::max(in.b, g.b);
    const float sheetW = std::min(sheetRight - sheetLeft - 2.0f * margin, 720.0f * s), sheetInner = sheetW - 2.0f * pad;
    // (held sideways a sheet may stand over the title bar: the whole safe height, so nothing in it has to scroll)
    const float sheetTop = io.DisplaySize.x > io.DisplaySize.y ? std::max(in.t, g.t) : canvas.y;
    const float sheetMaxH = std::max(120.0f * s, sheetFloor - margin - sheetTop - margin);
    auto beginSheet = [&](const char* id, int which) {
        ImGui::SetNextWindowPos(ImVec2((sheetLeft + sheetRight) * 0.5f, sheetFloor - margin), ImGuiCond_Always, ImVec2(0.5f, 1.0f));
        ImGui::SetNextWindowSizeConstraints(ImVec2(sheetW, 0.0f), ImVec2(sheetW, sheetMaxH));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(pad, pad));
        ImGui::PushStyleVar(ImGuiStyleVar_PopupRounding, 14.0f * s);
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(gap, gap));
        if (ImGui::BeginPopup(id, ImGuiWindowFlags_NoMove)) {
            p27_.sheet = which;
            const ImVec2 at = ImGui::GetWindowPos(), size = ImGui::GetWindowSize();
            p27_.sheetRect = {at.x, at.y, size.x, size.y};
            return true;
        }
        ImGui::PopStyleVar(3);
        return false;
    };
    auto endSheet = [] {
        ImGui::EndPopup();
        ImGui::PopStyleVar(3);
    };
    if (beginSheet("##phone2027.tools", 1)) {
        drawPhoneToolsSheet2027(sheetInner);
        endSheet();
    }
    if (beginSheet("##phone2027.more", 2)) {
        drawPhoneMoreSheet2027(sheetInner, !pillFalloff);
        endSheet();
    }
    // The view list: a small popover over the View button.
    ImGui::SetNextWindowPos(ImVec2(mirrored ? rail.x : rail.x + rail.w, rail.y - 4.0f * s), ImGuiCond_Always, ImVec2(mirrored ? 0.0f : 1.0f, 1.0f));
    ImGui::SetNextWindowSizeConstraints(ImVec2(264.0f * s, 0.0f), ImVec2(sheetW, std::max(120.0f * s, rail.y - canvas.y - 8.0f * s)));
    if (!column) // (a row: the list may need more than the room above it, so it stands over the row)
        ImGui::SetNextWindowSizeConstraints(ImVec2(264.0f * s, 0.0f), ImVec2(sheetW, sheetMaxH));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(pad, pad));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(gap, gap));
    if (ImGui::BeginPopup("##phone2027.view", ImGuiWindowFlags_NoMove)) {
        p27_.sheet = 3;
        const ImVec2 at = ImGui::GetWindowPos(), size = ImGui::GetWindowSize();
        p27_.sheetRect = {at.x, at.y, size.x, size.y};
        const int across = wide ? 4 : 2; // (held sideways the list is wide and short)
        const float w = (wide ? 520.0f : 264.0f) * s, cellW2 = std::floor((w - float(across - 1) * gap) / float(across));
        // The camera by hand (a pen has no second finger): press and drag, as on the right shelf.
        const float navW = std::floor((w - 2.0f * gap) / 3.0f);
        canvasNavButton("phone.move", ICON_LC_HAND, "Move", 0, navW, 48.0f * s);
        ImGui::SameLine();
        canvasNavButton("phone.zoom", ICON_LC_ZOOM_IN, "Zoom", 1, navW, 48.0f * s);
        ImGui::SameLine();
        canvasNavButton("phone.rotate", ICON_LC_ROTATE_3D, "Rotate", 2, navW, 48.0f * s);
        int n = 0;
        for (const char* id : {"view.wire", "view.facegroups", "view.vertexpaint", "view.floor_grid", "view.ortho", "view.flat_shading", "view.turntable", "view.micro", "view.splats"}) {
            const Action* a = actions_.find(id);
            if (!a) continue;
            if (n++ % across) ImGui::SameLine(0.0f, gap);
            const bool on = a->checked && a->checked();
            const std::string btn = std::string("##phone2027.") + id;
            if (phoneButton(btn.c_str(), trAction(a->id, a->label), ImVec2(cellW2, rowH), on, s) && a->run) a->run();
        }
        ImGui::EndPopup();
    }
    ImGui::PopStyleVar(2);
}

// The families (and Mask) as tiles, then the brushes of the family in use. A family tile picks its last brush and shows its brushes
// here; a brush tile picks it and closes.
void App::drawPhoneToolsSheet2027(float inner) {
    const float s = uiScale_;
    const float g4 = 4.0f * s;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    sheetHeader(tr("Tools"), "##phone2027.tools_close", inner, fontBold_, s);
    const bool inFamily = doc_.activeBrush < 0 && !paintMode_ && !guidesMode_ && !faceGroupMode_ && !maskBrushActive();
    const Family current = ui2027::familyOf(brush_);
    ImFont* small = fontSmall_ ? fontSmall_ : ImGui::GetFont();
    const int tileCount = ui2027::kFamilyCount + 1; // + Mask
    const int cols = inner >= 520.0f * s ? tileCount : 4;
    const float tileW = std::floor((inner - float(cols - 1) * g4) / float(cols)), tileH = 60.0f * s;
    const ImVec2 origin = ImGui::GetCursorScreenPos();
    for (int t = 0; t < tileCount; ++t) {
        const bool mask = t == ui2027::kFamilyCount;
        ImGui::SetCursorScreenPos(ImVec2(origin.x + float(t % cols) * (tileW + g4), origin.y + float(t / cols) * (tileH + g4)));
        const std::string id = mask ? std::string("##phone2027.mask") : "##phone2027.family" + std::to_string(t);
        ImGui::InvisibleButton(id.c_str(), ImVec2(tileW, tileH));
        const bool hv = ImGui::IsItemHovered(), act = ImGui::IsItemActive();
        const bool on = mask ? maskBrushActive() : inFamily && int(current) == t;
        const ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
        dl->AddRectFilled(a, b, theme::u32(on ? theme::toggleOn : act ? theme::buttonPressed : hv ? theme::buttonHover : theme::toggleOff, on || hv || act ? 1.0f : 0.6f), 8.0f * s);
        if (on) dl->AddRectFilled(ImVec2(a.x, a.y + 6.0f * s), ImVec2(a.x + 3.0f * s, b.y - 6.0f * s), theme::u32(theme::accent), 1.5f * s);
        ui2027::glyph(dl, ImVec2((a.x + b.x) * 0.5f, a.y + 22.0f * s), 11.0f * s, mask ? ui2027::kPartsMaskGlyph : t,
                      theme::u32(on ? theme::accent : theme::text), std::max(1.5f, 1.75f * s));
        const char* label = mask ? tr("Mask") : tr(ui2027::familyName(Family(t)));
        const ImVec2 ts = small->CalcTextSizeA(small->FontSize, FLT_MAX, 0.0f, label);
        ImGui::PushClipRect(a, b, true);
        dl->AddText(small, small->FontSize, ImVec2(std::max(a.x + 2.0f * s, (a.x + b.x - ts.x) * 0.5f), b.y - small->FontSize - 6.0f * s), theme::u32(theme::text), label);
        ImGui::PopClipRect();
        if (ImGui::IsItemDeactivated() && hv) {
            if (mask) {
                if (const Action* a2 = actions_.find("mask.brush"); a2 && a2->run) a2->run();
                ImGui::CloseCurrentPopup();
            } else {
                pickBrush2027(p27_.last[size_t(t)]);
            }
        }
    }
    const int tileRows = (tileCount + cols - 1) / cols;
    ImGui::SetCursorScreenPos(ImVec2(origin.x, origin.y + float(tileRows) * tileH + float(tileRows - 1) * g4));
    ImGui::Dummy(ImVec2(inner, 4.0f * s));
    ImGui::Separator();
    // The brushes of the family in use.
    const ui2027::FamilyBrushes list = ui2027::familyBrushes(current);
    ImGui::TextDisabled("%s", tr(ui2027::familyName(current)));
    const float brushW = 72.0f * s, brushH = brushW + small->FontSize + 8.0f * s;
    const int perRow = std::max(1, int((inner + g4) / (brushW + g4)));
    const ImVec2 row = ImGui::GetCursorScreenPos();
    for (int i = 0; i < list.count; ++i) {
        const BrushType bt = *(list.begin() + i);
        ImGui::SetCursorScreenPos(ImVec2(row.x + float(i % perRow) * (brushW + g4), row.y + float(i / perRow) * (brushH + g4)));
        ImGui::InvisibleButton(("##phone2027.brush" + std::to_string(i)).c_str(), ImVec2(brushW, brushH));
        const bool hv = ImGui::IsItemHovered(), act = ImGui::IsItemActive();
        const bool on = inFamily && brush_ == bt;
        const ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
        dl->AddRectFilled(a, b, theme::u32(on ? theme::toggleOn : act ? theme::buttonPressed : hv ? theme::buttonHover : theme::toggleOff, on || hv || act ? 1.0f : 0.6f), 8.0f * s);
        if (ImTextureID tex = brushThumbnail(int(bt)))
            dl->AddImageRounded(tex, ImVec2(a.x + 4.0f * s, a.y + 4.0f * s), ImVec2(b.x - 4.0f * s, a.y + brushW - 4.0f * s), ImVec2(0, 0), ImVec2(1, 1), IM_COL32_WHITE, 6.0f * s);
        if (on) dl->AddRect(a, b, theme::u32(theme::accent), 8.0f * s, 0, 2.0f * s);
        const char* label = tr(brushLabel(bt));
        const ImVec2 ts = small->CalcTextSizeA(small->FontSize, FLT_MAX, 0.0f, label);
        ImGui::PushClipRect(a, b, true);
        dl->AddText(small, small->FontSize, ImVec2(std::max(a.x + 2.0f * s, (a.x + b.x - ts.x) * 0.5f), b.y - small->FontSize - 4.0f * s), theme::u32(on ? theme::accent : theme::text), label);
        ImGui::PopClipRect();
        if (ImGui::IsItemDeactivated() && hv) {
            pickBrush2027(bt);
            ImGui::CloseCurrentPopup();
        }
    }
    const int rows = (list.count + perRow - 1) / perRow;
    ImGui::SetCursorScreenPos(ImVec2(row.x, row.y + float(rows) * brushH + float(rows - 1) * g4));
    ImGui::Dummy(ImVec2(inner, 4.0f * s));
    if (phoneButton("##phone2027.library", tr("Library"), ImVec2(inner, 44.0f * s), layout_.libraryOpen, s)) {
        if (const Action* a = actions_.find("ui.library"); a && a->run) a->run();
        ImGui::CloseCurrentPopup();
    }
}

// Everything else a thumb wants: the transform tools, the brush look, symmetry, dynamic topology, the Tool panel and History.
void App::drawPhoneMoreSheet2027(float inner, bool falloff) {
    const float s = uiScale_;
    const bool wide = inner >= 520.0f * s; // (held sideways: a short, two-column arrangement)
    const float g4 = 4.0f * s, rowH = 44.0f * s;
    sheetHeader(tr("More"), "##phone2027.more_close", inner, fontBold_, s);
    const float toolW = std::floor((inner - 4.0f * g4) / 5.0f);
    bool first = true;
    for (const char* id : {"tool.draw", "tool.move", "tool.scale", "tool.rotate", "tool.gizmo_all"}) {
        if (!actions_.find(id)) continue;
        if (!first) ImGui::SameLine(0.0f, g4);
        first = false;
        if (ui::ActionButton(*this, id, ImVec2(toolW, (wide ? 48.0f : 52.0f) * s), ui::Look::Tile)) ImGui::CloseCurrentPopup();
    }
    const ImVec2 look(std::floor(std::min(88.0f * s, (inner - 2.0f * g4) / 3.0f)), (wide ? 68.0f : 80.0f) * s);
    drawStrokeTile("##phone2027.stroke", look);
    ImGui::SameLine(0.0f, g4);
    drawAlphaTile("##phone2027.alpha", look);
    ImGui::SameLine(0.0f, g4);
    drawMaterialTile("##phone2027.material", look);
    if (paintMode_) drawColorWidget(std::min(inner, 240.0f * s), 0.8f);
    if (p27_.dirInMore && !wide) ui::Segmented(*this, {"draw.raise", "draw.lower"}, std::min(inner, 320.0f * s));
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(ImGui::GetStyle().FramePadding.x, std::max(ImGui::GetStyle().FramePadding.y, (rowH - ImGui::GetFontSize()) * 0.5f)));
    float symW = std::min(inner, 320.0f * s);
    if (wide) { // beside the brush look
        ImGui::SameLine(0.0f, 2.0f * g4);
        symW = std::min(symW, inner - 3.0f * look.x - 4.0f * g4);
    }
    const bool dirBeside = wide && p27_.dirInMore; // (held sideways there is no line to spare: Add / Sub shares symmetry's)
    const float dirW = dirBeside ? std::floor(symW * 0.34f) : 0.0f;
    ui::Segmented(*this, {"transform.symmetry_x", "transform.symmetry_y", "transform.symmetry_z", "transform.symmetry_radial"}, symW - (dirBeside ? dirW + g4 : 0.0f));
    if (dirBeside) {
        ImGui::SameLine(0.0f, g4);
        ui::Segmented(*this, {"draw.raise", "draw.lower"}, dirW);
    }
    if (falloff) { // (else the pill has it)
        const float curveW = 96.0f * s;
        ImGui::SetNextItemWidth(inner - curveW - g4);
        drawFalloffSlider2027("##phone2027.more_falloff");
        ImGui::SameLine(0.0f, g4);
        drawFalloffCurve2027("##phone2027.more_curve", ImVec2(curveW, rowH));
    }
    const bool dyn = doc_.sculptor.dyntopo.enabled;
    const float third = std::floor((inner - 2.0f * g4) / 3.0f), half = std::floor((inner - g4) * 0.5f);
    ui::ActionButton(*this, "draw.dynamic", ImVec2(dyn ? 110.0f * s : wide ? third : inner, rowH));
    if (dyn) {
        ImGui::SameLine(0.0f, g4);
        ImGui::SetNextItemWidth(inner - 110.0f * s - g4);
        drawDetailSlider("##phone2027.detail");
    }
    ImGui::PopStyleVar();
    const float cell = wide && !dyn ? third : half;
    if (wide && !dyn) ImGui::SameLine(0.0f, g4);
    if (phoneButton("##phone2027.toolpanel", tr("Tool"), ImVec2(cell, rowH), trayShown(true), s)) {
        setTrayOpen(true, !trayShown(true));
        ImGui::CloseCurrentPopup();
    }
    ImGui::SameLine(0.0f, g4);
    const Action* history = actions_.find("view.timeline");
    if (phoneButton("##phone2027.history", tr("History"), ImVec2(cell, rowH), history && history->checked && history->checked(), s) && history && history->run) {
        history->run();
        ImGui::CloseCurrentPopup();
    }
    if (layout_.focusMode && phoneButton("##phone2027.showpanels", tr("Show panels"), ImVec2(inner, rowH), false, s)) {
        setFocusMode(false);
        ImGui::CloseCurrentPopup();
    }
    if (!uiPrefs_.look2027NoEarlier && phoneButton("##p27.back_btn", tr("Back to my layout"), ImVec2(inner, rowH), false, s)) { // the way back (a phone: here only)
        backToMyLayout();
        ImGui::CloseCurrentPopup();
    }
}

} // namespace sf
