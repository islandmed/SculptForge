// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Tool > Parametric Head (core/GnmHead.h): File > New from Starter Mesh > Parametric Head and Library > Tool > Starter
// meshes make a realistic head (skin and two eyes as Parts) that sliders reshape live: face shape, mouth and jaw,
// eyes. Random Face and Reset are always there; Sculpt It divides it twice so it is ready for brushes, and Shape
// Again goes back to the sliders (a new head at the same settings).
#include "app/App.h"
#include "app/Palettes.h"
#include "app/Ui.h"
#include "core/GnmHead.h"

#include <IconsLucide.h>
#include <imgui_internal.h>

#include <algorithm>
#include <cstdio>
#include <random>

namespace sf {

namespace {

constexpr const char* kHeadPath = "Tool > Parametric Head";
constexpr int kShapesShown = 8;   // face-shape sliders shown before "More face shapes"
constexpr int kMouthShown = 6;    // mouth sliders shown before "More mouth shapes"

std::string paramList(const std::vector<float>& v) {
    std::string out;
    char buf[32];
    for (float x : v) {
        std::snprintf(buf, sizeof buf, "%s%.4g", out.empty() ? "" : ",", double(x));
        out += buf;
    }
    return out;
}

void dimText(const char* text) {
    ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
    ImGui::TextWrapped("%s", text);
    ImGui::PopStyleColor();
}

} // namespace

void App::registerParamHeadUiActions() {
    auto add = [this](const char* id, const char* label, const char* icon, std::function<void()> run,
                      std::function<bool()> enabled, const char* description, const char* command) {
        Action a;
        a.id = id;
        a.label = label;
        a.icon = icon;
        a.palette = kHeadPath;
        a.run = std::move(run);
        a.enabled = std::move(enabled);
        a.description = description;
        a.command = command;
        actions_.add(std::move(a));
    };
    add("head.new", "New Parametric Head", ICON_LC_USER_ROUND,
        [this] { confirmDiscard([this] { newParamHeadUi({}); }); }, nullptr,
        "Start from a realistic human head (skin and both eyes as Parts, all quads with UVs) and shape it with "
        "sliders in Tool > Parametric Head: face shape, mouth and jaw, eyes. Sculpt It makes it ready for brushes.",
        "new_parametric_head");
    add("head.random", "Random Face", ICON_LC_DICES,
        [this] {
            const GnmHeadModel* m = gnmHeadModel();
            if (!m) return;
            paramHead_.identity = randomGnmHeadParams(*m, paramHeadSeed_++).identity;
            setGnmHeadShape(doc_, paramHead_);
        },
        [this] { return isGnmHeadScene(doc_); },
        "A new random face shape (the expression stays). Click again for another; Reset Face goes back to the average.",
        "");
    add("head.reset_face", "Reset Face", ICON_LC_ROTATE_CCW,
        [this] {
            std::fill(paramHead_.identity.begin(), paramHead_.identity.end(), 0.0f);
            setGnmHeadShape(doc_, paramHead_);
        },
        [this] { return isGnmHeadScene(doc_); }, "Every face-shape slider back to 0: the average head.", "");
    add("head.reset_expression", "Reset Expression", ICON_LC_ROTATE_CCW,
        [this] {
            std::fill(paramHead_.expression.begin(), paramHead_.expression.end(), 0.0f);
            setGnmHeadShape(doc_, paramHead_);
        },
        [this] { return isGnmHeadScene(doc_); }, "Every mouth and eye slider back to 0: a neutral face.", "");
    add("head.apply", "Sculpt It", ICON_LC_CHECK,
        [this] {
            paramHeadApplied_ = paramHead_;
            paramHeadHasApplied_ = true;
            runCommand("new_parametric_head", {{"shape", paramList(paramHead_.identity)},
                                               {"expression", paramList(paramHead_.expression)},
                                               {"levels", 2.0}});
        },
        [this] { return isGnmHeadScene(doc_); },
        "Done shaping: divide the head twice (about 220,000 polygons, step down with the subdivision levels) so it is "
        "ready for brushes. The sliders stop here; Shape Again brings them back.",
        "new_parametric_head");
    add("head.shape_again", "Shape Again", ICON_LC_UNDO_2,
        [this] { confirmDiscard([this] { newParamHeadUi(paramHeadApplied_); }); },
        [this] { return paramHeadHasApplied_; },
        "Back to the sliders: a new Parametric Head with the shape you last sculpted from (the sculpting is "
        "discarded; save it first to keep it).",
        "new_parametric_head");
}

void App::newParamHeadUi(const GnmHeadParams& params) {
    const GnmHeadModel* m = gnmHeadModel();
    if (!m) {
        status_ = "The parametric head data is damaged";
        return;
    }
    paramHead_ = params;
    paramHead_.identity.resize(m->identity.size(), 0.0f);
    paramHead_.expression.resize(m->expression.size(), 0.0f);
    runCommand("new_parametric_head",
               {{"shape", paramList(paramHead_.identity)}, {"expression", paramList(paramHead_.expression)}});
    auto& open = layout_.openSubpalettes; // show the sliders
    if (std::find(open.begin(), open.end(), "tool.param_head") == open.end()) open.push_back("tool.param_head");
    revealSection_ = "tool.param_head";
    if (const Action* a = actions().find("ui.palette.tool"); a && a->run) a->run();
}

void App::drawParamHeadContents() {
    const GnmHeadModel* m = gnmHeadModel();
    const bool live = m && isGnmHeadScene(doc_);
    if (!live) {
        if (paramHeadHasApplied_) ui::ActionButton(*this, "head.shape_again", ImVec2(ImGui::GetContentRegionAvail().x, 0));
        dimText(tr("A realistic human head you shape with sliders, then sculpt."));
        ui::ActionButton(*this, "head.new", ImVec2(ImGui::GetContentRegionAvail().x, 0));
        return;
    }
    paramHead_.identity.resize(m->identity.size(), 0.0f);
    paramHead_.expression.resize(m->expression.size(), 0.0f);
    bool changed = false;
    auto slider = [&](float& v, const char* id, const char* label, int n) {
        char fmt[64];
        std::snprintf(fmt, sizeof fmt, "%s %d: %%.2f", label, n);
        ImGui::SetNextItemWidth(-1);
        ui::DefaultNext(0.0); // (right-click > Reset to default, too)
        const bool c = ui::SliderInside(id, &v, -kGnmParamLimit, kGnmParamLimit, fmt);
        if (ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) { // double-click: back to 0
            v = 0.0f;
            changed = true;
            // A double-click also opens the slider's typed-value field, which would write the old text back when it
            // closes: close it now, so 0 stays.
            if (ImGui::GetActiveID() == ImGui::GetItemID()) ImGui::ClearActiveID();
        }
        changed |= c;
    };
    const float half = (ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x) * 0.5f;
    // Sculpt It first, where it is seen at a glance however many sliders are open below (Shape Again takes this
    // place once it is done).
    ui::ActionButton(*this, "head.apply", ImVec2(ImGui::GetContentRegionAvail().x, 0));

    tray::GroupLabel(*this, "Face shape");
    ui::ActionButton(*this, "head.random", ImVec2(half, 0));
    ImGui::SameLine();
    ui::ActionButton(*this, "head.reset_face", ImVec2(half, 0));
    char id[48];
    const char* shapeLabel = tr("Shape");
    for (int i = 0; i < int(paramHead_.identity.size()); ++i) {
        if (i == kShapesShown && !ImGui::TreeNode(tr("More face shapes"))) break;
        std::snprintf(id, sizeof id, "##headshape%d", i);
        slider(paramHead_.identity[size_t(i)], id, shapeLabel, i + 1);
        if (i == 0)
            ui::HelpText("Shape", nullptr,
                         "Each slider is one way real heads differ, from the scans the model was learned from: the "
                         "first ones change the most (overall size and proportions), later ones finer features. "
                         "0 is the average; double-click a slider to put it back to 0.",
                         kHeadPath);
        if (i + 1 == int(paramHead_.identity.size()) && i >= kShapesShown) ImGui::TreePop();
    }

    tray::GroupLabel(*this, "Expression");
    ui::ActionButton(*this, "head.reset_expression", ImVec2(ImGui::GetContentRegionAvail().x, 0));
    const char* mouthLabel = tr("Mouth");
    for (int i = 0; i < kGnmMouthCount; ++i) {
        if (i == kMouthShown && !ImGui::TreeNode(tr("More mouth shapes"))) break;
        std::snprintf(id, sizeof id, "##headmouth%d", i);
        slider(paramHead_.expression[size_t(kGnmMouthFirst + i)], id, mouthLabel, i + 1);
        if (i == 0)
            ui::HelpText("Mouth", nullptr, "Mouth, lips, jaw and cheeks, from the biggest movement to the smallest.",
                         kHeadPath);
        if (i + 1 == kGnmMouthCount) ImGui::TreePop();
    }
    ImGui::Checkbox(tr("Both eyes alike##head"), &paramHeadEyesLinked_);
    ui::HelpText("Both eyes alike", nullptr,
                 "One set of sliders moves both eyes and lids as mirror images. Off: a set for each eye (a wink, "
                 "an asymmetric squint).",
                 kHeadPath);
    const char* leftLabel = tr(paramHeadEyesLinked_ ? "Eyes" : "Left eye");
    for (int i = 0; i < kGnmEyeCount; ++i) {
        float& l = paramHead_.expression[size_t(kGnmLeftEyeFirst + i)];
        std::snprintf(id, sizeof id, "##headeyel%d", i);
        slider(l, id, leftLabel, i + 1);
        if (paramHeadEyesLinked_) paramHead_.expression[size_t(kGnmRightEyeFirst + i)] = l;
    }
    if (!paramHeadEyesLinked_) {
        const char* rightLabel = tr("Right eye");
        for (int i = 0; i < kGnmEyeCount; ++i) {
            std::snprintf(id, sizeof id, "##headeyer%d", i);
            slider(paramHead_.expression[size_t(kGnmRightEyeFirst + i)], id, rightLabel, i + 1);
        }
    }
    if (changed) setGnmHeadShape(doc_, paramHead_);
}

} // namespace sf
