// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Tool > Selection Sets: store, restore, rename, delete and combine named snapshots of the active Part's mask,
// face groups, vertex paint, visibility, UVs and shape; pick one as the Morph brush's target or morph toward it.
// Every button runs a selection_set_* command (core/SelectionSets.h), so each is one undo step. The list takes several
// picks (Ctrl+click toggles, Shift+click picks a range); Merge, Flatten, Delete and Wipe work on the picks.
// Tool > Stored Masks (after Viewport Look) is the same list narrowed to masks: only sets that hold a mask, Store keeps just the mask.
#include "app/App.h"

#include "app/I18n.h"
#include "app/Ui.h"

#include "core/Multires.h"
#include "core/SelectionSets.h"

#include <algorithm>
#include <cstdio>
#include <cstring>

namespace sf {

namespace {

struct ChannelToggle {
    uint32_t bit;
    const char* label; // shown, and the command's channel name
    const char* channel;
    const char* help;
};
constexpr ChannelToggle kToggles[] = {
    {kSetMask, "Mask##setch", "mask", "The mask (masked and partly masked vertices)."},
    {kSetFaceGroups, "Groups##setch", "facegroups", "The face groups."},
    {kSetVisibility, "Visibility##setch", "visibility", "Which faces are shown and which are hidden."},
    {kSetPaint, "Vertex Paint##setch", "paint", "The vertex paint colours."},
    {kSetUvs, "UVs##setch", "uvs", "The UV layout (only when the Part has UVs)."},
    {kSetMorph, "Shape##setch", "morph", "The shape itself: a morph target for the Morph brush and Morph to Set."},
};

std::string channelArg(uint32_t channels) {
    std::string out;
    for (const auto& t : kToggles)
        if (channels & t.bit) out += (out.empty() ? "" : ",") + std::string(t.channel);
    return out;
}

const char* const kModes[] = {"Replace", "Union", "Intersect", "Subtract"};
const char* const kModeArgs[] = {"replace", "union", "intersect", "subtract"};

} // namespace

void App::drawSelectionSetsSection(bool masksOnly) {
    const char* const area = masksOnly ? "Tool > Stored Masks" : "Tool > Selection Sets";
    const SelectionSetList* list = doc_.mesh.selectionSets.get();
    const float avail = ImGui::GetContentRegionAvail().x, spacing = ImGui::GetStyle().ItemSpacing.x;
    const float half = (avail - spacing) * 0.5f, third = (avail - 2.0f * spacing) / 3.0f;
    const float quarter = (avail - 3.0f * spacing) * 0.25f;
    // Stored Masks lists the sets that hold a mask; Selection Sets lists them all.
    auto listed = [&](const SelectionSet& s) { return !masksOnly || s.has(kSetMask); };

    // Stored masks bring back the mask only, whatever else the set holds.
    auto restoreSet = [&](const std::string& n) {
        Args a = {{"name", n}, {"mode", std::string(kModeArgs[setMode_])}};
        if (masksOnly) a["channels"] = std::string("mask");
        runCommand("selection_set_restore", a);
    };

    // Store: a name and the channels the new set holds.
    ImGui::SetNextItemWidth(avail - third - spacing);
    ImGui::InputText(masksOnly ? "##maskname" : "##setname", setNameBuffer_, sizeof setNameBuffer_);
    if (masksOnly)
        ui::HelpText("Mask name", nullptr, "Name of the stored mask Store makes; storing again with the same name replaces it.", area);
    else
        ui::HelpText("Set name", nullptr, "Name of the set Store makes; storing again with the same name replaces it.", area);
    ImGui::SameLine();
    if (ImGui::Button(tr(masksOnly ? "Store##stm" : "Store##selsets"), ImVec2(third, 0))) {
        std::string name = setNameBuffer_;
        if (name.empty()) name = masksOnly ? "Mask" : "Set";
        const std::string channels = masksOnly ? std::string("mask") : channelArg(setChannels_ ? setChannels_ : kSetMask);
        afterStrokes("store", [this, name, channels] {
            runCommand("selection_set_store", {{"name", name}, {"channels", channels}});
            if (lastCommandOk_) {
                selectedSet_ = name;
                setPicks_ = {name};
                // Suggest the next name ("Set 1" -> "Set 2").
                const size_t digits = name.find_last_not_of("0123456789");
                int n = digits + 1 < name.size() ? std::atoi(name.c_str() + digits + 1) + 1 : 2;
                const std::string stem = digits + 1 < name.size() ? name.substr(0, digits + 1) : name + " ";
                std::snprintf(setNameBuffer_, sizeof setNameBuffer_, "%s%d", stem.c_str(), n);
            }
        });
    }
    if (masksOnly)
        ui::HelpText("Store", nullptr,
                     "Store this Part's mask, soft edges included, as a named mask (one undo step). Stored masks restore at "
                     "any subdivision level and are saved in the project.",
                     area);
    else
        ui::HelpText("Store", nullptr,
                     "Store the checked channels of this Part as a named set (one undo step). Sets restore at any "
                     "subdivision level and are saved in the project.",
                     area);
    if (!masksOnly) {
        for (size_t i = 0; i < std::size(kToggles); ++i) {
            if (i % 3) ImGui::SameLine();
            bool on = (setChannels_ & kToggles[i].bit) != 0;
            if (ImGui::Checkbox(tr(kToggles[i].label), &on)) setChannels_ = on ? setChannels_ | kToggles[i].bit : setChannels_ & ~kToggles[i].bit;
            const std::string title(kToggles[i].label, std::strchr(kToggles[i].label, '#'));
            ui::HelpText(title.c_str(), nullptr, kToggles[i].help, area);
        }
        if (ImGui::Button(tr("From Visible##selsets"), ImVec2(half, 0))) {
            afterStrokes("store", [this] {
                runCommand("selection_set_from_visible");
                if (lastCommandOk_ && doc_.mesh.selectionSets) {
                    selectedSet_ = doc_.mesh.selectionSets->sets.back()->name;
                    setPicks_ = {selectedSet_};
                }
            });
        }
        ui::HelpText("From Visible", nullptr, "Quick set: store the faces shown right now (Visible, Visible 2, ...).", area);
        ImGui::SameLine();
    }
    ImGui::SetNextItemWidth(-1);
    ImGui::Combo(masksOnly ? "##maskmode" : "##setmode", &setMode_, kModes, int(std::size(kModes)));
    if (masksOnly)
        ui::HelpText("Load mode", nullptr,
                     "How Restore meets the current mask: Replace it, or Union (the larger of the two), Intersect or "
                     "Subtract the stored one.",
                     area);
    else
        ui::HelpText("Restore mode", nullptr,
                     "How Restore meets the current mask and visibility: Replace them, or Union, Intersect or "
                     "Subtract the set's. Combine uses the same mode (not Replace) to make a new set from two.",
                     area);

    // The sets.
    size_t shown = 0;
    if (list)
        for (const auto& s : list->sets) shown += listed(*s);
    if (!shown) {
        ImGui::TextDisabled("%s", tr(masksOnly ? "No stored masks yet: Store saves the mask." : "No sets yet: Store saves one."));
        return;
    }
    // The picks: only sets that still exist and are listed, the primary one among them.
    std::vector<std::string> order; // names as listed
    for (const auto& s : list->sets)
        if (listed(*s)) order.push_back(s->name);
    auto isListed = [&](const std::string& n) { return std::find(order.begin(), order.end(), n) != order.end(); };
    setPicks_.erase(std::remove_if(setPicks_.begin(), setPicks_.end(), [&](const std::string& n) { return !isListed(n); }),
                    setPicks_.end());
    if (!isListed(selectedSet_)) selectedSet_ = setPicks_.empty() ? order.front() : setPicks_.back();
    if (std::find(setPicks_.begin(), setPicks_.end(), selectedSet_) == setPicks_.end()) setPicks_.push_back(selectedSet_);
    auto picked = [&](const std::string& n) { return std::find(setPicks_.begin(), setPicks_.end(), n) != setPicks_.end(); };

    const float rowH = ImGui::GetTextLineHeightWithSpacing();
    const int rows = std::min<int>(int(order.size()), 6);
    std::string clicked;
    if (ImGui::BeginChild(masksOnly ? "##maskslist" : "##setlist", ImVec2(-1, rowH * float(rows) + ImGui::GetStyle().FramePadding.y * 2.0f),
                          ImGuiChildFlags_Borders)) {
        for (size_t i = 0; i < list->sets.size(); ++i) {
            const SelectionSet& s = *list->sets[i];
            if (!listed(s)) continue;
            const bool fits = selectionSetFits(doc_.mesh, s);
            std::string label = s.name;
            if (s.name == list->morphTarget) label += "  [morph]";
            label += (masksOnly ? "##mask" : "##set") + std::to_string(i);
            if (!fits) ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyle().Colors[ImGuiCol_TextDisabled]);
            if (ImGui::Selectable(label.c_str(), picked(s.name), ImGuiSelectableFlags_AllowDoubleClick)) {
                const ImGuiIO& io = ImGui::GetIO();
                if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
                    selectedSet_ = s.name;
                    setPicks_ = {s.name};
                    restoreSet(s.name);
                } else if (io.KeyShift) {
                    // Everything from the primary pick to this row.
                    const auto a = std::find(order.begin(), order.end(), selectedSet_), b = std::find(order.begin(), order.end(), s.name);
                    setPicks_.assign(std::min(a, b), std::max(a, b) + 1);
                } else if (ui::CtrlHeld()) {
                    if (picked(s.name) && setPicks_.size() > 1) setPicks_.erase(std::find(setPicks_.begin(), setPicks_.end(), s.name));
                    else if (!picked(s.name)) setPicks_.push_back(s.name);
                    selectedSet_ = setPicks_.back();
                } else {
                    setPicks_ = {s.name};
                    selectedSet_ = s.name;
                }
                clicked = s.name;
            }
            if (!fits) ImGui::PopStyleColor();
            if (ImGui::IsItemHovered()) {
                std::string tip = setChannelNames(s.channels);
                if (subdivLevelCount(doc_.mesh)) tip += "\nStored at Level " + std::to_string(s.level + 1);
                if (!fits) tip += "\nDoesn't fit this mesh (its topology changed)";
                tip += "\nDouble-click to restore";
                ImGui::SetTooltip("%s", tip.c_str());
            }
        }
    }
    ImGui::EndChild();
    if (!clicked.empty()) renamingSet_ = false;
    const int index = list->find(selectedSet_);
    const SelectionSet& sel = *list->sets[size_t(index)];
    const std::string name = sel.name; // (the list may change under the buttons below)
    std::string picks; // the picks in list order, joined with |
    for (const std::string& n : order)
        if (picked(n)) picks += (picks.empty() ? "" : "|") + n;
    const bool several = setPicks_.size() > 1;
    const size_t pos = size_t(std::find(order.begin(), order.end(), name) - order.begin());

    ImGui::BeginDisabled(several);
    if (ImGui::Button(tr(masksOnly ? "Restore##stm" : "Restore##selsets"), ImVec2(third, 0)))
        restoreSet(name);
    ImGui::EndDisabled();
    if (masksOnly)
        ui::HelpText("Restore", nullptr,
                     "Put the selected stored mask back, carried to the current subdivision level. One undo step.", area);
    else
        ui::HelpText("Restore", nullptr,
                     "Put the selected set's channels back (not its shape: Morph to Set does that), carried to the "
                     "current subdivision level. One undo step.",
                     area);
    ImGui::SameLine();
    ImGui::BeginDisabled(several);
    if (ImGui::Button(tr(masksOnly ? "Rename##stm" : "Rename##selsets"), ImVec2(third, 0))) {
        renamingSet_ = true;
        std::snprintf(setRenameBuffer_, sizeof setRenameBuffer_, "%s", name.c_str());
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    if (ImGui::Button(tr(masksOnly ? "Delete##stm" : "Delete##selsets"), ImVec2(third, 0))) {
        if (several) runCommand("selection_set_wipe", {{"names", picks}});
        else runCommand("selection_set_delete", {{"name", name}});
        setPicks_.clear();
        return;
    }
    ui::HelpText("Delete", nullptr, "Delete the selected sets (undo brings them back).", area);
    if (renamingSet_ && !several) {
        ImGui::SetNextItemWidth(avail - third - spacing);
        const bool enter = ImGui::InputText(masksOnly ? "##maskrename" : "##setrename", setRenameBuffer_, sizeof setRenameBuffer_,
                                            ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_AutoSelectAll);
        ImGui::SameLine();
        if (ImGui::Button(tr(masksOnly ? "OK##maskrename" : "OK##setrename"), ImVec2(third, 0)) || enter) {
            renamingSet_ = false;
            afterStrokes("rename", [this, name, to = std::string(setRenameBuffer_)] {
                runCommand("selection_set_rename", {{"name", name}, {"to", to}});
                if (lastCommandOk_) {
                    selectedSet_ = to;
                    setPicks_ = {selectedSet_};
                }
            });
            return;
        }
    }

    // Order, merge, flatten, wipe.
    ImGui::BeginDisabled(several || pos == 0);
    const bool up = ImGui::Button(tr(masksOnly ? "Up##stm" : "Up##selsets"), ImVec2(quarter, 0));
    ImGui::EndDisabled();
    if (up) {
        // One row up among the listed sets (the full list may hold unlisted ones between).
        runCommand("selection_set_move", {{"name", name}, {"position", double(list->find(order[pos - 1]) + 1)}});
        return;
    }
    ui::HelpText("Up", nullptr, "Move the selected set one place up the list. Order is kept in the project.", area);
    ImGui::SameLine();
    ImGui::BeginDisabled(several || pos + 1 >= order.size());
    const bool down = ImGui::Button(tr(masksOnly ? "Down##stm" : "Down##selsets"), ImVec2(quarter, 0));
    ImGui::EndDisabled();
    if (down) {
        runCommand("selection_set_move", {{"name", name}, {"position", double(list->find(order[pos + 1]) + 1)}});
        return;
    }
    ui::HelpText("Down", nullptr, "Move the selected set one place down the list. Order is kept in the project.", area);
    ImGui::SameLine();
    ImGui::BeginDisabled(!several);
    const bool merge = ImGui::Button(tr(masksOnly ? "Merge##stm" : "Merge##selsets"), ImVec2(quarter, 0));
    ImGui::EndDisabled();
    if (merge) {
        afterStrokes("merge", [this, picks, masksOnly] {
            runCommand("selection_set_merge", masksOnly ? Args{{"names", picks}, {"channels", std::string("mask")}} : Args{{"names", picks}});
            if (lastCommandOk_ && doc_.mesh.selectionSets) {
                selectedSet_ = doc_.mesh.selectionSets->sets.back()->name;
                setPicks_ = {selectedSet_};
            }
        });
        return;
    }
    ui::HelpText("Merge", nullptr,
                 "Make a new set from the picked ones (Ctrl+click or Shift+click to pick several): the larger of their "
                 "masks at every vertex, and the faces any of them shows. The picked sets stay.",
                 area);
    ImGui::SameLine();
    if (ImGui::Button(tr(masksOnly ? "Flatten##stm" : "Flatten##selsets"), ImVec2(quarter, 0))) {
        runCommand("selection_set_flatten", {{"names", picks}});
        return;
    }
    ui::HelpText("Flatten", nullptr,
                 "Make the picked sets' masks hard-edged: values from one half up become fully masked, the rest unmasked. "
                 "Their other channels stay.",
                 area);
    if (ImGui::Button(tr(masksOnly ? "Wipe All##stm" : "Wipe All##selsets"), ImVec2(-1, 0))) {
        runCommand("selection_set_wipe", {{"mask_only", masksOnly}});
        setPicks_.clear();
        return;
    }
    if (masksOnly)
        ui::HelpText("Wipe All", nullptr,
                     "Delete every stored mask (sets that also hold groups, paint, visibility, UVs or a shape stay). One "
                     "undo step.",
                     area);
    else
        ui::HelpText("Wipe All", nullptr, "Delete every set of this Part. One undo step.", area);

    // Combine with another set (by mask and visibility) into a new one.
    if (order.size() > 1 && !several) {
        if (!isListed(combineWith_) || combineWith_ == name)
            for (const std::string& n : order)
                if (n != name) {
                    combineWith_ = n;
                    break;
                }
        ImGui::SetNextItemWidth(avail - third - spacing);
        if (ImGui::BeginCombo(masksOnly ? "##maskcombinewith" : "##combinewith", combineWith_.c_str())) {
            for (const std::string& n : order)
                if (n != name && ImGui::Selectable(n.c_str(), n == combineWith_)) combineWith_ = n;
            ImGui::EndCombo();
        }
        ImGui::SameLine();
        ImGui::BeginDisabled(setMode_ == 0);
        if (ImGui::Button(tr(masksOnly ? "Combine##stm" : "Combine##selsets"), ImVec2(third, 0)))
            runCommand("selection_set_combine", {{"a", name}, {"b", combineWith_}, {"op", std::string(kModeArgs[setMode_])}});
        ImGui::EndDisabled();
        ui::HelpText("Combine", nullptr,
                     "Make a new set from the selected one and this one by their mask and visibility, with the mode "
                     "above (Union, Intersect or Subtract).",
                     area);
    }

    if (masksOnly) return;
    // The shape: the Morph brush's target, and Morph to Set.
    if (sel.has(kSetMorph) && !several) {
        const bool target = list->morphTarget == name;
        if (ImGui::Button(target ? tr("Clear Morph Target##selsets") : tr("Morph Target##selsets"), ImVec2(half, 0))) {
            afterStrokes("morph target", [this, name, target] {
                runCommand("selection_set_morph_target", {{"name", target ? std::string() : name}});
                if (lastCommandOk_ && !target)
                    if (const Action* a = actions_.find("brush.morph"); a && a->run) a->run(); // ready to brush toward it
            });
        }
        ui::HelpText("Morph Target", nullptr,
                     "Make this set's shape the Morph brush's target and pick the Morph brush: strokes pull the surface "
                     "back toward the stored shape (Alt pushes away), at any subdivision level.",
                     area);
        ImGui::SameLine();
        if (ImGui::Button(tr("Morph to Set##selsets"), ImVec2(half, 0)))
            runCommand("selection_set_morph", {{"name", name}, {"amount", double(morphAmount_)}});
        ui::HelpText("Morph to Set", nullptr,
                     "Move the whole surface toward the set's shape by the amount below, within the mask. One undo step.",
                     area);
        ImGui::SetNextItemWidth(-1);
        ui::SliderInside("##morphamount", &morphAmount_, -1.0f, 1.0f, "Amount %.2f");
    } else if (!several) {
        ImGui::TextDisabled("%s", tr("Store with Shape checked to morph toward a set."));
    }
}

} // namespace sf
