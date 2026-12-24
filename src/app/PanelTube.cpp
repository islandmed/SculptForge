// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Tool > Tube and the Tube tool in the viewport (core/Tube.h): draw clay tubes in the air like a 3D pen.
//   Draw Tube on: a left-drag anywhere (on the model or off it) draws a tube. Its points lie on a plane facing the
//     view: through the surface under the pen where the stroke starts (else the last stroke's end, else the pivot),
//     through the pivot, or at a fixed distance from the camera. Snap to surfaces (on by default) puts points over a
//     surface onto it, and the plane follows the last of them. Pen pressure thins the tube; the stroke is smoothed and simplified into the curve's control points.
//     The result is a new Tube Part (undo takes it away again) or, with Merge, part of the active Part.
//   Points style: each click adds a point to the curve being built (a polyline; Line: Straight keeps its corners, Smooth
//     curves through them); Enter, Next line or Draw Tube off ends it.
//   A Tube Part's points show as dots: drag one to move it (in the view plane), Ctrl+drag to make the tube thicker
//     or thinner there, Alt+click to delete it, Shift+click to select several (orange). With Draw Tube on, a plain press always draws; the dots of every
//     visible Tube Part show, and Shift+drag (or Ctrl, Alt) on one selects that Part and edits it. The Transform gizmo
//     (W / E / R) moves, turns and scales the selected points (all of them when none is selected) and re-sweeps the
//     tube; Snap to surface puts them on the other Parts. Bake makes the Part a plain mesh to sculpt.
// Alt+drag still navigates; every stroke and point drag is one undo step. Symmetry X draws the mirror copy too.
#include "app/App.h"
#include "app/BooleanPreview.h"
#include "app/Demo.h"
#include "app/Palettes.h"
#include "app/Theme.h"
#include "app/Ui.h"

#include "core/CurveBridge.h"
#include "core/CurveBrush.h"
#include "core/Tube.h"
#include "core/TubeRing.h"
#include "core/TubeSource.h"

#include <algorithm>
#include <cmath>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <future>
#include <limits>
#include <optional>
#include <utility>

