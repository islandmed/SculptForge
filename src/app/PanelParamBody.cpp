// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Tool > Parametric Body (core/GnmBody.h): File > New from Starter Mesh > Parametric Body and Library > Tool > Starter
// meshes make a human figure that sliders reshape live, in one of a few poses. Sculpt It divides it so it is ready
// for brushes, and Shape Again goes back to the sliders (a new body at the same settings).
#include "app/App.h"
#include "app/Palettes.h"
#include "app/PanelParam.h"
#include "app/Ui.h"
#include "core/GnmHead.h"

#include <IconsLucide.h>
#include <imgui_internal.h>

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace sf {

namespace {

constexpr const char* kBodyPath = "Tool > Parametric Body";
constexpr int kBodySliderCount = kGnmBodyPlainSliders + kGnmBodyShapeSliders + kGnmBodyFaceSliders;

} // namespace

void App::registerParamBodyUiActions() {
    auto add = [this](const char* id, const char* label, const char* icon, std::function<void()> run,
                      std::function<bool()> enabled, const char* description, const char* command) {
        Action a;
        a.id = id;
        a.label = label;
        a.icon = icon;
        a.palette = kBodyPath;
        a.run = std::move(run);
        a.enabled = std::move(enabled);
        a.description = description;
        a.command = command;
        actions_.add(std::move(a));
    };
    add("body.new", "New Parametric Body", ICON_LC_PERSON_STANDING,
        [this] { confirmDiscard([this] { newParamBodyUi({}); }); }, nullptr,
        "Start from a human figure with hands, eyes, teeth and tongue (Parts, all quads with UVs, a skeleton) and shape "
        "it with sliders in Tool > Parametric Body: height, build, shoulders, hips and more, in an A, T or relaxed pose. "
        "Sculpt It makes it ready for brushes.",
        "new_parametric_body");
    add("body.random", "Random Body", ICON_LC_DICES,
        [this] {
            paramBody_ = doc_.parametricBody->params;
            paramBody_.sliders = randomGnmBodyParams(paramBodySeed_++).sliders;
            reshapeParamBody();
        },
        [this] { return gnmBodySlidersLive(doc_); },
        "A new random body shape (the pose stays), never extreme. Click again for another; Reset Body goes back to the "
        "average.",
        "");
    add("body.reset", "Reset Body", ICON_LC_ROTATE_CCW,
        [this] {
            paramBody_ = {};
            paramBody_.sliders.resize(kBodySliderCount, 0.0f);
            reshapeParamBody();
        },
        [this] { return gnmBodySlidersLive(doc_); }, "Every slider back to 0, the A-Pose and a neutral face.", "");
    add("body.apply", "Sculpt It", ICON_LC_CHECK,
        [this] {
            paramBody_ = doc_.parametricBody->params;
            paramBodyApplied_ = paramBody_;
            paramBodyHasApplied_ = true;
            runCommand("new_parametric_body", {{"shape", ui::ParamList(paramBody_.sliders)},
                                               {"pose", paramBody_.pose},
                                               {"expression", paramBody_.expression},
                                               {"levels", 1.0}});
        },
        [this] { return gnmBodySlidersLive(doc_); },
        "Done shaping: divide the figure once (about 150,000 polygons, divide again for finer detail) so it is ready "
        "for brushes. The sliders stop here; Shape Body Again brings them back.",
        "new_parametric_body");
    // (its own label, so Search tells it from the head's)
    add("body.shape_again", "Shape Body Again", ICON_LC_UNDO_2,
        [this] { confirmDiscard([this] { newParamBodyUi(paramBodyApplied_); }); },
        [this] { return paramBodyHasApplied_; },
        "Back to the sliders: a new Parametric Body with the shape and pose you last sculpted from (the sculpting is "
        "discarded; save it first to keep it).",
        "new_parametric_body");
}

void App::newParamBodyUi(const GnmBodyParams& params) {
    paramBody_ = params;
    paramBody_.sliders.resize(kBodySliderCount, 0.0f);
    runCommand("new_parametric_body", {{"shape", ui::ParamList(paramBody_.sliders)},
                                       {"pose", paramBody_.pose},
                                       {"expression", paramBody_.expression}});
    auto& open = layout_.openSubpalettes; // show the sliders
    if (std::find(open.begin(), open.end(), "tool.param_body") == open.end()) open.push_back("tool.param_body");
    revealSection_ = "tool.param_body";
    if (const Action* a = actions().find("ui.palette.tool"); a && a->run) a->run();
}

void App::reshapeParamBody() {
    setGnmBodyShape(doc_, paramBody_);
}

void App::drawParamBodyContents() {
    // Live while the figure is as the sliders left it: after a stroke or a turned joint a slider would overwrite it
    // (undo brings the sliders back).
    const bool live = gnmBodySlidersLive(doc_);
    const float full = ImGui::GetContentRegionAvail().x;
    if (!live) {
        if (paramBodyHasApplied_) ui::ActionButton(*this, "body.shape_again", ImVec2(full, 0));
        ui::DimText(tr("A human figure you shape with sliders and pose, then sculpt."));
        ui::ActionButton(*this, "body.new", ImVec2(full, 0));
        return;
    }
    paramBody_ = doc_.parametricBody->params; // (the scene's own: a reopened project brings them back)
    paramBody_.sliders.resize(kBodySliderCount, 0.0f);
    bool changed = false;
    const ImGuiStyle& st = ImGui::GetStyle();
    // On fingers every slider, button and fold is at least a 44 pt target (48 dp rows, as the menus).
    struct Fingers {
        bool on;
        ~Fingers() {
            if (on) ImGui::PopStyleVar();
        }
    } fingers{ui::TouchLayout()};
    if (fingers.on)
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding,
                            ImVec2(st.FramePadding.x, std::max(st.FramePadding.y, (ui::kTouchRowPitch * uiScale_ - ImGui::GetFontSize()) * 0.5f)));
    ui::ActionButton(*this, "body.apply", ImVec2(full, 0));

    tray::GroupLabel(*this, "Pose");
    const float third = (full - st.ItemSpacing.x * 2.0f) / 3.0f;
    // A choice button, lit while it is the current one.
    auto choice = [&](const char* text, const char* id, bool on, float width) {
        char label[96];
        std::snprintf(label, sizeof label, "%s##%s", text, id);
        if (on) ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_ButtonActive));
        const bool pressed = ImGui::Button(label, ImVec2(width, 0));
        if (on) ImGui::PopStyleColor();
        return pressed;
    };
    for (size_t i = 0; i < kGnmBodyPoses.size(); ++i) {
        if (i) ImGui::SameLine();
        char id[24];
        std::snprintf(id, sizeof id, "bodypose%zu", i);
        if (choice(tr(kGnmBodyPoses[i]), id, paramBody_.pose == kGnmBodyPoses[i], third)) {
            paramBody_.pose = kGnmBodyPoses[i];
            changed = true;
        }
    }
    ui::HelpText("Pose", nullptr,
                 "A-Pose is the shape the figure was modelled in. The body model is a preview without pose correction, "
                 "so strong bends (elbows, shoulders) look rough; pose further joint by joint with Pose on the gizmo "
                 "after Sculpt It.",
                 kBodyPath);

    tray::GroupLabel(*this, "Body shape");
    // Height reads in centimetres; the others from -100 to 100, 0 = the average body.
    auto slider = [&](int i, const char* name) {
        char fmt[96], id[32];
        std::snprintf(id, sizeof id, "##bodyslider%d", i);
        float& v = paramBody_.sliders[size_t(i)];
        const bool height = i == 0;
        const float scale = height ? gnmBodyHeightPerStep() : 100.0f / kGnmBodyLimit;
        const float base = height ? doc_.parametricBody->heightCm - v * scale : 0.0f;
        float shown = base + v * scale;
        std::snprintf(fmt, sizeof fmt, height ? "%s: %%.0f cm" : "%s: %%.0f", name);
        if (ui::ParamSlider(shown, id, fmt, base - kGnmBodyLimit * scale, base + kGnmBodyLimit * scale, base)) {
            v = std::clamp((shown - base) / scale, -kGnmBodyLimit, kGnmBodyLimit);
            changed = true;
        }
    };
    for (int i = 0; i < kGnmBodyMainSliders; ++i) slider(i, tr(kGnmBodySliderNames[size_t(i)]));
    ui::HelpText("Body shape", nullptr,
                 "Each slider changes what its name says, the way real bodies differ, from the scans the model was "
                 "learned from; 0 is the average, from -100 to 100. Height is in centimetres and takes the whole figure, the "
                 "others keep the height. Double-click a slider to put it back to the average.",
                 kBodyPath);
    const float half = (full - st.ItemSpacing.x) * 0.5f;
    ui::ActionButton(*this, "body.random", ImVec2(half, 0));
    ImGui::SameLine();
    ui::ActionButton(*this, "body.reset", ImVec2(half, 0));
    if (ImGui::TreeNodeEx(tr("More sliders##body"), ImGuiTreeNodeFlags_FramePadding)) {
        for (int i = kGnmBodyMainSliders; i < kGnmBodyPlainSliders; ++i) slider(i, tr(kGnmBodySliderNames[size_t(i)]));
        char name[64];
        for (int i = 0; i < kGnmBodyShapeSliders + kGnmBodyFaceSliders; ++i) {
            const bool face = i >= kGnmBodyShapeSliders;
            std::snprintf(name, sizeof name, "%s %d", tr(face ? "Face" : "Shape"),
                          (face ? i - kGnmBodyShapeSliders : i) + 1);
            slider(kGnmBodyPlainSliders + i, name);
        }
        ImGui::TreePop();
    }
    if (ImGui::TreeNodeEx(tr("Expression##body"), ImGuiTreeNodeFlags_FramePadding)) {
        const float widest = [&] {
            float w = 0.0f;
            for (const char* n : kGnmPresetNames) w = std::max(w, ImGui::CalcTextSize(tr(n)).x);
            return w + 2.0f * st.FramePadding.x;
        }();
        const float width = ImGui::GetContentRegionAvail().x;
        const int columns = std::clamp(int(std::floor((width + st.ItemSpacing.x) / (widest + st.ItemSpacing.x))), 1, 3);
        const float cell = (width - st.ItemSpacing.x * float(columns - 1)) / float(columns);
        for (size_t i = 0; i <= kGnmPresetNames.size(); ++i) {
            if (i % size_t(columns)) ImGui::SameLine();
            const bool none = i == kGnmPresetNames.size();
            char id[32];
            std::snprintf(id, sizeof id, "bodyexpression%zu", i);
            const char* value = none ? "" : kGnmPresetNames[i];
            if (choice(tr(none ? "Neutral" : kGnmPresetNames[i]), id, paramBody_.expression == value, cell)) {
                paramBody_.expression = value;
                changed = true;
            }
        }
        ImGui::TreePop();
    }
    if (changed) reshapeParamBody();
}

} // namespace sf
