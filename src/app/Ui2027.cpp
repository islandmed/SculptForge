// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The 2027 interface (Preferences > Interface; on by default, Classic untouched while it is off):
// the Ember look (Theme.cpp), the Tool Shelf (the brushes in seven families, each a flyout of the brushes that already exist)
// and the Stroke Dock (Raise / Lower, Size, Intensity, Falloff with its curve, Detail with dynamic topology, symmetry) as
// floating panels over the 3D view. Both use the controls the panels already have, so nothing here changes what a brush does.
//
// Rules this file keeps (standards/ui-ux.md): every control is drawn and labeled; each panel folds to a labeled pill that
// brings it back (click or drag); the flyout closes by its Close button, a click outside it or Esc; a press on a family tile
// that drags onto a brush picks it; touch targets are 44 px (the dock raises its rows to that on a touch layout).
#include "app/App.h"
#include "app/UiLayout.h"
#include "app/Theme.h"
#include "app/Shell.h"
#include "app/Ui.h"
#include "app/Ui2027Parts.h"
#include "app/ValueReset.h"
#include "app/I18n.h"
#include "app/StartPick.h"
#include <IconsLucide.h>
#include "core/TierConfig.h"
#include "render/GL.h"

#include <imgui_internal.h>

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>

namespace sf {

namespace {

using ui2027::Family;

std::filesystem::path fsPath(const std::string& utf8) { return std::filesystem::path(std::u8string(utf8.begin(), utf8.end())); }

constexpr ImGuiWindowFlags kPanelFlags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize |
                                         ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing |
                                         ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoBackground;

// The shelf's tiles: the seven families, then Mask and the Library.
constexpr int kMaskTile = ui2027::kFamilyCount, kLibraryTile = ui2027::kFamilyCount + 1, kTileCount = ui2027::kFamilyCount + 2;

std::string actionIdOf(BrushType t) { // "brush.sharpcrease": the spelling Config.cpp registers
    std::string id = "brush.";
    for (const char* c = brushName(t); *c; ++c)
        if (*c != ' ') id += char(std::tolower(static_cast<unsigned char>(*c)));
    return id;
}

// Our own 24-grid glyphs (1.75 px strokes), one per tile: drawn here so the shelf needs no new font icons. `r` is the half size.
void drawGlyph(ImDrawList* dl, ImVec2 c, float r, int tile, ImU32 col, float w) {
    auto P = [&](float x, float y) { return ImVec2(c.x + x * r, c.y + y * r); };
    auto line = [&](float x0, float y0, float x1, float y1) { dl->AddLine(P(x0, y0), P(x1, y1), col, w); };
    auto poly = [&](std::initializer_list<ImVec2> pts) {
        ImVec2 q[16];
        int n = 0;
        for (const ImVec2& p : pts) q[n++] = P(p.x, p.y);
        dl->AddPolyline(q, n, col, 0, w);
    };
    switch (tile) {
    case int(Family::Build): // a mound rising from the surface, an arrow up
        poly({{-0.9f, 0.7f}, {-0.55f, 0.7f}, {-0.3f, 0.1f}, {0.0f, -0.1f}, {0.3f, 0.1f}, {0.55f, 0.7f}, {0.9f, 0.7f}});
        line(0.0f, -0.35f, 0.0f, -0.9f);
        poly({{-0.25f, -0.62f}, {0.0f, -0.9f}, {0.25f, -0.62f}});
        break;
    case int(Family::Carve): // a groove cut into the surface
        poly({{-0.9f, -0.2f}, {-0.2f, -0.2f}, {0.0f, 0.6f}, {0.2f, -0.2f}, {0.9f, -0.2f}});
        line(-0.9f, -0.75f, -0.5f, -0.75f);
        line(0.5f, -0.75f, 0.9f, -0.75f);
        break;
    case int(Family::Smooth): { // a wave that settles into a line
        ImVec2 q[14];
        for (int i = 0; i < 14; ++i) {
            const float u = float(i) / 13.0f;
            q[i] = P(-0.9f + 1.8f * u, std::sin(u * 7.0f) * 0.5f * (1.0f - u));
        }
        dl->AddPolyline(q, 14, col, 0, w);
        break;
    }
    case int(Family::Move): // four arrows
        line(-0.85f, 0.0f, 0.85f, 0.0f);
        line(0.0f, -0.85f, 0.0f, 0.85f);
        poly({{-0.55f, -0.3f}, {-0.85f, 0.0f}, {-0.55f, 0.3f}});
        poly({{0.55f, -0.3f}, {0.85f, 0.0f}, {0.55f, 0.3f}});
        poly({{-0.3f, -0.55f}, {0.0f, -0.85f}, {0.3f, -0.55f}});
        poly({{-0.3f, 0.55f}, {0.0f, 0.85f}, {0.3f, 0.55f}});
        break;
    case int(Family::Inflate): // a ball that swells: a circle with ticks
        dl->AddCircle(c, r * 0.5f, col, 28, w);
        for (int k = 0; k < 8; ++k) {
            const float a = 0.3927f + 0.7854f * float(k);
            dl->AddLine(P(std::cos(a) * 0.72f, std::sin(a) * 0.72f), P(std::cos(a) * 0.95f, std::sin(a) * 0.95f), col, w);
        }
        break;
    case int(Family::Trim): // a mound cut flat by a plane
        poly({{-0.9f, 0.7f}, {-0.5f, 0.7f}, {-0.3f, -0.15f}, {0.3f, -0.15f}, {0.5f, 0.7f}, {0.9f, 0.7f}});
        line(-0.9f, -0.5f, -0.45f, -0.5f);
        line(-0.15f, -0.5f, 0.15f, -0.5f);
        line(0.45f, -0.5f, 0.9f, -0.5f);
        break;
    case int(Family::Detail): // small stamps in a grid
        for (int gy = -1; gy <= 1; ++gy)
            for (int gx = -1; gx <= 1; ++gx) dl->AddCircle(P(float(gx) * 0.6f, float(gy) * 0.6f), r * 0.14f, col, 12, w * 0.9f);
        break;
    case kMaskTile: // a masked disc: outline and a hatched half
        dl->AddCircle(c, r * 0.8f, col, 28, w);
        line(-0.55f, 0.35f, -0.1f, -0.15f);
        line(-0.3f, 0.6f, 0.2f, 0.05f);
        line(0.0f, 0.75f, 0.5f, 0.2f);
        break;
    default: // the Library: a stack of tiles
        for (int gy = 0; gy < 2; ++gy)
            for (int gx = 0; gx < 2; ++gx) {
                const ImVec2 a = P(-0.85f + 0.95f * float(gx), -0.85f + 0.95f * float(gy)), b = P(-0.15f + 0.95f * float(gx), -0.15f + 0.95f * float(gy));
                dl->AddRect(a, b, col, 3.0f, 0, w);
            }
        break;
    }
}

// The glass the panels are made of: the 3D view blurred (blurTex, made each frame by captureGlassBackdrop; 0 = none yet, or solid panels),
// a tint over it, a hairline and a lit top edge. Without the blur the tint is dense, so the legacy overlays behind don't read through.
void drawGlass(ImDrawList* dl, ImVec2 a, ImVec2 b, float rounding, float s, bool solid, bool light, GLuint blurTex = 0) {
    const bool blur = blurTex != 0 && !solid;
    const float alpha = solid ? 1.0f : blur ? (light ? 0.80f : 0.74f) : light ? 0.96f : 0.94f;
    for (int i = 3; i >= 1; --i) // a soft shadow: three faint rings
        dl->AddRectFilled(ImVec2(a.x - float(i) * 2.0f * s, a.y - float(i) * s), ImVec2(b.x + float(i) * 2.0f * s, b.y + float(i) * 3.0f * s),
                          IM_COL32(0, 0, 0, light ? 10 : 22), rounding + float(i) * 2.0f * s);
    if (blur) { // (the texture is the window's frame, y up: a panel's corners map straight onto it)
        const ImVec2 d = ImGui::GetIO().DisplaySize;
        dl->AddImageRounded(ImTextureID(uintptr_t(blurTex)), a, b, ImVec2(a.x / d.x, 1.0f - a.y / d.y), ImVec2(b.x / d.x, 1.0f - b.y / d.y),
                            IM_COL32_WHITE, rounding);
    }
    dl->AddRectFilled(a, b, theme::u32(theme::panelBg, alpha), rounding);
    dl->AddRect(a, b, theme::u32(theme::text, light ? 0.16f : 0.12f), rounding, 0, 1.0f);
    dl->AddLine(ImVec2(a.x + rounding, a.y + 1.0f), ImVec2(b.x - rounding, a.y + 1.0f), light ? IM_COL32(255, 255, 255, 140) : IM_COL32(255, 255, 255, 34), 1.0f);
}

// A small triangle: the fold handle's chevron (dir 0 left, 1 right, 2 up, 3 down).
// A brush tile whose picture is still being made: the plain brush glyph, never an empty disc.
void thumbWaiting(ImDrawList* dl, ImVec2 centre) {
    const ImVec2 ts = ImGui::CalcTextSize(ICON_LC_BRUSH);
    dl->AddText(ImVec2(centre.x - ts.x * 0.5f, centre.y - ts.y * 0.5f), theme::u32(theme::textDim), ICON_LC_BRUSH);
}

void drawChevron(ImDrawList* dl, ImVec2 c, float r, int dir, ImU32 col) {
    ImVec2 p[3];
    switch (dir) {
    case 0: p[0] = {c.x + r * 0.5f, c.y - r}; p[1] = {c.x + r * 0.5f, c.y + r}; p[2] = {c.x - r * 0.7f, c.y}; break;
    case 1: p[0] = {c.x - r * 0.5f, c.y - r}; p[1] = {c.x - r * 0.5f, c.y + r}; p[2] = {c.x + r * 0.7f, c.y}; break;
    case 2: p[0] = {c.x - r, c.y + r * 0.5f}; p[1] = {c.x + r, c.y + r * 0.5f}; p[2] = {c.x, c.y - r * 0.7f}; break;
    default: p[0] = {c.x - r, c.y - r * 0.5f}; p[1] = {c.x + r, c.y - r * 0.5f}; p[2] = {c.x, c.y + r * 0.7f}; break;
    }
    dl->AddTriangleFilled(p[0], p[1], p[2], col);
}

// A labeled fold handle: click toggles it, and a drag past a few pixels toward `towards` (the edge for a fold, away from it for an
// unfold) does too, once per press (ui-ux 3: a handle that toggles on click also follows a drag). Returns true on the toggle.
bool foldHandle(const char* id, ImVec2 size, const char* label, int chevron, ImVec2 towards, float s, bool pill, bool accentFill = false) {
    ImGui::InvisibleButton(id, size);
    const bool hovered = ImGui::IsItemHovered(), active = ImGui::IsItemActive();
    static ImGuiID draggedFor = 0;
    bool toggled = false;
    const ImGuiID me = ImGui::GetItemID();
    if (active) {
        const ImVec2 d = ImGui::GetMouseDragDelta(ImGuiMouseButton_Left, 0.0f);
        if (draggedFor != me && (d.x * towards.x + d.y * towards.y) > 10.0f * s) {
            draggedFor = me;
            toggled = true;
        }
    } else if (ImGui::IsItemDeactivated()) {
        if (draggedFor != me && ImGui::IsItemHovered()) toggled = true; // a click
        draggedFor = 0;
    }
    // (a handle that vanished mid-drag, a fold that took its own handle away, never saw its release: nothing is held now, so nothing stays latched)
    if (!ImGui::IsMouseDown(ImGuiMouseButton_Left)) draggedFor = 0;
    const ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    if (accentFill) dl->AddRectFilled(a, b, theme::u32(hovered || active ? theme::accentHover : theme::accent, 1.0f), 6.0f * s); // (the way out of a mode: easy to find)
    else if (pill || hovered || active) dl->AddRectFilled(a, b, theme::u32(active ? theme::buttonPressed : hovered ? theme::buttonHover : theme::button, pill ? 0.95f : 0.8f), 6.0f * s);
    const ImFont* font = ImGui::GetFont();
    const float fs = font->FontSize;
    const float tw = ImGui::CalcTextSize(label).x;
    const float total = tw + 12.0f * s + 8.0f * s;
    const float x0 = a.x + (size.x - total) * 0.5f;
    const ImU32 ink = accentFill ? theme::u32(theme::textOnAccent) : theme::u32(theme::text);
    drawChevron(dl, ImVec2(x0 + 4.0f * s, (a.y + b.y) * 0.5f), 4.0f * s, chevron, ink);
    dl->AddText(ImVec2(x0 + 12.0f * s, (a.y + b.y) * 0.5f - fs * 0.5f), accentFill ? ink : theme::u32(hovered ? theme::textHover : theme::text), label);
    return toggled;
}

static_assert(ui2027::kPartsMaskGlyph == kMaskTile && ui2027::kPartsLibraryGlyph == kLibraryTile);

} // namespace

// The same pieces for the phone layout (Ui2027Phone.cpp; Ui2027Parts.h).
namespace ui2027 {
void glass(ImDrawList* dl, ImVec2 a, ImVec2 b, float rounding, float s, bool solid, bool light, unsigned blurTexture) { drawGlass(dl, a, b, rounding, s, solid, light, GLuint(blurTexture)); }
void glyph(ImDrawList* dl, ImVec2 centre, float halfSize, int tile, ImU32 colour, float width) { drawGlyph(dl, centre, halfSize, tile, colour, width); }
void chevron(ImDrawList* dl, ImVec2 centre, float r, int dir, ImU32 colour) { drawChevron(dl, centre, r, dir, colour); }
bool handle(const char* id, ImVec2 size, const char* label, int chevronDir, ImVec2 towards, float s, bool pill) { return foldHandle(id, size, label, chevronDir, towards, s, pill); }
} // namespace ui2027

namespace {
bool pocketCanvas(const CanvasRect& canvas, float s) { return canvas.w < 600.0f * s; }
} // namespace

namespace {

// A fold is a short glide, not a pop (owner 12-20, "slick"): each panel keeps a 0..1 openness that eases toward its target over ~180 ms; the
// panel fades and slides a few pixels toward its pill while the pill fades in at the very place the panel was (same anchor, same edge).
constexpr float kFoldSeconds = 0.18f;
float easeFold(float t) { return t * t * (3.0f - 2.0f * t); }
bool stepOpen(float& t, bool open, float dt) { // true while it is still moving
    const float target = open ? 1.0f : 0.0f;
    if (t == target) return false;
    const float d = dt / kFoldSeconds;
    t = open ? std::min(1.0f, t + d) : std::max(0.0f, t - d);
    return t != target;
}
// Fade everything a window drew since vertex `from`: the glass, the text, the glyphs (custom draw-list colours ignore the style alpha).
void fadeVerts(ImDrawList* dl, int from, float a) {
    if (a >= 0.999f) return;
    const int ia = int(std::clamp(a, 0.0f, 1.0f) * 256.0f);
    for (int i = from; i < dl->VtxBuffer.Size; ++i) {
        ImU32& c = dl->VtxBuffer[i].col;
        c = (c & 0x00FFFFFFu) | ((((c >> 24) & 0xFFu) * unsigned(ia) >> 8) << 24);
    }
}

} // namespace

// ---------------------------------------------------------------------------------------------------------------------
// Switch, Preferences
// ---------------------------------------------------------------------------------------------------------------------

bool App::keepLayoutBeforePreview2027() {
    Json j = Json::object();
    j.set("version", 1.0);
    j.set("shellLayout", double(uiPrefs_.shellLayout));
    j.set("layout", toJson(layout_)); // all of it: the way back is exact
    j.set("benches", benchesJsonNow()); // every Bench's own layout and which is active: a switch during the preview writes into them
    j.set("saved", storedLayout_);
    j.set("savedAt", layoutSavedAt_);
    const char* ini = ImGui::GetCurrentContext() ? ImGui::SaveIniSettingsToMemory(nullptr) : nullptr; // where every ImGui window was
    j.set("ini", std::string(ini ? ini : ""));
    preview2027Before_ = j;
    const std::string path = preview2027BeforePath();
    std::string err;
    if (!path.empty() && !(uiConfigDeterministic_ && options_.uiTest.empty()) && !writeJsonAtomic(path, j, err)) {
        SDL_Log("2027: %s", err.c_str()); // (the copy in memory still brings the layout back this session)
        return false;
    }
    return true;
}

bool App::restoreLayoutBeforePreview2027() {
    Json snap = preview2027Before_;
    const std::string path = preview2027BeforePath();
    if (!snap.isObject() && !path.empty()) { // a restart in between: read from the settings folder
        std::ifstream f(fsPath(path), std::ios::binary);
        std::string err;
        Json j;
        if (f && Json::parse(std::string(std::istreambuf_iterator<char>(f), {}), j, err)) snap = std::move(j);
    }
    if (!snap.isObject() || !snap["layout"].isObject()) return false;
    const int kind = std::clamp(int(snap["shellLayout"].asNumber(0.0)), 0, 1);
    UiLayout layout = standardLayout(kind);
    std::string err;
    if (!fromJson(snap["layout"], layout, err, kind)) return false;
    uiPrefs_.shellLayout = kind;
    layout.customize = layout_.customize;
    layout_ = std::move(layout);
    if (snap["benches"].isObject()) { // each Bench back as it was; one made during the preview stays, without the calm layout's folds
        constexpr int kCalmShelves = (1 << kShelfLeft) | (1 << kShelfBottom);
        const BenchState was = benchesFromJson(snap["benches"]);
        for (Bench& b : benches_.benches) {
            const auto it = std::find_if(was.benches.begin(), was.benches.end(), [&](const Bench& o) { return o.id == b.id; });
            if (it != was.benches.end()) {
                b.layout = it->layout;
            } else if (UiLayout own; b.layout.isObject() && fromJson(b.layout, own, err, kind)) {
                own.shelvesHidden = (own.shelvesHidden & ~kCalmShelves) | (layout_.shelvesHidden & kCalmShelves);
                b.layout = toAutosaveJson(own);
            }
        }
        if (const Bench* back = findBench(was.active); back && was.active != benches_.active) {
            benches_.active = was.active;
            if (back->mode == "paint") paintMode_ = true; // (as a Bench switch: leaving from the Paint Bench must not leave them painting)
            else if (back->mode == "sculpt") paintMode_ = false;
        }
    }
    storedLayout_ = snap["saved"].isObject() ? snap["saved"] : Json(); // Restore my saved layout returns to the member's own again
    layoutSavedAt_ = storedLayout_.isObject() ? snap["savedAt"].asNumber(0.0) : 0.0;
    pendingIniRestore_ = snap["ini"].asString();
    dropdown_.clear();
    updateCameraAspect();
    layoutBaseline_ = layoutKey();
    preview2027Before_ = Json();
    std::error_code ec;
    if (!path.empty()) std::filesystem::remove(fsPath(path), ec);
    return true;
}

namespace {
bool onDisk(const std::string& path) {
    std::error_code ec;
    return std::filesystem::exists(fsPath(path), ec);
}
} // namespace

bool App::switch2027Allowed() const {
    if (!options_.demo.empty() || !options_.recordPath.empty() || options_.benchmark || !options_.benchmarkScript.empty() || cleanView_) return false;
    if (!options_.uiTest.empty()) return std::getenv("SF_SWITCH_2027") != nullptr;
    const char* driver = SDL_GetCurrentVideoDriver(); // (no screen: scripts and captures, which stay as they are)
    return !uiConfigDeterministic_ && !(driver && (std::strcmp(driver, "offscreen") == 0 || std::strcmp(driver, "dummy") == 0));
}

// The mark beside ui.json, only once ui.json itself holds it (an older version drops keys it does not know, and then this stays).
void App::keepLook2027Mark() {
    if (!uiPrefs_.look2027Done || configDir_.empty() || !switch2027Allowed() || onDisk(configDir_ + "look-2027.done")) return;
    std::ofstream(fsPath(configDir_ + "look-2027.done"), std::ios::binary | std::ios::trunc) << "1\n";
}

// 2027 is the default (owner 12-20): a new install starts in it, an existing one is switched once. Nothing changes before ui.json is
// copied beside itself and the layout snapshot is written; the done mark goes into the same write as the new look.
void App::applyTouchStartState() {
    if (!touchLayout() || !calm2027()) return;
    uiPrefs_.preview2027Hidden |= 3; // the Tool Shelf as its labelled "Tools" tab, the dock as its one-row bar
    if (calmStart()) layout_.rightTrayOpen = false; // (a first start, on every tablet: the Sculpt Bench had opened it again)
    layout_.handleHintSeen = true;   // (no bubble: one pop-up at most)
    libraryBrowser_.setOpen(false);
    p27_.shelfFoldedByDock = false;
    p27_.framed = true;
    p27_.reframeIn = 6;
    p27_.refit = true; // (once the panels have settled)
}

// (a phone on its side has little height: the model takes about two thirds of it, not all)
void App::frameForTouch2027(const AABB& box) {
    const ImVec2 view = ImGui::GetIO().DisplaySize;
    // (the fit is round the box's diagonal: a pad under 1 puts a ball at about 65 % of the free height; somebody's own model keeps the margin)
    if (phone2027() && view.x > view.y) camera_.frame(box, freeCanvasArea(), doc_.undo.undoCount() == 0 ? 0.85f : 1.1f);
    else frameView(box);
    noteFramed2027();
}

// The view as an automatic framing or the Frame button left it: nobody has zoomed, panned or orbited since.
void App::noteFramed2027() {
    p27_.framedTarget = camera_.target;
    p27_.framedDistance = camera_.distance;
    p27_.framedTurn = camera_.orientation();
}

bool App::viewUntouched2027() const {
    const auto at = [this](const glm::vec3& target, float distance, const glm::quat& turn) {
        return camera_.target == target && camera_.distance == distance && camera_.orientation() == turn;
    };
    return at(p27_.framedTarget, p27_.framedDistance, p27_.framedTurn) || at(frameSeenTarget_, frameSeenDistance_, frameSeenOrientation_);
}

// The middle of the free area, as the camera's shift counts it.
glm::vec2 App::freeCentre2027() const {
    const glm::vec4 a = freeCanvasArea();
    return {a.x + a.z - 1.0f, 1.0f - (a.y + a.w)};
}

// Touch: the model stands in the free area, never behind the dock or the Tools. Framed once when the panels first stand. When the view
// changes size (a turn, Split View) a view nobody touched is framed again; a touched one keeps its angle and zoom, and what was in
// the middle of the free area stays in the middle of it (so turning there and back is the same view).
void App::tickFrame2027() {
    if (!uiPrefs_.preview2027 || !calm2027() || !touchLayout() || cleanView_ || p27_.dock.h <= 0.0f) return;
    const ImVec2 view = ImGui::GetIO().DisplaySize;
    const bool resized = p27_.viewSize.x > 0.0f && (view.x != p27_.viewSize.x || view.y != p27_.viewSize.y);
    p27_.viewSize = {view.x, view.y};
    if (resized) {
        const bool steady = p27_.reframeIn == 0;
        if (steady) p27_.refit = viewUntouched2027(); // (centre and aspect are still those from before)
        p27_.reframeIn = p27_.refit ? 3 : 30;                      // (the panels settle first; a panel still gliding moves the middle)
        if (steady) p27_.offset = (p27_.centre - camera_.shift) * glm::vec2(p27_.aspect, 1.0f);
    }
    const AABB box = sceneBounds();
    if (!box.valid()) return;
    if (p27_.reframeIn > 0) {
        redrawIn(0.0);
        --p27_.reframeIn;
        if (drag_ != Drag::None) { // a hand on the view: an untouched one waits, a touched one is the hand's from here
            p27_.reframeIn = p27_.refit ? 1 : 0;
            return;
        }
        if (!p27_.refit) { // what was in the old middle stays in the new one (offsets across the width scale with the aspect)
            camera_.shift = freeCentre2027() - p27_.offset * glm::vec2(1.0f / std::max(camera_.aspect, 1e-3f), 1.0f);
        } else if (p27_.reframeIn == 0) {
            frameForTouch2027(box);
            p27_.framed = true;
        }
        return;
    }
    p27_.centre = freeCentre2027();
    p27_.aspect = camera_.aspect;
    if (p27_.framed) return;
    if (ImGui::GetFrameCount() < 4) { redrawIn(0.0); return; }
    p27_.framed = true;
    if (doc_.undo.undoCount() == 0 && options_.openPath.empty() && drag_ == Drag::None) {
        frameForTouch2027(box);
        redrawIn(0.0);
    }
}

void App::tickSwitch2027() {
    if (!switch2027Pending_ || !actionsReady_) return; // (the very first frame: ImGui's window settings are loaded by its NewFrame)
    switch2027Pending_ = false;
    if (!switch2027Allowed() || configDir_.empty() || uiPrefs_.look2027Done) return;
    const std::string path = uiConfigPath();
    const bool newInstall = calmStart(), exists = onDisk(path);
    if (!newInstall && exists && !ownUiOk_) return; // (damaged, or from a newer version: left exactly as it is)
    if (uiPrefs_.preview2027 || uiPrefs_.startLook == kStartLookClassic || onDisk(configDir_ + "look-2027.done")) {
        uiPrefs_.look2027Done = true; // chosen already: nothing changes, and the kept layout is not written over
        return;
    }
    std::error_code ec;
    if (exists) { // (a test makes the copy fail with `env SF_SWITCH_2027 nobackup`)
        const char* test = options_.uiTest.empty() ? nullptr : std::getenv("SF_SWITCH_2027");
        const std::string folder = test && std::strcmp(test, "nobackup") == 0 ? configDir_ + "missing-folder/" : configDir_;
        std::filesystem::copy_file(fsPath(path), fsPath(folder + "ui.before-2027.json"), std::filesystem::copy_options::overwrite_existing, ec);
        if (ec) {
            SDL_Log("2027: not switched, the settings could not be copied: %s", ec.message().c_str());
            return; // (the next start tries again)
        }
    }
    if (!keepLayoutBeforePreview2027()) return;
    const bool solidBefore = uiPrefs_.preview2027Solid;
    const char* gpu = reinterpret_cast<const char*>(gl::GetString(GL_RENDERER));
    const std::string renderer = gpu ? gpu : "";
    setPreview2027(true);
    uiPrefs_.look2027NoEarlier = newInstall;
    if (newInstall) status_.clear(); // (there is no earlier layout to talk about)
    // The blur is measured on fast hardware only: the lowest tier and software OpenGL start with solid panels.
    if (currentTierConfig().hwTier == HwTier::Floor || renderer.find("llvmpipe") != std::string::npos ||
        renderer.find("softpipe") != std::string::npos || renderer.find("SwiftShader") != std::string::npos)
        uiPrefs_.preview2027Solid = true;
    std::string err;
    if (!saveUiPrefs(err)) { // back as it was: the next start tries again
        SDL_Log("2027: not switched, %s", err.c_str());
        setPreview2027(false);
        uiPrefs_.preview2027Solid = solidBefore;
        uiPrefs_.look2027Done = false;
        uiPrefs_.look2027NoEarlier = false;
        return;
    }
    switch2027Note_ = !newInstall && exists;
    quietSwitch_ = true;
    showWhatsNew_ = false; // (only the small note: What's New stays in the Help menu)
    applyTouchStartState();
}

// Somebody who had their own layout, on the first start in 2027: what happened and the way back, one click, until closed.
void App::drawSwitchNote2027(const CanvasRect& canvas) {
    if (!switch2027Note_) return;
    const float s = uiScale_;
    const float w = std::min(380.0f * s, canvas.w - 16.0f * s);
    const float y = std::max(canvas.y + 56.0f * s, timelineStripY_ >= 0.0f ? timelineStripY_ + timelineStripH_ + 20.0f * s : 0.0f);
    ImGui::SetNextWindowPos(ImVec2(canvas.x + canvas.w * 0.5f, y), ImGuiCond_Always, ImVec2(0.5f, 0.0f));
    ImGui::SetNextWindowSize(ImVec2(w, 0.0f));
    bool back = false, close = false;
    if (ImGui::Begin("##switch2027", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
                                                  ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav |
                                                  ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::TextUnformatted("2027");
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextUnformatted(tr("2027 has a saved layout of its own. Yours is kept as it was and comes back with Back to my layout."));
        ImGui::PopTextWrapPos();
        const float h = (touchLayout() ? 44.0f : 28.0f) * s;
        const std::string b = std::string(tr("Back to my layout")) + "##switch2027.back";
        const std::string ok = std::string(tr("OK")) + "##switch2027.ok";
        back = ImGui::Button(b.c_str(), ImVec2(0.0f, h));
        ImGui::SameLine();
        close = ImGui::Button(ok.c_str(), ImVec2(64.0f * s, h));
    }
    ImGui::End();
    if (back || close) switch2027Note_ = false;
    if (back) backToMyLayout();
}

float App::backChipWidth2027() const {
    if (!uiPrefs_.preview2027 || uiPrefs_.look2027NoEarlier || cleanView_ || phone2027()) return 0.0f; // (a phone: in the More sheet)
    const ImGuiStyle& st = ImGui::GetStyle();
    return ImGui::CalcTextSize(tr("Back to my layout")).x + 2.0f * (st.WindowPadding.x + st.FramePadding.x);
}

// The way back, quiet (owner 12-20: the big button was lame): a text chip like History's, beside it on the same row, dim until a
// pointer or finger is on it. The press area is finger-sized; the chip is not.
void App::drawBackChip2027(const CanvasRect& canvas) {
    p27_.back = {};
    float w = backChipWidth2027();
    const float s = uiScale_;
    if (w <= 0.0f) return;
    const ImGuiStyle& st = ImGui::GetStyle();
    const bool row = timelineStripY_ >= 0.0f;
    const float h = row ? timelineStripH_ : ImGui::GetFontSize() + 2.0f * st.WindowPadding.y;
    // A row with no room for the words on either side of History takes the short form.
    const float right = canvas.x + canvas.w - 8.0f * s, gap = 6.0f * s;
    const float room = row ? std::max(right - (timelineBandX1_ + gap), timelineBandX0_ - gap - (canvas.x + 8.0f * s)) : canvas.w - 16.0f * s;
    std::string label = tr("Back to my layout");
    if (w > room) {
        label = std::string(ICON_LC_UNDO_2 " ") + tr("My layout");
        w = ImGui::CalcTextSize(label.c_str()).x + 2.0f * (st.WindowPadding.x + st.FramePadding.x);
    }
    const float tapH = std::max(h, touchLayout() ? 44.0f * s : h);
    float x = row ? timelineBandX1_ + gap : canvas.x + (canvas.w - w) * 0.5f;
    if (x + w > right) x = row && timelineBandX0_ - gap - w >= canvas.x + 8.0f * s ? timelineBandX0_ - gap - w : right - w;
    const float y = row ? timelineStripY_ : canvas.y + 8.0f * s;
    const float top = std::max(canvas.y, y - (tapH - h) * 0.5f);
    p27_.back = {x, top, w, tapH};
    ImGui::SetNextWindowPos(ImVec2(x, top));
    ImGui::SetNextWindowSize(ImVec2(w, tapH));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowMinSize, ImVec2(1, 1));
    bool back = false;
    if (ImGui::Begin("##p27.back", nullptr, kPanelFlags | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse)) {
        ui::KeepUnderFloatingWindows();
        back = ImGui::InvisibleButton("##p27.back_btn", ImVec2(w, tapH));
        const bool hot = ImGui::IsItemHovered() || ImGui::IsItemActive();
        ImGui::LogText("%s", label.c_str());
        ImDrawList* dl = ImGui::GetWindowDrawList();
        const ImVec2 a(x, y), e(x + w, y + h);
        dl->AddRectFilled(a, e, ImGui::GetColorU32(ImGuiCol_WindowBg, hot ? 0.9f : 0.6f), st.WindowRounding);
        if (hot) dl->AddRectFilled(ImVec2(a.x + st.WindowPadding.x, a.y + 2.0f * s), ImVec2(e.x - st.WindowPadding.x, e.y - 2.0f * s),
                                   ImGui::GetColorU32(ImGuiCol_ButtonHovered), st.FrameRounding);
        const ImVec2 ts = ImGui::CalcTextSize(label.c_str());
        dl->AddText(ImVec2(std::floor(x + (w - ts.x) * 0.5f), std::floor(y + (h - ts.y) * 0.5f)),
                    theme::u32(hot ? theme::textBright : theme::textDim), label.c_str());
        ui::DelayedTooltip(tr("Turn 2027 off and put your layout back exactly as it was"));
    }
    ImGui::End();
    ImGui::PopStyleVar(2);
    if (back) backToMyLayout();
}

void App::setPreview2027(bool on) {
    uiPrefs_.look2027Done = true; // (any choice of a look, this one too, is theirs for good)
    if (on == uiPrefs_.preview2027) return;
    uiPrefs_.preview2027 = on;
    uiPrefs_.look2027NoEarlier = false; // (turned on or off by hand: from now on there is a layout to go back to)
    if (!on) switch2027Note_ = false;
    p27_.flyout = -1;
    if (on) {
        keepLayoutBeforePreview2027(); // before anything changes
        uiPrefs_.preview2027Layout = uiPrefs_.shellLayout; // (older versions kept only this)
        // The Ember look comes with the SculptForge layout. The member's saved layout stays out of reach of the preview: Save my layout and
        // Restore my saved layout use a slot of the preview's own until it goes off (setShellLayout would otherwise rewrite the saved one).
        storedLayout_ = Json();
        layoutSavedAt_ = 0.0;
        setShellLayout(1);
        uiPrefs_.preview2027ShelvesBefore = -1;
        if (uiPrefs_.preview2027Calm) setCalm2027(true);
        status_ = "2027 on - Back to my layout (Preferences > Interface) puts your layout back exactly as it was";
    } else {
        setCalm2027(false); // (the History strip the calm layout folded comes back; the layout itself is restored below)
        if (restoreLayoutBeforePreview2027()) {
            status_ = "Your layout is back exactly as it was";
        } else { // a preview from before this kept anything: the shelves of the layout kind it found
            if (uiPrefs_.preview2027Layout >= 0) setShellLayout(uiPrefs_.preview2027Layout);
        }
        uiPrefs_.preview2027Layout = -1;
        uiPrefs_.preview2027ShelvesBefore = -1;
    }
    p27_.shelfInit = p27_.dockInit = false;
    lookDirty_ = true;
}

// The calm layout: the left rail (brush, stroke, alpha, material, colour) and the brush row fold, because the Stroke Dock now holds the brushes of the
// family and the brush look. Both stay one click away (their edge grabbers, View > Panels, Preferences > Saving & Layouts) and come back exactly
// as they were when the calm layout or the preview goes off.
void App::setCalm2027(bool on) {
    constexpr int kCalmShelves = (1 << kShelfLeft) | (1 << kShelfBottom);
    if (on) {
        if (!uiPrefs_.preview2027) return;
        if (uiPrefs_.preview2027ShelvesBefore < 0) uiPrefs_.preview2027ShelvesBefore = layout_.shelvesHidden;
        layout_.shelvesHidden |= kCalmShelves;
        // The History strip waits as its labeled "History 0/0" tab (a click opens it): one band less over the model.
        if (const Action* a = actions_.find("view.timeline"); a && a->checked && a->checked() && a->run && !(uiPrefs_.preview2027Hidden & 4)) {
            a->run();
            uiPrefs_.preview2027Hidden |= 4;
        }
    } else if (uiPrefs_.preview2027ShelvesBefore >= 0) {
        if (uiPrefs_.preview2027Hidden & 4) { // (only when calm folded it: a strip the person closed themselves stays closed)
            if (const Action* a = actions_.find("view.timeline"); a && a->checked && !a->checked() && a->run) a->run();
            uiPrefs_.preview2027Hidden &= ~4;
        }
        layout_.shelvesHidden = (layout_.shelvesHidden & ~kCalmShelves) | (uiPrefs_.preview2027ShelvesBefore & kCalmShelves);
        uiPrefs_.preview2027ShelvesBefore = -1;
    }
    p27_.flyout = -1;
    updateCameraAspect();
}

void App::draw2027Options() {
    if (uiPrefs_.preview2027 && !uiPrefs_.look2027NoEarlier) { // the labeled way back: the layout from before, exactly
        ui::ActionButton(*this, "config.back_to_layout", ImVec2(-FLT_MIN, 0.0f), ui::Look::IconLabel);
    }
    if (!uiPrefs_.preview2027) return;
    ImGui::Indent(14.0f * uiScale_);
    ui::Checkbox("Light (Daylight Atelier)##experimental.preview2027_light", &uiPrefs_.preview2027Light);
    if (ImGui::IsItemDeactivatedAfterEdit()) lookDirty_ = true;
    ui::HelpText("Light (Daylight Atelier)", nullptr, "2027 in plaster and bronze instead of graphite and ember.", "Preferences > Interface");
    ui::Checkbox("Solid panels##experimental.preview2027_solid", &uiPrefs_.preview2027Solid);
    ui::HelpText("Solid panels", nullptr, "Draw Tools and the bar as solid panels, not tinted glass over the model (the clearest text on bright clay).",
                 "Preferences > Interface");
    bool calm = uiPrefs_.preview2027Calm;
    if (ui::Checkbox("Calm layout##experimental.preview2027_calm", &calm)) {
        uiPrefs_.preview2027Calm = calm;
        setCalm2027(calm);
    }
    ui::HelpText("Calm layout", nullptr,
                 "One home for each control: the bar holds the brushes, Size, Intensity and, under More, the settings, so the mode row, "
                 "the left rail and the brush row fold away. Each can be brought back from View > Panels.",
                 "Preferences > Interface");
    bool shelf = (uiPrefs_.preview2027Hidden & 1) == 0, dock = (uiPrefs_.preview2027Hidden & 2) == 0;
    if (ui::Checkbox("Tools##experimental.preview2027_shelf", &shelf)) uiPrefs_.preview2027Hidden = shelf ? (uiPrefs_.preview2027Hidden & ~1) : (uiPrefs_.preview2027Hidden | 1);
    if (!calm2027() && ui::Checkbox("Bar##experimental.preview2027_dock", &dock)) uiPrefs_.preview2027Hidden = dock ? (uiPrefs_.preview2027Hidden & ~2) : (uiPrefs_.preview2027Hidden | 2);
    ui::HelpText("Tools and the bar", nullptr, "Show or hide each panel. Each also folds to a labeled pill over the 3D view, and Clean view hides both.",
                 "Preferences > Interface");
    ImGui::Unindent(14.0f * uiScale_);
}

void App::pickBrush2027(BrushType type) {
    if (const Action* a = actions_.find(actionIdOf(type)); a && a->run) a->run();
    p27_.last[size_t(ui2027::familyOf(type))] = type;
}

// ---------------------------------------------------------------------------------------------------------------------
// The panels
// ---------------------------------------------------------------------------------------------------------------------

// How far up from the canvas bottom the first start's floating pieces reach: the "Where are you starting from?" bar and the how-to hint
// line sit bottom-centre, where the Stroke Dock lives, so the dock rises above them (0 when neither is up). Last frame's windows.
static float firstStartReserve2027(const CanvasRect& canvas) {
    float top = canvas.y + canvas.h;
    for (const char* name : {"##startbar", "##hint.first_moves"}) {
        const ImGuiWindow* w = ImGui::FindWindowByName(name);
        if (w && (w->Active || w->WasActive)) top = std::min(top, w->Pos.y); // (Active resets each NewFrame: a window drawn later this frame still has WasActive)
    }
    return canvas.y + canvas.h - top;
}
float ui2027::firstStartReserve(const CanvasRect& canvas) { return firstStartReserve2027(canvas); }

GLuint App::glassBlurTexture() {
    if (uiPrefs_.preview2027Solid) {
        glassBlurReady_ = false;
        return 0;
    }
    p27_.glassDrawn = true; // (a glass panel is on this frame: the blur is made for it, after the view is drawn)
    const ImGuiIO& io = ImGui::GetIO(); // (the texture exists now, dark until then: the panel points at it before the frame's capture fills it)
    glassBackdrop_.prepare(int(io.DisplaySize.x * io.DisplayFramebufferScale.x + 0.5f), int(io.DisplaySize.y * io.DisplayFramebufferScale.y + 0.5f));
    return glassBackdrop_.failed() ? 0 : glassBackdrop_.texture();
}

// After the 3D view is on the window's frame and before the interface is drawn over it: the blur the glass panels show.
void App::captureGlassBackdrop(int fbW, int fbH) {
    // (a frame that didn't build the panels again, draw data kept from the last one, leaves the last blur and its texture as they were)
    const bool wanted = p27_.glassDrawn;
    p27_.glassDrawn = false;
    if (!wanted) return;
    glassBlurReady_ = false;
    if (glassBackdrop_.failed()) return;
    const float dpi = ImGui::GetIO().DisplaySize.x > 0.0f ? float(fbW) / ImGui::GetIO().DisplaySize.x : 1.0f;
    glassBlurReady_ = glassBackdrop_.capture(fbW, fbH, 14.0f * uiScale_ * dpi); // (about a finger's width of blur)
}

void App::drawPreview2027() {
    p27_.shelf = p27_.dock = p27_.flyoutRect = p27_.axisRect = p27_.shelvesTabRect = {};
    // Somebody who switched the preview on before the calm layout existed: it is on for them too, so fold what it folds, once.
    if (calm2027() && uiPrefs_.preview2027ShelvesBefore < 0 && !cleanView_) {
        if (layout_.shelvesVisible) setCalm2027(true);
        // (everything hidden by their own hand: no folds on top of that, or their Tab would only undo ours and bring nothing back)
        else uiPrefs_.preview2027ShelvesBefore = layout_.shelvesHidden;
    }
    if (!uiPrefs_.preview2027 || cleanView_) {
        p27_.scrimDown = false;
        p27_.flyout = -1; // (a flyout or a held press must not wait behind Clean view and reappear with it)
        p27_.pressDrag = p27_.closeOnRelease = false;
        p27_.hoverItem = -1;
        return;
    }
    if (!p27_.lastInit) {
        for (int f = 0; f < ui2027::kFamilyCount; ++f) p27_.last[size_t(f)] = *ui2027::familyBrushes(Family(f)).begin();
        p27_.lastInit = true;
    }
    const bool inFamily = doc_.activeBrush < 0 && !paintMode_ && !guidesMode_ && !faceGroupMode_ && !maskBrushActive();
    if (inFamily) p27_.last[size_t(ui2027::familyOf(brush_))] = brush_; // a brush picked any other way is the family's too
    const CanvasRect canvas = clearOfOverlaidShelves(shell_.canvas); // (an iPad's side shelves lie over the canvas: the panels sit between them)
    if (canvas.w <= 0.0f || canvas.h <= 0.0f) return;
    p27_.axisRect = axisGizmoRect();
    for (const BrushType bt : ui2027::familyBrushes(ui2027::familyOf(brush_))) brushThumbnail(int(bt)); // (made before the dock is opened)
    drawBackChip2027(canvas);
    if (!uiPrefs_.preview2027) return; // (it went back)
    drawSwitchNote2027(canvas);
    if (!uiPrefs_.preview2027) return;
    p27_.rail = p27_.sheetRect = {};
    p27_.sheet = 0;
    if (phone2027()) { // a phone: one pill, two sheets, no shelves (Ui2027Phone.cpp)
        drawPhone2027(canvas);
        tickFrame2027();
        return;
    }
    CanvasRect dock;
    if (calm2027()) {
        drawBar2027(canvas, dock);
        drawShelvesTab2027(canvas);
    } else {
        drawStrokeDock2027(canvas, dock);
        drawStrokePill2027(canvas); // (before the shelf: the pill is the dock's room on a pocket canvas, the shelf ends above it)
        drawShelvesTab2027(canvas); // (after both: it keeps clear of whichever is up)
    }
    drawToolShelf2027(canvas, dock.h > 0.0f ? dock.y : p27_.dock.h > 0.0f ? p27_.dock.y : canvas.y + canvas.h - 12.0f * uiScale_);
    tickFrame2027();
    // A tight view (the first start's bar and hint line stand where the dock does, a short or narrow iPad canvas): when the open dock would
    // leave the open shelf less than its smallest size, the dock waits as its pill (next frame). Opening it folds the shelf instead.
    const float s = uiScale_;
    const bool shelfOpen = (uiPrefs_.preview2027Hidden & 1) == 0;
    const float reserve = firstStartReserve2027(canvas);
    if (shelfOpen && p27_.dockOpenH > 0.0f && p27_.shelfTop > 0.0f) {
        const float dockTopIfOpen = canvas.y + canvas.h - std::max(12.0f * s, reserve + 6.0f * s) - p27_.dockOpenH;
        const int minRows = (kTileCount - (calm2027() ? 1 : 0) + 2) / 3; // (the shelf's own most columns is 3: that many rows is the least it needs, else its last row hides under the dock)
        const float minShelfH = 2.0f * 8.0f * s + 22.0f * s + 4.0f * s + float(minRows) * 52.0f * s + float(minRows - 1) * 4.0f * s;
        p27_.dockAutoFold = dockTopIfOpen - p27_.shelfTop < minShelfH;
    } else if (!shelfOpen) {
        p27_.dockAutoFold = false;
    }
}

// Every shelf hidden (Tab, a saved layout with shelvesVisible=false) or one by one: the shell draws only thin edge lines, and with every shelf gone
// not even those. The preview leaves a labelled tab in the view's bottom right corner instead, one click or drag brings the shelves (and a folded Tool
// panel) back; Tab, F3 > Right shelf and View > Panels do the same. (More space has its own pill: the dock's "Show panels".)
void App::showShelvesBack2027() {
    if (layout_.focusMode) setFocusMode(false);
    layout_.shelvesHidden = 0;
    layout_.shelvesVisible = true;
    for (const bool right : {true, false}) // (the Tool panel folded to its grabber comes back with the shelves, as Tab does)
        if (!(right ? layout_.rightTray : layout_.leftTray).empty() && !(right ? layout_.rightTrayOpen : layout_.leftTrayOpen)) setTrayOpen(right, true);
    updateCameraAspect();
    noteLayoutChanged();
    redrawIn(0.0);
}

void App::drawShelvesTab2027(const CanvasRect& canvas) {
    p27_.shelvesTab = false;
    p27_.shelvesTabRect = {};
    // (The calm layout folds the left and bottom shelves itself, with their edge lines and View > Panels as the way back: that alone shows no tab.)
    const int hiddenByYou = layout_.shelvesHidden & ~(calm2027() ? (1 << kShelfLeft | 1 << kShelfBottom) : 0);
    const bool allBack = layout_.shelvesVisible && hiddenByYou == 0;
    // The Tool panel folded to its thin edge line is the other half of the same bug: Tab and F3 > Right shelf bring the shelves back but never open
    // a folded tray, and its only handle was an unlabeled line. It gets its own labeled "Tool" tab.
    const bool trayFolded = allBack && !shell_.narrow && !layout_.rightTray.empty() && !layout_.rightTrayOpen && shell_.rightShelf.w > 0.0f;
    if (layout_.focusMode || layout_.customize || (allBack && !trayFolded)) return;
    const float s = uiScale_;
    const char* label = allBack ? tr("Tool") : tr("Show panels");
    const ImVec2 size(std::max(120.0f * s, ImGui::CalcTextSize(label).x + 44.0f * s), 44.0f * s);
    const float x = canvas.x + canvas.w - size.x - 12.0f * s;
    // The bottom corner: the top one is the view axes' and the figure's. On the bar's line, or above the bar when the view is too narrow for both.
    float bottom = canvas.y + canvas.h - std::max(12.0f * s, (calm2027() ? barReserve2027(canvas) : firstStartReserve2027(canvas)) + 6.0f * s);
    if (libraryBrowser_.open() && layout_.libraryBottom) bottom = std::min(bottom, canvas.y + canvas.h - LibraryBrowser::height(layout_, s) - 8.0f * s);
    const CanvasRect& dock = p27_.dock;
    if (dock.w > 0.0f && dock.x + dock.w + 8.0f * s > x && bottom > dock.y - 8.0f * s) bottom = dock.y - 8.0f * s;
    const float y = bottom - size.y;
    p27_.shelvesTabRect = {x, y, size.x, size.y};
    ImGui::SetNextWindowPos(ImVec2(x, y));
    ImGui::SetNextWindowSize(size);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    if (ImGui::Begin("##shelves2027.tab", nullptr, kPanelFlags | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse)) {
        p27_.shelvesTab = true;
        ui::KeepUnderFloatingWindows();
        ImDrawList* dl = ImGui::GetWindowDrawList();
        if (foldHandle(allBack ? "##shelves2027.tool" : "##shelves2027.show", size, label, 0, ImVec2(-1, 0), s, true)) {
            if (allBack) setTrayOpen(true, true);
            else showShelvesBack2027();
        }
        dl->AddRect(ImVec2(x, y), ImVec2(x + size.x, y + size.y), theme::u32(theme::accent, 0.6f), 6.0f * s, 0, 1.0f);
        ui::DelayedTooltip(allBack ? tr("Show Tool panel") : tr("Bring Tools, rails and the rest back (Shift+Tab does the same)"));
    }
    ImGui::End();
    ImGui::PopStyleVar();
}

// Falloff: the slider, and the brush's own curve with its half-strength point as a handle (click or drag; double-click resets).
void App::drawFalloffSlider2027(const char* id) {
    float focal = focalShift_ * 100.0f;
    ui::DefaultNextOf(focalShift_, 100.0f);
    if (ui::SliderInside(id, &focal, -100.0f, 100.0f, "Falloff %.0f")) focalShift_ = focal / 100.0f;
    ui::HelpTextKey(*this, "Falloff", "ui.focal_popup",
                    "The brush falloff: below 0 a broad, hard tip, above 0 a soft point. The curve beside it shows how the strength "
                    "drops from the centre to the edge.",
                    "Bar");
}

void App::drawFalloffCurve2027(const char* id, ImVec2 size) {
    const float s = uiScale_;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImGui::InvisibleButton(id, size);
    const ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
    const float ix = 6.0f * s, iy = 5.0f * s;
    const float x0 = a.x + ix, x1 = b.x - ix, y0 = b.y - iy, y1 = a.y + iy;
    // A double-click resets (our own count, not ImGui's: it wants the same 6 px and 0.30 s as ever, while Windows lets the
    // user set their interval (0.2-0.9 s, 0.5 by default) and a pen's second tap lands a few px away). The press that comes
    // within 0.5 s and ~14 px of where the last one let go is the second, whatever the first did (a click sets the curve, a
    // drag moves it: neither eats the second). The reset holds until that press is up, so the held press is no drag.
    const ImGuiIO& cio = ImGui::GetIO();
    if (ImGui::IsItemDeactivated()) { // (a press that travelled far was a drag, a reset press is no first click of the next)
        const float tx = cio.MousePos.x - p27_.curveDownPos.x, ty = cio.MousePos.y - p27_.curveDownPos.y;
        p27_.curveLastUp = !p27_.curveResetHeld && tx * tx + ty * ty <= 24.0f * s * 24.0f * s ? ImGui::GetTime() : -1e9;
        p27_.curveLastUpPos = cio.MousePos;
    }
    if (!cio.MouseDown[0]) p27_.curveResetHeld = false;
    if (ImGui::IsItemActivated()) {
        p27_.curveDownPos = cio.MousePos;
        const float dx = cio.MousePos.x - p27_.curveLastUpPos.x, dy = cio.MousePos.y - p27_.curveLastUpPos.y;
        if (ImGui::GetTime() - p27_.curveLastUp <= 0.5 && dx * dx + dy * dy <= 16.0f * s * 16.0f * s) {
            focalShift_ = 0.0f;
            p27_.curveResetHeld = true;
            p27_.curveLastUp = -1e9; // (a third press starts a new count)
        }
    }
    if (p27_.curveResetHeld) {
        ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
    } else if (ImGui::IsItemActive()) {
        const float d = (ImGui::GetIO().MousePos.x - x0) / std::max(1.0f, x1 - x0);
        focalShift_ = ui2027::focalForHalfStrength(d);
        ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
    } else if (ImGui::IsItemHovered()) {
        ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
    }
    const bool hov = ImGui::IsItemHovered() || ImGui::IsItemActive();
    dl->AddRectFilled(a, b, theme::u32(hov ? theme::frameHover : theme::frame), 6.0f * s);
    ImVec2 pts[28];
    for (int i = 0; i < 28; ++i) {
        const float u = float(i) / 27.0f;
        pts[i] = ImVec2(x0 + (x1 - x0) * u, y0 + (y1 - y0) * ui2027::falloffAt(u, focalShift_));
    }
    dl->AddPolyline(pts, 28, theme::u32(theme::accent), 0, std::max(1.5f, 1.75f * s));
    const float hx = x0 + (x1 - x0) * ui2027::halfStrengthAt(focalShift_), hy = y0 + (y1 - y0) * 0.5f;
    dl->AddCircleFilled(ImVec2(hx, hy), 4.5f * s, theme::u32(theme::textBright));
    dl->AddCircle(ImVec2(hx, hy), 4.5f * s, theme::u32(theme::accent), 16, 1.5f * s);
    ui::DelayedTooltip(tr("Falloff curve: drag the dot to make the tip harder or softer (double-click resets)"));
}

// A canvas too narrow for the open dock: the one-row bar is all of it. A tablet's two-row dock fits from 540 units.
bool App::pocketDock2027(const CanvasRect& canvas) const {
    return pocketCanvas(canvas, uiScale_) && !(touchLayout() && canvas.w >= 540.0f * uiScale_);
}

bool App::compactDock2027(const CanvasRect& canvas) const {
    if (!calm2027() || !touchLayout() || moreSpace2027() || phone2027()) return false;
    return pocketDock2027(canvas) || (uiPrefs_.preview2027Hidden & 2) != 0 || p27_.dockAutoFold;
}

// One brush of the family, at the cursor.
bool App::drawDockBrush2027(ImDrawList* dl, int i, BrushType bt, float brushW, float tileH) {
    const float s = uiScale_;
    const bool inFam = doc_.activeBrush < 0 && !paintMode_ && !guidesMode_ && !faceGroupMode_ && !maskBrushActive();
    ImGui::InvisibleButton(("##dock2027.brush" + std::to_string(i)).c_str(), ImVec2(brushW, tileH));
    const bool hv = ImGui::IsItemHovered(), pressedNow = ImGui::IsItemActive(), clickedNow = ImGui::IsItemDeactivated() && hv;
    const ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
    const bool cur = inFam && brush_ == bt;
    dl->AddRectFilled(a, b, theme::u32(cur ? theme::toggleOn : pressedNow ? theme::buttonPressed : hv ? theme::buttonHover : theme::toggleOff, cur || hv || pressedNow ? 1.0f : 0.55f), 8.0f * s);
    if (cur) {
        dl->AddRectFilled(ImVec2(a.x, a.y + 8.0f * s), ImVec2(a.x + 3.0f * s, b.y - 8.0f * s), theme::u32(theme::accent), 2.0f * s);
        dl->AddRect(a, b, theme::u32(theme::accent, 0.55f), 8.0f * s, 0, 1.0f);
    }
    const float th = std::min(brushW - 12.0f * s, tileH - (fontSmall_ ? fontSmall_->FontSize : 12.0f * s) - 10.0f * s);
    const ImVec2 p0(a.x + (brushW - th) * 0.5f, a.y + 4.0f * s);
    if (ImTextureID tex = brushThumbnail(int(bt)))
        dl->AddImageRounded(tex, p0, ImVec2(p0.x + th, p0.y + th), ImVec2(0, 0), ImVec2(1, 1), IM_COL32_WHITE, 6.0f * s);
    else
        thumbWaiting(dl, ImVec2(p0.x + th * 0.5f, p0.y + th * 0.5f));
    const char* label = tr(brushLabel(bt));
    ImFont* lf = fontSmall_ ? fontSmall_ : ImGui::GetFont();
    if (ImGui::CalcTextSize(label).x > brushW - 4.0f * s && fontTiny_) lf = fontTiny_;
    const ImVec2 ts = lf->CalcTextSizeA(lf->FontSize, FLT_MAX, 0.0f, label);
    dl->PushClipRect(ImVec2(a.x + 2.0f * s, a.y), ImVec2(b.x - 2.0f * s, b.y), true);
    dl->AddText(lf, lf->FontSize, ImVec2(a.x + (brushW - ts.x) * 0.5f, b.y - lf->FontSize - 3.0f * s),
                theme::u32(cur ? theme::textBright : hv ? theme::textHover : theme::text), label);
    dl->PopClipRect();
    if (hv) {
        std::string tip = label;
        if (const std::string key = actions_.shortcutText(actionIdOf(bt)); !key.empty()) tip += "  (" + key + ")";
        ui::DelayedTooltip(tip.c_str());
    }
    if (clickedNow) pickBrush2027(bt);
    return clickedNow;
}

// The Library's tile, at the cursor.
void App::drawDockLibrary2027(ImDrawList* dl, float libW, float tileH) {
    const float s = uiScale_;
    ImGui::InvisibleButton("##dock2027.library", ImVec2(libW, tileH));
    {
        const bool hv = ImGui::IsItemHovered(), act = ImGui::IsItemActive();
        const ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
        dl->AddRectFilled(a, b, theme::u32(layout_.libraryOpen ? theme::toggleOn : act ? theme::buttonPressed : hv ? theme::buttonHover : theme::toggleOff, layout_.libraryOpen || hv || act ? 1.0f : 0.55f), 8.0f * s);
        drawGlyph(dl, ImVec2((a.x + b.x) * 0.5f, a.y + tileH * 0.36f), 9.5f * s, kLibraryTile, theme::u32(hv ? theme::textHover : theme::text), std::max(1.5f, 1.75f * s));
        const char* label = tr("Library");
        ImFont* lf = fontSmall_ ? fontSmall_ : ImGui::GetFont();
        const ImVec2 ts = lf->CalcTextSizeA(lf->FontSize, FLT_MAX, 0.0f, label);
        dl->AddText(lf, lf->FontSize, ImVec2(a.x + (libW - ts.x) * 0.5f, b.y - lf->FontSize - 3.0f * s), theme::u32(hv ? theme::textHover : theme::text), label);
        ui::DelayedTooltip(tr("Library: brushes, materials, alphas and packs"));
        if (ImGui::IsItemDeactivated() && hv)
            if (const Action* a2 = actions_.find("ui.library"); a2 && a2->run) a2->run();
    }
}

// The open dock on a tablet (a finger): two rows, a step smaller, every target 44 pt. Brushes, Library, the look, Roll and Hide, then the
// controls. A family with more brushes than the row holds shows the rest under More (the one in hand always stands in the row).
void App::drawTabletDock2027(const CanvasRect& canvas, float dockBottom, float e, CanvasRect& dockOut) {
    const float s = uiScale_;
    const float margin = 12.0f * s, pad = 8.0f * s, gap = 8.0f * s, tight = 6.0f * s;
    const float rowH = std::max(44.0f * s, ImGui::GetFrameHeight());
    const float maxInner = std::max(220.0f * s, std::min(canvas.w - 2.0f * margin, 1000.0f * s) - 2.0f * pad);
    const ui2027::FamilyBrushes list = ui2027::familyBrushes(ui2027::familyOf(brush_));
    const float small = fontSmall_ ? fontSmall_->FontSize : 12.0f * s;
    const bool narrow = maxInner < 560.0f * s; // (an iPad mini upright)
    const float lookW = (narrow ? 44.0f : 50.0f) * s, libW = (narrow ? 48.0f : 56.0f) * s, tileH = 50.0f * s + small + 4.0f * s;
    const Action* roll = actions_.find("stroke.roll");
    const float rollW = std::max(72.0f * s, (roll ? ImGui::CalcTextSize(tr(roll->label.c_str())).x : 0.0f) + 24.0f * s);
    const float hideW = std::max((narrow ? 52.0f : 64.0f) * s, ImGui::CalcTextSize(tr("Hide")).x + (narrow ? 24.0f : 36.0f) * s);
    const float spaceW = ImGui::CalcTextSize(tr("More space")).x + 36.0f * s;
    const float fixed = libW + 3.0f * lookW + rollW + hideW + 5.0f * tight + 2.0f * gap;
    const float room = maxInner - fixed;
    const int slots = std::max(2, int(std::floor(room / (44.0f * s + tight))));
    const int shown = std::min(list.count, slots);
    const float brushW = std::clamp(room / float(std::max(1, shown)) - tight, 44.0f * s, 64.0f * s);
    const float w1 = float(shown) * (brushW + tight) + fixed;
    const bool space = w1 + spaceW + gap <= maxInner;
    const bool dyn = doc_.sculptor.dyntopo.enabled;
    const int sliders = dyn ? 4 : 3;
    const float addW = std::clamp(maxInner * 0.12f, 88.0f * s, 112.0f * s), symW = std::clamp(maxInner * 0.19f, 144.0f * s, 176.0f * s), curveW = narrow ? 0.0f : 52.0f * s;
    const float slider = std::clamp((maxInner - addW - symW - curveW - float(sliders + 2) * gap) / float(sliders), 72.0f * s, 160.0f * s);
    const float w2 = addW + symW + curveW + float(sliders) * slider + float(sliders + 2) * gap;
    const float w = std::max(w1 + (space ? spaceW + gap : 0.0f), w2) + 2.0f * pad, h = 2.0f * pad + tileH + gap + rowH;
    ImVec2 pos(canvas.x + (canvas.w - w) * 0.5f, dockBottom - h);
    p27_.dock = {pos.x, pos.y, w, h};
    p27_.dockRows = 2;
    p27_.dockOpenH = h;
    dockOut = p27_.dock;
    pos.y += (1.0f - e) * 14.0f * s;
    ImGuiStyle& st = ImGui::GetStyle();
    ImGui::SetNextWindowPos(pos);
    ImGui::SetNextWindowSize(ImVec2(w, h));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(pad, pad));
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(st.FramePadding.x, std::max(st.FramePadding.y, (rowH - ImGui::GetFontSize() * 0.92f) * 0.5f)));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(gap, gap));
    bool openBrushes = false;
    if (ImGui::Begin("##dock2027", nullptr, kPanelFlags | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse)) {
        ui::KeepUnderFloatingWindows();
        ImGui::SetWindowFontScale(0.92f); // (a step smaller on a tablet)
        ImDrawList* dl = ImGui::GetWindowDrawList();
        const int v0 = dl->VtxBuffer.Size;
        drawGlass(dl, pos, ImVec2(pos.x + w, pos.y + h), 12.0f * s, s, uiPrefs_.preview2027Solid, uiPrefs_.preview2027Light, glassBlurTexture());
        const float y = pos.y + pad, mid = y + (tileH - rowH) * 0.5f;
        float x = pos.x + pad;
        ImGui::PushID("calm");
        // The family's brushes. When they do not all fit, the last slot is More.
        const bool overflow = list.count > shown;
        const int direct = overflow ? shown - 1 : shown;
        bool curShown = false;
        for (int i = 0; i < direct; ++i) curShown = curShown || *(list.begin() + i) == brush_;
        for (int i = 0; i < direct; ++i) {
            BrushType bt = *(list.begin() + i);
            if (overflow && !curShown && i == direct - 1 && ui2027::familyOf(brush_) == ui2027::familyOf(bt)) bt = brush_;
            ImGui::SetCursorScreenPos(ImVec2(x, y));
            drawDockBrush2027(dl, i, bt, brushW, tileH);
            x += brushW + tight;
        }
        if (overflow) {
            ImGui::SetCursorScreenPos(ImVec2(x, y));
            ImGui::InvisibleButton("##dock2027.morebrushes", ImVec2(brushW, tileH));
            const bool hv = ImGui::IsItemHovered();
            const ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
            dl->AddRectFilled(a, b, theme::u32(hv ? theme::buttonHover : theme::toggleOff, hv ? 1.0f : 0.55f), 8.0f * s);
            for (int d = -1; d <= 1; ++d) dl->AddCircleFilled(ImVec2((a.x + b.x) * 0.5f + float(d) * 9.0f * s, a.y + tileH * 0.36f), 2.5f * s, theme::u32(theme::text), 12);
            const char* label = tr("More");
            ImFont* lf = fontSmall_ ? fontSmall_ : ImGui::GetFont();
            const ImVec2 ts = lf->CalcTextSizeA(lf->FontSize, FLT_MAX, 0.0f, label);
            dl->AddText(lf, lf->FontSize, ImVec2(a.x + (brushW - ts.x) * 0.5f, b.y - lf->FontSize - 3.0f * s), theme::u32(theme::text), label);
            if (ImGui::IsItemDeactivated() && hv) openBrushes = true;
            x += brushW + tight;
        }
        ImGui::SetCursorScreenPos(ImVec2(x, y));
        drawDockLibrary2027(dl, libW, tileH);
        x += libW + gap;
        dl->AddLine(ImVec2(x - gap * 0.5f, y + 6.0f * s), ImVec2(x - gap * 0.5f, y + tileH - 6.0f * s), theme::u32(theme::header), 1.0f);
        const ImVec2 look(lookW, tileH);
        ImGui::SetCursorScreenPos(ImVec2(x, y));
        drawStrokeTile("##dock2027.stroke", look);
        ImGui::SetCursorScreenPos(ImVec2(x + lookW + tight, y));
        drawAlphaTile("##dock2027.alpha", look);
        ImGui::SetCursorScreenPos(ImVec2(x + 2.0f * (lookW + tight), y));
        drawMaterialTile("##dock2027.material", look);
        ImGui::PopID();
        // Right end: More space (where there is room), Roll, Hide.
        float rx = pos.x + w - pad - hideW;
        ImGui::SetCursorScreenPos(ImVec2(rx, mid));
        if (foldHandle("##dock2027.hide", ImVec2(hideW, rowH), tr("Hide"), 3, ImVec2(0, 1), s, false)) {
            uiPrefs_.preview2027Hidden |= 2;
            if (p27_.shelfFoldedByDock) {
                p27_.shelfFoldedByDock = false;
                uiPrefs_.preview2027Hidden &= ~1;
            }
        }
        ui::DelayedTooltip(tr("Hide the bar (a Bar pill brings it back)"));
        rx -= rollW + tight;
        ImGui::SetCursorScreenPos(ImVec2(rx, mid));
        ui::ActionButton(*this, "stroke.roll", ImVec2(rollW, rowH));
        if (space) {
            ImGui::SetCursorScreenPos(ImVec2(rx - spaceW - tight, mid));
            if (foldHandle("##dock2027.space", ImVec2(spaceW, rowH), tr("More space"), 3, ImVec2(0, 1), s, false)) setFocusMode(true);
            ui::DelayedTooltip(tr("Every panel glides away and one pill stays (Shift+Tab; the pill's Show panels brings them back)"));
        }
        ImGui::SetCursorScreenPos(ImVec2(pos.x + pad, y + tileH + gap));
        ui::Segmented(*this, {"draw.raise", "draw.lower"}, addW);
        ImGui::SameLine(0.0f, gap);
        ui::Segmented(*this, {"transform.symmetry_x", "transform.symmetry_y", "transform.symmetry_z", "transform.symmetry_radial"}, symW);
        ImGui::SameLine(0.0f, gap);
        ImGui::SetNextItemWidth(slider);
        drawSizeSlider("##dock2027.size", "Bar", "Brush radius in screen pixels (0.5 to 800). [ and ] change it by 10 percent. Drag, or Ctrl+click to type.", false);
        ImGui::SameLine(0.0f, gap);
        ImGui::SetNextItemWidth(slider);
        drawZIntensitySlider("##dock2027.strength");
        ImGui::SameLine(0.0f, gap);
        ImGui::SetNextItemWidth(slider);
        drawFalloffSlider2027("##dock2027.falloff");
        if (dyn) {
            ImGui::SameLine(0.0f, gap);
            ImGui::SetNextItemWidth(slider);
            drawDetailSlider("##dock2027.detail");
        }
        if (curveW > 0.0f) {
            ImGui::SameLine(0.0f, gap);
            drawFalloffCurve2027("##dock2027.curve", ImVec2(curveW, rowH));
        }
        fadeVerts(dl, v0, e);
    }
    ImGui::End();
    ImGui::PopStyleVar(3);
    if (openBrushes) ImGui::OpenPopup("##dock2027.brushes");
    ImGui::SetNextWindowPos(ImVec2(p27_.dock.x, p27_.dock.y - 6.0f * s), ImGuiCond_Always, ImVec2(0.0f, 1.0f));
    if (ImGui::BeginPopup("##dock2027.brushes")) {
        for (int i = 0; i < list.count; ++i) {
            const BrushType bt = *(list.begin() + i);
            if (ImGui::Selectable((std::string(tr(brushLabel(bt))) + "##dock2027.b" + std::to_string(i)).c_str(), brush_ == bt, 0, ImVec2(200.0f * s, rowH))) pickBrush2027(bt);
        }
        ImGui::EndPopup();
    }
}