namespace sf {

namespace {

constexpr const char* kTubePath = "Tool > Tube";
constexpr float kCurveBrushSpacingMin = 0.05f; // the Brush along curve Spacing slider: below this it is the brush's own

bool ctrlDown(SDL_Keymod mod) { return (mod & (SDL_KMOD_CTRL | SDL_KMOD_GUI)) != 0; } // as App.cpp

glm::vec3 planeHit(const glm::vec3& o, const glm::vec3& d, const glm::vec3& p, const glm::vec3& n) {
    const float dn = glm::dot(d, n);
    const float t = std::abs(dn) > 1e-12f ? glm::dot(p - o, n) / dn : 0.0f;
    return o + d * std::max(t, 0.0f);
}

std::string indicesText(const std::vector<int>& v) {
    std::string out;
    for (int i : v) out += (out.empty() ? "" : " ") + std::to_string(i);
    return out;
}

// A corner: an inner point flagged Sharp (the ends of a curve have none).
bool sharpPoint(const TubeShape& t, size_t k) { return t.points[k].sharp && k > 0 && k + 1 < t.points.size(); }

std::string pointText(const glm::vec3& v) {
    char buf[96];
    std::snprintf(buf, sizeof buf, "%.7g,%.7g,%.7g", double(v.x), double(v.y), double(v.z));
    return buf;
}

} // namespace

void App::registerTubeUiActions() {
    auto add = [this](const char* id, const char* label, std::function<void()> run, std::function<bool()> enabled,
                      std::function<bool()> checked, const char* description, const char* command = "",
                      const char* shortcut = "") {
        Action a;
        a.id = id;
        a.label = label;
        a.shortcut = shortcut;
        a.palette = kTubePath;
        a.run = std::move(run);
        a.enabled = std::move(enabled);
        a.checked = std::move(checked);
        a.description = description;
        a.command = command;
        actions_.add(std::move(a));
    };
    add("tube.draw", "Draw Tube",
        [this] {
            tubeDraw_ = !tubeDraw_;
            if (!tubeDraw_) tubeFinishLine(nullptr);
            status_ = tubeDraw_ ? (tubePoints_ ? "Tube: click to place points, Enter ends the line. Esc or a brush leaves it"
                                               : "Tube: drag anywhere to draw. Esc or a brush leaves it") // (short: the top bar)
                                : "Tube: Draw Tube off";
        },
        nullptr, [this] { return tubeDraw_; },
        "Drag anywhere in the view to draw a clay tube in the air, like a 3D pen: on the model or off it. Pen "
        "pressure makes it thinner, Symmetry X draws the mirror copy. Alt+drag still moves the view.");
    add("tube.style_freehand", "Freehand", [this] { tubePoints_ = false; tubeFinishLine(nullptr); }, nullptr,
        [this] { return !tubePoints_; },
        "Drag to draw: the stroke becomes the tube or curve, smoothed and simplified into points.");
    add("tube.style_points", "Points", [this] { tubePoints_ = true; }, nullptr, [this] { return tubePoints_; },
        "Click to place points one by one: each click adds a point to the curve being built, on the model where Snap "
        "to surfaces finds it. Drag to turn the view between points (Lock view off). Enter, Next line, Esc or Draw Tube off "
        "ends the line; the next click starts a new one.");
    add("tube.lock_view", "Lock view", [this] { tubeLockView_ = !tubeLockView_; }, nullptr, [this] { return tubeLockView_; },
        "Points: a drag places the point where you let go and the view stays still. Off (the default): a click places a "
        "point and a drag turns the view, so you can go round the model while you place points.");
    add("tube.next_line", "Next line", [this] { tubeFinishLine("Next line"); }, [this] { return tubePolyPart_ != 0; }, nullptr,
        "End the curve being built: the next click starts a new one (Enter does the same).");
    const auto line = [this](bool straight) {
        return [this, straight] {
            tubeLook_.straight = straight;
            if (tubeActive() && doc_.mesh.tube.straight != straight) runCommand("tube_set", {{"straight", straight}});
        };
    };
    add("tube.line_smooth", "Smooth", line(false), nullptr,
        [this] { return !(tubeActive() ? doc_.mesh.tube.straight : tubeLook_.straight); },
        "A smooth curve through the points (for new tubes and curves, and the active one). Switching keeps the points.",
        "tube_set");
    add("tube.line_straight", "Straight", line(true), nullptr,
        [this] { return tubeActive() ? doc_.mesh.tube.straight : tubeLook_.straight; },
        "Straight spans between the points with sharp corners, a polyline (for new tubes and curves, and the active "
        "one). Switching keeps the points.",
        "tube_set");
    add("tube.keep_snapped", "Keep on surface", [this] { tubeKeepSnapped_ = !tubeKeepSnapped_; }, nullptr,
        [this] { return tubeKeepSnapped_; },
        "A curve's points stay on the surface of the other visible Parts while you move them (the gizmo and a dragged dot). "
        "Off: they go where you put them.");
    add("tube.select_all", "Select all", [this] {
            std::vector<int> all;
            for (size_t i = 0; i < doc_.mesh.tube.points.size(); ++i) all.push_back(int(i));
            tubeSetSelection(all);
        },
        [this] { return tubeActive(); }, nullptr, "Select every point of this curve or tube (orange). Ctrl+Shift+drag a loop around dots selects those.");
    add("tube.select_grow", "Grow", [this] { tubeSelectByStep(true); }, [this] { return tubeSelection() >= 0; }, nullptr,
        "Add the point on each side of the selected ones.");
    add("tube.select_shrink", "Shrink", [this] { tubeSelectByStep(false); }, [this] { return tubeSelection() >= 0; }, nullptr,
        "Take the outer points off the selection (a run of points gets two shorter).");
    add("tube.snap_points", "Snap points to surface",
        [this] {
            Args a;
            if (const std::vector<int> sel = tubeSelectedPoints(); !sel.empty()) a["indices"] = indicesText(sel);
            runCommand("tube_snap_points", a);
        },
        [this] { return tubeActive(); }, nullptr,
        "Put the selected points (or all of them) on the nearest surface of the other visible Parts: a curve lies on "
        "it, a tube half sunk in. One undo step. With Snap to surfaces on, a curve's dot dragged over a Part lands on it too.",
        "tube_snap_points");
    add("tube.cut", "Cut with tube",
        [this] {
            if (tubeActive() && doc_.activePartInfo().boolean == PartBoolean::Subtract) runCommand("part_boolean", {{"mode", std::string("none")}});
            else runCommand("tube_cut");
        },
        [this] { return tubeActive() && !doc_.mesh.tube.curve; },
        [this] { return tubeActive() && doc_.activePartInfo().boolean == PartBoolean::Subtract; },
        "Make this tube a cutter: the Part it lies on is shown with the tube carved out (Boolean Subtract), and the cut follows "
        "every edit of the tube's points, radii and shape. Unlike Result > Subtract the tube stays a tube, so you can keep "
        "reshaping the cut. Click again to stop cutting. Make Boolean Mesh keeps the result as a Part.",
        "tube_cut");
    const auto depth = [this](TubeDepth d) {
        return [this, d] {
            tubeDepth_ = d;
            if (d == TubeDepth::Fixed && tubeFixedDepth_ <= 0.0f) tubeFixedDepth_ = glm::distance(camera_.position(), camera_.target);
        };
    };
    add("tube.depth_surface", "Surface", depth(TubeDepth::Surface), nullptr, [this] { return tubeDepth_ == TubeDepth::Surface; },
        "Strokes are drawn at the depth of the surface under the pen where they start; started off the model, at "
        "the depth where the last stroke ended (or the pivot).");
    add("tube.depth_pivot", "Pivot", depth(TubeDepth::Pivot), nullptr, [this] { return tubeDepth_ == TubeDepth::Pivot; },
        "Strokes are drawn on the plane through the view's pivot, facing you.");
    add("tube.depth_fixed", "Fixed", depth(TubeDepth::Fixed), nullptr, [this] { return tubeDepth_ == TubeDepth::Fixed; },
        "Strokes are drawn at a fixed distance from the camera (Depth below); orbit to draw at another angle.");
    add("tube.snap", "Snap to surfaces", [this] { tubeSnap_ = !tubeSnap_; }, nullptr, [this] { return tubeSnap_; },
        "Where the pen is over a surface, the tube lies on it (half sunk in), and off it the stroke carries on in the "
        "air from where it left the surface. Off: every point lies on the drawing plane.");
    add("tube.ring", "Ring round model", [this] { tubeRingMode_ = !tubeRingMode_; }, nullptr, [this] { return tubeRingMode_; },
        "Drag a line across the model: a plane through the line and the view direction slices it, and the closed section (over the back, "
        "all the way round) becomes the curve or tube. Holding Shift while you drag does the same for one stroke. Click again to draw "
        "freely.",
        "tube_ring");
    add("tube.caps_round", "Rounded", [this] { tubeFlatCaps_ = false; if (tubeActive()) runCommand("tube_set", {{"caps", std::string("round")}}); },
        nullptr, [this] { return tubeActive() ? !doc_.mesh.tube.flatCaps : !tubeFlatCaps_; },
        "Round ends (for new tubes, and the active Tube Part).", "tube_set");
    add("tube.caps_flat", "Flat", [this] { tubeFlatCaps_ = true; if (tubeActive()) runCommand("tube_set", {{"caps", std::string("flat")}}); },
        nullptr, [this] { return tubeActive() ? doc_.mesh.tube.flatCaps : tubeFlatCaps_; },
        "Flat ends (for new tubes, and the active Tube Part).", "tube_set");
    const auto profile = [this](TubeShape::Profile p) {
        return [this, p] {
            if (p != tubeLook_.profile) { // (as tube_set does: a braid starts packed, and leaving it undoes that)
                if (p == TubeShape::Profile::Braid) tubeLook_.spread = 0.0f, tubeLook_.strands = std::min(tubeLook_.strands, kTubeMaxPlaitStrands);
                else if (tubeLook_.profile == TubeShape::Profile::Braid && tubeLook_.spread == 0.0f) tubeLook_.spread = 0.5f;
            }
            tubeLook_.profile = p;
            if (tubeActive()) runCommand("tube_set", {{"profile", std::string(tubeProfileName(p))}});
        };
    };
    const auto isProfile = [this](TubeShape::Profile p) {
        return [this, p] { return (tubeActive() ? doc_.mesh.tube.profile : tubeLook_.profile) == p; };
    };
    add("tube.profile_round", "Circle", profile(TubeShape::Profile::Round), nullptr, isProfile(TubeShape::Profile::Round),
        "A round cross-section (for new tubes, and the active Tube Part).", "tube_set");
    add("tube.profile_square", "Square", profile(TubeShape::Profile::Square), nullptr, isProfile(TubeShape::Profile::Square),
        "A square cross-section with sharp corners: beams, frames, planks (for new tubes, and the active Tube Part).",
        "tube_set");
    add("tube.profile_triangle", "Triangle", profile(TubeShape::Profile::Triangle), nullptr,
        isProfile(TubeShape::Profile::Triangle),
        "A triangular cross-section: ridges, blades, spines (for new tubes, and the active Tube Part).", "tube_set");
    add("tube.profile_ribbon", "Ribbon", profile(TubeShape::Profile::Ribbon), nullptr, isProfile(TubeShape::Profile::Ribbon),
        "A flat ribbon, lying flat towards you as you draw: straps, cloth strips, leaves, hair cards (for new tubes, "
        "and the active Tube Part). Thickness sets how flat.",
        "tube_set");
    add("tube.profile_rope", "Rope", profile(TubeShape::Profile::Rope), nullptr, isProfile(TubeShape::Profile::Rope),
        "Three strands wound round the curve: rope, cable, twine. Spread sets how far apart the strands are, Twist and "
        "Spin turn them (for new tubes, and the active Tube Part).",
        "tube_set");
    add("tube.profile_braid", "Braid", profile(TubeShape::Profile::Braid), nullptr, isProfile(TubeShape::Profile::Braid),
        "A flat plait, strands crossing over and under each other, three by default: braided cord, braids, hair (for new tubes, "
        "and the active Tube Part). Spread sets how tight the weave is: 0 packs the strands together, 1 opens it up.",
        "tube_set");
    add("tube.profile_sleeve", "Sleeve", profile(TubeShape::Profile::Sleeve), nullptr, isProfile(TubeShape::Profile::Sleeve),
        "A hollow tube with open ends: sleeves, pipes, bracelets, hoses (for new tubes, and the active Tube Part). "
        "Spread sets how thick the wall is.",
        "tube_set");
    add("tube.profile_star", "Star", profile(TubeShape::Profile::Star), nullptr, isProfile(TubeShape::Profile::Star),
        "A star-shaped cross-section, three to twelve points: fluted columns, spikes, decorative trim (for new tubes, "
        "and the active Tube Part). Star points sets how many.",
        "tube_set");
    add("tube.new_part", "New Part", [this] { tubeMerge_ = tubeCurve_ = tubeSubtract_ = false; }, nullptr,
        [this] { return !tubeMerge_ && !tubeCurve_ && !tubeSubtract_; }, "Each stroke makes a Tube Part whose points stay editable until Bake.");
    add("tube.merge", "Merge", [this] { tubeMerge_ = true; tubeCurve_ = tubeSubtract_ = false; }, nullptr, [this] { return tubeMerge_; },
        "Each stroke goes into the active Part, with even edge lengths close to that Part's own, ready for dynamic "
        "topology.");
    add("tube.subtract", "Subtract", [this] { tubeSubtract_ = true; tubeMerge_ = tubeCurve_ = false; }, nullptr,
        [this] { return tubeSubtract_; },
        "Each stroke is carved out of the active Part: where the tube lies on the surface it cuts a groove as deep as its "
        "radius, and where it runs through, a channel. The view previews the cut while you draw; one undo step. Needs a "
        "Part with no subdivision levels (the result is a plain mesh).",
        "tube_new");
    add("tube.curve", "Curve", [this] { tubeCurve_ = true; tubeMerge_ = tubeSubtract_ = false; }, nullptr, [this] { return tubeCurve_; },
        "Each stroke makes a Curve Part: a guide line you can draw on or over the surface, move its points, Resample, and "
        "then turn into a tube with Tube from curve.",
        "tube_new");
    add("tube.from_curve", "Tube from curve",
        [this] { runCommand("tube_from_curve", {{"keep_curve", tubeKeepCurve_}}); tubeClearSelection(); },
        [this] { return tubeActive() && doc_.mesh.tube.curve; }, nullptr,
        "Make the active Curve Part a tube, with the Shape, Ends and modifiers set here. Undo brings the curve back.",
        "tube_from_curve");
    const auto selected = [this] { return tubeSelection() >= 0; };
    add("tube.sharp", "Sharp corner",
        [this] { tubeSetCorner(tubeSelectedPoints(), -1); },
        [this] {
            const std::vector<int> sel = tubeSelectedPoints();
            const size_t n = doc_.mesh.tube.points.size();
            return std::any_of(sel.begin(), sel.end(), [&](int i) { return i > 0 && size_t(i) + 1 < n; }); // (an end is no corner)
        },
        [this] { return tubeSelectionSharp(); },
        "Make the selected points corners: the curve is smooth up to a Sharp point, then turns sharply, and the tube is mitred "
        "there with no pinch. Click again for Smooth. Square dots are sharp, round dots smooth. Also in the right-click menu "
        "on a point.",
        "tube_corner", "Shift+K");
    add("tube.auto_handles", "Auto handles",
        [this] {
            Args a{{"auto", true}};
            if (const std::vector<int> sel = tubeSelectedPoints(); !sel.empty()) a["indices"] = indicesText(sel);
            runCommand("tube_handle", a);
        },
        [this] {
            if (!tubeActive()) return false;
            const std::vector<int> sel = tubeSelectedPoints();
            const std::vector<TubePoint>& p = doc_.mesh.tube.points;
            for (size_t i = 0; i < p.size(); ++i)
                if (p[i].handles && (sel.empty() || std::binary_search(sel.begin(), sel.end(), int(i)))) return true;
            return false;
        },
        nullptr,
        "Give the selected points (all with none selected) the smooth curve's own handles again, undoing handles you dragged "
        "or a Resample set. Select a point of a Smooth curve to see its two handles; drag one to bend the curve.",
        "tube_handle");
    add("tube.delete_point", "Delete Point",
        [this] {
            const std::vector<int> sel = tubeSelectedPoints();
            if (sel.size() > 1) runCommand("tube_delete_point", {{"indices", indicesText(sel)}});
            else if (const int i = tubeSelection(); i >= 0) runCommand("tube_delete_point", {{"index", double(i)}});
            tubeClearSelection();
        },
        selected, nullptr, "Delete the selected points (orange; Shift+click selects several). Alt+click a point does the same.",
        "tube_delete_point");
    add("tube.insert_point", "Insert Point",
        [this] {
            const int i = tubeSelection();
            if (i < 0) return;
            const int at = size_t(i) + 1 < doc_.mesh.tube.points.size() ? i : i - 1;
            if (at >= 0) runCommand("tube_insert_point", {{"index", double(at)}});
            tubeClearSelection();
            tubeSelected_ = at + 1;
        },
        selected, nullptr, "Add a point halfway between the selected point and the next one.", "tube_insert_point");
    add("tube.simplify", "Simplify",
        [this] {
            runCommand("tube_simplify");
            tubeClearSelection();
        },
        [this] { return tubeActive() && doc_.mesh.tube.points.size() > 2; }, nullptr,
        "Fewer points: takes out about a third of them, the ones the curve needs least (the ends stay). Press again "
        "for fewer still; undo brings them back.",
        "tube_simplify");
    add("tube.fit", "Fit Smooth",
        [this] {
            runCommand("tube_fit");
            tubeClearSelection();
        },
        [this] { return tubeActive() && doc_.mesh.tube.points.size() > 2; }, nullptr,
        "A smooth curve with as few points as it needs: keeps the fewest points that stay within half a radius of the line "
        "now. A polyline of many points (from edges, or clicked point by point) becomes a smooth curve that is easy to "
        "edit. Undo brings the points back.",
        "tube_fit");
    add("tube.push_curve", "Push along curve",
        [this] {
            const bool on = !curvePushMode_;
            if (on) leaveDrawModes();
            curvePushMode_ = on;
            status_ = on ? "Push along curve: drag up on the model to pull out, down to push in; Esc stops" : "Push along curve off";
        },
        [this] { return curvePushMode_ || curveBrushPicked() >= 0; }, [this] { return curvePushMode_; },
        "Drag on the model and the surface along the whole curve moves as one piece: up pulls it out, down pushes it in. "
        "Width and Taper ends shape it. Press again or Esc to stop.");
    add("tube.push_normal", "Surface normal", [this] { curvePushScreen_ = false; }, nullptr, [this] { return !curvePushScreen_; },
        "Push along curve moves out from the surface (drag up) or into it (drag down).");
    add("tube.push_screen", "Screen plane", [this] { curvePushScreen_ = true; }, nullptr, [this] { return curvePushScreen_; },
        "Push along curve follows the drag, in the plane of the screen.");
    add("tube.bake", "Bake",
        [this] {
            runCommand("tube_bake", {{"uniform", tubeBakeUniform_}, {"keep_curve", tubeKeepCurve_}});
            tubeClearSelection();
        },
        [this] { return tubeActive() && !doc_.mesh.tube.curve; }, nullptr,
        "Make the active Tube Part a plain mesh to sculpt. Its points can't be edited after this (undo brings them "
        "back).",
        "tube_bake");
    add("tube.edit_curve", "Edit curve",
        [this] { runCommand("tube_edit_curve"); tubeClearSelection(); },
        [this] { return doc_.mesh.tubeSource.active(); }, nullptr,
        "Show the curve this tube was made from (kept hidden in the Curves folder) and select it. Move, add or resize its points or "
        "change its Shape, and the tube is swept again from it. A tube you sculpted is swept again too.",
        "tube_edit_curve");
    add("tube.edit_curve_done", "Back to the tube",
        [this] { runCommand("tube_edit_curve_done"); tubeClearSelection(); },
        [this] { return keptCurveActive(); }, nullptr,
        "Hide the kept curve again and select its tube.",
        "tube_edit_curve_done");
    add("tube.bake_quads", "Bake low-poly quads",
        [this] {
            runCommand("tube_bake", {{"low_poly", true}, {"rings", double(tubeQuadRings_)}, {"segments", double(tubeQuadSegments_)}});
            tubeClearSelection();
        },
        [this] { return tubeActive() && !doc_.mesh.tube.curve; }, nullptr,
        "Make the active Tube Part a coarse mesh of pure quads you choose the size of: Rings bands along the curve of Segments quads "
        "round it, one Face group per band, so you can move it with the gizmo or sculpt it. Undo brings the tube back.",
        "tube_bake");
}

// Draw Tube, Append > Insert and Edges mode take every left drag or click in the view, so picking a brush or a tool,
// or Esc, leaves them
// (GABO on Discord: "after entering the append mode or tube I cant use the other tools anymore").
std::string App::leaveDrawModes() {
    std::string left;
    if (tubeDraw_) {
        tubeDraw_ = false;
        tubeFinishLine(nullptr);
        left = "Draw Tube";
    }
    if (curvePushMode_) {
        curvePushMode_ = false;
        left += left.empty() ? "Push along curve" : " and Push along curve";
    }
    if (!insertType_.empty()) {
        stopInsert();
        left += left.empty() ? "Insert" : " and Insert";
    }
    if (edgesMode_) { // Tool > Geometry > Edges takes left clicks to select edges (PanelEdges.cpp)
        edgesMode_ = false;
        left += left.empty() ? "Edges mode" : " and Edges mode";
    }
    if (loopPick_ != LoopPick::Off) { // Hide / Show edge loop takes clicks on edges (PanelFaceGroups.cpp)
        loopPick_ = LoopPick::Off;
        left += left.empty() ? "Edge loop pick" : " and Edge loop pick";
    }
    if (facePlacing_) { // Facial Shapes > Place Landmarks takes clicks on the model (PanelFace.cpp)
        facePlacing_ = false;
        left += left.empty() ? "Place Landmarks" : " and Place Landmarks";
    }
    if (gradient_.armed) { // Color > Line Gradient takes drags on the model; a placed gradient is kept as painted
        endGradientEdit();
        gradient_.armed = false;
        left += left.empty() ? "Line Gradient" : " and Line Gradient";
    }
    if (capture_.armed && drag_ != Drag::Capture) { // Brush > Capture from view waits for a square dragged on the model
        capture_.armed = false;
        left += left.empty() ? "Capture from view" : " and Capture from view";
    }
    if (eyedropperArmed_) { // Color > Eyedropper waits for a press on the model; another brush or tool picked cancels it
        eyedropperArmed_ = false;
        left += left.empty() ? "Eyedropper" : " and Eyedropper";
    }
    if (flying_) { // Fly navigation (FlyNav.cpp): a brush, a tool or a mode picked lands it
        setFly(false);
        left += left.empty() ? "Fly" : " and Fly";
    }
    const int back = tubeReturnPart_;
    tubeReturnPart_ = -1;
    if (tubeActive() && back >= 0 && back < doc_.partCount() && back != doc_.activePart &&
        doc_.partMesh(back).tube.empty()) { // a Tube Part isn't sculpted: back to the Part before it
        runCommand("part_select", {{"index", double(back)}});
        partSelected("leaving Tube");
        if (left.empty()) left = "the Tube Part";
    }
    // A Forge Sphere Part isn't sculpted either (until Make Mesh): back to the Part that was active before New Forge Sphere.
    const int fromSpheres = forgesphereReturnPart_;
    forgesphereReturnPart_ = -1;
    if (forgesphereActive() && fromSpheres >= 0 && fromSpheres < doc_.partCount() && fromSpheres != doc_.activePart &&
        doc_.partMesh(fromSpheres).forgespheres.empty() && doc_.partMesh(fromSpheres).tube.empty()) {
        runCommand("part_select", {{"index", double(fromSpheres)}});
        partSelected("leaving Forge Spheres");
        left += left.empty() ? "the Forge Sphere Part" : " and the Forge Sphere Part";
    }
    return left;
}

std::string App::leaveDrawModesStatus() {
    std::string left = leaveDrawModes();
    if (!left.empty()) status_ = "Left " + left + ": brushes sculpt again";
    return left;
}

// The active Part is a kept curve (hidden source of a tube) that Edit curve brought up.
bool App::keptCurveActive() const { return doc_.mesh.tube.curve && tubeSourceTubeOf(doc_, doc_.activePart) >= 0; }

// Edit curve (on a tube made from a kept curve) and Back to the tube (on the kept curve): shown at the top, so they are
// found without looking through the panel.
void App::drawKeptCurveControls(float full) {
    if (doc_.mesh.tubeSource.active()) {
        const int k = doc_.partIndex(doc_.mesh.tubeSource.curve);
        tray::GroupLabel(*this, "Kept curve");
        ui::ActionButton(*this, "tube.edit_curve", ImVec2(full, 0));
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextDisabled("%s", k >= 0 ? doc_.parts[size_t(k)].name.c_str() : tr("The kept curve is gone."));
        ImGui::PopTextWrapPos();
    } else if (keptCurveActive()) {
        tray::GroupLabel(*this, "Editing the kept curve");
        ui::ActionButton(*this, "tube.edit_curve_done", ImVec2(full, 0));
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextDisabled("%s", tr("The tube follows while you move, add or resize points or change the Shape."));
        ImGui::PopTextWrapPos();
    }
}

void App::drawTubeContents() {
    const ImGuiStyle& style = ImGui::GetStyle();
    const float full = ImGui::GetContentRegionAvail().x;
    ui::ActionButton(*this, "tube.draw", ImVec2(full, 0));
    ImGui::AlignTextToFramePadding();
    ImGui::TextDisabled("%s", tr("Draw"));
    ImGui::SameLine();
    ui::Segmented(*this, {"tube.style_freehand", "tube.style_points"});
    if (tubePoints_) ui::ActionButton(*this, "tube.lock_view", ImVec2(full, 0));
    drawKeptCurveControls(full);
    if (tubeDraw_ && tubePoints_ && tubePolyPart_ != 0) ui::ActionButton(*this, "tube.next_line", ImVec2(full, 0));
    tray::GroupLabel(*this, "Stroke");
    ImGui::SetNextItemWidth(full);
    ui::SliderInside("##tubesize", &tubeSizePx_, 2.0f, 120.0f, tr("Size %.0f"));
    ui::HelpText("Size", nullptr, "How thick new tubes are, as a radius on screen at the depth you draw at.", kTubePath);
    ImGui::SetNextItemWidth(full);
    ui::SliderInside("##tubepressure", &tubePressure_, 0.0f, 1.0f, tr("Pressure %.2f"));
    ui::HelpText("Pressure", nullptr, "How much a light touch of the pen thins the tube. 0: the same thickness all along.",
                 kTubePath);
    ImGui::SetNextItemWidth(full);
    ui::SliderInside("##tubesmooth", &tubeSmoothing_, 0.0f, 1.0f, tr("Smoothing %.2f"));
    ui::HelpText("Smoothing", nullptr, "How much the stroke's wobble is smoothed out before the tube is made.", kTubePath);
    ImGui::SetNextItemWidth(full);
    ui::SliderInside("##tubespacing", &tubeSpacing_, kTubeSpacingMin, kTubeSpacingMax, tr("Point spacing %.2f"),
                     ImGuiSliderFlags_Logarithmic);
    ui::HelpText("Point spacing", nullptr,
                 "How far apart a drawn tube's points are, in tube radii: higher gives fewer points, easier to edit; "
                 "lower follows the stroke more closely.",
                 kTubePath);
    ImGui::AlignTextToFramePadding();
    ImGui::TextDisabled("%s", tr("Depth"));
    ImGui::SameLine();
    ui::Segmented(*this, {"tube.depth_surface", "tube.depth_pivot", "tube.depth_fixed"});
    if (tubeDepth_ == TubeDepth::Fixed) {
        const float far = std::max(10.0f * glm::distance(camera_.position(), camera_.target), 1.0f);
        ImGui::SetNextItemWidth(full);
        ui::SliderInside("##tubedepth", &tubeFixedDepth_, 0.0f, far, tr("Distance %.2f"));
    }
    ui::ActionButton(*this, "tube.snap", ImVec2(full, 0));
    ui::ActionButton(*this, "tube.ring", ImVec2(full, 0));
    drawTubeShapeControls(full);
    ImGui::AlignTextToFramePadding();
    ImGui::TextDisabled("%s", tr("Ends"));
    ImGui::SameLine();
    ui::Segmented(*this, {"tube.caps_round", "tube.caps_flat"});
    ImGui::AlignTextToFramePadding();
    ImGui::TextDisabled("%s", tr("Result"));
    ImGui::SameLine();
    ui::Segmented(*this, {"tube.new_part", "tube.merge", "tube.subtract", "tube.curve"});
    ImGui::AlignTextToFramePadding();
    ImGui::TextDisabled("%s", tr("Line"));
    ImGui::SameLine();
    ui::Segmented(*this, {"tube.line_smooth", "tube.line_straight"});
    if (!tubeActive()) drawCurveBrushControls(full);
    if (!tubeActive()) {
        const Part& me = doc_.activePartInfo();
        int result = me.repeat.curve ? doc_.activePart : -1; // the Repeat result this Part is, or is the source of
        for (int i = 0; i < doc_.partCount() && result < 0; ++i)
            if (doc_.parts[size_t(i)].repeat.curve && doc_.parts[size_t(i)].repeat.source == me.id) result = i;
        const int curve = result >= 0 ? doc_.partIndex(doc_.parts[size_t(result)].repeat.curve) : -1;
        const int source = result >= 0 ? doc_.partIndex(doc_.parts[size_t(result)].repeat.source) : -1;
        if (curve >= 0 && source >= 0) { // the three Parts are one click apart
            tray::GroupLabel(*this, "Repeat along curve");
            ImGui::PushTextWrapPos(0.0f);
            ImGui::TextDisabled(tr("%s is repeated along %s as %s. This Part is the %s: edit the curve or the source, the result follows."),
                                doc_.parts[size_t(source)].name.c_str(), doc_.parts[size_t(curve)].name.c_str(),
                                doc_.parts[size_t(result)].name.c_str(), result == doc_.activePart ? tr("result") : tr("source"));
            ImGui::PopTextWrapPos();
            const float half = (full - style.ItemSpacing.x) * 0.5f;
            if (ImGui::Button(tr("Edit the curve"), ImVec2(half, 0))) tubeSelectPart(doc_.parts[size_t(curve)].id, "repeat curve");
            ImGui::SameLine();
            ImGui::BeginDisabled(source == doc_.activePart);
            if (ImGui::Button(tr("Edit the source"), ImVec2(-1, 0))) tubeSelectPart(doc_.parts[size_t(source)].id, "repeat source");
            ImGui::EndDisabled();
            ImGui::BeginDisabled(result == doc_.activePart);
            if (ImGui::Button(tr("Select the result"), ImVec2(full, 0))) tubeSelectPart(doc_.parts[size_t(result)].id, "repeat result");
            ImGui::EndDisabled();
        }
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextDisabled("%s", tr("Select a Tube Part to edit its points."));
        ImGui::PopTextWrapPos();
        return;
    }
    tray::GroupLabel(*this, "Edit");
    const TubeShape& t = doc_.mesh.tube;
    ImGui::TextDisabled(tr("%d points"), int(t.points.size()));
    const std::vector<int> selectedPoints = tubeSelectedPoints();
    if (selectedPoints.size() > 1) {
        ImGui::SameLine();
        ImGui::TextDisabled(tr("(%d selected)"), int(selectedPoints.size()));
    } else if (const int sel = tubeSelection(); sel >= 0) {
        ImGui::SameLine();
        ImGui::TextDisabled(tr("(point %d selected)"), sel);
        // (applied as one undo step when the slider is let go)
        const float stored = t.points[size_t(sel)].radius;
        float r = tubeRadiusEdit_ > 0.0f && tubeRadiusEditPoint_ == sel ? tubeRadiusEdit_ : stored;
        ImGui::SetNextItemWidth(full);
        if (ui::SliderInside("##tubepointr", &r, 0.0f, 4.0f * stored, tr("Radius %.4g")) && r > 0.0f) {
            tubeRadiusEdit_ = r;
            tubeRadiusEditPoint_ = sel;
        }
        if (ImGui::IsItemDeactivatedAfterEdit() && tubeRadiusEdit_ > 0.0f) {
            runCommand("tube_set_point", {{"index", double(sel)}, {"radius", double(tubeRadiusEdit_)}});
            tubeRadiusEdit_ = -1.0f;
        }
    }
    {   // Selecting points: all, wider, narrower (a loop with Ctrl+Shift+drag)
        const float third = (full - 2.0f * style.ItemSpacing.x) / 3.0f;
        ui::ActionButton(*this, "tube.select_all", ImVec2(third, 0));
        ImGui::SameLine();
        ui::ActionButton(*this, "tube.select_grow", ImVec2(third, 0));
        ImGui::SameLine();
        ui::ActionButton(*this, "tube.select_shrink", ImVec2(-1, 0));
    }
    if (selectedPoints.size() != 1) { // Thickness: the selected points' radii (all of them with none selected), as one factor
        const bool all = selectedPoints.empty();
        float k = tubeThickEdit_ > 0.0f ? tubeThickEdit_ : 1.0f;
        ImGui::SetNextItemWidth(full);
        // A drag field, not a slider: a click or the typing double-click must not jump to the value under the pointer
        // (a slider would scale the tube at once); a typed value stays in range.
        if (ImGui::DragFloat("##tubethickall", &k, 0.01f, 0.1f, 4.0f, all ? tr("Thickness of all x%.2f") : tr("Thickness of selected x%.2f"),
                             ImGuiSliderFlags_Logarithmic | ImGuiSliderFlags_AlwaysClamp)) {
            tubeThickEdit_ = k;
            if (!tubeLookEditing_ && tubeMatchesMesh(doc_.mesh)) {
                tubeLookBefore_ = doc_.mesh;
                tubeLookEditing_ = true;
            }
            if (tubeLookEditing_) { // (the sweep as it will be, coarse while the slider is held)
                TubeShape s = tubeLookBefore_.tube;
                const std::vector<int> which = all ? std::vector<int>() : selectedPoints;
                for (size_t i = 0; i < s.points.size(); ++i)
                    if (all || std::binary_search(which.begin(), which.end(), int(i))) s.points[i].radius = std::max(s.points[i].radius * k, 1e-5f);
                if (tubeValidate(s).empty()) {
                    Mesh m = tubeMesh(s, kTubePreviewTriangles);
                    if (m.triangleCount() > 0) {
                        doc_.mesh = std::move(m);
                        doc_.mesh.topologyDirty = true;
                        doc_.bvhDirty = true;
                    }
                }
            }
        }
        if (ImGui::IsItemDeactivated() && tubeThickEdit_ > 0.0f) {
            const float factor = tubeThickEdit_;
            tubeThickEdit_ = -1.0f;
            if (tubeLookEditing_) {
                doc_.mesh = std::move(tubeLookBefore_);
                tubeLookBefore_ = {};
                tubeLookEditing_ = false;
                doc_.mesh.topologyDirty = true;
                doc_.bvhDirty = true;
            }
            if (std::abs(factor - 1.0f) > 1e-4f) {
                Args a{{"radius_scale", double(factor)}};
                if (!all) a["indices"] = indicesText(selectedPoints);
                runCommand("tube_set_point", a);
            }
        }
        ui::HelpText("Thickness", nullptr,
                     "Scales the radius of the selected points by one factor (every point when none is selected), so the differences "
                     "between them stay. Shift+click or Ctrl+Shift+drag a loop selects several.",
                     kTubePath);
        {   // Set: the same exact radius for the selected points (every point when none is selected), typed or dragged
            float mean = 0.0f;
            size_t n = 0;
            for (size_t i = 0; i < t.points.size(); ++i)
                if (all || std::binary_search(selectedPoints.begin(), selectedPoints.end(), int(i))) mean += t.points[i].radius, ++n;
            mean = n ? mean / float(n) : 0.1f;
            float v = tubeSetEdit_ > 0.0f ? tubeSetEdit_ : mean;
            ImGui::SetNextItemWidth(full);
            if (ImGui::DragFloat("##tubesetradius", &v, std::max(mean * 0.01f, 1e-5f), 1e-4f, 1e4f,
                                 all ? tr("Set radius of all %.4g") : tr("Set radius of selected %.4g"), ImGuiSliderFlags_AlwaysClamp)) {
                tubeSetEdit_ = v;
                if (!tubeLookEditing_ && tubeMatchesMesh(doc_.mesh)) {
                    tubeLookBefore_ = doc_.mesh;
                    tubeLookEditing_ = true;
                }
                if (tubeLookEditing_) { // (the sweep as it will be, coarse while the field is dragged)
                    TubeShape sh = tubeLookBefore_.tube;
                    for (size_t i = 0; i < sh.points.size(); ++i)
                        if (all || std::binary_search(selectedPoints.begin(), selectedPoints.end(), int(i))) sh.points[i].radius = std::max(v, 1e-5f);
                    if (tubeValidate(sh).empty()) {
                        Mesh m = tubeMesh(sh, kTubePreviewTriangles);
                        if (m.triangleCount() > 0) {
                            doc_.mesh = std::move(m);
                            doc_.mesh.topologyDirty = true;
                            doc_.bvhDirty = true;
                        }
                    }
                }
            }
            if (ImGui::IsItemDeactivated() && tubeSetEdit_ > 0.0f) {
                const float radius = tubeSetEdit_;
                tubeSetEdit_ = -1.0f;
                if (tubeLookEditing_) {
                    doc_.mesh = std::move(tubeLookBefore_);
                    tubeLookBefore_ = {};
                    tubeLookEditing_ = false;
                    doc_.mesh.topologyDirty = true;
                    doc_.bvhDirty = true;
                }
                Args a{{"radius", double(radius)}};
                if (!all) a["indices"] = indicesText(selectedPoints);
                runCommand("tube_set_point", a);
            }
            ui::HelpText("Set radius", nullptr,
                         "Gives the selected points (every point when none is selected) exactly this radius, in scene units: drag it, or "
                         "double-click and type a value. Thickness above scales instead.",
                         kTubePath);
        }
    }
    {   // Resample: exactly this many evenly spaced points along the curve, dragged or typed (one undo step when let go)
        float n = tubeResampleEdit_ > 0.0f ? tubeResampleEdit_ : float(t.points.size());
        const float box = ImGui::CalcTextSize("0000").x + 2.0f * style.FramePadding.x;
        bool commit = false;
        ImGui::SetNextItemWidth(full - box - style.ItemSpacing.x);
        if (ui::SliderInside("##tuberesample", &n, 2.0f, 400.0f, tr("Resample %.0f points"), ImGuiSliderFlags_Logarithmic))
            tubeResampleEdit_ = std::round(n);
        commit |= ImGui::IsItemDeactivated();
        ImGui::SameLine();
        ImGui::SetNextItemWidth(box);
        int typed = int(std::lround(n));
        if (ImGui::InputInt("##tuberesamplecount", &typed, 0, 0))
            tubeResampleEdit_ = float(std::clamp(typed, 0, int(kTubeMaxPoints)));
        commit |= ImGui::IsItemDeactivatedAfterEdit();
        if (commit && tubeResampleEdit_ > 0.0f) {
            const float want = std::max(tubeResampleEdit_, 2.0f);
            tubeResampleEdit_ = -1.0f;
            if (size_t(want) != t.points.size()) {
                runCommand("tube_resample", {{"count", double(want)}});
                tubeSelected_ = -1;
            }
        }
        ui::HelpText("Resample", nullptr,
                     "Replace the curve's points with exactly this many, evenly spaced along it (the ends stay): drag the slider "
                     "or type the number. A smooth curve keeps its shape (the new points get handles where needed).",
                     kTubePath);
    }
    if (t.curve) {
        ui::ActionButton(*this, "tube.from_curve", ImVec2(full, 0));
        drawKeepCurveCheckbox("##tube_keep_curve_curve"); // (its own id: the button above may turn the curve into a tube this very frame, and Bake's checkbox follows)
    }
    const float half = (full - style.ItemSpacing.x) * 0.5f;
    ui::ActionButton(*this, "tube.sharp", ImVec2(half, 0));
    ImGui::SameLine();
    ui::ActionButton(*this, "tube.auto_handles", ImVec2(-1, 0));
    ui::ActionButton(*this, "tube.delete_point", ImVec2(half, 0));
    ImGui::SameLine();
    ui::ActionButton(*this, "tube.insert_point", ImVec2(-1, 0));
    ui::ActionButton(*this, "tube.simplify", ImVec2(half, 0));
    ImGui::SameLine();
    ui::ActionButton(*this, "tube.fit", ImVec2(-1, 0));
    ui::ActionButton(*this, "tube.snap_points", ImVec2(full, 0));
    ui::ActionButton(*this, "tube.keep_snapped", ImVec2(full, 0));
    ui::ActionButton(*this, "tube.cut", ImVec2(full, 0));
    if (!t.curve && doc_.activePartInfo().boolean == PartBoolean::Subtract && boolPreview_ && boolPreview_->shown.mesh && boolPreview_->shown.voxel) {
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextColored(theme::danger, "%s", tr("The cut is approximate: the Boolean fell back to voxels. A tube that folds over itself at a tight bend (or a Part that isn't closed) does this: move the tube's points apart or make it thinner there."));
        ImGui::PopTextWrapPos();
    }
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextDisabled("%s", tr("Shift+click dots to select several; Move, Scale and Rotate (W, E, R) work on them."));
    ImGui::PopTextWrapPos();
    {   // Repeat along curve: copies of another Part, end to end along this curve, as a new Part
        tray::GroupLabel(*this, "Repeat a Part along the curve");
        if (tubeRepeatPart_ != 0 && doc_.partIndex(tubeRepeatPart_) < 0) tubeRepeatPart_ = 0;
        if (tubeRepeatPart_ == 0) // a Repeat Part already follows this curve: its piece is the one shown
            for (const Part& p : doc_.parts)
                if (p.repeat.curve == doc_.activePartInfo().id) tubeRepeatPart_ = p.repeat.source;
        const int picked = tubeRepeatPart_ ? doc_.partIndex(tubeRepeatPart_) : -1;
        ImGui::SetNextItemWidth(full);
        if (ImGui::BeginCombo("##tuberepeatpart", picked >= 0 ? doc_.parts[size_t(picked)].name.c_str() : tr("Pick a Part..."))) {
            for (int i = 0; i < int(doc_.parts.size()); ++i) {
                if (i == doc_.activePart) continue;
                if (ImGui::Selectable((doc_.parts[size_t(i)].name + "##rp" + std::to_string(i)).c_str(), i == picked))
                    tubeRepeatPart_ = doc_.parts[size_t(i)].id;
            }
            ImGui::EndCombo();
        }
        ui::HelpText("Part to repeat", nullptr,
                     "The Part whose copies are laid along the curve: a chain link, a bead, a scale. Its longest side "
                     "follows the curve.",
                     kTubePath);
        ImGui::BeginDisabled(picked < 0);
        if (ImGui::Button(tr("Edit the source Part"), ImVec2(full, 0))) tubeSelectPart(tubeRepeatPart_, "repeat source");
        ImGui::EndDisabled();
        ui::HelpText("Edit the source Part", nullptr,
                     "Select the Part being repeated so you can sculpt it. The copies along the curve follow the source while "
                     "you edit it; come back to the curve from the source's Tube panel.",
                     kTubePath);
        // A Repeat Part already made from this curve and piece keeps following it: the sliders retune it as they move.
        int following = -1;
        for (int i = 0; i < doc_.partCount() && picked >= 0; ++i)
            if (doc_.parts[size_t(i)].repeat.curve == doc_.activePartInfo().id && doc_.parts[size_t(i)].repeat.source == tubeRepeatPart_) following = i;
        if (following >= 0) tubeRepeatSpec_ = doc_.parts[size_t(following)].repeat.spec;
        RepeatSpec spec = tubeRepeatSpec_;
        ImGui::SetNextItemWidth(full);
        ui::SliderInside("##tuberepeatspacing", &spec.spacing, kRepeatSpacingMin, 2.0f, tr("Spacing %.2f"));
        ui::HelpText("Repeat spacing", nullptr,
                     "How far apart the copies are, in lengths of the Part: 1 is end to end, less overlaps them like chain links.",
                     kTubePath);
        ImGui::SetNextItemWidth(full);
        ui::SliderInside("##tuberepeatturn", &spec.turn, -180.0f, 180.0f, tr("Turn %.0f\xc2\xb0"));
        ui::HelpText("Repeat turn", nullptr,
                     "How many degrees each copy is turned about the curve more than the one before: positive is clockwise looking along the curve, negative the other way. 90 makes chain links alternate.",
                     kTubePath);
        ImGui::SetNextItemWidth(full);
        ui::SliderInside("##tuberepeattwist", &spec.twist, -720.0f, 720.0f, tr("Twist along %.0f\xc2\xb0"));
        ui::HelpText("Repeat twist", nullptr,
                     "How many degrees the copies have turned in all from the start to the end of the curve, however many there are (positive is clockwise looking along the curve). Turn is per copy; this is the total.",
                     kTubePath);
        {   // Rotate X / Y / Z: every copy about its own axes, fixed or ramping from the start to the end of the curve
            static const char* const axisName[3] = {"X", "Y", "Z"};
            static const char* const axisHelp[3] = {
                "Rotates every copy this many degrees about its own X axis, along the curve (the same for all; Turn adds up per copy).",
                "Rotates every copy this many degrees about its own Y axis, across the curve (tilts a piece up or down at its ends).",
                "Rotates every copy this many degrees about its own Z axis, across the curve (swings a piece sideways)."};
            for (int i = 0; i < 3; ++i) {
                ImGui::SetNextItemWidth(full);
                const std::string id = std::string("##tuberepeatrot") + axisName[i];
                char label[96];
                std::snprintf(label, sizeof label, spec.vary ? tr("Rotate %s at start") : tr("Rotate %s"), axisName[i]);
                std::strncat(label, " %.0f\xc2\xb0", sizeof label - std::strlen(label) - 1);
                ui::SliderInside(id.c_str(), &spec.rot[i], -180.0f, 180.0f, label);
                ui::HelpText((std::string("Repeat rotate ") + axisName[i]).c_str(), nullptr, axisHelp[i], kTubePath);
            }
            ui::Checkbox(tr("Vary along curve##tube_repeat_vary"), &spec.vary);
            ui::HelpText("Repeat vary along curve", nullptr,
                         "The rotation ramps from the start values to End X, Y and Z at the end of the curve, instead of staying the same on every copy.",
                         kTubePath);
            if (spec.vary)
                for (int i = 0; i < 3; ++i) {
                    ImGui::SetNextItemWidth(full);
                    const std::string id = std::string("##tuberepeatrotend") + axisName[i];
                    char label[96];
                    std::snprintf(label, sizeof label, tr("Rotate %s at end"), axisName[i]);
                    std::strncat(label, " %.0f\xc2\xb0", sizeof label - std::strlen(label) - 1);
                    ui::SliderInside(id.c_str(), &spec.rotEnd[i], -180.0f, 180.0f, label);
                    ui::HelpText((std::string("Repeat rotate end ") + axisName[i]).c_str(), nullptr,
                                 "The rotation of the last copy about this axis: the copies between ramp smoothly from the start value.", kTubePath);
                }
        }
        ImGui::SetNextItemWidth(full);
        ui::SliderInside("##tuberepeatscale", &spec.scale, 0.01f, 4.0f, tr("Size %.2f"), ImGuiSliderFlags_Logarithmic); // (a small Part: drag down to 0.01; typing allows up to 100)
        ui::HelpText("Repeat size", nullptr, "The size of the copies, 1 is the Part as it is.", kTubePath);
        ImGui::SetNextItemWidth(full);
        ui::SliderInside("##tuberepeatend", &spec.endScale, 0.01f, 4.0f, tr("Size at the end %.2f"), ImGuiSliderFlags_Logarithmic);
        ui::HelpText("Repeat size at the end", nullptr,
                     "The size at the end of the curve as a multiple of the size at its start: below 1 tapers the copies, above 1 grows them.",
                     kTubePath);
        ui::Checkbox(tr("Follow thickness##tube_repeat_radius"), &spec.followRadius);
        ui::HelpText("Repeat follow thickness", nullptr,
                     "Sizes the copies with the curve's point radii too (relative to their average), so a thicker stretch of the curve gets bigger copies.",
                     kTubePath);
        ImGui::SetNextItemWidth(full);
        ui::SliderInside("##tuberepeatsurface", &spec.surface, 0.0f, 1.0f, tr("Stand on surface %.2f"));
        ui::HelpText("Repeat stand on surface", nullptr,
                     "Leans the thinnest side of each copy to the surface under it: 1 lies stitches flat and stands rivets up. Put the curve on the surface first (Snap points to surface).",
                     kTubePath);
        tubeRepeatSpec_ = spec;
        if (following >= 0) {
            if (!(spec == doc_.parts[size_t(following)].repeat.spec)) runCommand("tube_repeat_set", {{"part", std::to_string(following)}, {"spacing", double(spec.spacing)}, {"turn", double(spec.turn)}, {"twist", double(spec.twist)}, {"scale", double(spec.scale)}, {"end_scale", double(spec.endScale)}, {"follow_radius", spec.followRadius}, {"surface", double(spec.surface)}, {"rot_x", double(spec.rot[0])}, {"rot_y", double(spec.rot[1])}, {"rot_z", double(spec.rot[2])}, {"vary", spec.vary}, {"rot_end_x", double(spec.rotEnd[0])}, {"rot_end_y", double(spec.rotEnd[1])}, {"rot_end_z", double(spec.rotEnd[2])}});
            ImGui::PushTextWrapPos(0.0f);
            ImGui::TextDisabled("%s", tr("This Part follows the curve while you edit it."));
            ImGui::PopTextWrapPos();
            if (ImGui::Button(tr("Select the result"), ImVec2(full, 0))) tubeSelectPart(doc_.parts[size_t(following)].id, "repeat result");
            if (ImGui::Button(tr("Stop following"), ImVec2(full, 0))) runCommand("tube_repeat_stop", {{"part", std::to_string(following)}});
        } else {
            ImGui::BeginDisabled(picked < 0);
            if (ImGui::Button(tr("Repeat along curve"), ImVec2(full, 0)))
                runCommand("tube_repeat", {{"part", std::to_string(picked)}, {"spacing", double(spec.spacing)}, {"turn", double(spec.turn)}, {"twist", double(spec.twist)}, {"scale", double(spec.scale)}, {"end_scale", double(spec.endScale)}, {"follow_radius", spec.followRadius}, {"surface", double(spec.surface)}, {"rot_x", double(spec.rot[0])}, {"rot_y", double(spec.rot[1])}, {"rot_z", double(spec.rot[2])}, {"vary", spec.vary}, {"rot_end_x", double(spec.rotEnd[0])}, {"rot_end_y", double(spec.rotEnd[1])}, {"rot_end_z", double(spec.rotEnd[2])}});
            ImGui::EndDisabled();
        }
    }
    drawBridgeControls(full);
    if (t.curve) return; // a curve is baked after Tube from curve
    ui::ActionButton(*this, "tube.bake", ImVec2(half, 0));
    ImGui::SameLine();
    ui::Checkbox(tr("Even edges##tube_bake_uniform"), &tubeBakeUniform_);
    ui::HelpText("Even edges", nullptr,
                 "Bake re-sweeps the tube in triangles of one size (good for dynamic topology) instead of keeping its quads.",
                 kTubePath);
    drawKeepCurveCheckbox("##tube_keep_curve_bake");
    tray::GroupLabel(*this, "Low-poly quads");
    ImGui::SetNextItemWidth(full);
    ui::SliderInside("##tubequadrings", &tubeQuadRings_, float(kTubeQuadRingsMin), 64.0f, tr("Rings %.0f"));
    tubeQuadRings_ = std::clamp(std::round(tubeQuadRings_), float(kTubeQuadRingsMin), float(kTubeQuadRingsMax));
    ui::HelpText("Low-poly rings", nullptr,
                 "How many bands of quads lie along the curve (the rings are evenly spaced by length). Each band gets its own Face group.",
                 kTubePath);
    ImGui::SetNextItemWidth(full);
    ui::SliderInside("##tubequadsegments", &tubeQuadSegments_, float(kTubeQuadSegmentsMin), float(kTubeQuadSegmentsMax), tr("Segments %.0f"));
    tubeQuadSegments_ = std::clamp(std::round(tubeQuadSegments_), float(kTubeQuadSegmentsMin), float(kTubeQuadSegmentsMax));
    ui::HelpText("Low-poly segments", nullptr, "How many quads go round the tube. Rings times Segments is the number of quads.", kTubePath);
    ui::ActionButton(*this, "tube.bake_quads", ImVec2(full, 0));
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextDisabled(tr("%.0f quads, ends open. Move them with the gizmo; undo brings the tube back."), tubeQuadRings_ * tubeQuadSegments_);
    ImGui::PopTextWrapPos();
}

void App::drawKeepCurveCheckbox(const char* id) {
    ui::Checkbox((std::string(tr("Keep curve")) + id).c_str(), &tubeKeepCurve_);
    ui::HelpText("Keep curve", nullptr,
                 "Leaves the curve hidden in the Curves folder when it becomes a tube (or when the tube is baked), so Edit curve can change its "
                 "points and Shape later and the tube follows. Off: the curve is gone, as before.",
                 kTubePath);
}

void App::pollBridgeStrips() {
    bridgeRefresh(doc_, tubeDrag_.point >= 0 || tubeGizmo_.on); // (while a curve point is dragged, Follow surface waits for the release)
    tubeSourceRefresh(doc_, tubeDrag_.point >= 0 || tubeGizmo_.on); // (a tube follows its kept curve; a coarser sweep while a point is dragged)
    if (!doc_.notice.empty() && (doc_.notice.rfind("Bridge", 0) == 0 || doc_.notice.rfind("Tube \"", 0) == 0)) { // (a strip let go of its curves: say so)
        status_ = doc_.takeNotice();
    }
}

// Bridge: a strip of quads between this curve and another, a new Part that follows both while either is edited.
void App::drawBridgeControls(float full) {
    tray::GroupLabel(*this, "Bridge to another curve");
    const uint32_t me = doc_.activePartInfo().id;
    auto isOtherCurve = [&](int i) { return !doc_.checkedOut(i) && !doc_.partMesh(i).tube.empty() && !doc_.partMesh(i).bridge.active(); };
    if (tubeBridgeCurve_ != 0 && (doc_.partIndex(tubeBridgeCurve_) < 0 || !isOtherCurve(doc_.partIndex(tubeBridgeCurve_)))) tubeBridgeCurve_ = 0;
    const int picked = tubeBridgeCurve_ ? doc_.partIndex(tubeBridgeCurve_) : -1;
    ImGui::SetNextItemWidth(full);
    if (ImGui::BeginCombo("##tubebridgecurve", picked >= 0 ? doc_.parts[size_t(picked)].name.c_str() : tr("Pick a curve..."))) {
        for (int i = 0; i < int(doc_.parts.size()); ++i) {
            if (!isOtherCurve(i)) continue;
            if (ImGui::Selectable((doc_.parts[size_t(i)].name + "##bc" + std::to_string(i)).c_str(), i == picked)) tubeBridgeCurve_ = doc_.parts[size_t(i)].id;
        }
        ImGui::EndCombo();
    }
    ui::HelpText("Curve to bridge to", nullptr,
                 "The second curve (a Curve or Tube Part: draw one with this tool, or make one with Curve from edges). The strip joins "
                 "the same fraction of each curve, on a surface or in space.",
                 kTubePath);
    ImGui::SetNextItemWidth(full);
    ui::SliderInside("##tubebridgerows", &tubeBridgeRows_, 1.0f, 32.0f, tr("Rows %.0f"));
    tubeBridgeRows_ = std::round(tubeBridgeRows_);
    ui::HelpText("Bridge rows", nullptr, "How many quads lie across the strip, from one curve to the other.", kTubePath);
    ImGui::SetNextItemWidth(full);
    ui::SliderInside("##tubebridgethickness", &tubeBridgeThickness_, 0.0f, 0.5f, tr("Thickness %.2f"));
    ui::HelpText("Bridge thickness", nullptr,
                 "0 leaves an open sheet. Above 0 the strip is a closed solid this thick, as a fraction of the strip's width.",
                 kTubePath);
    ui::Checkbox(tr("Follow surface##tube_bridge_surface"), &tubeBridgeSurface_);
    ui::HelpText("Bridge follow surface", nullptr,
                 "For curves drawn on a model: the rows between them lie on its surface instead of straight across.",
                 kTubePath);
    ImGui::BeginDisabled(picked < 0);
    if (ImGui::Button(tr("Bridge curves"), ImVec2(full, 0)))
        runCommand("curve_bridge", {{"curve_b", std::to_string(picked)}, {"rows", double(tubeBridgeRows_)}, {"thickness", double(tubeBridgeThickness_)},
                                    {"follow_surface", tubeBridgeSurface_}});
    ImGui::EndDisabled();
    ui::HelpText("Bridge curves", nullptr,
                 "Makes a Bridge Part between this curve and the other. It follows both curves while you move, add or resize their points, "
                 "until you sculpt it or press Bake.",
                 kTubePath);
    // The strips made from this curve: their sliders change them (one undo step when let go).
    for (int i = 0; i < int(doc_.parts.size()); ++i) {
        const BridgeSpec bs = doc_.partMesh(i).bridge; // (a copy: a command below may switch the active Part)
        if (!bs.active() || (bs.a != me && bs.b != me)) continue;
        if (doc_.checkedOut(i) && i != doc_.activePart) continue;
        ImGui::PushID(int(doc_.parts[size_t(i)].id));
        ImGui::TextUnformatted(doc_.parts[size_t(i)].name.c_str());
        ImGui::SameLine();
        if (ImGui::SmallButton(tr("Select strip"))) { // (undo and sculpting work on the active Part)
            runCommand("part_select", {{"index", double(i)}});
            ImGui::PopID();
            return;
        }
        BridgeEdit& e = tubeBridgeEdit_;
        const bool mine = e.part == doc_.parts[size_t(i)].id;
        float rows = mine ? e.rows : float(bs.rows), thick = mine ? e.thickness : bs.thickness;
        bool changed = false;
        ImGui::SetNextItemWidth(full);
        changed |= ui::SliderInside("##rows", &rows, 1.0f, 32.0f, tr("Rows %.0f"));
        const bool rowsDone = ImGui::IsItemDeactivatedAfterEdit();
        ImGui::SetNextItemWidth(full);
        changed |= ui::SliderInside("##thick", &thick, 0.0f, 0.5f, tr("Thickness %.2f"));
        const bool thickDone = ImGui::IsItemDeactivatedAfterEdit();
        if (changed) e = {doc_.parts[size_t(i)].id, std::round(rows), thick};
        if (rowsDone || thickDone) {
            runCommand("curve_bridge_set", {{"part", std::to_string(i)}, {"rows", double(std::round(rows))}, {"thickness", double(thick)}});
            e = {};
        }
        bool surface = bs.surface;
        if (ui::Checkbox(tr("Follow surface##strip_surface"), &surface))
            runCommand("curve_bridge_set", {{"part", std::to_string(i)}, {"follow_surface", surface}});
        const float half = (full - ImGui::GetStyle().ItemSpacing.x) * 0.5f;
        if (ImGui::Button(tr("Bake strip"), ImVec2(half, 0))) runCommand("curve_bridge_bake", {{"part", std::to_string(i)}});
        ImGui::SameLine();
        if (ImGui::Button(tr("Flip strip"), ImVec2(-1, 0)))
            runCommand("curve_bridge_set", {{"part", std::to_string(i)}, {"flip", !bs.flip}});
        ImGui::PopID();
    }
}

int App::curveBrushPicked() const {
    if (doc_.mesh.triangleCount() == 0 || !doc_.mesh.tube.empty() || !doc_.mesh.forgespheres.empty()) return -1;
    const int chosen = curveBrushPart_ ? doc_.partIndex(curveBrushPart_) : -1;
    if (chosen >= 0 && chosen != doc_.activePart && !doc_.partMesh(chosen).tube.empty()) return chosen;
    for (int i = doc_.partCount() - 1; i >= 0; --i)
        if (i != doc_.activePart && !doc_.partMesh(i).tube.empty()) return i; // (the newest)
    return -1;
}

bool App::curvePushDown(float x, float y) {
    RayHit hit;
    const int curve = curveBrushPicked();
    if (curve < 0 || solverBusy() || !pick(x, y, hit)) return false; // the background navigates
    curvePush_ = {};
    CurveBrushOptions& o = curvePush_.options;
    o.curve = curve;
    o.push = true;
    o.width = curvePushWidth_;
    o.taper = curvePushTaper_;
    o.screenPlane = curvePushScreen_;
    o.symmetry = symmetry_;
    std::string error;
    if (!curvePushField(doc_, o, curvePush_.field, error)) {
        status_ = error;
        return true;
    }
    curvePush_.base.reserve(curvePush_.field.verts.size());
    for (const uint32_t v : curvePush_.field.verts) curvePush_.base.push_back(doc_.mesh.positions[v]);
    const Part& me = doc_.activePartInfo();
    curvePush_.at = me.moved() ? glm::vec3(me.transform * glm::vec4(hit.position, 1.0f)) : hit.position;
    tubeDrag_ = {};
    tubeDrag_.pushing = true;
    tubeDrag_.x = x;
    tubeDrag_.y = y;
    drag_ = Drag::Tube;
    return true;
}

void App::curvePushDragTo(float x, float y) {
    CurveBrushOptions& o = curvePush_.options;
    const Part& me = doc_.activePartInfo();
    const float wpp = worldPerPixel(curvePush_.at);
    const float dx = (x - tubeDrag_.x) * wpp, up = (tubeDrag_.y - y) * wpp;
    const glm::mat3 linear = me.moved() ? glm::mat3(me.transform) : glm::mat3(1.0f);
    if (o.screenPlane) {
        const glm::mat4 view = camera_.view();
        const glm::vec3 right = glm::normalize(glm::vec3(view[0][0], view[1][0], view[2][0]));
        const glm::vec3 top = glm::normalize(glm::vec3(view[0][1], view[1][1], view[2][1]));
        o.drag = glm::inverse(linear) * (right * dx + top * up);
    } else {
        o.distance = up / std::max(glm::length(linear[0]), 1e-12f);
    }
    for (size_t i = 0; i < curvePush_.field.verts.size(); ++i)
        doc_.mesh.positions[curvePush_.field.verts[i]] = curvePush_.base[i] + curvePush_.field.offset(i, o);
    doc_.mesh.updateNormals(curvePush_.field.verts);
    tubeDrag_.changed = true;
    char text[96];
    std::snprintf(text, sizeof text, "%.4g", double(o.screenPlane ? glm::length(o.drag) : std::abs(o.distance)));
    status_ = std::string("Push along curve: ") + text + (o.screenPlane ? "" : o.distance < 0.0f ? " in" : " out") + "; Esc cancels";
}

void App::curvePushRestore() {
    for (size_t i = 0; i < curvePush_.base.size(); ++i) doc_.mesh.positions[curvePush_.field.verts[i]] = curvePush_.base[i];
    if (!curvePush_.base.empty()) doc_.mesh.updateNormals(curvePush_.field.verts);
}

// Brush along curve: the active brush along a Curve or Tube Part onto the active Part. Pressed again after the curve's
// points moved, the last stroke from it is put back first (core/CurveBrush.h).
void App::drawCurveBrushControls(float full) {
    std::vector<int> curves;
    for (int i = 0; i < doc_.partCount(); ++i)
        if (i != doc_.activePart && !doc_.partMesh(i).tube.empty()) curves.push_back(i);
    if (curves.empty() || doc_.mesh.triangleCount() == 0 || !doc_.mesh.forgespheres.empty()) return;
    tray::GroupLabel(*this, "Brush along curve");
    const int picked = curveBrushPicked();
    if (picked < 0) return;
    ImGui::SetNextItemWidth(full);
    if (ImGui::BeginCombo("##curvebrushpart", doc_.parts[size_t(picked)].name.c_str())) {
        for (const int i : curves)
            if (ImGui::Selectable((doc_.parts[size_t(i)].name + "##cb" + std::to_string(i)).c_str(), i == picked))
                curveBrushPart_ = doc_.parts[size_t(i)].id;
        ImGui::EndCombo();
    }
    ui::HelpText("Curve to follow", nullptr,
                 "The Curve or Tube Part the brush follows. Draw it on the model (Result > Curve), snap it to the surface "
                 "or take it from edges.",
                 kTubePath);
    ImGui::SetNextItemWidth(full);
    ui::SliderInside("##curvebrushwidth", curvePushMode_ ? &curvePushWidth_ : &curveBrushWidth_, 0.25f, curvePushMode_ ? 16.0f : 8.0f, tr("Width %.2f"), ImGuiSliderFlags_Logarithmic);
    ui::HelpText("Curve brush width", nullptr,
                 "How wide the brush is, in thicknesses of the curve: make a point thicker or thinner to widen or narrow "
                 "the stroke there.",
                 kTubePath);
    ImGui::SetNextItemWidth(full);
    ui::SliderInside("##curvebrushspacing", &curveBrushSpacing_, 0.0f, 4.0f,
                     curveBrushSpacing_ >= kCurveBrushSpacingMin ? tr("Spacing %.2f") : tr("Spacing: brush's own"));
    ui::HelpText("Curve brush spacing", nullptr,
                 "How far apart the stamps are, in brush radii. Left at the start, the brush's own spacing is used: "
                 "stamps overlap and blur into a line. 2 puts one stamp after another, edge to edge, so an alpha "
                 "repeats as a pattern.",
                 kTubePath);
    ui::Checkbox(tr("Whole stamps##curvebrush"), &curveBrushFit_);
    ui::HelpText("Whole stamps", nullptr,
                 "Spaces the stamps so a whole number of them covers the curve from end to end: the pattern starts and "
                 "ends clean, with the Spacing above rounded to what fits.",
                 kTubePath);
    ui::Checkbox(tr("Roll stroke##curvebrush"), &alphaOptions_.roll); // (the same switch as Stroke > Roll stroke)
    ui::HelpText("Roll stroke", nullptr,
                 "Lays the alpha along the curve as one unbroken strip, one whole alpha per stamp. Spacing is not used.",
                 kTubePath);
    ui::Checkbox(tr("Follow thickness##curvebrush"), &curveBrushFollow_);
    ui::HelpText("Follow thickness", nullptr,
                 "The brush presses as hard as the curve is thick there, so a tapered curve fades the stroke out.", kTubePath);
    ImGui::SameLine();
    ui::Checkbox(tr("Invert##curvebrush"), &curveBrushInvert_);
    ui::Checkbox(tr("Stroke follows curve##curvebrush"), &curveFollowEdits_);
    ui::HelpText("Stroke follows curve", nullptr,
                 "Move a point of the curve and, when you let go, its last stroke is made again along the new line (one "
                 "undo step with the move). Off: the stroke stays where it is.",
                 kTubePath);
    ui::Checkbox(tr("Hide curve after apply##curvebrush"), &curveHideAfterApply_);
    ui::HelpText("Hide curve after apply", nullptr,
                 "Up close, a curve whose stroke is on the surface isn't drawn, so it doesn't cover the stroke; zoomed "
                 "out it shows where the stroke runs. Selected, its points and line still show.",
                 kTubePath);
    const bool custom = doc_.activeBrush >= 0 && doc_.activeBrush < int(doc_.brushes.size());
    const std::string brushShown = custom ? doc_.brushes[size_t(doc_.activeBrush)].name : std::string(tr(brushLabel(brush_)));
    const bool again = curveBrushLinked(doc_, picked);
    char label[192];
    const char* format = tr("Apply %s along curve");
    if (again) format = tr("Apply %s again");
    std::snprintf(label, sizeof label, format, brushShown.c_str());
    std::strncat(label, "###curvebrush.apply", sizeof label - std::strlen(label) - 1);
    if (ImGui::Button(label, ImVec2(full, 0))) {
        Args a{{"curve", std::to_string(picked)}, {"width", double(curveBrushWidth_)}, {"strength", double(strength_)},
               {"follow_thickness", curveBrushFollow_}, {"invert", curveBrushInvert_}, {"fit", curveBrushFit_},
               // the alpha's own turn (Alpha palette): along the curve when Follow stroke direction is on, Angle, Angle jitter
               {"alpha_follow", alphaOptions_.followStroke}, {"alpha_angle", double(alphaOptions_.angle)},
               {"alpha_jitter", double(alphaOptions_.jitter)}, {"roll", alphaOptions_.roll}};
        if (curveBrushSpacing_ >= kCurveBrushSpacingMin) a["spacing"] = double(curveBrushSpacing_);
        if (!custom) a["brush"] = std::string(brushName(brush_));
        std::string axes;
        if (symmetry_.x) axes += 'x';
        if (symmetry_.y) axes += 'y';
        if (symmetry_.z) axes += 'z';
        if (!axes.empty()) a["symmetry"] = axes;
        runCommand("curve_stroke", a);
    }
    ui::HelpText("Apply along curve", nullptr,
                 "Sculpts with the current brush along the curve, on the surface under it. Move the curve's points and "
                 "press again: the last stroke from that curve is replaced by one along the new line.",
                 kTubePath);
    const bool pushing = curvePushMode_;
    if (pushing) ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_ButtonActive));
    if (ImGui::Button(pushing ? tr("Done pushing###curvebrush.push") : tr("Push along curve###curvebrush.push"), ImVec2(full, 0)))
        if (const Action* a = actions_.find("tube.push_curve"); a && a->run) a->run();
    if (pushing) ImGui::PopStyleColor();
    ui::HelpText("Push along curve", nullptr,
                 "Then drag on the model: the surface along the whole curve moves as one piece, up to pull out, down to push "
                 "in. Width sets how far it reaches. One undo step, and Stroke follows curve covers it too.",
                 kTubePath);
    if (curvePushMode_) {
        ui::Segmented(*this, {"tube.push_normal", "tube.push_screen"});
        ImGui::SetNextItemWidth(full);
        ui::SliderInside("##curvepushtaper", &curvePushTaper_, 0.0f, 1.0f, tr("Taper ends %.2f"));
        ui::HelpText("Taper ends", nullptr, "The push eases to nothing towards both ends of the curve.", kTubePath);
    }
}

