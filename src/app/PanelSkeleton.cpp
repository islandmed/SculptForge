// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Skeleton and Pose in the app (core/Skeleton.h; requested by Hameron): Parts panel > Skeleton for a Part imported with a
// skeleton, its joints drawn over the view, Pose joints (a click picks a joint, the gizmo's rings turn it), X symmetry by
// joint name, and the pose buttons (reset, rest, apply as a new Part, presets, remove).
#include "app/App.h"
#include "app/Theme.h"
#include "app/Ui.h"

#include "core/Skeleton.h"
#include "core/Undo.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace sf {

namespace {

glm::quat placeRotation(const glm::mat4& m) {
    glm::mat3 r(m);
    for (int c = 0; c < 3; ++c) {
        const float l = glm::length(r[c]);
        r[c] = l > 1e-20f ? r[c] / l : glm::vec3(c == 0, c == 1, c == 2);
    }
    if (glm::determinant(r) < 0.0f) r[0] = -r[0]; // (a mirrored placement: its turn without the reflection)
    return glm::normalize(glm::quat_cast(r));
}

// The pose the view shows: the drag's while one is going on.
const std::vector<glm::quat>& shownPose(bool dragging, const std::vector<glm::quat>& live, const SkinRig& rig) {
    return dragging && live.size() == rig.pose.size() ? live : rig.pose;
}

} // namespace

bool App::skeletonPosing() const { return skel_.posing && gizmoActive() && skinFits(doc_.mesh); }

void App::setSkeletonPosing(bool on) {
    skel_.posing = on && skinFits(doc_.mesh);
    if (!skel_.posing) return;
    skel_.show = true;
    if (skel_.part != doc_.activePartInfo().id || skel_.joint < 0 || size_t(skel_.joint) >= doc_.mesh.skin->skeleton->joints.size()) {
        skel_.part = doc_.activePartInfo().id;
        skel_.joint = 0;
    }
    if (gizmo_.mode != GizmoMode::Rotate && gizmo_.mode != GizmoMode::All) setGizmoMode(GizmoMode::Rotate);
    gizmo_.pivotPlaced = false;
    status_ = "Pose joints: click a joint, turn it with the rings";
}

bool App::skeletonJointScreen(int joint, ImVec2& out) const {
    if (!skinFits(doc_.mesh)) return false;
    const SkinRig& rig = *doc_.mesh.skin;
    const Skeleton& s = *rig.skeleton;
    if (joint < 0 || size_t(joint) >= s.joints.size()) return false;
    const std::vector<glm::mat4> world = jointTransforms(s, shownPose(skel_.dragging, skel_.live, rig));
    const glm::vec3 at(doc_.activePartInfo().transform * glm::vec4(glm::vec3(world[size_t(joint)][3]), 1.0f));
    return gizmoProject(at, out);
}

int App::skeletonJointAt(float x, float y) const {
    if (!skinFits(doc_.mesh)) return -1;
    const SkinRig& rig = *doc_.mesh.skin;
    const std::vector<glm::mat4> world = jointTransforms(*rig.skeleton, shownPose(skel_.dragging, skel_.live, rig));
    const glm::mat4& place = doc_.activePartInfo().transform;
    const float reach = 9.0f * uiScale_;
    int best = -1;
    float bestD = reach * reach;
    for (size_t j = 0; j < world.size(); ++j) {
        ImVec2 p;
        if (!gizmoProject(glm::vec3(place * glm::vec4(glm::vec3(world[j][3]), 1.0f)), p)) continue;
        const float d = (p.x - x) * (p.x - x) + (p.y - y) * (p.y - y);
        if (d <= bestD) { // (ties: the deeper joint, a hand over its wrist)
            bestD = d;
            best = int(j);
        }
    }
    return best;
}

bool App::skeletonGizmoPivot(glm::vec3& out) const {
    if (!skeletonPosing() || skel_.part != doc_.activePartInfo().id) return false;
    const SkinRig& rig = *doc_.mesh.skin;
    if (skel_.joint < 0 || size_t(skel_.joint) >= rig.skeleton->joints.size()) return false;
    const std::vector<glm::mat4> world = jointTransforms(*rig.skeleton, shownPose(skel_.dragging, skel_.live, rig));
    out = glm::vec3(doc_.activePartInfo().transform * glm::vec4(glm::vec3(world[size_t(skel_.joint)][3]), 1.0f));
    return true;
}

