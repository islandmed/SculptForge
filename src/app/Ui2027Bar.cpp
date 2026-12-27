// The 2027 calm layout's bar. One idea: the bar is yours. ONE row that never changes height or place (Brush, Size, Intensity, your own
// controls, More), with one tray above it at a time: Brush holds only brushes, More holds only settings, each with a star that puts it in
// the bar. A tray is a plain window, not a pop-up: the stroke that closes it still sculpts.

#include "app/App.h"
#include <IconsLucide.h>
#include "app/I18n.h"
#include "app/Pickers.h"
#include "app/PrimitiveIcons.h"
#include "app/Shell.h"
#include "app/Theme.h"
#include "app/ToolFamilies.h"
#include "app/Ui.h"
#include "app/Ui2027Parts.h"
#include "app/UiLayout.h"
#include <imgui_internal.h>
#include <algorithm>
#include <cmath>
#include <cstdio>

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
    // (chet9999, 12-21: Dynamic was out of sight in this layout. A tile beside Stroke, so the rows keep their count; Detail shows while it is on.)
    {"stroke", "Stroke", 46}, {"dynamic", "Stroke", 52}, {"detail", "Stroke", 120}, {"roll", "Stroke", 96}, {"addsub", "Stroke", 92},
    {"sym_x", "Symmetry", 44}, {"sym_y", "Symmetry", 44}, {"sym_z", "Symmetry", 44}, {"sym_r", "Symmetry", 44},
    {"falloff", "Falloff", 112}, {"curve", "Falloff", 48},
    {"alpha", "Surface", 46}, {"material", "Surface", 46},
};

