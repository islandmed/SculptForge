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
#include <cmath>
#include <cstdio>
#include <random>

namespace sf {

namespace {

constexpr const char* kHeadPath = "Tool > Parametric Head";
constexpr int kPresetColumns = 3; // named expressions per row at most (fewer when a translated name is wider)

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
        "Start from a realistic human head (skin, eyes, teeth and tongue as Parts, all quads with UVs) and shape it with "
        "sliders in Tool > Parametric Head: face shape, mouth and jaw, eyes. Sculpt It makes it ready for brushes.",
        "new_parametric_head");
    add("head.random", "Random Face", ICON_LC_DICES,
        [this] {
            const GnmHeadModel* m = gnmHeadModel();
            if (!m || !modelMayChange(true) || !gnmHeadSlidersLive(doc_)) return;
            paramHead_ = doc_.parametricHead->params;
            const GnmHeadParams r = randomGnmHeadParams(*m, paramHeadSeed_++);
            paramHead_.identity = r.identity;
            paramHead_.feminine = r.feminine;
            paramHead_.ancestry = r.ancestry;
            paramHead_.strength = r.strength;
            setGnmHeadShape(doc_, paramHead_);
        },
        [this] { return gnmHeadSlidersLive(doc_); },
        "A new random face (the expression stays): a varied, natural face, never extreme. Click again for another; Reset "
        "Face goes back to the average.",
        "");
    add("head.reset_face", "Reset Face", ICON_LC_ROTATE_CCW,
        [this] {
            if (!modelMayChange(true) || !gnmHeadSlidersLive(doc_)) return;
            paramHead_ = doc_.parametricHead->params;
            std::fill(paramHead_.identity.begin(), paramHead_.identity.end(), 0.0f);
            paramHead_.feminine = 0.0f;
            paramHead_.ancestry.assign(kGnmAncestryNames.size(), kGnmAncestryDefault);
            paramHead_.strength = 1.0f;
            setGnmHeadShape(doc_, paramHead_);
        },
        [this] { return gnmHeadSlidersLive(doc_); },
        "Ancestry back to an even mix, Strength to 1, Masculine - Feminine and every face-shape slider back to 0: the "
        "average head.",
        "");
    add("head.reset_expression", "Reset Expression", ICON_LC_ROTATE_CCW,
        [this] {
            if (!modelMayChange(true) || !gnmHeadSlidersLive(doc_)) return;
            paramHead_ = doc_.parametricHead->params;
            std::fill(paramHead_.expression.begin(), paramHead_.expression.end(), 0.0f);
            setGnmHeadShape(doc_, paramHead_);
        },
        [this] { return gnmHeadSlidersLive(doc_); }, "Every mouth and eye slider back to 0: a neutral face.", "");
    add("head.apply", "Sculpt It", ICON_LC_CHECK,
        [this] {
            if (!gnmHeadSlidersLive(doc_)) return;
            paramHead_ = doc_.parametricHead->params;
            paramHeadApplied_ = paramHead_;
            paramHeadHasApplied_ = true;
            runCommand("new_parametric_head", {{"shape", paramList(paramHead_.identity)},
                                               {"expression", paramList(paramHead_.expression)},
                                               {"feminine", double(paramHead_.feminine)},
                                               {"ancestry", paramList(paramHead_.ancestry)},
                                               {"strength", double(paramHead_.strength)},
                                               {"levels", 2.0}});
        },
        [this] { return gnmHeadSlidersLive(doc_); },
        "Done shaping: divide the head twice (about 250,000 polygons, step down with the subdivision levels) so it is "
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
    paramHead_.ancestry.resize(kGnmAncestryNames.size(), kGnmAncestryDefault);
    runCommand("new_parametric_head",
               {{"shape", paramList(paramHead_.identity)},
                {"expression", paramList(paramHead_.expression)},
                {"feminine", double(paramHead_.feminine)},
                {"ancestry", paramList(paramHead_.ancestry)},
                {"strength", double(paramHead_.strength)}});
    auto& open = layout_.openSubpalettes; // show the sliders
    if (std::find(open.begin(), open.end(), "tool.param_head") == open.end()) open.push_back("tool.param_head");
    revealSection_ = "tool.param_head";
    if (const Action* a = actions().find("ui.palette.tool"); a && a->run) a->run();
}

void App::drawParamHeadContents() {
    const GnmHeadModel* m = gnmHeadModel();
    const bool live = m && gnmHeadSlidersLive(doc_);
    if (!live) {
        if (paramHeadHasApplied_) ui::ActionButton(*this, "head.shape_again", ImVec2(ImGui::GetContentRegionAvail().x, 0));
        dimText(tr("A realistic human head you shape with sliders, then sculpt."));
        ui::ActionButton(*this, "head.new", ImVec2(ImGui::GetContentRegionAvail().x, 0));
        return;
    }
    paramHead_ = doc_.parametricHead->params; // (the scene's own: a reopened project brings them back)
    paramHead_.identity.resize(m->identity.size(), 0.0f);
    paramHead_.expression.resize(m->expression.size(), 0.0f);
    paramHead_.ancestry.resize(kGnmAncestryNames.size(), kGnmAncestryDefault);
    bool changed = false;
    // A slider that shows its name and value inside; double-click puts it back to its default.
    auto sliderText = [&](float& v, const char* id, const char* fmt, float lo, float hi, float def = 0.0f) {
        ImGui::SetNextItemWidth(-1);
        ui::DefaultNext(double(def));
        const bool c = ui::SliderInside(id, &v, lo, hi, fmt);
        if (ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
            v = def;
            changed = true;
            // A double-click also opens the slider's typed-value field, which would write the old text back when it
            // closes: close it now, so 0 stays.
            if (ImGui::GetActiveID() == ImGui::GetItemID()) ImGui::ClearActiveID();
        }
        changed |= c;
    };
    auto slider = [&](float& v, const char* id, const char* label, int n) {
        char fmt[64];
        std::snprintf(fmt, sizeof fmt, "%s %d: %%.2f", label, n);
        sliderText(v, id, fmt, -kGnmParamLimit, kGnmParamLimit);
    };
    const float full = ImGui::GetContentRegionAvail().x;
    const float half = (full - ImGui::GetStyle().ItemSpacing.x) * 0.5f;
    // Sculpt It first, where it is seen at a glance however many sliders are open below (Shape Again takes this
    // place once it is done).
    ui::ActionButton(*this, "head.apply", ImVec2(full, 0));

    tray::GroupLabel(*this, "Face shape");
    {
        char fmt[96];
        std::snprintf(fmt, sizeof fmt, "%s: %%.2f", tr("Masculine - Feminine"));
        sliderText(paramHead_.feminine, "##headfeminine", fmt, -kGnmFeminineLimit, kGnmFeminineLimit);
        ui::HelpText("Masculine - Feminine", nullptr,
                     "-1 is the average masculine face's shape and 1 the average feminine one's, as the head model "
                     "learned them from real scans; 0 is in between, and out to -2 or 2 it goes as far again. "
                     "Double-click to put it back to 0.",
                     kHeadPath);
    }
    char id[48];
    dimText(tr("Ancestry"));
    ui::HelpText("Ancestry", nullptr,
                 "A mix of the four groups the head model was trained with (Google's GNM): African, Asian, European, "
                 "Middle Eastern. Each slider is a weight and only the proportions count; mixing them gives in-between "
                 "faces, and the shape sliders refine from there. The model learned these from scans, so the "
                 "differences are subtle, as between real people. Double-click a slider for the even mix.",
                 kHeadPath);
    for (size_t g = 0; g < kGnmAncestryNames.size(); ++g) {
        char fmt[96];
        std::snprintf(fmt, sizeof fmt, "%s: %%.2f", tr(kGnmAncestryNames[g]));
        std::snprintf(id, sizeof id, "##headancestry%zu", g);
        sliderText(paramHead_.ancestry[g], id, fmt, 0.0f, 1.0f, kGnmAncestryDefault);
    }
    {
        char fmt[96];
        std::snprintf(fmt, sizeof fmt, "%s: %%.2fx", tr("Strength"));
        sliderText(paramHead_.strength, "##headstrength", fmt, 0.0f, kGnmStrengthLimit, 1.0f);
        ui::HelpText("Strength", nullptr,
                     "Character: how far the face is from the average head, as a multiple of everything above and the "
                     "face shapes (1 is as set, 0 the average head, up to 3 a caricature). Random Face sets 1.5 so "
                     "random people look clearly different. Double-click to put it back to 1.",
                     kHeadPath);
    }
    ui::ActionButton(*this, "head.random", ImVec2(half, 0));
    ImGui::SameLine();
    ui::ActionButton(*this, "head.reset_face", ImVec2(half, 0));
    if (ImGui::TreeNode(tr("More face shapes"))) {
        ui::HelpText("Shape", nullptr,
                     "Each slider is one way real heads differ, from the scans the model was learned from: the first "
                     "ones change the most (overall size and proportions), later ones finer features. 0 is the "
                     "average; double-click a slider to put it back to 0.",
                     kHeadPath);
        const char* shapeLabel = tr("Shape");
        for (int i = 0; i < int(paramHead_.identity.size()); ++i) {
            std::snprintf(id, sizeof id, "##headshape%d", i);
            slider(paramHead_.identity[size_t(i)], id, shapeLabel, i + 1);
        }
        ImGui::TreePop();
    }

    tray::GroupLabel(*this, "Expression");
    // Named expressions: each sets every mouth and eye slider (fine-tune them below).
    // As many columns as the widest translated name allows (German and Russian get 2), so no name is cut off.
    const ImGuiStyle& st = ImGui::GetStyle();
    float widest = 0.0f;
    for (const auto& p : m->presets) widest = std::max(widest, ImGui::CalcTextSize(tr(p.name.c_str())).x);
    widest += 2.0f * st.FramePadding.x;
    const int columns =
        std::clamp(int(std::floor((full + st.ItemSpacing.x) / (widest + st.ItemSpacing.x))), 1, kPresetColumns);
    const float cell = (full - st.ItemSpacing.x * float(columns - 1)) / float(columns);
    paramHeadPresetsClipped_ = 0;
    paramHeadPresetsFrame_ = ImGui::GetFrameCount();
    for (size_t i = 0; i < m->presets.size(); ++i) {
        const GnmHeadModel::Preset& p = m->presets[i];
        if (i % size_t(columns)) ImGui::SameLine();
        if (ImGui::CalcTextSize(tr(p.name.c_str())).x + 2.0f * st.FramePadding.x > cell + 0.5f)
            ++paramHeadPresetsClipped_;
        char label[96];
        std::snprintf(label, sizeof label, "%s##headpreset%zu", tr(p.name.c_str()), i);
        const bool on = paramHead_.expression == p.expression;
        if (on) ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_ButtonActive));
        const bool pressed = ImGui::Button(label, ImVec2(cell, 0));
        // (UI test: the grid counts only while its last name is inside the panel's visible area, not scrolled off)
        if (i + 1 == m->presets.size() && !ImGui::IsRectVisible(ImGui::GetItemRectMin(), ImGui::GetItemRectMax()))
            paramHeadPresetsFrame_ = -100;
        if (pressed) {
            paramHead_.expression = p.expression;
            // A one-sided expression (a wink) needs each eye's own sliders.
            for (int e = 0; e < kGnmEyeCount; ++e)
                if (std::abs(p.expression[size_t(kGnmLeftEyeFirst + e)] -
                             p.expression[size_t(kGnmRightEyeFirst + e)]) > 0.05f)
                    paramHeadEyesLinked_ = false;
            changed = true;
        }
        if (on) ImGui::PopStyleColor();
    }
    ui::ActionButton(*this, "head.reset_expression", ImVec2(full, 0));
    if (ImGui::TreeNode(tr("Mouth and eye sliders"))) {
        const char* mouthLabel = tr("Mouth");
        for (int i = 0; i < kGnmMouthCount; ++i) {
            std::snprintf(id, sizeof id, "##headmouth%d", i);
            slider(paramHead_.expression[size_t(kGnmMouthFirst + i)], id, mouthLabel, i + 1);
            if (i == 0)
                ui::HelpText("Mouth", nullptr,
                             "Mouth, lips, jaw and cheeks, from the biggest movement to the smallest.", kHeadPath);
        }
        if (ImGui::Checkbox(tr("Both eyes alike##head"), &paramHeadEyesLinked_) && paramHeadEyesLinked_) {
            for (int i = 0; i < kGnmEyeCount; ++i)
                paramHead_.expression[size_t(kGnmRightEyeFirst + i)] =
                    paramHead_.expression[size_t(kGnmLeftEyeFirst + i)];
            changed = true;
        }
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
        ImGui::TreePop();
    }
    if (changed && modelMayChange(true)) setGnmHeadShape(doc_, paramHead_); // (a stroke that waited ends the sliders: it looks again)
}

} // namespace sf