bool App::skeletonGizmoBegin(bool rotate) {
    if (!skeletonPosing()) return false;
    if (skel_.part != doc_.activePartInfo().id || skel_.joint < 0 ||
        size_t(skel_.joint) >= doc_.mesh.skin->skeleton->joints.size()) {
        status_ = "Pick a joint first: click one of the dots";
        return true;
    }
    if (!rotate) {
        status_ = "Joints turn: drag a ring (Rotate)";
        return true;
    }
    const SkinRig& rig = *doc_.mesh.skin;
    const Skeleton& s = *rig.skeleton;
    skel_.start = rig.pose;
    skel_.live = rig.pose;
    skel_.mirror = symmetry_.x ? s.mirror[size_t(skel_.joint)] : -1;
    const std::vector<glm::mat4> world = jointTransforms(s, rig.pose);
    skel_.frame = jointFrame(s, world, skel_.joint);
    skel_.mirrorFrame = jointFrame(s, world, skel_.mirror);
    skel_.place = doc_.activePartInfo().transform;
    std::vector<int> changing{skel_.joint};
    if (skel_.mirror >= 0) changing.push_back(skel_.mirror);
    skel_.parts.clear();
    skel_.sessions.clear();
    for (int i : skeletonParts(doc_)) {
        PoseSession session;
        if (!session.begin(doc_.partMesh(i), changing)) continue; // (one with no moving points still takes the turn)
        skel_.parts.push_back(i);
        skel_.sessions.push_back(std::move(session));
    }
    skel_.dragging = true;
    gizmo_.parts.clear();
    gizmo_.sessions.clear();
    gizmo_.wholeParts.clear();
    gizmo_.gpu.clear();
    gizmo_.gpuModel = glm::mat4(1.0f);
    gizmo_.pending = false;
    drag_ = Drag::Gizmo;
    return true;
}

void App::skeletonGizmoApply(const MeshTransform& t) {
    if (!skel_.dragging) return;
    // The turn in the Part's own space (a moved linked copy turns with its placement).
    const glm::quat place = placeRotation(skel_.place);
    const glm::quat q = glm::normalize(glm::inverse(place) * t.rotate * place);
    std::vector<glm::quat> pose = skel_.start;
    const size_t j = size_t(skel_.joint);
    if (j >= pose.size()) return;
    pose[j] = glm::normalize(glm::inverse(skel_.frame) * q * skel_.frame * skel_.start[j]);
    if (skel_.mirror >= 0) {
        const size_t m = size_t(skel_.mirror);
        pose[m] = glm::normalize(glm::inverse(skel_.mirrorFrame) * mirrorRotationX(q) * skel_.mirrorFrame * skel_.start[m]);
    }
    skel_.live = pose;
    skel_.turn = q;
    for (size_t k = 0; k < skel_.sessions.size(); ++k) skel_.sessions[k].apply(doc_.partMesh(skel_.parts[k]), pose);
}

void App::skeletonGizmoEnd(const std::string& readout) {
    if (!skel_.dragging) return;
    skel_.dragging = false;
    const Skeleton& s = *doc_.mesh.skin->skeleton;
    std::string label = "Pose " + s.joints[size_t(skel_.joint)].name;
    if (skel_.mirror >= 0) label += " (and " + s.joints[size_t(skel_.mirror)].name + ")";
    size_t moved = 0;
    {
        UndoBatchScope batch; // the figure's Parts as one undo step
        for (size_t k = 0; k < skel_.sessions.size(); ++k) {
            const int i = skel_.parts[k];
            const size_t n = skel_.sessions[k].movingVertices();
            UndoRecord r = skel_.sessions[k].finish(doc_.partMesh(i), doc_.partBvh(i), label);
            if (r.empty()) continue;
            doc_.partUndo(i).push(std::move(r));
            moved += n;
        }
    }
    skel_.sessions.clear();
    skel_.parts.clear();
    skel_.live.clear();
    if (moved == 0) return;
    status_ = label + " " + readout + ": " + vertexCountText(moved);
    // The console shows the drag as the command that repeats it (the turn about the joint, in the Part's axes).
    Args args;
    args["joint"] = s.joints[size_t(skel_.joint)].path;
    const glm::vec3 turn = eulerDegrees(skel_.turn);
    char buf[96];
    std::snprintf(buf, sizeof buf, "%.4g,%.4g,%.4g", double(turn.x), double(turn.y), double(turn.z));
    args["rotate"] = std::string(buf);
    if (skel_.mirror >= 0) args["symmetry"] = true;
    consoleEcho("skeleton_pose", args, {true, status_});
    updateTitle();
}