const BarItem* barItem(const std::string& id) {
    for (const BarItem& it : kItems)
        if (id == it.id) return &it;
    return nullptr;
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

// The member's list, else the defaults as far as they fit this screen (the rest are in More). ("none": every control was taken off.)
std::vector<std::string> App::barSlots2027() const {
    std::vector<std::string> out;
    if (layout_.barSlots.empty()) {
        float w = 0.0f;
        for (const char* id : {"addsub", "sym_x"}) {
            w += (barItem(id)->width + 8.0f) * uiScale_;
            if (p27_.barRoom > 0.0f && w > p27_.barRoom) break;
            out.push_back(id);
        }
        return out;
    }
    for (const std::string& id : layout_.barSlots)
        if (barItem(id)) out.push_back(id);
    return out;
}

float App::barSlotsWidth2027(const std::vector<std::string>& slots) const {
    float w = 0.0f;
    for (const std::string& id : slots)
        if (const BarItem* item = barItem(id)) w += (item->width + 8.0f) * uiScale_; // (with the gap behind it)
    return w;
}

void App::toggleBarSlot2027(const std::string& id) {
    std::vector<std::string> v = barSlots2027();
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

// A finger or the pen held still on a slot opens the slot's menu, whatever its control would do with the press: no click, no picker,
// no changed value. True once, as it lifts. A press that moves is a drag (a slider's, or the slot's own along the bar).
bool App::holdBarSlot2027(const std::string& id, ImVec2 a, ImVec2 b) {
    const ImGuiIO& io = ImGui::GetIO();
    const float s = uiScale_;
    const bool value = id == "falloff" || id == "curve" || id == "detail"; // (these keep the press, so a late drag still drags)
    if (io.MouseClicked[0] && ui::PointerIsFingerOrPen() && ImGui::IsMouseHoveringRect(a, b) &&
        ImGui::IsWindowHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem)) {
        p27_.holdSlot = id;
        p27_.holdArmed = false;
    }
    if (p27_.holdSlot != id) return false;
    if (!io.MouseDown[0]) {
        p27_.holdSlot.clear();
        if (!p27_.holdArmed) return false; // a tap
        if (value) {
            focalShift_ = p27_.holdFocal;
            doc_.sculptor.dyntopo.detail = p27_.holdDetail;
        }
        return true;
    }
    const float dx = io.MousePos.x - io.MouseClickedPos[0].x, dy = io.MousePos.y - io.MouseClickedPos[0].y;
    if (dx * dx + dy * dy > 64.0f * s * s) {
        p27_.holdSlot.clear();
        return false;
    }
    if (!p27_.holdArmed && ImGui::GetTime() - io.MouseClickedTime[0] >= 0.5) {
        p27_.holdArmed = true;
        if (!value) ImGui::ClearActiveID(); // (the control does not fire as the finger lifts)
    }
    if (p27_.holdArmed)
        ImGui::GetForegroundDrawList()->AddRect(ImVec2(a.x - 2.0f * s, a.y - 2.0f * s), ImVec2(b.x + 2.0f * s, b.y + 2.0f * s),
                                                theme::u32(theme::accent), 6.0f * s, 0, 2.0f * s);
    redrawIn(0.0); // (the finger is still: nothing else would draw the next frame)
    return false;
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
    else if (id == "dynamic") drawDynamicTile("##bar.dynamic", ImVec2(w, height));
    else if (id == "detail") {
        ImGui::SetNextItemWidth(w);
        drawDetailSlider("##bar.detail");
    }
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

// The first start's hint line hides while a stroke is in hand; the bar stays where it is (and for two frames after, until the line is back).
float App::barReserve2027(const CanvasRect& canvas) {
    if (doc_.sculptor.strokeActive()) p27_.barHold = ImGui::GetFrameCount() + 2;
    const float was = p27_.barReserve;
    if (ImGui::GetFrameCount() > p27_.barHold) p27_.barReserve = ui2027::firstStartReserve(canvas);
    if (p27_.barReserve != was) redrawIn(0.0); // (the hint line just came or went, its first frame at no real place yet: an idle app draws the next)
    return p27_.barReserve;
}

void App::drawBar2027(const CanvasRect& canvas, CanvasRect& dockOut) {
    const float s = uiScale_;
    // A short screen with a finger (a mini on its side): a narrower, slimmer bar, so the model keeps two thirds of the screen.
    const bool low = touchLayout() && !phone2027() && canvas.w > canvas.h && canvas.h < 560.0f * s;
    // A narrow tablet view (a mini held upright, its Tool panel open or not): the brush is its picture alone, so X symmetry and one slot
    // of the member's own fit. By width alone: an open panel below makes the view wider than it is tall.
    const bool narrow = touchLayout() && !phone2027() && canvas.w < 600.0f * s;
    const float margin = (narrow ? 8.0f : 12.0f) * s, pad = (low ? 4.0f : 6.0f) * s;
    float gap = 8.0f * s;
    const float rowH = std::max(phone2027() ? 48.0f * fingerScale() : 44.0f * s, ImGui::GetFrameHeight()); // (a phone: 48 dp)
    // (a very small phone gives up the side margins before anything, and is never wider than the view)
    const float inner = std::min(canvas.w - 2.0f * pad, std::max(300.0f * s, std::min(canvas.w - 2.0f * margin, (low ? 540.0f : 720.0f) * s) - 2.0f * pad));
    const float w = inner + 2.0f * pad, h = rowH + 2.0f * pad;
    // (a phone's canvas already ends above the first start's notes)
    const float bottom = canvas.y + canvas.h - (phone2027() ? margin : std::max(margin, barReserve2027(canvas) + 6.0f * s));
    const ImVec2 pos(canvas.x + (canvas.w - w) * 0.5f, bottom - h);
    p27_.dock = {pos.x, pos.y, w, h};
    p27_.dockRows = 1;
    p27_.dockT = 1.0f; // (the bar never folds to a pill)
    p27_.pillT = 0.0f;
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
    const bool phone = phone2027(), tiny = inner < 420.0f * s; // (a phone held upright: the brush is its picture alone)
    const bool picture = tiny || narrow;
    const Action* drawTool = actions_.find("tool.draw");
    const bool done = phone && drawTool && drawTool->checked && !drawTool->checked(); // Move / Scale / Rotate holds the pointer: the way out
    float brushW = picture ? 48.0f * s : std::clamp(inner * 0.15f, 112.0f * s, 140.0f * s);
    float moreW = std::max(60.0f * s, ImGui::CalcTextSize(tr("More")).x + 24.0f * s);
    const float showW = space ? ImGui::CalcTextSize(tr("Show panels")).x + 24.0f * s : 0.0f;
    // Size and Intensity take what the slots leave, down to their smallest; a tray opening changes none of this.
    const std::vector<std::string> slots = barSlots2027();
    float sliderMin = (tiny ? 64.0f : narrow ? 72.0f : 80.0f) * s;
    float sliderRoom = inner - brushW - moreW - 3.0f * gap - (space ? showW + gap : 0.0f);
    if (sliderRoom < 2.0f * sliderMin) { // narrower than any of that: every part its least
        gap = 4.0f * s;
        brushW = done ? ImGui::CalcTextSize(tr("Done")).x + 12.0f * s : (phone2027() ? 48.0f : 44.0f) * s;
        moreW = std::max((phone2027() ? 48.0f : 44.0f) * s, ImGui::CalcTextSize(tr("More")).x + 12.0f * s);
        sliderMin = 44.0f * s;
        sliderRoom = inner - brushW - moreW - 3.0f * gap - (space ? showW + gap : 0.0f);
    }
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
        if (done) {
            if (barButton("##phone2027.done", tr("Done"), ImVec2(brushW, rowH), true, s) && drawTool->run) drawTool->run();
        } else if (barButton("Brush##bar2027.brush", "", ImVec2(brushW, rowH), p27_.barTray == 1, s))
            phone2027() ? void(p27_.barPhoneTools = true) : void(p27_.barTray = p27_.barTray == 1 ? 0 : 1);
        if (!done) {
            const float th = rowH - 8.0f * s;
            if (ImTextureID tex = brushThumbnail(int(brush_)))
                dl->AddImageRounded(tex, ImVec2(x + 4.0f * s, y + 4.0f * s), ImVec2(x + 4.0f * s + th, y + 4.0f * s + th), ImVec2(0, 0), ImVec2(1, 1), IM_COL32_WHITE, 6.0f * s);
            else if (picture) // (its picture not rendered yet: never an empty button)
                dl->AddText(ImVec2(x + (brushW - ImGui::CalcTextSize(ICON_LC_BRUSH).x) * 0.5f, y + (rowH - ImGui::GetFontSize()) * 0.5f), theme::u32(theme::textDim), ICON_LC_BRUSH);
            dl->PushClipRect(ImVec2(x, y), ImVec2(x + brushW - 4.0f * s, y + rowH), true);
            ImFont* lf = fontSmall_ ? fontSmall_ : ImGui::GetFont();
            if (!picture) dl->AddText(lf, lf->FontSize, ImVec2(x + th + 10.0f * s, y + 6.0f * s), theme::u32(theme::textDim), tr("Brush"));
            const char* name = tr(brushLabel(brush_)); // (a long name is drawn a little smaller rather than cut)
            const float nameW = lf->CalcTextSizeA(lf->FontSize, FLT_MAX, 0.0f, name).x, avail = brushW - th - 14.0f * s;
            const float nameSize = lf->FontSize * std::clamp(avail / std::max(nameW, 1.0f), 0.78f, 1.0f);
            if (!picture) dl->AddText(lf, nameSize, ImVec2(x + th + 10.0f * s, y + rowH - nameSize - 6.0f * s), theme::u32(theme::textBright), name);
            dl->PopClipRect();
        }
        x += brushW + gap;
        ImGui::SetCursorScreenPos(ImVec2(x, y));
        // (a slider too narrow for its word shows the value alone; the bubble over a dragging finger names it)
        char word[96];
        std::snprintf(word, sizeof word, tr("Size %.0f px"), double(radiusPx_));
        p27_.barShortSize = ImGui::CalcTextSize(word).x > slider - 8.0f * s;
        std::snprintf(word, sizeof word, "%s 100", tr(heldIntensityName().c_str()));
        p27_.barShortStrength = ImGui::CalcTextSize(word).x > slider - 8.0f * s;
        ImGui::SetNextItemWidth(slider);
        if (phone2027()) drawPhoneValue("##bar2027.size", slider, rowH, true);
        else drawSizeSlider("##bar2027.size", "Bar", "Brush radius in screen pixels (0.5 to 800). [ and ] change it by 10 percent. Drag, or Ctrl+click to type.", false);
        // Under a finger the slider hides its own number: while it drags, the value stands above it.
        auto bubble = [&](float left, const std::string& text) {
            ++p27_.barBubbles;
            ImFont* f = fontBold_ ? fontBold_ : ImGui::GetFont();
            const float px = f->FontSize * 1.25f;
            const ImVec2 ts = f->CalcTextSizeA(px, FLT_MAX, 0.0f, text.c_str()), half(ts.x * 0.5f + 14.0f * s, ts.y * 0.5f + 8.0f * s);
            const float cx = std::clamp(ImGui::GetIO().MousePos.x, left + half.x, left + std::max(half.x, slider - half.x)), cy = pos.y - 14.0f * s - half.y;
            ImDrawList* fg = ImGui::GetForegroundDrawList();
            fg->AddRectFilled(ImVec2(cx - half.x, cy - half.y), ImVec2(cx + half.x, cy + half.y), theme::u32(theme::panelBg), 10.0f * s);
            fg->AddRect(ImVec2(cx - half.x, cy - half.y), ImVec2(cx + half.x, cy + half.y), theme::u32(theme::accent), 10.0f * s, 0, 1.5f * s);
            fg->AddText(f, px, ImVec2(cx - ts.x * 0.5f, cy - ts.y * 0.5f), theme::u32(theme::textBright), text.c_str());
        };
        if (touchLayout() && ImGui::IsItemActive()) {
            char value[96];
            std::snprintf(value, sizeof value, tr(radiusPx_ < 10.0f ? "Size %.1f px" : "Size %.0f px"), double(radiusPx_));
            bubble(x, value);
        }
        x += slider + gap;
        ImGui::SetCursorScreenPos(ImVec2(x, y));
        ImGui::SetNextItemWidth(slider);
        if (phone2027()) drawPhoneValue("##bar2027.strength", slider, rowH, false);
        else drawZIntensitySlider("##bar2027.strength");
        p27_.barShortSize = p27_.barShortStrength = false;
        if (touchLayout() && ImGui::IsItemActive()) {
            char value[96];
            std::snprintf(value, sizeof value, "%s %.0f", tr(heldIntensityName().c_str()), double(heldIntensity() * 100.0f));
            bubble(x, value);
        }
        x += slider + gap;

        const float moreX = pos.x + w - pad - moreW;
        const float slotsEnd = moreX - gap - (space ? showW + gap : 0.0f);
        p27_.barHidden = 0;
        std::vector<std::pair<std::string, float>> drawn; // each slot drawn and its left edge
        const ImGuiIO& touch = ImGui::GetIO();
        if (!touch.MouseDown[0] && !touch.MouseReleased[0]) { // (what a hold on a slider puts back)
            p27_.holdFocal = focalShift_;
            p27_.holdDetail = doc_.sculptor.dyntopo.detail;
        }
        for (const std::string& id : slots) {
            const BarItem* item = barItem(id);
            if (!item) continue;
            if (x + item->width * s > slotsEnd + 0.5f) { // (a narrower screen than it was added on: More says the bar is full)
                ++p27_.barHidden;
                continue;
            }
            ImGui::SetCursorScreenPos(ImVec2(x, y));
            const ImVec2 slotMin(x, y), slotMax(x + item->width * s, y + rowH);
            ui::SetTouchPinOff(true); // (in the bar a hold and a right-click are the slot's)
            drawBarControl2027(id, rowH);
            ui::SetTouchPinOff(false);
            drawn.emplace_back(id, x);
            const bool held = holdBarSlot2027(id, slotMin, slotMax);
            if (held || (ImGui::IsMouseHoveringRect(slotMin, slotMax) && ImGui::IsMouseReleased(ImGuiMouseButton_Right))) {
                p27_.barMenuSlot = id;
                slotMenu = true;
                p27_.barMenuX = held ? touch.MouseClickedPos[0].x : touch.MousePos.x;
            }
            x += item->width * s + gap;
        }
        // Drag a slot sideways to move it (the sliders keep their drag: move those from the slot's menu).
        const ImGuiIO& io = ImGui::GetIO();
        if (p27_.barDrag.empty() && ImGui::IsMouseDragging(ImGuiMouseButton_Left, 14.0f * s)) {
            const ImVec2 from = io.MouseClickedPos[0], delta = ImGui::GetMouseDragDelta(ImGuiMouseButton_Left, 0.0f);
            for (const auto& [id, left] : drawn)
                if (id != "falloff" && id != "curve" && id != "detail" && std::abs(delta.x) > std::abs(delta.y) && from.x >= left - 1.0f &&
                    from.x < left + barItem(id)->width * s && from.y >= y - 1.0f && from.y < y + rowH && ImGui::IsWindowHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem)) {
                    p27_.barDrag = id;
                    ImGui::ClearActiveID(); // (the control under the finger does not fire)
                }
        }
        if (!p27_.barDrag.empty()) { // the line shows where it lands: before the first slot whose middle is past the pointer
            std::string before;
            float lineX = x - gap * 0.5f;
            for (const auto& [id, left] : drawn)
                if (id != p27_.barDrag && io.MousePos.x < left + barItem(id)->width * s * 0.5f) {
                    before = id;
                    lineX = left - gap * 0.5f;
                    break;
                }
            ImGui::GetForegroundDrawList()->AddLine(ImVec2(lineX, y), ImVec2(lineX, y + rowH), theme::u32(theme::accent), 3.0f * s);
            if (!ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
                std::vector<std::string> v = barSlots2027();
                v.erase(std::remove(v.begin(), v.end(), p27_.barDrag), v.end());
                v.insert(before.empty() ? v.end() : std::find(v.begin(), v.end(), before), p27_.barDrag);
                layout_.barSlots = v;
                p27_.barDrag.clear();
            }
        }
        if (space) {
            ImGui::SetCursorScreenPos(ImVec2(moreX - gap - showW, y));
            if (barButton("##bar2027.showpanels", tr("Show panels"), ImVec2(showW, rowH), false, s)) setFocusMode(false);
        }
        ImGui::SetCursorScreenPos(ImVec2(moreX, y));
        if (phone) { // (a phone's More is its sheet: it holds the transform tools, the Tool panel, History and the way back too)
            if (barButton("##phone2027.more_btn", tr("Menu"), ImVec2(moreW, rowH), false, s)) {
                p27_.barPhoneMore = true;
                p27_.barTray = 0;
            }
        } else if (barButton("More##bar2027.more", tr("More"), ImVec2(moreW, rowH), p27_.barTray == 2, s))
            p27_.barTray = p27_.barTray == 2 ? 0 : 2;

        if (slotMenu) ImGui::OpenPopup("##bar2027.menu");
        float menuW = 220.0f * s;
        for (const char* row : {"Remove from bar", "Move left", "Move right", "Reset bar"}) menuW = std::max(menuW, ImGui::CalcTextSize(tr(row)).x + 24.0f * s);
        const float screenW = ImGui::GetIO().DisplaySize.x, menuOuter = menuW + 2.0f * ImGui::GetStyle().WindowPadding.x;
        ImGui::SetNextWindowPos(ImVec2(std::clamp(p27_.barMenuX - menuOuter * 0.5f, 8.0f * s, std::max(8.0f * s, screenW - menuOuter - 8.0f * s)), pos.y - 6.0f * s),
                                ImGuiCond_Always, ImVec2(0.0f, 1.0f));
        p27_.barMenu = ImVec4(0, 0, 0, 0);
        if (ImGui::BeginPopup("##bar2027.menu")) {
            const ImVec2 menuAt = ImGui::GetWindowPos(), menuSize = ImGui::GetWindowSize();
            p27_.barMenu = ImVec4(menuAt.x, menuAt.y, menuSize.x, menuSize.y);
            std::vector<std::string> v = barSlots2027();
            const auto it = std::find(v.begin(), v.end(), p27_.barMenuSlot);
            const int at = it == v.end() ? -1 : int(it - v.begin());
            const ImVec2 row(menuW, rowH);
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
        // A tablet on its side has width to spare and no height: the tray widens past the bar, so it needs fewer rows.
        const bool sideways = touchLayout() && !phone2027() && canvas.w > canvas.h;
        const float trayW = sideways ? std::max(w, std::min(canvas.w - 2.0f * gap, 1060.0f * s)) : brushes ? std::min(w, 620.0f * s) : w;
        const float trayX = trayW > w ? canvas.x + (canvas.w - trayW) * 0.5f : brushes ? pos.x : pos.x + w - trayW;
        const ImVec2 at(trayX, pos.y - 8.0f * s);
        ImGui::SetNextWindowPos(at, ImGuiCond_Always, ImVec2(0.0f, 1.0f));
        // (on a tablet and a desktop it ends below the middle of the view, where the model is; a longer one scrolls)
        const float upTo = phone2027() ? canvas.y + 8.0f * s : canvas.y + canvas.h * 0.5f + 12.0f * s;
        ImGui::SetNextWindowSizeConstraints(ImVec2(trayW, 0.0f), ImVec2(trayW, std::max(3.0f * rowH, pos.y - 8.0f * s - upTo)));
        if (ImGui::Begin(brushes ? "##bar2027.brushtray" : "##bar2027.moretray", nullptr, kBarFlags | ImGuiWindowFlags_AlwaysAutoResize)) {
            ui::KeepUnderFloatingWindows();
            ImDrawList* dl = ImGui::GetWindowDrawList();
            const ImVec2 wp = ImGui::GetWindowPos(), ws = ImGui::GetWindowSize();
            ui2027::glass(dl, wp, ImVec2(wp.x + ws.x, wp.y + ws.y), 12.0f * s, s, uiPrefs_.preview2027Solid, uiPrefs_.preview2027Light, glassBlurTexture());
            const auto fam = ui2027::familyOf(brush_);
            const float keepW = ImGui::CalcTextSize(tr("Keep open")).x + 46.0f * s;
            auto keepOpen = [&](float x, float y) {
                ImGui::SetCursorScreenPos(ImVec2(x, y));
                if (barButton("##bar2027.keep", "", ImVec2(keepW, rowH), p27_.barKeepOpen, s)) p27_.barKeepOpen = !p27_.barKeepOpen;
                const ImVec2 a = ImGui::GetItemRectMin();
                const ImVec2 b0(a.x + 8.0f * s, a.y + rowH * 0.5f - 9.0f * s), b1(b0.x + 18.0f * s, b0.y + 18.0f * s);
                if (p27_.barKeepOpen) {
                    dl->AddRectFilled(b0, b1, theme::u32(theme::accent), 4.0f * s);
                    const ImVec2 tick[3] = {ImVec2(b0.x + 4.0f * s, b0.y + 9.0f * s), ImVec2(b0.x + 8.0f * s, b0.y + 13.0f * s), ImVec2(b0.x + 14.0f * s, b0.y + 5.0f * s)};
                    dl->AddPolyline(tick, 3, theme::u32(theme::textBright), 0, 2.0f * s);
                } else
                    dl->AddRect(b0, b1, theme::u32(theme::textDim), 4.0f * s, 0, 1.5f * s);
                dl->AddText(ImVec2(a.x + 34.0f * s, a.y + (rowH - ImGui::GetFontSize()) * 0.5f), theme::u32(theme::text), tr("Keep open"));
            };
            if (!brushes && (p27_.barFull || p27_.barHidden > 0)) { // a label standing on the tray's edge: it takes no height
                const char* text = tr("Bar is full, remove one first");
                const ImVec2 ts = ImGui::CalcTextSize(text), a(wp.x + pad, wp.y - ts.y - 10.0f * s), b(a.x + ts.x + 20.0f * s, wp.y - 2.0f * s);
                ImDrawList* fg = ImGui::GetForegroundDrawList();
                fg->AddRectFilled(a, b, theme::u32(theme::panelBg), 8.0f * s);
                fg->AddRect(a, b, theme::u32(theme::accent), 8.0f * s, 0, 1.5f * s);
                fg->AddText(ImVec2(a.x + 10.0f * s, a.y + 4.0f * s), theme::u32(theme::accent), text);
            }
            if (brushes) {
                const float small = fontSmall_ ? fontSmall_->FontSize : 12.0f * s;
                const float brushTile = 68.0f * s, tileH = 50.0f * s + small + 4.0f * s;
                const float edge = ImGui::GetCursorScreenPos().x, right = wp.x + ws.x - pad;
                const float labelW = std::max(ImGui::CalcTextSize(tr(ui2027::familyName(fam))).x, ImGui::CalcTextSize(tr("Recent")).x) + 12.0f * s;
                const float left = edge + labelW, textDrop = (tileH - ImGui::GetFontSize()) * 0.5f;
                float x = left, y = ImGui::GetCursorScreenPos().y;
                dl->AddText(ImVec2(edge, y + textDrop), theme::u32(theme::textDim), tr(ui2027::familyName(fam)));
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
                    const float inlineW = 2.0f * gap + ImGui::CalcTextSize(tr("Recent")).x + gap;
                    if (x + inlineW + float(recent.size()) * (brushTile + gap) - gap <= right) {
                        dl->AddText(ImVec2(x + 2.0f * gap, y + textDrop), theme::u32(theme::textDim), tr("Recent"));
                        x += inlineW;
                    } else {
                        x = left;
                        y += tileH + gap;
                        dl->AddText(ImVec2(edge, y + textDrop), theme::u32(theme::textDim), tr("Recent"));
                    }
                    ImGui::PushID("recent");
                    for (size_t i = 0; i < recent.size(); ++i) {
                        place(brushTile);
                        picked = drawDockBrush2027(dl, int(i), recent[i], brushTile, tileH) || picked;
                    }
                    ImGui::PopID();
                }
                // The Insert shapes, in sight (a finger has no other short way to them): a tap arms one.
                x = left;
                y += tileH + gap;
                dl->AddText(ImVec2(edge, y + textDrop), theme::u32(theme::textDim), tr("Insert"));
                for (const std::string& type : insertShapeTypes()) {
                    place(brushTile);
                    if (ImGui::InvisibleButton(("##bar2027.insert_" + type).c_str(), ImVec2(brushTile, tileH))) {
                        startInsertTile("shape:" + type);
                        picked = true;
                    }
                    const bool hv = ImGui::IsItemHovered(), on = insertType_ == type;
                    const ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
                    dl->AddRectFilled(a, b, theme::u32(on ? theme::toggleOn : hv ? theme::buttonHover : theme::toggleOff, on || hv ? 1.0f : 0.55f), 8.0f * s);
                    const float icon = 34.0f * s;
                    drawPrimitiveIcon(dl, ImVec2(a.x + (brushTile - icon) * 0.5f, a.y + 8.0f * s), icon, type, theme::u32(theme::text));
                    const std::string name = insertShapeLabel(type);
                    ImFont* lf = fontSmall_ ? fontSmall_ : ImGui::GetFont();
                    const ImVec2 ts = lf->CalcTextSizeA(lf->FontSize, FLT_MAX, 0.0f, tr(name.c_str()));
                    dl->PushClipRect(ImVec2(a.x + 2.0f * s, a.y), ImVec2(b.x - 2.0f * s, b.y), true);
                    dl->AddText(lf, lf->FontSize, ImVec2(a.x + std::max(2.0f * s, (brushTile - ts.x) * 0.5f), b.y - lf->FontSize - 3.0f * s),
                                theme::u32(theme::text), tr(name.c_str()));
                    dl->PopClipRect();
                }
                if (x + keepW > right) y += tileH + gap;
                keepOpen(right - keepW, y + std::max(0.0f, (tileH - rowH) * 0.5f));
                ImGui::SetCursorScreenPos(ImVec2(edge, y));
                ImGui::Dummy(ImVec2(1.0f, tileH));
                if (picked && !p27_.barKeepOpen) p27_.barTray = 0;
            } else {
                const std::vector<std::string> slots = barSlots2027();
                // Each group's small label stands beside its controls, not over them: the tray stays low, so the model's middle stays in sight.
                // Groups share a row where they fit.
                const float edge = ImGui::GetCursorScreenPos().x, right = wp.x + ws.x - pad;
                float labelW = 0.0f;
                for (const BarItem& item : kItems) labelW = std::max(labelW, ImGui::CalcTextSize(tr(item.group)).x + 12.0f * s);
                const float left = edge + labelW, textDrop = (rowH - ImGui::GetFontSize()) * 0.5f;
                float x = left, y = ImGui::GetCursorScreenPos().y;
                const char* group = "";
                auto trayWidth = [&](const BarItem& it) { return std::string(it.id) == "falloff" ? (sideways ? 100.0f : 220.0f) * s : it.width * s; };
                const bool dyn = doc_.sculptor.dyntopo.enabled;
                // Wide and low (a tablet on its side), Surface goes up beside Stroke: two rows, so even a small one keeps the model's middle in sight.
                const bool wide = sideways && trayW >= 780.0f * s;
                const std::vector<std::string> barNow = barSlots2027();
                const bool dynOnBar = std::find(barNow.begin(), barNow.end(), "dynamic") != barNow.end(); // (then its star stays, to take it off)
                std::vector<const BarItem*> order;
                for (const char* g : {"Stroke", wide ? "Surface" : "Symmetry", wide ? "Symmetry" : "Falloff", wide ? "Falloff" : "Surface"})
                    for (const BarItem& item : kItems)
                        if (std::string(item.group) == g && (dyn || std::string(item.id) != "detail") &&
                            !(wide && !dynOnBar && std::string(item.id) == "dynamic")) // (on its side the tool row above shows Dynamic, and two rows must hold the tray)
                            order.push_back(&item);
                const float firstY = y;
                float firstEnd = 0.0f; // where the first row's controls end (for the tail)
                int rows = 1;
                auto nextRow = [&] {
                    if (rows++ == 1) firstEnd = x;
                    y += rowH + gap;
                };
                for (const BarItem* it : order) {
                    const BarItem& item = *it;
                    const float iw = trayWidth(item), cell = iw + rowH; // (the star's own margin is the space to the next control)
                    if (std::string(group) != item.group) {
                        float groupW = 0.0f;
                        for (const BarItem& other : kItems)
                            if (std::string(other.group) == item.group) groupW += trayWidth(other) + rowH;
                        const float inlineW = gap + ImGui::CalcTextSize(tr(item.group)).x + gap;
                        if (*group && x + inlineW + groupW <= right) {
                            dl->AddText(ImVec2(x + gap, y + textDrop), theme::u32(theme::textDim), tr(item.group));
                            x += inlineW;
                        } else {
                            if (*group) nextRow();
                            x = left;
                            dl->AddText(ImVec2(edge, y + textDrop), theme::u32(theme::textDim), tr(item.group));
                        }
                        group = item.group;
                    } else if (x + iw + rowH > right) {
                        nextRow();
                        x = left;
                    }
                    const float itemY = y;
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
                const float spaceW = moreSpace2027() ? 0.0f : ImGui::CalcTextSize(tr("More space")).x + 20.0f * s; // (a tablet has no Shift+Tab)
                const float tailW = keepW + (spaceW > 0.0f ? spaceW + gap : 0.0f);
                if (rows == 1) firstEnd = x;
                // Two full rows leave no line for the tail: then each row ends with one of them. Else the last row's end, the first
                // row's, or a row of its own.
                if (spaceW > 0.0f && rows == 2 && x + tailW > right && firstEnd + keepW <= right && x + spaceW <= right) {
                    ImGui::SetCursorScreenPos(ImVec2(right - spaceW, y));
                    if (barButton("##dock2027.space", tr("More space"), ImVec2(spaceW, rowH), false, s)) {
                        p27_.barTray = 0;
                        setFocusMode(true);
                    }
                    keepOpen(right - keepW, firstY);
                } else {
                    float tailY = y;
                    if (x + tailW > right) {
                        if (firstEnd + tailW <= right) tailY = firstY;
                        else tailY = y += rowH + gap;
                    }
                    if (spaceW > 0.0f) {
                        ImGui::SetCursorScreenPos(ImVec2(right - tailW, tailY));
                        if (barButton("##dock2027.space", tr("More space"), ImVec2(spaceW, rowH), false, s)) {
                            p27_.barTray = 0;
                            setFocusMode(true);
                        }
                    }
                    keepOpen(right - keepW, tailY);
                }
                ImGui::SetCursorScreenPos(ImVec2(edge, y));
                ImGui::Dummy(ImVec2(1.0f, rowH));
            }
            const float trayH = ImGui::GetWindowHeight();
            if (trayH != p27_.barTrayH || p27_.barTray != p27_.barTrayShown) p27_.barTrayFrames = 0;
            p27_.barTrayH = trayH, p27_.barTrayShown = p27_.barTray;
        }
        ImGui::End();
        // It closes on a press outside (the stroke goes on to the model: a tray swallows nothing) and on Esc / Back.
        if (!ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopup)) {
            const ImVec2 m = ImGui::GetIO().MousePos;
            const CanvasRect tray{trayX, pos.y - 8.0f * s - p27_.barTrayH, trayW, p27_.barTrayH};
            auto in = [&](const CanvasRect& r) { return m.x >= r.x && m.x < r.x + r.w && m.y >= r.y && m.y < r.y + r.h; };
            if (!p27_.barKeepOpen && ImGui::IsMouseClicked(ImGuiMouseButton_Left) && !in(tray) && !in(p27_.dock)) p27_.barTray = 0;
            if (ImGui::IsKeyPressed(ImGuiKey_Escape, false)) p27_.barTray = 0;
        }
        // A new tray is hidden while it sizes itself, so it asks for its frames until it has settled, then the app rests.
        // (closed this frame: one more, to take it off)
        if (p27_.barTray == 0 || p27_.barTrayFrames < 4) redrawIn(0.0), ++p27_.barTrayFrames, ++p27_.barTrayAsked;
    }
    if (p27_.barTray == 0) p27_.barFull = false, p27_.barTrayFrames = 0;
    ImGui::PopStyleVar(3);
}

} // namespace sf