void App::updateCurveHidden() {
    if (!curveHideAfterApply_) return;
    uint64_t key = uint64_t(doc_.partCount()) * 1000003u + uint64_t(doc_.activePart);
    for (int i = 0; i < doc_.partCount(); ++i) key = key * 31u + doc_.partUndo(i).revision();
    if (key == curveStrokeKey_ || solverBusy()) return; // (a threaded stroke owns the mesh: keep last frame's)
    curveStrokeKey_ = key;
    curveStrokeOn_.clear();
    for (int i = 0; i < doc_.partCount(); ++i)
        if (!doc_.partMesh(i).tube.empty() && curveBrushCanReapply(doc_, i)) curveStrokeOn_.push_back(doc_.parts[size_t(i)].id);
}

bool App::curveHiddenInView(int part) const {
    if (!curveHideAfterApply_ || part < 0 || part >= doc_.partCount()) return false;
    const Part& p = doc_.parts[size_t(part)];
    if (std::find(curveStrokeOn_.begin(), curveStrokeOn_.end(), p.id) == curveStrokeOn_.end()) return false;
    // Up close: its thickest point looks thicker than a hairline.
    const float scale = glm::length(glm::vec3(p.transform[0]));
    float px = 0.0f;
    for (const TubePoint& t : doc_.partMesh(part).tube.points) {
        const glm::vec3 at = glm::vec3(p.transform * glm::vec4(t.position, 1.0f));
        const float wpp = worldPerPixel(at);
        if (wpp > 0.0f) px = std::max(px, t.radius * scale / wpp);
    }
    return px > 1.5f * uiScale_;
}

