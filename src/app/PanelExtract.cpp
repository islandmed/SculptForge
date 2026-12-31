// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Extract (Tool > Part), Make Symmetric and Mirror (Tool > Geometry > Symmetry) and the whole-Part operations
// (Tool > Reshape). The work is done by the extract / mirror_and_weld / mirror commands (core/ExtractMirror.h).
#include "app/App.h"
#include "core/ExtractMirror.h"
#include "core/PanelStrips.h"
#include "app/Demo.h"
#include "app/I18n.h"
#include "app/Palettes.h"
#include "app/Ui.h"

#include <algorithm>
#include <chrono>
#include <optional>
#include <string>

namespace sf {

std::string App::axesText(const bool axes[3]) {
    std::string s;
    for (int k = 0; k < 3; ++k)
        if (axes[k]) s += char('x' + k);
    return s;
}

std::string App::mirrorWeldSides(bool* fromStroke) const {
    std::string out;
    bool any = false;
    const auto last = (mirrorWeldSide_ == 2 && lastStrokePart_ == doc_.activePart) ? std::optional<glm::vec3>(lastStrokeLocal_)
                                                                                    : std::nullopt;
    for (int k = 0; k < 3; ++k) {
        if (!mirrorWeldAxes_[k]) continue;
        if (mirrorWeldSide_ == 3) out += '=';
        else if (mirrorWeldSide_ == 1) out += '-';
        else if (last) out += (*last)[k] < 0.0f ? '-' : '+', any = true;
        else out += '+';
    }
    if (fromStroke) *fromStroke = any;
    return out;
}

void App::runExtract() {
    runCommand("extract", {{"thickness", double(extractThick_)},
                           {"smooth", double(extractSmooth_)},
                           {"double", extractDouble_},
                           {"triangle_corners", extractTriCorners_},
                           {"triangle_border", extractTriBorder_}});
}

void App::drawExtractContents() {
    Demo::pushScope("Extract");
    if (!calm2027()) tray::GroupLabel(*this, "Extract"); // (the 2027 layout's header says it)
    const float half = (ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x) * 0.5f;
    // Pairs share a row when both labels fit half of it; a narrow column (a small window, a big interface scale, a
    // longer translation) gives each its own row instead of cutting the words off.
    auto actionW = [this](const char* id) { // its label as the button shows it
        const Action* a = actions_.find(id);
        return a ? ui::ButtonWidth(trAction(a->id, a->label)) : 0.0f;
    };
    const bool masked = doc_.mesh.hasMask() || doc_.extractPreviewCurrent();
    const bool buttonsPair = actionW("part.extract") <= half &&
                             (masked ? actionW("part.extract_accept") : ImGui::CalcTextSize(tr("Mask first (Ctrl+drag)")).x) <= half;
    ui::ActionButton(*this, "part.extract", ImVec2(buttonsPair ? half : -1.0f, 0));
    ui::HelpAction(*this, "part.extract");
    if (buttonsPair) ImGui::SameLine();
    // Extract works on the mask: without one, say so where Accept would be (a review read the greyed-out buttons
    // as unclickable); the row keeps its height.
    if (!masked) {
        ImGui::AlignTextToFramePadding();
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextDisabled("%s", tr("Mask first (Ctrl+drag)"));
        ImGui::PopTextWrapPos();
        ui::HelpText("Extract", nullptr, "Extract makes a shell from the masked area: mask it first (Ctrl+drag on the model).",
                     "Tool > Parts > Extract");
    } else {
        ui::ActionButton(*this, "part.extract_accept", ImVec2(-1, 0));
        ui::HelpAction(*this, "part.extract_accept");
    }

    // The settings: changing one while the preview shows extracts again, so the preview follows.
    bool changed = false;
    const bool slidersPair = ui::SliderWidth("Edge Smooth %d", 20) <= half && ui::SliderWidth("Thickness %.3f", -0.1) <= half;
    ImGui::SetNextItemWidth(slidersPair ? half : -1.0f);
    tray::SliderInt("##extract_smooth", &extractSmooth_, 0, 20, "Edge Smooth %d");
    changed |= ImGui::IsItemDeactivatedAfterEdit();
    ui::HelpText("Edge Smooth", nullptr,
                 "Smooths the extracted edge, which otherwise follows the mask's triangles in steps (0 = as masked).",
                 "Tool > Parts > Extract");
    if (slidersPair) ImGui::SameLine();
    ImGui::SetNextItemWidth(-1);
    ui::SliderInside("##extract_thick", &extractThick_, -0.1f, 0.1f, "Thickness %.3f");
    changed |= ImGui::IsItemDeactivatedAfterEdit();
    ui::HelpText("Thickness", nullptr,
                 "Thickness of the shell, as a fraction of the Part's size (0.015 is 1.5%). Negative grows it "
                 "inward; 0 makes a single-sided surface.",
                 "Tool > Parts > Extract");
    // Both Sides, Corners, Border: one row, or as many as the column needs (Segmented wraps them).
    ui::Segmented(*this, {"part.extract_double", "part.extract_triangle_corners", "part.extract_triangle_border"}, -1.0f);
    if (changed && doc_.extractPreviewCurrent()) runExtract();

    // Solidify (core/Solidify.h): thickness for a flat, single-sided Part, in place (an Extract made with Thickness 0,
    // a Plane): the button, its Thickness, Centred. Rows added after 0.13.0: in the Classic layout only with Preferences >
    // Interface > Show newer menu rows (Classic keeps its old rows unless asked). Last, so the rows above stay put.
    if (newerMenuRows() && !calm2027()) {
        drawSolidifyContents(half);
        drawPanelStripsContents(half);
    }
    Demo::popScope();
}

void App::drawSolidifyContents(float half) {
    auto actionW = [this](const char* id) {
        const Action* a = actions_.find(id);
        return a ? ui::ButtonWidth(trAction(a->id, a->label)) : 0.0f;
    };
    {
        if (!calm2027()) tray::GroupLabel(*this, "Solidify");
        const bool solidPair = actionW("part.solidify") <= half && ui::SliderWidth("Thickness %.3f", -0.1) <= half;
        ui::ActionButton(*this, "part.solidify", ImVec2(solidPair ? half : -1.0f, 0));
        ui::HelpAction(*this, "part.solidify");
        if (solidPair) ImGui::SameLine();
        ImGui::SetNextItemWidth(-1);
        ui::SliderInside("##solidify_thick", &solidifyThick_, -0.2f, 0.2f, "Thickness %.3f");
        ui::HelpText("Thickness", nullptr,
                     "Thickness Solidify adds, as a fraction of the Part's size (0.03 is 3%). Positive grows behind the surface, "
                     "negative in front of it.",
                     "Tool > Parts > Extract");
        ui::Segmented(*this, {"part.solidify_both"}, -1.0f);
    }
}

// Make panel (core/PanelStrips.h): Source (Face group, Mask, Mask border), Make panel, then Gap, Depth, Bevel and its Segments,
// Edge Smooth and As new Part. A slider held shows the panel live over the Part.
void App::drawPanelStripsContents(float half) {
    PanelUi& pn = panel_;
    if (!calm2027()) tray::GroupLabel(*this, "Panel strips");
    ui::Segmented(*this, {"part.panel_src_group", "part.panel_src_mask", "part.panel_src_border"}, -1.0f);
    if (pn.source == 0) {
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextDisabled("%s %u", tr("Face group"), unsigned(faceGroupCurrent_));
        ImGui::PopTextWrapPos();
        ui::HelpText("Face group", nullptr,
                     "The face group the panel is made from: the one picked in Tool > Face groups (the group the last stroke made, or the one clicked).",
                     "Tool > Parts > Panel strips");
    } else if (!doc_.mesh.hasMask()) {
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextDisabled("%s", tr("Mask first (Ctrl+drag)"));
        ImGui::PopTextWrapPos();
    }
    ui::ActionButton(*this, "part.panel_make", ImVec2(-1.0f, 0));
    ui::HelpAction(*this, "part.panel_make");
    bool held = false;
    const bool pair = ui::SliderWidth("Gap %.3f", 0.05) <= half && ui::SliderWidth("Depth %.3f", -0.1) <= half;
    ImGui::SetNextItemWidth(pair ? half : -1.0f);
    ui::SliderInside("##panel_gap", &pn.gap, 0.0f, 0.05f, "Gap %.3f");
    held |= ImGui::IsItemActive();
    ui::HelpText("Gap", nullptr,
                 "The groove cut between the panel and the surface round it, as a fraction of the Part's size (0.01 is 1%). 0 stands the panel on the region's own border.",
                 "Tool > Parts > Panel strips");
    if (pair) ImGui::SameLine();
    ImGui::SetNextItemWidth(-1.0f);
    ui::SliderInside("##panel_depth", &pn.depth, -0.1f, 0.1f, "Depth %.3f");
    held |= ImGui::IsItemActive();
    ui::HelpText("Depth", nullptr,
                 "How far the panel stands out of the surface, as a fraction of the Part's size. Negative sinks it in; 0 cuts the groove only.",
                 "Tool > Parts > Panel strips");
    ImGui::SetNextItemWidth(pair ? half : -1.0f);
    ui::SliderInside("##panel_bevel", &pn.bevel, 0.0f, 0.03f, "Bevel %.3f");
    held |= ImGui::IsItemActive();
    ui::HelpText("Bevel", nullptr,
                 "How far the bevel cuts back from the panel's visible edge, as a fraction of the Part's size. 0 leaves it sharp; a low wall holds it to half its height.",
                 "Tool > Parts > Panel strips");
    if (pair) ImGui::SameLine();
    ImGui::SetNextItemWidth(-1.0f);
    tray::SliderInt("##panel_segments", &pn.segments, 1, 8, "Segments %d");
    held |= ImGui::IsItemActive();
    ui::HelpText("Segments", nullptr, "Faces across the bevel: 1 is a flat chamfer, more make it round.", "Tool > Parts > Panel strips");
    ImGui::SetNextItemWidth(-1.0f);
    tray::SliderInt("##panel_smooth", &pn.smooth, 0, 20, "Edge Smooth %d");
    held |= ImGui::IsItemActive();
    ui::HelpText("Edge Smooth", nullptr,
                 "Evens out the panel's outline: a mask or face group on a triangle mesh has a staircase edge, and this turns it into a smooth line before the walls stand on it. Needs a Gap; 0 follows the faces exactly.",
                 "Tool > Parts > Panel strips");
    ui::Segmented(*this, {"part.panel_new_part"}, -1.0f);
    pn.want = held;
    if (!pn.note.empty() && pn.want) {
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextDisabled("%s", tr(pn.note.c_str()));
        ImGui::PopTextWrapPos();
    }
}

void App::runPanelStrips() {
    dropPanelPreview();
    static const char* const kSources[] = {"group", "mask", "mask_border"};
    runCommand("panel_strips", {{"source", std::string(kSources[std::clamp(panel_.source, 0, 2)])},
                                {"group", double(faceGroupCurrent_)},
                                {"gap", double(panel_.gap)},
                                {"depth", double(panel_.depth)},
                                {"bevel", double(panel_.bevel)},
                                {"bevel_segments", double(panel_.segments)},
                                {"smooth", double(panel_.smooth)},
                                {"new_part", panel_.newPart}});
}

// Gives the Part its hidden flags back and forgets the preview (every path that ends it, and the commands, come here). A panel
// still being built finishes on its worker and is dropped when it lands (its key no longer matches).
void App::dropPanelPreview() {
    PanelUi& pn = panel_;
    if (pn.hiding()) {
        Mesh& m = doc_.mesh;
        if (pn.hadHiddenFlags && m.hidden.size() == m.triangleCount()) {
            for (uint32_t t : pn.hidden)
                if (t < m.hidden.size()) m.hidden[t] = 0;
        } else if (!pn.hadHiddenFlags) {
            m.clearHidden();
        }
        m.facesDirty = true;
    }
    pn.hidden.clear();
    pn.region.clear();
    pn.panel.reset();
    pn.patch.reset();
    pn.cache.reset();
    pn.key = ~uint64_t(0);
    pn.shownValid = false;
}

// The preview (see PanelUi): the panel built on the region's patch on a worker, drawn over the Part once the region's faces are
// hidden on it for the drag (hidden when the first panel lands, so there is never a hole while it is built).
void App::updatePanelPreview() {
    PanelUi& pn = panel_;
    const bool wanted = pn.want;
    pn.want = false; // (the group sets it again each frame a slider is held)
    Mesh& m = doc_.mesh;
    auto drop = [&](std::string why) {
        dropPanelPreview();
        pn.note = std::move(why);
    };
    // A panel the worker finished.
    if (pn.job.valid() && pn.job.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
        PanelUi::Built b = pn.job.get();
        if (wanted && b.key == pn.key && pn.patch) {
            pn.cache = std::move(b.cache);
            if (!b.result.ok) {
                pn.panel.reset();
                pn.note = b.result.error;
            } else {
                PanelResult& r = b.result;
                if (pn.panel && pn.panel->triangles == r.mesh.triangles && pn.panel->vertexCount() == r.mesh.vertexCount()) {
                    // The same faces (a change of Depth): only the points moved, so the renderer re-sends points, not the whole mesh.
                    pn.panel->positions = std::move(r.mesh.positions);
                    pn.panel->normals = std::move(r.mesh.normals);
                    pn.panel->markAllDirty();
                } else {
                    pn.panel = std::make_unique<Mesh>(std::move(r.mesh));
                    pn.panel->topologyDirty = true;
                }
                pn.note = r.clamped ? "The gap or the bevel was held back: the region is narrow or the wall low" : "";
                if (!pn.hiding() && !pn.region.empty()) { // the first panel: now the Part's own faces under it go
                    pn.hadHiddenFlags = m.hasHidden();
                    m.ensureHidden();
                    for (uint32_t t : pn.region) m.hidden[t] = 1;
                    pn.hidden = std::move(pn.region);
                    pn.region.clear();
                    m.facesDirty = true;
                }
            }
            pn.shown = b.options;
            pn.shownValid = true;
            pn.ms = b.ms;
            ++pn.updates;
        }
    }
    if (!wanted || cleanView_) return drop({});
    // (also once the pen is up, while dabs are still to be placed: faces hidden under them would send them through to what lies behind)
    if (!modelMayChange(false) || &displayedMesh() != &doc_.mesh || m.vertexCount() == 0) return drop({});
    if (!panelBlocker(m).empty()) return drop({});
    const int source = std::clamp(pn.source, 0, 2);
    const uint32_t group = source == 0 ? faceGroupCurrent_ : 0u;
    uint64_t key = uint64_t(doc_.activePartInfo().id) * 1000003u ^ doc_.undo.revision() * 31u ^ uint64_t(source) * 7919u ^
                   uint64_t(group) * 104729u ^ uint64_t(m.vertexCount()) * 13u;
    key ^= uint64_t(m.hasMask()) << 60;
    if (!pn.patch || pn.key != key) {
        dropPanelPreview();
        const auto s0 = std::chrono::steady_clock::now();
        std::vector<uint32_t> region = panelRegion(m, PanelSource(source), group);
        if (region.empty()) return drop(source == 0 ? "That face group has no faces" : "Mask an area first (Ctrl+drag)");
        if (region.size() >= m.triangleCount()) return drop("The whole Part is selected: there is no border to cut along");
        pn.patch = std::make_shared<const Mesh>(panelRegionMesh(m, region));
        pn.region = std::move(region); // (visible ones only: panelRegion skips the hidden)
        pn.cache = std::make_unique<PanelPatchCache>();
        pn.key = key;
        pn.note.clear();
        pn.setupMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - s0).count();
    }
    const PanelOptions o = panelOptionsFor(m, pn.gap, pn.depth, pn.bevel, pn.segments, pn.smooth);
    const bool same = pn.shownValid && pn.shown.gap == o.gap && pn.shown.depth == o.depth && pn.shown.bevel == o.bevel &&
                      pn.shown.bevelSegments == o.bevelSegments && pn.shown.smooth == o.smooth;
    if (same || pn.job.valid() || !pn.cache) return; // (one build at a time: the latest settings go next)
    pn.job = std::async(std::launch::async, [patch = pn.patch, o, key, cache = std::move(pn.cache)]() mutable {
        const auto t0 = std::chrono::steady_clock::now();
        PanelUi::Built b;
        b.result = panelPatch(*patch, o, cache.get());
        b.cache = std::move(cache);
        b.options = o;
        b.key = key;
        b.ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        return b;
    });
}

