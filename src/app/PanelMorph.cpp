// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Tool > Morph: store the active Part's shape as its morph target, then blend back toward it with the Morph slider (live,
// one undo step when let go), per axis with Width / Height / Distance, or snap every vertex onto it with Project Morph.
// The target is the Part's morph target of Tool > Selection Sets, so the Morph brush pulls toward it too. It lives apart
// from the sculpt layers (a layer's offsets stay as they are; the morph moves the active layer's offsets like a brush does).
// Every button runs a morph_* command (core/SelectionSets.h), so each is one undo step.
#include "app/App.h"

#include "app/I18n.h"
#include "app/Ui.h"

namespace sf {

void App::drawMorphSection() {
    const SelectionSetList* list = doc_.mesh.selectionSets.get();
    const bool has = list && !list->morphTarget.empty() && list->find(list->morphTarget) >= 0;
    const float avail = ImGui::GetContentRegionAvail().x, spacing = ImGui::GetStyle().ItemSpacing.x;
    const float half = (avail - spacing) * 0.5f;
    const char* path = "Tool > Morph";

    if (ImGui::Button(tr("Store Morph Target##morph"), ImVec2(half, 0))) runCommand("morph_store");
    ui::HelpText("Store Morph Target", nullptr,
                 "Store this Part's shape as its morph target (storing again replaces it). One undo step; saved in the project.",
                 path);
    ImGui::SameLine();
    ImGui::BeginDisabled(!has);
    if (ImGui::Button(tr("Delete Morph Target##morph"), ImVec2(-1, 0))) {
        runCommand("morph_delete");
        morphSlider_ = 0.0f;
    }
    ImGui::EndDisabled();
    ui::HelpText("Delete Morph Target", nullptr, "Delete the stored shape (undo brings it back).", path);

    // Switch: the surface and the stored shape trade places (store the original, sculpt detail, Switch: the original is the
    // surface and the detailed version is the target the Morph brush brings back). Always drawn; greyed with the reason below.
    const std::string blocker = morphSwitchBlocker(doc_);
    ImGui::BeginDisabled(!blocker.empty());
    if (ImGui::Button(tr("Switch##morph"), ImVec2(-1, 0))) {
        if (doc_.sculptor.strokeActive()) endStroke();
        runCommand("morph_switch");
        morphSlider_ = 0.0f;
    }
    ImGui::EndDisabled();
    ui::HelpText("Switch", nullptr,
                 "Swap the surface with the stored Morph Target: the surface becomes the stored shape and the target becomes the "
                 "shape it was, so the Morph brush brings the other one back. Switch again to go back. Whole Part, positions "
                 "only, needs the same mesh. One undo step.",
                 path);
    if (!has) {
        ImGui::TextDisabled("%s", tr("No morph target yet: Store Morph Target saves the shape."));
        return;
    }

    if (!blocker.empty()) {
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextDisabled("%s", tr("Switch is off: the Morph Target doesn't fit this mesh (its topology changed)."));
        ImGui::PopTextWrapPos();
    }

    // Per-axis share of the move, for the slider, Apply and the Morph brush's whole-Part counterpart.
    ImGui::SetNextItemWidth(-1);
    ui::SliderInside("##morphwidth", &morphAxes_.width, 0.0f, 1.0f, "Width %.2f");
    ui::HelpText("Width", nullptr, "How much of the morph moves the surface along X (the Part's left to right). 0 keeps every X.", path);
    ImGui::SetNextItemWidth(-1);
    ui::SliderInside("##morphheight", &morphAxes_.height, 0.0f, 1.0f, "Height %.2f");
    ui::HelpText("Height", nullptr, "How much of the morph moves the surface along Y (up and down). 0 keeps every Y.", path);
    ImGui::SetNextItemWidth(-1);
    ui::SliderInside("##morphdistance", &morphAxes_.distance, 0.0f, 1.0f, "Distance %.2f");
    ui::HelpText("Distance", nullptr, "How much of the morph moves the surface along Z (toward and away from you). 0 keeps every Z.", path);

    // The Morph slider: the surface follows the drag from where it was (0) to the stored shape (1); letting go is one undo step.
    // The slider shows 0 again then: the surface is the new "current".
    ImGui::SetNextItemWidth(-1);
    ui::SliderInside("##morphblend", &morphSlider_, 0.0f, 1.0f, "Morph %.2f");
    const bool activated = ImGui::IsItemActivated(), active = ImGui::IsItemActive(), deactivated = ImGui::IsItemDeactivated();
    ui::HelpText("Morph", nullptr,
                 "Blend the surface from where it is (0) to the stored shape (1), within the mask. Letting go is one undo step.",
                 path);
    if (activated && !morphBlend_.active()) {
        if (doc_.sculptor.strokeActive()) endStroke();
        std::string err;
        if (morphBlend_.begin(doc_, morphAxes_, err)) clearLods();
        else status_ = err, lastCommandOk_ = false;
    }
    if (morphBlend_.active() && active) morphBlend_.set(doc_, morphSlider_);
    if (morphBlend_.active() && deactivated) {
        std::string msg;
        lastCommandOk_ = morphBlend_.commit(doc_, msg);
        status_ = msg;
        morphSlider_ = 0.0f;
    }
    if (!active && !morphBlend_.active()) morphSlider_ = 0.0f;

    if (ImGui::Button(tr("Apply##morph"), ImVec2(half, 0)))
        runCommand("morph_apply", {{"amount", 1.0},
                                   {"width", double(morphAxes_.width)},
                                   {"height", double(morphAxes_.height)},
                                   {"distance", double(morphAxes_.distance)}});
    ui::HelpText("Apply", nullptr,
                 "Move the whole surface all of the way to the stored shape (within the mask and the Width, Height and "
                 "Distance above). One undo step.",
                 path);
    ImGui::SameLine();
    if (ImGui::Button(tr("Project Morph##morph"), ImVec2(-1, 0))) runCommand("morph_project", {{"distance", double(morphReach_)}});
    ui::HelpText("Project Morph", nullptr,
                 "Move every vertex onto the nearest point of the stored shape's surface within Reach, so detail sculpted "
                 "since follows it. One undo step.",
                 path);
    ImGui::SetNextItemWidth(-1);
    ui::SliderInside("##morphreach", &morphReach_, 0.001f, 0.2f, "Reach %.3f");
    ui::HelpText("Reach", nullptr, "How far Project Morph searches, as a fraction of the Part's size.", path);
}

} // namespace sf
