// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Remesh > QRemesh and Part > Project: the classic QRemesh and ProjectAll. QRemesh (core/QRemesh.h) runs
// on a worker thread with a progress bar and Cancel, then replaces the Part as one undo step (optionally
// keeping the original as a hidden Part below it). ProjectAll (core/Projection.h) is quick, so it runs
// as the project_all command. The console shows both as script lines. The QRemesh Guides brush (the classic
// QRemesh Guides, core/QRemeshGuides.h) draws the curves QRemesh follows.
#include "app/App.h"
#include "app/Demo.h"
#include "app/Palettes.h"
#include "app/Ui.h"
#include "app/I18n.h"
#include "app/Theme.h"

#include "core/HardwareProfile.h"
#include "core/KeepMasked.h"
#include "core/MeshCheck.h"
#include "core/MemoryGuard.h"
#include "core/Dyntopo.h"
#include "core/Texture.h"
#include "core/QuickRemesh.h"
#include "core/TextureTransfer.h"
#include "core/UvTransfer.h"
#include "core/Voxel.h"

#include <IconsLucide.h>
#include <imgui_internal.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <thread>
#include <utility>

namespace sf {

namespace {

constexpr const char* kQRemeshPath = "Tool > Remesh > Quad Remesh";
constexpr const char* kProjectPath = "Tool > Parts > Project";
constexpr const char* kClothPath = "Tool > Cloth";

// Faces as a modeller counts them: quads once, plus loose triangles.
size_t faceCount(const Mesh& m) { return m.triangleCount() - m.quadCount(); }

int symmetryAxis(const Symmetry& s) { return s.y && !s.x ? 1 : s.z && !s.x && !s.y ? 2 : 0; }

constexpr float kGuideErasePx = 12.0f; // the eraser's radius
constexpr float kGuideJoinPx = 10.0f; // a curve that starts or ends this near the end of another joins it

bool ctrlHeld(SDL_Keymod mod) { return (mod & (SDL_KMOD_CTRL | SDL_KMOD_GUI)) != 0; }

// Distance from p to the segment ab, on screen.
float segmentDistance(ImVec2 p, ImVec2 a, ImVec2 b) {
    const float dx = b.x - a.x, dy = b.y - a.y, l2 = dx * dx + dy * dy;
    const float t = l2 > 0.0f ? std::clamp(((p.x - a.x) * dx + (p.y - a.y) * dy) / l2, 0.0f, 1.0f) : 0.0f;
    return std::hypot(a.x + dx * t - p.x, a.y + dy * t - p.y);
}

} // namespace

void App::registerRetopoUiActions() {
    auto add = [this](const char* id, const char* label, const char* palette, std::function<void()> run,
                      std::function<bool()> enabled, const char* description, const char* command) {
        Action a;
        a.id = id;
        a.label = label;
        a.palette = palette;
        a.run = std::move(run);
        a.enabled = std::move(enabled);
        a.description = description;
        a.command = command;
        actions_.add(std::move(a));
    };
    add("geometry.qremesh", "Quad Remesh", kQRemeshPath, [this] { startQRemesh(); },
        [this] { return !qremesh_ && doc_.mesh.triangleCount() > 0; },
        "Automatic quad retopology: rebuilds the Part as clean, all-quad topology whose "
        "edge loops follow the forms, close to Target Quads. Runs in the background (Cancel stops it); undoable. "
        "Then divide it and use Part > Project > Project Detail to bring the detail back.",
        "qremesh");
    {
        Action a;
        a.id = "brush.qremesh_guides";
        a.label = "Quad Remesh Guides";
        a.icon = ICON_LC_SPLINE;
        a.palette = kQRemeshPath;
        a.run = [this] { setGuidesMode(!guidesMode_); };
        a.checked = [this] { return guidesMode_; };
        a.description = "The Quad Remesh Guides brush: drag on the model to draw a curve for "
                        "Quad Remesh's edge loops to follow, around an eye, the mouth or a joint. A curve that ends where "
                        "it started becomes a loop. Symmetry mirrors it; Alt+click a curve to delete it. Pick any "
                        "brush to sculpt again.";
        actions_.add(std::move(a));
    }
    add("geometry.qremesh_guides_delete_last", "Delete Last", kQRemeshPath,
        [this] { runCommand("qremesh_guide_delete_last"); }, [this] { return doc_.qremeshGuides.size() > foldGuideCount(doc_.qremeshGuides); },
        "Delete the last Quad Remesh guide curve drawn (with its mirror copies).", "qremesh_guide_delete_last");
    add("geometry.qremesh_guides_to_edges", "Push to Edges", kQRemeshPath,
        [this] { runCommand("qremesh_guides_to_edges", {{"reach", 0.1 * double(retopo_.edgeReach)}, {"angle", double(retopo_.edgeAngle)}}); },
        [this] { return doc_.qremeshGuides.size() > foldGuideCount(doc_.qremeshGuides); },
        "Move every Quad Remesh guide onto the hard edges and creases beside it, as far away as Reach says. Parts of a guide "
        "with no edge near stay where they are.", "qremesh_guides_to_edges");
    add("geometry.qremesh_guides_clear", "Clear", kQRemeshPath, [this] { runCommand("qremesh_guides_clear"); },
        [this] { return doc_.qremeshGuides.size() > foldGuideCount(doc_.qremeshGuides); },
        "Delete every Quad Remesh guide curve of this Part.", "qremesh_guides_clear");
    {
        Action a; // Tool > Cloth > Fold guides (PanelCloth.cpp): the same brush mode, drawing Fold guides
        a.id = "brush.fold_guides";
        a.label = "Fold Guides";
        a.icon = ICON_LC_SPLINE;
        a.palette = kClothPath;
        a.run = [this] { setGuidesMode(!(guidesMode_ && guidesFold_), true); };
        a.checked = [this] { return guidesMode_ && guidesFold_; };
        a.description = "The Fold Guides brush: drag on a cloth Part to draw a curve the Cloth brush and Drape pull folds "
                        "along. A curve that ends where it started becomes a loop. Symmetry mirrors it; Alt+click a curve "
                        "to delete it. Pick any brush to sculpt again.";
        actions_.add(std::move(a));
    }
    add("cloth.fold_guides_delete_last", "Delete Last", kClothPath, [this] { runCommand("fold_guide_delete_last"); },
        [this] { return foldGuideCount(doc_.qremeshGuides) > 0; },
        "Delete the last Fold guide curve drawn (with its mirror copies).", "fold_guide_delete_last");
    add("cloth.fold_guides_clear", "Clear", kClothPath, [this] { runCommand("fold_guides_clear"); },
        [this] { return foldGuideCount(doc_.qremeshGuides) > 0; }, "Delete every Fold guide curve of this Part.",
        "fold_guides_clear");
    add("part.project_all", "Project Detail", kProjectPath, [this] {
            runCommand("project_all", {{"distance", double(retopo_.projectDist)}, {"mean", retopo_.projectMean},
                                       {"blur", double(retopo_.projectBlur)}, {"geometry", retopo_.projectGeometry},
                                       {"vertexpaint", retopo_.projectVertexPaint}});
        },
        [this] {
            for (int i = 0; i < doc_.partCount(); ++i)
                if (i != doc_.activePart && doc_.parts[size_t(i)].visible) return true;
            return false;
        },
        "Project the shape and vertex paint of every other visible Part onto this one: each vertex moves along its "
        "normal to the nearest surface within Dist. The mask holds vertices back. Typical use: Quad Remesh a copy, divide "
        "it a few times, show the original, Project Detail.",
        "project_all");
}

namespace {

// Keep Masked (#43): the triangles to keep, or empty when it's off or nothing is masked. `allMasked`: there's
// nothing left to remesh.
std::vector<uint8_t> keptForRemesh(const Mesh& mesh, bool keepMasked, bool& allMasked) {
    allMasked = false;
    std::vector<uint8_t> keep = keepMasked ? keepMaskedTriangles(mesh) : std::vector<uint8_t>();
    if (std::find(keep.begin(), keep.end(), 1) == keep.end()) return {};
    allMasked = std::find(keep.begin(), keep.end(), 0) == keep.end();
    return keep;
}

// Fill Holes First (Quad Remesh): `mesh` becomes its closed self when `close`; otherwise, an open Part gets a hint. Returns the
// status note ("; ..."), or "" when there was nothing to say.
std::string closeHolesFirst(Mesh& mesh, bool close) {
    if (!close) return hasOpenBoundary(mesh) ? "; the Part has open holes: tick Fill Holes First for a closed result" : std::string();
    HoleFixOptions o;
    o.newGroup = false; // (the caps join the surface: no face group of their own to steer the quads)
    o.refine = false;   // (plain triangulation: the quads resample it, and a faired patch's tiny curvature steps pit the mirror seam)
    o.dropStray = true; // (a loose triangle can't be capped and would only become a piece of its own)
    HoleFixStats stats;
    Mesh closed;
    if (fixHoles(mesh, closed, stats, o)) mesh = std::move(closed);
    const std::string said = holeFixSummary(stats);
    return said.empty() ? std::string() : "; Fill Holes First: " + said;
}

} // namespace

void App::startQRemesh() {
    if (qremesh_ || doc_.mesh.triangleCount() == 0) return;
    // (#163 asked before a remesh on a partly hidden Part; #244: the hidden faces now carry across, so there is nothing to ask)
    if (!levelsAllow("Quad Remesh", [this] { startQRemesh(); })) return;  // #173
    if (doc_.sculptor.strokeActive()) endStroke();
    bool allMasked = false;
    std::vector<uint8_t> keep = keptForRemesh(doc_.mesh, retopo_.keepMasked, allMasked);
    if (allMasked) {
        status_ = "Quad Remesh: everything is masked, so nothing would change (Keep Masked)";
        return;
    }
    QRemeshOptions o;
    o.method = retopo_.method == 1 ? QRemeshMethod::Legacy : QRemeshMethod::V2;
    o.targetQuads = std::clamp(retopo_.target, kQRemeshMinTarget, 2'000'000);
    o.adaptive = retopo_.adaptive;
    o.keepGroups = retopo_.keepGroups;
    o.detectEdges = retopo_.detectEdges;
    o.useVertexPaint = retopo_.useVertexPaint;
    o.fuseOverlapping = retopo_.fuseOverlapping;
    o.symmetryAxis = retopo_.symmetry ? symmetryAxis(symmetry_) : -1;
    o.guides = remeshGuides(doc_.qremeshGuides);
    o.guideStrength = std::clamp(curvesStrength_, 0.0f, 100.0f) / 100.0f;

    auto job = std::make_unique<QRemeshJob>();
    job->progress = std::make_shared<std::atomic<float>>(0.0f);
    job->cancel = std::make_shared<std::atomic<bool>>(false);
    job->result = std::make_shared<Mesh>();
    job->stats = std::make_shared<QRemeshStats>();
    o.passes = job->passes;
    job->error = std::make_shared<std::string>();
    job->part = doc_.activePartInfo().id;
    job->triangles = doc_.mesh.triangleCount();
    job->keepOriginal = retopo_.keepOriginal;
    job->args = {{"target", double(o.targetQuads)}, {"adaptive", double(o.adaptive)}};
    if (o.method == QRemeshMethod::Legacy) job->args["method"] = std::string("legacy");
    if (o.keepGroups) job->args["keep_groups"] = true;
    if (!o.detectEdges) job->args["detect_edges"] = false;
    if (o.useVertexPaint) job->args["use_vertexpaint"] = true;
    if (o.fuseOverlapping) job->args["fuse_overlapping"] = true;
    if (retopo_.closeHoles && keep.empty()) job->args["fill_holes"] = true;
    if (o.symmetryAxis >= 0) job->args["symmetry"] = std::string(1, char('x' + o.symmetryAxis));
    if (job->keepOriginal) job->args["keep_original"] = true;
    if (!keep.empty()) job->args["keep_masked"] = true;
    if (!o.guides.empty() && std::abs(curvesStrength_ - 50.0f) > 0.01f) job->args["curves_strength"] = double(curvesStrength_);
    const bool keepTexture = keepTexture_;
    if (!keepTexture && hasTexture(doc_.mesh)) job->args["keep_texture"] = false;
    job->textureNote = std::make_shared<std::string>();

    std::promise<bool> promise;
    job->done = promise.get_future();
    std::thread([promise = std::move(promise), source = std::make_shared<Mesh>(doc_.mesh), o, progress = job->progress,
                 cancel = job->cancel, result = job->result, stats = job->stats, error = job->error,
                 note = job->textureNote, keepTexture, keep = std::move(keep), closeHoles = retopo_.closeHoles]() mutable {
        bool ok = false;
        try { // (a bad_alloc or a failed check in here is the job's error, never the end of the app: the Part stays as it was)
            // Fill Holes First: the open Part is made watertight (cracks sewn, caps) so the quads come out clean and closed. (Keep
            // Masked picks triangles of the Part as it is: no holes are closed then.)
            std::string holes = keep.empty() ? dropDuplicateTrianglesFirst(*source) : std::string();
            if (keep.empty()) holes += weldSeamsFirst(*source);
            if (keep.empty()) holes += closeHolesFirst(*source, closeHoles);
            // With a texture to keep, QRemesh takes the first 80% of the bar and Auto UV + transfer the rest.
            const float share = hasTexture(*source) && keepTexture ? 0.8f : 1.0f;
            // Keep Masked: the unmasked part is remeshed on its own, then the masked part is joined back to it.
            ok = qremesh(keep.empty() ? *source : unmaskedPart(*source, keep), o, *result, *error, [&](float f) {
                progress->store(f * share);
                return !cancel->load();
            }, stats.get());
            if (!ok && qremeshLeftHoles(*error)) *error += ": the Part is unchanged (Fill Holes First or a different Target Quads may help)";
            if (ok && !keep.empty()) {
                Mesh stitched;
                ok = stitchKeptTriangles(*source, keep, *result, stitched, *error);
                if (ok) *result = std::move(stitched);
                else *error = "Quad Remesh (Keep Masked): " + *error;
            }
            if (ok) {
                *note = holes + carryTextureNote(*source, *result, keepTexture, [&](float f) {
                    progress->store(share + (1.0f - share) * f);
                    return !cancel->load();
                });
                if (!cancel->load()) *note += carryUvsNote(*source, *result, keepTexture);
            }
            if (ok && cancel->load()) {
                ok = false;
                *error = "Quad Remesh cancelled";
            }
        } catch (const std::exception& e) {
            ok = false;
            *error = std::string("Quad Remesh failed: ") + e.what() + " (the Part is unchanged)";
        } catch (...) {
            ok = false;
            *error = "Quad Remesh failed (the Part is unchanged)";
        }
        promise.set_value(ok);
    }).detach();
    qremesh_ = std::move(job);
    qremeshNote_.clear();
    status_ = "Quad Remesh: " + std::to_string(faceCount(doc_.mesh)) + " polygons to about " + std::to_string(o.targetQuads) +
              " quads...";
}

const VoxelRemeshEstimate& App::voxelEstimate() {
    VoxelEstimateCache& c = voxelEstimate_;
    const uint32_t part = doc_.activePartInfo().id;
    const uint64_t revision = doc_.undo.revision();
    const size_t triangles = doc_.mesh.triangleCount();
    // The area once per change of the Part (not per dab while a dynamic-topology stroke adds triangles).
    const bool stale = c.part != part || c.revision != revision || c.triangles != triangles;
    if (stale && !(doc_.sculptor.strokeActive() && c.part == part)) {
        c.part = part, c.revision = revision, c.triangles = triangles;
        c.area = surfaceArea(doc_.mesh);
        c.resolution = 0;
    }
    if (c.resolution != voxelResolution_) {
        c.resolution = voxelResolution_;
        c.estimate = estimateVoxelRemesh(doc_.mesh, voxelResolution_, c.area);
    }
    return c.estimate;
}

// Customize Shelves, Ctrl+Alt: a slider is drawn inert (beginShelfGrab) and a button over it takes the press (endShelfGrab), so
// it can be dragged onto a shelf as `item` instead of moving its value or the palette under it. The press is taken by hand
// (as Shell.cpp's grab): over the inert slider it would otherwise fall through to the palette's window move, and the drag
// source (which needs an active item) never began.
bool App::beginShelfGrab() {
    const bool grab = layout_.customize && ui::CtrlHeld() && ui::AltHeld();
    if (grab) ImGui::PushItemFlag(ImGuiItemFlags_Disabled, true);
    return grab;
}

void App::endShelfGrab(const char* buttonId, const char* item, const char* title) {
    ImGui::PopItemFlag();
    const ImVec2 lo = ImGui::GetItemRectMin(), hi = ImGui::GetItemRectMax();
    ImGui::SetCursorScreenPos(lo);
    ImGui::InvisibleButton(buttonId, ImVec2(std::max(hi.x - lo.x, 1.0f), std::max(hi.y - lo.y, 1.0f)));
    ImGuiContext& g = *ImGui::GetCurrentContext();
    if (ImGui::IsMouseClicked(0) && ImGui::IsWindowHovered() && ImGui::IsMouseHoveringRect(lo, hi) && g.ActiveId == 0) {
        ImGui::SetActiveID(ImGui::GetItemID(), ImGui::GetCurrentWindow());
        g.ActiveIdMouseButton = 0;
    }
    ui::UiItemDragSource(*this, item, title);
}

void App::drawGuideStrength(bool compact) {
    if (!compact) ImGui::SetNextItemWidth(-1);
    const bool grab = !compact && beginShelfGrab();
    ui::SliderInside(compact ? "##qcurves.shelf" : "##qcurves", &curvesStrength_, 0.0f, 100.0f, "Guide Strength %.0f");
    if (grab) endShelfGrab("##qcurvesgrab", "widget.guide_strength", "Guide Strength");
}

void App::drawTargetQuads(bool compact) {
    if (!compact) ImGui::SetNextItemWidth(-1);
    const bool grab = !compact && beginShelfGrab();
    if (tray::SliderInt(compact ? "##qtarget.shelf" : "##qtarget", &retopo_.target, kQRemeshMinTarget, 200000, "Target Quads %d", ImGuiSliderFlags_Logarithmic))
        retopo_.targetSet = true;
    if (grab) endShelfGrab("##qtargetgrab", "widget.target_quads", "Target Quads");
}

void App::drawVoxelResolution(bool compact) {
    voxelResolution_ = std::clamp(voxelResolution_, kVoxelResolutionMin, kVoxelResolutionMax);
    // The travel (core/Voxel.cpp): 4-31 first (log), then 32-512 on most of it, 528-2048 and 2112-4096 at the end. Ctrl+click types a
    // number (so does a double-click, like every slider), and the presets below jump to Coarse / Medium / Fine / Very fine (Medium is 200, the default).
    if (!compact) ImGui::SetNextItemWidth(-1);
    const bool grab = !compact && beginShelfGrab();
    float t = voxelSliderFromResolution(voxelResolution_);
    std::string label = tr("Resolution %d");
    if (const size_t at = label.find("%d"); at != std::string::npos) label.replace(at, 2, std::to_string(voxelResolution_));
    const int before = voxelResolution_;
    if (ui::SliderInside("##voxres", &t, 0.0f, 1.0f, label.c_str(), ImGuiSliderFlags_NoInput)) voxelResolution_ = voxelResolutionFromSlider(t);
    const ImVec2 sliderMin = ImGui::GetItemRectMin(); // (the typed field opens just above it: never over the preset buttons below)
    if (grab) {
        endShelfGrab("##voxresgrab", "widget.voxel_resolution", "Voxel Resolution");
    } else if (ImGui::IsItemHovered() && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
        // Ctrl+click or a double-click types a number, like every slider (the first click of a double-click moved it:
        // that one is put back).
        static int beforeClick = 0;
        const bool dbl = ImGui::GetIO().MouseClickedCount[0] == 2;
        if (!ui::CtrlHeld() && !dbl) {
            beforeClick = before;
        } else {
            voxelResolution_ = ui::CtrlHeld() ? before : beforeClick; // (a Ctrl+click doesn't move it)
            ImGui::ClearActiveID();
            voxelResolutionTyped_ = voxelResolution_;
            ImGui::OpenPopup("##voxrestype");
        }
    }
    ui::HelpText("Resolution", nullptr,
                 "Voxels across the model, 4 to 4096: higher keeps more detail and makes more triangles (about 4x "
                 "for each doubling). 4 to 16 gives about 100 to 2,000 triangles to start a sculpt from; a loose "
                 "piece smaller than a voxel can vanish (the status line says so). The buttons under it jump to "
                 "Coarse, Medium, Fine and Very fine. The line under the buttons estimates the result. Above 512 a remesh can "
                 "make tens of millions of triangles and take minutes; it asks once first. If it needs more than the free memory it "
                 "asks every time (swap makes it slow), and it won't start if the computer can't hold it at all. "
                 "Ctrl+click or double-click to type a value; Medium goes back to 200.",
                 "Tool > Remesh");
    ImGui::SetNextWindowPos(ImVec2(sliderMin.x, sliderMin.y - 2.0f * uiScale_), ImGuiCond_Always, ImVec2(0.0f, 1.0f));
    if (ImGui::BeginPopup("##voxrestype")) {
        ImGui::SetNextItemWidth(120.0f * uiScale_);
        if (ImGui::IsWindowAppearing()) ImGui::SetKeyboardFocusHere();
        ImGui::InputInt(tr("Resolution##voxrestype"), &voxelResolutionTyped_, 0, 0);
        if (ImGui::IsItemDeactivatedAfterEdit() || ImGui::IsKeyPressed(ImGuiKey_Enter)) {
            voxelResolution_ = std::clamp(voxelResolutionTyped_, kVoxelResolutionMin, kVoxelResolutionMax);
            ImGui::CloseCurrentPopup();
        } else if (ImGui::IsKeyPressed(ImGuiKey_Escape)) {
            ImGui::CloseCurrentPopup(); // Esc cancels in one press (the field's own Esc only ends the typing)
        }
        ImGui::EndPopup();
    }
    if (voxelResolution_ <= kVoxelDenseMax) voxelHighResOk_ = false; // (asks again on the next trip above 512)
    if (!compact) { // presets: one click to a starting point (the same with a pen or a finger as a mouse)
        struct Preset { const char* label; int resolution; const char* id; };
        const Preset presets[] = {{tr("Coarse"), 16, "##voxpreset.coarse"}, {tr("Medium"), kVoxelResolutionDefault, "##voxpreset.medium"},
                                  {tr("Fine"), 512, "##voxpreset.fine"}, {tr("Very fine"), 1024, "##voxpreset.veryfine"}};
        const ImGuiStyle& st = ImGui::GetStyle();
        const float w = (ImGui::GetContentRegionAvail().x - st.ItemSpacing.x * 3.0f) / 4.0f;
        for (int i = 0; i < 4; ++i) {
            if (i) ImGui::SameLine();
            const bool on = voxelResolution_ == presets[i].resolution;
            if (on) ImGui::PushStyleColor(ImGuiCol_Button, theme::ink(theme::brand));
            if (ImGui::Button((std::string(presets[i].label) + presets[i].id).c_str(), ImVec2(w, 0))) voxelResolution_ = presets[i].resolution;
            if (on) ImGui::PopStyleColor();
        }
    }
    if (compact || doc_.mesh.triangleCount() == 0) return;
    const VoxelRemeshEstimate& e = voxelEstimate();
    const std::string tris = formatTriangles(e.triangles);
    char line[256];
    bool fits = true;
    MemoryTier tier = MemoryTier::Fits;
    const MemoryLimits limits = memoryLimits();
    tier = classifyMemory(e.bytes, limits);
    fits = tier == MemoryTier::Fits;
    if (fits && voxelResolution_ <= kVoxelDenseMax) // (the everyday range: memory only when it is a problem)
        std::snprintf(line, sizeof line, tr("About %s triangles"), tris.c_str());
    else if (fits)
        std::snprintf(line, sizeof line, tr("About %s triangles, ~%s of memory"), tris.c_str(), memoryText(e.bytes).c_str());
    else
        std::snprintf(line, sizeof line, tier == MemoryTier::NeedsSwap ? tr("About %s triangles, needs ~%s, %s free (may use swap)")
                                                                       : tr("About %s triangles, needs ~%s, %s free"),
                      tris.c_str(), memoryText(e.bytes).c_str(), memoryText(limits.available).c_str());
    if (smallFont()) ImGui::PushFont(smallFont());
    ImGui::PushStyleColor(ImGuiCol_Text, fits ? theme::textDim : tier == MemoryTier::NeedsSwap ? theme::ink(theme::brand) : theme::danger);
    ImGui::TextWrapped("%s", line); // (the swap and red lines are long: wrap, never clip at the panel edge)
    ImGui::PopStyleColor();
    if (smallFont()) ImGui::PopFont();
    ui::HelpText("Estimate", nullptr,
                 "About how many triangles Voxel Remesh makes at this Resolution, from the Part's surface area (fine "
                 "detail smaller than a voxel counts, so a dense scan comes out lower). Above 512 also the memory the "
                 "remesh needs; in orange when that is more than is free now but could run on swap (slow), in red when the "
                 "computer can't hold it at all.",
                 "Tool > Remesh");
}

void App::drawVoxelHighResConfirm() {
    if (!voxelHighResConfirm_.open) return;
    const float s = uiScale_;
    const bool swap = voxelHighResConfirm_.swap;
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(ImVec2(vp->WorkPos.x + vp->WorkSize.x * 0.5f, vp->WorkPos.y + vp->WorkSize.y * 0.5f),
                            ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
    bool open = true;
    if (!ImGui::Begin(swap ? tr("Remesh may use swap") : tr("High resolution remesh"), &open,
                      ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::End();
        if (!open) voxelHighResConfirm_ = {};
        return;
    }
    const VoxelRemeshEstimate& e = voxelEstimate();
    const MemoryCheck c = checkMemory(e.bytes);
    ImGui::PushTextWrapPos(460 * s);
    if (swap) {
        char what[512];
        std::snprintf(what, sizeof what, tr("Voxel Remesh at resolution %d makes about %s triangles."), voxelResolution_,
                      formatTriangles(e.triangles).c_str());
        ImGui::Text("%s", what);
        char need[256];
        std::snprintf(need, sizeof need, tr("This needs about %s; %s is free. It may use swap and be slow."), memoryText(e.bytes).c_str(),
                      memoryText(c.availableBytes).c_str());
        ImGui::TextColored(theme::ink(theme::brand), "%s", need);
        const std::string limit = "Limit used: " + memoryCeilingText(memoryLimits());
        if (smallFont()) ImGui::PushFont(smallFont());
        ImGui::TextColored(theme::textDim, "%s", limit.c_str());
        if (smallFont()) ImGui::PopFont();
        ImGui::TextWrapped("%s", tr("Your work is saved to the recovery copy first. Cancel in Tool > Remesh stops it and the Part "
                                    "stays as it is. This asks every time. A lower Resolution is lighter."));
    } else {
        char what[512];
        std::snprintf(what, sizeof what, tr("Voxel Remesh at resolution %d makes about %s triangles and needs about %s of memory (%s free)."),
                      voxelResolution_, formatTriangles(e.triangles).c_str(), memoryText(e.bytes).c_str(), memoryText(c.availableBytes).c_str());
        ImGui::Text("%s", what);
        ImGui::TextWrapped("%s", tr("It can take a few minutes; Cancel in Tool > Remesh stops it and the Part stays as it is. "
                                    "This won't ask again until the Resolution goes back to 512 or less."));
        // Only for a heavy result: tens of millions of triangles, or most of the free memory.
        if (e.triangles > 10'000'000 || (c.availableBytes > 0 && e.bytes > c.availableBytes / 2))
            ImGui::TextWrapped("%s", tr("Sculpting that many triangles needs a fast computer: Decimate or a lower Resolution makes it lighter."));
    }
    ImGui::PopTextWrapPos();
    bool go = false;
    if (swap) {
        if (ImGui::Button(tr("Proceed anyway##voxelswap"), ImVec2(160 * s, 0))) go = true;
        ImGui::SameLine();
        if (ImGui::IsWindowAppearing()) ImGui::SetKeyboardFocusHere(); // Cancel is the default: Enter and Escape cancel too
        if (ImGui::Button(tr("Cancel##voxelswap"), ImVec2(120 * s, 0)) || (!ImGui::IsWindowAppearing() && ImGui::IsKeyPressed(ImGuiKey_Enter)) ||
            ImGui::IsKeyPressed(ImGuiKey_Escape))
            open = false;
    } else {
        if (ImGui::Button(tr("Remesh##voxelhighres"), ImVec2(140 * s, 0))) go = true;
        ImGui::SameLine();
        if (ImGui::Button(tr("Cancel##voxelhighres"), ImVec2(120 * s, 0))) open = false;
    }
    ImGui::End();
    if (go) {
        const RemeshTrigger trigger = voxelHighResConfirm_.trigger;
        voxelHighResConfirm_ = {};
        if (swap) voxelSwapOk_ = true; // (this one run only: the next remesh asks again)
        else voxelHighResOk_ = true;
        startVoxelRemesh(trigger);
        voxelSwapOk_ = false; // (in case it stopped before the check)
    } else if (!open) {
        voxelHighResConfirm_ = {};
        status_ = "Voxel Remesh cancelled";
    }
}

void App::startVoxelRemesh(RemeshTrigger trigger) {
    if (voxelRemesh_) return;
    // (#163 asked on a partly hidden Part; #244: hidden faces, mask and Parts carry across the remesh, so nothing is asked.)
    voxelResolution_ = std::clamp(voxelResolution_, kVoxelResolutionMin, kVoxelResolutionMax);
    // The key and the button's own remesh go on (the levels' undo notice says so); a remesh nobody asked for after a stroke
    // asks first, and a Cancel is remembered for the Part (its note says why, once, instead of asking after every stroke).
    std::function<void()> declined;
    if (trigger == RemeshTrigger::AfterStroke)
        declined = [this, part = doc_.activePartInfo().id] {
            if (remeshSkipNoted_.insert({part, 0}).second) toastInViewport(remeshSkippedNote(0));
        };
    if (!levelsAllow("Voxel Remesh", [this, trigger] { startVoxelRemesh(trigger); }, trigger == RemeshTrigger::Quick, std::move(declined)))
        return;
    Args args{{"resolution", double(voxelResolution_)}};
    if (voxelKeepMasked_) args["keep_masked"] = true;
    bool allowSwap = false;
    {
        // ONE estimate (core/Voxel.h) and ONE dialog for every Resolution. Past the free memory it asks every time (it may
        // use swap and be slow), and past RAM + the most swap it won't start at all (it would take the whole computer
        // down). Only above 512 does a remesh that fits ask once first (tens of millions of triangles, minutes).
        const VoxelRemeshEstimate& e = voxelEstimate();
        const MemoryLimits limits = memoryLimits();
        const MemoryTier tier = classifyMemory(e.bytes, limits);
        if (tier == MemoryTier::TooBig) {
            status_ = voxelRemeshTooBigMessage(doc_.mesh, voxelResolution_, limits);
            lastCommandOk_ = false;
            return;
        }
        if (tier == MemoryTier::NeedsSwap) {
            if (!std::exchange(voxelSwapOk_, false)) {
                voxelHighResConfirm_ = {true, trigger, true};
                status_ = memorySwapMessage(e.bytes, limits.available) + " Proceed or cancel in the dialog";
                return;
            }
            allowSwap = true;
        } else if (voxelResolution_ <= kVoxelDenseMax) {
            voxelHighResOk_ = false;
        } else if (!voxelHighResOk_) {
            voxelHighResConfirm_ = {true, trigger, false};
            status_ = "Voxel Remesh at " + std::to_string(voxelResolution_) + ": about " + formatTriangles(e.triangles) +
                      " triangles. Remesh or cancel in the dialog";
            return;
        }
    }
    // Always in the background with progress, so the UI never freezes (keeping a texture adds Auto UV of the
    // result, seconds to minutes); the result lands as the remesh command's would (pollVoxelRemesh).
    if (doc_.sculptor.strokeActive()) endStroke();
    if (allowSwap && interactive() && !prefDir_.empty() && unsaved()) { // (the crash recovery path: Restore on the next start)
        if (!autosaveNow()) { // (sets status_ "Autosave failed: ...")
            status_ = "Voxel Remesh not started: the recovery copy couldn't be saved first (" + status_ + "). Save the project, then try again";
            lastCommandOk_ = false;
            return;
        }
    }
    auto job = std::make_unique<VoxelRemeshJob>();
    job->trigger = trigger;
    job->restarts = std::exchange(voxelRemeshRestarts_, 0);
    job->revision = doc_.undo.revision();
    job->progress = std::make_shared<std::atomic<float>>(0.0f);
    job->cancel = std::make_shared<std::atomic<bool>>(false);
    job->result = std::make_shared<Mesh>();
    job->error = std::make_shared<std::string>();
    job->note = std::make_shared<std::string>();
    job->lead = std::make_shared<std::string>();
    job->part = doc_.activePartInfo().id;
    job->triangles = doc_.mesh.triangleCount();
    job->resolution = voxelResolution_;
    bool allMasked = false;
    std::vector<uint8_t> keep = keptForRemesh(doc_.mesh, voxelKeepMasked_, allMasked);
    if (allMasked) {
        status_ = "Remesh: everything is masked, so nothing would change (Keep Masked)";
        return;
    }
    job->keepMasked = !keep.empty();
    job->keepTexture = keepTexture_;
    job->keepGroups = voxelKeepGroups_ && doc_.mesh.hasFaceGroups();
    job->allowSwap = allowSwap;
    const bool texture = hasTexture(doc_.mesh) && keepTexture_;
    std::promise<bool> promise;
    job->done = promise.get_future();
    std::shared_ptr<Mesh> source;
    try {
        source = std::make_shared<Mesh>(doc_.mesh);
    } catch (const std::bad_alloc&) { // not even a copy of the Part fits: nothing started, the Part is as it was
        status_ = "Voxel Remesh not started: out of memory. Close other apps or lower the Resolution";
        lastCommandOk_ = false;
        return;
    }
    std::thread([promise = std::move(promise), source = std::move(source), res = job->resolution, allowSwap,
                 progress = job->progress, cancel = job->cancel, result = job->result, error = job->error,
                 note = job->note, lead = job->lead, keep = std::move(keep), texture, keepTexture = keepTexture_,
                 keepGroups = job->keepGroups]() mutable {
        bool ok = false;
        try {
            progress->store(0.02f);
            const float remeshShare = texture ? 0.13f : 0.9f; // the rest: Keep Masked, then the texture's Auto UV
            VoxelRemeshNotes notes;
            *result = voxelRemesh(*source, res, error.get(), [&](float f) {
                progress->store(0.02f + remeshShare * f);
                return !cancel->load();
            }, allowSwap, keepGroups, &notes);
            *lead = voxelRemeshNote(notes); // (first on the status line: a long one is cut short)
            ok = result->triangleCount() > 0;
            if (ok && !keep.empty()) { // Keep Masked: the masked part goes back in, joined to the new surface
                Mesh stitched;
                std::string keepNote;
                ok = stitchKeptTriangles(*source, keep, *result, stitched, *error, &keepNote);
                if (ok) *result = std::move(stitched);
                else *error = "Remesh (Keep Masked): " + *error;
                if (ok && !keepNote.empty()) *note = "; Keep masked: " + keepNote;
            }
            progress->store(texture ? 0.15f : 0.98f);
            if (ok) *note = carryTextureNote(*source, *result, keepTexture, [&](float f) {
                progress->store(0.15f + 0.85f * f);
                return !cancel->load();
            }) + vertexPaintNote(*source, *result) + *note;
            if (ok && cancel->load()) {
                ok = false;
                *error = "Voxel Remesh cancelled";
            }
        } catch (const std::bad_alloc&) { // ran out of memory midway: no half mesh, the Part stays as it was
            ok = false;
            *result = Mesh();
            *error = "Voxel Remesh ran out of memory; the Part is unchanged. Close other apps or lower the Resolution";
        }
        promise.set_value(ok);
    }).detach();
    const int res = job->resolution;
    autoRemeshDue_ = false; // (this remesh covers every stroke so far)
    voxelRemesh_ = std::move(job);
    status_ = trigger == RemeshTrigger::AfterStroke ? "Remesh after stroke: the stroke stretched the surface, remeshing at " +
                                                          std::to_string(res) + "..."
              : trigger == RemeshTrigger::Quick ? "Quick Remesh: remeshing at resolution " + std::to_string(res) + "..."
              : texture                          ? "Voxel Remesh: remeshing and keeping the texture..."
                                                 : "Voxel Remesh: remeshing...";
}

void App::pollVoxelRemesh() {
    // Remesh after each stroke: a stretching stroke asks; the remesh starts once no stroke or job is in the way. It is for
    // the Part of that stroke: with another one active by then it is dropped.
    if (autoRemeshDue_ && autoRemeshPart_ != doc_.activePartInfo().id) autoRemeshDue_ = false;
    if (autoRemeshDue_ && !voxelRemesh_ && !jobWaitsForStroke()) {
        autoRemeshDue_ = false;
        quickRemesh(RemeshTrigger::AfterStroke);
    }
    if (!voxelRemesh_) return;
    const char* name = voxelRemesh_->trigger == RemeshTrigger::Quick         ? "Quick Remesh: "
                       : voxelRemesh_->trigger == RemeshTrigger::AfterStroke ? "Remesh after stroke: "
                                                                             : "Voxel Remesh: ";
    if (voxelRemesh_->done.wait_for(std::chrono::seconds(0)) != std::future_status::ready) {
        status_ = name + std::to_string(int(voxelRemesh_->progress->load() * 100.0f)) + "%";
        return;
    }
    if (jobWaitsForStroke()) return; // (the result lands when the stroke ends)
    const std::unique_ptr<VoxelRemeshJob> job = std::move(voxelRemesh_);
    if (!job->done.get()) {
        status_ = *job->error;
        return;
    }
    int index = -1; // the Part it was asked for, active or not
    for (int i = 0; i < doc_.partCount(); ++i)
        if (doc_.parts[size_t(i)].id == job->part) index = i;
    if (job->trigger != RemeshTrigger::Button && index >= 0 && doc_.partUndo(index).revision() != job->revision) {
        if (index != doc_.activePart) { // (a remesh starts on the active Part)
            status_ = std::string(name) + "stopped, its Part changed and another Part is active now";
            return;
        }
        // Sculpted (or undone) while it ran: landing would throw that work away, so it remeshes the Part as it is now.
        // Twice at most in a row (Quick Remesh is on by default since 0.14.0): a key pressed by mistake mid-stroke must
        // not keep the computer remeshing for as long as the sculpting goes on.
        if (job->restarts >= 2) {
            status_ = std::string(name) + "the Part kept changing while it was remeshed; nothing landed. Remesh again when you pause";
            return;
        }
        status_ = std::string(name) + "the Part changed while it was remeshed, remeshing again...";
        voxelRemeshRestarts_ = job->restarts + 1;
        startVoxelRemesh(job->trigger);
        return;
    }
    if (index < 0 || doc_.partMesh(index).triangleCount() != job->triangles) {
        status_ = "Voxel Remesh skipped: the Part changed while it was being remeshed";
        return;
    }
    const JobPart part(*this, index);
    try {
        doc_.replaceMeshUndoable(std::move(*job->result), "Remesh", true); // as the remesh command
    } catch (const std::bad_alloc&) { // (replaceMeshUndoable put the Part back)
        status_ = "Voxel Remesh ran out of memory landing the result; the Part is unchanged. Close other apps or lower the Resolution";
        lastCommandOk_ = false;
        return;
    }
    // The fine-crease hint: not after the person raised the Resolution past the default themselves, and once per Part
    // and Resolution a session (a common remesh would repeat it every time).
    if (!job->lead->empty() && (job->resolution > kVoxelResolutionDefault || !creaseHintShown_.insert({job->part, job->resolution}).second))
        job->lead->clear();
    CommandResult r{true, *job->lead +
                              std::string(job->trigger == RemeshTrigger::Quick         ? "Quick Remesh: remeshed"
                                          : job->trigger == RemeshTrigger::AfterStroke ? "Remeshed after the stroke"
                                                                                       : "Remeshed") +
                              " to " + std::to_string(doc_.mesh.triangleCount()) + " triangles" + *job->note};
    if (job->trigger != RemeshTrigger::Button) r.message += " (resolution " + std::to_string(job->resolution) + "; " +
                                                          actions_.shortcutText("edit.undo") + " undoes it)";
    if (const std::string notice = doc_.takeNotice(); !notice.empty()) r.message += ". " + notice; // levels dropped
    status_ = r.message;
    lastCommandOk_ = true;
    clearLods();
    playingLayer_ = -1;
    uvLinesKey_ = 0;
    updateTitle();
    Args echo{{"resolution", double(job->resolution)}};
    if (job->keepMasked) echo["keep_masked"] = true;
    if (job->keepGroups) echo["keep_groups"] = true;
    if (!job->keepTexture && job->note->find("texture") != std::string::npos) echo["keep_texture"] = false;
    consoleEcho("remesh", echo, r);
}

// ---------------------------------------------------------------------------
// Quick Remesh and Remesh after each stroke (#121)
// ---------------------------------------------------------------------------

void App::quickRemesh(RemeshTrigger trigger) {
    const char* name = trigger == RemeshTrigger::AfterStroke ? "Remesh after stroke: " : "Quick Remesh: ";
    if (voxelRemesh_) {
        if (trigger == RemeshTrigger::Quick) status_ = std::string(name) + "already remeshing (Tool > Remesh > Cancel stops it)";
        return; // (a stroke made meanwhile: the running quick remesh starts again when it finishes)
    }
    if (doc_.mesh.triangleCount() == 0) {
        status_ = std::string(name) + "the active Part has no surface to remesh";
        return;
    }
    if (!doc_.activePartInfo().visible) {
        status_ = std::string(name) + "the active Part is hidden";
        return;
    }
    startVoxelRemesh(trigger);
}

void App::strokeEndedForRemesh(const UndoRecord& stroke) {
    lastStrokeStretched_ = 0;
    if (!uiPrefs_.remeshAfterStroke || stroke.positions.empty() || stroke.layer >= 0 || stroke.topology || stroke.mesh ||
        stroke.micro || stroke.subdiv)
        return;
    // Subdivision levels: the remesh asks first (the levels confirm), and a Cancel is remembered for the Part. A painted
    // texture is carried over (Keep Texture) in the background. Sculpt layers would be baked into the shape with no way to
    // keep them, so a stroke that would have remeshed such a Part says so once, or the checkbox looks broken.
    const uint32_t part = doc_.activePartInfo().id;
    const int reason = !doc_.mesh.layers.empty() ? 1 : doc_.mesh.multires && remeshSkipNoted_.count({part, 0}) ? 0 : -1;
    const StrokeStretch s = strokeStretch(doc_.mesh, stroke.positions.indices, stroke.positions.values);
    if (reason >= 0) {
        if (stretchWantsRemesh(s) && remeshSkipNoted_.insert({part, reason}).second)
            toastInViewport(remeshSkippedNote(reason)); // (also the status line, which elides a note this long)
        return;
    }
    lastStrokeStretched_ = s.stretched;
    if (stretchWantsRemesh(s)) { // pollVoxelRemesh starts it once nothing is in the way
        autoRemeshDue_ = true;
        autoRemeshPart_ = part;
    }
}

// "Remesh after each stroke" passed over this Part: why, and the way out (Quick Remesh's key, else the Remesh button).
std::string App::remeshSkippedNote(int reason) {
    const char* const why[] = {
        tr("Remesh after each stroke: skipped, this Part has subdivision levels (a remesh would remove them). %s"),
        tr("Remesh after each stroke: skipped, this Part has sculpt layers (a remesh would remove them). %s")};
    const std::string key = quickRemeshOn() ? actions_.shortcutText("geometry.quick_remesh") : std::string();
    char way[160], line[512];
    if (key.empty()) std::snprintf(way, sizeof way, "%s", tr("Tool > Remesh > Remesh remeshes it anyway."));
    else std::snprintf(way, sizeof way, tr("%s remeshes it anyway."), key.c_str());
    std::snprintf(line, sizeof line, why[reason], way);
    return line;
}

void App::quickRemeshKey(SDL_Keycode key, SDL_Keymod mods, bool down) {
    if (!down) {
        if (key == quickRemeshDragKey_) quickRemeshDragKey_ = SDLK_UNKNOWN;
        return;
    }
    const Action* a = actions_.actionForChord(chordFromEvent(key, mods));
    if (a && a->id == "geometry.quick_remesh_drag" && quickRemeshOn()) quickRemeshDragKey_ = key;
}

// With the drag key held (N by default, Preferences > Hotkeys), a press on the background (no surface under it)
// remeshes the whole Part when it's let go; a press on the model refreshes the stretched topology under the brush
// as you drag (refreshTopologyDown). The key is unbound in every input style, so no empty-canvas drag of any style
// (turn, pan, zoom, mask and hide shapes) changes.
bool App::quickRemeshDragDown(float x, float y) {
    if (quickRemeshDragKey_ == SDLK_UNKNOWN || !quickRemeshOn()) return false;
    RayHit hit;
    if (previewLod_ < 0 && pick(x, y, hit)) {
        refreshTopologyDown(x, y, hit);
        return true;
    }
    drag_ = Drag::QuickRemesh;
    status_ = "Quick Remesh: let go to remesh the active Part";
    return true;
}

// ---------------------------------------------------------------------------
// Topology refresh: the drag key held and a drag on the model (Fenix + Rand_gogh: one gesture to even out stretched
// triangles, no dialog). Dynamic topology's remesher in its refine-only mode, under the brush, towards the Part's
// current detail (dynamic topology's edge length when it is on, else the Part's own typical edge): stretched edges
// are split and the new vertices relaxed along the surface, nothing is moved or coarsened, one undo step per drag.
// ---------------------------------------------------------------------------

void App::refreshTopologyDown(float x, float y, const RayHit& hit) {
    const std::string why = dyntopoBlocker(doc_.mesh); // (a painted texture and sculpt layers are kept: dynamic topology's transfer)
    if (!why.empty()) {
        status_ = "Refresh topology: " + why + ". " + actions_.shortcutText("geometry.quick_remesh_drag") +
                  " on the background remeshes the whole Part";
        lastCommandOk_ = false;
        drag_ = Drag::None;
        return;
    }
    if (doc_.sculptor.strokeActive()) endStroke();
    refreshSymmetryPivot();
    doc_.syncBvh();
    if (!doc_.sculptor.beginStroke(doc_.mesh, "Refresh Topology", -1)) {
        drag_ = Drag::None;
        return;
    }
    const Camera cam = partCamera();
    const float radius = worldSize_ && worldRadius_ > 0.0f ? worldRadius_ : radiusPx_ * cam.worldPerPixel(hit.position, canvasRect().h);
    refreshEdge_ = doc_.sculptor.refreshEdgeLength(doc_.mesh, doc_.bvh, hit.position, radius);
    refreshHaveLast_ = false;
    refreshChanged_ = false;
    refreshDabs_ = 0;
    refreshTrianglesBefore_ = doc_.mesh.triangleCount();
    refreshPart_ = doc_.activePartInfo().id;
    drag_ = Drag::RefreshTopology;
    status_ = "Refresh topology: drag over stretched triangles to even them out at the Part's detail; let go to finish";
    refreshTopologyTo(x, y);
}

void App::refreshTopologyTo(float x, float y) {
    if (drag_ != Drag::RefreshTopology || !doc_.sculptor.strokeActive()) return;
    if (doc_.activePartInfo().id != refreshPart_) return; // (another Part picked mid-drag: the release ends the gesture)
    RayHit hit;
    if (!pick(x, y, hit)) return;
    const Camera cam = partCamera();
    const float radius = worldSize_ && worldRadius_ > 0.0f ? worldRadius_ : radiusPx_ * cam.worldPerPixel(hit.position, canvasRect().h);
    if (!(radius > 0.0f) || !(refreshEdge_ > 0.0f)) return;
    // Dabs a quarter radius apart along the surface: a drag refreshes its whole path, a held pointer does it once.
    if (refreshHaveLast_ && glm::distance(hit.position, refreshLast_) < 0.25f * radius) return;
    refreshLast_ = hit.position;
    refreshHaveLast_ = true;
    ++refreshDabs_;
    if (doc_.sculptor.refreshTopologyDab(doc_.mesh, doc_.bvh, hit.position, radius, refreshEdge_, symmetry_)) refreshChanged_ = true;
}

void App::refreshTopologyRelease() {
    if (!doc_.sculptor.strokeActive()) return;
    if (doc_.activePartInfo().id != refreshPart_) { // (the Part changed under the gesture: nothing lands; the stroke's mesh is gone)
        endStroke();
        status_ = "Refresh topology: the Part changed during the drag; nothing changed";
        return;
    }
    UndoRecord r = doc_.sculptor.endStroke();
    lastRefreshDabs_ = refreshDabs_;
    const size_t before = refreshTrianglesBefore_, after = doc_.mesh.triangleCount();
    if (r.empty() || !refreshChanged_) {
        status_ = "Refresh topology: nothing under the brush was stretched (edges are near the Part's detail already)";
        lastCommandOk_ = true;
        return;
    }
    status_.clear(); // (Dynamic keeps a painted Part's UVs now: nothing to say about them)
    doc_.undo.push(std::move(r));
    doc_.modified = true;
    updateTitle();
    clearLods();
    status_ += "Refreshed the topology under the brush: " + std::to_string(before) + " to " + std::to_string(after) + " triangles (" +
               actions_.shortcutText("edit.undo") + " undoes it)";
    lastCommandOk_ = true;
}

void App::drawQuickRemeshContents() {
    tray::GroupLabel(*this, "Quick Remesh");
    bool quick = quickRemeshOn();
    if (ImGui::Checkbox(tr("Quick Remesh##remesh.quick"), &quick)) uiPrefs_.quickRemesh = quick ? 1 : 0;
    const std::string key = actions_.shortcutText("geometry.quick_remesh");
    const std::string drag = actions_.shortcutText("geometry.quick_remesh_drag");
    const std::string help =
        "When on, " + (key.empty() ? std::string("the Quick Remesh key (Preferences > Hotkeys)") : key) +
        " remeshes the active Part at the Resolution above, in the background (progress and Cancel here)" +
        (drag.empty() ? std::string(".") : "; so does holding " + drag + " and clicking or dragging on the background.") +
        " Keep Masked, Keep Face Groups and Keep Texture apply." +
        (drag.empty() ? std::string() : " Holding " + drag + " and dragging on the model instead refreshes only the stretched triangles under the brush, at the Part's detail (dynamic topology's when it is on), without a remesh of the whole Part.") +
        " Both keys change in Preferences > Hotkeys.";
    ui::HelpText("Quick Remesh", nullptr, help.c_str(), "Tool > Remesh");
    bool after = uiPrefs_.remeshAfterStroke;
    if (ImGui::Checkbox(tr("Remesh after each stroke##remesh.after_stroke"), &after)) uiPrefs_.remeshAfterStroke = after;
    ui::HelpText("Remesh after each stroke", nullptr,
                 "After a stroke that stretched the surface (edges pulled to more than 1.6 times their length), the "
                 "active Part is remeshed at the Resolution above in the background. Sculpting never waits: a stroke "
                 "made meanwhile remeshes again. Each remesh is one undo step. A Part with subdivision levels asks "
                 "first (Freeze Levels and Proceed); a painted texture is carried over (Keep Texture); not on a Part "
                 "with sculpt layers.",
                 "Tool > Remesh");
}

void App::cancelQRemesh() {
    if (!qremesh_) return;
    qremesh_->cancel->store(true);
    const bool command = qremesh_->command;
    qremesh_.reset();
    status_ = "Quad Remesh cancelled";
    if (command) { // whoever waits on the command (console, AI link, UI test) gets the answer now
        commandResult_ = CommandResult{false, status_};
        console_.print(Console::Kind::Error, status_);
        console_.seenStatus(status_);
    }
}

CommandResult App::startQRemeshCommand(const Args& args) {
    if (qremesh_) return {false, "Quad Remesh is already running"};
    auto plan = std::make_shared<QRemeshCommandPlan>();
    std::string error;
    if (!planQRemeshCommand(doc_, args, *plan, error)) return {false, error};
    commandResult_.reset();
    auto job = std::make_unique<QRemeshJob>();
    job->progress = std::make_shared<std::atomic<float>>(0.0f);
    job->cancel = std::make_shared<std::atomic<bool>>(false);
    job->result = std::make_shared<Mesh>();
    job->stats = std::make_shared<QRemeshStats>();
    job->error = std::make_shared<std::string>();
    job->part = doc_.activePartInfo().id;
    job->triangles = doc_.mesh.triangleCount();
    job->keepOriginal = plan->keepOriginal;
    job->args = args;
    job->command = true;
    job->revision = doc_.undo.revision();
    job->plan = plan;
    job->commandOut = std::make_shared<QRemeshCommandResult>();
    plan->options.passes = job->passes;
    std::promise<bool> promise;
    job->done = promise.get_future();
    const size_t triangles = job->triangles;
    std::thread([promise = std::move(promise), plan, out = job->commandOut, progress = job->progress, cancel = job->cancel,
                 error = job->error]() mutable {
        bool ok = false;
        try {
            ok = runQRemeshCommand(*plan, *out, *error, [&](float f) {
                progress->store(f);
                return !cancel->load();
            });
        } catch (...) { // (runQRemeshCommand answers its own failures; this is the thread's last line of defence)
            *error = "Quad Remesh failed (the Part is unchanged)";
        }
        promise.set_value(ok);
        wakeMainLoop();
    }).detach();
    qremesh_ = std::move(job);
    qremeshNote_.clear();
    status_ = "Quad Remesh: " + std::to_string(triangles) + " triangles in the background (Cancel stops it)...";
    return {true, status_};
}

void App::pollQRemesh() {
    pollVoxelRemesh(); // polled with QRemesh, its sibling rebuild job
    if (!qremesh_) return;
    if (qremesh_->done.wait_for(std::chrono::seconds(0)) != std::future_status::ready) {
        // (a retry of a piece that didn't come out clean says so: the bar then moves on slower, not back)
        const int retry = qremesh_->passes->load();
        status_ = "Quad Remesh: " + std::to_string(int(qremesh_->progress->load() * 100.0f)) + "%" +
                  (retry > 0 ? " (retry " + std::to_string(retry) + ")" : "");
        return;
    }
    if (jobWaitsForStroke()) return; // (the result lands when the stroke ends)
    const std::unique_ptr<QRemeshJob> job = std::move(qremesh_);
    // A command's answer, for whoever waits on it (console, AI link, UI test) and the console's log.
    auto finishCommand = [&](bool ok, const std::string& message) {
        status_ = message;
        lastCommandOk_ = ok;
        commandResult_ = CommandResult{ok, message};
        console_.print(ok ? Console::Kind::Result : Console::Kind::Error, message);
        console_.seenStatus(status_);
        if (!ok) SDL_Log("qremesh failed: %s", message.c_str());
    };
    bool workerOk = false;
    try {
        workerOk = job->done.get();
    } catch (const std::exception& e) { // (a worker that died with an exception: the Part stays as it is)
        *job->error = std::string("Quad Remesh failed: ") + e.what() + " (the Part is unchanged)";
    } catch (...) {
        *job->error = "Quad Remesh failed (the Part is unchanged)";
    }
    if (!workerOk) {
        const std::string why = job->error->empty() ? "Quad Remesh failed" : *job->error;
        if (job->command) finishCommand(false, why);
        else status_ = why;
        lastCommandOk_ = false; // (the bar shows it in the error colour, from the panel's button too)
        qremeshNote_ = why;     // (and the panel keeps the whole text: the bar cuts it short)
        qremeshNoteBad_ = true;
        qremeshNoteTriangles_ = 0;
        qremeshNotePart_ = job->part;
        return;
    }
    // The Part may be inactive now, or changed topology meanwhile.
    int index = -1;
    for (int i = 0; i < doc_.partCount(); ++i)
        if (doc_.parts[size_t(i)].id == job->part) index = i;
    if (index < 0 || doc_.partMesh(index).triangleCount() != job->triangles ||
        (job->command && doc_.partUndo(index).revision() != job->revision)) {
        const std::string skipped = "Quad Remesh skipped: the Part changed while it was being remeshed";
        if (job->command) finishCommand(false, skipped);
        else status_ = skipped;
        return;
    }
    const JobPart part(*this, index);
    if (job->command) {
        lastQRemeshStats_ = job->commandOut->stats;
        haveQRemeshStats_ = true;
        CommandResult r = finishQRemeshCommand(doc_, *job->plan, std::move(*job->commandOut));
        lastQRemeshPart_ = doc_.activePartInfo().id;
        if (const std::string notice = doc_.takeNotice(); !notice.empty()) r.message += ". " + notice;
        finishCommand(r.ok, r.message);
        if (r.ok) noteQRemeshResult(lastQRemeshStats_);
        clearLods();
        playingLayer_ = -1;
        updateTitle();
        return;
    }
    lastQRemeshStats_ = *job->stats;
    haveQRemeshStats_ = true;
    CommandResult r{true, applyQRemesh(doc_, std::move(*job->result), job->keepOriginal, *job->stats) + *job->textureNote};
    lastQRemeshPart_ = doc_.activePartInfo().id;
    if (const std::string notice = doc_.takeNotice(); !notice.empty()) r.message += ". " + notice; // levels dropped
    status_ = r.message;
    lastCommandOk_ = true;
    noteQRemeshResult(lastQRemeshStats_);
    clearLods();
    playingLayer_ = -1;
    updateTitle();
    consoleEcho("qremesh", job->args, r);
}

// A result that was handed over with something the artist should know: said under the Quad Remesh button, whole, where
// the refusal is said too (the status line is cut short and gone with the next action).
void App::noteQRemeshResult(const QRemeshStats& stats) {
    const bool tip = stats.keptFar || std::getenv("SF_QR_SHOW_LOST_TIP_NOTE"); // (the switch: the note's place in a picture)
    if (!tip && !stats.keptNick) return;
    qremeshNote_.clear(); // (kept in the language of the moment: two remarks are two lines)
    if (stats.keptNick) qremeshNote_ = tr("The open edge of the result has a small nick: look along the rim. Undo to compare.");
    if (tip)
        qremeshNote_ += std::string(qremeshNote_.empty() ? "" : "\n") +
                        tr("A thin part of the sculpt (a tip or a strand) may be missing from the result. Undo to compare.");
    qremeshNoteBad_ = false;
    qremeshNotePart_ = doc_.activePartInfo().id;
    qremeshNoteTriangles_ = doc_.mesh.triangleCount();
}

// The Part's polygons for the panel's line and the Target buttons: counted once per mesh revision (a pass over the Part's
// triangles, twice a frame, while Tool > Geometry was open).
size_t App::polygonCount() {
    const uint64_t key = meshCheckKey();
    if (key != polygonKey_) {
        polygons_ = faceCount(doc_.mesh);
        polygonKey_ = key;
    }
    return polygons_;
}

// Tool > Geometry: where people look for it. One labelled row, no second copy of the controls.
void App::drawQRemeshLink() {
    tray::GroupLabel(*this, "Quad Remesh");
    const float full = ImGui::GetContentRegionAvail().x;
    ImGui::AlignTextToFramePadding();
    ImGui::TextDisabled("%s", tr("Quad Remesh is in Remesh"));
    ImGui::SameLine();
    const float w = ImGui::CalcTextSize(tr("Open Remesh")).x + 2.0f * ImGui::GetStyle().FramePadding.x;
    if (ImGui::GetCursorPosX() + w > full + ImGui::GetCursorStartPos().x) ImGui::NewLine();
    if (ImGui::SmallButton((std::string(tr("Open Remesh")) + "##qremesh_link").c_str())) showToolSection("tool.remesh");
    ui::HelpText("Open Remesh", nullptr,
                 "Quad Remesh, its Target Quads and options and the Quad Remesh Guides brush are in Tool > Remesh, "
                 "next to Voxel Remesh. This opens it.",
                 "Tool > Geometry");
}

void App::drawQRemeshContents() {
    const ImGuiStyle& style = ImGui::GetStyle();
    const float x0 = ImGui::GetCursorPosX(); // line start, inside the section indent
    tray::GroupLabel(*this, "Quad Remesh");
    const float full = ImGui::GetContentRegionAvail().x;
    const float half = (full - style.ItemSpacing.x) * 0.5f;
    const float third = (full - 2.0f * style.ItemSpacing.x) / 3.0f;

    if (qremesh_) {
        ImGui::ProgressBar(qremesh_->progress->load(), ImVec2(half, 0), tr("Remeshing..."));
        ui::HelpText("Quad Remesh", nullptr, "Remeshing in the background. The result replaces the Part when it's done.",
                     kQRemeshPath);
        ImGui::SameLine();
        if (ImGui::Button(tr("Cancel"), ImVec2(-1, 0))) {
            // At once on any machine (gh#226): the job is let go here; its thread stops at its next Cancel check (a
            // second or two on a slow one, in the longest steps) and its result, which nothing holds now, is dropped.
            cancelQRemesh();
        }
        ui::HelpText("Cancel", nullptr, "Stop Quad Remesh; the Part stays as it is.", kQRemeshPath);
    } else {
        ui::ActionButton(*this, "geometry.qremesh", ImVec2(half, 0));
        ImGui::SameLine();
        ImGui::AlignTextToFramePadding();
        ImGui::TextDisabled(tr("%zu polygons"), polygonCount());
    }
    if (!qremeshNote_.empty() && qremeshNotePart_ != doc_.activePartInfo().id) qremeshNote_.clear(); // (another Part: not its note)
    if (!qremeshNote_.empty() && qremeshNoteTriangles_ && qremeshNoteTriangles_ != doc_.mesh.triangleCount()) qremeshNote_.clear(); // (not that result)
    if (!qremeshNote_.empty() && !qremesh_) {
        if (qremeshNoteBad_) ImGui::PushStyleColor(ImGuiCol_Text, theme::danger);
        ImGui::TextWrapped("%s", tr(qremeshNote_.c_str())); // (wrapped: the advice is the point, it is never cut)
        if (qremeshNoteBad_) ImGui::PopStyleColor();
    }

    {
        const char* methods[] = {tr("Quad Remesh 2"), tr("Legacy")};
        ImGui::SetNextItemWidth(-1);
        ImGui::Combo("##qmethod", &retopo_.method, methods, 2);
        ui::HelpText("Method", nullptr,
                     "Quad Remesh 2 (default): a curvature-aligned layout solved as one integer grid over the whole model, "
                     "so poles appear only where the form needs them and edge loops run unbroken; open guide curves "
                     "become exact edge loops. Legacy: the method of SculptForge 0.9 (more poles, a split look).",
                     kQRemeshPath);
    }
    drawTargetQuads();
    ui::HelpText("Target Quads", nullptr,
                 "About how many quads Quad Remesh makes (Ctrl+click to type a number). 100% sets it to the Part's "
                 "current polygon count; 50% and 200% halve and double the Target, click after click.",
                 kQRemeshPath);
    const size_t faces = polygonCount();
    // 50% / 200% act on the Target itself, so clicks add up (50k, 25k, 12.5k); until the Target has been set they start
    // from the Part's polygon count, which is also what 100% sets. Clamped to 16..2M with a note at the limit.
    auto setTarget = [&](double k, bool fromTarget) {
        constexpr double lo = double(kQRemeshMinTarget), hi = 2'000'000.0;
        const double from = fromTarget && retopo_.targetSet ? double(retopo_.target) : double(faces);
        const double want = from * k;
        retopo_.target = int(std::clamp(want, lo, hi));
        retopo_.targetSet = true;
        if (want < lo) status_ = "Target Quads is at its lowest, " + std::to_string(retopo_.target);
        else if (want > hi) status_ = "Target Quads is at its highest, " + std::to_string(retopo_.target);
    };
    if (ImGui::Button(tr("50%"), ImVec2(third, 0))) setTarget(0.5, true);
    ui::HelpText("50%", nullptr,
                 "Halve the target: each click halves Target Quads (the first click starts from the Part's current polygon count).",
                 kQRemeshPath);
    ImGui::SameLine();
    if (ImGui::Button(tr("100%"), ImVec2(third, 0))) setTarget(1.0, false);
    ui::HelpText("100%", nullptr, "Target the Part's current polygon count (to clean up topology without changing its density).",
                 kQRemeshPath);
    ImGui::SameLine();
    if (ImGui::Button(tr("200%"), ImVec2(-1, 0))) setTarget(2.0, true);
    ui::HelpText("200%", nullptr,
                 "Double the target: each click doubles Target Quads (the first click starts from the Part's current polygon count).",
                 kQRemeshPath);

    ImGui::SetNextItemWidth(-1);
    ui::SliderInside("##qadaptive", &retopo_.adaptive, 0.0f, 1.0f, "Size Variation %.2f");
    ui::HelpText("Size Variation", nullptr,
                 "0: quads all about the same size. Higher: smaller quads where the surface curves, bigger ones on "
                 "flat areas (the count stays near the target).",
                 kQRemeshPath);

    ImGui::Checkbox(tr("Follow Face Groups"), &retopo_.keepGroups);
    ui::HelpText("Follow Face Groups", nullptr,
                 "Edge loops follow the face group borders exactly and the result keeps the face groups. Paint groups "
                 "where you want loops (around the eyes, the mouth) to guide the flow.",
                 kQRemeshPath);
    // The right column, inside the section indent, when the left label leaves room (else its own row).
    if (ImGui::GetItemRectMax().x + style.ItemSpacing.x <= ImGui::GetWindowPos().x + x0 + half + style.ItemSpacing.x) {
        ImGui::SameLine();
        ImGui::SetCursorPosX(x0 + half + style.ItemSpacing.x);
    }
    ImGui::Checkbox(tr("Keep Hard Edges"), &retopo_.detectEdges);
    ui::HelpText("Keep Hard Edges", nullptr, "Hard edges get an edge loop, so they stay sharp (Quad Remesh 2: faces meeting at more than about 60 degrees along a line at least a few quads long; legacy: more than 50 degrees).",
                 kQRemeshPath);
    ImGui::Checkbox(tr("Use Vertex Paint"), &retopo_.useVertexPaint);
    ui::HelpText("Use Vertex Paint", nullptr,
                 "Paint where you want density: red areas get up to 4 times the quads, blue areas down to a quarter, "
                 "white is unchanged.",
                 kQRemeshPath);
    ImGui::SameLine();
    ImGui::SetCursorPosX(x0 + half + style.ItemSpacing.x); // the right column, inside the section indent
    ImGui::Checkbox(tr("Symmetry"), &retopo_.symmetry);
    const char axis = char('X' + symmetryAxis(symmetry_));
    const std::string symHelp = std::string("Mirror the topology across ") + axis +
                                " (the Transform palette's symmetry axis), welded on the seam. The mirror plane is the "
                                "model's own, so a model away from the world centre works too; a model that isn't "
                                "mirror-symmetric is remeshed without symmetry (the status line says so).";
    ui::HelpText("Symmetry", nullptr, symHelp.c_str(), kQRemeshPath);
    ImGui::Checkbox(tr("Keep Original"), &retopo_.keepOriginal);
    ui::HelpText("Keep Original", nullptr,
                 "Keep the Part as it was, hidden, right below the new one (\"<name> Original\"), ready to "
                 "Project Detail its detail back. Off: replace it (undo brings it back).",
                 kQRemeshPath);
    ImGui::SameLine();
    ImGui::SetCursorPosX(x0 + half + style.ItemSpacing.x); // the right column, inside the section indent
    ImGui::Checkbox(tr("Keep Masked##qremesh"), &retopo_.keepMasked);
    ui::HelpText("Keep Masked", nullptr, kKeepMaskedHelp, kQRemeshPath);
    ImGui::Checkbox(tr("Fill Holes First"), &retopo_.closeHoles);
    ui::HelpText("Fill Holes First", nullptr,
                 "Fills the Part's open holes before remeshing, so the quads come out clean and watertight. Cracks are sewn, doubled points merged and loose triangles removed; the status line says what stayed open. Ignored with Keep Masked.",
                 kQRemeshPath);
    ImGui::Checkbox(tr("Fuse Overlapping Pieces"), &retopo_.fuseOverlapping);
    ui::HelpText("Fuse Overlapping Pieces", nullptr,
                 "Pieces that cross or sit inside one another (a kitbash of overlapping shapes) first become one closed "
                 "surface, so one click gives clean quads with no faces left inside. Pieces that touch nothing stay "
                 "separate. Off: each piece is remeshed on its own.",
                 kQRemeshPath);
    if (hasTexture(doc_.mesh)) // only matters for a painted Part
        drawKeepTextureCheckbox("Keep Texture##qremesh", kQRemeshPath);
    drawQRemeshGuideControls();
    drawQRemeshReport();
}

void App::drawQRemeshReport() {
    if (!haveQRemeshStats_ || lastQRemeshPart_ != doc_.activePartInfo().id) return;
    const QRemeshStats& st = lastQRemeshStats_;
    const QuadQuality& q = st.quality;
    if (q.quads == 0) return;
    tray::GroupLabel(*this, "Quality Report");
    ImGui::TextDisabled(tr("%s: %zu quads in %.1f s"), st.method == QRemeshMethod::Legacy ? "Legacy" : "Quad Remesh 2", q.quads,
                        st.seconds);
    ImGui::TextDisabled(tr("Poles: %zu  (3 edges %zu, 5 edges %zu, other %zu)"), q.poles, q.valence[3], q.valence[5],
                        q.poles - q.valence[3] - q.valence[5]);
    ImGui::TextDisabled(tr("Corners off square: %.1f deg mean, %.0f deg worst 1%%"), double(q.angleDeviation),
                        double(q.angleDeviationMax));
    if (q.measured)
        ImGui::TextDisabled(tr("Distance to the sculpt: %.3f%% mean, %.2f%% max"), double(q.meanDistance), double(q.hausdorff));
    if (st.fallbackPieces) ImGui::TextDisabled(tr("%zu piece(s) used the legacy method"), st.fallbackPieces);
    if (st.fusedPieces) ImGui::TextDisabled(tr("%zu overlapping pieces fused into one surface"), st.fusedPieces);
    ui::HelpText("Quality Report", nullptr,
                 "How clean the new topology is: poles are vertices with other than four edges (fewer is cleaner), "
                 "corners off square measure how far quad corners are from 90 degrees, and the distance is how far the "
                 "new surface strays from the sculpt (as a percentage of its size; Project Detail brings fine detail back).",
                 kQRemeshPath);
}

// ---------------------------------------------------------------------------
// QRemesh Guides
// ---------------------------------------------------------------------------

void App::drawQRemeshGuideControls() {
    const ImGuiStyle& style = ImGui::GetStyle();
    const float x0 = ImGui::GetCursorPosX(); // line start, inside the section indent
    const float full = ImGui::GetContentRegionAvail().x;
    const float half = (full - style.ItemSpacing.x) * 0.5f;
    tray::GroupLabel(*this, "Guides");
    ui::ActionButton(*this, "brush.qremesh_guides", ImVec2(half, 0));
    ImGui::SameLine();
    ImGui::AlignTextToFramePadding();
    size_t loops = 0;
    for (const QRemeshGuide& g : doc_.qremeshGuides) loops += !g.fold && g.closed;
    const size_t curves = doc_.qremeshGuides.size() - foldGuideCount(doc_.qremeshGuides);
    if (curves == 0) ImGui::TextDisabled("%s", tr("no curves"));
    else ImGui::TextDisabled(tr("%zu curves (%zu loops)"), curves, loops);
    if (ui::Checkbox("Wrap Rings##qrings", &retopo_.wrapRings) && retopo_.wrapRings && (!guidesMode_ || guidesFold_)) setGuidesMode(true);
    ui::HelpText("Wrap Rings", nullptr,
                 "The Quad Remesh Guides brush wraps rings all the way round an arm, a leg or a finger. Click: one ring square to "
                 "the limb. Drag across the limb: the ring tilts along your stroke. Drag up or down the limb: it tips towards you or "
                 "away. Shift+drag along the limb: a row of evenly spaced rings.",
                 kQRemeshPath);
    ImGui::SameLine(0.0f, 0.0f);
    ImGui::SetCursorPosX(x0 + half + style.ItemSpacing.x);
    ImGui::SetNextItemWidth(-1);
    ImGui::BeginDisabled(!retopo_.wrapRings);
    tray::SliderInt("##qringcount", &retopo_.rings, 1, 24, "Rings %d");
    ImGui::EndDisabled();
    ui::HelpText("Rings", nullptr, "How many rings a Shift+drag along a limb makes, from where it starts to where it ends.", kQRemeshPath);
    ui::Checkbox("Snap to Edges##qsnap", &retopo_.snapEdges);
    ui::HelpText("Snap to Edges", nullptr,
                 "Guides you draw or drag settle exactly on a hard edge or crease that runs beside them.", kQRemeshPath);
    ImGui::SameLine(0.0f, 0.0f);
    ImGui::SetCursorPosX(x0 + half + style.ItemSpacing.x);
    ImGui::SetNextItemWidth(-1);
    tray::SliderInt("##qedgereach", &retopo_.edgeReach, 1, 50, "Reach %d");
    ui::HelpText("Reach", nullptr, "How far from a guide Snap to Edges and Push to Edges look for a hard edge: 10 is a hundredth of the Part's size.",
                 kQRemeshPath);
    ui::ActionButton(*this, "geometry.qremesh_guides_to_edges", ImVec2(half, 0));
    ImGui::SameLine();
    ImGui::SetNextItemWidth(-1);
    tray::SliderInt("##qedgeangle", &retopo_.edgeAngle, 5, 85, "Angle %d");
    ui::HelpText("Angle", nullptr,
                 "How sharply the surface must turn to count as a hard edge for Snap to Edges and Push to Edges, in degrees. Low "
                 "also finds soft creases, high only crisp edges, as on armor (a box has 90).",
                 kQRemeshPath);
    ImGui::SetNextItemWidth(-1);
    tray::SliderInt("##qfalloff", &retopo_.guideFalloff, 1, 100, "Falloff %d");
    ui::HelpText("Falloff", nullptr,
                 "Ctrl+drag a point of a guide to pull it over the model. Falloff is how much of the guide follows: low pulls out a "
                 "V, 100 moves the whole guide. The mouse wheel changes it while you hold Ctrl over a guide. "
                 "Shift+drag along a guide relaxes it, just as far.",
                 kQRemeshPath);
    ui::ActionButton(*this, "geometry.qremesh_guides_delete_last", ImVec2(half, 0));
    ImGui::SameLine();
    ui::ActionButton(*this, "geometry.qremesh_guides_clear", ImVec2(-1, 0));
    ImGui::SetNextItemWidth(-1);
    drawGuideStrength();
    ui::HelpText("Guide Strength", nullptr,
                 "How far around each guide curve the edge flow follows it: 0 = only the edge loop on the curve, 100 = "
                 "about six quads to each side. The loop on the curve is always made.",
                 kQRemeshPath);
}

// Esc, Draw / Move / Scale / Rotate and any other brush leave the QRemesh Guides brush, with the status saying so (mode matrix).
std::string App::leaveGuides() {
    if (!guidesMode_) return "";
    guidesMode_ = false;
    guidePath_.clear();
    ringPreview_.clear();
    guideHot_ = false;
    return guidesFold_ ? "Fold Guides" : "Quad Remesh Guides";
}

void App::setGuidesMode(bool on, bool fold) {
    if (drag_ == Drag::Guide) return;
    guidesMode_ = on;
    guidesFold_ = on && fold;
    guidePath_.clear();
    ringPreview_.clear();
    if (on) {
        guidesFrom_ = {brush_, doc_.activeBrush, paintMode_};
        if (gizmoActive()) setGizmoMode(GizmoMode::Off);
        status_ = fold ? "Fold Guides: drag on the cloth to draw a curve the Cloth brush and Drape fold along (end where you "
                         "started for a loop); Alt+click a curve deletes it"
                       : "Quad Remesh Guides: drag on the model to draw a curve for Quad Remesh to follow (end where you started "
                         "for a loop); Ctrl+drag a curve pulls it, Shift+drag relaxes it, Alt+drag erases, Alt+click deletes it";
    } else {
        status_ = "Draw";
    }
}

void App::syncGuidesMode() {
    // Picking a brush (picker, shelf, keys, Library), Paint or the Gizmo leaves the guides brush.
    if (guidesMode_ && drag_ != Drag::Guide &&
        (brush_ != guidesFrom_.brush || doc_.activeBrush != guidesFrom_.recipe || paintMode_ != guidesFrom_.paint ||
         gizmoActive()))
        setGuidesMode(false);
}

int App::guideAt(float x, float y, size_t* point, bool front) const {
    int best = -1;
    float bestD = 10.0f * uiScale_;
    for (size_t g = 0; g < doc_.qremeshGuides.size(); ++g) {
        const QRemeshGuide& guide = doc_.qremeshGuides[g];
        if (guide.fold != guidesFold_) continue; // (the brush picks its own kind)
        const size_t n = guide.points.size();
        const std::vector<uint8_t>* seen =
            front && g < guideVisible_.size() && guideVisible_[g].size() == n ? &guideVisible_[g] : nullptr;
        ImVec2 prev;
        bool havePrev = false;
        for (size_t i = 0; i <= n; ++i) {
            if (i == n && !guide.closed) break;
            ImVec2 p;
            if (!partProject(guide.points[i % n], p) || (seen && !(*seen)[i % n])) {
                havePrev = false;
                continue;
            }
            if (havePrev) {
                const float d = segmentDistance(ImVec2(x, y), prev, p);
                if (d < bestD) {
                    bestD = d, best = int(g);
                    if (point) *point = std::hypot(x - p.x, y - p.y) < std::hypot(x - prev.x, y - prev.y) ? i % n : i - 1;
                }
            }
            prev = p;
            havePrev = true;
        }
    }
    return best;
}

bool App::guideMouseDown(float x, float y, SDL_Keymod mod) {
    // Shift on a guide relaxes it (beside them it has its usual job).
    if (guidesMode_ && (mod & SDL_KMOD_SHIFT) && !ctrlHeld(mod) && !(mod & SDL_KMOD_ALT) && previewLod_ < 0 && guideAt(x, y, nullptr, true) >= 0) {
        guidePath_.clear();
        guideRelax_ = {};
        guideRelax_.on = true;
        guideRelax_.due = 4.0f; // a click does this much; holding or dragging goes on
        guidePointer_[0] = x;
        guidePointer_[1] = y;
        drag_ = Drag::Guide;
        return true;
    }
    // Ctrl beside the guides masks and Shift smooths as usual; with Wrap Rings Shift+drag is a row of rings.
    if (!guidesMode_ || ctrlHeld(mod) || ((mod & SDL_KMOD_SHIFT) && (!ringsOn() || (mod & SDL_KMOD_ALT)))) return false;
    if (mod & SDL_KMOD_ALT) { // a click deletes the curve under the cursor, a drag rubs out what it goes over
        RayHit hit;
        const int g = guideAt(x, y);
        // (A near miss on the model must not carve it, as Alt does with a brush; the background navigates.)
        if (g < 0 && !pick(x, y, hit)) return false;
        guidePath_.clear();
        guideErase_ = {};
        guideErase_.on = true;
        guidePointer_[0] = ringFrom_[0] = x;
        guidePointer_[1] = ringFrom_[1] = y;
        drag_ = Drag::Guide;
        return true;
    }
    RayHit hit;
    if (previewLod_ >= 0 || !pick(x, y, hit)) return false; // the background navigates
    glm::vec3 mark;
    guideJoins_ = !ringsOn() && guideJoinAt(x, y, mark);
    guidePath_ = {guideJoins_ ? mark : hit.position};
    guidePathLast_[0] = x;
    guidePathLast_[1] = y;
    guidePointer_[0] = x;
    guidePointer_[1] = y;
    drag_ = Drag::Guide;
    ringRow_ = (mod & SDL_KMOD_SHIFT) != 0;
    if (ringsOn()) ringMouseDown(hit.position);
    return true;
}

void App::ringMouseDown(const glm::vec3& at) {
    ringFrom_[0] = guidePathLast_[0];
    ringFrom_[1] = guidePathLast_[1];
    doc_.syncBvh();
    if (!ringAround(doc_.mesh, doc_.bvh, at, ringStart_)) ringStart_ = {};
    ringAim_ = RingAim::Open;
    ringStale_ = true;
    updateRingPreview();
}

void App::updateRingPreview() {
    if (drag_ == Drag::Guide && !ringRow_ && (inputMods() & SDL_KMOD_SHIFT)) ringRow_ = ringStale_ = true; // pressed on the way
    if (drag_ != Drag::Guide || !ringStale_ || guidePath_.empty()) return;
    ringStale_ = false;
    ringPreview_.clear();
    doc_.syncBvh();
    const glm::vec3 start = guidePath_.front();
    const float x = guidePathLast_[0], y = guidePathLast_[1];
    if (std::hypot(x - ringFrom_[0], y - ringFrom_[1]) < 8.0f * uiScale_) { // a click
        ringAim_ = RingAim::Open;
        if (!ringStart_.points.empty()) ringPreview_.push_back(ringStart_);
        return;
    }
    glm::vec3 eye0, dir0, eye1, dir1;
    partRay(ringFrom_[0], ringFrom_[1], eye0, dir0);
    partRay(x, y, eye1, dir1);
    dir0 = glm::normalize(dir0);
    dir1 = glm::normalize(dir1);
    if (ringRow_) {
        ringPreview_ = ringsAlong(doc_.mesh, doc_.bvh, guidePath_, retopo_.rings);
        return;
    }
    // Which way the stroke goes, as seen on screen: across the limb or up and down it. Settled once the pointer is clear
    // of where it started, so a long drag never jumps from one tilt to the other; going back there chooses again.
    const glm::vec3 seen = eye1 - eye0 + (dir1 - dir0 * glm::dot(dir0, dir1)) * glm::length(start - eye0);
    const glm::vec3 limb = ringStart_.normal - dir0 * glm::dot(ringStart_.normal, dir0);
    const float shown = glm::length(limb); // how much of the limb's direction the view shows (0: looking down it)
    RingAim aim = ringAim_;
    if (aim == RingAim::Open) {
        const bool tip = !ringStart_.points.empty() && shown > 0.2f && glm::length(seen) > 0.0f &&
                         std::abs(glm::dot(limb / shown, glm::normalize(seen))) > 0.7f;
        aim = tip ? RingAim::Tip : RingAim::Across;
        if (std::hypot(x - ringFrom_[0], y - ringFrom_[1]) > 24.0f * uiScale_) ringAim_ = aim;
    }
    if (aim == RingAim::Tip) {
        SurfaceRing r;
        const float along = glm::dot(seen, limb / shown) / shown; // (so that the near edge stays under the pointer)
        if (ringTipped(doc_.mesh, doc_.bvh, ringStart_, dir0, along, r)) ringPreview_.push_back(std::move(r));
        return;
    }
    // The plane the stroke draws in space: through the eye's rays at its two ends (parallel ones in an orthographic view).
    SurfaceRing r;
    if (ringThrough(doc_.mesh, doc_.bvh, start, glm::cross(dir0, eye1 - eye0 + dir1), r)) ringPreview_.push_back(std::move(r));
}

void App::ringRelease() {
    updateRingPreview();
    const std::vector<SurfaceRing> rings = std::move(ringPreview_);
    ringPreview_.clear();
    guidePath_.clear();
    const size_t first = doc_.qremeshGuides.size();
    const int added = addRingGuides(doc_.qremeshGuides, doc_.mesh, doc_.bvh, rings, symmetry_);
    if (added > 0) finishNewGuides(first, 0); // (loops: only onto the edges)
    if (added == 0) {
        status_ = "Wrap Rings: no ring closes there (an open hole in the way?)";
        return;
    }
    doc_.modified = true;
    status_ = std::to_string(rings.size()) + (rings.size() == 1 ? " ring added" : " rings added") +
              (added > int(rings.size()) ? " (mirrored)" : "") + "; " +
              std::to_string(doc_.qremeshGuides.size() - foldGuideCount(doc_.qremeshGuides)) + " curves. Run Quad Remesh to use them";
}

bool App::guideGrabDown(float x, float y, SDL_Keymod mod) {
    if (!guidesMode_ || !ctrlHeld(mod) || (mod & (SDL_KMOD_SHIFT | SDL_KMOD_ALT))) return false;
    size_t at = 0;
    const int g = previewLod_ < 0 ? guideAt(x, y, &at, true) : -1;
    if (g < 0 || doc_.qremeshGuides[size_t(g)].points.size() < 3) return false;
    RayHit hit;
    guideGrab_ = {};
    guideGrab_.on = true;
    guideGrab_.which = size_t(g);
    guideGrab_.at = at;
    guideGrab_.from = guideGrab_.to = pick(x, y, hit) ? hit.position : doc_.qremeshGuides[size_t(g)].points[at];
    guideGrab_.before = doc_.qremeshGuides;
    guidePath_.clear();
    guidePathLast_[0] = ringFrom_[0] = x;
    guidePathLast_[1] = ringFrom_[1] = y;
    drag_ = Drag::Guide;
    return true;
}

void App::updateGuideGrab() {
    if (!guideGrab_.on || !guideGrab_.stale) return;
    guideGrab_.stale = false;
    RayHit hit;
    const float x = guidePathLast_[0], y = guidePathLast_[1];
    if (std::hypot(x - ringFrom_[0], y - ringFrom_[1]) < 3.0f * uiScale_) { // (a click moves nothing)
        doc_.qremeshGuides = guideGrab_.before;
        guideGrab_.changed.clear();
        guideGrab_.to = guideGrab_.from;
        return;
    }
    if (pick(x, y, hit)) guideGrab_.to = hit.position; // off the model it waits where it left
    doc_.syncBvh();
    doc_.qremeshGuides = dragGuide(guideGrab_.before, doc_.mesh, doc_.bvh, guideGrab_.which, guideGrab_.at, guideGrab_.to - guideGrab_.from,
                                   float(retopo_.guideFalloff) / 100.0f, symmetry_, &guideGrab_.changed);
    if (retopo_.snapEdges)
        for (size_t g : guideGrab_.changed) guideToHardEdges(doc_.qremeshGuides[g], doc_.mesh, doc_.bvh, edgeReachWorld(), float(retopo_.edgeAngle));
}

void App::guideGrabRelease() {
    const bool lit = guideLit_; // (what was on screen counts: a pen slips as it lifts)
    updateGuideGrab();
    glm::vec3 mark;
    const bool join = guideGrabJoin(mark) || lit;
    const std::vector<size_t> changed = std::move(guideGrab_.changed);
    const glm::vec3 to = guideGrab_.to;
    const int heldEnd = guideGrab_.at <= 1 ? kGuideStart : kGuideEnd;
    guideGrab_ = {};
    if (changed.empty()) return;
    doc_.modified = true;
    const int joins = join ? joinGuides(doc_.qremeshGuides, doc_.mesh, doc_.bvh, changed, guidePixels(to, 1.3f * kGuideJoinPx), heldEnd) : 0;
    status_ = std::string(guidesFold_ ? "Fold guide" : "Quad Remesh guide") + " moved" + (changed.size() > 1 ? " (mirrored)" : "") +
              (joins ? ", ends joined" : "") + "; " + actions_.shortcutText("edit.undo") + " puts it back";
}

bool App::guideWheel(float steps) {
    if (steps == 0.0f || !guidesMode_ || (!guideGrab_.on && !guideRelax_.on && !guideHot_)) return false;
    retopo_.guideFalloff = std::clamp(retopo_.guideFalloff + (steps > 0.0f ? 5 : -5), 1, 100);
    guideGrab_.stale = true;
    status_ = "Falloff " + std::to_string(retopo_.guideFalloff);
    return true;
}

float App::edgeReachWorld() const { return 0.001f * float(retopo_.edgeReach) * glm::length(doc_.mesh.bounds().extent()); }

float App::guidePixels(const glm::vec3& at, float px) const {
    ImVec2 p;
    if (!partProject(at, p)) return 0.0f;
    glm::vec3 o0, d0, o1, d1;
    partRay(p.x, p.y, o0, d0);
    partRay(p.x + px * uiScale_, p.y, o1, d1);
    const float far = glm::length(at - o0);
    return glm::length(o1 + glm::normalize(d1) * far - o0 - glm::normalize(d0) * far);
}

bool App::guideJoinAt(float x, float y, glm::vec3& at) const {
    const float reach = kGuideJoinPx * uiScale_;
    float nearest = reach;
    bool found = false;
    auto offer = [&](const glm::vec3& p) {
        ImVec2 q;
        if (!partProject(p, q)) return;
        if (const float d = std::hypot(q.x - x, q.y - y); d < nearest) nearest = d, at = p, found = true;
    };
    const bool drawing = drag_ == Drag::Guide && !guideGrab_.on && !guidePath_.empty();
    const bool away = guidePath_.size() > 12; // (the curve has left its start, which may be another's end)
    const auto& guides = doc_.qremeshGuides;
    for (size_t g = 0; g < guides.size(); ++g) {
        if (guides[g].closed || guides[g].fold != guidesFold_ || guides[g].points.size() < 3) continue;
        const bool known = g < guideVisible_.size() && guideVisible_[g].size() == guides[g].points.size();
        for (const bool last : {false, true}) {
            const glm::vec3& p = last ? guides[g].points.back() : guides[g].points.front();
            if (known && !(last ? guideVisible_[g].back() : guideVisible_[g].front())) continue; // behind the model
            if (drawing && !away && p == guidePath_.front()) continue;
            offer(p);
        }
    }
    if (drawing && away) offer(guidePath_.front());
    if (found || (drawing && !away)) return found;
    RayHit hit;
    if (!(symmetry_.x || symmetry_.y || symmetry_.z) || !pick(x, y, hit)) return false;
    glm::vec3 on = hit.position;
    const float close = guidePixels(hit.position, 0.5f * kGuideJoinPx);
    bool plane = false;
    for (int k = 0; k < 3; ++k)
        if ((k == 0 ? symmetry_.x : k == 1 ? symmetry_.y : symmetry_.z) && std::abs(on[k]) < close) on[k] = 0.0f, plane = true;
    if (plane) at = on;
    return plane;
}

// The end held by a Ctrl+drag, near the end of another curve or the other end of its own.
bool App::guideGrabJoin(glm::vec3& at) const {
    const auto& guides = doc_.qremeshGuides;
    if (!guideGrab_.on || guideGrab_.changed.empty() || guideGrab_.which >= guides.size()) return false;
    const QRemeshGuide& held = guides[guideGrab_.which];
    const size_t n = guideGrab_.before[guideGrab_.which].points.size();
    if (held.closed || held.points.size() < 3 || (guideGrab_.at > 1 && guideGrab_.at + 2 < n)) return false;
    const bool first = guideGrab_.at <= 1;
    const glm::vec3 end = first ? held.points.front() : held.points.back();
    float nearest = guidePixels(end, kGuideJoinPx);
    bool found = false;
    for (size_t g = 0; g < guides.size(); ++g) {
        if (guides[g].closed || guides[g].fold != held.fold || guides[g].points.size() < 3) continue;
        for (const bool last : {false, true}) {
            if (g == guideGrab_.which && last != first) continue;
            const glm::vec3& p = last ? guides[g].points.back() : guides[g].points.front();
            if (const float d = glm::length(p - end); d < nearest) nearest = d, at = p, found = true;
        }
    }
    return found;
}

int App::finishNewGuides(size_t first, int ends) {
    auto& guides = doc_.qremeshGuides;
    if (first >= guides.size()) return 0;
    std::vector<size_t> fresh;
    for (size_t g = first; g < guides.size(); ++g) {
        fresh.push_back(g);
        if (!retopo_.snapEdges) continue;
        // The ends that join lie right where they will: an edge beside them doesn't draw them off it.
        const glm::vec3 start = guides[g].points.front(), end = guides[g].points.back();
        guideToHardEdges(guides[g], doc_.mesh, doc_.bvh, edgeReachWorld(), float(retopo_.edgeAngle));
        if (ends & kGuideStart) leadGuideEnd(guides[g], doc_.mesh, doc_.bvh, false, start);
        if (ends & kGuideEnd) leadGuideEnd(guides[g], doc_.mesh, doc_.bvh, true, end);
    }
    // (A few pixels: the curve ends on the mark, its mirror image only nearly.)
    return ends ? joinGuides(guides, doc_.mesh, doc_.bvh, fresh, guidePixels(guides[first].points.back(), 8.0f), ends) : 0;
}

namespace {
bool sameGuides(const std::vector<QRemeshGuide>& a, const std::vector<QRemeshGuide>& b) {
    return std::equal(a.begin(), a.end(), b.begin(), b.end(), [](const QRemeshGuide& p, const QRemeshGuide& q) {
        return p.closed == q.closed && p.fold == q.fold && p.stroke == q.stroke && p.points == q.points;
    });
}
} // namespace

void App::watchGuides() {
    if (drag_ == Drag::Guide) return; // one step per drag
    const uint64_t part = doc_.activePartInfo().id, revision = doc_.undo.revision();
    if (sameGuides(guideSeen_, doc_.qremeshGuides) && part == guideSeenPart_) {
        guideSeenRevision_ = revision;
        return;
    }
    // (Another Part, or another project: other guides, not changed ones.)
    if (guidesMode_ && part == guideSeenPart_ && revision == guideSeenRevision_) {
        guideUndo_.push_back({std::move(guideSeen_), part, doc_.undo.undoCount()});
        if (guideUndo_.size() > 200) guideUndo_.erase(guideUndo_.begin());
        guideRedo_.clear();
    }
    guideSeen_ = doc_.qremeshGuides;
    guideSeenPart_ = part;
    guideSeenRevision_ = revision;
}

bool App::guideStepReady(bool redo) const {
    const std::vector<GuideStep>& steps = redo ? guideRedo_ : guideUndo_;
    return guidesMode_ && drag_ != Drag::Guide && !steps.empty() && steps.back().part == doc_.activePartInfo().id &&
           steps.back().depth == doc_.undo.undoCount();
}

bool App::guideStep(bool redo) {
    if (macros_.runDepth != 0 || !commandSource_.empty()) return false;
    watchGuides(); // (a change made since the last frame)
    if (!guideStepReady(redo)) return false;
    std::vector<GuideStep>&from = redo ? guideRedo_ : guideUndo_, &onto = redo ? guideUndo_ : guideRedo_;
    GuideStep step = std::move(from.back());
    from.pop_back();
    std::swap(step.guides, doc_.qremeshGuides);
    onto.push_back(std::move(step));
    guideSeen_ = doc_.qremeshGuides;
    doc_.modified = true;
    status_ = std::string(redo ? "Redid" : "Undid") + " the last change to the guides";
    lastCommandOk_ = true;
    return true;
}

void App::updateGuideRelax() {
    if (!guideRelax_.on) return;
    const int passes = int(guideRelax_.due);
    guideRelax_.due += 20.0f * std::min(ImGui::GetIO().DeltaTime, 0.1f) - float(passes);
    size_t at = 0;
    const int g = passes > 0 ? guideAt(guidePointer_[0], guidePointer_[1], &at, true) : -1;
    if (g < 0) return; // (between two guides: it goes on with the next one)
    doc_.syncBvh();
    doc_.qremeshGuides = relaxGuide(doc_.qremeshGuides, doc_.mesh, doc_.bvh, size_t(g), at, float(retopo_.guideFalloff) / 100.0f, passes, symmetry_);
    guideRelax_.did = true;
}

void App::guideEraseTo(float x, float y) {
    if (!guideErase_.moved && std::hypot(x - ringFrom_[0], y - ringFrom_[1]) < 6.0f * uiScale_) return; // (still a click)
    guideErase_.moved = true;
    // All along the way: a quick drag comes in few events.
    const float dx = x - guidePointer_[0], dy = y - guidePointer_[1];
    const int steps = std::clamp(int(std::ceil(std::hypot(dx, dy) / (0.5f * kGuideErasePx * uiScale_))), 1, 400);
    for (int i = 0; i <= steps; ++i) {
        const float t = float(i) / float(steps);
        RayHit hit;
        if (pick(guidePointer_[0] + dx * t, guidePointer_[1] + dy * t, hit))
            guideErase_.cut += eraseGuides(doc_.qremeshGuides, hit.position, guidePixels(hit.position, kGuideErasePx), symmetry_, guidesFold_);
    }
    guidePointer_[0] = x;
    guidePointer_[1] = y;
}

void App::guideEraseRelease() {
    const bool moved = guideErase_.moved, cut = guideErase_.cut > 0;
    guideErase_ = {};
    const std::string kind = guidesFold_ ? "Fold guide" : "Quad Remesh guide";
    auto& guides = doc_.qremeshGuides;
    if (moved) {
        if (cut) doc_.modified = true;
        status_ = cut ? "Erased; draw on from a cut end to join it. " + actions_.shortcutText("edit.undo") + " puts it back" : "No guide there to erase";
        return;
    }
    const int g = guideAt(ringFrom_[0], ringFrom_[1]);
    if (g < 0) {
        status_ = "No guide there: Alt+click on a curve deletes it, Alt+drag erases part of it";
        return;
    }
    const uint32_t stroke = guides[size_t(g)].stroke; // (its mirror copies have the same)
    std::erase_if(guides, [&](const QRemeshGuide& q) { return q.stroke == stroke; });
    doc_.modified = true;
    status_ = kind + " deleted; " + std::to_string(guides.size()) + " left";
}

void App::guideDragTo(float x, float y) {
    if (guideErase_.on) {
        guideEraseTo(x, y);
        return;
    }
    if (guideRelax_.on) {
        guidePointer_[0] = x;
        guidePointer_[1] = y;
        return;
    }
    if (guideGrab_.on) {
        guidePathLast_[0] = x;
        guidePathLast_[1] = y;
        guideGrab_.stale = true;
        return;
    }
    if (ringsOn()) { // (a stroke across a limb may end beside it: the pointer counts, on the model or off)
        RayHit hit;
        if (std::hypot(x - guidePathLast_[0], y - guidePathLast_[1]) >= 2.0f * uiScale_ && pick(x, y, hit)) guidePath_.push_back(hit.position);
        guidePathLast_[0] = x;
        guidePathLast_[1] = y;
        ringStale_ = true;
        return;
    }
    guidePointer_[0] = x;
    guidePointer_[1] = y;
    // Stroke smoothing: the curve follows the pointer at a distance (a lazy mouse), so a hand's or a pen's jitter
    // doesn't make it wobble; points every 4 px.
    const float dx = x - guidePathLast_[0], dy = y - guidePathLast_[1], d = std::hypot(dx, dy);
    const float lag = 6.0f * uiScale_;
    if (d < lag + 4.0f * uiScale_) return;
    const float k = (d - lag) / d;
    const float sx = guidePathLast_[0] + dx * k, sy = guidePathLast_[1] + dy * k;
    RayHit hit;
    if (!pick(sx, sy, hit)) return; // off the model: the curve continues where it comes back
    guidePath_.push_back(hit.position);
    guidePathLast_[0] = sx;
    guidePathLast_[1] = sy;
}

namespace {

// Corner cutting (Chaikin), twice: the screen polyline of a guide drawn as a smooth curve, not 2 px segments.
void smoothPolyline(std::vector<ImVec2>& pts, bool closed) {
    for (int pass = 0; pass < 2 && pts.size() >= 3; ++pass) {
        std::vector<ImVec2> out;
        out.reserve(pts.size() * 2 + 2);
        const size_t n = pts.size(), segs = closed ? n : n - 1;
        if (!closed) out.push_back(pts[0]);
        for (size_t i = 0; i < segs; ++i) {
            const ImVec2 a = pts[i], b = pts[(i + 1) % n];
            out.push_back(ImVec2(a.x * 0.75f + b.x * 0.25f, a.y * 0.75f + b.y * 0.25f));
            out.push_back(ImVec2(a.x * 0.25f + b.x * 0.75f, a.y * 0.25f + b.y * 0.75f));
        }
        if (!closed) out.push_back(pts[n - 1]);
        pts.swap(out);
    }
}

// A guide line: a dark outline under the colour, so it reads on light and dark models alike.
void guideLine(ImDrawList* dl, std::vector<ImVec2>& pts, bool closed, ImU32 col, float width, bool outline) {
    if (pts.size() < 2) return;
    // Points nearer than a pixel and a half add nothing (a guide drawn close up, seen from afar).
    size_t kept = 1;
    for (size_t i = 1; i < pts.size(); ++i)
        if (i + 1 == pts.size() || std::hypot(pts[i].x - pts[kept - 1].x, pts[i].y - pts[kept - 1].y) >= 1.5f) pts[kept++] = pts[i];
    pts.resize(kept);
    smoothPolyline(pts, closed);
    // In stretches: ImGui numbers a polyline's vertices with 16 bits, four to a point, and one longer than 16000 points
    // would wrap round to its own start.
    constexpr size_t kStretch = 4000;
    if (pts.size() > kStretch) {
        if (closed) pts.push_back(pts.front());
        const ImU32 dark = IM_COL32(12, 12, 16, (col >> IM_COL32_A_SHIFT) * 3 / 4);
        for (const bool under : {true, false}) {
            if (under && !outline) continue;
            for (size_t i = 0; i + 1 < pts.size(); i += kStretch - 1)
                dl->AddPolyline(pts.data() + i, int(std::min(kStretch, pts.size() - i)), under ? dark : col, ImDrawFlags_None, under ? width + 2.0f : width);
        }
        return;
    }
    const ImDrawFlags flags = closed ? ImDrawFlags_Closed : ImDrawFlags_None;
    if (outline) dl->AddPolyline(pts.data(), int(pts.size()), IM_COL32(12, 12, 16, (col >> IM_COL32_A_SHIFT) * 3 / 4), flags, width + 2.0f);
    dl->AddPolyline(pts.data(), int(pts.size()), col, flags, width);
}

} // namespace

void App::guideRelease() {
    if (guideErase_.on) {
        guideEraseRelease();
        return;
    }
    if (guideRelax_.on) {
        updateGuideRelax();
        if (guideRelax_.did) {
            doc_.modified = true;
            status_ = std::string(guidesFold_ ? "Fold guide" : "Quad Remesh guide") + " relaxed; " + actions_.shortcutText("edit.undo") + " puts it back";
        }
        guideRelax_ = {};
        return;
    }
    if (guideGrab_.on) {
        guideGrabRelease();
        return;
    }
    if (ringsOn()) {
        ringRelease();
        return;
    }
    // The curve trails the pointer (guideDragTo), so where a join is marked it still has to be led there. The mark last
    // shown counts too: a pen slips as it lifts.
    glm::vec3 mark = guideLitAt_;
    const bool lit = guidePath_.size() > 2 && (guideJoinAt(guidePointer_[0], guidePointer_[1], mark) || guideLit_);
    if (lit) {
        guidePath_.push_back(mark);
    } else if (RayHit hit; !guidePath_.empty() && std::hypot(guidePointer_[0] - guidePathLast_[0], guidePointer_[1] - guidePathLast_[1]) > 2.0f * uiScale_ &&
                           guidePath_.size() > 1 && pick(guidePointer_[0], guidePointer_[1], hit)) {
        guidePath_.push_back(hit.position); // it ends where the pen was lifted, and another can start there
    }
    std::vector<glm::vec3> path = std::move(guidePath_);
    guidePath_.clear();
    // Led onto a mark from a few pixels beside or past it, the curve would turn back there in a little spike: what was
    // drawn that near the mark is left out.
    auto trim = [&](bool end) {
        if (path.size() < 4) return;
        const glm::vec3 at = end ? path.back() : path.front();
        const float near = guidePixels(at, 1.2f * kGuideJoinPx);
        size_t drop = 0;
        while (drop + 3 < path.size() && glm::length(path[end ? path.size() - 2 - drop : 1 + drop] - at) < near) ++drop;
        if (end) path.erase(path.end() - 1 - std::ptrdiff_t(drop), path.end() - 1);
        else path.erase(path.begin() + 1, path.begin() + 1 + std::ptrdiff_t(drop));
    };
    if (guideJoins_) trim(false);
    if (lit) trim(true);
    doc_.syncBvh();
    // As fine as it was drawn: close up on a face or a fingernail that is far finer than a step made for the whole figure.
    float length = 0.0f;
    for (size_t i = 1; i < path.size(); ++i) length += glm::length(path[i] - path[i - 1]);
    float step = std::min(0.005f * glm::length(doc_.mesh.bounds().extent()), length / 24.0f);
    if (const float drawn = path.empty() ? 0.0f : guidePixels(path.back(), 9.0f); drawn > 0.0f) step = std::min(step, drawn);
    // (But no finer than can be seen, for a touch-up a few pixels long.)
    step = std::max({step, length / 2000.0f, path.empty() ? 0.0f : std::min(guidePixels(path.back(), 3.0f), length / 8.0f)});
    const bool fold = guidesFold_;
    const size_t first = doc_.qremeshGuides.size();
    const int added = path.size() >= 2 ? addQRemeshGuide(doc_.qremeshGuides, doc_.mesh, doc_.bvh, path, symmetry_, step, fold, false) : 0;
    if (added == 0) {
        status_ = std::string(fold ? "Fold Guides" : "Quad Remesh Guides") + ": the curve is too short (drag across the model)";
        return;
    }
    doc_.modified = true;
    if (const int joins = finishNewGuides(first, (guideJoins_ ? kGuideStart : 0) | (lit ? kGuideEnd : 0))) {
        size_t loops = 0;
        for (const QRemeshGuide& q : doc_.qremeshGuides) loops += q.fold == fold && q.closed;
        const size_t folds = foldGuideCount(doc_.qremeshGuides), mine = fold ? folds : doc_.qremeshGuides.size() - folds;
        status_ = std::string(fold ? "Fold guide" : "Quad Remesh guide") + " joined at " + std::to_string(joins) +
                  (joins == 1 ? " end; " : " ends; ") + std::to_string(mine) + " curves, " + std::to_string(loops) + " of them loops";
        return;
    }
    const QRemeshGuide& g = doc_.qremeshGuides[doc_.qremeshGuides.size() - size_t(added)];
    if (fold)
        status_ = std::string("Fold guide added (") + (g.closed ? "a loop" : "a curve") + (added > 1 ? ", mirrored" : "") + "); " +
                  std::to_string(foldGuideCount(doc_.qremeshGuides)) + " curves. The Cloth brush and Drape fold along them";
    else
        status_ = std::string("Quad Remesh guide added (") + (g.closed ? "a loop" : "a curve") + (added > 1 ? ", mirrored" : "") +
                  "); " + std::to_string(doc_.qremeshGuides.size() - foldGuideCount(doc_.qremeshGuides)) +
                  " curves. Run Quad Remesh to use them";
}

void App::drawQRemeshGuides() {
    syncGuidesMode();
    updateGuideGrab();
    updateGuideRelax();
    watchGuides();
    guideHot_ = guideLit_ = false;
    if (ringsOn() && drag_ == Drag::Guide) updateRingPreview();
    else ringPreview_.clear();
    // Hovering a limb shows the ring a click would add.
    if (ringsOn() && drag_ == Drag::None && previewLod_ < 0 && !strokeFinishing_ && !ImGui::GetIO().WantCaptureMouse &&
        !(inputMods() & (SDL_KMOD_ALT | SDL_KMOD_CTRL)) && doc_.activePartInfo().visible) {
        RayHit hit;
        SurfaceRing r;
        if (pick(mouseX_, mouseY_, hit) && ringAround(doc_.mesh, doc_.bvh, hit.position, r)) ringPreview_.push_back(std::move(r));
    }
    const std::vector<QRemeshGuide>& guides = doc_.qremeshGuides;
    if ((guides.empty() && !guidesMode_) || !doc_.activePartInfo().visible) return;
    ImDrawList* dl = ImGui::GetBackgroundDrawList(); // under the panels, over the model
    const CanvasRect cr = canvasRect();
    dl->PushClipRect(ImVec2(cr.x, cr.y), ImVec2(cr.x + cr.w, cr.y + cr.h), true);
    const float s = uiScale_;

    // Which points the model hides: a ray from the eye to each one (refreshed when the view or the guides change;
    // at most ~2000 rays a frame, the points between them follow their neighbours).
    {
        const glm::mat4 vp = partCamera().projection() * partCamera().view();
        uint64_t key = 1469598103934665603ull;
        auto mix = [&](const void* data, size_t bytes) {
            const auto* b = static_cast<const unsigned char*>(data);
            for (size_t i = 0; i < bytes; ++i) key = (key ^ b[i]) * 1099511628211ull;
        };
        mix(&vp, sizeof vp);
        mix(&cr, sizeof cr);
        const uint64_t rev = doc_.undo.revision(), sub = doc_.activePartInfo().id;
        mix(&rev, sizeof rev);
        mix(&sub, sizeof sub);
        size_t points = 0;
        for (const QRemeshGuide& g : guides) {
            points += g.points.size();
            if (!g.points.empty()) mix(g.points.data(), g.points.size() * sizeof(glm::vec3));
        }
        mix(&points, sizeof points);
        if (key != guideVisibleKey_ || guideVisible_.size() != guides.size()) {
            guideVisibleKey_ = key;
            guideVisible_.assign(guides.size(), {});
            doc_.syncBvh();
            const float eps = 0.01f * glm::length(doc_.mesh.bounds().extent());
            const size_t stride = std::max<size_t>(1, points / 2000);
            for (size_t g = 0; g < guides.size(); ++g) {
                const auto& pts = guides[g].points;
                auto& vis = guideVisible_[g];
                vis.assign(pts.size(), 1);
                for (size_t i = 0; i < pts.size(); i += stride) {
                    ImVec2 sp;
                    if (!partProject(pts[i], sp)) {
                        vis[i] = 0;
                        continue;
                    }
                    glm::vec3 origin, dir;
                    partRay(sp.x, sp.y, origin, dir);
                    const float t = glm::dot(pts[i] - origin, dir) / std::max(glm::dot(dir, dir), 1e-20f);
                    RayHit hit;
                    vis[i] = !doc_.bvh.raycast(doc_.mesh, origin, dir, hit) || hit.t > t - eps / std::sqrt(glm::dot(dir, dir));
                }
                for (size_t i = 0; i < pts.size(); ++i)
                    if (i % stride) vis[i] = vis[i - i % stride];
            }
        }
    }

    const ImVec2 mouse(mouseX_, mouseY_);
    const bool altHover = guidesMode_ && drag_ == Drag::None && (inputMods() & SDL_KMOD_ALT) &&
                          !ImGui::GetIO().WantCaptureMouse && cr.contains(mouse.x, mouse.y);
    const int doomed = altHover ? guideAt(mouse.x, mouse.y) : -1; // (of the picked brush's kind)
    const uint32_t doomedStroke = doomed >= 0 ? guides[size_t(doomed)].stroke : 0;
    for (size_t g = 0; g < guides.size(); ++g) {
        const QRemeshGuide& guide = guides[g];
        const size_t n = guide.points.size();
        const bool dead = doomed >= 0 && guide.stroke == doomedStroke;
        // Solid while the brush is picked; thin and faint otherwise, so the edge loop QRemesh put there shows.
        // (Fold guides are teal, Quad Remesh guides amber; solid while their own brush is picked.)
        const bool live = guidesMode_ && guidesFold_ == guide.fold;
        const ImU32 front = dead ? IM_COL32(255, 90, 80, 255)
                            : guide.fold ? IM_COL32(64, 200, 220, live ? 255 : 110) : IM_COL32(255, 196, 64, live ? 255 : 110);
        const ImU32 back = dead ? IM_COL32(255, 90, 80, 70)
                           : guide.fold ? IM_COL32(64, 200, 220, live ? 55 : 30) : IM_COL32(255, 196, 64, live ? 55 : 30);
        const float width = (live ? 2.5f : 1.6f) * s;
        // Runs of points with the same visibility, each drawn as one smooth polyline.
        std::vector<ImVec2> run;
        bool runVis = false;
        auto flush = [&](bool closed) {
            if (runVis) guideLine(dl, run, closed, front, width, true);
            else guideLine(dl, run, closed, back, 1.25f * s, false);
            run.clear();
        };
        bool whole = guide.closed;
        for (size_t i = 0; i < n; ++i) {
            ImVec2 p;
            const bool on = partProject(guide.points[i], p);
            const bool vis = on && guideVisible_[g][i] != 0;
            if (!on || (!run.empty() && vis != runVis)) {
                whole = false;
                if (!run.empty() && on) {
                    const ImVec2 keep = run.back();
                    flush(false);
                    run.push_back(keep); // the next run starts where this one ended
                } else {
                    flush(false);
                }
            }
            if (!on) continue;
            runVis = vis;
            run.push_back(p);
        }
        if (guide.closed && !whole && !run.empty() && n > 0) { // close the loop back to the first point
            ImVec2 p0;
            if (partProject(guide.points[0], p0)) run.push_back(p0);
        }
        flush(whole);
    }
    // Ctrl over a guide, or a drag of one: how far each stretch of it follows, and the point held.
    size_t held = 0;
    int pulled = -1;
    if (guideGrab_.on) {
        pulled = int(guideGrab_.which);
        const auto& pts = guides[guideGrab_.which].points;
        const glm::vec3 at = guideGrab_.before[guideGrab_.which].points[guideGrab_.at] + (guideGrab_.to - guideGrab_.from);
        for (size_t i = 1; i < pts.size(); ++i)
            if (glm::length(pts[i] - at) < glm::length(pts[held] - at)) held = i;
    } else if (guidesMode_ && (guideRelax_.on || (drag_ == Drag::None && ctrlHeld(inputMods()) != ((inputMods() & SDL_KMOD_SHIFT) != 0) &&
                                                   !(inputMods() & SDL_KMOD_ALT))) &&
               !ImGui::GetIO().WantCaptureMouse && cr.contains(mouse.x, mouse.y)) {
        pulled = guideAt(mouse.x, mouse.y, &held, true);
    }
    guideHot_ = pulled >= 0;
    if (guideHot_) ringPreview_.clear(); // (Shift on a guide relaxes it, and starts no row of rings)
    if (guideHot_) {
        const QRemeshGuide& guide = guides[size_t(pulled)];
        const std::vector<float> follow = guideFalloff(guide, held, float(retopo_.guideFalloff) / 100.0f);
        const size_t n = guide.points.size();
        for (size_t i = 0; i < (guide.closed ? n : n - 1); ++i) {
            ImVec2 a, b;
            const size_t j = (i + 1) % n;
            const float w = 0.5f * (follow[i] + follow[j]);
            if (w > 0.02f && partProject(guide.points[i], a) && partProject(guide.points[j], b))
                dl->AddLine(a, b, IM_COL32(255, 255, 255, int(255.0f * w * (guideVisible_[size_t(pulled)][i] ? 1.0f : 0.3f))), (2.0f + 2.5f * w) * s);
        }
        ImVec2 p;
        if (partProject(guide.points[held], p)) {
            dl->AddCircleFilled(p, 5.0f * s, IM_COL32(12, 12, 16, 220));
            dl->AddCircleFilled(p, 3.5f * s, IM_COL32(255, 255, 255, 255));
        }
    }
    if (guideErase_.on && guideErase_.moved) {
        dl->AddCircleFilled(mouse, kGuideErasePx * s, IM_COL32(255, 90, 80, 50), 32);
        dl->AddCircle(mouse, kGuideErasePx * s, IM_COL32(255, 90, 80, 255), 32, 2.0f * s);
    }
    // Where a curve that starts or stops here joins (or an end being dragged with Ctrl).
    guideLit_ = false;
    if (guideGrab_.on) {
        guideLit_ = guideGrabJoin(guideLitAt_);
    } else if (guidesMode_ && !ringsOn() && !ImGui::GetIO().WantCaptureMouse && !guideHot_ && !guideRelax_.on && !guideErase_.on &&
               (drag_ == Drag::Guide ||
                (drag_ == Drag::None && !(inputMods() & (SDL_KMOD_SHIFT | SDL_KMOD_ALT | SDL_KMOD_CTRL | SDL_KMOD_GUI))))) {
        guideLit_ = guideJoinAt(mouse.x, mouse.y, guideLitAt_);
    }
    if (ImVec2 p; guideLit_ && partProject(guideLitAt_, p)) {
        dl->AddCircleFilled(p, 5.0f * s, IM_COL32(120, 230, 120, 255));
        dl->AddCircle(p, 9.0f * s, IM_COL32(120, 230, 120, 255), 24, 2.0f * s);
    }
    // The rings letting go (or a click) would add, with their mirror images.
    for (const SurfaceRing& r : ringPreview_)
        for (const glm::vec3& m : Sculptor::mirrors(symmetry_)) {
            const bool own = m == glm::vec3(1.0f);
            std::vector<ImVec2> pts;
            const size_t every = std::max<size_t>(1, r.points.size() / 200);
            for (size_t i = 0; i < r.points.size(); i += every) {
                ImVec2 a;
                if (partProject(r.points[i] * m, a)) pts.push_back(a);
            }
            const int alpha = drag_ == Drag::Guide ? (own ? 255 : 140) : (own ? 130 : 70); // (fainter while only hovering)
            guideLine(dl, pts, true, IM_COL32(255, 230, 140, alpha), (own ? 2.5f : 1.5f) * s, own && drag_ == Drag::Guide);
        }
    // The curve being drawn, with its mirror images.
    if (drag_ == Drag::Guide && guidePath_.size() >= 2 && !ringsOn())
        for (const glm::vec3& m : Sculptor::mirrors(symmetry_)) {
            const bool own = m == glm::vec3(1.0f);
            std::vector<ImVec2> pts;
            for (const glm::vec3& q : guidePath_) {
                ImVec2 a;
                if (partProject(q * m, a)) pts.push_back(a);
            }
            if (drag_ == Drag::Guide && own) pts.push_back(ImVec2(mouseX_, mouseY_)); // up to the pointer (the lazy lag)
            const ImU32 ink = guidesFold_ ? IM_COL32(150, 235, 245, 255) : IM_COL32(255, 230, 140, 255);
            guideLine(dl, pts, false, own ? ink : (ink & 0x00FFFFFFu) | (140u << 24), (own ? 2.5f : 1.5f) * s, own);
        }
    // The guides brush's cursor: a small ring with a dot.
    if (guidesMode_ && !ImGui::GetIO().WantCaptureMouse && cr.contains(mouse.x, mouse.y)) {
        const bool teal = guidesFold_;
        dl->AddCircle(mouse, 7.0f * s, teal ? IM_COL32(64, 200, 220, 230) : IM_COL32(255, 196, 64, 230), 20, 1.5f * s);
        dl->AddCircleFilled(mouse, 1.8f * s, teal ? IM_COL32(64, 200, 220, 255) : IM_COL32(255, 196, 64, 255));
    }
    dl->PopClipRect();
}

void App::drawProjectContents() {
    const ImGuiStyle& style = ImGui::GetStyle();
    const float x0 = ImGui::GetCursorPosX(); // line start, inside the section indent
    if (!calm2027()) tray::GroupLabel(*this, "Project");
    const float half = (ImGui::GetContentRegionAvail().x - style.ItemSpacing.x) * 0.5f;
    // Each pair shares a row when both labels fit half of it, else each takes its own row (no words cut off).
    const bool detailPair = ui::ButtonWidth("Project Detail") <= half && ui::SliderWidth("Dist %.3f", 0.2) <= half;
    ui::ActionButton(*this, "part.project_all", ImVec2(detailPair ? half : -1.0f, 0));
    if (detailPair) ImGui::SameLine();
    ImGui::SetNextItemWidth(-1);
    ui::SliderInside("##pdist", &retopo_.projectDist, 0.001f, 0.2f, "Dist %.3f", ImGuiSliderFlags_Logarithmic);
    ui::HelpText("Dist", nullptr,
                 "How far each vertex looks for the source surface, along its normal, as a fraction of the Part's "
                 "size. Raise it if parts don't pick up the detail; lower it where surfaces are close together.",
                 kProjectPath);
    const bool blurPair = ui::SliderWidth("Blur %d", 10) <= half && ui::CheckboxWidth("Mean") <= half;
    ImGui::SetNextItemWidth(blurPair ? half : -1.0f);
    tray::SliderInt("##pblur", &retopo_.projectBlur, 0, 10, "Blur %d");
    ui::HelpText("Blur", nullptr, "Smooth the projected result this many times (softens noise from the source).",
                 kProjectPath);
    if (blurPair) ImGui::SameLine();
    ui::Checkbox("Mean", &retopo_.projectMean);
    ui::HelpText("Mean", nullptr,
                 "Where the source is found on both sides of a vertex, settle halfway between instead of on the nearest.",
                 kProjectPath);
    const bool whatPair = ui::CheckboxWidth("Geometry") <= half && ui::CheckboxWidth("Vertex Paint") <= half;
    ui::Checkbox("Geometry", &retopo_.projectGeometry);
    ui::HelpText("Geometry", nullptr, "Project the shape (into the active sculpt layer).", kProjectPath);
    if (whatPair) {
        ImGui::SameLine();
        ImGui::SetCursorPosX(x0 + half + style.ItemSpacing.x); // the right column, inside the section indent
    }
    ui::Checkbox("Vertex Paint", &retopo_.projectVertexPaint);
    ui::HelpText("Vertex Paint", nullptr, "Project the vertex paint (into the active paint layer) when a source has any.",
                 kProjectPath);
}

} // namespace sf