void App::drawSymmetryContents() {
    Demo::pushScope("Symmetry");
    ImGui::Spacing();
    tray::GroupLabel(*this, "Symmetry");
    const ImGuiStyle& style = ImGui::GetStyle();
    const float axisW = ImGui::GetFrameHeight() * 1.3f;
    ui::ActionButton(*this, "geometry.mirror_weld",
                     ImVec2(ImGui::GetContentRegionAvail().x - 3.0f * axisW - 2.0f - style.ItemSpacing.x, 0));
    ui::HelpAction(*this, "geometry.mirror_weld");
    ImGui::SameLine();
    ui::Segmented(*this, {"geometry.mirror_weld_x", "geometry.mirror_weld_y", "geometry.mirror_weld_z"}, -1.0f);
    // Which side is copied (kept for the session): + to -, - to +, or the side sculpted last.
    ui::Segmented(*this, {"geometry.mirror_weld_pos", "geometry.mirror_weld_neg", "geometry.mirror_weld_last",
                    "geometry.mirror_weld_both"}, -1.0f);
    if (mirrorWeldSide_ == 2) {
        bool fromStroke = false;
        mirrorWeldSides(&fromStroke);
        ImGui::PushTextWrapPos(0.0f);
        if (fromStroke) ImGui::TextDisabled("%s", tr("Copies the side you sculpted last onto the other."));
        else ImGui::TextDisabled("%s", tr("Sculpt this Part once: until then + is copied onto -."));
        ImGui::PopTextWrapPos();
    }
    // Mirror flips the whole Part (no weld): beside Make Symmetric, the other way to use the symmetry plane.
    ui::ActionButton(*this, "deformation.mirror",
                     ImVec2(ImGui::GetContentRegionAvail().x - 3.0f * axisW - 2.0f - style.ItemSpacing.x, 0));
    ui::HelpAction(*this, "deformation.mirror");
    ImGui::SameLine();
    ui::Segmented(*this, {"deformation.mirror_x", "deformation.mirror_y", "deformation.mirror_z"}, -1.0f);
    ui::Segmented(*this, {"deformation.mirror_this", "deformation.mirror_visible"}, -1.0f);
    if (!mirrorVisibleParts() && mirrorSuggestsVisibleParts(doc_)) { // (the default stays This Part: only a hint)
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextDisabled("%s", tr("Other Parts go with this one (Eyes, linked copies): pick Visible Parts to mirror them too."));
        ImGui::PopTextWrapPos();
    }
    Demo::popScope();
}

void App::drawDeformationContents() {
    // Tool > Reshape (foirgairwolf on Discord): Size, then the Stack, the one home of every whole-Part operation
    // (Smooth, Relax, Polish and Balloon are its Surface steps; Mirror is in Geometry > Symmetry).
    drawDeformSize();  // PanelDeform.cpp
    drawDeformStack();
    drawGroupBordersSection(true); // Smooth group borders (PanelDeform.cpp)
    drawNoiseSection();  // PanelNoise.cpp (Make Noise opens the Noise window)
    drawDisplaceSection(); // PanelDisplace.cpp (Apply Displacement Map opens its window)
    drawDeformPlugins(); // PanelPlugins.cpp
}

} // namespace sf