void App::curveReapplySoon() {
    const int curve = doc_.activePart;
    if (!curveFollowEdits_ || !tubeActive() || !curveBrushCanReapply(doc_, curve)) return;
    const UndoRecord* step = doc_.undo.lastUndo();
    if (!step) return;
    curveReapply_ = {doc_.parts[size_t(curve)].id, step->seq, double(SDL_GetTicksNS()) * 1e-9 + kCurveReapplyDelay};
    status_ += "; its stroke follows";
}

void App::pollCurveReapply() {
    if (!curveReapply_.curve || drag_ != Drag::None || tubeGizmo_.on) return; // (navigating: when it ends)
    if (double(SDL_GetTicksNS()) * 1e-9 >= curveReapply_.due) flushCurveReapply();
}

void App::flushCurveReapply() {
    const CurveReapply r = std::exchange(curveReapply_, {});
    const int curve = r.curve ? doc_.partIndex(r.curve) : -1;
    if (curve < 0) return;
    const UndoRecord* step = doc_.partUndo(curve).lastUndo();
    if (!step || step->seq != r.step) return; // undone, or changed again since
    runCommand("curve_reapply", {{"curve", double(curve)}, {"join", true}});
}

// Spiral: Twist, Spin and Spread together, for the whole tube, from start to end, or point by point.
void App::drawTubeSpiral(float full, const TubeShape& shown, bool active, const TubeSliderFn& slider, const TubePreviewFn& preview,
                         const TubeEndPreviewFn& endPreview, const std::function<void()>& strandsRow) {
    using Along = TubeShape::Along;
    const bool sleeve = shown.profile == TubeShape::Profile::Sleeve;
    const bool strands = shown.profile == TubeShape::Profile::Rope || shown.profile == TubeShape::Profile::Braid;
    if (shown.profile == TubeShape::Profile::Round) return;
    // A tube that has a twist or spin (after undo, or opened from a project) always shows the group.
    bool on = tubeSpiralOpen_ || shown.twist != 0.0f || shown.spin != 0.0f || shown.along != Along::Whole;
    if (ui::Checkbox(tr("Spiral##tube_spiral"), &on)) {
        tubeSpiralOpen_ = on;
        if (!on) { // off: no twist or spin, one value again
            tubeLook_.twist = tubeLook_.spin = 0.0f;
            tubeLook_.along = Along::Whole;
            if (active && (shown.twist != 0.0f || shown.spin != 0.0f || shown.along != Along::Whole))
                runCommand("tube_set", {{"along", std::string("whole")}, {"twist", 0.0}, {"spin", 0.0}});
        }
    }
    ui::HelpText("Spiral", nullptr, "Twist, Spin and Spread: for the whole tube, from its start to its end, or point by point.", kTubePath);
    if (!on) {
        strandsRow();
        return;
    }
    const Along along = active ? shown.along : Along::Whole;
    if (active) {
        ImGui::TextDisabled("%s", tr("Along the tube"));
        const auto way = [&](const char* label, Along to, const char* name) {
            if (ImGui::RadioButton(label, along == to) && along != to) runCommand("tube_set", {{"along", std::string(name)}});
        };
        way(tr("Whole tube##tube_along_whole"), Along::Whole, "whole");
        way(tr("Start and end##tube_along_ends"), Along::Ends, "ends");
        way(tr("Each point##tube_along_points"), Along::Points, "points");
        if (shown.along != along) return; // (changed just now: draw it next frame)
    }
    if (along == Along::Whole) {
        slider("##tubetwist", &TubeShape::twist, -720.0f, 720.0f, "Twist %.0f\xc2\xb0", "twist", "Twist",
               "Turns the cross-section a little more along the tube, so it has turned this many degrees by the far end: "
               "twisted ribbons, beams and ropes.");
        slider("##tubespin", &TubeShape::spin, -90.0f, 90.0f, "Spin %.0f\xc2\xb0", "spin", "Spin",
               "Turns the cross-section steadily, this many degrees per tube radius of length: a screw thread, a barley "
               "twist.");
        strandsRow();
        if (strands || sleeve)
            slider("##tubespread", &TubeShape::spread, 0.0f, 1.0f, sleeve ? "Wall %.2f" : "Spread %.2f", "spread",
                   sleeve ? "Wall" : "Spread",
                   "Rope: how far apart the strands are (0.5: touching). Braid: how loose the weave is (0: strands packed together, 1: apart, long turns). Sleeve: how thick the wall is.");
    } else if (along == Along::Ends) {
        const char* help = "The value at this end of the tube; it blends evenly to the other end.";
        slider("##tubetwist0", &TubeShape::twist, -720.0f, 720.0f, "Twist at start %.0f\xc2\xb0", "twist", "Twist at start", help);
        slider("##tubetwist1", &TubeShape::twistEnd, -720.0f, 720.0f, "Twist at end %.0f\xc2\xb0", "twist_end", "Twist at end", help);
        slider("##tubespin0", &TubeShape::spin, -90.0f, 90.0f, "Spin at start %.0f\xc2\xb0", "spin", "Spin at start", help);
        slider("##tubespin1", &TubeShape::spinEnd, -90.0f, 90.0f, "Spin at end %.0f\xc2\xb0", "spin_end", "Spin at end", help);
        strandsRow();
        if (strands || sleeve) {
            slider("##tubespread0", &TubeShape::spread, 0.0f, 1.0f, sleeve ? "Wall at start %.2f" : "Spread at start %.2f", "spread",
                   sleeve ? "Wall at start" : "Spread at start", help);
            slider("##tubespread1", &TubeShape::spreadEnd, 0.0f, 1.0f, sleeve ? "Wall at end %.2f" : "Spread at end %.2f", "spread_end",
                   sleeve ? "Wall at end" : "Spread at end", help);
        }
    } else {
        std::vector<int> which = tubeSelectedPoints();
        if (which.empty() && tubeSelection() >= 0) which.push_back(tubeSelection());
        if (which.empty() || size_t(which.back()) >= shown.points.size()) {
            ImGui::PushTextWrapPos(0.0f);
            ImGui::TextDisabled("%s", tr("Select points to set their Twist, Spin and Spread."));
            ImGui::PopTextWrapPos();
            strandsRow();
            return;
        }
        std::string list;
        for (const int i : which) list += std::to_string(i) + " ";
        const auto each = [&](const char* id, float TubePoint::*field, float lo, float hi, const char* format, const char* arg) {
            const TubePoint& first = shown.points[size_t(which.front())];
            float v = first.*field;
            if (v < 0.0f && field == &TubePoint::spread) v = shown.spread;
            ImGui::SetNextItemWidth(full);
            if (ui::SliderInside(id, &v, lo, hi, tr(format))) {
                tubePointSpiralEdit_ = v;
                preview([&](TubeShape& t) {
                    for (const int i : which) t.points[size_t(i)].*field = v;
                });
            }
            if (ImGui::IsItemDeactivatedAfterEdit()) {
                endPreview();
                runCommand("tube_set_point", {{"indices", list}, {arg, double(tubePointSpiralEdit_)}});
            }
        };
        each("##tubepointtwist", &TubePoint::twist, -720.0f, 720.0f, "Point twist %.0f\xc2\xb0", "twist");
        each("##tubepointspin", &TubePoint::spin, -90.0f, 90.0f, "Point spin %.0f\xc2\xb0", "spin");
        strandsRow();
        if (strands || sleeve)
            each("##tubepointspread", &TubePoint::spread, 0.0f, 1.0f, sleeve ? "Point wall %.2f" : "Point spread %.2f", "spread");
    }
}

