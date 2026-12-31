// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Face groups and visibility UI: the Tools panel section and the classic
// Ctrl+Shift viewport gestures (click to isolate / hide a group or show all,
// drag a rectangle or lasso to hide outside or, with Alt, inside it; the
// shape is tracked and drawn by Selection.cpp). Every action goes through
// the command registry (see core/Face groups.cpp).
#include "app/App.h"

#include <algorithm>

#include "app/Theme.h"
#include "app/Ui.h"
#include "app/I18n.h"

#include "core/EdgeSelect.h"
#include "core/FaceGroups.h"
#include "core/Masking.h"

namespace sf {

namespace {

bool ctrlShiftDown(SDL_Keymod mod) {
    return (mod & (SDL_KMOD_CTRL | SDL_KMOD_GUI)) != 0 && (mod & SDL_KMOD_SHIFT) != 0;
}

} // namespace

bool App::facegroupMouseDown(float x, float y, SDL_Keymod mod) {
    settleHideLatch(); // (a latch another brush ended this frame)
    if (cutPolylineMouseDown(x, y, mod)) return true; // Cut Polyline places points (PanelCut.cpp)
    if (!ctrlShiftDown(mod) || previewLod_ >= 0) return false;
    // Ctrl+Shift+drag a gizmo scale handle inflates (Gizmo.cpp): the handle comes before the hide box.
    if (gizmoActive()) {
        const GizmoHandle h = gizmoHandleAt(x, y);
        if (h >= GizmoHandle::ScaleX && h <= GizmoHandle::ScaleUniform) return false;
    }
    beginSelection(x, y, SelectTarget::Hide, hideShape_);
    return true;
}

void App::facegroupMouseUp() {
    const bool alt = (inputMods() & SDL_KMOD_ALT) != 0;
    if (!selectMoved_) {
        // Click: on a fully visible mesh show only the group under the cursor; on a partly
        // hidden one hide it (the group that is all that's left: invert the visibility). Alt always hides it,
        // the empty canvas shows everything.
        doc_.syncBvh();
        RayHit hit;
        if (!pick(selectPath_.front().x, selectPath_.front().y, hit)) {
            if (doc_.mesh.hasHidden()) runCommand("show_all");
            return;
        }
        const uint32_t group = doc_.mesh.facegroupAt(hit.triangle);
        if (facegroupIsolated(doc_.mesh, group)) runCommand("invert_visibility");
        else if (alt || doc_.mesh.hasHidden()) runCommand("hide_facegroup", {{"group", double(group)}});
        else runCommand("isolate_facegroup", {{"group", double(group)}});
        return;
    }
    // Drag: keep the inside of the rectangle or lasso, or with Alt hide it. A shape around nothing (dragged on
    // the background) reverses the visibility instead.
    // The mirror image of the shape counts too with X / Y / Z symmetry on, as with MaskLasso / MaskRect (#51).
    Args args = withSymmetryArgs({{"inside", alt}, {"touching", hideTouching_}});
    const bool waits = strokesWaiting();
    if (waits && !alt) args[kOrInvert] = true; // (what it holds is known once the strokes are on the mesh: runDrainQueue)
    if (runSelection("hide_rect", "hide_lasso", std::move(args)) && !waits && !lastCommandOk_ && !alt && doc_.mesh.hasHidden())
        runCommand("invert_visibility");
}

void App::perTriangleNote() {
    if (Renderer::perTriangleViews()) return;
    ImGui::PushTextWrapPos(0.0f); // (wrapped at the panel's edge)
    ImGui::TextDisabled("%s", tr("Not shown with this device's graphics (OpenGL ES 3.0) yet."));
    ImGui::PopTextWrapPos();
}

void App::drawFaceGroupsSection() {
    perTriangleNote();
    drawFaceGroupBrushControls(); // the Face group brush (PanelFaceGroupBrush.cpp)
    ImGui::Checkbox(tr("Show face groups"), &renderSettings_.showFaceGroups);
    ui::PinControl("Show face groups");
    ImGui::SameLine();
    const Mesh& m = doc_.mesh;
    const std::array<uint64_t, 6> key = {doc_.undo.revision() + 1, uint64_t(doc_.modified), m.triangles.size(),
                                         m.facegroups.size(), uint64_t(reinterpret_cast<uintptr_t>(m.facegroups.data())),
                                         uint64_t(reinterpret_cast<uintptr_t>(m.hidden.data())) ^ m.hidden.size()};
    if (key != visibleGroupsKey_) {
        visibleGroupsKey_ = key;
        visibleGroups_ = visibleFaceGroupCount(m);
    }
    ImGui::TextDisabled(tr("%zu"), visibleGroups_);
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", tr("Visible face groups"));

    // Grouping buttons switch the face group colours on so the result is visible.
    auto group = [this](const char* command, const Args& args = {}) {
        runCommand(command, args);
        renderSettings_.showFaceGroups = true;
    };
    const float half = (ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x) * 0.5f;
    if (ImGui::Button(tr("By normals"), ImVec2(half, 0)))
        group("facegroup_auto_by_normals", {{"angle", double(facegroupAngle_)}});
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", tr("New group wherever the surface turns more than the angle"));
    ui::PinControl("By normals");
    ImGui::SameLine();
    ImGui::SetNextItemWidth(-1);
    ui::SliderInside("##pgangle", &facegroupAngle_, 1.0f, 90.0f, "Angle %.0f deg");
    ui::PinControl("Normals angle");
    if (ImGui::Button(tr("By pieces"), ImVec2(half, 0))) group("facegroup_by_connectivity");
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", tr("One group per disconnected piece"));
    ui::PinControl("By pieces");
    ImGui::SameLine();
    if (ImGui::Button(tr("From mask"), ImVec2(half, 0))) group("facegroup_from_mask");
    if (ImGui::IsItemHovered() || ui::HoveredOrFocused(ImGui::GetItemID())) previewFromMask(); // (focus: keyboard navigation only, a click leaves it on the button)
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", tr("Masked triangles become a new group"));
    ui::PinControl("From mask");
    if (ImGui::Button(tr("Merge visible"), ImVec2(half, 0))) group("facegroup_merge_visible");
    ui::PinControl("Merge visible");
    ImGui::SameLine();
    if (ImGui::Button(tr("Clear groups"), ImVec2(half, 0))) runCommand("facegroup_clear");
    ui::PinControl("Clear groups");
    ui::ActionButton(*this, "facegroup.uv_groups", ImVec2(half, 0));
    drawGroupBordersSection(false); // Smooth group borders: a clean curve along every border (PanelDeform.cpp)
}

// The faces From Mask (and Ctrl+W) would take, outlined and tinted while its button is hovered or focused. The list comes
// from trianglesFromMask, the very rule the command runs, so the preview cannot drift from the result. It is worked out
// once per document change and freed when the pointer leaves; nothing runs while no button asks.
void App::drawFromMaskPreview() {
    FromMaskPreview& pv = fromMaskPreview_;
    pv.drawn = 0;
    if (ImGui::GetFrameCount() - pv.hotFrame > 1) { // (a frame's grace: the button draws after this overlay)
        if (!pv.tris.empty() || pv.key != ~0ull) {
            pv.tris = {};
            pv.faces = 0;
            pv.key = ~0ull;
        }
        return;
    }
    const Mesh& m = doc_.mesh;
    if (!doc_.activePartInfo().visible || m.triangleCount() == 0) return;
    const uint64_t key = (doc_.undo.revision() * 1000003ull + m.triangleCount()) * 1000003ull + m.mask.size() +
                         (m.micro ? 7919ull * m.micro->mask.size() : 0ull) + (m.hasHidden() ? 104729ull : 0ull);
    if (key != pv.key) {
        pv.key = key;
        pv.tris = trianglesFromMask(m);
        pv.faces = 0;
        for (uint32_t t : pv.tris) {
            const uint32_t u = m.quadPartnerAt(t);
            if (u == Mesh::kNoQuad || t < u || m.triangleHidden(u)) ++pv.faces; // (a quad counts at its lower half)
        }
    }
    if (pv.tris.empty()) return;

    drawFaceTint(pv.tris, &pv.drawn);
}

void App::drawFaceTint(const std::vector<uint32_t>& tris, size_t* drawn) {
    const Mesh& m = doc_.mesh;
    const CanvasRect cr = canvasRect();
    const glm::vec3 eye = partCamera().position();
    ImDrawList* dl = ImGui::GetBackgroundDrawList(); // under the panels, over the model
    dl->PushClipRect(ImVec2(cr.x, cr.y), ImVec2(cr.x + cr.w, cr.y + cr.h), true);
    const float s = uiScale_;
    constexpr ImU32 kFill = IM_COL32(90, 205, 255, 70), kLine = IM_COL32(90, 205, 255, 235);
    constexpr size_t kDrawn = 60000; // polygons: a dense mesh shows an even sample, the count stays exact
    const size_t stride = std::max<size_t>(1, tris.size() / kDrawn);
    for (size_t i = 0; i < tris.size(); i += stride) {
        const uint32_t t = tris[i];
        const uint32_t u = m.quadPartnerAt(t);
        if (u != Mesh::kNoQuad && u < t && m.triangleHidden(u) == m.triangleHidden(t)) continue; // (drawn with its lower half)
        glm::uvec4 f;
        int n = m.exportFace(t, f);
        if (n == 0 && u != Mesh::kNoQuad) n = m.exportFace(u, f);
        if (n < 3) continue;
        const glm::vec3 a = m.positions[f[0]], b = m.positions[f[1]], c = m.positions[f[2]];
        if (glm::dot(glm::cross(b - a, c - a), eye - a) <= 0.0f) continue; // (the far side of the surface)
        ImVec2 pts[4];
        bool ok = true;
        for (int k = 0; k < n && ok; ++k) ok = partProject(m.positions[f[k]], pts[k]);
        if (!ok) continue;
        dl->AddConvexPolyFilled(pts, n, kFill);
        if (tris.size() <= 4 * kDrawn) dl->AddPolyline(pts, n, kLine, ImDrawFlags_Closed, 1.25f * s);
        if (drawn) ++*drawn;
    }
    dl->PopClipRect();
}

bool App::loopEdgeAt(float x, float y, bool show, uint32_t& edge) {
    doc_.syncBvh();
    RayHit hit;
    if (previewLod_ >= 0 || doc_.mesh.triangleCount() == 0 || !pick(x, y, hit)) return false;
    const Mesh& m = doc_.mesh;
    const EdgeTopology& topo = doc_.edgeSelection.sync(m);
    edge = edgeNearest(m, topo, hit.triangle, hit.position);
    if (!show) return edge != kNoEdge;
    // Show works from the hidden part's border: the nearest of the polygon's edges that lies on it, however the
    // pointer sits in the face.
    edge = kNoEdge;
    float best = 1e30f;
    for (uint32_t t : {hit.triangle, m.quadPartnerAt(hit.triangle)}) {
        if (t == Mesh::kNoQuad) continue;
        for (uint32_t k = 0; k < 3; ++k) {
            const uint32_t e = topo.cornerEdge[t * 3 + k];
            if (e == kNoEdge || !edgeBordersHidden(m, topo, e)) continue;
            const glm::vec3 a = m.positions[topo.ends[e].x], ab = m.positions[topo.ends[e].y] - a;
            const float len2 = glm::dot(ab, ab);
            const float along = len2 > 0.0f ? std::clamp(glm::dot(hit.position - a, ab) / len2, 0.0f, 1.0f) : 0.0f;
            const float d = glm::distance(hit.position, a + ab * along);
            if (d < best) best = d, edge = e;
        }
    }
    return edge != kNoEdge;
}

void App::edgeLoopAction(bool show) {
    const LoopPick want = show ? LoopPick::Show : LoopPick::Hide;
    const bool overView = !ImGui::GetIO().WantCaptureMouse && canvasRect().contains(mouseX_, mouseY_);
    uint32_t edge = kNoEdge;
    if (overView && drag_ == Drag::None && loopEdgeAt(mouseX_, mouseY_, show, edge)) { // the key, pointing at an edge
        Args args = withSymmetryArgs({});
        args["edge"] = double(edge);
        runCommand(show ? "show_edge_loop" : "hide_edge_loop", args);
        return;
    }
    if (loopPick_ == want) {
        loopPick_ = LoopPick::Off;
        status_ = "Draw";
        return;
    }
    leaveDrawModes();
    if (gizmoActive()) setGizmoMode(GizmoMode::Off);
    loopPick_ = want;
    loopPreviewKey_ = ~0ull;
    status_ = show ? "Show edge loop: click an edge on the hidden part's border (Esc to stop)"
                   : "Hide edge loop: click an edge to hide the loop through it (Esc to stop)";
}

bool App::loopPickMouseDown(float x, float y, SDL_Keymod mod) {
    if (loopPick_ == LoopPick::Off || previewLod_ >= 0 || (mod & (SDL_KMOD_ALT | SDL_KMOD_SHIFT)) || (mod & (SDL_KMOD_CTRL | SDL_KMOD_GUI)))
        return false; // (masking, smoothing and navigation as ever)
    const bool show = loopPick_ == LoopPick::Show;
    uint32_t edge = kNoEdge;
    if (!loopEdgeAt(x, y, show, edge)) return false; // the background navigates
    Args args = withSymmetryArgs({});
    args["edge"] = double(edge);
    runCommand(show ? "show_edge_loop" : "hide_edge_loop", args);
    return true;
}

void App::drawLoopPickPreview() {
    if (loopPick_ != LoopPick::Off && (gizmoActive() || edgesMode_ || polyMode_)) loopPick_ = LoopPick::Off;
    if (loopPick_ == LoopPick::Show && !doc_.mesh.hasHidden()) { // the last loop is back: nothing left to pick
        loopPick_ = LoopPick::Off;
        status_ = "Draw";
    }
    uint32_t edge = kNoEdge;
    const bool show = loopPick_ == LoopPick::Show;
    if (loopPick_ == LoopPick::Off || drag_ != Drag::None || ImGui::GetIO().WantCaptureMouse ||
        !canvasRect().contains(mouseX_, mouseY_) || !loopEdgeAt(mouseX_, mouseY_, show, edge)) {
        loopPreview_.clear();
        loopPreviewKey_ = ~0ull;
        return;
    }
    std::vector<SymCopy> mirrors;
    std::string error;
    if (!symmetryCopiesArg(withSymmetryArgs({}), doc_.mesh, mirrors, error)) mirrors.clear();
    uint64_t key = (doc_.undo.revision() * 1000003ull + doc_.mesh.triangleCount()) * 2 + (show ? 1 : 0);
    key = key * 31 + doc_.activePartInfo().id;
    for (const SymCopy& m : mirrors) { // (symmetry switched with the pointer still)
        const glm::vec3 q = m.point(glm::vec3(1.0f, 2.0f, 3.0f));
        for (int k = 0; k < 3; ++k) key = key * 1000003ull + uint64_t(int64_t(q[k] * 1024.0f));
    }
    if (edge != loopPreviewEdge_ || key != loopPreviewKey_) {
        loopPreviewEdge_ = edge;
        loopPreviewKey_ = key;
        loopPreview_ = edgeLoopStrip(doc_.mesh, doc_.edgeSelection.sync(doc_.mesh), edge, show, mirrors);
    }
    drawFaceTint(loopPreview_, nullptr);
}

void App::drawVisibilitySection() {
    ui::Segmented(*this, {"select.rect", "select.lasso", "select.circle"});
    if (hideShape_ == SelectShape::Circle) drawCircleOptions("select");
    // Which faces the shape takes: any it touches (a small rectangle on a big flat face still hides it), or only those whose centre is inside.
    const auto facesTip = [this] {
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip("%s", tr("Touching: the rectangle, lasso or circle takes every face it touches, even a corner of one.\n"
                                       "Centre inside: only faces whose centre is inside it (dense meshes look alike either way)."));
    };
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(tr("Faces"));
    ImGui::SameLine();
    const float choiceWidth = (ImGui::GetContentRegionAvail().x - 1.0f) * 0.5f;
    const auto facesChoice = [&](const char* label, const char* pin, bool touching) {
        const bool on = hideTouching_ == touching;
        if (on) { // (the picked one filled like the shape buttons above)
            ImGui::PushStyleColor(ImGuiCol_Button, theme::accent);
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, theme::accentHover);
            ImGui::PushStyleColor(ImGuiCol_Text, theme::textOnAccent);
        }
        if (ImGui::Button(label, ImVec2(choiceWidth, 0))) hideTouching_ = touching;
        if (on) ImGui::PopStyleColor(3);
        facesTip();
        ui::PinControl(pin);
    };
    facesChoice(tr("Touching##hidefaces"), "Hide faces touching", true);
    ImGui::SameLine(0.0f, 1.0f);
    facesChoice(tr("Centre inside##hidefaces"), "Hide faces centre inside", false);
    const float half = (ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x) * 0.5f;
    ui::ActionButton(*this, "visibility.grow_ring", ImVec2(half, 0), ui::Look::IconLabel);
    ImGui::SameLine();
    ui::ActionButton(*this, "visibility.shrink_ring", ImVec2(half, 0), ui::Look::IconLabel);
    ui::ActionButton(*this, "visibility.grow_groups", ImVec2(half, 0), ui::Look::IconLabel);
    ImGui::SameLine();
    ui::ActionButton(*this, "visibility.shrink_groups", ImVec2(half, 0), ui::Look::IconLabel);
    const float row = ImGui::GetContentRegionAvail().x; // one a row: at half width the longer languages left only the icon
    ui::ActionButton(*this, "visibility.hide_loop", ImVec2(row, 0), ui::Look::IconLabel);
    ui::ActionButton(*this, "visibility.show_loop", ImVec2(row, 0), ui::Look::IconLabel);
    ImGui::BeginDisabled(!doc_.mesh.hasHidden());
    ui::ActionButton(*this, "visibility.show_all", ImVec2(half, 0));
    ImGui::EndDisabled();
    ImGui::SameLine();
    if (ImGui::Button(tr("Invert visible"), ImVec2(half, 0))) runCommand("invert_visibility");
    ui::PinControl("Invert visible");
    ImGui::BeginDisabled(!doc_.mesh.hasHidden());
    ui::ActionButton(*this, "visibility.delete_hidden", ImVec2(half, 0)); // (the action: a shelf or My Panel copy does the same, with undo)
    ImGui::EndDisabled();
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
        ImGui::SetTooltip("%s", tr("Ctrl+Shift+click a group to isolate it, +Alt to hide it, on the background to show all.\n"
                          "Ctrl+Shift+drag hides outside the rectangle, lasso or circle (Alt: inside)."));
    ImGui::SameLine();
    ImGui::BeginDisabled(!doc_.mesh.hasMask());
    if (ImGui::Button(tr("Delete masked"), ImVec2(half, 0))) runCommand("delete_masked");
    ui::PinControl("Delete masked");
    ImGui::EndDisabled();
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
        ImGui::SetTooltip("%s", tr("Delete the masked triangles (average mask above 50%); undo brings them back"));
}

} // namespace sf