void App::drawSkeletonOverlay() {
    if (!skel_.show || !skinFits(doc_.mesh) || !doc_.activePartInfo().visible) return;
    const SkinRig& rig = *doc_.mesh.skin;
    const Skeleton& s = *rig.skeleton;
    const std::vector<glm::mat4> world = jointTransforms(s, shownPose(skel_.dragging, skel_.live, rig));
    const glm::mat4& place = doc_.activePartInfo().transform;
    const CanvasRect cr = canvasRect();
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    const float u = uiScale_;
    dl->PushClipRect(ImVec2(cr.x, cr.y), ImVec2(cr.x + cr.w, cr.y + cr.h), true);
    std::vector<ImVec2> at(s.joints.size());
    std::vector<uint8_t> on(s.joints.size(), 0);
    for (size_t j = 0; j < s.joints.size(); ++j)
        on[j] = gizmoProject(glm::vec3(place * glm::vec4(glm::vec3(world[j][3]), 1.0f)), at[j]);
    const bool posing = skeletonPosing() && skel_.part == doc_.activePartInfo().id;
    const int selected = posing && skel_.joint >= 0 && size_t(skel_.joint) < s.joints.size() ? skel_.joint : -1;
    const int mirror = selected >= 0 && symmetry_.x ? s.mirror[size_t(selected)] : -1;
    const std::vector<uint8_t> branch = selected >= 0 ? s.branch(std::vector<int>{selected}) : std::vector<uint8_t>();
    const bool hoverOk = posing && !ImGui::GetIO().WantCaptureMouse && cr.contains(mouseX_, mouseY_) && drag_ == Drag::None;
    const int hover = hoverOk ? skeletonJointAt(mouseX_, mouseY_) : -1;
    const ImU32 bone = IM_COL32(235, 235, 235, posing ? 200 : 110), shade = IM_COL32(20, 20, 20, 160);
    const ImU32 accent = theme::u32(theme::accent);
    for (size_t j = 0; j < s.joints.size(); ++j) {
        const int p = s.joints[j].parent;
        if (p < 0 || !on[j] || !on[size_t(p)]) continue;
        const bool hot = !branch.empty() && branch[j];
        dl->AddLine(at[size_t(p)], at[j], shade, 3.5f * u);
        dl->AddLine(at[size_t(p)], at[j], hot ? accent : bone, (hot ? 2.0f : 1.5f) * u);
    }
    for (size_t j = 0; j < s.joints.size(); ++j) {
        if (!on[j]) continue;
        const bool sel = int(j) == selected, other = int(j) == mirror, hot = int(j) == hover;
        const float r = (sel || hot ? 5.0f : 3.5f) * u;
        const ImU32 col = sel ? IM_COL32(255, 170, 60, 245) : hot ? IM_COL32(120, 200, 255, 245)
                          : other ? IM_COL32(255, 210, 150, 220) : IM_COL32(235, 235, 235, posing ? 230 : 140);
        dl->AddCircleFilled(at[j], r, col, 14);
        dl->AddCircle(at[j], r, shade, 14, 1.0f * u);
    }
    if (hover >= 0 && hover != selected) {
        const std::string& name = s.joints[size_t(hover)].name;
        dl->AddText(ImVec2(at[size_t(hover)].x + 8.0f * u, at[size_t(hover)].y - 18.0f * u), IM_COL32(240, 240, 240, 255),
                    name.c_str());
    }
    dl->PopClipRect();
}

