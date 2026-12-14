// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// A built-in sculpting brush's values, shown and editable in Brush Lab and the Brush palette: what is changed there is
// kept for that brush (core/BrushSettings.h: only the changed values are stored), a changed brush carries an M, and
// Restore factory settings puts that one brush back. Custom brushes have their recipe editor instead.
#include "app/App.h"
#include "app/I18n.h"
#include "app/Pickers.h"
#include "app/Theme.h"
#include "app/Ui.h"

#include "core/Image.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace sf {

void drawModifiedMark(ImDrawList* dl, ImVec2 corner, float scale) {
    ImFont* font = ImGui::GetFont();
    const float size = std::round(ImGui::GetFontSize() * 0.85f);
    const ImVec2 ts = font->CalcTextSizeA(size, FLT_MAX, 0.0f, "M");
    const ImVec2 b1(corner.x - 2.0f * scale, corner.y - 2.0f * scale);
    const ImVec2 b0(b1.x - ts.x - 6.0f * scale, b1.y - ts.y - 1.0f * scale);
    dl->AddRectFilled(b0, b1, IM_COL32(20, 20, 22, 235), theme::rounding(3.0f * scale));
    dl->AddRect(b0, b1, theme::u32(theme::accent), theme::rounding(3.0f * scale));
    dl->AddText(font, size, ImVec2(b0.x + 3.0f * scale, b0.y), IM_COL32(255, 255, 255, 255), "M");
    ImGui::LogText(" [M]"); // drawn directly: tell the log (UI tests read it) too
}

bool App::builtinValuesShown() const { return !activeRecipe() && !paintMode_ && !guidesMode_ && !faceGroupMode_; }

bool App::brushModified(BrushType type) const {
    const std::string key = brushSettingsKey(brushName(type));
    if (brushSettings_.modified(key)) return true;
    const auto curve = brushCurves_.find(key);
    return curve != brushCurves_.end() && !curve->second.isLinear();
}

// Something here differs from the factory values: kept, or only for this session.
bool App::brushRestorable() const {
    const bool smooth = brush_ == BrushType::Smooth;
    const BrushToolSettings factory = BrushSettingsStore::shipped(brushSettingsKey_);
    BrushToolSettings live = liveBrushSettings();
    live.inheritedAlpha.clear();
    if (smooth) live.strength = factory.strength; // (Smooth has its own Intensity)
    return brushModified(brush_) || !live.changesJson(factory).members().empty() ||
           (smooth && smoothStrength_ != BrushToolSettings().strength);
}

std::string App::brushValuesTitle() const {
    char title[128];
    std::snprintf(title, sizeof title, tr("%s settings"), tr(brushLabel(brush_)));
    std::string s = title;
    if (brushModified(brush_)) s += "  (M)";
    return s;
}

bool App::writeBrushSettings() {
    brushValuesDirty_ = false;
    std::string err;
    const std::string path = brushSettingsPath();
    if (!brushSettingsOn_ || path.empty()) return true;
    if (!brushSettings_.save(path, err)) {
        SDL_Log("Brush settings: %s", err.c_str());
        status_ = tr("Brush settings not saved: the file could not be written, or an unreadable one not copied");
        return false;
    }
    if (const std::string copy = brushSettings_.takeKeptCopy(); !copy.empty()) {
        SDL_Log("Brush settings: the unreadable file is kept as %s", copy.c_str());
        status_ = tr("Your brush settings file could not be read: a copy of it is kept beside it (.bad)");
        return false;
    }
    return true;
}

