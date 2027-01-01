// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The Face group brush: a stroke on the model gives the triangles under the brush a face group (core/FaceGroups.h
// faceGroupDab). A mode beside the brushes, like the Quad Remesh Guides brush: picking any other brush, Esc or the
// Gizmo leaves it. Each stroke starts a new group, or paints with the group picked (Shift+click on the model, or C
// over it); Alt+drag takes the group under the press back to its neighbour. The brush card, the Tool > Face Groups
// section and the bottom shelf tile show the group's colour.
#include "app/App.h"

#include "app/I18n.h"
#include "app/Ui.h"
#include "core/FaceGroups.h"
#include "render/Renderer.h"

#include <IconsLucide.h>

#include <string>

namespace sf {

void App::registerFaceGroupBrushActions() {
    Action a;
    a.id = "brush.facegroup";
    a.label = "Face Group";
    a.icon = ICON_LC_SHAPES;
    a.palette = "Tool > Face Groups";
    a.run = [this] { setFaceGroupMode(!faceGroupMode_); };
    a.checked = [this] { return faceGroupMode_; };
    a.description = "The Face group brush: a stroke on the model gives the triangles under the brush a face group (a new "
                    "group each stroke, or the one you picked). Mask, hidden parts and symmetry are respected. Alt+drag "
                    "takes the group you press on back to its neighbour; Shift+click, or C over the model, picks a group "
                    "to paint with. Pick any brush to sculpt again.";
    actions_.add(std::move(a));
    auto add = [this](const char* id, const char* label, const char* icon, const char* description, std::function<void()> run,
                      std::function<bool()> checked = nullptr) {
        Action b;
        b.id = id;
        b.label = label;
        b.icon = icon;
        b.palette = "Tool > Face Groups";
        b.description = description;
        b.run = std::move(run);
        b.checked = std::move(checked);
        actions_.add(std::move(b));
    };
    add("facegroup.new_each_stroke", "New group each stroke", nullptr,
        "On: every stroke of the Face group brush makes a new face group. Off: strokes paint with the picked group "
        "(Shift+click a group on the model, or press C over it).",
        [this] { faceGroupNewPerStroke_ = !faceGroupNewPerStroke_; }, [this] { return faceGroupNewPerStroke_; });
    add("facegroup.pick", "Pick group", ICON_LC_PIPETTE,
        "Paint with the face group under the cursor (with the Face group brush: Shift+click it, or press C over it).",
        [this] { pickFaceGroupUnderCursor(); });
}

std::string App::leaveFaceGroup() {
    if (!faceGroupMode_) return "";
    faceGroupMode_ = false;
    return "Face group brush";
}

void App::prepareFaceGroups() {
    // A mesh without groups gets its array now (and its per-triangle data goes up whole, once) so that a press only paints:
    // the strokes after it re-send the few groups they change (Renderer::updateGroups).
    if (doc_.mesh.hasFaceGroups() || doc_.mesh.triangleCount() == 0) return;
    doc_.mesh.ensureFaceGroups();
    doc_.mesh.facesDirty = true;
}

void App::setFaceGroupMode(bool on) {
    if (on == faceGroupMode_) return;
    if (!on) {
        leaveFaceGroup();
        status_ = "Draw";
        return;
    }
    if (gizmoActive()) setGizmoMode(GizmoMode::Off);
    if (guidesMode_) setGuidesMode(false);
    if (edgesMode_) setEdgesMode(false);
    if (polyMode_) setPolyMode(false);
    leaveDrawModes();
    faceGroupMode_ = true;
    if (modelMayChange(false)) prepareFaceGroups(); // (on picking the brush, not in the first stroke's frames)
    faceGroupFrom_ = {brush_, doc_.activeBrush, paintMode_};
    renderSettings_.showFaceGroups = true; // (the brush is for what it shows; Groups in the right shelf turns it off)
    status_ = faceGroupNewPerStroke_
                  ? "Face group brush: each stroke makes a new group; Alt+drag takes one back; Shift+click picks a group to paint with"
                  : "Face group brush: painting with the picked group; Alt+drag takes one back; Shift+click picks another";
}

void App::syncFaceGroupMode() {
    // Picking a brush (picker, shelf, keys, Library), Paint or the Gizmo leaves the Face group brush.
    if (faceGroupMode_ && drag_ != Drag::Stroke &&
        (brush_ != faceGroupFrom_.brush || doc_.activeBrush != faceGroupFrom_.recipe || paintMode_ != faceGroupFrom_.paint ||
         gizmoActive() || guidesMode_ || edgesMode_ || polyMode_))
        leaveFaceGroup();
}

uint32_t App::faceGroupShown() {
    if (!faceGroupNewPerStroke_) return faceGroupCurrent_;
    const Mesh& m = doc_.mesh;
    const std::array<uint64_t, 4> key = {doc_.undo.revision() + 1, uint64_t(m.triangles.size()), uint64_t(m.facegroups.size()),
                                         uint64_t(doc_.activePart)};
    if (key != faceGroupShownKey_) {
        faceGroupShownKey_ = key;
        faceGroupShown_ = nextFaceGroupId(m);
    }
    return faceGroupShown_;
}

void App::pickFaceGroup(uint32_t group) {
    faceGroupCurrent_ = group;
    faceGroupNewPerStroke_ = false;
    status_ = "Face group " + std::to_string(group) + ": strokes paint with it (New group each stroke, in Tool > Face Groups, "
              "starts a new one every stroke again)";
}

void App::pickFaceGroupUnderCursor() {
    doc_.syncBvh();
    RayHit hit;
    if (!pick(mouseX_, mouseY_, hit)) {
        status_ = "Face group: nothing under the cursor";
        return;
    }
    pickFaceGroup(doc_.mesh.facegroupAt(hit.triangle));
}

void App::beginSurfaceStroke(float x, float y, const RayHit& hit, SDL_Keymod mod) {
    if (!faceGroupMode_) beginStroke(x, y, hit);
    else if (mod & SDL_KMOD_SHIFT) pickFaceGroup(doc_.mesh.facegroupAt(hit.triangle)); // Shift+click: pick its group
    else beginFaceGroupStroke(x, y, hit);
}

void App::beginFaceGroupStroke(float x, float y, const RayHit& hit) {
    refreshSymmetryPivot();
    // Alt (and the pen's eraser end, set to Invert) takes back the group the stroke starts on, to its neighbour.
    strokeInvert_ = (inputMods() & SDL_KMOD_ALT) != 0 || (erasing() && eraserAction() == PenAction::Invert);
    uint32_t group = faceGroupNewPerStroke_ ? nextFaceGroupId(doc_.mesh) : faceGroupCurrent_;
    if (strokeInvert_) group = doc_.mesh.facegroupAt(hit.triangle);
    prepareFaceGroups(); // (a mesh that got here without them: another Part, a new mesh)
    // Groups are not layered: the stroke always targets the base (a layer's weight never stops it).
    meshReadOver();
    if (!doc_.sculptor.beginStroke(doc_.mesh, strokeInvert_ ? "Take Back Face Group" : "Face Group", -1)) return;
    strokeFaceGroup_ = true;
    strokeFaceGroupId_ = group;
    if (!strokeInvert_) faceGroupCurrent_ = group;
    strokeMask_ = false;
    strokePaint_ = false; // face group strokes never paint or sculpt
    strokeColourSmooth_ = false;
    strokeSculpt_ = true;
    paintSnapshot_.reset();
    strokeBrush_ = BrushType::Standard;
    strokeSlot_ = ModifierSlot::None;
    haveLastDab_ = false;
    drag_ = Drag::Stroke;
    ++strokesBegun_;
    lastX_ = x;
    lastY_ = y;
    strokePath_.reset(x, y);
    dabQueue_.clear();
    lazyMouse_.reset(glm::vec2(x, y));
    steadyCursor_ = glm::vec2(x, y);
    precision_.reset(glm::vec2(x, y));
    precisionActive_ = false;
    pickSmoother_.reset();
    strokeCurve_ = PressurePoints(); // (the tablet's curve only)
    asyncStroke_ = false;            // (the frame loop places every dab: the mesh is not moved, the cost is the lookup)
    firstDab(x, y);
}

void App::drawFaceGroupBrushControls() {
    ui::ActionButton(*this, "brush.facegroup", ImVec2(-1, 0));
    if (!faceGroupMode_) return;
    const glm::vec3 c = linearToSrgb(facegroupColor(faceGroupShown()));
    const float h = ImGui::GetFrameHeight();
    ImGui::ColorButton("##facegroup_swatch", ImVec4(c.x, c.y, c.z, 1.0f),
                       ImGuiColorEditFlags_NoTooltip | ImGuiColorEditFlags_NoPicker | ImGuiColorEditFlags_NoAlpha, ImVec2(h, h));
    ImGui::SameLine();
    if (faceGroupNewPerStroke_) ImGui::TextDisabled("%s", tr("The next stroke makes a new group"));
    else ImGui::TextDisabled(tr("Painting with group %u"), faceGroupCurrent_);
    ui::ActionButton(*this, "facegroup.new_each_stroke", ImVec2(-1, 0));
}

} // namespace sf
