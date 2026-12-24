// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Sculpt > Brush > Auto-masking (core/AutoMask.h): the brush's own, kept with its settings (BrushSettingsUi.cpp), and
// the brush_auto_mask command scripts and the AI use.
#include "app/App.h"
#include "app/I18n.h"
#include "app/Ui.h"

#include <cmath>
#include <string>

namespace sf {

namespace {

// One kind's checkbox (`label` with an "##id"; `title` its help title) and, while it is on, its Strength and Curve under
// it; true when on (the caller adds the kind's own controls, still indented).
bool kindRow(AutoMaskChannel& c, int id, const char* label, const char* title, const char* help, const char* strength,
             const char* curve) {
    const char* path = "Brush > Auto-masking";
    ui::Checkbox(label, &c.on);
    ui::HelpText(title, nullptr, help, path);
    if (!c.on) return false;
    ImGui::PushID(id);
    ImGui::Indent();
    ImGui::SetNextItemWidth(-1);
    float pct = c.strength * 100.0f;
    if (ui::SliderInside("##automask_strength", &pct, 0.0f, 100.0f, "Strength %.0f")) c.strength = pct / 100.0f;
    ui::HelpText(strength, nullptr, "How much this auto-mask holds back (100: all of it).", path);
    ImGui::SetNextItemWidth(-1);
    ui::SliderInside("##automask_curve", &c.curve, 0.25f, 4.0f, "Curve %.2f", ImGuiSliderFlags_Logarithmic);
    ui::HelpText(curve, nullptr,
                 "The shape of this auto-mask's fade: above 1 only what it fully lets through moves much, below 1 what it "
                 "partly lets through moves more.",
                 path);
    return true;
}

void kindEnd() {
    ImGui::Unindent();
    ImGui::PopID();
}

} // namespace

void App::drawAutoMaskSection() {
    const char* path = "Brush > Auto-masking";
    ImGui::TextDisabled(tr("Auto-masking: %s"), activeRecipe() ? activeRecipe()->name.c_str() : brushLabel(brush_));
    AutoMaskChannel* c = autoMask_.channel;
    if (kindRow(c[AutoMask::Backface], AutoMask::Backface, "Back faces##automask.backface", "Back faces",
                "This brush leaves surface that faces away from you alone: the far side of a thin part, the inside of a "
                "shell. Unlike Front faces only (every brush), it is this brush's own and Strength sets how much it holds back.",
                "Back faces strength", "Back faces curve"))
        kindEnd();
    if (kindRow(c[AutoMask::Cavity], AutoMask::Cavity, "Cavity##automask.cavity", "Cavity",
                "This brush works only into cavities: creases, folds and pits. Invert works only on ridges and peaks (wear "
                "on edges). Curve above 1 keeps it to the deepest; below 1 lets shallower dips take more.",
                "Cavity strength", "Cavity curve")) {
        ui::Checkbox("Invert##automask.cavity_invert", &autoMask_.cavityInvert);
        ui::HelpText("Cavity invert", nullptr, "Ridges and peaks instead of cavities.", path);
        kindEnd();
    }
    if (kindRow(c[AutoMask::FaceGroup], AutoMask::FaceGroup, "Face group##automask.face_group", "Face group",
                "This brush moves only the face group where the stroke begins: one panel of a garment, one plate, even "
                "when the stroke runs over its border. The border's vertices move part way; Curve above 1 holds them still.",
                "Face group strength", "Face group curve"))
        kindEnd();
    if (kindRow(c[AutoMask::Topological], AutoMask::Topological, "Connected surface##automask.topological",
                "Connected surface",
                "This brush moves only the surface joined to the point under the cursor within the brush: the next "
                "finger, the other lip or a separate piece inside the brush stay put.",
                "Connected surface strength", "Connected surface curve"))
        kindEnd();
    if (kindRow(c[AutoMask::ViewAngle], AutoMask::ViewAngle, "View angle##automask.view_angle", "View angle",
                "This brush fades out on surface that turns away from you: full strength where it faces you, none from "
                "the Limit angle on. A softer way to keep the sides of a form as they are.",
                "View angle strength", "View angle curve")) {
        ImGui::SetNextItemWidth(-1);
        ui::SliderInside("##automask_limit", &autoMask_.viewAngle, 10.0f, 90.0f, "Limit angle %.0f");
        ui::HelpText("View angle limit", nullptr,
                     "Surface turned this far from the view (degrees) is left alone; up to half of it, full strength.", path);
        kindEnd();
    }
    autoMask_.clamp();
}

double App::autoMaskTestValue(const std::string& name) const {
    if (name == "auto_mask_cavity_invert") return autoMask_.cavityInvert ? 1.0 : 0.0;
    for (int k = 0; k < AutoMask::Count; ++k)
        if (name == std::string("auto_mask_") + autoMaskId(AutoMask::Kind(k))) {
            const AutoMaskChannel& c = autoMask_.channel[k];
            return c.on ? std::round(double(c.strength) * 100.0) : -1.0;
        }
    return std::nan("");
}

void App::registerAutoMaskCommand() {
    using T = ParamSpec::Type;
    commands_.add({"brush_auto_mask",
                   "The current brush's own auto-masking (Sculpt > Brush > Auto-masking; kept per brush, Save Brush "
                   "Settings keeps it). kind: backface (surface facing away stays), cavity (only cavities move; invert: "
                   "only ridges and peaks), face_group (only the face group where the stroke begins), topological (only the "
                   "surface joined to the point under the cursor), view_angle (fades out by `limit` degrees from the "
                   "view). Omitted values stay as they are; with no kind, lists them.",
                   {{"kind", T::String, "backface, cavity, face_group, topological or view_angle.", false},
                    {"on", T::Bool, "Turn this kind on or off.", false},
                    {"strength", T::Number, "0-100: how much it holds back.", false},
                    {"curve", T::Number, "0.25-4: the fade's exponent (above 1 tighter).", false},
                    {"invert", T::Bool, "cavity: ridges and peaks instead.", false},
                    {"limit", T::Number, "view_angle: 10-90 degrees.", false}},
                   [this](Document&, const Args& a) -> CommandResult {
                       const std::string kind = argString(a, "kind", "");
                       if (!kind.empty()) {
                           int found = -1;
                           for (int k = 0; k < AutoMask::Count; ++k)
                               if (kind == autoMaskId(AutoMask::Kind(k))) found = k;
                           if (found < 0)
                               return {false, "kind must be backface, cavity, face_group, topological or view_angle"};
                           AutoMaskChannel& c = autoMask_.channel[found];
                           c.on = argBool(a, "on", true); // (a kind named without `on`: on)
                           c.strength = float(argNumber(a, "strength", c.strength * 100.0) / 100.0);
                           c.curve = float(argNumber(a, "curve", c.curve));
                           if (found == AutoMask::Cavity) autoMask_.cavityInvert = argBool(a, "invert", autoMask_.cavityInvert);
                           if (found == AutoMask::ViewAngle) autoMask_.viewAngle = float(argNumber(a, "limit", autoMask_.viewAngle));
                           autoMask_.clamp();
                       }
                       std::string out = "Auto-masking:";
                       bool any = false;
                       for (int k = 0; k < AutoMask::Count; ++k) {
                           const AutoMaskChannel& c = autoMask_.channel[k];
                           if (!c.on) continue;
                           out += std::string(any ? "," : "") + " " + autoMaskId(AutoMask::Kind(k)) + " " +
                                  std::to_string(int(c.strength * 100.0f + 0.5f));
                           any = true;
                       }
                       return {true, any ? out : out + " none"};
                   }});
}

} // namespace sf
