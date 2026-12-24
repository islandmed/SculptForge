// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Precision work, the app side of core/Precision.h: Steady Stroke with every stroke type (and its catch-up on
// release), World Size (Size kept in model units, shown in the Units preference), the precision drag (Shift+Alt mid-stroke),
// the size readout by the brush, and each brush's own pressure curve (Brush Lab, Preferences > Tablet).
#include "app/App.h"

#include "app/Theme.h"
#include "app/Ui.h"
#include "core/Units.h"

#include <imgui_internal.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace sf {

// Shift+Alt, the keyboard's own (not a style's mapping): free mid-stroke in every input style. At the press it
// stays what it was (select and frame a Part; Blender: Alt+left navigates), so it is held once drawing.
bool App::precisionHeld() const {
    const SDL_Keymod keys = SDL_GetModState();
    return (keys & SDL_KMOD_SHIFT) && (keys & SDL_KMOD_ALT) && !(keys & (SDL_KMOD_CTRL | SDL_KMOD_GUI));
}

void App::steadyCatchUp() {
    if (!steadyOn() || !steadyCatchUp_ || drag_ != Drag::Stroke) return;
    if (glm::distance(lazyMouse_.point, steadyCursor_) < 0.5f) return;
    const float keep = lazyMouse_.radius;
    lazyMouse_.radius = 0.0f; // the string goes slack: the brush runs on to the pointer
    strokeTo(mouseX_, mouseY_);
    lazyMouse_.radius = keep;
}

// ---------------------------------------------------------------------------
// World Size and the Size readout
// ---------------------------------------------------------------------------

void App::syncWorldSize() {
    if (drag_ == Drag::Stroke || doc_.sculptor.strokeActive()) return; // a stroke keeps the size it began with
    RayHit hit;
    const CanvasRect c = canvasRect();
    const bool inCanvas = mouseX_ >= c.x && mouseY_ >= c.y && mouseX_ < c.x + c.w && mouseY_ < c.y + c.h;
    if (inCanvas && !doc_.bvhDirty && pick(mouseX_, mouseY_, hit)) { // (a stale tree is rebuilt at the next press: a tube point drag)
        cursorSurface_ = hit.position;
        haveCursorSurface_ = true;
    }
    // Off the model: at the surface point last under the cursor (so zooming there keeps the size), else the pivot.
    cursorWorldPerPx_ = partCamera().worldPerPixel(haveCursorSurface_ ? cursorSurface_ : partCamera().target, canvasHeight());
    const float wpp = cursorWorldPerPx_;
    if (!(wpp > 0.0f)) return;
    if (!worldSize_ || radiusPx_ != worldSyncedPx_ || worldRadius_ <= 0.0f) {
        worldRadius_ = radiusPx_ * wpp; // pixels set the size (a slider, a key, a brush switch)
    } else {
        radiusPx_ = clampDrawSize(worldRadius_ / wpp); // zoomed: the same size on the surface
    }
    worldSyncedPx_ = radiusPx_;
}

namespace {

std::filesystem::path utf8Path(const std::string& s) { return std::filesystem::path(std::u8string(s.begin(), s.end())); }

// "0.42 mm", "12.5 mm", "289 mm" (or cm, m, in).
std::string sizeText(float metres, const LengthUnit& unit) {
    const double v = double(metres) * unit.perMetre;
    char buf[32];
    std::snprintf(buf, sizeof buf, v < 1.0 ? "%.2f %s" : v < 100.0 ? "%.1f %s" : "%.0f %s", v, unit.id);
    return buf;
}

float shownRadius(float radiusPx, float worldRadius, bool worldSize, float wpp) {
    return worldSize && worldRadius > 0.0f ? worldRadius : radiusPx * wpp;
}

} // namespace

const LengthUnit& App::lengthUnit() const {
    const LengthUnit* u = findLengthUnit(uiPrefs_.lengthUnit);
    return u ? *u : millimetres();
}

