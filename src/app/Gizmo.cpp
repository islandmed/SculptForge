// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Transform gizmo (Move W / Scale E / Rotate R / All Shift+W, Q back to Draw): a gizmo at the pivot with axis arrows,
// plane squares and a free-move centre (Move), rings and a view ring (Rotate), axis balls and a uniform centre (Scale);
// All has every handle at once (shafts with a scale ball and a move cone inside the rings, even-scale tabs outermost).
// Dragging a handle transforms the active Part, or only its unmasked part (posing), through a
// TransformSession (core/MeshTransform.h): every frame recomputes from the drag's start, so nothing drifts, and
// the release makes one undo step per Part. Shift snaps (15 degrees, the grid, 10%), Alt+drag a square or the centre moves the
// pivot only, Alt+drag an arrow aims the axes at the pointer and Alt+drag a ring turns them (the model never moves), Alt+click on the model puts the pivot there. A scale ball's modifiers (wacom on Discord):
// Alt+drag scales from the opposite side, Ctrl+drag clips flat along the axis, Ctrl+Shift+drag inflates; Ctrl+drag copies
// with move handles only. Resting on a handle shows those keys. The Transform gizmo panel adds numeric entry.
#include "app/App.h"
#include "app/Ui.h"
#include "core/FigurePose.h"
#include "core/PolySymmetry.h"
#include "core/UndoBatch.h"

#include <IconsLucide.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <limits>
#include <utility>