void App::drawStrokeDock2027(const CanvasRect& canvas, CanvasRect& dockOut) {
    const float s = uiScale_;
    const float margin = 12.0f * s;
    const bool away = moreSpace2027() || (calm2027() && pocketDock2027(canvas)); // more space (and a pocket canvas): the dock is the pill (drawStrokePill2027), its own pill stays out of the way
    const bool tablet = calm2027() && touchLayout(); // (a touch screen: folded, the dock is a one-row bar, never a lone pill)
    const bool compact = compactDock2027(canvas);
    const bool wantOpen = (uiPrefs_.preview2027Hidden & 2) == 0 && !p27_.dockAutoFold && !away;
    if (!p27_.dockInit) { p27_.dockT = wantOpen ? 1.0f : 0.0f; p27_.dockInit = true; } // (a saved folded dock starts as its pill, no glide at launch)
    const float dt = std::min(0.05f, ImGui::GetIO().DeltaTime);
    if (stepOpen(p27_.dockT, wantOpen, dt)) redrawIn(0.0);
    const float e = easeFold(p27_.dockT); // 0 = the pill, 1 = open
    const float dockBottom = canvas.y + canvas.h - std::max(margin, firstStartReserve2027(canvas) + 6.0f * s); // above the first start's bar and hint line
    p27_.dock = {};
    dockOut = {};
    ImGuiStyle& st = ImGui::GetStyle();
    const bool touch = touchLayout();
    const float rowH = std::max(touch ? 44.0f * s : 30.0f * s, ImGui::GetFrameHeight());
    const float pad = 8.0f * s, gap = 8.0f * s, headH = (touch && calm2027() ? 44.0f : 22.0f) * s; // (calm on touch: Hide and More space are 44 px targets)
    if (compact) {
        const float barH = 2.0f * 8.0f * s + std::max(44.0f * s, ImGui::GetFrameHeight());
        dockOut = {canvas.x, dockBottom - barH, canvas.w, barH}; // (the Tool Shelf ends above the bar)
    }
    if (!away && !tablet && e < 0.999f) { // the labeled way back: the pill fades in where the panel's bottom edge was
        const ImVec2 size(std::max(112.0f * s, ImGui::CalcTextSize(tr("Bar")).x + 44.0f * s), 44.0f * s);
        ImGui::SetNextWindowPos(ImVec2(canvas.x + canvas.w * 0.5f - size.x * 0.5f, dockBottom - size.y));
        ImGui::SetNextWindowSize(size);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
        if (ImGui::Begin("##dock2027.pill", nullptr, kPanelFlags | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse)) {
            ui::KeepUnderFloatingWindows();
            const int v0 = ImGui::GetWindowDrawList()->VtxBuffer.Size;
            if (foldHandle("##dock2027.show", size, tr("Bar"), 2, ImVec2(0, -1), s, true)) {
                uiPrefs_.preview2027Hidden &= ~2;
                if (p27_.dockAutoFold) { // opened on a tight view: the Tool Shelf takes the dock's place as its labeled pill
                    p27_.dockAutoFold = false;
                    p27_.shelfFoldedByDock = true;
                    uiPrefs_.preview2027Hidden |= 1;
                }
            }
            ui::DelayedTooltip(tr("Show the bar"));
            fadeVerts(ImGui::GetWindowDrawList(), v0, 1.0f - e);
        }
        ImGui::End();
        ImGui::PopStyleVar();
        if (e < 0.5f) {
            p27_.dock = {canvas.x + canvas.w * 0.5f - size.x * 0.5f, dockBottom - size.y, size.x, size.y};
            dockOut = p27_.dock;
        }
        if (e <= 0.001f) return;
    }
    if ((away || tablet) && e <= 0.001f) return;
    if (tablet) {
        drawTabletDock2027(canvas, dockBottom, e, dockOut);
        return;
    }
    // The cells, greedily packed into rows no wider than the canvas.
    struct Cell { float w; int kind; };
    const bool dyn = doc_.sculptor.dyntopo.enabled;
    const float sliderW = 154.0f * s; // (X Y Z R and Roll share the row: the sliders give the room)
    std::vector<Cell> cells = {{112.0f * s, 0}, {(touchLayout() ? 176.0f : 150.0f) * s, 6}, {sliderW, 1}, {sliderW, 2}, {sliderW, 3}, {88.0f * s, 4}, {108.0f * s, 7}};
    if (dyn) cells.push_back({150.0f * s, 5});
    const float maxInner = std::max(220.0f * s, std::min(canvas.w - 2.0f * margin, 1000.0f * s) - 2.0f * pad);
    std::vector<std::vector<Cell>> rows(1);
    float used = 0.0f, widest = 0.0f;
    for (const Cell& c : cells) {
        const float need = (rows.back().empty() ? 0.0f : gap) + c.w;
        if (!rows.back().empty() && used + need > maxInner) {
            widest = std::max(widest, used);
            rows.emplace_back();
            used = 0.0f;
        }
        used += (rows.back().empty() ? 0.0f : gap) + c.w;
        rows.back().push_back(c);
    }
    widest = std::max(widest, used);
    // The calm layout's first row: the brushes of the family (one tile each) and the brush look (stroke, alpha, material), the library beside them.
    const bool calm = calm2027();
    const Family curFam = ui2027::familyOf(brush_);
    const ui2027::FamilyBrushes famList = ui2027::familyBrushes(curFam);
    const float lookW = 62.0f * s, libW = 84.0f * s;
    const float tileH = calm ? lookW + (fontSmall_ ? fontSmall_->FontSize : 12.0f * s) + 4.0f * s : 0.0f;
    float brushW = 76.0f * s;
    if (calm) { // the family's tiles share what the row has left after the library and the look tiles
        const float fixed = libW + 3.0f * lookW + 5.0f * gap + 12.0f * s;
        brushW = std::clamp((maxInner - fixed) / float(std::max(1, famList.count)) - gap, 56.0f * s, 84.0f * s);
        widest = std::max(widest, float(famList.count) * (brushW + gap) + fixed);
    }
    const float calmH = calm ? tileH + gap : 0.0f;
    const float w = widest + 2.0f * pad, h = pad * 2.0f + headH + calmH + float(rows.size()) * rowH + float(rows.size() - 1) * gap;
    ImVec2 pos(canvas.x + (canvas.w - w) * 0.5f, dockBottom - h);
    p27_.dock = {pos.x, pos.y, w, h};
    p27_.dockRows = int(rows.size());
    p27_.dockOpenH = h;
    dockOut = p27_.dock;
    pos.y += (1.0f - e) * 14.0f * s; // the glide: down toward the pill while it folds, back up as it opens
    ImGui::SetNextWindowPos(pos);
    ImGui::SetNextWindowSize(ImVec2(w, h));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(pad, pad));
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(st.FramePadding.x, std::max(st.FramePadding.y, (rowH - ImGui::GetFontSize()) * 0.5f)));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(gap, gap));
    if (ImGui::Begin("##dock2027", nullptr, kPanelFlags | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse)) {
        ui::KeepUnderFloatingWindows();
        ImDrawList* dl = ImGui::GetWindowDrawList();
        const int v0 = dl->VtxBuffer.Size;
        drawGlass(dl, pos, ImVec2(pos.x + w, pos.y + h), 12.0f * s, s, uiPrefs_.preview2027Solid, uiPrefs_.preview2027Light, glassBlurTexture());
        // Header: the panel's name (the calm layout: the family whose brushes it holds), and the way to fold it (a labeled Hide that is also a
        // drag toward the bottom edge).
        const float bold = fontBold_ ? fontBold_->FontSize : ImGui::GetFontSize();
        dl->AddText(fontBold_ ? fontBold_ : ImGui::GetFont(), bold, ImVec2(pos.x + pad + 2.0f * s, pos.y + pad + (headH - bold) * 0.5f - 1.0f * s),
                    theme::u32(calm ? theme::text : theme::textDim), calm ? tr(ui2027::familyName(curFam)) : tr("Bar"));
        if (calm) { // More space (Shift+Tab): every panel away, the one pill left; a labeled button here for a tablet without a keyboard
            const float msW = ImGui::CalcTextSize(tr("More space")).x + 36.0f * s;
            ImGui::SetCursorScreenPos(ImVec2(pos.x + w - pad - 76.0f * s - gap - msW, pos.y + pad));
            if (foldHandle("##dock2027.space", ImVec2(msW, headH), tr("More space"), 3, ImVec2(0, 1), s, false)) setFocusMode(true);
            ui::DelayedTooltip(tr("Every panel glides away and one pill stays (Shift+Tab; the pill's Show panels brings them back)"));
        }
        ImGui::SetCursorScreenPos(ImVec2(pos.x + w - pad - 76.0f * s, pos.y + pad));
        if (foldHandle("##dock2027.hide", ImVec2(76.0f * s, headH), tr("Hide"), 3, ImVec2(0, 1), s, false)) {
            uiPrefs_.preview2027Hidden |= 2;
            if (p27_.shelfFoldedByDock) { // the dock took the shelf's room on a tight view: with the dock away, the Tool Shelf comes back
                p27_.shelfFoldedByDock = false;
                uiPrefs_.preview2027Hidden &= ~1;
            }
        }
        ui::DelayedTooltip(tr("Hide the bar (a Bar pill brings it back)"));
        float y = pos.y + pad + headH + gap * 0.0f;
        if (calm) { // the brushes of this family, then the Library, then the look tiles
            const bool inFam = doc_.activeBrush < 0 && !paintMode_ && !guidesMode_ && !faceGroupMode_ && !maskBrushActive();
            float x = pos.x + pad;
            ImGui::PushID("calm");
            for (int i = 0; i < famList.count; ++i) {
                ImGui::SetCursorScreenPos(ImVec2(x, y));
                drawDockBrush2027(dl, i, *(famList.begin() + i), brushW, tileH);
                x += brushW + gap;
            }
            ImGui::SetCursorScreenPos(ImVec2(x, y));
            drawDockLibrary2027(dl, libW, tileH);
            x += libW + gap + 6.0f * s;
            dl->AddLine(ImVec2(x - gap * 0.5f - 3.0f * s, y + 6.0f * s), ImVec2(x - gap * 0.5f - 3.0f * s, y + tileH - 6.0f * s), theme::u32(theme::header), 1.0f);
            const ImVec2 look(lookW, tileH);
            ImGui::SetCursorScreenPos(ImVec2(x, y));
            drawStrokeTile("##dock2027.stroke", look);
            ImGui::SetCursorScreenPos(ImVec2(x + lookW + gap, y));
            drawAlphaTile("##dock2027.alpha", look);
            ImGui::SetCursorScreenPos(ImVec2(x + 2.0f * (lookW + gap), y));
            drawMaterialTile("##dock2027.material", look);
            ImGui::PopID();
            y += tileH + gap;
        }
        for (const auto& row : rows) {
            ImGui::SetCursorScreenPos(ImVec2(pos.x + pad, y));
            bool first = true;
            for (const Cell& c : row) {
                if (!first) ImGui::SameLine(0.0f, gap);
                first = false;
                ImGui::BeginGroup();
                ImGui::PushID(c.kind);
                switch (c.kind) {
                case 0: ui::Segmented(*this, {"draw.raise", "draw.lower"}, c.w); break;
                case 1:
                    ImGui::SetNextItemWidth(c.w);
                    drawSizeSlider("##dock2027.size", "Bar",
                                   "Brush radius in screen pixels (0.5 to 800). [ and ] change it by 10 percent. Drag, or Ctrl+click to type.", false);
                    break;
                case 2:
                    ImGui::SetNextItemWidth(c.w);
                    drawZIntensitySlider("##dock2027.strength");
                    break;
                case 3:
                    ImGui::SetNextItemWidth(c.w);
                    drawFalloffSlider2027("##dock2027.falloff");
                    break;
                case 4: drawFalloffCurve2027("##dock2027.curve", ImVec2(c.w, rowH)); break;
                case 5:
                    ImGui::SetNextItemWidth(c.w);
                    drawDetailSlider("##dock2027.detail");
                    break;
                case 7: ui::ActionButton(*this, "stroke.roll", ImVec2(c.w, rowH)); break; // Roll (core/RollStroke.h)
                default: ui::Segmented(*this, {"transform.symmetry_x", "transform.symmetry_y", "transform.symmetry_z", "transform.symmetry_radial"}, c.w); break; // (R: radial, moved here from the tool row)
                }
                ImGui::PopID();
                ImGui::EndGroup();
            }
            y += rowH + gap;
        }
        fadeVerts(dl, v0, e);
    }
    ImGui::End();
    ImGui::PopStyleVar(3);
}