std::string App::drawSizeLabel(bool world) const {
    std::string s = radiusPx_ < 10.0f ? "Size %.1f px" : "Size %.0f px";
    if (p27_.barShortSize) return radiusPx_ < 10.0f ? "%.1f px" : "%.0f px";
    if (world && showBrushMm() && cursorWorldPerPx_ > 0.0f) s += ", " + sizeText(shownRadius(radiusPx_, worldRadius_, worldSize_, cursorWorldPerPx_), lengthUnit());
    return s;
}

std::string App::drawSizeStatus() const {
    char buf[96];
    std::snprintf(buf, sizeof buf, radiusPx_ < 10.0f ? "Size %.1f px" : "Size %.0f px", double(radiusPx_));
    std::string s = buf;
    if (showBrushMm() && cursorWorldPerPx_ > 0.0f) s += " (" + sizeText(shownRadius(radiusPx_, worldRadius_, worldSize_, cursorWorldPerPx_), lengthUnit()) + ")";
    return s;
}

void App::drawSizeSlider(const char* id, const char* helpPath, const char* help, bool world) {
    ui::MenuToggleFor(&radiusPx_, "Show brush size in mm", &uiPrefs_.showBrushMm); // (right-click: the preference, ValueReset.h)
    ui::SliderInside(id, &radiusPx_, kMinDrawSizePx, kMaxDrawSizePx, drawSizeLabel(world).c_str(),
                    ImGuiSliderFlags_Logarithmic | ImGuiSliderFlags_AlwaysClamp); // (a typed number stays in 0.5-800)
    if (ImGui::IsItemActivated()) { // where the ring shows: the surface point last under the cursor, if still in view
        const CanvasRect c = canvasRect();
        ImVec2 at;
        if (!(haveCursorSurface_ && partProject(cursorSurface_, at) && c.contains(at.x, at.y)))
            at = ImVec2(c.x + c.w * 0.5f, c.y + c.h * 0.5f);
        sizeSliderRingAt_ = at;
    }
    if (ImGui::IsItemActive()) {
        sizeSliderHeld_ = true;
        sizeSliderRingUntil_ = ImGui::GetTime() + 0.5;
    }
    ui::HelpTextKey(*this, "Size", "ui.size_popup", help, helpPath);
    if (cursorWorldPerPx_ > 0.0f && !ImGui::GetIO().KeyCtrl && !ImGui::IsItemActive() &&
        ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal | ImGuiHoveredFlags_NoSharedDelay)) { // what the mm is (also when the shelf is too tight to print it)
        char px[32];
        std::snprintf(px, sizeof px, radiusPx_ < 10.0f ? "%.1f px" : "%.0f px", double(radiusPx_));
        char tip[320];
        std::snprintf(tip, sizeof tip, tr("%s on screen = %s on the model, at the point under the cursor (the model's own units; it changes as you zoom)."),
                      px, sizeText(shownRadius(radiusPx_, worldRadius_, worldSize_, cursorWorldPerPx_), lengthUnit()).c_str());
        const std::string chord = actions().shortcutText("ui.size_popup");
        ui::TooltipReplace((chord.empty() ? std::string(tr("Size")) : std::string(tr("Size")) + " (" + chord + ")") + "\n" + tip);
    }
}

void App::drawFalloffPreviewRing(ImDrawList* dl, ImVec2 c, float radius, float alpha) {
    const float rr = radius * focalRingFraction(focalShift_);
    const float line = std::max(1.5f, 1.5f * uiScale_); // (a 10 px ring's inner ring is 5 px: no thinner than this, and a halo so it reads on any model)
    dl->AddCircle(c, rr, IM_COL32(0, 0, 0, int(150 * alpha)), 48, line + 2.0f * uiScale_);
    dl->AddCircle(c, rr, IM_COL32(255, 255, 255, int(235 * alpha)), 48, line);
}