void App::drawBrushValues(const char* scope) {
    syncBrushSettings();
    if (currentBrushKey() != brushSettingsKey_) return; // (a brush picked during a stroke: the next frame)
    const std::string key = brushSettingsKey_;
    const bool smooth = brush_ == BrushType::Smooth;
    const char* where = "Brush > Brush settings";
    ImGui::PushID(scope);
    ImGui::PushID("values");

    // Restore first, so it is in sight whatever the list below grows to. It asks before it does anything.
    if (restoreAsk_ == key) {
        ImGui::TextWrapped(tr("Put %s back to its factory settings? Your changes to it are lost."), tr(brushLabel(brush_)));
        const float half = (ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x) * 0.5f;
        if (ImGui::Button(tr("Restore##values.confirm"), ImVec2(half, 0))) {
            resetBrushSettings();
            restoreAsk_.clear();
        }
        ImGui::SameLine();
        if (ImGui::Button(tr("Keep my settings##values.keep"), ImVec2(-1, 0))) restoreAsk_.clear();
    } else {
        ImGui::BeginDisabled(!brushRestorable());
        if (ImGui::Button(tr("Restore factory settings##values.restore"), ImVec2(-1, 0))) restoreAsk_ = key;
        ImGui::EndDisabled();
        ui::HelpText("Restore factory settings", nullptr,
                     "Puts this brush, and only this one, back to the values SculptForge ships with. It asks first.", where);
    }
    ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
    ImGui::TextWrapped("%s", !brushSettings_.shareSizeIntensity
                                 ? tr("What you change here is kept for this brush.")
                             : smooth ? tr("Size is shared by all brushes. Other changes here are kept for this brush.")
                                      : tr("Size and Intensity are shared by all brushes. Other changes here are kept for this brush."));
    ImGui::PopStyleColor();

    const BrushToolSettings before = liveBrushSettings();
    const float smoothBefore = smoothStrength_;

    ImGui::SetNextItemWidth(-1);
    drawSizeSlider("##values_size", where, "The brush's size on screen. Ctrl+click to type.", false);
    float& intensity = smooth ? smoothStrength_ : strength_;
    float shown = intensity * 100.0f;
    ImGui::SetNextItemWidth(-1);
    if (ui::SliderInside("##values_intensity", &shown, 1.0f, 100.0f, "Intensity %.0f"))
        intensity = std::clamp(shown / 100.0f, 0.01f, 1.0f);
    ui::HelpText("Intensity", nullptr, "How strongly each dab changes the surface (1-100). Ctrl+click to type.", where);
    float focal = focalShift_ * 100.0f;
    ImGui::SetNextItemWidth(-1);
    if (ui::SliderInside("##values_falloff", &focal, -100.0f, 100.0f, "Falloff %.0f", ImGuiSliderFlags_AlwaysClamp)) focalShift_ = focal / 100.0f;
    ui::HelpText("Falloff", nullptr, "The brush falloff: below 0 a broad, hard tip, above 0 a soft point.", where);

    ImGui::SetNextItemWidth(-1);
    if (ImGui::BeginCombo("##values_stroke", (std::string(tr("Stroke")) + ": " + tr(strokeTypeName(strokeType_))).c_str())) {
        for (int i = 0; i < int(StrokeType::Count); ++i)
            if (ImGui::Selectable(tr(strokeTypeName(StrokeType(i))), strokeType_ == StrokeType(i))) strokeType_ = StrokeType(i);
        ImGui::EndCombo();
    }
    if (strokeType_ == StrokeType::Spray) {
        ImGui::SetNextItemWidth(-1);
        ui::SliderInside("##values_scatter", &sprayScatter_, 0.0f, 2.0f, "Scatter %.2f", ImGuiSliderFlags_AlwaysClamp);
    } else if (strokeType_ == StrokeType::LazyMouse) {
        ImGui::SetNextItemWidth(-1);
        ui::SliderInside("##values_lazy", &lazyMouse_.radius, 1.0f, 300.0f, "Steady radius %.0f px", ImGuiSliderFlags_AlwaysClamp);
    }

    const std::string alpha = doc_.brushAlpha.empty() ? std::string("Round") : doc_.brushAlpha.name;
    ImGui::SetNextItemWidth(-1);
    if (ImGui::BeginCombo("##values_alpha", (std::string(tr("Alpha")) + ": " + alpha).c_str())) {
        for (const BrushAlpha& a : BrushAlpha::builtins())
            if (ImGui::Selectable(a.name.c_str(), a.name == alpha) && a.name != alpha) runCommand("brush_set_alpha", {{"name", a.name}});
        ImGui::EndCombo();
    }
    if (ImGui::TreeNode(tr("Alpha options##values"))) {
        drawAlphaOptions(brush_ == BrushType::Vdm);
        ImGui::TreePop();
    }
    // The Brush palette already shows these three around this section: once is enough on one screen.
    const bool inPalette = std::string_view(scope) == "palette";
    if (!inPalette && brushAccumulates(brush_)) {
        ui::Checkbox("Accumulate##values.accumulate", &accumulate_);
        ui::HelpAction(*this, "draw.accumulate");
    }
    if (!inPalette) drawPenPressureSwitches("values_pen");
    drawPressureCurveEditor("values_curve", ImGui::GetContentRegionAvail().x);
    if (!inPalette && ImGui::TreeNode(tr("Auto-masking##values"))) {
        drawAutoMaskSection();
        ImGui::TreePop();
    }

    if (currentBrushKey() == key) { // only what was changed above is kept
        if (brushSettings_.keepChanges(key, before, liveBrushSettings())) brushValuesDirty_ = true;
        if (smooth && smoothStrength_ != smoothBefore) {
            brushSettings_.keepSmoothIntensity(smoothStrength_);
            brushValuesDirty_ = true;
        }
    }
    ImGui::PopID();
    ImGui::PopID();
}

} // namespace sf