void App::drawSkeletonControls(float half) {
    if (!doc_.mesh.skin) return;
    ImGui::SeparatorText(tr("Skeleton"));
    if (!skinFits(doc_.mesh)) {
        ImGui::TextWrapped("%s", tr("The skeleton's weights fit another version of this mesh (before a remesh or at another level)."));
        if (ImGui::Button(tr("Remove skeleton"), ImVec2(-1, 0))) runCommand("skeleton_remove");
        return;
    }
    const SkinRig& rig = *doc_.mesh.skin;
    const Skeleton& s = *rig.skeleton;
    if (skel_.part != doc_.activePartInfo().id) {
        skel_.part = doc_.activePartInfo().id;
        skel_.joint = 0;
    }
    bool posing = skel_.posing && gizmoActive();
    if (ImGui::Checkbox(tr("Pose joints"), &posing)) setSkeletonPosing(posing);
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal))
        ImGui::SetTooltip("%s", tr("Click a joint in the view and turn it with the gizmo's rings; X symmetry turns the other side too"));
    ui::PinControl("Pose joints");
    ImGui::SameLine();
    ImGui::Checkbox(tr("Show joints"), &skel_.show);
    ui::PinControl("Show joints");
    ImGui::Checkbox(tr("Symmetry follows bind pose"), &skel_.bindSymmetry);
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal))
        ImGui::SetTooltip("%s", tr("While the Part is posed, a mirrored stroke lands where the other side is in the bind pose (the other arm, the other side of a leaning chest), not across the world plane"));
    ui::PinControl("Symmetry follows bind pose");
    // The selected joint (a list too: a joint inside the mesh, or one too small to click).
    const int joint = std::clamp(skel_.joint, 0, int(s.joints.size()) - 1);
    ImGui::SetNextItemWidth(-1);
    if (ImGui::BeginCombo("##skeleton_joint", s.joints[size_t(joint)].name.c_str(), ImGuiComboFlags_HeightLarge)) {
        for (size_t j = 0; j < s.joints.size(); ++j) {
            int depth = 0;
            for (int p = s.joints[j].parent; p >= 0 && depth < 12; p = s.joints[size_t(p)].parent) ++depth;
            ImGui::Indent(float(depth) * 6.0f * uiScale_ + 0.01f);
            ImGui::PushID(int(j));
            if (ImGui::Selectable(s.joints[j].name.c_str(), int(j) == joint)) {
                skel_.joint = int(j);
                if (!skel_.posing) setSkeletonPosing(true);
                gizmo_.pivotPlaced = false;
            }
            ImGui::PopID();
            ImGui::Unindent(float(depth) * 6.0f * uiScale_ + 0.01f);
        }
        ImGui::EndCombo();
    }
    if (ImGui::Button(tr("Reset pose"), ImVec2(half, 0))) runCommand("skeleton_reset");
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal)) ImGui::SetTooltip("%s", tr("Back to the bind pose the mesh was made in"));
    ui::PinControl("Reset pose");
    ImGui::SameLine();
    if (ImGui::Button(tr("Rest pose"), ImVec2(half, 0))) runCommand("skeleton_rest");
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal)) ImGui::SetTooltip("%s", tr("The rest pose the file gives the skeleton"));
    ui::PinControl("Rest pose");
    if (ImGui::Button(tr("Save pose..."), ImVec2(half, 0))) saveSkeletonPoseDialog();
    ui::PinControl("Save pose...");
    ImGui::SameLine();
    if (ImGui::Button(tr("Load pose..."), ImVec2(half, 0))) loadSkeletonPoseDialog();
    ui::PinControl("Load pose...");
    ImGui::BeginDisabled(rig.atBind());
    if (ImGui::Button(tr("Apply as Part"), ImVec2(half, 0))) runCommand("skeleton_apply");
    ImGui::EndDisabled();
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled | ImGuiHoveredFlags_DelayNormal))
        ImGui::SetTooltip("%s", tr("A copy of the posed Part as a new Part; this one keeps its skeleton and pose"));
    ui::PinControl("Apply as Part");
    ImGui::SameLine();
    if (ImGui::Button(tr("Remove skeleton"), ImVec2(half, 0))) runCommand("skeleton_remove");
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal))
        ImGui::SetTooltip("%s", tr("Take the skeleton off; the mesh stays as posed"));
    ui::PinControl("Remove skeleton");
}

} // namespace sf