void App::drawSizeSliderRing() {
    const bool held = sizeSliderHeld_;
    sizeSliderHeld_ = false; // (set again by the slider while it drags, each frame)
    const double now = ImGui::GetTime();
    sizeSliderRingAlpha_ = held ? 1.0f : float(std::clamp((sizeSliderRingUntil_ - now) / 0.5, 0.0, 1.0));
    if (sizeSliderRingAlpha_ <= 0.0f) return;
    if (!held) redrawIn(0.0); // the fade draws itself
    const CanvasRect c = canvasRect();
    ImDrawList* dl = ImGui::GetBackgroundDrawList(); // under the windows: a quick menu over the canvas stays readable
    dl->PushClipRect(ImVec2(c.x, c.y), ImVec2(c.x + c.w, c.y + c.h), true);
    const float a = sizeSliderRingAlpha_;
    dl->AddCircle(sizeSliderRingAt_, radiusPx_, IM_COL32(255, 190, 120, int(220 * a)), 64, 1.5f * uiScale_);
    drawFalloffPreviewRing(dl, sizeSliderRingAt_, radiusPx_, a);
    dl->PopClipRect();
}

void App::drawPrecisionCursor(ImDrawList* dl, ImVec2 c, float r, ImU32 col) {
    const float s = uiScale_;
    if (drag_ == Drag::Stroke && steadyOn()) {
        // The string from the pointer to the lagging brush point, which is where the dabs land.
        const ImVec2 lp(lazyMouse_.point.x, lazyMouse_.point.y);
        const ImVec2 cp(steadyCursor_.x, steadyCursor_.y);
        dl->AddLine(cp, lp, IM_COL32(255, 255, 255, 150), 1.0f * s);
        dl->AddCircle(cp, std::max(lazyMouse_.radius, 2.0f), IM_COL32(255, 255, 255, 40), 48, 1.0f);
        dl->AddCircleFilled(lp, 3.0f * s, col);
    }
    if (drag_ == Drag::Stroke && (precisionActive_ || !precision_.caughtUp())) {
        // The precision drag: the brush (at a quarter of the pen's speed) and a line back to the pen.
        const ImVec2 bp(precision_.point.x, precision_.point.y);
        dl->AddLine(c, bp, IM_COL32(120, 220, 255, 140), 1.0f * s);
        dl->AddCircle(bp, std::max(r, 1.5f), IM_COL32(120, 220, 255, 230), 48, 1.5f);
        dl->AddCircleFilled(bp, 1.5f * s, IM_COL32(120, 220, 255, 255));
    }
    // A tiny brush: a cross at its centre (a 1 px ring is hard to see), and the size by the ring.
    if (r < 4.0f) {
        const float arm = 5.0f * s;
        dl->AddLine(ImVec2(c.x - arm, c.y), ImVec2(c.x - r - 1.0f, c.y), col, 1.0f);
        dl->AddLine(ImVec2(c.x + r + 1.0f, c.y), ImVec2(c.x + arm, c.y), col, 1.0f);
        dl->AddLine(ImVec2(c.x, c.y - arm), ImVec2(c.x, c.y - r - 1.0f), col, 1.0f);
        dl->AddLine(ImVec2(c.x, c.y + r + 1.0f), ImVec2(c.x, c.y + arm), col, 1.0f);
    }
    if (radiusPx_ != sizeReadoutPx_) {
        sizeReadoutPx_ = radiusPx_;
        sizeReadoutUntil_ = ImGui::GetTime() + 1.5;
    }
    if (drag_ == Drag::SizeScrub || worldSize_ || ImGui::GetTime() < sizeReadoutUntil_) {
        const std::string status = drawSizeStatus();
        const size_t paren = status.find(" ("); // the mm after the pixels, when shown; else the pixels alone
        const std::string text = paren != std::string::npos ? status.substr(paren) : status.substr(5); // (without "Size ")
        const ImVec2 at(c.x + std::max(r, 6.0f * s) + 6.0f * s, c.y - ImGui::GetFontSize() * 0.5f);
        dl->AddText(ImVec2(at.x + 1, at.y + 1), IM_COL32(0, 0, 0, 160), text.c_str());
        dl->AddText(at, IM_COL32(240, 240, 240, 230), text.c_str());
    }
}