// More space (Shift+Tab, View > Hide all panels): the dock becomes this one bottom pill: the brush (a click lists the family's brushes), Add / Sub,
// symmetry X, Size, Intensity and Falloff, and a labeled Show panels that brings everything back as it was. It is also what the phone layout is.
void App::drawStrokePill2027(const CanvasRect& canvas) {
    const float s = uiScale_;
    const bool pocket = calm2027() && pocketDock2027(canvas);
    const bool compact = compactDock2027(canvas);
    const bool want = moreSpace2027() || pocket || compact; // (the pocket pill is the dock itself: no Show panels, nothing is away)
    if (!p27_.pillInit) { p27_.pillT = want ? 1.0f : 0.0f; p27_.pillInit = true; }
    if (stepOpen(p27_.pillT, want, std::min(0.05f, ImGui::GetIO().DeltaTime))) redrawIn(0.0);
    const float e = easeFold(p27_.pillT);
    if (e <= 0.001f) return;
    const float margin = 12.0f * s, pad = 8.0f * s, gap = 8.0f * s;
    const bool touch = touchLayout();
    const float rowH = std::max(touch ? 44.0f * s : 36.0f * s, ImGui::GetFrameHeight());
    struct Cell { float w; int kind; };
    std::vector<Cell> cells = {{rowH + 4.0f * s, 0}, {112.0f * s, 1}, {44.0f * s, 2}, {150.0f * s, 3}, {150.0f * s, 4}, {140.0f * s, 5}};
    if (!pocket) cells.push_back({132.0f * s, 6});
    const float maxInner = std::max(220.0f * s, canvas.w - 2.0f * margin - 2.0f * pad);
    if (compact) { // brushes, Size, Intensity, and everything else behind the labelled More
        const float moreW = std::max(80.0f * s, ImGui::CalcTextSize(tr("More")).x + 36.0f * s);
        const float brushCell = std::max(104.0f * s, ImGui::CalcTextSize(tr(brushLabel(brush_))).x + rowH + 14.0f * s); // (thumbnail and name)
        const float slider = std::clamp((maxInner - brushCell - moreW - 3.0f * gap) * 0.5f, 96.0f * s, 140.0f * s);
        cells = {{brushCell, 0}, {slider, 3}, {slider, 4}, {moreW, 7}};
    }
    std::vector<std::vector<Cell>> rows(1);
    float used = 0.0f, widest = 0.0f;
    for (const Cell& c : cells) {
        const float need = (rows.back().empty() ? 0.0f : gap) + c.w;
        if (!rows.back().empty() && used + need > maxInner) {
            widest = std::max(widest, used);
            rows.emplace_back();
            used = 0.0f;
        }
        used += (rows.back().empty() ? 0.0f : gap) + c.w;
        rows.back().push_back(c);
    }
    widest = std::max(widest, used);
    const float w = widest + 2.0f * pad, h = 2.0f * pad + float(rows.size()) * rowH + float(rows.size() - 1) * gap;
    const float bottom = canvas.y + canvas.h - std::max(margin, firstStartReserve2027(canvas) + 6.0f * s);
    ImVec2 pos(canvas.x + (canvas.w - w) * 0.5f, bottom - h);
    p27_.dock = {pos.x, pos.y, w, h};
    pos.y += (1.0f - e) * 14.0f * s;
    ImGuiStyle& st = ImGui::GetStyle();
    ImGui::SetNextWindowPos(pos);
    ImGui::SetNextWindowSize(ImVec2(w, h));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(pad, pad));
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(st.FramePadding.x, std::max(st.FramePadding.y, (rowH - ImGui::GetFontSize()) * 0.5f)));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(gap, gap));
    bool openBrushes = false, openMore = false;
    if (ImGui::Begin("##pill2027", nullptr, kPanelFlags | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse)) {
        ui::KeepUnderFloatingWindows();
        ImDrawList* dl = ImGui::GetWindowDrawList();
        const int v0 = dl->VtxBuffer.Size;
        drawGlass(dl, pos, ImVec2(pos.x + w, pos.y + h), 14.0f * s, s, uiPrefs_.preview2027Solid, uiPrefs_.preview2027Light, glassBlurTexture());
        float y = pos.y + pad;
        for (const auto& row : rows) {
            ImGui::SetCursorScreenPos(ImVec2(pos.x + pad, y));
            bool first = true;
            for (const Cell& c : row) {
                if (!first) ImGui::SameLine(0.0f, gap);
                first = false;
                ImGui::BeginGroup();
                ImGui::PushID(c.kind);
                switch (c.kind) {
                case 0: { // the brush: its thumbnail; a click lists the brushes of its family
                    ImGui::InvisibleButton("##pill2027.brush", ImVec2(c.w, rowH));
                    const bool hv = ImGui::IsItemHovered(), act = ImGui::IsItemActive();
                    const ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
                    dl->AddRectFilled(a, b, theme::u32(act ? theme::buttonPressed : hv ? theme::buttonHover : theme::toggleOff, hv || act ? 1.0f : 0.7f), 8.0f * s);
                    const float th = rowH - 6.0f * s;
                    if (ImTextureID tex = brushThumbnail(int(brush_)))
                        dl->AddImageRounded(tex, ImVec2(a.x + 3.0f * s, a.y + 3.0f * s), ImVec2(a.x + 3.0f * s + th, a.y + 3.0f * s + th), ImVec2(0, 0), ImVec2(1, 1), IM_COL32_WHITE, 6.0f * s);
                    if (!brushThumbnail(int(brush_))) thumbWaiting(dl, ImVec2(a.x + 3.0f * s + th * 0.5f, a.y + 3.0f * s + th * 0.5f));
                    if (compact) // (room for the name: the bar says which brush is in hand)
                        dl->AddText(ImVec2(a.x + th + 8.0f * s, (a.y + b.y - ImGui::GetFontSize()) * 0.5f), theme::u32(theme::text), tr(brushLabel(brush_)));
                    drawChevron(dl, ImVec2(b.x - 6.0f * s, b.y - 6.0f * s), 2.5f * s, 3, theme::u32(theme::textDim));
                    ui::DelayedTooltip((std::string(tr(brushLabel(brush_))) + ": " + tr("click for this family's brushes")).c_str());
                    if (ImGui::IsItemDeactivated() && hv) openBrushes = true;
                    break;
                }
                case 1: ui::Segmented(*this, {"draw.raise", "draw.lower"}, c.w); break;
                case 2: ui::Segmented(*this, {"transform.symmetry_x"}, c.w); break;
                case 3:
                    ImGui::SetNextItemWidth(c.w);
                    drawSizeSlider("##pill2027.size", "Bar", "Brush radius in screen pixels (0.5 to 800). [ and ] change it by 10 percent. Drag, or Ctrl+click to type.", false);
                    break;
                case 4:
                    ImGui::SetNextItemWidth(c.w);
                    drawZIntensitySlider("##pill2027.strength");
                    break;
                case 5: {
                    ImGui::SetNextItemWidth(c.w);
                    float focal = focalShift_ * 100.0f;
                    ui::DefaultNextOf(focalShift_, 100.0f);
                    if (ui::SliderInside("##pill2027.falloff", &focal, -100.0f, 100.0f, "Falloff %.0f")) focalShift_ = focal / 100.0f;
                    break;
                }
                case 7: { // More: the whole Stroke Dock (a narrow canvas: the rest of the controls in a small sheet)
                    ImGui::InvisibleButton("##dock2027.show", ImVec2(c.w, rowH));
                    const bool hv = ImGui::IsItemHovered(), act = ImGui::IsItemActive();
                    const ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
                    dl->AddRectFilled(a, b, theme::u32(act ? theme::buttonPressed : hv ? theme::buttonHover : theme::button, 0.95f), 8.0f * s);
                    dl->AddRect(a, b, theme::u32(theme::accent, hv ? 0.9f : 0.55f), 8.0f * s, 0, 1.0f);
                    const char* label = tr("More");
                    const ImVec2 ts = ImGui::CalcTextSize(label);
                    drawChevron(dl, ImVec2(a.x + 14.0f * s, (a.y + b.y) * 0.5f), 4.0f * s, 2, theme::u32(theme::text));
                    dl->AddText(ImVec2(a.x + 26.0f * s, (a.y + b.y - ts.y) * 0.5f), theme::u32(hv ? theme::textHover : theme::text), label);
                    ui::DelayedTooltip(tr("Show the bar"));
                    if (ImGui::IsItemDeactivated() && hv) {
                        if (pocket) {
                            openMore = true;
                        } else {
                            uiPrefs_.preview2027Hidden &= ~2;
                            if (p27_.dockAutoFold) { // (a tight view: the Tool Shelf makes room)
                                p27_.dockAutoFold = false;
                                p27_.shelfFoldedByDock = true;
                                uiPrefs_.preview2027Hidden |= 1;
                            }
                        }
                    }
                    break;
                }
                default: { // the labeled way back: Show panels (Shift+Tab does the same, so does View > Show all panels)
                    ImGui::InvisibleButton("##pill2027.show", ImVec2(c.w, rowH));
                    const bool hv = ImGui::IsItemHovered(), act = ImGui::IsItemActive();
                    const ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
                    dl->AddRectFilled(a, b, theme::u32(act ? theme::buttonPressed : hv ? theme::buttonHover : theme::button, 0.95f), 8.0f * s);
                    dl->AddRect(a, b, theme::u32(theme::accent, hv ? 0.9f : 0.55f), 8.0f * s, 0, 1.0f);
                    const char* label = tr("Show panels");
                    const ImVec2 ts = ImGui::CalcTextSize(label);
                    drawChevron(dl, ImVec2(a.x + 14.0f * s, (a.y + b.y) * 0.5f), 4.0f * s, 2, theme::u32(theme::text));
                    dl->AddText(ImVec2(a.x + 26.0f * s, (a.y + b.y - ts.y) * 0.5f), theme::u32(hv ? theme::textHover : theme::text), label);
                    ui::DelayedTooltip(tr("Bring Tools, rails and the rest back (Shift+Tab does the same)"));
                    if (ImGui::IsItemDeactivated() && hv) setFocusMode(false);
                    break;
                }
                }
                ImGui::PopID();
                ImGui::EndGroup();
            }
            y += rowH + gap;
        }
        fadeVerts(dl, v0, e);
    }
    ImGui::End();
    ImGui::PopStyleVar(3);
    if (openBrushes) ImGui::OpenPopup("##pill2027.brushes");
    if (openMore) ImGui::OpenPopup("##pill2027.more");
    ImGui::SetNextWindowPos(ImVec2(p27_.dock.x + p27_.dock.w, p27_.dock.y - 6.0f * s), ImGuiCond_Always, ImVec2(1.0f, 1.0f));
    if (ImGui::BeginPopup("##pill2027.more")) { // a narrow tablet: what the one-row bar leaves out
        const ImVec2 screen = ImGui::GetIO().DisplaySize;
        if (ImGui::IsWindowAppearing()) p27_.sheetPortrait = screen.y >= screen.x ? 1 : 0;
        else if (p27_.sheetPortrait != (screen.y >= screen.x ? 1 : 0)) ImGui::CloseCurrentPopup(); // (turned: it would stand over the model)
        const float w2 = std::min(320.0f * s, canvas.w - 4.0f * margin);
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(ImGui::GetStyle().FramePadding.x, std::max(ImGui::GetStyle().FramePadding.y, (rowH - ImGui::GetFontSize()) * 0.5f)));
        ui::Segmented(*this, {"draw.raise", "draw.lower"}, w2);
        ui::Segmented(*this, {"transform.symmetry_x", "transform.symmetry_y", "transform.symmetry_z", "transform.symmetry_radial"}, w2);
        ImGui::SetNextItemWidth(w2);
        drawFalloffSlider2027("##pill2027.more.falloff");
        drawFalloffCurve2027("##pill2027.more.curve", ImVec2(w2, rowH));
        ui::ActionButton(*this, "stroke.roll", ImVec2(w2, rowH));
        ImGui::PopStyleVar();
        ImGui::EndPopup();
    }
    ImGui::SetNextWindowPos(ImVec2(p27_.dock.x, p27_.dock.y - 6.0f * s), ImGuiCond_Always, ImVec2(0.0f, 1.0f));
    if (ImGui::BeginPopup("##pill2027.brushes")) {
        const ui2027::FamilyBrushes list = ui2027::familyBrushes(ui2027::familyOf(brush_));
        for (int i = 0; i < list.count; ++i) {
            const BrushType bt = *(list.begin() + i);
            if (ImGui::Selectable((std::string(tr(brushLabel(bt))) + "##pill2027.b" + std::to_string(i)).c_str(), brush_ == bt, 0, ImVec2(180.0f * s, 34.0f * s))) pickBrush2027(bt);
        }
        ImGui::Separator();
        if (ImGui::Selectable((std::string(tr("Library")) + "##pill2027.lib").c_str(), false, 0, ImVec2(180.0f * s, 34.0f * s)))
            if (const Action* a2 = actions_.find("ui.library"); a2 && a2->run) a2->run();
        ImGui::EndPopup();
    }
}