void App::drawTubeShapeControls(float full) {
    tray::GroupLabel(*this, "Shape");
    ui::Segmented(*this, {"tube.profile_round", "tube.profile_square", "tube.profile_triangle", "tube.profile_ribbon"}, full);
    ui::Segmented(*this, {"tube.profile_rope", "tube.profile_braid", "tube.profile_sleeve", "tube.profile_star"}, full);
    // A slider sets new tubes and, with a Tube Part active, previews on it while held: one undo step when let go.
    const bool active = tubeActive();
    const TubeShape& shown = active ? doc_.mesh.tube : tubeLook_;
    // While a slider is held the active tube is re-swept coarsely with `apply`; letting go puts the tube back, and the
    // command makes it one undo step.
    const auto preview = [&](auto&& apply) {
        if (!active || !(tubeLookEditing_ || tubeMatchesMesh(doc_.mesh))) return;
        if (!tubeLookEditing_) {
            tubeLookBefore_ = doc_.mesh;
            tubeLookEditing_ = true;
        }
        TubeShape s = doc_.mesh.tube;
        apply(s);
        if (tubeValidate(s).empty()) {
            Mesh m = tubeMesh(s, kTubePreviewTriangles);
            if (m.triangleCount() > 0) {
                doc_.mesh = std::move(m);
                doc_.mesh.topologyDirty = true;
                doc_.bvhDirty = true;
            }
        }
    };
    const auto endPreview = [&]() -> std::optional<TubeShape> { // the shape the preview showed, the tube put back as it was
        if (!tubeLookEditing_) return std::nullopt;
        TubeShape shownShape = doc_.mesh.tube;
        doc_.mesh = std::move(tubeLookBefore_);
        tubeLookBefore_ = {};
        tubeLookEditing_ = false;
        doc_.mesh.topologyDirty = true;
        doc_.bvhDirty = true;
        return shownShape;
    };
    const auto slider = [&](const char* id, float TubeShape::*field, float lo, float hi, const char* format,
                            const char* arg, const char* title, const char* help) {
        float v = shown.*field;
        ImGui::SetNextItemWidth(full);
        if (ui::SliderInside(id, &v, lo, hi, tr(format))) {
            tubeLook_.*field = v;
            preview([&](TubeShape& s) { s.*field = v; });
        }
        if (ImGui::IsItemDeactivated()) {
            if (const std::optional<TubeShape> was = endPreview(); was && (*was).*field != doc_.mesh.tube.*field)
                runCommand("tube_set", {{arg, double((*was).*field)}});
        }
        ui::HelpText(title, nullptr, help, kTubePath);
    };
    if (shown.profile == TubeShape::Profile::Ribbon)
        slider("##tubethick", &TubeShape::thickness, 0.05f, 1.0f, "Thickness %.2f", "thickness", "Thickness",
               "How thick the ribbon is, as a fraction of its width.");
    if (shown.profile == TubeShape::Profile::Square)
        slider("##tubecorner", &TubeShape::corner, 0.0f, 1.0f, "Corner %.2f", "corner", "Corner",
               "How round the corners are: 0 is sharp, 1 makes the section a circle.");
    if (shown.profile == TubeShape::Profile::Star) {
        float n = tubeStarEdit_ > 0.0f ? tubeStarEdit_ : float(shown.starPoints);
        ImGui::SetNextItemWidth(full);
        if (ui::SliderInside("##tubestar", &n, 3.0f, float(kTubeMaxStarPoints), tr("Star points %.0f"))) {
            tubeStarEdit_ = std::round(n);
            tubeLook_.starPoints = int(tubeStarEdit_);
            preview([&](TubeShape& t) { t.starPoints = int(tubeStarEdit_); });
        }
        if (ImGui::IsItemDeactivated() && tubeStarEdit_ > 0.0f) {
            const std::optional<TubeShape> was = endPreview(); // (none: the tube was edited since it was drawn; the command re-sweeps it)
            const int points = was ? was->starPoints : int(tubeStarEdit_);
            if (active && points != doc_.mesh.tube.starPoints) runCommand("tube_set", {{"star_points", double(points)}});
            tubeStarEdit_ = -1.0f;
        }
        ui::HelpText("Star points", nullptr, "How many points the star has.", kTubePath);
    }
    if (shown.profile != TubeShape::Profile::Round)
        slider("##tuberoll", &TubeShape::roll, -180.0f, 180.0f, "Turn %.0f\xc2\xb0", "turn", "Turn",
               "Turns the cross-section about the curve, in degrees.");
    const auto strandsRow = [&] { // (between Spin and Spread)
        if (shown.profile == TubeShape::Profile::Rope || shown.profile == TubeShape::Profile::Braid) {
            const bool rope = shown.profile == TubeShape::Profile::Rope;
            const int most = !rope && shown.plait ? kTubeMaxPlaitStrands : kTubeMaxStrands;
            float n = tubeStrandsEdit_ > 0.0f ? tubeStrandsEdit_ : float(std::min(shown.strands, most));
            ImGui::SetNextItemWidth(full);
            if (ui::SliderInside("##tubestrands", &n, rope ? 1.0f : 2.0f, float(most), tr("Strands %.0f"))) {
                tubeStrandsEdit_ = std::round(n);
                tubeLook_.strands = int(tubeStrandsEdit_);
            }
            if (ImGui::IsItemDeactivated() && tubeStrandsEdit_ > 0.0f) {
                if (active && int(tubeStrandsEdit_) != doc_.mesh.tube.strands) runCommand("tube_set", {{"strands", double(tubeStrandsEdit_)}});
                tubeStrandsEdit_ = -1.0f;
            }
            ui::HelpText("Strands", nullptr,
                         "How many strands: a rope takes up to eight, a woven braid two or three. One round strand is a spring; Spread opens it up.", kTubePath);
        }
    };
    drawTubeSpiral(full, shown, active, slider, preview, endPreview, strandsRow);
    slider("##tubetaper0", &TubeShape::taperStart, 0.0f, 1.0f, "Taper start %.2f", "taper_start", "Taper start",
           "How much of the length narrows to a point at the start (0: none, 1: all of it): horns, claws, spikes.");
    slider("##tubetaper1", &TubeShape::taperEnd, 0.0f, 1.0f, "Taper end %.2f", "taper_end", "Taper end",
           "How much of the length narrows to a point at the end (0: none, 1: all of it).");
    float levels = tubeSubdivEdit_ >= 0.0f ? tubeSubdivEdit_ : float(shown.subdiv);
    ImGui::SetNextItemWidth(full);
    if (ui::SliderInside("##tubesubdiv", &levels, 0.0f, float(kTubeMaxSubdiv), tr("Subdivide %.0f"), ImGuiSliderFlags_AlwaysClamp)) {
        tubeSubdivEdit_ = std::round(levels);
        tubeLook_.subdiv = int(tubeSubdivEdit_);
        preview([&](TubeShape& t) { t.subdiv = int(tubeSubdivEdit_); });
    }
    if (ImGui::IsItemDeactivated() && tubeSubdivEdit_ >= 0.0f) {
        endPreview();
        if (active && int(tubeSubdivEdit_) != doc_.mesh.tube.subdiv) runCommand("tube_set", {{"subdiv", double(tubeSubdivEdit_)}});
        tubeSubdivEdit_ = -1.0f;
    }
    ui::HelpText("Subdivide", nullptr, "A denser tube while its points stay editable: each step halves the edges, so Bake gives a finer mesh.",
                 kTubePath);
}