void App::drawPrecisionOptions() {
    ImGui::Spacing();
    ui::Checkbox("Steady Stroke##steady", &steadyStroke_);
    ui::HelpAction(*this, "stroke.lazy");
    if (steadyOn()) {
        ImGui::SetNextItemWidth(-1);
        ui::SliderInside("##lazy", &lazyMouse_.radius, 1.0f, 300.0f, "Steady radius %.0f px");
        ui::HelpText("Steady radius", nullptr, "Length of the string the brush trails on: longer = steadier lines.",
                     "Stroke");
        ui::Checkbox("Catch up on release##steady_catch_up", &steadyCatchUp_);
        ui::HelpAction(*this, "stroke.steady_catch_up");
    }
    ImGui::SetNextItemWidth(-1);
    float pi = precisionIntensity_ * 100.0f;
    if (ui::SliderInside("##precision_intensity", &pi, 1.0f, 100.0f, "Precision Intensity %.0f"))
        precisionIntensity_ = pi / 100.0f;
    ui::HelpText("Precision Intensity", "Shift+Alt",
                 "Hold Shift+Alt while drawing: the brush moves at a quarter of the pen's speed for careful placement, "
                 "and dabs at this intensity. Let go and it glides back under the pen.",
                 "Stroke");
}

// ---------------------------------------------------------------------------
// Each brush's pressure curve
// ---------------------------------------------------------------------------

std::string App::pressureCurveKey(BrushType type, const BrushRecipe* recipe) const {
    // The same keys as per-brush settings (#78, core/BrushSettings.h), so the curve can join them there.
    return recipe ? "custom:" + recipe->name : std::string("builtin:") + brushName(type);
}

std::string App::pressureCurveKey() const { return pressureCurveKey(brush_, activeRecipe()); }

PressurePoints& App::brushCurve() { return brushCurves_[pressureCurveKey()]; }

const PressurePoints* App::activeBrushCurve() const {
    const auto it = brushCurves_.find(pressureCurveKey());
    return it == brushCurves_.end() ? nullptr : &it->second;
}

std::string App::brushCurvesPath() const {
    return configDir_.empty() || uiConfigDeterministic_ ? std::string() : configDir_ + "brush-curves.json";
}

void App::brushCurvesChanged() {
    const std::string path = brushCurvesPath(); // (none in tests and recordings: they never touch your settings)
    if (path.empty()) return;
    Json j = Json::object();
    for (const auto& [key, curve] : brushCurves_)
        if (!curve.isLinear()) j.set(key, curve.toJson());
    std::ofstream f(utf8Path(path), std::ios::binary | std::ios::trunc);
    f << j.dump(true);
    if (!f) SDL_Log("Could not save %s", path.c_str());
}

void App::loadBrushCurves() {
    const std::string path = brushCurvesPath();
    std::error_code ec;
    if (path.empty() || !std::filesystem::is_regular_file(utf8Path(path), ec)) return;
    std::ifstream f(utf8Path(path), std::ios::binary);
    std::stringstream text;
    text << f.rdbuf();
    Json j;
    std::string err;
    if (!Json::parse(text.str(), j, err) || !j.isObject()) {
        SDL_Log("%s: %s", path.c_str(), err.c_str());
        return;
    }
    for (const auto& [key, value] : j.members()) brushCurves_[key] = PressurePoints::fromJson(value);
}