// View > Panels: every panel on its own switch, so a person can take any of them away for more room (and the labeled pills / grabbers bring each back).
void App::drawPanelToggles2027() {
    ImGui::TextDisabled("%s", tr("Panels"));
    auto toggle = [&](const char* label, const char* id, bool on, const char* help) -> bool {
        bool v = on;
        const bool changed = ui::Checkbox((std::string(tr(label)) + "##panels2027." + id).c_str(), &v);
        ui::HelpText(label, nullptr, help, "View > Panels");
        return changed;
    };
    if (uiPrefs_.preview2027 && !phone2027()) { // (a phone's pill and Tools pill are its whole layout: nothing of them to switch off)
        if (toggle("Tools", "shelf", (uiPrefs_.preview2027Hidden & 1) == 0, "The families of brushes, Mask and the Library. Folded, a Tools pill brings it back."))
            uiPrefs_.preview2027Hidden ^= 1;
        if (!calm2027() && toggle("Bar", "dock", (uiPrefs_.preview2027Hidden & 2) == 0, "The brushes of the family, the brush look, Size, Intensity and Falloff. Folded, a Bar pill brings it back."))
            uiPrefs_.preview2027Hidden ^= 2;
    }
    for (const char* id : {"ui.shelf.top", "ui.shelf.left", "ui.shelf.right", "ui.shelf.bottom"}) {
        if (phone2027()) break; // (a phone draws no shelf)
        const Action* a = actions().find(id);
        if (!a) continue;
        bool on = a->checked && a->checked();
        if (ImGui::Checkbox((std::string(tr(a->label.c_str())) + "##panels2027." + id).c_str(), &on) && a->run) a->run();
        ui::HelpAction(*this, id);
    }
    if (toggle("View Figure", "figure", uiPrefs_.showViewFigure && (!calm2027() || (uiPrefs_.preview2027Hidden & 8)), "The small head that turns with the view.")) setShowViewFigure(!(uiPrefs_.showViewFigure && (!calm2027() || (uiPrefs_.preview2027Hidden & 8))));
    if (toggle("Axes gizmo", "axes", uiPrefs_.showAxes, "The view's axes or orientation widget in the corner.")) uiPrefs_.showAxes = !uiPrefs_.showAxes;
    if (const Action* a = actions().find("view.timeline")) {
        if (toggle("History", "history", a->checked && a->checked(), "The history strip: every stroke as a tick. Folded, a History tab brings it back.") && a->run) a->run();
    }
}

