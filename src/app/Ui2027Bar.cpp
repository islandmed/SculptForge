// The 2027 calm layout's bar. One idea: the bar is yours. ONE row that never changes height or place (Brush, Size, Intensity, your own
// controls, More), with one tray above it at a time: Brush holds only brushes, More holds only settings, each with a star that puts it in
// the bar. A tray is a plain window, not a pop-up: the stroke that closes it still sculpts.

#include "app/App.h"
#include "app/I18n.h"
#include "app/Shell.h"
#include "app/Theme.h"
#include "app/ToolFamilies.h"
#include "app/Ui.h"
#include "app/Ui2027Parts.h"
#include "app/UiLayout.h"
#include <imgui_internal.h>
#include <algorithm>
#include <cmath>

namespace sf {
namespace {

constexpr ImGuiWindowFlags kBarFlags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
                                       ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoScrollWithMouse;

// What can stand in the bar, in More's order. width: in units of the interface scale.
struct BarItem {
    const char* id;
    const char* group;
    float width;
};
constexpr BarItem kItems[] = {
    {"stroke", "Stroke", 46}, {"roll", "Stroke", 96}, {"addsub", "Stroke", 92},
    {"sym_x", "Symmetry", 44}, {"sym_y", "Symmetry", 44}, {"sym_z", "Symmetry", 44}, {"sym_r", "Symmetry", 44},
    {"falloff", "Falloff", 112}, {"curve", "Falloff", 48},
    {"alpha", "Surface", 46}, {"material", "Surface", 46},
};

const BarItem* barItem(const std::string& id) {
    for (const BarItem& it : kItems)
        if (id == it.id) return &it;
    return nullptr;
}

// The slots as they stand: the member's list, else the defaults. ("none": every control was taken off.)
std::vector<std::string> barSlotsOf(const UiLayout& l) {
    if (l.barSlots.empty()) return {"addsub", "sym_x"};
    std::vector<std::string> out;
    for (const std::string& id : l.barSlots)
        if (barItem(id)) out.push_back(id);
    return out;
}

void star(ImDrawList* dl, ImVec2 c, float r, bool filled, ImU32 col) {
    ImVec2 p[10];
    for (int i = 0; i < 10; ++i) {
        const float a = -1.5707963f + float(i) * 0.62831853f, rr = i % 2 == 0 ? r : r * 0.45f;
        p[i] = ImVec2(c.x + std::cos(a) * rr, c.y + std::sin(a) * rr);
    }
    if (filled) dl->AddConcavePolyFilled(p, 10, col);
    else dl->AddPolyline(p, 10, col, ImDrawFlags_Closed, 1.5f);
}

// A labelled button in the bar's own look. lit: its tray is open.
bool barButton(const char* id, const char* label, ImVec2 size, bool lit, float s) {
    ImGui::InvisibleButton(id, size);
    const bool hv = ImGui::IsItemHovered(), act = ImGui::IsItemActive();
    const ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(a, b, theme::u32(lit ? theme::toggleOn : act ? theme::buttonPressed : hv ? theme::buttonHover : theme::button, 0.95f), 8.0f * s);
    dl->AddRect(a, b, theme::u32(theme::accent, lit || hv ? 0.9f : 0.45f), 8.0f * s, 0, 1.0f);
    const ImVec2 ts = ImGui::CalcTextSize(label);
    dl->PushClipRect(a, b, true);
    dl->AddText(ImVec2(std::max(a.x + 6.0f * s, (a.x + b.x - ts.x) * 0.5f), (a.y + b.y - ts.y) * 0.5f), theme::u32(lit ? theme::textBright : theme::text), label);
    dl->PopClipRect();
    return ImGui::IsItemDeactivated() && hv;
}

} // namespace

float App::barSlotsWidth2027(const std::vector<std::string>& slots) const {
    float w = 0.0f;
    for (const std::string& id : slots)
        if (const BarItem* item = barItem(id)) w += (item->width + 8.0f) * uiScale_; // (with the gap behind it)
    return w;
}

void App::toggleBarSlot2027(const std::string& id) {
    std::vector<std::string> v = barSlotsOf(layout_);
    if (auto it = std::find(v.begin(), v.end(), id); it != v.end()) v.erase(it);
    else {
        v.push_back(id);
        // A star always shows in the bar: when there is no room even with Size and Intensity at their smallest, it says so instead.
        if (p27_.barRoom > 0.0f && barSlotsWidth2027(v) > p27_.barRoom) {
            p27_.barFull = true;
            return;
        }
    }
    p27_.barFull = false;
    if (v.empty()) v = {"none"};
    layout_.barSlots = v;
}

void App::drawBarControl2027(const std::string& id, float height, float width) {
    const BarItem* item = barItem(id);
    if (!item) return;
    const float w = width > 0.0f ? width : item->width * uiScale_;
    ImGui::PushID(id.c_str());
    if (id == "addsub") ui::Segmented(*this, {"draw.raise", "draw.lower"}, w);
    else if (id == "sym_x") ui::Segmented(*this, {"transform.symmetry_x"}, w);
    else if (id == "sym_y") ui::Segmented(*this, {"transform.symmetry_y"}, w);
    else if (id == "sym_z") ui::Segmented(*this, {"transform.symmetry_z"}, w);
    else if (id == "sym_r") ui::Segmented(*this, {"transform.symmetry_radial"}, w);
    else if (id == "roll") ui::ActionButton(*this, "stroke.roll", ImVec2(w, height));
    else if (id == "stroke") drawStrokeTile("##bar.stroke", ImVec2(w, height));
    else if (id == "alpha") drawAlphaTile("##bar.alpha", ImVec2(w, height));
    else if (id == "material") drawMaterialTile("##bar.material", ImVec2(w, height));
    else if (id == "curve") drawFalloffCurve2027("##bar.curve", ImVec2(w, height));
    else if (id == "falloff") {
        ImGui::SetNextItemWidth(w);
        drawFalloffSlider2027("##bar.falloff");
    }
    ImGui::PopID();
}

void App::drawBar2027(const CanvasRect& canvas, CanvasRect& dockOut) {
    const float s = uiScale_;
    const float margin = 12.0f * s, pad = 8.0f * s, gap = 8.0f * s;
    const float rowH = std::max(44.0f * s, ImGui::GetFrameHeight());
    const float inner = std::max(220.0f * s, std::min(canvas.w - 2.0f * margin, 960.0f * s) - 2.0f * pad);
    const float w = inner + 2.0f * pad, h = rowH + 2.0f * pad;
    const float bottom = canvas.y + canvas.h - std::max(margin, ui2027::firstStartReserve(canvas) + 6.0f * s);
    const ImVec2 pos(canvas.x + (canvas.w - w) * 0.5f, bottom - h);
    p27_.dock = {pos.x, pos.y, w, h};
    p27_.dockRows = 1;
    p27_.dockOpenH = h;
    dockOut = p27_.dock;

    if (doc_.activeBrush < 0 && !paintMode_ && !guidesMode_ && !faceGroupMode_ && !maskBrushActive()) {
        auto& r = p27_.barRecent;
        if (r.empty() || r.front() != brush_) {
            r.erase(std::remove(r.begin(), r.end(), brush_), r.end());
            r.insert(r.begin(), brush_);
            if (r.size() > 8) r.resize(8);
        }
    }

    // Positions come from the canvas alone: nothing here moves when a tray opens or a control joins the bar.
    const bool space = moreSpace2027();
    const float brushW = std::clamp(inner * 0.15f, 88.0f * s, 140.0f * s);
    const float moreW = std::max(60.0f * s, ImGui::CalcTextSize(tr("More")).x + 24.0f * s);
    const float showW = space ? ImGui::CalcTextSize(tr("Show panels")).x + 24.0f * s : 0.0f;
    // Size and Intensity take what the slots leave, down to their smallest; a tray opening changes none of this.
    const std::vector<std::string> slots = barSlotsOf(layout_);
    const float sliderMin = 80.0f * s, sliderRoom = inner - brushW - moreW - 3.0f * gap - (space ? showW + gap : 0.0f);
    if (sliderRoom - 2.0f * sliderMin > p27_.barRoom + 0.5f) p27_.barFull = false; // (turned to a wider screen: there is room again)
    p27_.barRoom = sliderRoom - 2.0f * sliderMin;
    const float slider = std::clamp((sliderRoom - barSlotsWidth2027(slots)) * 0.5f, sliderMin, 180.0f * s);

    ImGuiStyle& st = ImGui::GetStyle();
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(pad, pad));
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(st.FramePadding.x, std::max(st.FramePadding.y, (rowH - ImGui::GetFontSize()) * 0.5f)));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(gap, gap));

    bool slotMenu = false;
    ImGui::SetNextWindowPos(pos);
    ImGui::SetNextWindowSize(ImVec2(w, h));
    if (ImGui::Begin("##bar2027", nullptr, kBarFlags | ImGuiWindowFlags_NoScrollbar)) {
        ui::KeepUnderFloatingWindows();
        ImDrawList* dl = ImGui::GetWindowDrawList();
        ui2027::glass(dl, pos, ImVec2(pos.x + w, pos.y + h), 12.0f * s, s, uiPrefs_.preview2027Solid, uiPrefs_.preview2027Light, glassBlurTexture());
        float x = pos.x + pad;
        const float y = pos.y + pad;
        ImGui::SetCursorScreenPos(ImVec2(x, y));
        if (barButton("Brush##bar2027.brush", "", ImVec2(brushW, rowH), p27_.barTray == 1, s)) p27_.barTray = p27_.barTray == 1 ? 0 : 1;
        {
            const float th = rowH - 8.0f * s;
            if (ImTextureID tex = brushThumbnail(int(brush_)))
                dl->AddImageRounded(tex, ImVec2(x + 4.0f * s, y + 4.0f * s), ImVec2(x + 4.0f * s + th, y + 4.0f * s + th), ImVec2(0, 0), ImVec2(1, 1), IM_COL32_WHITE, 6.0f * s);
            dl->PushClipRect(ImVec2(x, y), ImVec2(x + brushW - 4.0f * s, y + rowH), true);
            ImFont* lf = fontSmall_ ? fontSmall_ : ImGui::GetFont();
            dl->AddText(lf, lf->FontSize, ImVec2(x + th + 10.0f * s, y + 6.0f * s), theme::u32(theme::textDim), tr("Brush"));
            dl->AddText(lf, lf->FontSize, ImVec2(x + th + 10.0f * s, y + rowH - lf->FontSize - 6.0f * s), theme::u32(theme::textBright), tr(brushLabel(brush_)));
            dl->PopClipRect();
        }
        x += brushW + gap;
        ImGui::SetCursorScreenPos(ImVec2(x, y));
        ImGui::SetNextItemWidth(slider);
        drawSizeSlider("##bar2027.size", "Stroke Dock", "Brush radius in screen pixels (0.5 to 800). [ and ] change it by 10 percent. Drag, or Ctrl+click to type.", false);
        x += slider + gap;
        ImGui::SetCursorScreenPos(ImVec2(x, y));
        ImGui::SetNextItemWidth(slider);
        drawZIntensitySlider("##bar2027.strength");
        x += slider + gap;

        const float moreX = pos.x + w - pad - moreW;
        const float slotsEnd = moreX - gap - (space ? showW + gap : 0.0f);
        p27_.barHidden = 0;
        for (const std::string& id : slots) {
            const BarItem* item = barItem(id);
            if (!item) continue;
            if (x + item->width * s > slotsEnd + 0.5f) { // (a narrower screen than it was added on: More says the bar is full)
                ++p27_.barHidden;
                continue;
            }
            ImGui::SetCursorScreenPos(ImVec2(x, y));
            drawBarControl2027(id, rowH);
            if (ImGui::IsMouseHoveringRect(ImVec2(x, y), ImVec2(x + item->width * s, y + rowH)) && ImGui::IsMouseReleased(ImGuiMouseButton_Right)) {
                p27_.barMenuSlot = id;
                slotMenu = true;
            }
            x += item->width * s + gap;
        }
        if (space) {
            ImGui::SetCursorScreenPos(ImVec2(moreX - gap - showW, y));
            if (barButton("##bar2027.showpanels", tr("Show panels"), ImVec2(showW, rowH), false, s)) setFocusMode(false);
        }
        ImGui::SetCursorScreenPos(ImVec2(moreX, y));
        if (barButton("More##bar2027.more", tr("More"), ImVec2(moreW, rowH), p27_.barTray == 2, s)) p27_.barTray = p27_.barTray == 2 ? 0 : 2;

        if (slotMenu) ImGui::OpenPopup("##bar2027.menu");
        if (ImGui::BeginPopup("##bar2027.menu")) {
            std::vector<std::string> v = barSlotsOf(layout_);
            const auto it = std::find(v.begin(), v.end(), p27_.barMenuSlot);
            const int at = it == v.end() ? -1 : int(it - v.begin());
            const ImVec2 row(220.0f * s, rowH);
            if (ImGui::Selectable(tr("Remove from bar"), false, 0, row)) toggleBarSlot2027(p27_.barMenuSlot);
            if (ImGui::Selectable(tr("Move left"), false, at > 0 ? 0 : ImGuiSelectableFlags_Disabled, row)) {
                std::swap(v[size_t(at)], v[size_t(at - 1)]);
                layout_.barSlots = v;
            }
            if (ImGui::Selectable(tr("Move right"), false, at >= 0 && at + 1 < int(v.size()) ? 0 : ImGuiSelectableFlags_Disabled, row)) {
                std::swap(v[size_t(at)], v[size_t(at + 1)]);
                layout_.barSlots = v;
            }
            if (ImGui::Selectable(tr("Reset bar"), false, 0, row)) layout_.barSlots.clear();
            ImGui::EndPopup();
        }
    }
    ImGui::End();

    if (p27_.barTray != 0) {
        const bool brushes = p27_.barTray == 1;
        const float trayW = brushes ? std::min(w, 620.0f * s) : w;
        const ImVec2 at(brushes ? pos.x : pos.x + w - trayW, pos.y - 8.0f * s);
        ImGui::SetNextWindowPos(at, ImGuiCond_Always, ImVec2(0.0f, 1.0f));
        ImGui::SetNextWindowSizeConstraints(ImVec2(trayW, 0.0f), ImVec2(trayW, std::max(2.0f * rowH, pos.y - canvas.y - 16.0f * s)));
        if (ImGui::Begin(brushes ? "##bar2027.brushtray" : "##bar2027.moretray", nullptr, kBarFlags | ImGuiWindowFlags_AlwaysAutoResize)) {
            ui::KeepUnderFloatingWindows();
            ImDrawList* dl = ImGui::GetWindowDrawList();
            const ImVec2 wp = ImGui::GetWindowPos(), ws = ImGui::GetWindowSize();
            ui2027::glass(dl, wp, ImVec2(wp.x + ws.x, wp.y + ws.y), 12.0f * s, s, uiPrefs_.preview2027Solid, uiPrefs_.preview2027Light, glassBlurTexture());
            const auto fam = ui2027::familyOf(brush_);
            // Header: what this tray holds, and the labelled "Keep open".
            const float keepW = ImGui::CalcTextSize(tr("Keep open")).x + 46.0f * s;
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted(brushes ? tr(ui2027::familyName(fam)) : tr("More"));
            if (!brushes && (p27_.barFull || p27_.barHidden > 0)) {
                ImGui::SameLine(0.0f, 2.0f * gap);
                ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(theme::u32(theme::accent)), "%s", tr("Bar is full, remove one first"));
            }
            ImGui::SameLine(ImGui::GetWindowWidth() - pad - keepW);
            if (barButton("##bar2027.keep", "", ImVec2(keepW, rowH), p27_.barKeepOpen, s)) p27_.barKeepOpen = !p27_.barKeepOpen;
            {
                const ImVec2 a = ImGui::GetItemRectMin();
                const ImVec2 b0(a.x + 8.0f * s, a.y + rowH * 0.5f - 9.0f * s), b1(b0.x + 18.0f * s, b0.y + 18.0f * s);
                if (p27_.barKeepOpen) {
                    dl->AddRectFilled(b0, b1, theme::u32(theme::accent), 4.0f * s);
                    const ImVec2 tick[3] = {ImVec2(b0.x + 4.0f * s, b0.y + 9.0f * s), ImVec2(b0.x + 8.0f * s, b0.y + 13.0f * s), ImVec2(b0.x + 14.0f * s, b0.y + 5.0f * s)};
                    dl->AddPolyline(tick, 3, theme::u32(theme::textBright), 0, 2.0f * s);
                } else
                    dl->AddRect(b0, b1, theme::u32(theme::textDim), 4.0f * s, 0, 1.5f * s);
                dl->AddText(ImVec2(a.x + 34.0f * s, a.y + (rowH - ImGui::GetFontSize()) * 0.5f), theme::u32(theme::text), tr("Keep open"));
            }
            if (brushes) {
                const float small = fontSmall_ ? fontSmall_->FontSize : 12.0f * s;
                const float brushTile = 68.0f * s, tileH = 50.0f * s + small + 4.0f * s;
                const float left = ImGui::GetCursorScreenPos().x, right = wp.x + ws.x - pad;
                float x = left, y = ImGui::GetCursorScreenPos().y;
                auto place = [&](float width) {
                    if (x > left && x + width > right) {
                        x = left;
                        y += tileH + gap;
                    }
                    ImGui::SetCursorScreenPos(ImVec2(x, y));
                    x += width + gap;
                };
                bool picked = false;
                const ui2027::FamilyBrushes list = ui2027::familyBrushes(fam);
                for (int i = 0; i < list.count; ++i) {
                    place(brushTile);
                    picked = drawDockBrush2027(dl, i, *(list.begin() + i), brushTile, tileH) || picked;
                }
                place(brushTile);
                drawDockLibrary2027(dl, brushTile, tileH);
                std::vector<BrushType> recent;
                for (const BrushType bt : p27_.barRecent)
                    if (std::find(list.begin(), list.end(), bt) == list.end() && recent.size() < 5) recent.push_back(bt);
                if (!recent.empty()) {
                    x = left;
                    y += tileH + gap;
                    ImGui::SetCursorScreenPos(ImVec2(x, y));
                    ImGui::TextDisabled("%s", tr("Recent"));
                    y = ImGui::GetCursorScreenPos().y;
                    ImGui::PushID("recent");
                    for (size_t i = 0; i < recent.size(); ++i) {
                        place(brushTile);
                        picked = drawDockBrush2027(dl, int(i), recent[i], brushTile, tileH) || picked;
                    }
                    ImGui::PopID();
                }
                if (picked && !p27_.barKeepOpen) p27_.barTray = 0;
            } else {
                const std::vector<std::string> slots = barSlotsOf(layout_);
                // Groups (a small label over each) stand side by side where they fit: sideways that is two rows, so the model's middle stays in sight.
                const float left = ImGui::GetCursorScreenPos().x, right = wp.x + ws.x - pad;
                const float labelH = ImGui::GetFontSize() + 4.0f * s;
                float x = left, y = ImGui::GetCursorScreenPos().y;
                const char* group = "";
                auto trayWidth = [&](const BarItem& it) { return std::string(it.id) == "falloff" ? 220.0f * s : it.width * s; };
                for (const BarItem& item : kItems) {
                    const float iw = trayWidth(item), cell = iw + rowH + gap;
                    if (std::string(group) != item.group) {
                        float groupW = 0.0f;
                        for (const BarItem& other : kItems)
                            if (std::string(other.group) == item.group) groupW += trayWidth(other) + rowH + gap;
                        if (*group) x += 2.0f * gap;
                        if (*group && x + groupW - gap > right) {
                            x = left;
                            y += labelH + rowH + gap;
                        }
                        group = item.group;
                        dl->AddText(ImVec2(x, y), theme::u32(theme::textDim), tr(group));
                    } else if (x + iw + rowH > right) {
                        x = left;
                        y += rowH + gap;
                    }
                    const float itemY = y + labelH;
                    ImGui::SetCursorScreenPos(ImVec2(x, itemY));
                    ImGui::PushID("tray");
                    drawBarControl2027(item.id, rowH, iw);
                    ImGui::PopID();
                    ImGui::SetCursorScreenPos(ImVec2(x + iw, itemY));
                    const bool on = std::find(slots.begin(), slots.end(), item.id) != slots.end();
                    ImGui::InvisibleButton((std::string("##barstar.") + item.id).c_str(), ImVec2(rowH, rowH));
                    star(dl, ImVec2(x + iw + rowH * 0.5f, itemY + rowH * 0.5f), 7.0f * s, on, theme::u32(on ? theme::accent : ImGui::IsItemHovered() ? theme::textHover : theme::textDim));
                    ui::DelayedTooltip(on ? tr("Remove from bar") : tr("Add to the bar"));
                    if (ImGui::IsItemDeactivated() && ImGui::IsItemHovered()) toggleBarSlot2027(item.id);
                    x += cell;
                }
                ImGui::SetCursorScreenPos(ImVec2(left, y));
                ImGui::Dummy(ImVec2(1.0f, labelH + rowH));
            }
            p27_.barTrayH = ImGui::GetWindowHeight();
        }
        ImGui::End();
        // It closes on a press outside (the stroke goes on to the model: a tray swallows nothing) and on Esc / Back.
        if (!ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopup)) {
            const ImVec2 m = ImGui::GetIO().MousePos;
            const CanvasRect tray{brushes ? pos.x : pos.x + w - trayW, pos.y - 8.0f * s - p27_.barTrayH, trayW, p27_.barTrayH};
            auto in = [&](const CanvasRect& r) { return m.x >= r.x && m.x < r.x + r.w && m.y >= r.y && m.y < r.y + r.h; };
            if (!p27_.barKeepOpen && ImGui::IsMouseClicked(ImGuiMouseButton_Left) && !in(tray) && !in(p27_.dock)) p27_.barTray = 0;
            if (ImGui::IsKeyPressed(ImGuiKey_Escape, false)) p27_.barTray = 0;
        }
        redrawIn(0.0);
    }
    if (p27_.barTray == 0) p27_.barFull = false;
    ImGui::PopStyleVar(3);
}

} // namespace sf
