// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The move family in the app (core/GrabShapes.h): Edge reach's press and its preview, Drift for the running stroke,
// and the Brush palette's rows for Edge reach, Rigid Carry, Bend and Drift.
#include "app/App.h"
#include "app/Ui.h"

#include "core/GrabShapes.h"

#include <algorithm>
#include <cmath>

namespace sf {

namespace {

// The brushes a press beside the outline still takes hold with.
bool reaches(BrushType t) { return t == BrushType::Move || t == BrushType::KelvinGrab || t == BrushType::Carry; }

} // namespace

bool App::edgeReachPick(float x, float y, RayHit& hit, glm::vec2& offset) {
    if (!reaches(activeBrush()) || activeRecipe() || paintMode_ || faceGroupMode_ || !insertType_.empty() || previewLod_ >= 0)
        return false;
    if (doc_.partCount() > 1 && !renderSettings_.xray) // (a press on a Part beside the outline is that Part's: notePressOnAnotherPart)
        if (const int other = pickPart(x, y); other >= 0 && other != doc_.activePart) return false;
    return edgeReachSearch([&](glm::vec2 o, RayHit& h) { return pick(x + o.x, y + o.y, h); }, extra_.edgeReach * radiusPx_, offset, hit);
}

// Hovering just off the outline: a faint ring at the reach, and a dot on the point a press would take hold of.
void App::drawEdgeReachPreview(ImDrawList* dl, const ImVec2& c) {
    edgeReachShown_ = false;
    RayHit hit;
    glm::vec2 offset;
    if (drag_ != Drag::None || (inputMods() & (SDL_KMOD_ALT | SDL_KMOD_CTRL | SDL_KMOD_SHIFT)) || pick(c.x, c.y, hit)) return;
    if (!reaches(activeBrush()) || activeRecipe() || paintMode_ || faceGroupMode_ || !insertType_.empty() || previewLod_ >= 0) return;
    EdgeReachHover now;
    glm::vec3 o0, d0, o1, d1; // (the pointer's ray and one beside it: the camera, the Part's place and the pointer)
    partRay(c.x, c.y, o0, d0);
    partRay(c.x + 100.0f, c.y + 100.0f, o1, d1);
    now.view = {o0.x, o0.y, o0.z, d0.x, d0.y, d0.z, o1.x - o0.x, o1.y - o0.y, o1.z - o0.z, d1.x, d1.y, d1.z, extra_.edgeReach * radiusPx_};
    now.revision = doc_.undo.revision(), now.vertices = doc_.mesh.vertexCount();
    EdgeReachHover& last = edgeReachHover_;
    if (!last.valid || last.view != now.view || last.revision != now.revision || last.vertices != now.vertices) {
        now.found = edgeReachPick(c.x, c.y, hit, now.offset);
        now.valid = true;
        last = now;
    }
    if (!last.found) return;
    offset = last.offset;
    edgeReachShown_ = true;
    const ImVec2 at(c.x + offset.x, c.y + offset.y);
    dl->AddCircle(c, extra_.edgeReach * radiusPx_, IM_COL32(255, 255, 255, 60), 48, 1.0f);
    dl->AddLine(c, at, IM_COL32(255, 190, 120, 120), 1.0f);
    dl->AddCircleFilled(at, 4.0f * uiScale_, IM_COL32(0, 0, 0, 170));
    dl->AddCircleFilled(at, 2.5f * uiScale_, IM_COL32(255, 190, 120, 255));
}

// The Drift direction in the active Part's space (Along stroke: none until the stroke moves).
glm::vec3 App::driftDirection() const {
    glm::vec3 world(0.0f, -1.0f, 0.0f);
    if (extra_.driftMode == DriftMode::ScreenDown) world = -camera_.rotate({0.0f, 1.0f, 0.0f});
    else if (extra_.driftMode == DriftMode::Custom) world = {extra_.driftX, extra_.driftY, extra_.driftZ};
    const glm::vec3 local = glm::inverse(glm::mat3(doc_.activePartInfo().transform)) * world;
    const float l = glm::length(local);
    return l > 1e-6f ? local / l : glm::vec3(0.0f, -1.0f, 0.0f);
}

// As the stroke begins (Sculptor::beginStroke cleared it).
void App::setStrokeDrift() {
    const bool on = strokeSculpt_ && !strokeMask_ && !strokeFaceGroup_ && !activeRecipe() && brushDrifts(strokeBrush_);
    doc_.sculptor.strokeDrift = {on ? extra_.drift : 0.0f, driftDirection(), extra_.driftMode == DriftMode::AlongStroke};
    doc_.sculptor.setDrift(extra_.driftMode == DriftMode::AlongStroke ? 0.0f : doc_.sculptor.strokeDrift.amount, driftDirection());
}

// Bend and Rigid Carry: Strength with the hardest the pen has pressed this stroke (lifting it must not undo the drag).
void App::updateGrabAmount() {
    if (strokeBrush_ != BrushType::Bend && strokeBrush_ != BrushType::Carry) return;
    if (pressureStrengthOn()) grabPeak_ = std::max(grabPeak_, strokePressure());
    else grabPeak_ = 1.0f;
    doc_.sculptor.setGrabAmount(std::min(1.0f, 2.0f * strength_) * grabPeak_);
}

void App::drawMoveFamilyOptions() {
    if (!activeRecipe() && reaches(brush_)) {
        ImGui::SetNextItemWidth(-1);
        ui::SliderInside("##edge_reach", &extra_.edgeReach, 0.0f, 1.0f, "Edge reach %.2f");
        ui::HelpText("Edge reach", nullptr,
                     "Press just outside the outline and the brush still takes hold of the nearest edge. The number is how far "
                     "outside, in brush radii; 0 turns it off.",
                     "Brush");
    }
    if (!activeRecipe() && brush_ == BrushType::Carry) {
        ImGui::SetNextItemWidth(-1);
        ui::SliderInside("##solid_core", &extra_.solidCore, 0.0f, 1.0f, "Solid core %.2f");
        ui::HelpText("Solid core", nullptr,
                     "The share of the brush that moves as one piece, without stretching. The rest is the soft band that "
                     "keeps it joined, and widens as you drag far so it does not fold.",
                     "Brush");
        ui::Checkbox("Turn with drag##draw.carry_turn", &extra_.carryTurn);
        ui::HelpAction(*this, "draw.carry_turn");
    }
    if (!activeRecipe() && brush_ == BrushType::Bend) {
        ImGui::SetNextItemWidth(-1);
        ui::SliderInside("##bend_spread", &extra_.bendSpread, 0.1f, 1.0f, "Spread %.2f");
        ui::HelpText("Spread", nullptr,
                     "How much of the brush radius the bend is spread over. A thick part bent far spreads wider so it does not pinch.",
                     "Brush");
        ui::Checkbox("Keep thickness##draw.bend_thickness", &extra_.bendThickness);
        ui::HelpAction(*this, "draw.bend_thickness");
        ui::Checkbox("Bend the pressed piece only##draw.bend_connected", &extra_.bendConnected);
        ui::HelpAction(*this, "draw.bend_connected");
    }
    if (activeRecipe() || !brushDrifts(brush_)) return;

    ImGui::SetNextItemWidth(-1);
    ui::SliderInside("##drift", &extra_.drift, 0.0f, 1.0f, "Drift %.2f");
    ui::HelpText("Drift", nullptr,
                 "What the brush moves also slides a little one way, over the surface: drips, sagging flesh, hanging folds. "
                 "0 turns it off.",
                 "Brush");
    if (!(extra_.drift > 0.0f)) return;
    const auto mode = [&](const char* label, DriftMode m) {
        if (ImGui::RadioButton(tr(label), extra_.driftMode == m)) extra_.driftMode = m;
    };
    ImGui::BeginGroup();
    mode("Down##drift_down", DriftMode::Down);
    mode("Screen down##drift_screen", DriftMode::ScreenDown);
    mode("Along stroke##drift_stroke", DriftMode::AlongStroke);
    ImGui::EndGroup();
    ImGui::SameLine();

    // The direction ball: drag the arrow to aim it (as seen from the view).
    const float r = 1.6f * ImGui::GetFrameHeight();
    const ImVec2 at = ImGui::GetCursorScreenPos(), c(at.x + r, at.y + r);
    ImGui::InvisibleButton("##drift_ball", ImVec2(2.0f * r, 2.0f * r));
    if (ImGui::IsItemActive()) {
        const ImVec2 m = ImGui::GetIO().MousePos;
        glm::vec2 d((m.x - c.x) / r, (c.y - m.y) / r);
        if (glm::length(d) > 1.0f) d = glm::normalize(d);
        const float towards = std::sqrt(std::max(0.0f, 1.0f - glm::dot(d, d)));
        const glm::vec3 w = camera_.rotate({1.0f, 0.0f, 0.0f}) * d.x + camera_.rotate({0.0f, 1.0f, 0.0f}) * d.y - camera_.forward() * towards;
        extra_.driftMode = DriftMode::Custom;
        extra_.driftX = w.x, extra_.driftY = w.y, extra_.driftZ = w.z;
    }
    ImGui::SetItemTooltip("%s", tr("Drag to aim the drift"));
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddCircle(c, r, ImGui::GetColorU32(ImGuiCol_TextDisabled), 40, 1.0f);
    glm::vec3 w(0.0f, -1.0f, 0.0f);
    if (extra_.driftMode == DriftMode::ScreenDown) w = -camera_.rotate({0.0f, 1.0f, 0.0f});
    else if (extra_.driftMode == DriftMode::Custom) w = {extra_.driftX, extra_.driftY, extra_.driftZ};
    if (extra_.driftMode != DriftMode::AlongStroke && glm::length(w) > 1e-6f) {
        w = glm::normalize(w);
        const ImVec2 tip(c.x + glm::dot(w, camera_.rotate({1.0f, 0.0f, 0.0f})) * r, c.y - glm::dot(w, camera_.rotate({0.0f, 1.0f, 0.0f})) * r);
        dl->AddLine(c, tip, ImGui::GetColorU32(ImGuiCol_Text), 2.0f * uiScale_);
        dl->AddCircleFilled(tip, 4.0f * uiScale_, ImGui::GetColorU32(ImGuiCol_Text));
    }
}

} // namespace sf