void App::drawToolShelf2027(const CanvasRect& canvas, float dockTop) {
    const float s = uiScale_;
    const bool touch = touchLayout();
    p27_.hintDrawn = false;
    const bool column = calm2027(); // (the calm shelf is one full-height column down the view's left side)
    const float margin = (column ? 10.0f : 12.0f) * s;
    const bool away = moreSpace2027(); // more space: the shelf is away with every other panel (the pill below brings them back)
    column2027W_ = 0.0f;
    if (!p27_.pocketInit && calm2027() && pocketCanvas(canvas, s)) { // a phone, upright: the Tool Shelf starts as its labeled "Tools" pill (a tap opens it)
        p27_.pocketInit = true;
        uiPrefs_.preview2027Hidden |= 1;
    }
    const bool wantOpen = (uiPrefs_.preview2027Hidden & 1) == 0 && !away;
    if (!p27_.shelfInit) { p27_.shelfT = wantOpen ? 1.0f : 0.0f; p27_.shelfInit = true; }
    if (stepOpen(p27_.shelfT, wantOpen, std::min(0.05f, ImGui::GetIO().DeltaTime))) redrawIn(0.0);
    const float e = easeFold(p27_.shelfT); // 0 = the pill, 1 = open
    const bool folded = e <= 0.001f;
    float top = canvas.y + std::max(48.0f * s, shell::kHistoryReserve * s + 8.0f * s);
    // The view-axis widget sits in a top corner of the view: when it is on the shelf's side, the shelf starts under its name (it
    // is a control too: a click on a dot turns the view).
    const CanvasRect& axis = p27_.axisRect;
    if (axis.w > 0.0f && axis.x < canvas.x + margin + 260.0f * s && axis.x + axis.w > canvas.x + margin) top = std::max(top, axis.y + axis.h + 6.0f * s);
    if (column && wantOpen) top = canvas.y + 8.0f * s; // (the view-axis widget steps right of the column: column2027W_)
    // The open Library strip lies over the top (or bottom) of the view: the shelf and its pill start below it (end above it), never
    // under it (fxrtst 12-21: the strip covered the column's first tiles).
    const float libH = libraryBrowser_.open() && !cleanView_ ? std::min(LibraryBrowser::height(layout_, s), canvas.h) : 0.0f;
    if (libH > 0.0f && !layout_.libraryBottom) top = std::max(top, canvas.y + libH + 8.0f * s);
    p27_.shelf = {};
    p27_.flyoutRect = {};
    const ImGuiIO& scrimIo = ImGui::GetIO();
    // Under an open flyout the 3D view is covered by an invisible window: the press that closes the flyout lands on it, not on the
    // model (menus do the same), so it never starts a stroke or a camera move. It stays until the button is up.
    if (!folded && (p27_.flyout >= 0 || p27_.scrimDown)) {
        const float scrimTop = canvas.y + shell::kHistoryReserve * s;
        ImGui::SetNextWindowPos(ImVec2(canvas.x, scrimTop));
        ImGui::SetNextWindowSize(ImVec2(canvas.w, std::max(1.0f, canvas.y + canvas.h - scrimTop)));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
        if (ImGui::Begin("##shelf2027.scrim", nullptr, kPanelFlags | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoBringToFrontOnFocus)) {
            ImGui::SetCursorScreenPos(ImVec2(canvas.x, scrimTop));
            ImGui::InvisibleButton("##shelf2027.scrim.hit", ImVec2(canvas.w, std::max(1.0f, canvas.y + canvas.h - scrimTop)),
                                   ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight | ImGuiButtonFlags_MouseButtonMiddle);
            if (ImGui::IsItemActivated() && p27_.flyout >= 0) {
                p27_.scrimDown = true;
                p27_.flyout = -1;
            }
        }
        ImGui::End();
        ImGui::PopStyleVar();
    }
    if (p27_.scrimDown && !scrimIo.MouseDown[0] && !scrimIo.MouseDown[1] && !scrimIo.MouseDown[2]) p27_.scrimDown = false;
    if (!away && e < 0.999f) { // the labeled way back: the pill fades in at the panel's top-left corner as the panel glides toward it
        p27_.itemRects.clear();
        const ImVec2 size(std::max(88.0f * s, ImGui::CalcTextSize(tr("Tools")).x + 44.0f * s), 44.0f * s);
        ImGui::SetNextWindowPos(ImVec2(canvas.x + margin, top));
        ImGui::SetNextWindowSize(size);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
        if (ImGui::Begin("##shelf2027.pill", nullptr, kPanelFlags | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse)) {
            ui::KeepUnderFloatingWindows();
            const int v0 = ImGui::GetWindowDrawList()->VtxBuffer.Size;
            if (foldHandle("##shelf2027.show", size, tr("Tools"), 1, ImVec2(1, 0), s, true)) {
                uiPrefs_.preview2027Hidden &= ~1;
                p27_.shelfFoldedByDock = false;
                if (!layout_.handleHintSeen) { layout_.handleHintSeen = true; noteLayoutChanged(); } // (the bubble has done its job)
            }
            ui::DelayedTooltip(tr("Show Tools"));
            fadeVerts(ImGui::GetWindowDrawList(), v0, 1.0f - e);
        }
        ImGui::End();
        ImGui::PopStyleVar();
        if (folded) {
            p27_.shelf = {canvas.x + margin, top, size.x, size.y};
            p27_.flyout = -1;
            // The one-time bubble, on a touch screen, beside the Tools pill while the shelf is folded: gone for good once the shelf has been
            // opened (or after a while). Never over an open shelf (artist-qa 12-20).
            if (touch && !layout_.handleHintSeen && !firstLoadState().blocked && !firstLoadNotesPending() &&
                !ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId | ImGuiPopupFlags_AnyPopupLevel)) { // (drawn on top of everything: not while anything is up)
                static double hintSince = 0.0;
                const double now = ImGui::GetTime();
                if (hintSince <= 0.0) hintSince = now;
                if (now - hintSince > 20.0) {
                    layout_.handleHintSeen = true;
                    noteLayoutChanged();
                } else {
                    redrawIn(20.0 - (now - hintSince) + 0.05);
                    const char* text = tr("Tap to show the tools");
                    const float pad = 8.0f * s;
                    const ImVec2 ts = ImGui::CalcTextSize(text);
                    const float bw = ts.x + 2.0f * pad, bh = ts.y + 1.5f * pad;
                    const float bx = p27_.shelf.x + size.x + 8.0f * s, by = top + (size.y - bh) * 0.5f;
                    if (bx + bw < canvas.x + canvas.w - 4.0f * s) {
                        p27_.hintDrawn = true;
                        ImDrawList* fg = ImGui::GetForegroundDrawList();
                        const ImU32 bc = theme::u32(theme::accent);
                        const float ay = by + bh * 0.5f;
                        fg->AddRectFilled(ImVec2(bx, by), ImVec2(bx + bw, by + bh), bc, theme::rounding(6.0f * s));
                        fg->AddTriangleFilled(ImVec2(bx, ay - 5.0f * s), ImVec2(bx, ay + 5.0f * s), ImVec2(bx - 7.0f * s, ay), bc);
                        fg->AddText(ImVec2(bx + pad, by + 0.75f * pad), theme::u32(theme::textOnAccent), text);
                    }
                }
            }
            return;
        }
    }
    if (folded) { // (away: nothing of the shelf shows)
        p27_.itemRects.clear();
        p27_.flyout = -1;
        return;
    }
    const float tileW = 70.0f * s, pad = 8.0f * s, gap = 4.0f * s, headH = 22.0f * s;
    float tileH = 52.0f * s;
    const bool oneColumn = touch && calm2027(); // (two columns stood over the model on a small tablet)
    // The column runs to the bottom of the view, unless the bar is wide enough to reach under it: then it ends above the bar.
    const bool underDock = !column || (p27_.dock.w > 0.0f && p27_.dock.x < canvas.x + margin + 2.0f * pad + tileW + 4.0f * s);
    float bottom = underDock ? dockTop - 8.0f * s : canvas.y + canvas.h - 8.0f * s;
    if (libH > 0.0f && layout_.libraryBottom) bottom = std::min(bottom, canvas.y + canvas.h - libH - 8.0f * s);
    const float avail = std::max(0.0f, bottom - top - 2.0f * pad - headH - gap);
    int perCol = std::max(1, int(std::floor((avail + gap) / (tileH + gap))));
    const int tileCount = calm2027() ? kTileCount - 1 : kTileCount; // (calm: the Library is the dock's tile, one home)
    int cols = std::clamp((tileCount + perCol - 1) / perCol, 1, 3);
    perCol = (tileCount + cols - 1) / cols;
    if (oneColumn) {
        cols = 1;
        perCol = tileCount;
        tileH = std::clamp((avail + gap) / float(tileCount) - gap, 44.0f * s, 52.0f * s);
    }
    const float w = 2.0f * pad + float(cols) * tileW + float(cols - 1) * gap;
    const float contentH = headH + gap + float(perCol) * tileH + float(perCol - 1) * gap;
    const int minRows = oneColumn ? 4 : (tileCount + 2) / 3;
    float h = std::min(2.0f * pad + contentH, std::max(2.0f * pad + headH + gap + float(minRows) * tileH + float(minRows - 1) * gap, bottom - top));
    if (column && cols == 1) h = std::max(h, bottom - top);
    if (column) column2027W_ = e * (margin + w);
    ImVec2 pos(canvas.x + margin, top);
    p27_.shelfTop = top;
    p27_.shelf = {pos.x, pos.y, w, h};
    pos.x -= (1.0f - e) * 14.0f * s; // the glide: toward the left edge while it folds
    p27_.shelfColumns = cols;
    const bool inFamily = doc_.activeBrush < 0 && !paintMode_ && !guidesMode_ && !faceGroupMode_ && !maskBrushActive();
    const Family current = ui2027::familyOf(brush_);
    const ImGuiIO& io = ImGui::GetIO();
    // A held press that opened a flyout: the item under the pointer is the one a release picks (the rects are last frame's).
    p27_.hoverItem = -1;
    if (p27_.flyout >= 0 && p27_.pressDrag && (io.MouseDown[0] || io.MouseReleased[0])) {
        for (size_t i = 0; i < p27_.itemRects.size(); ++i)
            if (p27_.itemRects[i].contains(io.MousePos.x, io.MousePos.y)) p27_.hoverItem = int(i);
    }
    const Family flyFamily = p27_.flyout >= 0 ? Family(p27_.flyout) : Family::Build;
    if (p27_.flyout >= 0 && p27_.pressDrag && io.MouseReleased[0]) {
        if (p27_.hoverItem >= 0) {
            pickBrush2027(*(ui2027::familyBrushes(flyFamily).begin() + p27_.hoverItem));
            p27_.flyout = -1;
        }
        p27_.pressDrag = false;
    }
    int openedThisFrame = -1;
    int shelfV0 = 0;
    ImGui::SetNextWindowPos(pos);
    ImGui::SetNextWindowSize(ImVec2(w, h));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(pad, pad));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(gap, gap));
    if (ImGui::Begin("##shelf2027", nullptr, kPanelFlags | ImGuiWindowFlags_NoScrollbar | (h < 2.0f * pad + contentH ? 0 : ImGuiWindowFlags_NoScrollWithMouse))) {
        ui::KeepUnderFloatingWindows();
        ImDrawList* dl = ImGui::GetWindowDrawList();
        shelfV0 = dl->VtxBuffer.Size;
        drawGlass(dl, pos, ImVec2(pos.x + w, pos.y + h), 12.0f * s, s, uiPrefs_.preview2027Solid, uiPrefs_.preview2027Light, glassBlurTexture());
        const float bold = fontBold_ ? fontBold_->FontSize : ImGui::GetFontSize();
        // One column is too narrow for a title and a Hide handle: the handle takes the header (the pill that brings the shelf back says Tools).
        const bool narrow = cols == 1;
        if (!narrow)
            dl->AddText(fontBold_ ? fontBold_ : ImGui::GetFont(), bold, ImVec2(pos.x + pad + 2.0f * s, pos.y + pad + (headH - bold) * 0.5f - 1.0f * s),
                        theme::u32(theme::textDim), tr("Tools"));
        const float hideW = narrow ? w - 2.0f * pad : std::min(64.0f * s, w - 2.0f * pad - 50.0f * s);
        ImGui::SetCursorScreenPos(ImVec2(pos.x + w - pad - hideW, pos.y + pad));
        if (foldHandle("##shelf2027.hide", ImVec2(hideW, headH), tr("Hide"), 0, ImVec2(-1, 0), s, false)) {
            uiPrefs_.preview2027Hidden |= 1;
            p27_.shelfFoldedByDock = false;
        }
        ui::DelayedTooltip(tr("Hide Tools (a Tools pill brings it back)"));
        const ImVec2 gridTop(pos.x + pad, pos.y + pad + headH + gap);
        for (int t = 0; t < tileCount; ++t) {
            const int col = t / perCol, row = t % perCol;
            ImGui::SetCursorScreenPos(ImVec2(gridTop.x + float(col) * (tileW + gap), gridTop.y + float(row) * (tileH + gap)));
            const bool isFamily = t < ui2027::kFamilyCount;
            const char* english = isFamily ? ui2027::familyName(Family(t)) : t == kMaskTile ? "Mask" : "Library";
            const std::string id = std::string("##shelf2027.") + (isFamily ? ui2027::familyKey(Family(t)) : t == kMaskTile ? "mask" : "library");
            ImGui::InvisibleButton(id.c_str(), ImVec2(tileW, tileH));
            const bool hovered = ImGui::IsItemHovered(), pressed = ImGui::IsItemActivated(), clicked = ImGui::IsItemDeactivated() && hovered;
            const ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
            const bool active = isFamily ? inFamily && current == Family(t) : t == kMaskTile ? maskBrushActive() : layout_.libraryOpen;
            const bool variants = isFamily && !calm2027() && ui2027::familyHasVariants(Family(t)); // (calm: the dock lists the family's brushes)
            p27_.tileCenter[size_t(t)] = ImVec2((a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f);
            dl->AddRectFilled(a, b, theme::u32(active ? theme::toggleOn : hovered ? theme::buttonHover : theme::toggleOff, active || hovered ? 1.0f : 0.55f), 8.0f * s);
            if (active) { // state by shape as well as colour: an ember bar, a brighter label
                dl->AddRectFilled(ImVec2(a.x, a.y + 8.0f * s), ImVec2(a.x + 3.0f * s, b.y - 8.0f * s), theme::u32(theme::accent), 2.0f * s);
                dl->AddRect(a, b, theme::u32(theme::accent, 0.55f), 8.0f * s, 0, 1.0f);
            }
            const ImU32 ink = theme::u32(active ? theme::accent : hovered ? theme::textHover : theme::text);
            drawGlyph(dl, ImVec2((a.x + b.x) * 0.5f, a.y + 17.0f * s), 9.5f * s, t, ink, std::max(1.5f, 1.75f * s));
            const char* label = tr(english);
            ImFont* lf = fontSmall_ ? fontSmall_ : ImGui::GetFont();
            if (ImGui::CalcTextSize(label).x > tileW - 6.0f * s && fontTiny_) lf = fontTiny_;
            const float full = lf->CalcTextSizeA(lf->FontSize, FLT_MAX, 0.0f, label).x; // (a long word shrinks, down to 65 %)
            const float fs = full > tileW - 6.0f * s ? std::max(lf->FontSize * 0.65f, lf->FontSize * (tileW - 6.0f * s) / full) : lf->FontSize;
            const ImVec2 ts = lf->CalcTextSizeA(fs, FLT_MAX, 0.0f, label);
            if (ts.x > tileW - 4.0f * s) ++p27_.captionsCut;
            dl->PushClipRect(ImVec2(a.x + 2.0f * s, a.y), ImVec2(b.x - 2.0f * s, b.y), true);
            dl->AddText(lf, fs, ImVec2(a.x + (tileW - ts.x) * 0.5f, b.y - fs - 6.0f * s), theme::u32(active ? theme::textBright : hovered ? theme::textHover : theme::text), label);
            dl->PopClipRect();
            if (variants) // the corner tick: this tile has variants
                dl->AddTriangleFilled(ImVec2(b.x - 3.0f * s, b.y - 10.0f * s), ImVec2(b.x - 3.0f * s, b.y - 3.0f * s), ImVec2(b.x - 10.0f * s, b.y - 3.0f * s),
                                      theme::u32(active ? theme::accent : theme::textDim));
            if (hovered) {
                std::string tip = tr(english);
                if (isFamily) {
                    tip += ": ";
                    bool firstItem = true;
                    for (BrushType bt : ui2027::familyBrushes(Family(t))) {
                        if (!firstItem) tip += ", ";
                        tip += tr(brushLabel(bt));
                        firstItem = false;
                    }
                } else {
                    tip = tr(t == kMaskTile ? "Mask: paint a mask to protect parts of the surface" : "Library: brushes, materials, alphas and packs");
                }
                ui::DelayedTooltip(tip.c_str());
            }
            if (isFamily) {
                const Family f = Family(t);
                if (pressed) {
                    p27_.closeOnRelease = p27_.flyout == t;
                    if (variants && p27_.flyout != t) {
                        if (!(inFamily && current == f)) pickBrush2027(p27_.last[size_t(t)]);
                        p27_.flyout = t;
                        p27_.pressDrag = true;
                        openedThisFrame = t;
                    } else if (!variants) {
                        pickBrush2027(p27_.last[size_t(t)]);
                        p27_.flyout = -1;
                    }
                }
                if (clicked && p27_.closeOnRelease && p27_.flyout == t) p27_.flyout = -1;
                if (clicked) p27_.closeOnRelease = false;
                (void)f;
            } else if (clicked) {
                p27_.flyout = -1;
                if (const Action* a2 = actions_.find(t == kMaskTile ? "mask.brush" : "ui.library"); a2 && a2->run) a2->run();
            }
        }
    }
    if (e < 0.999f) fadeVerts(ImGui::GetWindowDrawList(), shelfV0, e);
    ImGui::End();
    ImGui::PopStyleVar(2);

    // The flyout beside the open family's tile.
    if (p27_.flyout >= 0) {
        const Family f = Family(p27_.flyout);
        const ui2027::FamilyBrushes list = ui2027::familyBrushes(f);
        const float rowH = 44.0f * s, itemW = 190.0f * s, fpad = 8.0f * s;
        const int fcols = list.count > 5 ? 2 : 1, frows = (list.count + fcols - 1) / fcols; // a long family (Move: 9) takes two columns
        const float fw = 2.0f * fpad + float(fcols) * itemW + float(fcols - 1) * gap;
        const float fh = 2.0f * fpad + headH + gap + float(frows) * rowH + float(frows - 1) * gap;
        const int trow = p27_.flyout % perCol;
        const float tx = pos.x + w + 6.0f * s; // beside the whole shelf, never over one of its tiles
        const float ty = pos.y + pad + headH + gap + float(trow) * (tileH + gap);
        p27_.itemRects.clear();
        const float floor = std::max(canvas.y + 4.0f * s + fh, dockTop - 8.0f * s); // its bottom stays above the dock
        const float fy = std::clamp(ty, canvas.y + 4.0f * s, std::max(canvas.y + 4.0f * s, floor - fh));
        p27_.flyoutRect = {tx, fy, fw, fh};
        ImGui::SetNextWindowPos(ImVec2(tx, fy));
        ImGui::SetNextWindowSize(ImVec2(fw, fh));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(fpad, fpad));
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(gap, gap));
        bool closeNow = false;
        if (ImGui::Begin("##shelf2027.flyout", nullptr, kPanelFlags | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse)) {
            ui::KeepUnderFloatingWindows();
            ImDrawList* dl = ImGui::GetWindowDrawList();
            drawGlass(dl, ImVec2(tx, fy), ImVec2(tx + fw, fy + fh), 12.0f * s, s, uiPrefs_.preview2027Solid, uiPrefs_.preview2027Light, glassBlurTexture());
            const float bold = fontBold_ ? fontBold_->FontSize : ImGui::GetFontSize();
            dl->AddText(fontBold_ ? fontBold_ : ImGui::GetFont(), bold, ImVec2(tx + fpad + 2.0f * s, fy + fpad + (headH - bold) * 0.5f - 1.0f * s), theme::u32(theme::text),
                        tr(ui2027::familyName(f)));
            ImGui::SetCursorScreenPos(ImVec2(tx + fw - fpad - 70.0f * s, fy + fpad));
            if (ImGui::InvisibleButton("##shelf2027.flyout.close", ImVec2(70.0f * s, headH)) ) closeNow = true;
            {
                const ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
                const bool hv = ImGui::IsItemHovered();
                if (hv) dl->AddRectFilled(a, b, theme::u32(theme::buttonHover), 6.0f * s);
                const char* label = tr("Close");
                const ImVec2 ts = ImGui::CalcTextSize(label);
                dl->AddText(ImVec2(a.x + (b.x - a.x - ts.x) * 0.5f, a.y + (b.y - a.y - ts.y) * 0.5f), theme::u32(hv ? theme::textHover : theme::text), label);
            }
            for (int i = 0; i < list.count; ++i) {
                const BrushType bt = *(list.begin() + i);
                ImGui::SetCursorScreenPos(ImVec2(tx + fpad + float(i / frows) * (itemW + gap), fy + fpad + headH + gap + float(i % frows) * (rowH + gap)));
                const std::string iid = "##shelf2027.item." + std::to_string(i);
                const bool released = ImGui::InvisibleButton(iid.c_str(), ImVec2(itemW, rowH));
                const ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
                p27_.itemRects.push_back({a.x, a.y, b.x - a.x, b.y - a.y});
                const bool hv = ImGui::IsItemHovered() || p27_.hoverItem == i;
                const bool isCur = inFamily && brush_ == bt;
                dl->AddRectFilled(a, b, theme::u32(isCur ? theme::toggleOn : hv ? theme::buttonHover : theme::toggleOff, isCur || hv ? 1.0f : 0.5f), 8.0f * s);
                if (isCur) dl->AddRectFilled(ImVec2(a.x, a.y + 8.0f * s), ImVec2(a.x + 3.0f * s, b.y - 8.0f * s), theme::u32(theme::accent), 2.0f * s);
                const float th = rowH - 8.0f * s;
                const ImVec2 p0(a.x + 8.0f * s, a.y + 4.0f * s);
                if (ImTextureID tex = brushThumbnail(int(bt)))
                    dl->AddImageRounded(tex, p0, ImVec2(p0.x + th, p0.y + th), ImVec2(0, 0), ImVec2(1, 1), IM_COL32_WHITE, 6.0f * s);
                else
                    thumbWaiting(dl, ImVec2(p0.x + th * 0.5f, p0.y + th * 0.5f));
                const char* label = tr(brushLabel(bt));
                const ImFont* font = ImGui::GetFont();
                dl->AddText(ImVec2(p0.x + th + 10.0f * s, a.y + (rowH - font->FontSize) * 0.5f), theme::u32(isCur ? theme::textBright : theme::text), label);
                if (const std::string key = actions_.shortcutText(actionIdOf(bt)); !key.empty()) {
                    const ImVec2 ks = ImGui::CalcTextSize(key.c_str());
                    dl->AddText(ImVec2(b.x - 10.0f * s - ks.x, a.y + (rowH - ks.y) * 0.5f), theme::u32(theme::textDim), key.c_str());
                }
                if (released && !p27_.pressDrag) {
                    pickBrush2027(bt);
                    closeNow = true;
                }
            }
        }
        ImGui::End();
        ImGui::PopStyleVar(2);
        if (closeNow) p27_.flyout = -1;
        // A click anywhere outside the flyout and the shelf, or Esc, closes it (the third way is its Close button).
        if (p27_.flyout >= 0 && openedThisFrame < 0) {
            const bool outside = !p27_.flyoutRect.contains(io.MousePos.x, io.MousePos.y) && !p27_.shelf.contains(io.MousePos.x, io.MousePos.y);
            if ((ImGui::IsMouseClicked(ImGuiMouseButton_Left) && outside) || (ImGui::IsKeyPressed(ImGuiKey_Escape) && !ui::TextFieldFocused())) p27_.flyout = -1;
        }
        if (!io.MouseDown[0]) p27_.pressDrag = false;
    }
}

} // namespace sf