namespace sf {

namespace {

bool ctrlDown(SDL_Keymod mod) { return (mod & (SDL_KMOD_CTRL | SDL_KMOD_GUI)) != 0; } // as App.cpp

constexpr const char* kPath = "Transform > Gizmo";
constexpr float kBaseRadiusPx = 105.0f;   // arrow length / ring radius on screen, before Gizmo handle size
constexpr float kViewRing = 1.22f;   // the view ring, relative to the others
constexpr float kPickPx = 8.0f;
constexpr float kSnapDegrees = 15.0f;

namespace ga = gizmo_all;

using H = App::GizmoHandle;
static_assert(int(H::MoveView) == ga::MoveView && int(H::RotateView) == ga::RotateView &&
              int(H::ScaleUniform) == ga::ScaleUniform && int(H::Count) == ga::ScaleUniform + 1,
              "app/GizmoAll.h numbers the handles as App::GizmoHandle");

int axisOf(H h) {
    switch (h) {
    case H::MoveX: case H::PlaneYZ: case H::RotateX: case H::ScaleX: return 0;
    case H::MoveY: case H::PlaneXZ: case H::RotateY: case H::ScaleY: return 1;
    case H::MoveZ: case H::PlaneXY: case H::RotateZ: case H::ScaleZ: return 2;
    default: return -1;
    }
}
bool isMove(H h) { return h >= H::MoveX && h <= H::MoveView; }
bool isRotate(H h) { return h >= H::RotateX && h <= H::RotateView; }
bool isScale(H h) { return h >= H::ScaleX && h <= H::ScaleUniform; }

ImU32 axisColor(int axis, float alpha = 1.0f) {
    const int a = int(alpha * 255.0f);
    switch (axis) {
    case 0: return IM_COL32(232, 76, 72, a);
    case 1: return IM_COL32(118, 204, 82, a);
    case 2: return IM_COL32(72, 140, 238, a);
    default: return IM_COL32(222, 222, 222, a);
    }
}
constexpr ImU32 kHot = IM_COL32(255, 214, 92, 255);
constexpr ImU32 kOutline = IM_COL32(0, 0, 0, 150); // round every handle: they read on light backgrounds too

ImU32 withAlpha(ImU32 c, float alpha) { return (c & 0x00ffffffu) | (ImU32(std::clamp(alpha, 0.0f, 1.0f) * float(c >> 24)) << 24); }

ImU32 lighter(ImU32 c, float t) { // toward white, alpha kept
    auto ch = [&](int sh) { const float v = float((c >> sh) & 0xff); return ImU32(v + (255.0f - v) * t) << sh; };
    return ch(0) | ch(8) | ch(16) | (c & 0xff000000u);
}

// The handles' shapes (fenix's design: thin shafts, solid cones and balls, room between them). A cone from base to
// tip, half as wide as w, its lit half lighter so it reads as solid.
void drawCone(ImDrawList* dl, ImVec2 base, ImVec2 tip, float w, ImU32 col, float s) {
    const float dx = tip.x - base.x, dy = tip.y - base.y, len = std::sqrt(dx * dx + dy * dy);
    if (len < 1e-3f) return;
    const ImVec2 n(-dy / len * w, dx / len * w), d(dx / len, dy / len), m(base.x - d.x * 1.5f * s, base.y - d.y * 1.5f * s);
    const ImVec2 l(base.x + n.x, base.y + n.y), r(base.x - n.x, base.y - n.y);
    const float o = 1.4f * s; // the outline: the same cone a little bigger, under it
    dl->AddTriangleFilled(ImVec2(tip.x + d.x * o, tip.y + d.y * o), ImVec2(l.x + n.x / w * o - d.x * o, l.y + n.y / w * o - d.y * o),
                          ImVec2(r.x - n.x / w * o - d.x * o, r.y - n.y / w * o - d.y * o), kOutline);
    dl->AddTriangleFilled(tip, l, m, col);
    dl->AddTriangleFilled(tip, m, r, lighter(col, 0.28f));
}

void drawBall(ImDrawList* dl, ImVec2 at, float radius, ImU32 col, float s) {
    dl->AddCircleFilled(at, radius + 1.4f * s, kOutline, 24);
    dl->AddCircleFilled(at, radius, col, 24);
    dl->AddCircleFilled(ImVec2(at.x - radius * 0.32f, at.y - radius * 0.32f), radius * 0.38f, withAlpha(lighter(col, 0.6f), 0.8f), 12);
}

float gLine = 1.0f; // Preferences > Gizmo > Line weight, for the frame being drawn (drawGizmo sets it; the UI is one thread)

void drawShaft(ImDrawList* dl, ImVec2 a, ImVec2 b, ImU32 col, float s) {
    dl->AddLine(a, b, kOutline, (2.0f * gLine + 2.0f) * s);
    dl->AddLine(a, b, col, 2.0f * gLine * s);
}

float dist2(ImVec2 a, ImVec2 b) { return (a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y); }

float segmentDistance(ImVec2 p, ImVec2 a, ImVec2 b) {
    const float vx = b.x - a.x, vy = b.y - a.y, l2 = vx * vx + vy * vy;
    float t = l2 > 0.0f ? ((p.x - a.x) * vx + (p.y - a.y) * vy) / l2 : 0.0f;
    t = std::clamp(t, 0.0f, 1.0f);
    return std::sqrt(dist2(p, ImVec2(a.x + vx * t, a.y + vy * t)));
}

bool insideQuad(ImVec2 p, const ImVec2 q[4]) {
    bool in = false;
    for (int i = 0, j = 3; i < 4; j = i++)
        if ((q[i].y > p.y) != (q[j].y > p.y) && p.x < (q[j].x - q[i].x) * (p.y - q[i].y) / (q[j].y - q[i].y) + q[i].x)
            in = !in;
    return in;
}

// Parameter along the line (p, a) of the point nearest to the ray (o, d).
bool rayLineParam(const glm::vec3& o, const glm::vec3& d, const glm::vec3& p, const glm::vec3& a, float& s) {
    const glm::vec3 w = o - p;
    const float b = glm::dot(d, a), c = glm::dot(d, w), e = glm::dot(a, w);
    const float den = 1.0f - b * b; // |d| = |a| = 1
    if (den < 1e-6f) return false;
    s = (e - b * c) / den;
    return true;
}

bool rayPlane(const glm::vec3& o, const glm::vec3& d, const glm::vec3& p, const glm::vec3& n, glm::vec3& hit) {
    const float den = glm::dot(d, n);
    if (std::abs(den) < 1e-6f) return false;
    const float t = glm::dot(p - o, n) / den;
    hit = o + d * t;
    return true;
}

// A step for Shift-snapped moves: 1, 2 or 5 times a power of ten near a twentieth of the size.
float gridStep(float size) {
    if (!(size > 0.0f)) return 0.1f;
    const float raw = size / 20.0f;
    const float p = std::pow(10.0f, std::floor(std::log10(raw)));
    const float m = raw / p;
    return p * (m < 1.5f ? 1.0f : m < 3.5f ? 2.0f : m < 7.5f ? 5.0f : 10.0f);
}

float snapTo(float v, float step) { return step > 0.0f ? std::round(v / step) * step : v; }

std::string vecText(const glm::vec3& v) {
    char buf[96];
    std::snprintf(buf, sizeof buf, "%g,%g,%g", double(v.x), double(v.y), double(v.z));
    return buf;
}

// Axes with Y along the surface normal.
glm::mat3 frameFromNormal(const glm::vec3& normal) {
    const glm::vec3 y = glm::normalize(normal);
    const glm::vec3 x = glm::normalize(glm::cross(y, std::abs(y.z) < 0.9f ? glm::vec3(0, 0, 1) : glm::vec3(1, 0, 0)));
    return glm::mat3(x, y, glm::cross(x, y));
}

} // namespace

// ---------------------------------------------------------------------------
// Actions
// ---------------------------------------------------------------------------

void App::registerGizmoActions() {
    auto add = [this](const char* id, const char* label, const char* icon, const char* palette, const char* shortcut,
                      std::function<void()> run, std::function<bool()> checked, const char* description) {
        Action a;
        a.id = id;
        a.label = label;
        a.icon = icon;
        a.palette = palette;
        a.shortcut = shortcut;
        a.run = std::move(run);
        a.checked = std::move(checked);
        a.description = description;
        actions_.add(std::move(a));
    };
    auto mode = [this](GizmoMode m) {
        return [this, m] {
            if (drag_ == Drag::Guide) return;
            std::string guides = leaveGuides(); // (the buttons and keys, not setGizmoMode: Guides calls that itself)
            if (m == GizmoMode::Off) { // Draw: the brushes sculpt again, so the Face group brush ends (the gizmo modes end it in syncFaceGroupMode)
                const std::string faceGroup = leaveFaceGroup();
                if (!faceGroup.empty()) guides += guides.empty() ? faceGroup : " and " + faceGroup;
            }
            setGizmoMode(gizmo_.mode == m && m != GizmoMode::Off ? GizmoMode::Off : m);
            if (!guides.empty()) status_ = "Left " + guides + ". " + status_;
        };
    };
    auto is = [this](GizmoMode m) { return [this, m] { return gizmo_.mode == m; }; };
    add("tool.draw", "Draw", ICON_LC_PENCIL, "Transform", "Q", mode(GizmoMode::Off), is(GizmoMode::Off),
        "Draw mode: brushes sculpt and paint (leaves the Gizmo).");
    add("tool.move", "Move", ICON_LC_MOVE, "Transform", "W", mode(GizmoMode::Move), is(GizmoMode::Move),
        "Gizmo, Move: drag an arrow to move along an axis, a square to move in a plane, the centre to move in "
        "the view. Masked parts stay; Shift snaps to the grid; Alt+drag an arrow turns only the gizmo toward the pointer "
        "(Ctrl: 15 degree steps), Alt+drag a square or the centre moves only the gizmo. W again: back to Draw.");
    add("tool.scale", "Scale", ICON_LC_SCALING, "Transform", "E", mode(GizmoMode::Scale), is(GizmoMode::Scale),
        "Gizmo, Scale: drag a ball to stretch along an axis or the centre to scale evenly (right or up: bigger). "
        "Shift snaps to 10% steps; Alt+drag a ball keeps the opposite side, Ctrl+drag clips flat, Ctrl+Shift+drag inflates. "
        "E again: back to Draw.");
    add("tool.rotate", "Rotate", ICON_LC_ROTATE_CW, "Transform", "R", mode(GizmoMode::Rotate), is(GizmoMode::Rotate),
        "Gizmo, Rotate: drag a ring to turn about that axis, the outer ring to turn in the view. Mask the body "
        "and put the pivot at a joint to pose a limb. Shift snaps to 15 degrees. R again: back to Draw.");
    add("tool.gizmo_all", "All", ICON_LC_AXIS_3D, "Transform", "Shift+W", mode(GizmoMode::All), is(GizmoMode::All),
        "Gizmo, All: move, rotate and scale handles at once. Arrows and squares move, the centre moves in the view, "
        "rings turn, the ball on each axis stretches along it and the four outer tabs scale evenly. Shift "
        "snaps. Shift+W again: back to Draw.");
    add("gizmo.reset_pivot", "Reset", ICON_LC_LOCATE_FIXED, kPath, "", [this] { resetGizmoPivot(); }, nullptr,
        "Put the gizmo back at the centre of what moves (the Part, or its unmasked part) with world axes.");
    add("gizmo.reset_orient", "Reset gizmo orientation", ICON_LC_ROTATE_CCW, kPath, "", [this] { resetGizmoOrientation(); },
        nullptr,
        "Turn the gizmo's axes back to the world's (or the surface's, with Surface) after Alt+drag turned them. The pivot "
        "and the model stay where they are.");
    add("gizmo.pivot_unmasked", "Unmasked centre", ICON_LC_LOCATE_FIXED, kPath, "", [this] { setGizmoPivotKind(0); },
        [this] { return gizmo_.pivotKind == 0; },
        "Pivot at the centre of what moves: the Part, or its unmasked part (the default).");
    add("gizmo.pivot_mass", "Centre of mass", ICON_LC_LOCATE_FIXED, kPath, "", [this] { setGizmoPivotKind(1); },
        [this] { return gizmo_.pivotKind == 1; },
        "Pivot at the centre of mass: where the Part's surface balances (every triangle by its area), whatever the mask.");
    add("gizmo.pivot_masked", "Masked centre", ICON_LC_LOCATE_FIXED, kPath, "", [this] { setGizmoPivotKind(2); },
        [this] { return gizmo_.pivotKind == 2; },
        "Pivot at the centre of the masked zone (the middle of its bounds). With nothing masked it stays at the centre of what moves.");
    add("gizmo.pivot_border", "Mask border centre", ICON_LC_LOCATE_FIXED, kPath, "", [this] { setGizmoPivotKind(3); },
        [this] { return gizmo_.pivotKind == 3; },
        "Pivot at the centre of the mask's border, the ring where masked meets free: turn a limb about its joint. With no "
        "mask border it stays at the centre of what moves.");
    add("gizmo.center_origin", "Center on origin", ICON_LC_CROSSHAIR, kPath, "", [this] { originMove("center_origin"); }, nullptr,
        "Move the Part so the centre of its bounding box sits at the world origin 0,0,0, as one undo step (with "
        "All Parts: every visible Part together, keeping how they sit to each other).");
    add("gizmo.drop_floor", "Drop to floor", ICON_LC_ARROW_DOWN_TO_LINE, kPath, "", [this] { originMove("drop_floor"); }, nullptr,
        "Move the Part straight down (or up) until its lowest point rests on the floor, Y = 0, as one undo step "
        "(with All Parts: every visible Part together).");
    add("gizmo.snap_pivot", "To Surface", ICON_LC_CROSSHAIR, kPath, "",
        [this] {
            gizmo_.snapNext = !gizmo_.snapNext;
            if (gizmo_.snapNext) status_ = "Click on the model to put the pivot there";
        },
        [this] { return gizmo_.snapNext; },
        "Put the pivot on the surface: click this, then click the model (or Alt+click the model at any time). With "
        "Surface orientation the axes follow the surface there (Y along the normal).");
    add("gizmo.orient_world", "World", ICON_LC_GLOBE, kPath, "",
        [this] {
            gizmo_.orientSurface = false;
            gizmo_.turned = false;
            if (polyMode_) gizmo_.polyLocal = false;
        },
        [this] { return !gizmo_.orientSurface && !(polyMode_ && gizmo_.polyLocal); },
        "The gizmo's axes are the world's X, Y and Z.");
    add("gizmo.orient_surface", "Surface", ICON_LC_LOCATE, kPath, "",
        [this] {
            if (polyMode_) { // the selection's average normal (the default there)
                gizmo_.polyLocal = true;
                gizmo_.orientSurface = false;
                gizmo_.centreKey = ~uint64_t(0);
                return;
            }
            gizmo_.orientSurface = true;
            gizmo_.turned = false;
            gizmo_.frame = frameFromNormal(gizmo_.surfaceNormal);
        },
        [this] { return gizmo_.orientSurface || (polyMode_ && gizmo_.polyLocal); },
        "The gizmo's axes follow the surface where the pivot was snapped (Y along the normal) and turn with your "
        "rotations, for moving a part along itself. In Polygon mode: the average normal of the selected points, edges "
        "or faces, so Move and Scale work along a curved or angled surface (on by default; World: the world's axes).");
    add("gizmo.use_mask", "Mask", ICON_LC_DROPLET, kPath, "", [this] { gizmo_.useMask = !gizmo_.useMask; },
        [this] { return gizmo_.useMask; },
        "Masked parts stay where they are and partly masked parts move partly (on by default). Off: the whole "
        "Part moves whatever the mask.");
    add("gizmo.all", "All Parts", ICON_LC_LAYERS, kPath, "", [this] { gizmo_.all = !gizmo_.all; },
        [this] { return gizmo_.all; },
        "Transform every visible Part together. Each Part gets its own undo step.");
    add("gizmo.arrows_outside", "Arrows outside", ICON_LC_MOVE_DIAGONAL, kPath, "",
        [this] { uiPrefs_.gizmoArrowsOutside = !uiPrefs_.gizmoArrowsOutside; }, [this] { return uiPrefs_.gizmoArrowsOutside; },
        "All mode: the move arrows' heads stand outside the rings, at the end of each axis, instead of inside them (off by "
        "default). Grabbing follows what is drawn.");
    add("gizmo.duplicate", "Duplicate on drag", ICON_LC_COPY, kPath, "", [this] { gizmo_.duplicate = !gizmo_.duplicate; },
        [this] { return gizmo_.duplicate; },
        "Each drag of a move handle copies the unmasked part inside the Part first (a new face group; the original stays "
        "where it was, masked) and moves the copy. Ctrl+drag a move handle does the same once, without this switch.");
    add("gizmo.folder", "Folder", ICON_LC_FOLDER, kPath, "", [this] { gizmo_.folder = !gizmo_.folder; },
        [this] { return gizmo_.folder; },
        "Transform the visible Parts in the active Part's folder together (Parts list folders). Each Part gets its "
        "own undo step.");
    commands_.add({"gizmo_look", "Sets the Transform gizmo's look (needs the app, not the CLI): handle size, line weight, opacity, fade.",
                   {{"size", ParamSpec::Type::Number, "Handle size, 70 to 160 (%).", false},
                    {"line", ParamSpec::Type::Number, "Line weight, 50 to 200 (%).", false},
                    {"opacity", ParamSpec::Type::Number, "Opacity, 30 to 100 (%).", false},
                    {"fade", ParamSpec::Type::Bool, "Fade the gizmo while a handle is dragged.", false},
                    {"fade_to", ParamSpec::Type::Number, "Opacity left while dragging, 20 to 80 (%).", false},
                    {"reset", ParamSpec::Type::Bool, "Back to the defaults first.", false}},
                   [this](Document&, const Args& a) -> CommandResult {
                       UiPrefs& p = uiPrefs_;
                       if (argBool(a, "reset", false)) {
                           p.gizmoSize = p.gizmoLineWeight = p.gizmoOpacity = 1.0f;
                           p.gizmoFadeWhileDragging = true;
                           p.gizmoFadeTo = 0.5f;
                       }
                       p.gizmoSize = std::clamp(float(argNumber(a, "size", p.gizmoSize * 100.0)) / 100.0f, 0.7f, 1.6f);
                       p.gizmoLineWeight = std::clamp(float(argNumber(a, "line", p.gizmoLineWeight * 100.0)) / 100.0f, 0.5f, 2.0f);
                       p.gizmoOpacity = std::clamp(float(argNumber(a, "opacity", p.gizmoOpacity * 100.0)) / 100.0f, 0.3f, 1.0f);
                       p.gizmoFadeWhileDragging = argBool(a, "fade", p.gizmoFadeWhileDragging);
                       p.gizmoFadeTo = std::clamp(float(argNumber(a, "fade_to", p.gizmoFadeTo * 100.0)) / 100.0f, 0.2f, 0.8f);
                       return {true, "Gizmo look set"};
                   }});
    commands_.add({"gizmo_mode", "Sets the Transform gizmo's mode (needs the app, not the CLI).",
                   {{"mode", ParamSpec::Type::String, "draw (no gizmo), move, scale, rotate or all (every handle at once).", true}},
                   [this](Document&, const Args& a) -> CommandResult {
                       const std::string m = argString(a, "mode");
                       const GizmoMode mode = m == "move" ? GizmoMode::Move : m == "scale" ? GizmoMode::Scale
                                              : m == "rotate" ? GizmoMode::Rotate : m == "all" ? GizmoMode::All
                                              : m == "draw" || m == "off" ? GizmoMode::Off : GizmoMode(-1);
                       if (int(mode) < 0) return {false, "mode is draw, move, scale, rotate or all"};
                       if (drag_ == Drag::Gizmo) return {false, "A gizmo drag is under way"};
                       setGizmoMode(mode);
                       return {true, "Gizmo: " + m};
                   }});
}

void App::setGizmoMode(GizmoMode mode) {
    if (drag_ == Drag::Gizmo) return;
    // Draw / Move / Scale / Rotate leave Draw Tube and Append > Insert. The gizmo edits a Tube Part's points, so
    // entering it, and leaving it with Q, stays on that Part (artist-qa 11-24: Q used to drop back to the sculpted
    // Part and hide the curve's controls); a brush or Esc still goes back to the Part sculpted before it.
    const int keepReturn = tubeReturnPart_;
    if (tubeActive()) tubeReturnPart_ = -1;
    std::string left = leaveDrawModes();
    if (tubeActive()) tubeReturnPart_ = keepReturn;
    // Polygon mode stays on whatever the gizmo does: Draw only puts it away (Esc, the button or a brush leaves).
    gizmo_.mode = mode;
    gizmo_.snapNext = false;
    gizmo_.hover = GizmoHandle::None;
    status_ = mode == GizmoMode::Move     ? "Move: drag the arrows, squares or centre (Alt+drag: the gizmo only, an arrow turns it)"
              : mode == GizmoMode::Scale  ? "Scale: drag a ball or the centre (Shift: 10% steps)"
              : mode == GizmoMode::Rotate ? "Rotate: drag a ring (Shift: 15 degrees); mask first to pose a part"
              : mode == GizmoMode::All    ? "All: arrows and squares move, rings turn, balls and the outer tabs scale"
                                          : polyMode_ ? "Gizmo off: still in Polygon mode (Esc leaves)"
                                          : "Draw";
    if (!left.empty()) status_ = "Left " + left + ". " + status_;
    if (mode != GizmoMode::Off) {
        doc_.syncBvh();
        updateGizmoPivot();
    }
}

// ---------------------------------------------------------------------------
// Pivot
// ---------------------------------------------------------------------------

std::vector<int> App::gizmoTargets() const {
    std::vector<int> out;
    const uint32_t folder = doc_.activePartInfo().folder;
    for (int i = 0; i < doc_.partCount(); ++i) {
        const bool visible = doc_.parts[size_t(i)].visible;
        const bool together = gizmo_.all || (gizmo_.folder && folder && doc_.parts[size_t(i)].folder == folder);
        if (i == doc_.activePart ? visible : together && visible) out.push_back(i);
    }
    return out;
}

// What the Gizmo moves: the active Part, its mask, a Tube's selected points, Polygon mode's selection.
uint64_t App::gizmoMaskKey() const {
    uint64_t maskKey = doc_.activePartInfo().id;
    const auto& mask = doc_.mesh.mask;
    double sum = 0.0;
    for (size_t v = 0; v < mask.size(); v += 1 + mask.size() / 65536) sum += double(mask[v]) * double(v % 97 + 1);
    maskKey = maskKey * 1000003u ^ uint64_t(sum * 1024.0) ^ uint64_t(mask.size()) << 40;
    if (tubeActive()) // a Tube Part: the gizmo moves its selected points, so a new selection is a new thing to move
        for (const int i : tubeSelectedPoints()) maskKey = (maskKey ^ uint64_t(i + 1)) * 1099511628211ull;
    if (polyMode_ && !doc_.polySelection.empty()) maskKey ^= doc_.polySelection.revision * 0x9e3779b97f4a7c15ull;
    return maskKey;
}

void App::updateGizmoPivot() {
    if (glm::vec3 c; !gizmo_.all && !gizmo_.folder && skeletonGizmoPivot(c)) { // Pose joints: the selected joint (PanelSkeleton.cpp)
        gizmo_.pivot = c;
        gizmo_.pivotPlaced = false;
        return;
    }
    // Pose all Parts: the Gizmo is the member's to place for the whole pose. A new pose starts from the centre; after that a
    // mask change, a stroke or an undo never moves it (it used to fall back to the new mask's centre, or the origin when
    // nothing was left unmasked).
    const bool posing = figurePoseEditing(doc_);
    if (posing != (gizmo_.poseSession != 0) || (posing && gizmo_.poseSession != doc_.activePartInfo().id)) {
        gizmo_.poseSession = posing ? doc_.activePartInfo().id : 0;
        gizmo_.pivotPlaced = false;
        gizmo_.centreKey = ~uint64_t(0);
    }
    // Recomputed only when the scene changes: a new undo step, another Part, the options.
    uint64_t key = uint64_t(doc_.activePartInfo().id) * 1000003u ^ doc_.undo.revision() * 7919u ^
                   doc_.mesh.vertexCount() * 31u ^ (gizmo_.all ? 2u : 0u) ^ (gizmo_.useMask ? 4u : 0u) ^
                   (gizmo_.folder ? 8u + uint64_t(doc_.activePartInfo().folder) * 16u : 0u) ^
                   uint64_t(doc_.partCount()) << 48;
    if (gizmo_.all || gizmo_.folder)
        for (int i = 0; i < doc_.partCount(); ++i)
            key = key * 1099511628211ull ^ doc_.partUndo(i).revision() ^ (doc_.parts[size_t(i)].visible ? 1u : 0u);
    // Polygon mode: the selection is what moves (PanelPolygon.cpp), so a new selection is a new centre.
    const bool bySelection = polyMode_ && !doc_.polySelection.empty();
    if (bySelection) key = key * 1099511628211ull ^ (doc_.polySelection.revision * 2654435761ull + 17u);
    if (bySelection && gizmo_.polyLocal) key ^= 0x5bd1e995ull; // (the axes switch)
    key = key * 1099511628211ull ^ uint64_t(gizmo_.pivotKind + 1); // (the pivot menu)
    if (key == gizmo_.centreKey && !tubeActive()) return; // (a Tube Part's selection of points is read every time)
    gizmo_.centreKey = key;
    // Polygon mode's axes: Y along the selection's average normal (in the scene, with the Part's place).
    gizmo_.selFrameOn = false;
    if (bySelection && gizmo_.polyLocal) {
        const glm::vec3 n = polySelectionNormal(doc_.polySelection, doc_.mesh);
        if (glm::length(n) > 0.5f) {
            const glm::mat3 lin(doc_.activePartInfo().transform);
            const glm::vec3 w = glm::determinant(lin) != 0.0f ? glm::transpose(glm::inverse(lin)) * n : n; // (a normal turns with the inverse transpose)
            if (glm::length(w) > 1e-6f) {
                gizmo_.selFrame = frameFromNormal(w);
                gizmo_.selFrameOn = true;
            }
        }
    }
    // A new mask (or another Part) means a new part to move: follow its centre again.
    const uint64_t maskKey = gizmoMaskKey();
    if (maskKey != gizmo_.maskKey) {
        gizmo_.maskKey = maskKey;
        if (!posing) gizmo_.pivotPlaced = false; // (a pose keeps a placed Gizmo through new masks)
    }
    if (gizmo_.pivotPlaced) return;
    if (glm::vec3 c; !gizmo_.all && !gizmo_.folder && tubeGizmoPivot(c)) { // the selected points' centre
        gizmo_.pivot = c;
        return;
    }
    AABB box;
    const PivotKind kind = PivotKind(std::clamp(gizmo_.pivotKind, 0, 3));
    bool pivotFellBack = false;
    for (int i : bySelection ? std::vector<int>{doc_.activePart} : gizmoTargets()) { // (the selection: the active Part only)
        const Mesh& m = doc_.partMesh(i);
        if (m.vertexCount() == 0) continue;
        const std::vector<float> weights = bySelection ? doc_.polySelection.weights(m) : transformWeights(m, gizmo_.useMask, 0.0f);
        AABB local = transformBounds(m, weights);
        if (kind != PivotKind::Unmasked && !bySelection) { // the pivot menu: the mask's zone, its border, or the centre of mass
            const AABB at = pivotBounds(m, kind, weights);
            if (at.valid()) local = at;
            else if (i == doc_.activePart) pivotFellBack = true; // (no mask, or nothing masked: the centre of what moves)
        }
        const glm::mat4& t = doc_.parts[size_t(i)].transform; // (a linked copy's place in the scene)
        for (int c = 0; c < 8 && local.valid(); ++c)
            box.expand(glm::vec3(t * glm::vec4(c & 1 ? local.max.x : local.min.x, c & 2 ? local.max.y : local.min.y,
                                               c & 4 ? local.max.z : local.min.z, 1.0f)));
    }
    if (box.valid()) gizmo_.pivot = box.center();
    else if (!posing) gizmo_.pivot = glm::vec3(0.0f); // (a pose with nothing unmasked keeps the Gizmo where it was)
    if (pivotFellBack && kind != PivotKind::Mass)
        status_ = kind == PivotKind::Masked ? "Nothing is masked: the pivot stays at the centre of what moves"
                                            : "No mask border here: the pivot stays at the centre of what moves";
}

// Origin tools: center_on_origin / drop_to_floor on what the gizmo moves, then the gizmo follows the Part again.
void App::originMove(const char* which) {
    Args args;
    if (gizmo_.all) args["all"] = true;
    else if (gizmo_.folder && doc_.activePartInfo().folder) args["folder"] = true;
    runCommand(std::string(which) == "center_origin" ? "center_on_origin" : "drop_to_floor", args);
    gizmo_.pivotPlaced = false;
    gizmo_.centreKey = ~uint64_t(0);
}

void App::resetGizmoPivot() {
    gizmo_.pivotPlaced = false;
    gizmo_.turned = false;
    gizmo_.orientSurface = false;
    gizmo_.frame = glm::mat3(1.0f);
    gizmo_.centreKey = ~uint64_t(0);
    updateGizmoPivot();
    status_ = polyMode_ && gizmo_.polyLocal ? "Pivot at the centre, axes along the selection" : "Pivot at the centre, world axes";
}

void App::setGizmoPivotKind(int kind) {
    gizmo_.pivotKind = std::clamp(kind, 0, 3);
    gizmo_.pivotPlaced = false; // the menu puts the pivot where it says; a later Alt+drag or Alt+click still places it by hand
    gizmo_.centreKey = ~uint64_t(0);
    status_ = std::string("Pivot at the ") + (gizmo_.pivotKind == 1   ? "centre of mass"
                                              : gizmo_.pivotKind == 2 ? "centre of the masked zone"
                                              : gizmo_.pivotKind == 3 ? "centre of the mask border"
                                                                      : "centre of what moves");
    updateGizmoPivot(); // (it says so itself when there is no mask to go by)
}

// Alt+drag an axis turned the gizmo by hand: back to the world's axes (or the Surface ones), pivot and Part untouched.
void App::resetGizmoOrientation() {
    gizmo_.turned = false;
    gizmo_.orientSurface = gizmo_.surfaceBeforeTurn; // (as it was before the first turn: World, or Surface)
    gizmo_.frame = gizmo_.orientSurface ? frameFromNormal(gizmo_.surfaceNormal) : glm::mat3(1.0f);
    status_ = gizmo_.orientSurface ? "Gizmo axes back along the surface"
              : polyMode_ && gizmo_.polyLocal ? "Gizmo axes back along the selection" : "Gizmo axes back to the world's";
}

void App::placeGizmoPivot(const glm::vec3& at) {
    updateGizmoPivot(); // first: it takes the scene as it is now
    gizmo_.pivot = at;
    gizmo_.pivotPlaced = true;
    gizmo_.maskKey = gizmoMaskKey(); // (a new mask would let go of a pivot placed before it)
}

void App::snapGizmoPivot(const RayHit& hit, int part) {
    gizmo_.pivot = hit.position;
    gizmo_.pivotPlaced = true;
    gizmo_.snapNext = false;
    gizmo_.surfaceNormal = glm::length(hit.normal) > 0.0f ? glm::normalize(hit.normal) : glm::vec3(0, 1, 0);
    // The triangle's normal faces either way: turn it toward the viewer.
    if (glm::dot(gizmo_.surfaceNormal, camera_.forward()) > 0.0f) gizmo_.surfaceNormal = -gizmo_.surfaceNormal;
    if (gizmo_.orientSurface) {
        gizmo_.frame = frameFromNormal(gizmo_.surfaceNormal);
        gizmo_.turned = false;
    }
    status_ = "Pivot on " + doc_.parts[size_t(part)].name + " at " + vecText(hit.position);
}

glm::mat3 App::gizmoRestFrame() const {
    if (gizmo_.orientSurface) return gizmo_.frame;
    return polyMode_ && gizmo_.polyLocal && gizmo_.selFrameOn && !doc_.polySelection.empty() ? gizmo_.selFrame : glm::mat3(1.0f);
}

glm::mat3 App::gizmoFrame() const {
    if (drag_ == Drag::Gizmo && !gizmo_.pivotOnly) return gizmo_.startFrame;
    return gizmoRestFrame();
}

float App::gizmoRadius() const { return kBaseRadiusPx * uiPrefs_.gizmoSize; }

float App::gizmoWorldSize() const {
    // (a Move drag carries the pivot along: the size stays the press's, or the drag's own scale would drift with the depth)
    const bool carried = drag_ == Drag::Gizmo && gizmo_.handle != H::None && !gizmo_.pivotOnly;
    return gizmoRadius() * uiScale_ * camera_.worldPerPixel(carried ? gizmo_.startPivot : gizmo_.pivot, canvasHeight());
}

bool App::gizmoProject(const glm::vec3& p, ImVec2& out) const {
    const glm::vec4 c = camera_.projection() * camera_.view() * glm::vec4(p, 1.0f);
    if (c.w <= 1e-6f) return false;
    const CanvasRect r = canvasRect();
    out = ImVec2(r.x + (c.x / c.w * 0.5f + 0.5f) * r.w, r.y + (0.5f - c.y / c.w * 0.5f) * r.h);
    return true;
}

bool App::partProject(const glm::vec3& p, ImVec2& out) const {
    const Part& s = doc_.activePartInfo();
    return gizmoProject(s.moved() ? glm::vec3(s.transform * glm::vec4(p, 1.0f)) : p, out);
}

// ---------------------------------------------------------------------------
// Handles: shapes, picking
// ---------------------------------------------------------------------------

App::GizmoHandle App::gizmoHandleAt(float x, float y) const {
    if (!gizmoActive()) return H::None;
    if (gizmo_.mode == GizmoMode::All) return H(ga::pick(gizmoAllScreen(), glm::vec2(x, y)));
    const glm::vec3 c = gizmo_.pivot;
    const glm::mat3 f = gizmoFrame();
    const float L = gizmoWorldSize(), pick = kPickPx * uiScale_;
    const ImVec2 m(x, y);
    ImVec2 pc;
    if (!gizmoProject(c, pc)) return H::None;
    const glm::vec3 toEye = -camera_.forward();
    H best = H::None;
    float bestD = pick;
    auto consider = [&](H h, float d) {
        if (d < bestD) {
            bestD = d;
            best = h;
        }
    };
    if (gizmo_.mode == GizmoMode::Move || gizmo_.mode == GizmoMode::Scale) {
        const bool move = gizmo_.mode == GizmoMode::Move;
        // The centre first: it wins over the arrows' roots.
        const float centre = (move ? 12.0f : 11.0f) * uiScale_;
        if (std::sqrt(dist2(m, pc)) < centre) return move ? H::MoveView : H::ScaleUniform;
        for (int i = 0; i < 3; ++i) {
            ImVec2 a, b;
            if (!gizmoProject(c + f[i] * (0.2f * L), a) || !gizmoProject(c + f[i] * L, b)) continue;
            if (std::sqrt(dist2(a, b)) < 10.0f * uiScale_) { // pointing at the viewer: its arrow stands on a diagonal
                glm::vec2 from, to;
                if (gizmoDepthArrow(i, from, to))
                    consider(H(int(move ? H::MoveX : H::ScaleX) + i), segmentDistance(m, ImVec2(from.x, from.y), ImVec2(to.x, to.y)));
                continue;
            }
            consider(H(int(move ? H::MoveX : H::ScaleX) + i), segmentDistance(m, a, b));
        }
        if (move)
            for (int i = 0; i < 3; ++i) {
                if (std::abs(glm::dot(f[i], toEye)) < 0.15f) continue; // seen edge-on
                const glm::vec3 u = f[(i + 1) % 3], v = f[(i + 2) % 3];
                ImVec2 q[4];
                const float lo = 0.28f * L, hi = 0.48f * L;
                if (!gizmoProject(c + u * lo + v * lo, q[0]) || !gizmoProject(c + u * hi + v * lo, q[1]) ||
                    !gizmoProject(c + u * hi + v * hi, q[2]) || !gizmoProject(c + u * lo + v * hi, q[3]))
                    continue;
                if (insideQuad(m, q)) consider(H(int(H::PlaneYZ) + i), pick * 0.5f);
            }
        return best;
    }
    // Rotate: the axis rings (front halves first), then the view ring.
    for (int i = 0; i < 3; ++i) {
        glm::vec3 u = f[(i + 1) % 3], v = f[(i + 2) % 3];
        ImVec2 prev;
        bool havePrev = false;
        for (int k = 0; k <= 64; ++k) {
            const float t = float(k) / 64.0f * 6.2831853f;
            const glm::vec3 r = u * std::cos(t) + v * std::sin(t);
            ImVec2 p;
            if (!gizmoProject(c + r * L, p)) {
                havePrev = false;
                continue;
            }
            if (havePrev) {
                const bool front = glm::dot(r, toEye) > -0.05f;
                consider(H(int(H::RotateX) + i), segmentDistance(m, prev, p) + (front ? 0.0f : pick * 0.6f));
            }
            prev = p;
            havePrev = true;
        }
    }
    const float ring = gizmoRadius() * kViewRing * uiScale_;
    consider(H::RotateView, std::abs(std::sqrt(dist2(m, pc)) - ring));
    return best;
}

gizmo_all::Screen App::gizmoAllScreen() const {
    auto project = [this](const glm::vec3& p, glm::vec2& out) {
        ImVec2 q;
        if (!gizmoProject(p, q)) return false;
        out = glm::vec2(q.x, q.y);
        return true;
    };
    return ga::layout(project, gizmo_.pivot, gizmoFrame(), gizmoWorldSize(), -camera_.forward(), gizmoRadius() * uiScale_,
                      uiScale_, uiPrefs_.gizmoArrowsOutside);
}

// Move and Scale: an arrow too short on screen because its axis points at the viewer (orthographic Front / Side / Top) stands
// on the same diagonal All mode uses (GizmoAll.h), over the length the arrow would have.
bool App::gizmoDepthArrow(int axis, glm::vec2& from, glm::vec2& to) const {
    const ga::Screen sc = gizmoAllScreen();
    if (!sc.axis[axis].depthArrow) return false;
    const glm::vec2 dir = glm::normalize(sc.axis[axis].dTip - sc.centre);
    from = sc.centre + dir * (0.2f * gizmoRadius() * uiScale_);
    to = sc.centre + dir * (gizmoRadius() * uiScale_);
    return true;
}

bool App::gizmoEdgeOnRingScreen(int axis, ImVec2& out) const {
    glm::vec2 p;
    if (gizmo_.mode != GizmoMode::All || !ga::fadedRingPoint(gizmoAllScreen(), axis, p)) return false;
    out = ImVec2(p.x, p.y);
    return true;
}

bool App::gizmoHandleScreen(GizmoHandle h, ImVec2& out) const {
    // Look along the handle for a point where it is the one picked.
    const glm::vec3 c = gizmo_.pivot;
    const glm::mat3 f = gizmoFrame();
    const float L = gizmoWorldSize();
    const int axis = axisOf(h);
    std::vector<glm::vec3> tries;
    ImVec2 pc;
    if (!gizmoProject(c, pc)) return false;
    const bool all = gizmo_.mode == GizmoMode::All;
    if (all && h == H::ScaleUniform) {
        // Lowest-right tab first: the history strip and the panels sit along the top and the left of the view.
        const ga::Screen sc = gizmoAllScreen();
        glm::vec2 tabs[4];
        for (int k = 0; k < 4; ++k) tabs[k] = ga::tabPoint(sc, k);
        std::sort(tabs, tabs + 4, [](glm::vec2 a, glm::vec2 b) { return a.x + a.y > b.x + b.y; });
        for (const glm::vec2& p : tabs) {
            out = ImVec2(p.x, p.y);
            if (gizmoHandleAt(out.x, out.y) == h) return true;
        }
        return false;
    }
    if (all && isScale(h)) {
        const ga::Screen::Axis& a = gizmoAllScreen().axis[axis];
        const glm::vec2 at = a.depthArrow ? a.dBallAt : a.ballAt;
        out = ImVec2(at.x, at.y);
        return (a.ball || a.depthArrow) && gizmoHandleAt(out.x, out.y) == h;
    }
    if (h == H::MoveView || h == H::ScaleUniform) {
        out = pc;
        return gizmoHandleAt(out.x, out.y) == h;
    }
    if (h == H::RotateView) {
        for (int k = 0; k < 16; ++k) {
            const float t = float(k) / 16.0f * 6.2831853f + 0.4f;
            const float r = gizmoRadius() * (all ? ga::kViewRing : kViewRing) * uiScale_;
            const ImVec2 p(pc.x + r * std::cos(t), pc.y - r * std::sin(t));
            if (gizmoHandleAt(p.x, p.y) == h) {
                out = p;
                return true;
            }
        }
        return false;
    }
    if (all && isRotate(h) && h != H::RotateView && gizmoAllScreen().axis[axis].capped) { // an edge-on ring: its grab dots
        const ga::Screen::Axis a = gizmoAllScreen().axis[axis];
        for (const glm::vec2& cap : a.cap) {
            out = ImVec2(cap.x, cap.y);
            if (gizmoHandleAt(out.x, out.y) == h) return true;
        }
        return false;
    }
    if (isRotate(h)) {
        const glm::vec3 u = f[(axis + 1) % 3], v = f[(axis + 2) % 3];
        float bestScore = -1e9f;
        bool found = false;
        for (int k = 0; k < 48; ++k) {
            const float t = float(k) / 48.0f * 6.2831853f;
            const glm::vec3 r = u * std::cos(t) + v * std::sin(t);
            ImVec2 p;
            if (!gizmoProject(c + r * L, p) || gizmoHandleAt(p.x, p.y) != h) continue;
            const float score = glm::dot(r, -camera_.forward()); // the most front-facing point
            if (score > bestScore) {
                bestScore = score;
                out = p;
                found = true;
            }
        }
        return found;
    }
    if (h >= H::PlaneYZ && h <= H::PlaneXY) {
        const glm::vec3 u = f[(axis + 1) % 3], v = f[(axis + 2) % 3];
        const float mid = all ? (ga::kPlaneLo + ga::kPlaneHi) * 0.5f : 0.38f;
        return gizmoProject(c + (u + v) * (mid * L), out) && gizmoHandleAt(out.x, out.y) == h;
    }
    if (all && (h >= H::MoveX && h <= H::MoveZ) && gizmoAllScreen().axis[axis].depthArrow) { // an arrow at the viewer
        const ga::Screen::Axis a = gizmoAllScreen().axis[axis];
        for (float t : {0.9f, 0.75f, 0.6f, 0.2f}) { // (the scale ball lies over the shaft part way)
            const glm::vec2 at = a.dFrom + (a.dTip - a.dFrom) * t;
            out = ImVec2(at.x, at.y);
            if (gizmoHandleAt(out.x, out.y) == h) return true;
        }
        return false;
    }
    if (!all && ((h >= H::MoveX && h <= H::MoveZ) || (h >= H::ScaleX && h <= H::ScaleZ))) { // (Move / Scale) an arrow at the viewer
        ImVec2 a, b;
        glm::vec2 from, to;
        if (gizmoProject(c + f[axis] * (0.2f * L), a) && gizmoProject(c + f[axis] * L, b) && std::sqrt(dist2(a, b)) < 10.0f * uiScale_ &&
            gizmoDepthArrow(axis, from, to)) {
            for (float t : {0.9f, 0.6f, 0.3f}) {
                const glm::vec2 at = from + (to - from) * t;
                out = ImVec2(at.x, at.y);
                if (gizmoHandleAt(out.x, out.y) == h) return true;
            }
            return false;
        }
    }
    static constexpr float kAlong[2][4] = {{0.75f, 0.9f, 0.6f, 0.45f}, {0.45f, 0.35f, 0.55f, 0.28f}}; // (All: short arrows)
    if (all && uiPrefs_.gizmoArrowsOutside && h >= H::MoveX && h <= H::MoveZ) // (outside: the head stands beyond the outer ring)
        for (float s : {1.58f, 1.52f})
            if (gizmoProject(c + f[axis] * (s * L), out) && gizmoHandleAt(out.x, out.y) == h) return true;
    for (float s : kAlong[all ? 1 : 0]) {
        if (gizmoProject(c + f[axis] * (s * L), out) && gizmoHandleAt(out.x, out.y) == h) return true;
    }
    return false;
}

// ---------------------------------------------------------------------------
// Dragging
// ---------------------------------------------------------------------------

bool App::gizmoMouseDown(float x, float y, SDL_Keymod mod) {
    if (!gizmoActive()) return false;
    if (previewLod_ >= 0 && !ctrlDown(mod)) clearLods(); // (Ctrl off the handles masks and leaves it)
    updateGizmoPivot();
    const bool alt = (mod & SDL_KMOD_ALT) != 0;
    const GizmoHandle h = gizmoHandleAt(x, y);
    const bool ctrl = ctrlDown(mod), shift = (mod & SDL_KMOD_SHIFT) != 0;
    // Ctrl+drag a move handle (or any move handle with the panel's Duplicate on drag, for touch and pen) copies the unmasked
    // part inside the Part first and drags the copy; Ctrl on a scale ball clips or inflates (below), on a ring it just turns;
    // off the handles Ctrl still masks, as before.
    bool copy = false, copyTube = false;
    if ((ctrl && (h == H::None || isMove(h))) || (gizmo_.duplicate && isMove(h))) {
        // A Tube Part copies as a whole Part (its points, the gizmo moves the copy's); any other copies the unmasked part inside the Part.
        copyTube = h != H::None && !alt && !polyMode_ && !gizmo_.all && !gizmo_.folder && !skeletonPosing() && tubeActive() &&
                   !doc_.mesh.tube.points.empty();
        copy = copyTube || (h != H::None && !alt && !polyMode_ && !gizmo_.all && !gizmo_.folder && gizmo_.useMask &&
                            !skeletonPosing() && doc_.mesh.tube.points.empty() && doc_.linkCount(doc_.activePart) < 2);
        if (!copy && ctrl && !(alt && h != H::None)) return false; // (Ctrl+Alt on a handle: aim / snap, below)
        if (previewLod_ >= 0) clearLods();
    }
    gizmo_.duplicated = false;
    if (copy) {
        runCommand(copyTube ? "part_duplicate" : "duplicate_unmasked");
        if (!lastCommandOk_) return true; // (the status line says why: nothing unmasked, or a mesh that can't take a copy)
        gizmo_.duplicated = true;
        updateGizmoPivot();
    }
    // Pose joints: a click on another joint's dot picks it, even where a ring crosses it (PanelSkeleton.cpp).
    if (!alt && skeletonPosing()) {
        if (const int j = skeletonJointAt(x, y); j >= 0 && (h == H::None || j != skel_.joint)) {
            skel_.joint = j;
            skel_.part = doc_.activePartInfo().id;
            gizmo_.pivotPlaced = false;
            updateGizmoPivot();
            status_ = "Joint " + doc_.mesh.skin->skeleton->joints[size_t(j)].name + ": turn it with the rings";
            return true;
        }
    }
    if (h == H::None) {
        RayHit hit;
        const int st = alt ? pickPartNear(x, y, &hit) : pickPart(x, y, &hit); // (Alt+click picks as the Part click does)
        if (st >= 0 && gizmo_.snapNext) {
            snapGizmoPivot(hit, st);
            return true;
        }
        if (alt && st >= 0 && st != doc_.activePart) return false; // Alt+click selects another Part
        if (alt && st >= 0) { // a click puts the pivot here, a drag pans
            gizmo_.pendingSnap = true;
            gizmo_.snapHit = hit;
            gizmo_.snapPart = st;
            gizmo_.startMouse = ImVec2(x, y);
        }
        // Off the handles the mouse navigates, wherever it is.
        drag_ = alt ? Drag::Pan : Drag::Orbit;
        panFromAlt_ = alt;
        return true;
    }

    // Polygon mode moves the selection and nothing else: with nothing selected a drag on a handle says so (PanelPolygon.cpp).
    if (polyMode_ && !alt && doc_.polySelection.empty()) {
        status_ = "Nothing selected: pick points, edges or faces first (click, Shift adds, drag a box), then move them";
        return true;
    }
    gizmo_.handle = h;
    gizmo_.pivotOnly = alt;
    using SK = GizmoState::ScaleKind;
    gizmo_.scaleKind = SK::Plain;
    const bool axisScale = h >= H::ScaleX && h <= H::ScaleZ;
    if (isScale(h) && !skeletonPosing() && !(tubeActive() && !doc_.mesh.tube.points.empty())) {
        if (ctrl && shift) gizmo_.scaleKind = SK::Inflate;
        else if (ctrl && alt && axisScale) gizmo_.scaleKind = SK::ClipFar;
        else if (ctrl && axisScale) gizmo_.scaleKind = SK::Clip;
        else if (alt && axisScale) gizmo_.scaleKind = SK::OneSide;
    }
    if (gizmo_.scaleKind != SK::Plain) gizmo_.pivotOnly = false;
    const bool edits = gizmo_.scaleKind == SK::Clip || gizmo_.scaleKind == SK::ClipFar || gizmo_.scaleKind == SK::Inflate; // per-vertex edits
    gizmo_.extent = glm::vec2(std::numeric_limits<float>::max(), -std::numeric_limits<float>::max());
    gizmo_.startPivot = gizmo_.pivot;
    gizmo_.startFrame = gizmoRestFrame();
    gizmo_.startMouse = ImVec2(x, y);
    gizmo_.angle = gizmo_.lastAngle = 0.0f;
    gizmo_.tangent = false;
    gizmo_.current = MeshTransform{};
    gizmo_.gridSize = 0.0f;
    gizmo_.readout.clear();
    if (gizmo_.pivotOnly && isScale(h)) {
        status_ = "Alt+drag a scale ball: scale from the opposite side (the centre has no side); Alt+drag a Move arrow or a Rotate ring turns "
                  "the gizmo only, a square or the centre moves it";
        gizmo_.handle = H::None;
        return true;
    }
    glm::vec3 o, d;
    canvasRay(x, y, o, d);
    const glm::mat3& f = gizmo_.startFrame;
    const glm::vec3 c = gizmo_.pivot;
    const int axis = axisOf(h);
    gizmo_.depth = false;
    if (gizmo_.mode == GizmoMode::Move || gizmo_.mode == GizmoMode::Scale) {
        ImVec2 a, b;
        glm::vec2 from, to;
        if (axis >= 0 && axis < 3 && ((h >= H::MoveX && h <= H::MoveZ) || (h >= H::ScaleX && h <= H::ScaleZ)) &&
            gizmoProject(c + f[axis] * (0.2f * gizmoWorldSize()), a) && gizmoProject(c + f[axis] * gizmoWorldSize(), b) &&
            std::sqrt(dist2(a, b)) < 10.0f * uiScale_ && gizmoDepthArrow(axis, from, to)) {
            const glm::vec2 dir = glm::normalize(to - from);
            gizmo_.depth = true;
            gizmo_.depthDir = ImVec2(dir.x, dir.y);
            gizmo_.depthSign = glm::dot(f[axis], -camera_.forward()) >= 0.0f ? 1.0f : -1.0f;
        }
    }
    if (gizmo_.mode == GizmoMode::All && ((h >= H::MoveX && h <= H::MoveZ) || (h >= H::ScaleX && h <= H::ScaleZ))) {
        const ga::Screen sc = gizmoAllScreen(); // an axis at the viewer: its arrow stands on a screen diagonal (GizmoAll.h)
        if (sc.axis[axis].depthArrow) {
            const glm::vec2 dir = glm::normalize(sc.axis[axis].dTip - sc.centre);
            gizmo_.depth = true;
            gizmo_.depthDir = ImVec2(dir.x, dir.y);
            gizmo_.depthSign = glm::dot(f[axis], -camera_.forward()) >= 0.0f ? 1.0f : -1.0f;
        }
    }
    glm::vec3 toward(0.0f); // the side of a symmetry plane through the pivot the drag starts toward (a ring's grab)
    if (h >= H::MoveX && h <= H::MoveZ) {
        float s = 0.0f;
        if (!gizmo_.depth) rayLineParam(o, d, c, f[axis], s);
        gizmo_.grab = glm::vec3(s, 0, 0);
        if (gizmo_.pivotOnly) { // Alt+drag an arrow aims the axis at the pointer: where on the view plane the press was (gizmoDragTo)
            if (gizmo_.depth) gizmo_.grab.x = 0.7f * gizmoWorldSize(); // (an arrow along the view: aim from a point along it)
            if (!rayPlane(o, d, c, camera_.forward(), gizmo_.grabDir)) gizmo_.grabDir = c;
        }
    } else if (h >= H::PlaneYZ && h <= H::MoveView) {
        const glm::vec3 n = h == H::MoveView ? camera_.forward() : f[axis];
        if (!rayPlane(o, d, c, n, gizmo_.grab)) gizmo_.grab = c;
    } else if (isRotate(h)) {
        const glm::vec3 a = h == H::RotateView ? camera_.forward() : f[axis];
        glm::vec3 hit;
        if (h != H::RotateView && std::abs(glm::dot(a, camera_.forward())) < 0.25f) {
            // Edge-on ring: turn by the drag along the ring's tangent at the grabbed point.
            gizmo_.tangent = true;
            glm::vec3 r = glm::vec3(0.0f);
            if (rayPlane(o, d, c, a, hit)) r = hit - c;
            r -= a * glm::dot(r, a);
            if (glm::length(r) < 1e-6f) r = glm::cross(a, camera_.forward());
            r = glm::normalize(r) * gizmoWorldSize();
            toward = r;
            ImVec2 p0, p1;
            const glm::vec3 tangent = glm::cross(a, r);
            if (gizmoProject(c + r, p0) && gizmoProject(c + r + tangent * 0.05f, p1)) {
                const float len = std::sqrt(dist2(p0, p1));
                gizmo_.tangentDir = len > 1e-4f ? ImVec2((p1.x - p0.x) / len, (p1.y - p0.y) / len) : ImVec2(1, 0);
                if (len <= 1e-4f) { // the ring lies along the view (orthographic Front / Side / Top): grab the surface facing us
                    const glm::vec3 front = -camera_.forward() * gizmoWorldSize();
                    ImVec2 q0, q1;
                    if (gizmoProject(c + front, q0) && gizmoProject(c + front + glm::cross(a, front) * 0.05f, q1)) {
                        const float l2 = std::sqrt(dist2(q0, q1));
                        if (l2 > 1e-4f) gizmo_.tangentDir = ImVec2((q1.x - q0.x) / l2, (q1.y - q0.y) / l2);
                    }
                }
            }
        } else if (rayPlane(o, d, c, a, hit) && glm::length(hit - c) > 1e-6f) {
            gizmo_.grabDir = glm::normalize(hit - c);
        } else {
            gizmo_.grabDir = glm::normalize(glm::cross(a, camera_.forward()));
        }
        if (!gizmo_.tangent) toward = gizmo_.grabDir;
    }

    gizmo_.parts.clear();
    gizmo_.sessions.clear();
    gizmo_.wholeParts.clear();
    gizmo_.wholeStart.clear();
    gizmo_.mirrorNote.clear();
    if (!gizmo_.pivotOnly && !gizmo_.all && !gizmo_.folder && skeletonGizmoBegin(isRotate(h))) { // Pose joints: the joint turns
        if (drag_ != Drag::Gizmo) gizmo_.handle = H::None;
        return true;
    }
    if (!gizmo_.pivotOnly && !gizmo_.all && !gizmo_.folder && tubeGizmoBegin()) { // a Tube Part: its points move, not its mesh
        gizmo_.gpu.clear();
        gizmo_.gpuModel = glm::mat4(1.0f);
        gizmo_.pending = false;
        drag_ = Drag::Gizmo;
        return true;
    }
    if (!gizmo_.pivotOnly) {
        std::vector<const PartData*> meshes; // a mesh linked Parts share is edited once
        // Polygon mode: the selected points / edges / faces of the active Part move, nothing else (PanelPolygon.cpp).
        const bool bySelection = polyMode_ && !doc_.polySelection.empty();
        if (bySelection && symmetry_.radialOn()) { // (the mirror planes follow it below; the turns of Radial do not yet)
            status_ = "Radial symmetry doesn't follow a Gizmo move of the selection yet: turn Radial off to move it";
            gizmo_.handle = H::None;
            return true;
        }
        // (A Mirror Copy shares its Part's mesh and follows on its own: syncMirrors.)
        const std::vector<int> targets = bySelection ? std::vector<int>{doc_.activePart} : gizmoTargets();
        const bool measure = gizmo_.scaleKind == SK::OneSide || gizmo_.scaleKind == SK::Clip || gizmo_.scaleKind == SK::ClipFar;
        auto reach = [&](const Mesh& m, const std::vector<float>& w, const glm::mat4& place) { // OneSide / Clip: the extent
            if (!measure || m.vertexCount() == 0) return;
            const glm::vec2 e = extentAlong(m, w, place, f[axis]);
            gizmo_.extent = glm::vec2(std::min(gizmo_.extent.x, e.x), std::max(gizmo_.extent.y, e.y));
        };
        for (int i : targets) {
            Mesh& m = doc_.partMesh(i);
            const Part& s = doc_.parts[size_t(i)];
            if (edits && doc_.linkCount(i) > 1) continue; // (a mesh linked copies share: clipping it would clip every copy)
            if (!bySelection && !edits && partMovesWhole(doc_, i, gizmo_.useMask)) { // a linked copy: its transform (#94)
                if (m.vertexCount() == 0) continue;
                gizmo_.wholeParts.push_back(i);
                gizmo_.wholeStart.push_back(s.transform);
                reach(m, {}, s.transform);
                continue;
            }
            if (std::find(meshes.begin(), meshes.end(), s.data.get()) != meshes.end()) continue;
            meshes.push_back(s.data.get());
            // (its BVH is taken at the release, where finish() refits it: a stale one is no cost at the press)
            // The active Part's mesh records into its active sculpt layer, as strokes do.
            const int layer = s.data == doc_.activePartInfo().data ? doc_.activeLayer : -1;
            TransformSession session;
            Symmetry sym = symmetry_;
            if (sym.local) { // the active Part's centre and turn (its own: another Part's mirror is about its own)
                sym.pivot = symmetryPivot(m);
                sym.frame = m.frame.axes;
            }
            const glm::vec3 pivot = s.moved() ? glm::vec3(glm::inverse(s.transform) * glm::vec4(gizmo_.pivot, 1.0f)) : gizmo_.pivot;
            // Polygon mode: the selection's mirror image moves with it, the transform mirrored (the planes of X / Y / Z / Local).
            std::vector<float> weights = bySelection ? doc_.polySelection.weights(m) : transformWeights(m, gizmo_.useMask, gizmo_.falloff);
            if (bySelection && (sym.x || sym.y || sym.z)) {
                size_t lost = 0;
                weights = mirrorPolyWeights(m, std::move(weights), PolyMirrorIndex(m, sym), &lost);
                if (lost) gizmo_.mirrorNote = polyMirrorLostText(lost) + ": "; // (leads the status after the drag)
            }
            reach(m, weights, s.transform);
            if (!session.begin(m, std::move(weights), bySelection && !(sym.x || sym.y || sym.z) ? Symmetry{false, false, false} : sym, pivot,
                               layer))
                continue;
            if (bySelection) session.stopAtPlanes(); // Polygon mode: points stop at the symmetry middle
            session.towards(s.moved() ? glm::mat3(glm::inverse(s.transform)) * toward : toward);
            if (i == doc_.activePart && figurePoseEditing(doc_) && !edits) session.keepOp(); // a Pose Mesh move (core/FigurePose.h)
            gizmo_.parts.push_back(i);
            gizmo_.sessions.push_back(std::move(session));
        }
        if (measure && !(gizmo_.extent.x <= gizmo_.extent.y)) gizmo_.extent = glm::vec2(glm::dot(f[axis], c)); // (nothing measured)
        if (gizmo_.sessions.empty() && gizmo_.wholeParts.empty()) {
            status_ = TransformSession::layerWeightZero(doc_.mesh, doc_.activeLayer)
                          ? "Active layer weight is 0 - raise it to transform into the layer"
                      : bySelection ? "Nothing to move: the selected points are hidden"
                      : gizmo_.useMask && doc_.mesh.hasMask() ? "Nothing to move: everything is masked (Ctrl+click the "
                                                              "background to invert the mask)"
                      : edits && doc_.linkCount(doc_.activePart) > 1 ? "Clip and Inflate edit the mesh, which linked copies share: "
                                                                       "Make Unique first"
                                                            : "Nothing to move: the Part is hidden or empty";
            gizmo_.handle = H::None;
            return true;
        }
        playingLayer_ = -1;
        // A whole Part moved, turned or scaled is drawn moved by one matrix while dragging (gizmo_.gpu).
        gizmo_.gpu.assign(gizmo_.sessions.size(), 0);
        const char* gpuEnv = std::getenv("SF_GIZMO_GPU"); // =0: every drag moves the vertices each frame (tests compare)
        const bool byMatrix = !(gpuEnv && *gpuEnv == '0'); // (an axis scale too: the renderer corrects the normals, Renderer::normalFixFor)
        for (size_t k = 0; k < gizmo_.sessions.size() && byMatrix; ++k) {
            const int st = gizmo_.parts[k];
            const auto& data = doc_.parts[size_t(st)].data;
            const bool shared = std::count_if(doc_.parts.begin(), doc_.parts.end(), [&](const Part& o) { return o.data == data; }) > 1;
            gizmo_.gpu[k] = !edits && !shared && gizmo_.sessions[k].wholeRigid(doc_.partMesh(st));
        }
    }
    gizmo_.gpuModel = glm::mat4(1.0f);
    gizmo_.pending = false;
    drag_ = Drag::Gizmo;
    return true;
}

void App::gizmoDragTo(float x, float y) {
    const GizmoHandle h = gizmo_.handle;
    if (h == H::None) return;
    glm::vec3 o, d;
    canvasRay(x, y, o, d);
    const SDL_Keymod mods = inputMods(false);
    const bool snap = (mods & SDL_KMOD_SHIFT) != 0;
    const glm::mat3& f = gizmo_.startFrame;
    const glm::vec3 c = gizmo_.startPivot;
    const int axis = axisOf(h);
    if (gizmo_.pivotOnly && h >= H::MoveX && h <= H::MoveZ) { // Alt+drag an arrow: the gizmo turns toward the pointer, nothing else
        glm::vec3 p;
        if (!rayPlane(o, d, c, camera_.forward(), p)) return;
        const glm::vec3 a0 = f[axis] * gizmo_.grab.x;                  // the arrow's point under the press
        const glm::vec3 a1 = a0 + (p - gizmo_.grabDir);                 // ... and where the pointer has taken it
        if (glm::length(a0) < 1e-6f || glm::length(a1) < 1e-6f) return;
        const glm::vec3 u = glm::normalize(a0), v = glm::normalize(a1);
        const glm::vec3 cr = glm::cross(u, v);
        float angle = std::atan2(glm::length(cr), glm::dot(u, v));
        glm::quat q(1.0f, 0.0f, 0.0f, 0.0f);
        if (glm::length(cr) > 1e-7f) {
            const glm::vec3 k = glm::normalize(cr);
            if (snap || ctrlDown(mods)) angle = glm::radians(snapTo(glm::degrees(angle), kSnapDegrees)); // (Shift or Ctrl: 15 degree steps)
            q = glm::angleAxis(angle, k);
        } else angle = 0.0f;
        if (!gizmo_.turned) gizmo_.surfaceBeforeTurn = gizmo_.orientSurface;
        gizmo_.orientSurface = true;
        gizmo_.frame = glm::mat3_cast(q) * f;
        gizmo_.turned = true;
        gizmo_.pivotPlaced = true;
        char b[48];
        std::snprintf(b, sizeof b, "Aim %c %.0f deg", "XYZ"[std::clamp(axis, 0, 2)], double(glm::degrees(angle)));
        gizmo_.readout = b;
        return;
    }
    // The snap grid follows the size of what moves at the press: Mesh::bounds walks every vertex, so it is read once
    // per drag, and only when Shift asks for the grid (a 5M triangle Part made every drag frame ~5 ms slower).
    if (snap && gizmo_.gridSize <= 0.0f) {
        float size = 0.0f;
        for (int i : gizmo_.parts.empty() && gizmo_.wholeParts.empty() ? gizmoTargets() : gizmo_.parts)
            size = std::max(size, glm::length(doc_.partBounds(i).extent()));
        for (int i : gizmo_.wholeParts) size = std::max(size, glm::length(doc_.partBounds(i).extent()));
        gizmo_.gridSize = size;
    }
    const float grid = snap ? gridStep(gizmo_.gridSize) : 1.0f;
    MeshTransform t;
    t.pivot = c;
    t.frame = f;
    char buf[160] = "";
    if (h >= H::MoveX && h <= H::MoveZ) {
        float s = gizmo_.grab.x;
        if (gizmo_.depth) // (world units per pixel here: the gizmo's length over its on-screen radius)
            s = ((x - gizmo_.startMouse.x) * gizmo_.depthDir.x + (y - gizmo_.startMouse.y) * gizmo_.depthDir.y) *
                gizmo_.depthSign * gizmoWorldSize() / (gizmoRadius() * uiScale_);
        else
            rayLineParam(o, d, c, f[axis], s);
        float delta = s - gizmo_.grab.x;
        if (snap) delta = snapTo(delta, grid);
        t.translate = f[axis] * delta;
        std::snprintf(buf, sizeof buf, "%c %+.3f", "XYZ"[axis], double(delta));
    } else if (h >= H::PlaneYZ && h <= H::MoveView) {
        const glm::vec3 n = h == H::MoveView ? camera_.forward() : f[axis];
        glm::vec3 hit;
        if (!rayPlane(o, d, c, n, hit)) return;
        glm::vec3 delta = hit - gizmo_.grab;
        if (snap) { // whole grid steps along the gizmo's axes
            glm::vec3 local = glm::transpose(f) * delta;
            for (int i = 0; i < 3; ++i) local[i] = snapTo(local[i], grid);
            if (h != H::MoveView) local[axis] = 0.0f;
            delta = f * local;
        }
        t.translate = delta;
        const glm::vec3 local = glm::transpose(f) * delta;
        std::snprintf(buf, sizeof buf, "%+.3f %+.3f %+.3f", double(local.x), double(local.y), double(local.z));
    } else if (isRotate(h)) {
        const glm::vec3 a = h == H::RotateView ? camera_.forward() : f[axis];
        if (gizmo_.tangent) {
            const float along = (x - gizmo_.startMouse.x) * gizmo_.tangentDir.x + (y - gizmo_.startMouse.y) * gizmo_.tangentDir.y;
            gizmo_.angle = along / (gizmoRadius() * uiScale_);
        } else {
            glm::vec3 hit;
            if (rayPlane(o, d, c, a, hit) && glm::length(hit - c) > 1e-6f) {
                const glm::vec3 v = glm::normalize(hit - c);
                const float raw = std::atan2(glm::dot(glm::cross(gizmo_.grabDir, v), a), glm::dot(gizmo_.grabDir, v));
                float step = raw - gizmo_.lastAngle;
                while (step > 3.14159265f) step -= 6.2831853f;
                while (step < -3.14159265f) step += 6.2831853f;
                gizmo_.angle += step;
                gizmo_.lastAngle = raw;
            }
        }
        float angle = gizmo_.angle;
        if (snap) angle = glm::radians(snapTo(glm::degrees(angle), kSnapDegrees));
        t.rotate = glm::angleAxis(angle, a);
        std::snprintf(buf, sizeof buf, "%s %+.1f deg", h == H::RotateView ? "View" : axis == 0 ? "X" : axis == 1 ? "Y" : "Z",
                      double(glm::degrees(angle)));
    } else if (isScale(h)) {
        float s;
        if (h == H::ScaleUniform && gizmo_.mode == GizmoMode::All) { // the outer ring: as far from the pivot as it was grabbed = 100%
            ImVec2 p0;
            if (!gizmoProject(c, p0)) return;
            const float r0 = std::max(8.0f * uiScale_, std::sqrt(dist2(gizmo_.startMouse, p0)));
            s = std::sqrt(dist2(ImVec2(x, y), p0)) / r0;
        } else if (h == H::ScaleUniform) {
            s = 1.0f + ((x - gizmo_.startMouse.x) - (y - gizmo_.startMouse.y)) / (gizmoRadius() * uiScale_);
        } else if (gizmo_.depth) {
            s = 1.0f + ((x - gizmo_.startMouse.x) * gizmo_.depthDir.x + (y - gizmo_.startMouse.y) * gizmo_.depthDir.y) *
                           gizmo_.depthSign / (gizmoRadius() * uiScale_);
        } else {
            ImVec2 p0, p1;
            if (!gizmoProject(c, p0) || !gizmoProject(c + f[axis] * gizmoWorldSize(), p1)) return;
            const float len = std::max(1.0f, std::sqrt(dist2(p0, p1)));
            const ImVec2 dir((p1.x - p0.x) / len, (p1.y - p0.y) / len);
            s = 1.0f + ((x - gizmo_.startMouse.x) * dir.x + (y - gizmo_.startMouse.y) * dir.y) / len;
        }
        using SK = GizmoState::ScaleKind;
        if (gizmo_.scaleKind == SK::Clip || gizmo_.scaleKind == SK::ClipFar || gizmo_.scaleKind == SK::Inflate) { // per-vertex edits
            gizmo_.readout = gizmoScaleEdit(s);
            return;
        }
        if (snap) s = snapTo(s, 0.1f);
        s = std::max(s, 0.01f);
        t.scale = h == H::ScaleUniform ? glm::vec3(s) : glm::vec3(1.0f);
        if (h != H::ScaleUniform) t.scale[axis] = s;
        if (gizmo_.scaleKind == SK::OneSide) // about the far end of what moves: that side stays put
            t.pivot = c + f[axis] * (gizmo_.extent.x - glm::dot(f[axis], c));
        std::snprintf(buf, sizeof buf, "%s%s %.0f%%", h == H::ScaleUniform ? "All" : axis == 0 ? "X" : axis == 1 ? "Y" : "Z",
                      gizmo_.scaleKind == SK::OneSide ? " one side" : "", double(s * 100.0f));
    }
    gizmo_.readout = buf;
    if (gizmo_.pivotOnly) {
        if (isMove(h)) gizmo_.pivot = c + t.translate;
        if (isRotate(h)) {
            if (!gizmo_.turned) gizmo_.surfaceBeforeTurn = gizmo_.orientSurface;
            gizmo_.orientSurface = true;
            gizmo_.frame = glm::mat3_cast(t.rotate) * f;
            gizmo_.turned = true;
        }
        gizmo_.pivotPlaced = true;
        return;
    }
    gizmo_.current = t;
    // The gizmo travels with what it moves while the drag is on (the release lands it at the same place). Turning and scaling
    // happen about the pivot, which stays (a one-sided scale carries it along with the middle).
    gizmo_.pivot = t.apply(c);
    if (skel_.dragging) { // a joint (PanelSkeleton.cpp)
        skeletonGizmoApply(t);
        return;
    }
    gizmo_.gpuModel = t.matrix();
    if (tubeGizmo_.on) { // a Tube Part's points (PanelTube.cpp)
        tubeGizmoApply(t);
        return;
    }
    for (size_t i = 0; i < gizmo_.sessions.size(); ++i) {
        if (gizmo_.gpu[i]) continue; // (drawn by gizmoDrawnTransform; the release moves the vertices)
        const Part& s = doc_.parts[size_t(gizmo_.parts[i])];
        const MeshTransform ti = gizmo_.current;
        gizmo_.sessions[i].apply(doc_.partMesh(gizmo_.parts[i]), s.moved() ? ti.inSpaceOf(s.transform) : ti);
    }
    for (size_t i = 0; i < gizmo_.wholeParts.size(); ++i) // (a linked copy scales evenly: it stays a similarity)
        doc_.parts[size_t(gizmo_.wholeParts[i])].transform = gizmo_.current.evenScale().matrix() * gizmo_.wholeStart[i];
    if (!gizmo_.wholeParts.empty()) doc_.syncMirrors(); // (a Mirror Copy's twin follows the drag live, mirrored; one that was moved apart stays)
}

// Ctrl+drag a scale ball clips flat along its axis: a plane comes in from the far end on the ball's side (s = 1: none clipped,
// 0: down to the other end) and every moving point past it lands on it. Ctrl+Shift+drag any scale handle inflates: every
// moving point goes out along its normal (in by a drag the other way). Both start from the press each frame (applyDisplace).
std::string App::gizmoScaleEdit(float s) {
    using SK = GizmoState::ScaleKind;
    const GizmoHandle h = gizmo_.handle;
    const int axis = axisOf(h);
    const glm::mat3& f = gizmo_.startFrame;
    const bool far = gizmo_.scaleKind == SK::ClipFar, clip = far || gizmo_.scaleKind == SK::Clip;
    const float lo = gizmo_.extent.x, hi = gizmo_.extent.y;
    // Ctrl+Alt: from the far end instead (the plane sweeps the same way as the drag: in toward the ball's end), as the
    // mirror case: along -axis, where the far end is the top.
    const float at = far ? std::clamp(lo + (1.0f - s) * (hi - lo), lo, hi) : std::clamp(hi - (1.0f - s) * (hi - lo), lo, hi);
    const float plane = far ? -at : at;
    const float sign = far ? -1.0f : 1.0f;
    const float amount = (s - 1.0f) * gizmoWorldSize() * 0.25f; // (world units: a quarter arrow per arrow length dragged)
    gizmo_.current = MeshTransform{};
    gizmo_.current.pivot = gizmo_.startPivot;
    for (size_t i = 0; i < gizmo_.sessions.size(); ++i) {
        const Part& part = doc_.parts[size_t(gizmo_.parts[i])];
        const glm::vec3 a = clip ? f[axis] * sign : glm::vec3(0.0f);
        // In the Part's own space: its placement is a similarity (or a mirror copy's reflection), so a plane stays a plane
        // and a length scales by one factor.
        const glm::mat4 inv = glm::inverse(part.transform);
        const glm::vec3 am = clip ? glm::normalize(glm::transpose(glm::mat3(part.transform)) * a) : glm::vec3(0.0f);
        const float dm = clip ? glm::dot(am, glm::vec3(inv * glm::vec4(a * plane, 1.0f))) : 0.0f;
        const float k = std::cbrt(std::abs(glm::determinant(glm::mat3(part.transform))));
        const float am_ = amount / (k > 1e-12f ? k : 1.0f);
        if (clip)
            gizmo_.sessions[i].applyDisplace(doc_.partMesh(gizmo_.parts[i]), [am, dm](const glm::vec3& p, const glm::vec3&) {
                const float over = glm::dot(am, p) - dm;
                return over > 0.0f ? p - am * over : p;
            });
        else
            gizmo_.sessions[i].applyDisplace(doc_.partMesh(gizmo_.parts[i]),
                                             [am_](const glm::vec3& p, const glm::vec3& n) { return p + n * am_; });
    }
    char buf[96];
    if (clip)
        std::snprintf(buf, sizeof buf, "Clip %c %.0f%%", "XYZ"[std::clamp(axis, 0, 2)],
                      double(hi > lo ? (far ? at - lo : hi - at) / (hi - lo) * 100.0f : 0.0f));
    else
        std::snprintf(buf, sizeof buf, "Inflate %+.3f", double(amount));
    return buf;
}

void App::flushGizmoDrag() {
    if (!gizmo_.pending) return;
    gizmo_.pending = false;
    if (drag_ == Drag::Gizmo) gizmoDragTo(gizmo_.pendingAt.x, gizmo_.pendingAt.y);
}

glm::mat4 App::gizmoDrawnTransform(int index) const {
    const glm::mat4& place = doc_.parts[size_t(index)].transform;
    if (drag_ != Drag::Gizmo || gizmo_.handle == H::None) return place;
    for (size_t k = 0; k < gizmo_.parts.size() && k < gizmo_.gpu.size(); ++k)
        if (gizmo_.parts[k] == index && gizmo_.gpu[k]) return gizmo_.current.matrix() * place;
    return place;
}

std::vector<std::pair<uint32_t, glm::mat4>> App::gizmoMatrixDrags() const {
    std::vector<std::pair<uint32_t, glm::mat4>> out;
    if (drag_ != Drag::Gizmo || gizmo_.handle == H::None || gizmo_.gpuModel == glm::mat4(1.0f)) return out;
    for (size_t k = 0; k < gizmo_.parts.size() && k < gizmo_.gpu.size(); ++k)
        if (gizmo_.gpu[k]) out.emplace_back(doc_.parts[size_t(gizmo_.parts[k])].id, gizmo_.current.matrix());
    return out;
}

void App::gizmoRelease() {
    flushGizmoDrag(); // (where the pointer was let go)
    if (gizmo_.pendingSnap) {
        gizmo_.pendingSnap = false;
        if (dist2(gizmo_.startMouse, ImVec2(mouseX_, mouseY_)) < 16.0f && gizmo_.snapPart == doc_.activePart)
            snapGizmoPivot(gizmo_.snapHit, gizmo_.snapPart);
    }
    if (drag_ != Drag::Gizmo) return;
    const bool copied = std::exchange(gizmo_.duplicated, false);
    const GizmoHandle h = gizmo_.handle;
    const std::string readout = std::move(gizmo_.readout);
    gizmo_.handle = H::None;
    gizmo_.readout.clear();
    if (skel_.dragging) { // a joint: one undo step for every Part of the figure (PanelSkeleton.cpp)
        skeletonGizmoEnd(readout);
        return;
    }
    if (tubeGizmo_.on) { // a Tube Part's points: one undo step, the gizmo follows them
        const MeshTransform t = gizmo_.current;
        const glm::mat3 frameBefore = gizmo_.frame;
        const bool surfaceBefore = gizmo_.orientSurface;
        if (!tubeGizmoEnd(isRotate(h) ? "Curve points turned" : isScale(h) ? "Curve points scaled" : "Curve points moved")) {
            gizmo_.pivot = gizmo_.startPivot;
            if (copied && undoOnce(doc_)) status_ = "Nothing moved: no copy made"; // (a click, not a drag)
            return;
        }
        status_ += " (" + readout + ")";
        gizmo_.pivot = t.pivot + t.translate;
        gizmo_.pivotPlaced = true;
        if (gizmo_.orientSurface && isRotate(h)) gizmo_.frame = glm::mat3_cast(t.rotate) * gizmo_.startFrame;
        rememberGizmoStep(t.pivot, frameBefore, surfaceBefore);
        updateTitle();
        return;
    }
    if (gizmo_.pivotOnly && h >= H::MoveX && h <= H::MoveZ && !readout.empty())
        status_ = "Gizmo turned (" + readout + "): the model stayed; Reset gizmo orientation puts the axes back";
    if (gizmo_.pivotOnly || (gizmo_.sessions.empty() && gizmo_.wholeParts.empty())) return;
    using SK = GizmoState::ScaleKind;
    const SK kind = std::exchange(gizmo_.scaleKind, SK::Plain);
    const bool edits = kind == SK::Clip || kind == SK::ClipFar || kind == SK::Inflate;
    const char* label = kind == SK::Clip || kind == SK::ClipFar ? "Gizmo Clip"
                        : kind == SK::Inflate ? "Gizmo Inflate"
                        : isRotate(h)         ? "Gizmo Rotate"
                        : isScale(h)          ? "Gizmo Scale"
                                              : "Gizmo Move";
    size_t moved = 0;
    for (size_t i = 0; i < gizmo_.sessions.size(); ++i) {
        const int st = gizmo_.parts[i];
        if (i < gizmo_.gpu.size() && gizmo_.gpu[i]) { // drawn by a matrix while dragging: now the vertices move, once
            const Part& s = doc_.parts[size_t(st)];
            const MeshTransform ti = gizmo_.current;
            gizmo_.sessions[i].apply(doc_.partMesh(st), s.moved() ? ti.inSpaceOf(s.transform) : ti);
        }
        const size_t n = gizmo_.sessions[i].movingVertices();
        UndoRecord r = gizmo_.sessions[i].finish(doc_.partMesh(st), doc_.partBvh(st), label);
        if (r.empty()) continue;
        doc_.partUndo(st).push(std::move(r));
        moved += n;
    }
    for (size_t i = 0; i < gizmo_.wholeParts.size(); ++i) { // linked copies: one transform step each
        Part& s = doc_.parts[size_t(gizmo_.wholeParts[i])];
        const glm::mat4 now = s.transform;
        s.transform = gizmo_.wholeStart[i];
        doc_.setPartTransform(gizmo_.wholeParts[i], now, label);
        moved += now != gizmo_.wholeStart[i] ? doc_.partMesh(gizmo_.wholeParts[i]).vertexCount() : 0;
    }
    gizmo_.sessions.clear();
    gizmo_.parts.clear();
    gizmo_.gpu.clear();
    gizmo_.gpuModel = glm::mat4(1.0f);
    gizmo_.wholeParts.clear();
    gizmo_.wholeStart.clear();
    if (moved == 0) {
        gizmo_.pivot = gizmo_.startPivot; // (nothing moved: the gizmo goes back)
        if (copied && undoOnce(doc_)) status_ = "Nothing moved: no copy made"; // (a click, not a drag)
        return;
    }
    // The gizmo moves and turns with what it moved.
    const MeshTransform& t = gizmo_.current;
    const glm::mat3 frameBefore = gizmo_.frame;
    const bool surfaceBefore = gizmo_.orientSurface;
    gizmo_.pivot = t.apply(gizmo_.startPivot);
    gizmo_.pivotPlaced = true;
    if (gizmo_.orientSurface && isRotate(h)) gizmo_.frame = glm::mat3_cast(t.rotate) * gizmo_.startFrame;
    rememberGizmoStep(gizmo_.startPivot, frameBefore, surfaceBefore);
    if (edits) { // (no transform to repeat: the console shows the status only)
        status_ = "Gizmo " + readout + ": " + vertexCountText(moved); // ("Gizmo Clip Y 40%": the readout names it)
        updateTitle();
        return;
    }
    // The console shows the drag as the command that repeats it (Copy session as script replays it).
    Args args;
    if (t.translate != glm::vec3(0.0f)) args["translate"] = vecText(t.translate);
    const glm::mat3 local = glm::transpose(t.frame) * glm::mat3_cast(t.rotate) * t.frame;
    if (isRotate(h)) args["rotate"] = vecText(eulerDegrees(glm::quat_cast(local)));
    if (t.scale != glm::vec3(1.0f))
        args["scale"] = t.scale.x == t.scale.y && t.scale.y == t.scale.z ? vecText(t.scale).substr(0, vecText(t.scale).find(','))
                                                                         : vecText(t.scale);
    args["pivot"] = vecText(t.pivot);
    if (t.frame != glm::mat3(1.0f)) args["orient"] = vecText(eulerDegrees(glm::quat_cast(t.frame)));
    if (!gizmo_.useMask) args["masked"] = false;
    if (gizmo_.falloff > 0.0f) args["falloff"] = double(gizmo_.falloff);
    std::string sym;
    if (symmetry_.x) sym += 'x';
    if (symmetry_.y) sym += 'y';
    if (symmetry_.z) sym += 'z';
    const bool bySelection = polyMode_ && !doc_.polySelection.empty();
    if (!sym.empty() && ((doc_.mesh.hasMask() && gizmo_.useMask) || bySelection)) args["symmetry"] = sym;
    if (bySelection && !sym.empty() && symmetry_.local) args["local"] = true;
    if (gizmo_.all) args["all"] = true;
    else if (gizmo_.folder && doc_.activePartInfo().folder) args["folder"] = true;
    if (bySelection) args["selection"] = true; // Polygon mode moved the selection
    status_ = gizmo_.mirrorNote + std::string(label) + " " + readout + ": " + vertexCountText(moved);
    consoleEcho("transform", args, {true, status_});
    updateTitle();
}

// Esc during a drag: what it moved goes back where it was, no undo step (a copy the drag made is taken back too). A joint
// or curve points have their own (PanelSkeleton.cpp, PanelTube.cpp tubeKey); moving the pivot alone has nothing to put back.
bool App::gizmoCancel() {
    if (drag_ != Drag::Gizmo || skel_.dragging || tubeGizmo_.on || gizmo_.pivotOnly) return false;
    if (gizmo_.sessions.empty() && gizmo_.wholeParts.empty()) return false;
    for (size_t i = 0; i < gizmo_.sessions.size(); ++i) {
        const int st = gizmo_.parts[i];
        gizmo_.sessions[i].cancel(doc_.partMesh(st), doc_.partBvh(st)); // (a matrix drag never moved its vertices)
    }
    for (size_t i = 0; i < gizmo_.wholeParts.size(); ++i) doc_.parts[size_t(gizmo_.wholeParts[i])].transform = gizmo_.wholeStart[i];
    if (!gizmo_.wholeParts.empty()) doc_.syncMirrors(); // (the twin goes back with it)
    const bool copied = std::exchange(gizmo_.duplicated, false);
    const GizmoHandle h = gizmo_.handle;
    gizmo_.sessions.clear();
    gizmo_.parts.clear();
    gizmo_.gpu.clear();
    gizmo_.gpuModel = glm::mat4(1.0f);
    gizmo_.wholeParts.clear();
    gizmo_.wholeStart.clear();
    gizmo_.scaleKind = GizmoState::ScaleKind::Plain;
    gizmo_.current = MeshTransform();
    gizmo_.handle = H::None;
    gizmo_.readout.clear();
    gizmo_.pending = false;
    gizmo_.pendingSnap = false;
    drag_ = Drag::None;
    if (copied) undoOnce(doc_); // (the copy made at the press)
    status_ = std::string(isRotate(h) ? "Rotate" : isScale(h) ? "Scale" : "Move") + " cancelled: put back where it was";
    return true;
}

void App::rememberGizmoStep(const glm::vec3& before, const glm::mat3& frameBefore, bool surfaceBefore, bool placedBefore) {
    GizmoState::Step st;
    st.part = doc_.activePartInfo().id;
    st.depth = doc_.undo.undoCount();
    st.before = before;
    st.after = gizmo_.pivot;
    st.frameBefore = frameBefore;
    st.frameAfter = gizmo_.frame;
    st.surfaceBefore = surfaceBefore;
    st.surfaceAfter = gizmo_.orientSurface;
    st.placedBefore = placedBefore;
    gizmo_.undoSteps.push_back(st);
    gizmo_.redoSteps.clear();
    if (gizmo_.undoSteps.size() > 256) gizmo_.undoSteps.erase(gizmo_.undoSteps.begin());
}

void App::gizmoAfterUndo(bool redo) {
    const uint32_t id = doc_.activePartInfo().id;
    const size_t depth = doc_.undo.undoCount();
    auto& from = redo ? gizmo_.redoSteps : gizmo_.undoSteps;
    auto& to = redo ? gizmo_.undoSteps : gizmo_.redoSteps;
    // Undo took the stack from st.depth to st.depth - 1; redo brought it back to st.depth.
    if (from.empty()) return;
    // (an insert as a new Part: its undo takes that Part away, so there is no Part left to match)
    const bool gone = !redo && std::none_of(doc_.parts.begin(), doc_.parts.end(),
                                            [&](const auto& p) { return p.id == from.back().part; });
    if (!gone && (from.back().part != id || from.back().depth != (redo ? depth : depth + 1))) return;
    const GizmoState::Step st = from.back();
    from.pop_back();
    to.push_back(st);
    gizmo_.pivot = redo ? st.after : st.before;
    gizmo_.frame = redo ? st.frameAfter : st.frameBefore;
    gizmo_.orientSurface = redo ? st.surfaceAfter : st.surfaceBefore;
    gizmo_.pivotPlaced = redo || st.placedBefore;
    if (gizmo_.pivotPlaced) gizmo_.maskKey = gizmoMaskKey(); // (undo may have brought a mask back or taken it away)
    else gizmo_.centreKey = ~uint64_t(0);                    // the pivot follows the centre again
}

void App::applyGizmoNumbers() {
    updateGizmoPivot();
    const glm::vec3 move(gizmo_.move[0], gizmo_.move[1], gizmo_.move[2]);
    const glm::vec3 rot(gizmo_.rotate[0], gizmo_.rotate[1], gizmo_.rotate[2]);
    const float scale = gizmo_.scale / 100.0f;
    if (!(scale > 0.0f)) {
        status_ = "Scale must be above 0%";
        return;
    }
    const glm::mat3 f = gizmoFrame();
    if (!gizmo_.all && !gizmo_.folder && tubeGizmoBegin()) { // a Tube Part: its points, as one step
        MeshTransform t;
        t.pivot = gizmo_.pivot;
        t.frame = f;
        t.translate = move;
        t.rotate = eulerRotation(rot, f);
        t.scale = glm::vec3(scale);
        tubeGizmoApply(t);
        const glm::vec3 pivot0 = gizmo_.pivot;
        const glm::mat3 frameBefore = gizmo_.frame;
        const bool surfaceBefore = gizmo_.orientSurface;
        if (!tubeGizmoEnd("Curve points transformed")) return;
        gizmo_.pivot = pivot0 + move;
        gizmo_.pivotPlaced = true;
        if (gizmo_.orientSurface) gizmo_.frame = glm::mat3_cast(eulerRotation(rot, f)) * f;
        rememberGizmoStep(pivot0, frameBefore, surfaceBefore);
        return;
    }
    Args args;
    args["translate"] = vecText(move);
    args["rotate"] = vecText(rot);
    args["scale"] = double(scale);
    args["pivot"] = vecText(gizmo_.pivot);
    if (f != glm::mat3(1.0f)) args["orient"] = vecText(eulerDegrees(glm::quat_cast(f)));
    args["masked"] = gizmo_.useMask;
    if (gizmo_.falloff > 0.0f) args["falloff"] = double(gizmo_.falloff);
    std::string sym;
    if (symmetry_.x) sym += 'x';
    if (symmetry_.y) sym += 'y';
    if (symmetry_.z) sym += 'z';
    if (!sym.empty()) args["symmetry"] = sym;
    if (gizmo_.all) args["all"] = true;
    else if (gizmo_.folder && doc_.activePartInfo().folder) args["folder"] = true;
    const glm::vec3 pivot = gizmo_.pivot;
    const glm::mat3 frameBefore = gizmo_.frame;
    const bool surfaceBefore = gizmo_.orientSurface;
    runCommand("transform", args);
    if (!lastCommandOk_ || !doc_.undo.canUndo()) return;
    gizmo_.pivot = pivot + move;
    gizmo_.pivotPlaced = true;
    if (gizmo_.orientSurface) gizmo_.frame = glm::mat3_cast(eulerRotation(rot, f)) * f;
    rememberGizmoStep(pivot, frameBefore, surfaceBefore);
}

// ---------------------------------------------------------------------------
// Drawing
// ---------------------------------------------------------------------------

void App::drawGizmo() {
    if (!gizmoActive()) return;
    if (drag_ != Drag::Gizmo) updateGizmoPivot();
    drawGizmoPanel();
    if (!doc_.activePartInfo().visible) return;
    const ImVec2 mouse(mouseX_, mouseY_);
    const bool overCanvas = !ImGui::GetIO().WantCaptureMouse && canvasRect().contains(mouse.x, mouse.y);
    // (Ctrl too: Ctrl+drag copies with a move handle, clips with a scale ball; off the handles it masks)
    const H hoverBefore = gizmo_.hover;
    gizmo_.hover = drag_ == Drag::Gizmo ? gizmo_.handle : drag_ == Drag::None && overCanvas ? gizmoHandleAt(mouse.x, mouse.y) : H::None;
    if (gizmo_.hover != hoverBefore) gizmo_.hoverSince = ImGui::GetTime();
    // Resting on a handle a moment: what it does and what Shift, Ctrl and Alt change (the modifiers are invisible otherwise).
    if (drag_ == Drag::None && gizmo_.hover != H::None && ImGui::GetTime() - gizmo_.hoverSince > 0.6) {
        const H hv = gizmo_.hover;
        // (one line each: the action first, then a key per line; artist-qa 12-19)
        std::vector<const char*> lines;
        if (hv >= H::MoveX && hv <= H::MoveZ)
            lines = {tr("Move: drag"), tr("Shift: grid steps"), tr("Ctrl: move a copy"), tr("Alt: turn the gizmo toward the pointer"),
                     tr("Ctrl+Alt: in 15° steps")};
        else if (isMove(hv)) lines = {tr("Move: drag"), tr("Shift: grid steps"), tr("Ctrl: move a copy"), tr("Alt: move the gizmo only")};
        else if (isRotate(hv)) lines = {tr("Rotate: drag"), tr("Shift: 15° steps"), tr("Alt: turn the gizmo's axes only")};
        else if (hv == H::ScaleUniform) lines = {tr("Scale evenly: drag"), tr("Shift: 10% steps"), tr("Ctrl+Shift: inflate (push out along the surface)")};
        else
            lines = {tr("Scale along the axis: drag"), tr("Shift: 10% steps"), tr("Alt: the far side stays put"), tr("Ctrl: flatten from this end"),
                     tr("Ctrl+Alt: flatten from the far end"), tr("Ctrl+Shift: inflate (push out along the surface)")};
        std::string tip;
        for (const char* l : lines) tip += (tip.empty() ? "" : "\n") + std::string(l);
        ui::TooltipReplace(tip);
    }
    // All: a ring seen edge-on is faint and no handle (app/GizmoAll.h); resting on its end says what to do instead.
    int edgeOn = -1;
    ImVec2 centre0;
    if (gizmo_.mode == GizmoMode::All && drag_ == Drag::None && overCanvas && gizmo_.hover == H::None && gizmoProject(gizmo_.pivot, centre0) &&
        std::sqrt(dist2(mouse, centre0)) < ga::kTabs * gizmoRadius() * uiScale_) // (near the gizmo only: the screen is built per call)
        edgeOn = ga::fadedRingAt(gizmoAllScreen(), glm::vec2(mouse.x, mouse.y));
    const char* edgeOnText = edgeOn == 0   ? tr("X ring is edge-on: use Rotate (R) or turn the view")
                             : edgeOn == 1 ? tr("Y ring is edge-on: use Rotate (R) or turn the view")
                             : edgeOn == 2 ? tr("Z ring is edge-on: use Rotate (R) or turn the view")
                                           : nullptr;
    if (edgeOnText && edgeOn != gizmo_.edgeOnHint) status_ = edgeOnText; // (the status bar is short: the text also shows by the pointer)
    else if (!edgeOnText && gizmo_.edgeOnHint >= 0 && (status_ == tr("X ring is edge-on: use Rotate (R) or turn the view") ||
                                                       status_ == tr("Y ring is edge-on: use Rotate (R) or turn the view") ||
                                                       status_ == tr("Z ring is edge-on: use Rotate (R) or turn the view")))
        status_.clear(); // (moved off the line's end: the hint goes with it)
    gizmo_.edgeOnHint = edgeOn;
    ImDrawList* dl = ImGui::GetBackgroundDrawList(); // under the panels, over the model
    gLine = uiPrefs_.gizmoLineWeight;
    const int vtx0 = dl->VtxBuffer.Size; // (the handles' vertices from here fade as one: Opacity, Fade while dragging)
    const CanvasRect cr = canvasRect();
    dl->PushClipRect(ImVec2(cr.x, cr.y), ImVec2(cr.x + cr.w, cr.y + cr.h), true);
    const glm::vec3 c = gizmo_.pivot;
    const glm::mat3 f = gizmoFrame();
    const float L = gizmoWorldSize(), s = uiScale_;
    const glm::vec3 toEye = -camera_.forward();
    ImVec2 pc;
    if (!gizmoProject(c, pc)) {
        dl->PopClipRect();
        return;
    }
    const bool dragging = drag_ == Drag::Gizmo && gizmo_.handle != H::None;
    auto colorFor = [&](H h, int axis) {
        if (gizmo_.hover == h) return kHot;
        return axisColor(axis, 1.0f);
    };
    const float thick = 2.6f * s * gLine;
    const ImU32 shadow = kOutline;
    const bool all = gizmo_.mode == GizmoMode::All;
    const float viewRing = all ? ga::kViewRing : kViewRing;
    // The handles that aren't one axis (centre, view ring, even-scale tabs) are light grey, so the hover's yellow
    // stands out on them too; charcoal on a light flat background.
    const glm::vec3 bg = renderSettings_.backgroundColor;
    const bool lightBg = !renderSettings_.gradientBackground && glm::dot(bg, glm::vec3(0.2126f, 0.7152f, 0.0722f)) > 0.45f;
    const ImU32 plain = lightBg ? IM_COL32(48, 48, 52, 240) : IM_COL32(236, 236, 236, 240);
    auto neutral = [&](H h) { return gizmo_.hover == h ? kHot : plain; };
    auto planeSquare = [&](const ImVec2 q[4], int i) {
        const H h = H(int(H::PlaneYZ) + i);
        const bool hot = gizmo_.hover == h;
        const ImU32 col = colorFor(h, i);
        dl->AddConvexPolyFilled(q, 4, withAlpha(col, hot ? 0.6f : 0.3f));
        dl->AddPolyline(q, 4, withAlpha(shadow, 0.5f), ImDrawFlags_Closed, (1.2f * gLine + 1.3f) * s);
        dl->AddPolyline(q, 4, withAlpha(col, hot ? 1.0f : 0.8f), ImDrawFlags_Closed, 1.2f * gLine * s);
    };
    auto axisLabel = [&](ImVec2 at, ImVec2 dir, float px, ImU32 col, int i) {
        const ImVec2 p(at.x + dir.x * px * s - 3.5f * s, at.y + dir.y * px * s - 7.0f * s);
        const char* name = i == 0 ? "X" : i == 1 ? "Y" : "Z";
        dl->AddText(smallFont(), 12.0f * s, ImVec2(p.x + 1.0f * s, p.y + 1.0f * s), shadow, name);
        dl->AddText(smallFont(), 12.0f * s, p, col, name);
    };

    if (gizmo_.mode == GizmoMode::Move || gizmo_.mode == GizmoMode::Scale) {
        const bool move = gizmo_.mode == GizmoMode::Move;
        if (move) // plane squares, behind the arrows
            for (int i = 0; i < 3; ++i) {
                if (std::abs(glm::dot(f[i], toEye)) < 0.15f) continue;
                const glm::vec3 u = f[(i + 1) % 3], v = f[(i + 2) % 3];
                ImVec2 q[4];
                const float lo = 0.28f * L, hi = 0.48f * L;
                if (!gizmoProject(c + u * lo + v * lo, q[0]) || !gizmoProject(c + u * hi + v * lo, q[1]) ||
                    !gizmoProject(c + u * hi + v * hi, q[2]) || !gizmoProject(c + u * lo + v * hi, q[3]))
                    continue;
                planeSquare(q, i);
            }
        // Shafts with a cone (Move) or a ball (Scale) at the end, far ones first.
        int order[3] = {0, 1, 2};
        std::sort(order, order + 3, [&](int a, int b) { return glm::dot(f[a], toEye) < glm::dot(f[b], toEye); });
        for (int i : order) {
            ImVec2 a, b;
            if (!gizmoProject(c + f[i] * (0.2f * L), a) || !gizmoProject(c + f[i] * L, b)) continue;
            if (std::sqrt(dist2(a, b)) < 10.0f * s) { // pointing at the viewer: the arrow stands on a diagonal (GizmoAll.h)
                glm::vec2 from, to;
                if (!gizmoDepthArrow(i, from, to)) continue;
                a = ImVec2(from.x, from.y);
                b = ImVec2(to.x, to.y);
            }
            const float len = std::sqrt(dist2(a, b));
            const H h = H(int(move ? H::MoveX : H::ScaleX) + i);
            const bool hot = gizmo_.hover == h;
            const ImU32 col = colorFor(h, i);
            const ImVec2 dir((b.x - a.x) / len, (b.y - a.y) / len);
            drawShaft(dl, a, b, col, s);
            if (move) {
                const float head = 16.0f * s;
                drawCone(dl, b, ImVec2(b.x + dir.x * head, b.y + dir.y * head), (hot ? 6.5f : 5.5f) * s, col, s);
            } else {
                drawBall(dl, b, (hot ? 7.5f : 6.5f) * s, col, s);
            }
            axisLabel(b, dir, move ? 24.0f : 15.0f, col, i);
        }
        const H centre = move ? H::MoveView : H::ScaleUniform;
        const ImU32 cc = neutral(centre);
        if (move) {
            dl->AddCircle(pc, 10.0f * s, shadow, 32, thick + 2.0f * s);
            dl->AddCircle(pc, 10.0f * s, cc, 32, gizmo_.hover == centre ? thick : 2.0f * s);
        } else {
            drawBall(dl, pc, 9.0f * s, cc, s);
        }
    } else {
        // Rotate: rings with their back halves dimmed, the view ring outside them. In All, a ring seen nearly
        // edge-on (a line through the centre, over the shafts) and the back halves fade further: the shafts own it.
        // Within 15 degrees of edge-on it is faint and cannot be picked; up to 35 degrees only its rim picks (the
        // rest is drawn fainter), so what is drawn solid is what a press takes (app/GizmoAll.h).
        const ga::Screen sc0 = all ? gizmoAllScreen() : ga::Screen{};
        for (int i = 0; i < 3; ++i) {
            const glm::vec3 u = f[(i + 1) % 3], v = f[(i + 2) % 3];
            const H h = H(int(H::RotateX) + i);
            const bool hot = gizmo_.hover == h;
            const ImU32 col = colorFor(h, i);
            const float face = std::abs(glm::dot(f[i], toEye));
            const ga::Screen::Axis::RingPick pickMode = all ? ga::ringPickFor(face) : ga::Screen::Axis::RingFull;
            const bool faded = pickMode == ga::Screen::Axis::RingFaded;
            const float fade = faded ? 0.32f : all && !hot ? std::clamp(0.35f + face * 3.25f, 0.35f, 1.0f) : 1.0f;
            const ImU32 front = withAlpha(col, fade), back = withAlpha(col, faded ? 0.1f : all ? 0.18f : 0.28f);
            const ImU32 rest = withAlpha(col, fade * 0.45f); // (the rim-only ring's part that does not pick)
            const float w = hot ? thick + 0.8f * s : all ? 2.2f * s * gLine : thick;
            ImVec2 prev;
            bool havePrev = false, prevFront = true;
            for (int k = 0; k <= 96; ++k) {
                const float t = float(k) / 96.0f * 6.2831853f;
                const glm::vec3 r = u * std::cos(t) + v * std::sin(t);
                ImVec2 p;
                if (!gizmoProject(c + r * L, p)) {
                    havePrev = false;
                    continue;
                }
                const bool isFront = glm::dot(r, toEye) > -0.02f;
                if (havePrev) {
                    if (isFront && prevFront) {
                        const bool picks = !all || (ga::ringPointPicks(sc0, sc0.axis[i], glm::vec2(p.x, p.y)) &&
                                                    ga::ringPointPicks(sc0, sc0.axis[i], glm::vec2(prev.x, prev.y)));
                        if (!faded && picks) dl->AddLine(prev, p, withAlpha(shadow, fade * 0.8f), w + 2.0f * s);
                        dl->AddLine(prev, p, picks || faded ? front : rest, faded ? 1.4f * s * gLine : w);
                    } else {
                        dl->AddLine(prev, p, back, 1.4f * s * gLine);
                    }
                }
                prev = p;
                prevFront = isFront;
                havePrev = true;
            }
        }
        if (all) // a ring seen edge-on: grab dots on the ends of its line (beyond the arrow heads, inside the facing ring)
            for (int i = 0; i < 3; ++i) {
                if (!sc0.axis[i].capped) continue;
                const H h = H(int(H::RotateX) + i);
                for (const glm::vec2& cap : sc0.axis[i].cap) {
                    const float rad = (gizmo_.hover == h ? 6.0f : 4.5f) * s;
                    dl->AddCircleFilled(ImVec2(cap.x, cap.y), rad + 1.5f * s, withAlpha(shadow, 0.8f), 16);
                    dl->AddCircleFilled(ImVec2(cap.x, cap.y), rad, colorFor(h, i), 16);
                }
            }
        const ImU32 vc = neutral(H::RotateView);
        const float vw = gizmo_.hover == H::RotateView ? thick + 0.8f * s : 2.0f * s * gLine;
        dl->AddCircle(pc, gizmoRadius() * viewRing * s, withAlpha(shadow, 0.8f), 96, vw + 2.0f * s);
        dl->AddCircle(pc, gizmoRadius() * viewRing * s, vc, 96, vw);
        if (dragging && isRotate(gizmo_.handle) && !gizmo_.tangent) {
            // The swept angle as a pie, so the turn reads at a glance.
            const glm::vec3 a = gizmo_.handle == H::RotateView ? camera_.forward() : f[axisOf(gizmo_.handle)];
            const float ang = glm::degrees(gizmo_.current.rotate.w < 1.0f ? 2.0f * std::acos(std::clamp(gizmo_.current.rotate.w, -1.0f, 1.0f)) : 0.0f);
            const float signedAng = glm::dot(glm::vec3(gizmo_.current.rotate.x, gizmo_.current.rotate.y, gizmo_.current.rotate.z), a) < 0 ? -ang : ang;
            std::vector<ImVec2> pie{pc};
            const int steps = std::max(2, int(std::abs(signedAng) / 4.0f));
            const float radius = gizmo_.handle == H::RotateView ? L * viewRing : L;
            for (int k = 0; k <= steps; ++k) {
                const glm::quat q = glm::angleAxis(glm::radians(signedAng) * float(k) / float(steps), a);
                ImVec2 p;
                if (gizmoProject(c + (q * gizmo_.grabDir) * radius, p)) pie.push_back(p);
            }
            if (pie.size() >= 3) {
                for (size_t k = 1; k + 1 < pie.size(); ++k) dl->AddTriangleFilled(pie[0], pie[k], pie[k + 1], IM_COL32(255, 214, 92, 50));
                dl->AddLine(pie[0], pie[1], kHot, 1.5f * s);
                dl->AddLine(pie[0], pie.back(), kHot, 1.5f * s);
            }
        }
    }
    if (all) {
        // Over the rings: plane squares; the corner triangles on the screen diagonals (free move in the view plane, as
        // the centre does; the arrows move along their axes); the even-scale outer ring; then each axis (far ones
        // first) as a thin shaft with its scale ball and, past a gap, its move cone -- well inside the rings, or past
        // the outer ring with Arrows outside, drawn over it where they cross; the centre.
        const ga::Screen sc = gizmoAllScreen();
        auto im = [](glm::vec2 p) { return ImVec2(p.x, p.y); };
        int planes[3] = {0, 1, 2}; // far ones first, as ga::pick stacks them
        std::sort(planes, planes + 3, [&](int a, int b) { return sc.axis[a].planeDepth < sc.axis[b].planeDepth; });
        for (int i : planes) {
            if (!sc.axis[i].plane) continue;
            const ImVec2 q[4] = {im(sc.axis[i].quad[0]), im(sc.axis[i].quad[1]), im(sc.axis[i].quad[2]), im(sc.axis[i].quad[3])};
            planeSquare(q, i);
        }
        for (int k = 0; k < 4; ++k) { // a small triangle pointing out along its diagonal
            const glm::vec2 at = sc.corner[k];
            const glm::vec2 dir = glm::normalize(at - glm::vec2(pc.x, pc.y));
            const glm::vec2 side(-dir.y, dir.x);
            const float out = (gizmo_.hover == H::MoveView ? 10.0f : 9.0f) * s, back = 6.0f * s, half = 7.0f * s;
            const ImVec2 apex = im(at + dir * out), b0 = im(at - dir * back + side * half), b1 = im(at - dir * back - side * half);
            const ImVec2 apexS = im(at + dir * (out + 1.5f * s)), b0S = im(at - dir * (back + 1.5f * s) + side * (half + 1.5f * s)),
                         b1S = im(at - dir * (back + 1.5f * s) - side * (half + 1.5f * s));
            dl->AddTriangleFilled(apexS, b0S, b1S, withAlpha(shadow, 0.8f));
            dl->AddTriangleFilled(apex, b0, b1, neutral(H::MoveView));
        }
        // The outer ring: thin, all the way round; drag it to scale evenly about the pivot (its label shows while it is hot).
        const float ringR = ga::kTabs * gizmoRadius() * s;
        const bool ringHot = gizmo_.hover == H::ScaleUniform;
        const float rw = (ringHot ? 3.4f : 1.8f) * s * gLine;
        dl->AddCircle(pc, ringR, shadow, 128, rw + 2.0f * s);
        dl->AddCircle(pc, ringR, neutral(H::ScaleUniform), 128, rw);
        int order[3] = {0, 1, 2};
        std::sort(order, order + 3, [&](int a, int b) { return sc.axis[a].depth < sc.axis[b].depth; });
        for (int i : order) {
            const ga::Screen::Axis& ax = sc.axis[i];
            if (ax.depthArrow) { // pointing at the viewer: its arrow and ball stand on a screen diagonal (a dot ringed round marks "along the view")
                const H hm = H(int(H::MoveX) + i), hs = H(int(H::ScaleX) + i);
                const glm::vec2 dir = glm::normalize(ax.dTip - ax.dFrom);
                const glm::vec2 base = ax.dTip - dir * (ga::kHeadPx * s);
                drawShaft(dl, im(ax.dFrom), im(base), colorFor(hm, i), s);
                drawCone(dl, im(base), im(ax.dTip), (gizmo_.hover == hm ? 6.5f : 5.5f) * s, colorFor(hm, i), s);
                drawBall(dl, im(ax.dBallAt), (ga::kBallPx + (gizmo_.hover == hs ? 1.0f : 0.0f)) * s, colorFor(hs, i), s);
                dl->AddCircle(im(ax.dTip - dir * (ga::kHeadPx * s * 0.5f)), 3.0f * s, withAlpha(shadow, 0.9f), 12, 1.0f * s);
                continue;
            }
            if (!ax.arrow) continue;
            const H h = H(int(H::MoveX) + i);
            const ImU32 col = colorFor(h, i);
            const glm::vec2 dir = glm::normalize(ax.tip - ax.from);
            const glm::vec2 base = ax.tip - dir * (ga::kHeadPx * s);
            drawShaft(dl, im(ax.from), im(base), col, s);
            drawCone(dl, im(base), im(ax.tip), (gizmo_.hover == h ? 6.5f : 5.5f) * s, col, s);
            if (ax.ball) {
                const H b = H(int(H::ScaleX) + i);
                drawBall(dl, im(ax.ballAt), (ga::kBallPx + (gizmo_.hover == b ? 1.0f : 0.0f)) * s, colorFor(b, i), s);
            }
        }
        if (ringHot || (dragging && gizmo_.handle == H::ScaleUniform)) {
            const char* label = tr("Scale all");
            const ImVec2 size = ImGui::CalcTextSize(label);
            const float t = 0.7853982f; // (upper right)
            const ImVec2 at(pc.x + std::cos(t) * (ringR + 8.0f * s), pc.y - std::sin(t) * (ringR + 8.0f * s) - size.y);
            dl->AddRectFilled(ImVec2(at.x - 4 * s, at.y - 2 * s), ImVec2(at.x + size.x + 4 * s, at.y + size.y + 2 * s),
                              IM_COL32(20, 20, 22, 210), 4.0f * s);
            dl->AddText(at, kHot, label);
        }
        const ImU32 cc = neutral(H::MoveView);
        dl->AddCircle(pc, 10.0f * s, shadow, 32, thick + 2.0f * s);
        dl->AddCircle(pc, 10.0f * s, cc, 32, gizmo_.hover == H::MoveView ? thick : 2.0f * s);
    }
    // The pivot.
    dl->AddCircleFilled(pc, 3.5f * s, IM_COL32(255, 255, 255, 230), 16);
    dl->AddCircle(pc, 3.5f * s, shadow, 16, 1.0f);
    {   // Opacity, and (while a handle is dragged) the fade that lets the model show through; the readout below stays whole.
        const float fade = dragging && uiPrefs_.gizmoFadeWhileDragging ? uiPrefs_.gizmoFadeTo : 1.0f;
        const float k = std::clamp(uiPrefs_.gizmoOpacity * fade, 0.0f, 1.0f);
        gizmo_.alphaNow = k;
        if (k < 0.999f)
            for (int i = vtx0; i < dl->VtxBuffer.Size; ++i) {
                ImU32& c = dl->VtxBuffer[i].col;
                c = (c & 0x00ffffffu) | (ImU32(float(c >> 24) * k + 0.5f) << 24);
            }
    }
    if (!gizmo_.readout.empty()) {
        const float below = all ? (uiPrefs_.gizmoArrowsOutside ? ga::kShaftHiOut + 0.3f : ga::kTabs + 0.12f) : 0.55f;
        const ImVec2 at(pc.x + 18.0f * s, pc.y + gizmoRadius() * s * below); // (All: below it all, arrow heads included)
        const ImVec2 size = ImGui::CalcTextSize(gizmo_.readout.c_str());
        dl->AddRectFilled(ImVec2(at.x - 5 * s, at.y - 3 * s), ImVec2(at.x + size.x + 5 * s, at.y + size.y + 3 * s),
                          IM_COL32(20, 20, 22, 210), 4.0f * s);
        dl->AddText(at, kHot, gizmo_.readout.c_str());
    }
    if (edgeOnText) {
        const ImVec2 at(mouse.x + 16.0f * s, mouse.y + 18.0f * s);
        const ImVec2 size = ImGui::CalcTextSize(edgeOnText);
        dl->AddRectFilled(ImVec2(at.x - 5 * s, at.y - 3 * s), ImVec2(at.x + size.x + 5 * s, at.y + size.y + 3 * s),
                          IM_COL32(20, 20, 22, 210), 4.0f * s);
        dl->AddText(at, IM_COL32(236, 236, 236, 240), edgeOnText);
    }
    if (gizmo_.pivotOnly && drag_ == Drag::Gizmo) {
        const char* hint = gizmo_.handle >= H::MoveX && gizmo_.handle <= H::MoveZ
                               ? "Turning the gizmo only (Ctrl: 15 degree steps)"
                               : "Moving the gizmo only";
        dl->AddText(ImVec2(pc.x + 18.0f * s, pc.y - gizmoRadius() * s * 0.7f), IM_COL32(230, 230, 230, 230), hint);
    }
    dl->PopClipRect();
}

void App::drawGizmoPanel() {
    const CanvasRect c = wholeCanvasRect();
    // A phone in the 2027 preview: it comes up folded to its title bar above the Tools pill (a finger's height, one tap opens it), so the
    // pill with its Done button and the model stay clear.
    const bool phone = phone2027() && p27_.shelf.h > 0.0f;
    const float foot = phone ? std::min(p27_.shelf.y, p27_.dock.y) - 8.0f * uiScale_ : c.y + c.h - 12.0f * uiScale_; // it never grows past this
    ImGui::SetNextWindowPos(ImVec2(c.x + (phone ? 8.0f : 12.0f) * uiScale_, foot),
                            phone ? ImGuiCond_Appearing : ImGuiCond_FirstUseEver, ImVec2(0.0f, 1.0f));
    ImGui::SetNextWindowSize(ImVec2(270.0f * uiScale_, 0.0f), ImGuiCond_Always);
    if (phone) {
        ImGui::SetNextWindowSizeConstraints(ImVec2(270.0f * uiScale_, 0.0f), ImVec2(270.0f * uiScale_, std::max(44.0f * uiScale_, foot - c.y))); // (then it scrolls)
        ImGui::SetNextWindowCollapsed(true, ImGuiCond_Appearing);
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(ImGui::GetStyle().FramePadding.x, (44.0f * uiScale_ - ImGui::GetFontSize()) * 0.5f));
    }
    const bool open = ImGui::Begin(tr("Gizmo"), nullptr, ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoSavedSettings);
    if (phone) ImGui::PopStyleVar();
    if (open) {
        drawGizmoContents(true);
        // Opening Look makes the panel taller: it grows upward rather than off the bottom of the canvas.
        const ImVec2 pos = ImGui::GetWindowPos();
        const float over = pos.y + ImGui::GetWindowHeight() - foot;
        if (over > 0.5f) ImGui::SetWindowPos(ImVec2(pos.x, std::max(c.y, pos.y - over)));
    }
    ImGui::End();
}