void App::drawCurveGraph(PressurePoints& curve, float width, float h, int& dragPoint, bool& changed, bool& done) {
    const float s = uiScale_;
    const ImVec2 g0 = ImGui::GetCursorScreenPos(), g1(g0.x + width, g0.y + h);
    ImGui::InvisibleButton("##curve", ImVec2(width, h));
    const bool hovered = ImGui::IsItemHovered(), active = ImGui::IsItemActive();
    auto toScreen = [&](glm::vec2 p) { return ImVec2(g0.x + p.x * width, g1.y - p.y * h); };
    auto fromScreen = [&](ImVec2 m) {
        return glm::vec2(std::clamp((m.x - g0.x) / width, 0.0f, 1.0f), std::clamp((g1.y - m.y) / h, 0.0f, 1.0f));
    };
    const ImVec2 mouse = ImGui::GetIO().MousePos;
    int near = -1;
    float best = 8.0f * s;
    for (int i = 0; i < curve.count; ++i) {
        const ImVec2 q = toScreen(curve.points[size_t(i)]);
        const float d = std::hypot(q.x - mouse.x, q.y - mouse.y);
        if (d < best) best = d, near = i;
    }
    if (ImGui::IsItemActivated()) dragPoint = near;
    if (active && dragPoint >= 0 && dragPoint < curve.count) {
        glm::vec2 p = fromScreen(mouse);
        if (dragPoint == 0) p.x = 0.0f; // the ends keep their x
        if (dragPoint == curve.count - 1) p.x = 1.0f;
        curve.points[size_t(dragPoint)] = p;
        changed = true;
    }
    if (ImGui::IsItemDeactivated() && dragPoint >= 0) {
        dragPoint = -1;
        curve.sort();
        done = true;
    }
    if (hovered && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left) && near < 0) done = curve.addPoint(fromScreen(mouse).x);
    if (hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Right) && near >= 0) done = curve.removePoint(near);
    if (changed && !active) curve.sort();

    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(g0, g1, IM_COL32(0x18, 0x18, 0x1a, 0xff), 3.0f * s);
    for (int i = 1; i < 4; ++i) {
        const float fx = g0.x + width * float(i) / 4.0f, fy = g0.y + h * float(i) / 4.0f;
        dl->AddLine(ImVec2(fx, g0.y), ImVec2(fx, g1.y), IM_COL32(255, 255, 255, 18));
        dl->AddLine(ImVec2(g0.x, fy), ImVec2(g1.x, fy), IM_COL32(255, 255, 255, 18));
    }
    dl->AddLine(ImVec2(g0.x, g1.y), ImVec2(g1.x, g0.y), IM_COL32(255, 255, 255, 40)); // linear reference
    PressurePoints shown = curve;
    shown.sort(); // (while a point is dragged past its neighbour)
    ImVec2 pts[65];
    for (int i = 0; i <= 64; ++i) {
        const float x = float(i) / 64.0f;
        pts[i] = toScreen({x, shown.apply(x)});
    }
    dl->AddPolyline(pts, 65, ui::color::accent, 0, 2.0f * s);
    for (int i = 0; i < curve.count; ++i)
        dl->AddCircleFilled(toScreen(curve.points[size_t(i)]), (i == near || i == dragPoint ? 5.0f : 4.0f) * s,
                            IM_COL32(255, 255, 255, 230));
    dl->AddRect(g0, g1, ui::color::border, 3.0f * s);
}

void App::drawPressureCurveEditor(const char* id, float width) {
    PressurePoints& curve = brushCurve();
    const float h = std::round(width * 0.62f);
    ImGui::PushID(id);
    ImGui::TextDisabled("%s", (std::string("Pressure curve: ") + (activeRecipe() ? activeRecipe()->name : brushName(brush_))).c_str());
    bool changed = false, done = false;
    drawCurveGraph(curve, width, h, curveDragPoint_, changed, done);
    ui::HelpText("Brush pressure curve", nullptr,
                 "How pen pressure (left to right) becomes this brush's pressure (bottom to top), after the tablet's "
                 "curve. Each brush keeps its own. Drag a point; double-click the curve to add one (up to 5); "
                 "right-click a point to remove it.",
                 "Brush");

    const auto& presets = PressurePoints::presets();
    const float bw = (width - 3.0f * ImGui::GetStyle().ItemSpacing.x) / 4.0f;
    const char* on = curve.presetName();
    for (size_t i = 0; i < presets.size(); ++i) {
        if (i) ImGui::SameLine();
        const bool sel = on && std::string(on) == presets[i].name;
        if (sel) ImGui::PushStyleColor(ImGuiCol_Button, ImGui::ColorConvertU32ToFloat4(ui::color::accent));
        if (ImGui::Button((std::string(presets[i].name) + "##brushcurve").c_str(), ImVec2(bw, 0))) {
            curve = presets[i].make();
            done = true;
        }
        if (sel) ImGui::PopStyleColor();
    }
    ImGui::PopID();
    if (done) {
        status_ = std::string("Pressure curve for ") + (activeRecipe() ? activeRecipe()->name : brushName(brush_)) + ": " +
                  (curve.presetName() ? curve.presetName() : "custom");
        brushCurvesChanged();
    }
}

} // namespace sf