// With Draw Tube on a plain press always draws (even over a tube's dot); Shift, Ctrl or Alt grab the dots.
bool App::tubeGrabsPoints(SDL_Keymod keys) const {
    if (tubeDraw_) return (keys & (SDL_KMOD_SHIFT | SDL_KMOD_CTRL | SDL_KMOD_GUI | SDL_KMOD_ALT)) != 0;
    return tubeActive();
}

std::vector<App::TubeHandle> App::tubeShownHandles() const {
    std::vector<TubeHandle> out;
    if (!tubeActive() || doc_.mesh.tube.straight) return out;
    const std::vector<TubePoint>& p = doc_.mesh.tube.points;
    const std::vector<int> sel = tubeSelectedPoints();
    if (sel.size() > 16) return out; // (a long selection is for the gizmo: handles would hide its dots)
    for (const int i : sel) {
        glm::vec3 in, o;
        if (!tubeHandles(p, i, in, o)) continue;
        if (glm::length(in) > 0.0f) out.push_back({i, 0, p[size_t(i)].position + in});
        if (glm::length(o) > 0.0f) out.push_back({i, 1, p[size_t(i)].position + o});
    }
    return out;
}

glm::vec3 App::tubeViewDir() const { return glm::normalize(camera_.target - camera_.position()); }

void App::tubeSetCorner(const std::vector<int>& points, int sharp) {
    if (!tubeActive() || points.empty()) return;
    Args a{{"indices", indicesText(points)}};
    if (sharp >= 0) a["sharp"] = sharp != 0;
    runCommand("tube_corner", a);
}

bool App::tubeSelectionSharp() const {
    const TubeShape& t = doc_.mesh.tube;
    bool any = false;
    for (const int i : tubeSelectedPoints()) {
        if (i <= 0 || size_t(i) + 1 >= t.points.size()) continue;
        if (!t.points[size_t(i)].sharp) return false;
        any = true;
    }
    return any;
}

bool App::tubeRightDown(float x, float y) {
    tubeMenu_ = {};
    int part = -1;
    const int point = tubePointAt(x, y, &part);
    if (point < 0 || part != doc_.activePart || !tubeMatchesMesh(doc_.mesh)) return false;
    tubeMenu_.armed = true;
    tubeMenu_.point = point;
    tubeMenu_.x = x;
    tubeMenu_.y = y;
    rightClick_.pending = true; // a click opens the menu; a drag past the slop still turns the view
    return true;
}

void App::drawTubeMenu() {
    constexpr const char* kMenu = "Tube point##tube_menu";
    const bool appearing = tubeMenu_.open;
    if (tubeMenu_.open) {
        ImGui::OpenPopup(kMenu);
        tubeMenu_.open = false;
        // The point under the pointer is what the menu is about: it joins the selection (or is it, when it was not in it).
        std::vector<int> sel = tubeSelectedPoints();
        if (std::find(sel.begin(), sel.end(), tubeMenu_.point) == sel.end()) tubeSetSelection({tubeMenu_.point});
    }
    if (appearing) ImGui::SetNextWindowPos(ImVec2(tubeMenu_.x, tubeMenu_.y));
    tubeMenuShown_ = false;
    if (!ImGui::BeginPopup(kMenu)) return;
    tubeMenuShown_ = true;
    if (!tubeActive() || tubeSelectedPoints().empty()) {
        ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
        return;
    }
    Demo::pushScope("Tube point menu");
    const std::vector<int> sel = tubeSelectedPoints();
    ImGui::TextDisabled(sel.size() > 1 ? tr("%d points") : tr("Point %d"), sel.size() > 1 ? int(sel.size()) : sel.front());
    ImGui::Separator();
    const auto item = [&](const char* id, const char* label, bool checked = false) {
        const Action* a = actions_.find(id);
        if (!a) return;
        const bool enabled = !a->enabled || a->enabled();
        const std::string keys = actions_.shortcutText(id);
        if (ImGui::MenuItem(tr(label), keys.empty() ? nullptr : keys.c_str(), checked, enabled) && a->run) a->run();
    };
    const bool allSharp = tubeSelectionSharp();
    item("tube.sharp", "Sharp corner", allSharp); // (ticked: all sharp; click for smooth)
    item("tube.auto_handles", "Auto handles");
    item("tube.insert_point", "Insert Point");
    item("tube.delete_point", "Delete Point");
    Demo::popScope();
    ImGui::EndPopup();
}

int App::tubeSelection() const {
    return tubeActive() && tubeSelected_ >= 0 && size_t(tubeSelected_) < doc_.mesh.tube.points.size() ? tubeSelected_ : -1;
}

int App::tubePointAt(float x, float y, int* part) const {
    const float reach = 9.0f * uiScale_;
    float best = reach * reach;
    int found = -1;
    for (int i = 0; i < doc_.partCount(); ++i) {
        if (i != doc_.activePart && !tubeDraw_) continue; // other Tube Parts' points show while drawing
        if (!doc_.parts[size_t(i)].visible) continue;
        const TubeShape& t = doc_.partMesh(i).tube;
        for (size_t k = 0; k < t.points.size(); ++k) {
            ImVec2 s;
            if (!gizmoProject(t.points[k].position, s)) continue;
            const float d2 = (s.x - x) * (s.x - x) + (s.y - y) * (s.y - y);
            if (d2 < best || (d2 == best && i == doc_.activePart)) {
                best = d2;
                found = int(k);
                if (part) *part = i;
            }
        }
    }
    return found;
}

bool App::tubeMouseDown(float x, float y, SDL_Keymod mod) {
    const SDL_Keymod keys = SDL_GetModState(); // the keyboard itself
    if (tubeActive() && gizmoActive() && gizmoHandleAt(x, y) != GizmoHandle::None) return false; // the gizmo's handle comes first
    if (curvePushMode_ && !tubeActive() && !(keys & SDL_KMOD_ALT)) return curvePushDown(x, y);
    int part = -1;
    TubeDrag& d = tubeDrag_;
    if (tubeActive() && ctrlDown(keys) && (keys & SDL_KMOD_SHIFT) && !(keys & SDL_KMOD_ALT)) { // Ctrl+Shift+drag: a loop selects the points inside
        d = {};
        d.lasso = true;
        d.path = {ImVec2(x, y)};
        d.x = x;
        d.y = y;
        drag_ = Drag::Tube;
        return true;
    }
    int point = tubeGrabsPoints(keys) ? tubePointAt(x, y, &part) : -1;
    if (tubeGrabsPoints(keys) && !(keys & SDL_KMOD_ALT) && tubeActive() && tubeMatchesMesh(doc_.mesh)) {
        // A handle's end, when it is nearer than any dot.
        float best = 11.0f * uiScale_;
        best *= best;
        ImVec2 s;
        if (point >= 0 && part == doc_.activePart && gizmoProject(doc_.mesh.tube.points[size_t(point)].position, s))
            best = std::min(best, (s.x - x) * (s.x - x) + (s.y - y) * (s.y - y));
        const TubeHandle* hit = nullptr;
        const std::vector<TubeHandle> handles = tubeShownHandles();
        for (const TubeHandle& h : handles) {
            if (!gizmoProject(h.end, s)) continue;
            const float d2 = (s.x - x) * (s.x - x) + (s.y - y) * (s.y - y);
            if (d2 < best) best = d2, hit = &h;
        }
        if (hit) {
            d = {};
            d.point = hit->point;
            d.handle = hit->side;
            d.start = doc_.mesh.tube;
            d.before = doc_.mesh;
            d.x = x;
            d.y = y;
            glm::vec3 o, dir;
            canvasRay(x, y, o, dir);
            d.grab = hit->end - planeHit(o, dir, hit->end, tubeViewDir());
            drag_ = Drag::Tube;
            return true;
        }
    }
    if (point >= 0) {
        if (part != doc_.activePart) {
            if (!tubeActive()) tubeReturnPart_ = doc_.activePart; // a brush or Esc goes back to it
            runCommand("part_select", {{"index", double(part)}});
            partSelected("tube point");
        }
        if (!tubeMatchesMesh(doc_.mesh)) {
            status_ = "Tube: this Part was moved or changed since it was drawn; Bake keeps it as it is (or undo the change)";
            return true;
        }
        if (keys & SDL_KMOD_ALT) {
            if (doc_.mesh.tube.points.size() > 1) runCommand("tube_delete_point", {{"index", double(point)}});
            else status_ = "Tube: the last point stays (delete the Part instead)";
            tubeSelected_ = -1;
            return true;
        }
        d = {};
        d.point = point;
        d.resize = ctrlDown(mod) || ctrlDown(keys);
        d.select = !d.resize && ((mod | keys) & SDL_KMOD_SHIFT) != 0; // let go without moving: in or out of the selection
        if (!d.select) tubeMultiSel_.clear();                 // a plain drag edits this one point
        d.start = doc_.mesh.tube;
        d.before = doc_.mesh;
        d.x = x;
        d.y = y;
        glm::vec3 o, dir;
        canvasRay(x, y, o, dir);
        const glm::vec3 c = d.start.points[size_t(point)].position;
        d.grab = c - planeHit(o, dir, c, tubeViewDir());
        if (!d.select) tubeSelected_ = point; // (a Shift+click toggles it when let go; a Shift+drag selects it as it moves)
        drag_ = Drag::Tube;
        return true;
    }
    if (tubeDraw_ && tubePoints_) { // Points style: the point goes where the button is let go
        if (keys & SDL_KMOD_ALT) return false; // navigates
        d = {};
        d.placing = true;
        d.x = x;
        d.y = y;
        drag_ = Drag::Tube;
        return true;
    }
    if (tubeDraw_) {
        if (keys & SDL_KMOD_ALT) return false; // navigates
        d = {};
        d.drawing = true;
        d.ring = tubeRingMode_ || ((keys & SDL_KMOD_SHIFT) && !(keys & (SDL_KMOD_CTRL | SDL_KMOD_GUI)));
        d.planeNormal = tubeViewDir();
        RayHit hit;
        const glm::vec3 eye = camera_.position();
        if (tubeDepth_ == TubeDepth::Fixed) {
            if (tubeFixedDepth_ <= 0.0f) tubeFixedDepth_ = glm::distance(eye, camera_.target);
            d.planePoint = eye + d.planeNormal * tubeFixedDepth_;
        } else if (tubeDepth_ == TubeDepth::Surface && pickPart(x, y, &hit) >= 0) {
            d.planePoint = hit.position;
        } else if (tubeDepth_ == TubeDepth::Surface && tubeHaveAnchor_ && glm::dot(tubeAnchor_ - eye, d.planeNormal) > 0.0f) {
            d.planePoint = tubeAnchor_;
        } else {
            d.planePoint = camera_.target;
        }
        const float wpp = worldPerPixel(d.planePoint);
        d.radius = std::max(tubeSizePx_ * (wpp > 0.0f ? wpp : 0.01f), 1e-5f);
        d.x = x;
        d.y = y;
        drag_ = Drag::Tube;
        tubeDragTo(x, y);
        return true;
    }
    if (tubeActive()) { // a Tube Part isn't sculpted until it is baked
        RayHit hit;
        if (!pick(x, y, hit)) return false; // the background navigates
        status_ = "Tube: drag a point to move it (Ctrl: thickness, Alt+click: delete); Bake to sculpt this Part, or "
                  "pick a brush to sculpt the Part before it";
        return true;
    }
    return false;
}

void App::tubeDragTo(float x, float y) {
    TubeDrag& d = tubeDrag_;
    if (d.pushing) {
        curvePushDragTo(x, y);
        return;
    }
    if (d.lasso) {
        if (std::abs(x - d.path.back().x) + std::abs(y - d.path.back().y) >= 3.0f * uiScale_) d.path.push_back(ImVec2(x, y));
        return;
    }
    if (d.placing) {
        // A drag past a click's slop turns the view instead (the drag carries on as an orbit); a click still places.
        if (!tubeLockView_ && std::abs(x - d.x) + std::abs(y - d.y) >= 6.0f * uiScale_) {
            const float px = d.x, py = d.y;
            d = {};
            drag_ = Drag::Orbit;
            orbitPivotPicked_ = false;
            orbitBy(x, y, x - px, y - py, !(lastInputPen_ || wintabPen_));
        }
        return;
    }
    glm::vec3 o, dir;
    canvasRay(x, y, o, dir);
    if (d.drawing) {
        // A pen touches down before its first pressure sample: the value left from before is stale (full), so the
        // tube starts at the first fresh one, as a sculpt stroke's first dab does.
        if (d.samples.empty() && (lastInputPen_ || wintabPen_) && !penTracker_.readyForFirstDab()) return;
        const float pressure = std::clamp(strokePressure(), 0.0f, 1.0f);
        const float r = d.radius * (1.0f - tubePressure_ + tubePressure_ * std::max(pressure, 0.05f));
        glm::vec3 p = planeHit(o, dir, d.planePoint, d.planeNormal);
        RayHit hit;
        if (tubeSnap_ && pickPart(x, y, &hit) >= 0) {
            p = hit.position + glm::normalize(hit.normal) * ((tubeSubtract_ ? 0.0f : 0.5f) * r); // (a cut is as deep as the radius)
            d.planePoint = p; // leaving the model, the stroke carries on in the air from here, not from the start
        }
        if (!d.samples.empty() && glm::distance(d.samples.back().position, p) < 0.1f * r) return;
        d.samples.push_back({p, r});
        const float wpp = worldPerPixel(p);
        d.screen.push_back(ImVec4(x, y, wpp > 0.0f ? r / wpp : tubeSizePx_, 0.0f));
        return;
    }
    if (d.point < 0) return;
    if (d.handle >= 0) {
        if (!d.changed && std::abs(x - d.x) + std::abs(y - d.y) < 3.0f * uiScale_) return; // (a click leaves the handle)
        TubeShape s = d.start;
        glm::vec3 in, out;
        tubeHandles(s.points, d.point, in, out);
        const glm::vec3 from = s.points[size_t(d.point)].position;
        const glm::vec3 end = from + (d.handle ? out : in);
        if (!tubeSetHandle(s.points, d.point, d.handle == 1, planeHit(o, dir, end, tubeViewDir()) + d.grab - from)) return;
        Mesh m = tubeMesh(s, kTubePreviewTriangles);
        if (m.triangleCount() == 0) return;
        doc_.mesh = std::move(m);
        doc_.mesh.topologyDirty = true;
        doc_.bvhDirty = true;
        d.preview = s;
        d.changed = true;
        return;
    }
    if (d.select && !d.changed && std::abs(x - d.x) + std::abs(y - d.y) < 4.0f * uiScale_) return; // a Shift+click, not a nudge
    if (d.select && !d.changed) { // a Shift+drag after all: this one point moves, and is the selection
        tubeMultiSel_.clear();
        tubeSelected_ = d.point;
    }
    TubeShape s = d.start;
    TubePoint& p = s.points[size_t(d.point)];
    if (d.resize) {
        const float amount = ((x - d.x) - (y - d.y)) / (120.0f * uiScale_);
        p.radius = std::max(d.start.points[size_t(d.point)].radius * std::exp(amount), 1e-5f);
        status_ = "Tube: point " + std::to_string(d.point) + " radius " + std::to_string(p.radius).substr(0, 6);
    } else {
        p.position = planeHit(o, dir, p.position, tubeViewDir()) + d.grab;
        RayHit hit; // Snap to surfaces: a curve's point dragged over another Part lands on it (a tube's moves freely, as before)
        if ((tubeSnap_ || tubeKeepSnapped_) && s.curve) {
            glm::vec3 on, nrm;
            if (tubeDragSnap(x, y, hit)) p.position = hit.position;
            else if (tubeKeepSnapped_ && tubeClosestSurface(doc_, p.position, 0.0f, on, nrm)) p.position = on; // (past the silhouette: the nearest surface point)
        }
    }
    Mesh m = tubeMesh(s, kTubePreviewTriangles); // (coarser while dragging a long or thin tube)
    if (m.triangleCount() == 0) return; // (too long or fine to sweep: the last good shape stays)
    doc_.mesh = std::move(m);
    doc_.mesh.topologyDirty = true;
    doc_.bvhDirty = true; // (built once when let go)
    tubeDrag_.preview = s;
    d.changed = true;
}