// The gizmo's look: Handle size, Line weight, Opacity, Fade while dragging (and how far), with a Reset. Live: the gizmo on the canvas
// follows every drag of a slider. In Draw > Camera and in the Gizmo panel (the suffix keeps their widget ids apart).
void App::drawGizmoLook(const char* idSuffix) {
    auto slider = [&](const char* id, float* value, float lo, float hi, const char* format, const char* title, const char* help) {
        float pct = *value * 100.0f;
        ImGui::SetNextItemWidth(-1.0f);
        if (ui::SliderInside((std::string("##") + id + idSuffix).c_str(), &pct, lo * 100.0f, hi * 100.0f, format))
            *value = std::clamp(pct / 100.0f, lo, hi);
        ui::HelpText(title, nullptr, help, kPath);
    };
    UiPrefs& p = uiPrefs_;
    slider("gizmo_size", &p.gizmoSize, 0.7f, 1.6f, "Handle size %.0f%%", "Handle size",
           "How big the Transform gizmo is on screen: its arrows and rings and the outer ring that scales. 100%: as it has always been.");
    slider("gizmo_line", &p.gizmoLineWeight, 0.5f, 2.0f, "Line weight %.0f%%", "Line weight",
           "How thick the gizmo's lines are: thinner to see more of the model, thicker for a pen or a big screen.");
    slider("gizmo_opacity", &p.gizmoOpacity, 0.3f, 1.0f, "Opacity %.0f%%", "Opacity",
           "How solid the gizmo is while you are not dragging it. 100%: fully solid.");
    ui::Checkbox((std::string("Fade while dragging##gizmo_fade") + idSuffix).c_str(), &p.gizmoFadeWhileDragging);
    ui::HelpText("Fade while dragging", nullptr,
                 "While you drag a handle the whole gizmo fades, so the model under it shows. On by default.", kPath);
    if (p.gizmoFadeWhileDragging)
        slider("gizmo_fade_to", &p.gizmoFadeTo, 0.2f, 0.8f, "Opacity while dragging %.0f%%", "Opacity while dragging",
               "How much of the gizmo's opacity is left while you drag a handle (the readout stays clear).");
    const bool changed = p.gizmoSize != 1.0f || p.gizmoLineWeight != 1.0f || p.gizmoOpacity != 1.0f ||
                         !p.gizmoFadeWhileDragging || p.gizmoFadeTo != 0.5f;
    ImGui::BeginDisabled(!changed);
    if (ImGui::Button((std::string(tr("Reset gizmo look")) + "##gizmo_look_reset" + idSuffix).c_str(), ImVec2(-1.0f, 0.0f))) {
        p.gizmoSize = p.gizmoLineWeight = p.gizmoOpacity = 1.0f;
        p.gizmoFadeWhileDragging = true;
        p.gizmoFadeTo = 0.5f;
    }
    ImGui::EndDisabled();
    ui::HelpText("Reset gizmo look", nullptr, "Handle size, line weight, opacity and fade back to how they came.", kPath);
}

void App::drawGizmoContents(bool compact) {
    ui::Segmented(*this, {"tool.draw", "tool.move", "tool.scale", "tool.rotate", "tool.gizmo_all"});
    if (!compact && !gizmoActive()) {
        ImGui::TextDisabled("%s", tr("Q W E R: Draw, Move, Scale, Rotate; Shift+W: All"));
        return;
    }
    // Pivot.
    ImGui::SetNextItemWidth(-1.0f);
    float pivot[3] = {gizmo_.pivot.x, gizmo_.pivot.y, gizmo_.pivot.z};
    if (ImGui::DragFloat3("##pivot", pivot, 0.005f, 0.0f, 0.0f, "%.3f")) {
        gizmo_.pivot = glm::vec3(pivot[0], pivot[1], pivot[2]);
        gizmo_.pivotPlaced = true;
    }
    ui::HelpText("Pivot", nullptr,
                 "Where the gizmo sits: rotation and scaling turn about this point. It follows the centre of what "
                 "moves until you place it: Alt+drag the gizmo, Alt+click the model, To Surface, or type here.",
                 kPath);
    ui::Segmented(*this, {"gizmo.reset_pivot", "gizmo.snap_pivot"});
    {   // The pivot menu: where the gizmo sits by itself (remembered for the session).
        static constexpr const char* kPivotNames[4] = {"Unmasked centre", "Centre of mass", "Masked centre", "Mask border centre"};
        const int cur = std::clamp(gizmo_.pivotKind, 0, 3);
        ImGui::SetNextItemWidth(-1.0f);
        if (ImGui::BeginCombo((std::string("##gizmo_pivot_kind") + (compact ? "_c" : "")).c_str(),
                              (std::string(tr("Pivot at")) + ": " + tr(kPivotNames[cur])).c_str(), ImGuiComboFlags_HeightRegular)) {
            for (int k = 0; k < 4; ++k)
                if (ImGui::Selectable(tr(kPivotNames[k]), k == cur, 0, ImVec2(0.0f, 28.0f * uiScale_))) setGizmoPivotKind(k);
            ImGui::EndCombo();
        }
        ui::HelpText("Pivot at", nullptr,
                     "Where the pivot sits by itself: Unmasked centre (the centre of what moves, the default), Centre of mass "
                     "(where the surface balances), Masked centre (the middle of the masked zone), Mask border centre (the middle "
                     "of the ring where masked meets free). Alt+drag or Alt+click still places it by hand; Reset puts it back.",
                     kPath);
    }
    if (gizmo_.turned) { // visible while the axes are turned by hand: the labelled way back
        if (ImGui::Button((std::string(tr("Reset gizmo orientation")) + "##gizmo_reset_orient" +
                           (compact ? "_c" : "")).c_str(), ImVec2(-1.0f, 28.0f * uiScale_)))
            resetGizmoOrientation();
        ui::HelpText("Reset gizmo orientation", nullptr,
                     "Turn the axes back to the world's (or the surface's), as they were before Alt+drag turned them. The pivot and "
                     "the model stay where they are.",
                     kPath);
    }
    ui::Segmented(*this, {"gizmo.center_origin", "gizmo.drop_floor"}); // Origin tools
    ui::Segmented(*this, {"gizmo.orient_world", "gizmo.orient_surface"});
    ui::Segmented(*this, {"gizmo.use_mask", "gizmo.folder", "gizmo.all"});
    if (gizmo_.mode == GizmoMode::All) ui::Segmented(*this, {"gizmo.duplicate", "gizmo.arrows_outside"}); // (All mode's own look option)
    else ui::Segmented(*this, {"gizmo.duplicate"});
    float pct = gizmo_.falloff * 100.0f;
    ImGui::SetNextItemWidth(-1.0f);
    if (ui::SliderInside("##gizmo_falloff", &pct, 0.0f, 50.0f, "Falloff %.0f%%")) gizmo_.falloff = pct / 100.0f;
    ui::HelpText("Falloff", nullptr,
                 "A soft joint for posing: the movement eases in over this distance from the masked part (a share "
                 "of the Part's size), so a hard mask edge bends smoothly instead of creasing. It reaches at most half of "
                 "each free area, so a small one still moves fully in its middle. 0: the mask as it is.",
                 kPath);
    if (ImGui::CollapsingHeader((std::string(tr("Look")) + "##gizmo_look_head").c_str())) drawGizmoLook("_panel"); // (Draw > Camera has the same)
    ImGui::Separator();
    // Numeric entry: one transform about the pivot, along the gizmo's axes.
    const float labelW = ImGui::CalcTextSize("Rotate ").x + ImGui::GetStyle().ItemSpacing.x;
    auto row = [&](const char* label, const char* id, float* v, int n, const char* format, const char* help) {
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(label);
        ImGui::SameLine(labelW + ImGui::GetStyle().WindowPadding.x);
        const float spacing = ImGui::GetStyle().ItemSpacing.x * 0.5f;
        const float w = (ImGui::GetContentRegionAvail().x - spacing * float(n - 1)) / float(n);
        for (int i = 0; i < n; ++i) {
            if (i) ImGui::SameLine(0.0f, spacing);
            ImGui::SetNextItemWidth(w);
            const std::string itemId = std::string("##") + id + (n > 1 ? std::string("_") + "xyz"[i] : std::string());
            ImGui::InputFloat(itemId.c_str(), &v[i], 0.0f, 0.0f, format);
            ui::HelpText(label, nullptr, help, kPath);
        }
    };
    row(tr("Move"), "gizmo_move", gizmo_.move, 3, "%.3g", "Distance to move along X, Y and Z (the gizmo's axes) when you press Apply.");
    row(tr("Rotate"), "gizmo_rotate", gizmo_.rotate, 3, "%.3g",
        "Degrees to turn about X, then Y, then Z (the gizmo's axes, through the pivot) when you press Apply.");
    row(tr("Scale"), "gizmo_scale", &gizmo_.scale, 1, "%.1f%%", "Size to scale to about the pivot when you press Apply (100% = unchanged).");
    const float w = (ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x) * 0.5f;
    if (ImGui::Button(tr("Apply"), ImVec2(w, 0))) applyGizmoNumbers();
    ui::HelpText("Apply", nullptr,
                 "Move, rotate and scale by the numbers above, about the pivot, as one undo step (the transform "
                 "command). Masked parts stay; with symmetry on, a masked transform is mirrored.",
                 kPath);
    ImGui::SameLine();
    if (ImGui::Button(tr("Clear"), ImVec2(w, 0))) {
        std::fill(gizmo_.move, gizmo_.move + 3, 0.0f);
        std::fill(gizmo_.rotate, gizmo_.rotate + 3, 0.0f);
        gizmo_.scale = 100.0f;
    }
    ui::HelpText("Clear", nullptr, "Set Move and Rotate back to 0 and Scale to 100%.", kPath);
    ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyle().Colors[ImGuiCol_TextDisabled]);
    ImGui::TextWrapped("%s", tr("Shift snaps (15 deg, grid, 10%). Alt+drag the gizmo: move it only, an arrow turns it. Alt+click the model: pivot there."));
    ImGui::PopStyleColor();
}

} // namespace sf