TubeShape App::tubeStrokeShape(const TubeDrag& d) const {
    TubeShape s = tubeLook_;
    s.points = tubeFromStroke(d.samples, tubeSmoothing_, kTubeStrokePoints, tubeSpacing_);
    s.up = d.planeNormal; // a ribbon lies flat towards the view it was drawn in
    s.flatCaps = tubeFlatCaps_;
    s.mirrorX = symmetry_.x;
    s.curve = tubeCurve_;
    s.straight = tubeLook_.straight;
    return s;
}

// Subtract's preview: while its stroke is drawn, the active Part and the stroke so far go to another thread (one run at a
// time; the next starts when it is done and the stroke has grown), and the cut is drawn in place of the Part. A run that
// fails (a Part that can't be carved) shows nothing: the pen's trail stays, and the release says why.
void App::updateTubeCarvePreview() {
    const TubeDrag& d = tubeDrag_;
    const bool on = tubeSubtract_ && !tubeCurve_ && drag_ == Drag::Tube && d.drawing && d.samples.size() >= 2 &&
                    doc_.activePartInfo().id != 0 && doc_.mesh.triangleCount() <= kTubeCarvePreviewTriangles; // (a denser Part: the trail only)
    if (!on) {
        if (!tubeCarve_) return;
        if (tubeCarve_->job.valid() && tubeCarve_->job.wait_for(std::chrono::seconds(0)) != std::future_status::ready) {
            tubeCarve_->shown.reset(); // (a run is still going: it is dropped when it lands)
            tubeCarve_->target.reset();
            tubeCarve_->sampled = 0;
            if (tubeCarve_->stroke == tubeCarve_->started) ++tubeCarve_->stroke;
        } else {
            tubeCarve_.reset();
        }
        return;
    }
    if (!tubeCarve_) tubeCarve_ = std::make_unique<TubeCarvePreview>();
    TubeCarvePreview& p = *tubeCarve_;
    if (p.job.valid() && p.job.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
        auto [stroke, mesh] = p.job.get();
        if (stroke == p.stroke) p.shown = std::move(mesh);
    }
    if (p.job.valid() || d.samples.size() == p.sampled) return;
    if (!p.target) { // (the Part doesn't change while its stroke is drawn)
        p.target = std::make_shared<const Mesh>(doc_.mesh);
        p.placement = doc_.activePartInfo().transform;
    }
    const TubeShape s = tubeStrokeShape(d);
    if (s.points.empty()) return;
    p.sampled = d.samples.size();
    p.started = p.stroke;
    p.job = std::async(std::launch::async, [target = p.target, placement = p.placement, s, stroke = p.stroke]() {
        std::pair<uint64_t, std::shared_ptr<Mesh>> r{stroke, nullptr};
        auto out = std::make_shared<Mesh>();
        std::string error;
        if (!tubeCarveMesh(*target, placement, s, *out, error)) return r; // (can't cut: nothing shown, the release says why)
        out->topologyDirty = true;
        r.second = std::move(out);
        return r;
    });
}

Mesh* App::tubeCarvePreviewMesh() {
    return tubeCarve_ && tubeCarve_->shown ? tubeCarve_->shown.get() : nullptr;
}

void App::tubeRelease() {
    TubeDrag& d = tubeDrag_;
    if (d.pushing) {
        const bool moved = d.changed;
        curvePushRestore();
        const CurveBrushOptions o = curvePush_.options;
        curvePush_ = {};
        d = {};
        if (!moved || (o.screenPlane ? glm::length(o.drag) == 0.0f : o.distance == 0.0f)) return;
        Args a{{"curve", std::to_string(o.curve)}, {"width", double(o.width)}, {"taper", double(o.taper)}, {"reapply", false},
               {"radial", double(symmetry_.radialOn() ? symmetry_.radial : 1)},
               {"radial_axis", std::string(1, char('x' + symmetry_.radialAxis))}, {"local", symmetry_.local}};
        if (o.screenPlane) a["vector"] = pointText(o.drag);
        else a["distance"] = double(o.distance);
        std::string axes;
        if (symmetry_.x) axes += 'x';
        if (symmetry_.y) axes += 'y';
        if (symmetry_.z) axes += 'z';
        if (!axes.empty()) a["symmetry"] = axes;
        runCommand("curve_push", a);
        return;
    }
    if (d.lasso) {
        tubeSelectInLasso();
        d = {};
        return;
    }
    if (d.placing) {
        d = {};
        tubePolyClick(mouseX_, mouseY_);
        return;
    }
    if (d.drawing && d.ring) {
        tubeRingRelease();
        d = {};
        return;
    }
    if (d.drawing) {
        TubeShape s = tubeStrokeShape(d);
        if (!s.points.empty()) {
            int edited = -1;
            const bool merge = tubeMerge_ && !tubeCurve_, carve = tubeSubtract_ && !tubeCurve_;
            const int before = doc_.activePart;
            // A new Curve Part becomes the active one, as Points style makes it: the Shape sliders and Repeat along curve work
            // on what was just drawn (it stayed unselected, and they acted on the Part before it). A Tube stroke leaves the
            // active Part alone, so sculpting goes on.
            const bool select = tubeCurve_ && !merge && !carve;
            const CommandResult r = carve ? tubeSubtract(doc_, s, &edited)
                                  : tubeAdd(doc_, s, merge, tubeCurve_ ? "Curve" : "Tube", &edited, select);
            status_ = r.message;
            if (r.ok) {
                tubeAnchor_ = s.points.back().position;
                tubeHaveAnchor_ = true;
                if (select && edited >= 0) {
                    if (doc_.partMesh(before).tube.empty()) tubeReturnPart_ = before; // (sculpted before: a brush or Esc goes back to it)
                    partSelected("tube point");
                    status_ = r.message;
                }
            }
        }
    } else if (d.changed) {
        doc_.mesh = std::move(d.before);
        Mesh full = tubeMesh(d.preview); // (full density)
        if (full.triangleCount() == 0) {
            status_ = "Tube: that is too long or fine to sweep; the point stays where it was";
            doc_.mesh.topologyDirty = true;
            doc_.bvhDirty = true;
            d = {};
            return;
        }
        full.tubeSource = doc_.mesh.tubeSource; // (its kept curve stays)
        doc_.replaceMeshUndoable(std::move(full), d.handle >= 0 ? "Tube handle" : d.resize ? "Tube point size" : "Tube point");
        status_ = std::string("Tube: ") + (d.handle >= 0 ? "handle moved" : d.resize ? "point size" : "point moved") + "; " +
                  std::to_string(doc_.mesh.tube.points.size()) + " points";
        curveReapplySoon();
    } else if (d.select && d.point >= 0) {
        tubeToggleSelect(d.point);
    }
    d = {};
}

// Ring: the drag's first and last pointer places are the line; the plane through it and the view direction slices the Part under it,
// and the closed section nearest the surface point under the line becomes a new curve or tube.
void App::tubeRingRelease() {
    const TubeDrag& d = tubeDrag_;
    if (d.screen.size() < 2) return;
    const ImVec4 first = d.screen.front(), last = d.screen.back();
    if (std::abs(last.x - first.x) + std::abs(last.y - first.y) < 24.0f * uiScale_) {
        status_ = "Ring: drag a line across the model (it is a plane through the line and your view)";
        return;
    }
    // What the line crosses, tried every few pixels (a thin limb is found too); a curve or tube has no faces to slice.
    int part = -1;
    glm::vec3 seed(0.0f);
    const float dx = last.x - first.x, dy = last.y - first.y;
    const auto under = [&](float f, int& i, glm::vec3& at) {
        RayHit hit;
        i = pickPart(first.x + dx * f, first.y + dy * f, &hit);
        if (i < 0 || !doc_.partMesh(i).tube.empty() || doc_.partMesh(i).triangleCount() == 0) return false;
        at = hit.position;
        return true;
    };
    if (!tubeRingCross(std::hypot(dx, dy), 4.0f * uiScale_, under, part, seed)) {
        status_ = "Ring: the line doesn't cross the model";
        return;
    }
    // The plane holds both ends' view rays (perspective) or the line and the view direction, so the ring lies where the line was drawn.
    glm::vec3 oa, da, ob, db, om, dm;
    canvasRay(first.x, first.y, oa, da);
    canvasRay(last.x, last.y, ob, db);
    canvasRay(first.x + 0.5f * dx, first.y + 0.5f * dy, om, dm);
    const glm::vec3 eye = camera_.position();
    const float depth = std::max(glm::distance(eye, camera_.target), 1e-3f);
    glm::vec3 point, normal;
    if (!tubeRingPlane(oa + da * depth, ob + db * depth, dm, point, normal)) {
        status_ = "Ring: the line runs along the view; drag it across the model";
        return;
    }
    const float wpp = worldPerPixel(seed);
    const float radius = std::max(tubeSizePx_ * (wpp > 0.0f ? wpp : 0.01f), 1e-5f);
    const TubeSection section = tubeSectionLoop(doc_, part, point, normal, &seed, 0.15f * radius);
    if (section.points.size() < 3) {
        status_ = section.error;
        return;
    }
    TubeShape shape = tubeStrokeShape(d);
    shape.points.clear();
    shape.up = glm::vec3(0.0f);
    int edited = -1;
    const int before = doc_.activePart;
    const bool select = tubeCurve_;
    const CommandResult r = tubeRing(doc_, section, shape, radius, tubeSpacing_, tubeCurve_ ? "Curve" : "Ring", &edited, select);
    status_ = r.message;
    if (r.ok && select && edited >= 0) {
        if (doc_.partMesh(before).tube.empty()) tubeReturnPart_ = before;
        partSelected("tube point");
        status_ = r.message;
    }
}

// The surface under the pointer that a dragged point snaps to: another Part's (the tube's own mesh moves with the
// point, so it is skipped, and so are other Tube and Curve Parts' wires).
bool App::tubeDragSnap(float x, float y, RayHit& hit) {
    glm::vec3 o, dir;
    canvasRay(x, y, o, dir);
    float best = std::numeric_limits<float>::infinity();
    bool found = false;
    for (int i = 0; i < doc_.partCount(); ++i) {
        if (doc_.checkedOut(i) || !doc_.parts[size_t(i)].visible) continue;
        const Mesh& m = doc_.partMesh(i);
        if (m.triangleCount() == 0 || !m.tube.empty() || !m.forgespheres.empty()) continue;
        const Part& s = doc_.parts[size_t(i)];
        glm::vec3 lo = o, ld = dir;
        if (s.moved()) {
            const glm::mat4 inv = glm::inverse(s.transform);
            lo = glm::vec3(inv * glm::vec4(o, 1.0f));
            ld = glm::vec3(inv * glm::vec4(dir, 0.0f));
        }
        RayHit h;
        if (!doc_.partBvh(i).raycast(m, lo, ld, h)) continue;
        glm::vec3 pos = h.position, nrm = h.normal;
        if (s.moved()) {
            pos = glm::vec3(s.transform * glm::vec4(pos, 1.0f));
            nrm = glm::normalize(glm::mat3(glm::transpose(glm::inverse(s.transform))) * nrm);
        }
        const float t = glm::dot(pos - o, dir);
        if (t < best) {
            best = t;
            hit = h;
            hit.position = pos;
            hit.normal = nrm;
            found = true;
        }
    }
    return found;
}

glm::vec3 App::tubeDrawPoint(float x, float y, float& radius, glm::vec3& planeNormal) {
    planeNormal = tubeViewDir();
    RayHit hit;
    const glm::vec3 eye = camera_.position();
    glm::vec3 planePoint;
    bool over = false;
    if (tubeDepth_ == TubeDepth::Fixed) {
        if (tubeFixedDepth_ <= 0.0f) tubeFixedDepth_ = glm::distance(eye, camera_.target);
        planePoint = eye + planeNormal * tubeFixedDepth_;
    } else if (tubeDepth_ == TubeDepth::Surface && (over = pickPart(x, y, &hit) >= 0)) {
        planePoint = hit.position;
    } else if (tubeDepth_ == TubeDepth::Surface && tubeHaveAnchor_ && glm::dot(tubeAnchor_ - eye, planeNormal) > 0.0f) {
        planePoint = tubeAnchor_;
    } else {
        planePoint = camera_.target;
    }
    const float wpp = worldPerPixel(planePoint);
    radius = std::max(tubeSizePx_ * (wpp > 0.0f ? wpp : 0.01f), 1e-5f);
    glm::vec3 o, dir;
    canvasRay(x, y, o, dir);
    glm::vec3 p = planeHit(o, dir, planePoint, planeNormal);
    if (tubeSnap_ && (over || pickPart(x, y, &hit) >= 0)) p = hit.position + glm::normalize(hit.normal) * (0.5f * radius);
    return p;
}

bool App::tubePolyClick(float x, float y) {
    float r = 0.0f;
    glm::vec3 n;
    const glm::vec3 p = tubeDrawPoint(x, y, r, n);
    const char* kind = tubeCurve_ ? "Curve" : "Tube";
    const int at = tubePolyPart_ ? doc_.partIndex(tubePolyPart_) : -1;
    if (at >= 0 && at == doc_.activePart && tubeActive() && tubeMatchesMesh(doc_.mesh)) {
        runCommand("tube_add_point", {{"position", pointText(p)}, {"radius", double(r)}});
        if (!lastCommandOk_) return false;
        tubeAnchor_ = p;
        tubeHaveAnchor_ = true;
        status_ = std::string(doc_.mesh.tube.curve ? "Curve" : "Tube") + ": " + std::to_string(doc_.mesh.tube.points.size()) +
                  " points; click to add more, Enter ends the line";
        return true;
    }
    TubeShape s = tubeLook_;
    s.points = {{p, r}};
    s.up = n;
    s.flatCaps = tubeFlatCaps_;
    s.mirrorX = symmetry_.x;
    s.curve = tubeCurve_;
    const int before = doc_.activePart;
    int edited = -1;
    const CommandResult res = tubeAdd(doc_, s, false, kind, &edited, true); // (made active: the next clicks extend it)
    status_ = res.message;
    if (!res.ok || edited < 0) return false;
    if (doc_.partMesh(before).tube.empty()) tubeReturnPart_ = before; // (sculpted before: a brush or Esc goes back to it)
    partSelected("tube point");
    tubePolyPart_ = doc_.parts[size_t(edited)].id;
    tubeAnchor_ = p;
    tubeHaveAnchor_ = true;
    status_ = std::string(kind) + ": 1 point; click to add more, Enter ends the line";
    return true;
}

void App::tubeFinishLine(const char* why) {
    if (!tubePolyPart_) return;
    tubePolyPart_ = 0;
    if (why) status_ = std::string("Tube: line ended (") + why + "); the next click starts a new one";
}

std::vector<int> App::tubeSelectedPoints() const {
    std::vector<int> out;
    if (!tubeActive()) return out;
    const size_t n = doc_.mesh.tube.points.size();
    if (tubeSelPart_ == doc_.activePartInfo().id)
        for (const int i : tubeMultiSel_)
            if (i >= 0 && size_t(i) < n) out.push_back(i);
    if (const int s = tubeSelection(); s >= 0 && std::find(out.begin(), out.end(), s) == out.end()) out.push_back(s);
    std::sort(out.begin(), out.end());
    return out;
}

void App::tubeToggleSelect(int point) {
    const uint32_t id = doc_.activePartInfo().id;
    if (tubeSelPart_ != id) {
        tubeMultiSel_.clear();
        tubeSelPart_ = id;
    }
    std::vector<int> sel = tubeSelectedPoints();
    const auto it = std::find(sel.begin(), sel.end(), point);
    const bool removed = it != sel.end();
    if (removed) sel.erase(it);
    else sel.push_back(point);
    tubeMultiSel_ = sel;
    tubeSelected_ = removed ? (sel.empty() ? -1 : sel.back()) : point;
    status_ = sel.empty() ? "Tube: no point selected; the gizmo moves the whole curve"
                          : "Tube: " + std::to_string(sel.size()) + (sel.size() == 1 ? " point" : " points") +
                                " selected; Move, Scale and Rotate (W, E, R) work on them";
}

void App::tubeClearSelection() {
    tubeMultiSel_.clear();
    tubeSelected_ = -1;
}

void App::tubeSetSelection(std::vector<int> points) {
    std::sort(points.begin(), points.end());
    points.erase(std::unique(points.begin(), points.end()), points.end());
    tubeSelPart_ = doc_.activePartInfo().id;
    tubeMultiSel_ = points;
    tubeSelected_ = points.empty() ? -1 : points.back();
    status_ = points.empty() ? "Tube: no point selected; the gizmo moves the whole curve"
                             : "Tube: " + std::to_string(points.size()) + (points.size() == 1 ? " point" : " points") +
                                   " selected; Move, Scale and Rotate (W, E, R) work on them";
}

void App::tubeSelectByStep(bool grow) {
    const std::vector<int> sel = tubeSelectedPoints();
    const int n = int(doc_.mesh.tube.points.size());
    std::vector<int> out;
    const auto in = [&](int i) { return i < 0 || i >= n || std::binary_search(sel.begin(), sel.end(), i); }; // (past an end: as if selected)
    for (int i = 0; i < n; ++i) {
        const bool here = std::binary_search(sel.begin(), sel.end(), i);
        const bool beside = (i > 0 && std::binary_search(sel.begin(), sel.end(), i - 1)) || (i + 1 < n && std::binary_search(sel.begin(), sel.end(), i + 1));
        if (grow ? (here || beside) : (here && in(i - 1) && in(i + 1)))
            out.push_back(i);
    }
    tubeSetSelection(out);
}

void App::tubeSelectInLasso() {
    const std::vector<ImVec2>& path = tubeDrag_.path;
    if (path.size() < 3) return;
    std::vector<int> in;
    const TubeShape& t = doc_.mesh.tube;
    for (size_t k = 0; k < t.points.size(); ++k) {
        ImVec2 p;
        if (!gizmoProject(t.points[k].position, p)) continue;
        bool inside = false; // (even-odd rule)
        for (size_t a = 0, b = path.size() - 1; a < path.size(); b = a++)
            if ((path[a].y > p.y) != (path[b].y > p.y) &&
                p.x < (path[b].x - path[a].x) * (p.y - path[a].y) / (path[b].y - path[a].y) + path[a].x)
                inside = !inside;
        if (inside) in.push_back(int(k));
    }
    tubeSetSelection(in);
}

void App::tubeSelectPart(uint32_t id, const char* why) {
    const int i = id ? doc_.partIndex(id) : -1;
    if (i < 0 || i == doc_.activePart) return;
    runCommand("part_select", {{"index", double(i)}});
    partSelected(why);
}

void App::tubeKeepOnSurface(TubeShape& s, const std::vector<int>& which) {
    for (const int i : which) {
        if (i < 0 || size_t(i) >= s.points.size()) continue;
        TubePoint& p = s.points[size_t(i)];
        glm::vec3 on, nrm;
        if (tubeClosestSurface(doc_, p.position, 0.0f, on, nrm)) p.position = on + nrm * ((s.curve ? 0.0f : 0.5f) * p.radius);
    }
}

bool App::tubeGizmoBegin() {
    flushCurveReapply(); // (the last release's stroke first: each release is its own step)
    tubeGizmo_ = {};
    if (!tubeActive()) return false;
    if (!tubeMatchesMesh(doc_.mesh)) {
        status_ = "Tube: this Part was moved or changed since it was drawn, so the gizmo moves its mesh (Bake keeps it as it is)";
        return false;
    }
    tubeGizmo_.on = true;
    tubeGizmo_.start = tubeGizmo_.preview = doc_.mesh.tube;
    tubeGizmo_.before = doc_.mesh;
    tubeGizmo_.points = tubeSelectedPoints();
    if (tubeGizmo_.points.empty())
        for (size_t i = 0; i < doc_.mesh.tube.points.size(); ++i) tubeGizmo_.points.push_back(int(i));
    return true;
}

void App::tubeGizmoApply(const MeshTransform& t) {
    if (!tubeGizmo_.on) return;
    const Part& me = doc_.activePartInfo();
    const glm::mat4 m = (me.moved() ? t.inSpaceOf(me.transform) : t).matrix();
    const float k = std::cbrt(std::max(t.scale.x * t.scale.y * t.scale.z, 1e-12f)); // the radii follow an even scale
    TubeShape s = tubeGizmo_.start;
    for (const int i : tubeGizmo_.points) {
        TubePoint& p = s.points[size_t(i)];
        p.position = glm::vec3(m * glm::vec4(p.position, 1.0f));
        p.radius = std::max(p.radius * k, 1e-5f);
        p.hin = glm::mat3(m) * p.hin; // (dragged handles turn and scale with their point)
        p.hout = glm::mat3(m) * p.hout;
    }
    if (tubeKeepSnapped_ && s.curve && tubeGizmo_.points.size() <= 200) tubeKeepOnSurface(s, tubeGizmo_.points); // (a longer run waits for the release)
    Mesh mesh = tubeMesh(s, kTubePreviewTriangles); // (coarser while dragging a long or thin tube)
    if (mesh.triangleCount() == 0) return;          // (too long or fine to sweep: the last good shape stays)
    doc_.mesh = std::move(mesh);
    doc_.mesh.topologyDirty = true;
    doc_.bvhDirty = true; // (built once when let go)
    tubeGizmo_.preview = s;
    tubeGizmo_.changed = true;
}

bool App::tubeGizmoEnd(const char* label) {
    TubeGizmo g = std::move(tubeGizmo_);
    tubeGizmo_ = {};
    if (!g.on || !g.changed) return false;
    doc_.mesh = std::move(g.before);
    if (tubeKeepSnapped_ && g.preview.curve) tubeKeepOnSurface(g.preview, g.points);
    Mesh full = tubeMesh(g.preview); // (full density)
    doc_.mesh.topologyDirty = true;
    doc_.bvhDirty = true;
    if (full.triangleCount() == 0) {
        status_ = "Tube: that is too long or fine to sweep; the points stay where they were";
        return false;
    }
    full.tubeSource = doc_.mesh.tubeSource;
    doc_.replaceMeshUndoable(std::move(full), label);
    status_ = std::string(label) + ": " + std::to_string(g.points.size()) + (g.points.size() == 1 ? " point" : " points");
    curveReapplySoon();
    return true;
}

void App::tubeGizmoCancel() {
    if (tubeGizmo_.on && tubeGizmo_.changed) {
        doc_.mesh = std::move(tubeGizmo_.before);
        doc_.mesh.topologyDirty = true;
        doc_.bvhDirty = true;
        status_ = "Tube: points put back";
    }
    tubeGizmo_ = {};
}

bool App::tubeGizmoPivot(glm::vec3& out) const {
    if (!tubeActive()) return false;
    const std::vector<int> sel = tubeSelectedPoints();
    const std::vector<TubePoint>& pts = doc_.mesh.tube.points;
    glm::vec3 lo(1e30f), hi(-1e30f);
    if (sel.empty())
        for (const TubePoint& p : pts) lo = glm::min(lo, p.position), hi = glm::max(hi, p.position);
    else
        for (const int i : sel) lo = glm::min(lo, pts[size_t(i)].position), hi = glm::max(hi, pts[size_t(i)].position);
    const glm::vec3 c = 0.5f * (lo + hi);
    const Part& me = doc_.activePartInfo();
    out = me.moved() ? glm::vec3(me.transform * glm::vec4(c, 1.0f)) : c;
    return true;
}

// Undo in the middle of a stroke or a point drag would change the scene under it (the drag puts its own copy back
// when let go: the mesh and its points no longer agree), so Esc, Undo and Redo drop the drag instead.
bool App::tubeKey(SDL_Keycode key, SDL_Keymod mod) {
    if ((key == SDLK_RETURN || key == SDLK_KP_ENTER) && drag_ == Drag::None && tubeDraw_ && tubePoints_ && tubePolyPart_ != 0) {
        tubeFinishLine("Enter");
        return true;
    }
    if (drag_ != Drag::Tube && !(drag_ == Drag::Gizmo && tubeGizmo_.on)) return false;
    const Action* a = actions_.actionForKey(key, mod);
    if (key != SDLK_ESCAPE && !(a && (a->id == "edit.undo" || a->id == "edit.redo"))) return false;
    if (drag_ == Drag::Gizmo) { // the gizmo's drag on the curve's points: put them back
        tubeGizmoCancel();
        gizmo_.pivot = gizmo_.startPivot; // (the drag carried the gizmo along)
        gizmo_.handle = GizmoHandle::None;
        gizmo_.readout.clear();
        drag_ = Drag::None;
        return true;
    }
    tubeCancel();
    return true;
}

void App::tubeCancel() {
    TubeDrag& d = tubeDrag_;
    if (d.pushing) {
        curvePushRestore();
        curvePush_ = {};
        d = {};
        drag_ = Drag::None;
        status_ = "Push along curve: cancelled";
        return;
    }
    if (!d.drawing && d.changed) {
        doc_.mesh = std::move(d.before);
        doc_.mesh.topologyDirty = true;
        doc_.bvhDirty = true;
    }
    status_ = d.drawing ? "Tube: stroke dropped" : "Tube: point put back";
    d = {};
    drag_ = Drag::None;
}

void App::drawTubeOverlay() {
    const CanvasRect cr = canvasRect();
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    const float s = uiScale_;
    dl->PushClipRect(ImVec2(cr.x, cr.y), ImVec2(cr.x + cr.w, cr.y + cr.h), true);
    const TubeDrag& d = tubeDrag_;
    if (drag_ == Drag::Tube && d.lasso && d.path.size() > 1) { // the loop being drawn
        dl->AddPolyline(d.path.data(), int(d.path.size()), theme::u32(theme::accent), ImDrawFlags_Closed, 1.5f * s);
    }
    {   // A Curve Part moving shows the tube it will make: point dragged, gizmo, Thickness slider.
        const TubeShape* ghost = nullptr;
        if (tubeActive() && doc_.mesh.tube.curve) {
            if (drag_ == Drag::Tube && d.changed) ghost = &d.preview;
            else if (tubeGizmo_.on && tubeGizmo_.changed) ghost = &tubeGizmo_.preview;
            else if (tubeThickEdit_ > 0.0f) ghost = &doc_.mesh.tube;
        }
        if (ghost && ghost->points.size() >= 2 && tubeValidate(*ghost).empty()) {
            float length = 0.0f;
            for (size_t k = 1; k < ghost->points.size(); ++k) length += glm::distance(ghost->points[k - 1].position, ghost->points[k].position);
            const glm::mat4 view = camera_.view();
            const glm::vec3 right = glm::normalize(glm::vec3(view[0][0], view[1][0], view[2][0]));
            const std::vector<TubeSample> line = tubeCenterline(*ghost, std::max(tubeEdgeLength(*ghost), length / 300.0f));
            const ImU32 fill = IM_COL32(205, 170, 140, 90);
            for (const TubeSample& smp : line) {
                ImVec2 c, e;
                if (!gizmoProject(smp.position, c) || !gizmoProject(smp.position + right * smp.radius, e)) continue;
                dl->AddCircleFilled(c, std::max(std::hypot(e.x - c.x, e.y - c.y), 1.0f), fill, 20);
            }
        }
    }
    if (drag_ == Drag::Tube && d.drawing && d.ring && d.screen.size() >= 2) { // Ring: the line the plane goes through
        const ImVec2 a(d.screen.front().x, d.screen.front().y), b(d.screen.back().x, d.screen.back().y);
        dl->AddLine(a, b, IM_COL32(0, 0, 0, 120), 4.5f * s);
        dl->AddLine(a, b, theme::u32(theme::accent), 2.5f * s);
        dl->AddCircleFilled(a, 4.0f * s, theme::u32(theme::accent));
        dl->AddCircleFilled(b, 4.0f * s, theme::u32(theme::accent));
        dl->AddText(ImVec2(b.x + 8.0f * s, b.y + 8.0f * s), theme::u32(theme::accent), tr("Ring: let go to wrap round the model"));
        dl->PopClipRect();
        return;
    }
    if (drag_ == Drag::Tube && d.drawing) { // the trail: the tube's silhouette as the pen moves
        const ImU32 fill = IM_COL32(205, 170, 140, 150), edge = theme::u32(theme::accent);
        for (const ImVec4& p : d.screen) dl->AddCircleFilled(ImVec2(p.x, p.y), std::max(p.z, 1.0f), fill, 20);
        for (size_t i = 1; i < d.screen.size(); ++i)
            dl->AddLine(ImVec2(d.screen[i - 1].x, d.screen[i - 1].y), ImVec2(d.screen[i].x, d.screen[i].y), edge, 1.5f * s);
        dl->PopClipRect();
        return;
    }
    // The control points of the active Tube Part (and, while drawing tubes, of every visible one).
    const bool hoverOk = !ImGui::GetIO().WantCaptureMouse && cr.contains(mouseX_, mouseY_) && drag_ == Drag::None;
    int hoverPart = -1;
    const int hover = hoverOk && tubeGrabsPoints(inputMods()) ? tubePointAt(mouseX_, mouseY_, &hoverPart) : -1;
    const std::vector<int> selected = tubeSelectedPoints();
    // Points style: the span the next click would add, from the line's last point to the pointer.
    if (tubeDraw_ && tubePoints_ && hoverOk && tubePolyPart_ && tubeActive() && doc_.partIndex(tubePolyPart_) == doc_.activePart) {
        ImVec2 last;
        if (gizmoProject(doc_.mesh.tube.points.back().position, last))
            dl->AddLine(last, ImVec2(mouseX_, mouseY_), theme::u32(theme::accent), 1.5f * s);
    }
    for (int i = 0; i < doc_.partCount(); ++i) {
        if ((i != doc_.activePart && !tubeDraw_) || !doc_.parts[size_t(i)].visible) continue;
        const TubeShape& t = doc_.partMesh(i).tube;
        const bool active = i == doc_.activePart;
        ImVec2 prev;
        bool havePrev = false;
        for (size_t k = 0; k < t.points.size(); ++k) {
            ImVec2 p;
            if (!gizmoProject(t.points[k].position, p)) {
                havePrev = false;
                continue;
            }
            if (havePrev) dl->AddLine(prev, p, IM_COL32(120, 200, 255, active ? 110 : 60), 1.0f * s);
            prev = p;
            havePrev = true;
        }
        for (size_t k = 0; k < t.points.size(); ++k) {
            ImVec2 p;
            if (!gizmoProject(t.points[k].position, p)) continue;
            const bool sel = active && std::binary_search(selected.begin(), selected.end(), int(k));
            const bool hot = int(k) == hover && i == hoverPart;
            const ImU32 col = hot ? ((inputMods() & SDL_KMOD_ALT) ? IM_COL32(255, 90, 80, 240) : IM_COL32(120, 200, 255, 240))
                              : sel ? IM_COL32(255, 170, 60, 240)
                                    : IM_COL32(235, 235, 235, active ? 220 : 120);
            const float rad = (hot || sel ? 4.5f : 3.5f) * s;
            if (sharpPoint(t, k)) { // a corner: a square handle (a smooth point is round)
                const ImVec2 lo(p.x - rad, p.y - rad), hi(p.x + rad, p.y + rad);
                dl->AddRectFilled(lo, hi, col);
                dl->AddRect(lo, hi, IM_COL32(20, 20, 20, 200), 0.0f, 0, 1.0f * s);
                continue;
            }
            dl->AddCircleFilled(p, rad, col, 12);
            dl->AddCircle(p, rad, IM_COL32(20, 20, 20, 200), 12, 1.0f * s);
        }
    }
    // The selected points' Bezier handles: a line from the dot to a diamond at each end.
    for (const TubeHandle& h : tubeShownHandles()) {
        ImVec2 a, b;
        if (!gizmoProject(doc_.mesh.tube.points[size_t(h.point)].position, a) || !gizmoProject(h.end, b)) continue;
        const bool held = drag_ == Drag::Tube && d.handle == h.side && d.point == h.point;
        const bool hot = held || (hoverOk && std::hypot(mouseX_ - b.x, mouseY_ - b.y) <= 11.0f * s);
        const ImU32 col = hot ? IM_COL32(120, 200, 255, 255) : IM_COL32(255, 210, 110, 240);
        const float rad = (hot ? 6.0f : 5.0f) * s;
        dl->AddLine(a, b, col, 1.5f * s);
        dl->AddQuadFilled(ImVec2(b.x, b.y - rad), ImVec2(b.x + rad, b.y), ImVec2(b.x, b.y + rad), ImVec2(b.x - rad, b.y), col);
        dl->AddQuad(ImVec2(b.x, b.y - rad), ImVec2(b.x + rad, b.y), ImVec2(b.x, b.y + rad), ImVec2(b.x - rad, b.y), IM_COL32(20, 20, 20, 220), 1.0f * s);
    }
    // Draw Tube's cursor: how thick the tube will be.
    if (tubeDraw_ && hoverOk && hover < 0)
        dl->AddCircle(ImVec2(mouseX_, mouseY_), tubeSizePx_, theme::u32(theme::accent), 32, 1.5f * s);
    dl->PopClipRect();
}

} // namespace sf
