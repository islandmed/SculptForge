// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Strokes on the picture (core/ScreenSculpt.h). On a heavy mesh a stroke moves the picture under the pen, and is laid on the mesh once, when
// the pen lifts, through the stroke's normal undo record. Strokes it doesn't take are drawn as always; the log and the button on the view say why.
#include "app/App.h"
#include "app/AsyncStroke.h"
#include "app/I18n.h"
#include "app/Theme.h"
#include "app/Ui.h"

#include "core/Image.h"
#include "core/MemoryGuard.h"
#include "render/GL.h"

#include <SDL3/SDL.h>
#include <IconsLucide.h>
#include <imgui.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <string>

namespace sf {

namespace {

double msSince(Uint64 t0) { return double(SDL_GetTicksNS() - t0) * 1e-6; }

// A phone or tablet: the system ends an app that takes too much memory, so a stroke is one of these only with room to spare.
// (SF_PICTURE_MOBILE=1: tests)
bool mobile() {
#ifdef __ANDROID__
    return true;
#else
    static const bool on = [] { const char* v = std::getenv("SF_PICTURE_MOBILE"); return v && *v == '1'; }();
    return on;
#endif
}

} // namespace

// Clay on the picture leaves another height drawn slowly than drawn fast on a finely folded model: until that is cured Clay strokes are the
// mesh's (SF_PICTURE_CLAY=1: tests).
constexpr bool kClayOnPicture = false;

// The highest Intensity whose strokes stand as high as the brush on the mesh, ten in one place over leaning folds
// (screen_sculpt_strokes_in_a_row_go_as_far_as_the_brush_on_the_mesh). Stronger ones are the mesh's own.
constexpr float kStrongest = 0.5f;

// Points from which strokes are worked out on the picture.
size_t heavyFrom() {
    static const size_t least = [] { // (SF_SCREEN_FIRST_VERTICES: tests with a smaller mesh)
        const char* v = std::getenv("SF_SCREEN_FIRST_VERTICES");
        return v && *v ? size_t(std::max(1LL, std::atoll(v))) : size_t(2'000'000);
    }();
    return least;
}

bool App::screenFirstOn() const {
#ifdef SF_IOS
    return false;
#else
    static const int env = [] { // (SF_SCREEN_FIRST: 1 and 0 for tests, else the preference)
        const char* v = std::getenv("SF_SCREEN_FIRST");
        return v && (*v == '0' || *v == '1') ? *v - '0' : -1;
    }();
    return env >= 0 ? env == 1 : uiPrefs_.pictureStrokes;
#endif
}

// (On a phone or tablet only with a heavy model: it draws the view into a target of its own, which costs a light one for nothing.)
bool App::pictureViewWanted() const { return screenFirstOn() && (!mobile() || doc_.mesh.vertexCount() >= heavyFrom()); }

// What a stroke may take, reckoned: for each pixel the depths and what moved, here (six values) and on the graphics card (five), with some
// to spare; for each point of the mesh its place, its way and what undo keeps of it, were the stroke to reach them all.
size_t App::pictureMemoryNeeded() const {
    int w = 0, h = 0;
    SDL_GetWindowSizeInPixels(window_, &w, &h);
    return size_t(std::max(w, 1)) * size_t(std::max(h, 1)) * 64 + doc_.mesh.vertexCount() * 48;
}

bool App::pictureMemoryShort() {
    if (!mobile()) return false;
    const size_t free = availableMemoryBytesCached();
    if (free == 0) return false; // (not known)
    if (pictureTimes_.leastFree == 0 || free < pictureTimes_.leastFree) pictureTimes_.leastFree = free;
    const size_t keep = std::max(size_t(512) << 20, totalMemoryBytes() / 12);
    if (free >= pictureMemoryNeeded() + keep) return false;
    pictureFreeMemory();
    return true;
}

// What is kept between strokes only to be quick. (Nothing while the solver thread may be at it.)
void App::pictureFreeMemory() {
    if (!pictureStrokes_.empty() || picture_ || (solver_ && solver_->busy())) return;
    screenFirstRestOver();
    pictureSpare_.reset();
    pictureScratch_ = {};
    screenDepth_ = {};
}

void App::setPictureStrokes(bool on) {
    screenFirstRestOver();
    uiPrefs_.pictureStrokes = on;
    uiPrefs_.pictureCrashed = false;
    pictureWhy_.clear();
    status_ = on ? "New engine on" : "New engine off: strokes work as before";
}

const char* App::screenFirstRefusal() {
    static const bool clay = [] {
        const char* v = std::getenv("SF_PICTURE_CLAY");
        return v && *v ? *v == '1' : kClayOnPicture;
    }();
    // A graphics card in software draws a frame slower than the brush works.
    static const bool software = [] {
        for (const char* test : {"SF_SCREEN_FIRST", "SF_PICTURE_SOFTWARE"}) // (tests on a computer without a graphics card)
            if (const char* v = std::getenv(test); v && *v == '1') return false;
        const char* r = reinterpret_cast<const char*>(gl::GetString(GL_RENDERER));
        const std::string name = r ? r : "";
        for (const char* s : {"llvmpipe", "softpipe", "SwiftShader", "GDI Generic", "Microsoft Basic Render", "Software", "WARP"})
            if (name.find(s) != std::string::npos) return true;
        return name.empty();
    }();
    const Mesh& mesh = doc_.mesh;
    if (mesh.vertexCount() < heavyFrom()) return "a light model";
    if (software || renderer_.pictureFailed()) return "this graphics card";
    if (!strokeSculpt_ || strokePaint_ || strokeMask_ || strokeFaceGroup_) return "painting and masking";
    if (strokeRecipe() || !(strokeBrush_ == BrushType::Standard || (clay && strokeBrush_ == BrushType::Clay))) return "this brush";
    if (std::round(strokeStrength() * 100.0f) > std::round(kStrongest * 100.0f)) return "strong stroke"; // (as the slider shows it; at full pressure: a pen only lowers it)
    if (strokeInvert_) return "carving"; // (on folds it goes deeper than the brush on the mesh does: today's way until that is cured)
    if (strokeType_ != StrokeType::Dots && strokeType_ != StrokeType::LazyMouse) return "this stroke type";
    if (!doc_.brushAlpha.empty() || (alphaPool_ && !alphaPool_->empty()) || rollStroke_ || doc_.stencil.active()) return "an alpha or a stencil";
    if (!accumulate_ || autoMask_.any() || uiPrefs_.connectedOnly || uiPrefs_.viewFalloff || uiPrefs_.contactFacing || uiPrefs_.visibleOnly) return "a brush option";
    if (Sculptor::copies(symmetry_).size() != 1) return "symmetry";
    if (!mesh.layers.empty()) return "layers";
    if (mesh.hasMask()) return "a mask";
    if (mesh.micro || mesh.multires || mesh.hasHidden() || doc_.sculptor.dyntopo.enabled) return "levels, hidden faces or Dynamic";
    if (doc_.sculptor.partBlend || doc_.partCount() != 1) return "more than one Part";
    if (doc_.activePartInfo().transform != glm::mat4(1.0f) || &displayedMesh() != &doc_.mesh) return "a Part that was moved";
    if (pictureMemoryShort()) return "free memory is low";
    if (uiPrefs_.splitView || uiPrefs_.viewResolution != 100 || renderSettings_.litsphere < 0 || renderSettings_.pbr() || renderSettings_.unlit) return "this view or material";
    return nullptr;
}

// On the view while a heavy model is open: the new strokes by name, on or off, a click turns them; and why a stroke went the way it did before.
void App::drawPictureStrokesChip() {
#ifndef SF_IOS
    // (A phone-sized window of a computer has no room for it; a phone or tablet has it with the axes.)
    const bool phone = phoneSizedWindow();
    if (cleanView_ || moreSpace2027() || (phone && !mobile()) || doc_.mesh.vertexCount() < heavyFrom()) return;
    const CanvasRect c = wholeCanvasRect();
    const float s = uiScale_;
    if (mobile()) { // (with the axes: under them on a phone, beside them on a tablet, where the colours are at the foot and the head is under the axes)
        const CanvasRect axis = axisGizmoRect();
        const bool atRight = axis.w > 0.0f && axis.x + axis.w * 0.5f > c.x + c.w * 0.5f;
        const float gap = 8.0f * s;
        glm::vec2 at(atRight ? axis.x + axis.w : axis.x, axis.y + axis.h + gap);
        if (axis.w <= 0.0f) at = {std::max(c.x, safeInsets().l) + gap, std::max(c.y, safeInsets().t) + gap};
        else if (!phone || c.h < 600.0f * s) at = {atRight ? axis.x - gap : axis.x + axis.w + gap, axis.y};
        ImGui::SetNextWindowPos(ImVec2(at.x, at.y), ImGuiCond_Always, ImVec2(atRight ? 1.0f : 0.0f, 0.0f));
    } else ImGui::SetNextWindowPos(ImVec2(c.x + 12.0f * s, c.y + c.h - 12.0f * s), ImGuiCond_Always, ImVec2(0.0f, 1.0f));
    ImGui::SetNextWindowBgAlpha(0.85f);
    constexpr ImGuiWindowFlags kFlags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
                                        ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoFocusOnAppearing;
    if (ImGui::Begin("##picture_strokes", nullptr, kFlags)) {
        const bool on = screenFirstOn();
        if (ImGui::Button((std::string(on ? tr("New engine: on") : tr("New engine: off")) + "##picture_strokes_button").c_str(), ImVec2(0.0f, mobile() ? 44.0f * s : 0.0f)))
            setPictureStrokes(!on);
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip("%s", on ? tr("Click to sculpt the way it was before") : tr("Click to sculpt with the new engine"));
        std::string note;
        if (on && !pictureWhy_.empty()) {
            note = std::string(tr("The last stroke worked as before:")) + " " + tr(pictureWhy_.c_str());
            // (Mirror strokes across X are on in a new install: how to turn them off, with the key as it is set.)
            const std::string key = actions_.shortcutText("transform.symmetry_x");
            if (pictureWhy_ == "symmetry" && symmetry_.x && !key.empty()) note += ". " + std::string(tr("Key that turns it off:")) + " " + key;
        }
        else if (!on && uiPrefs_.pictureCrashed) note = tr("Off since the last session ended without closing");
        if (!note.empty() && mobile()) { // (under the button, on as many lines as it takes)
            ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + 150.0f * s);
            ImGui::TextUnformatted(note.c_str());
            ImGui::PopTextWrapPos();
        } else if (!note.empty()) {
            ImGui::SameLine();
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted(note.c_str());
        }
    }
    ImGui::End();
#endif
}

void App::screenFirstBegin() {
    screenFirst_ = ScreenFirst::Off;
    picture_.reset();
    if (!screenFirstOn()) return;
    screenFirstRestOver();
    renderer_.dropPicture();
    if (const char* why = screenFirstRefusal()) {
        pictureWhy_ = doc_.mesh.vertexCount() < heavyFrom() ? "" : why;
        if (!pictureWhy_.empty()) ++pictureTimes_.before, pictureTimes_.beforeWhy = pictureWhy_;
        SDL_Log("picture stroke: not this one (%s)", why);
        return;
    }
    pictureWhy_.clear();
    if (!uiPrefs_.pictureTrial) { // on disk before the first one: a crash must find it there
        uiPrefs_.pictureTrial = true;
        std::string err;
        if (!uiConfigPath().empty()) saveUiPrefs(err);
    }
    screenFirst_ = ScreenFirst::Waiting;
    pictureTool_ = std::make_shared<const PressTool>(toolNow());
    picture_ = newPictureStroke();
    picture_->begun = true;
    screenFirstWaits_ = 0;
}

bool App::screenFirstReady(bool last) {
    if (screenFirst_ != ScreenFirst::Waiting) return true;
    // The picture must show the mesh as it is now, from here: else the next frame's.
    const Uint64 t0 = SDL_GetTicksNS();
    ScreenSculpt::View v;
    const bool fresh = !doc_.mesh.topologyDirty && doc_.mesh.dirtyBegin >= doc_.mesh.dirtyEnd && !perf_.proxyNow;
    if (!renderer_.pictureReading()) pictureReadNs_ = t0;
    if (fresh && renderer_.holdPicture(partCamera(), screenDepth_, v.width, v.height, v.view, v.proj, last)) {
        const double read = msSince(pictureReadNs_);
        if (picture_->pic.begin(v, screenDepth_, radiusPx_ * float(v.height) / std::max(canvasRect().h, 1.0f), strokeBrush_ == BrushType::Clay)) {
            screenFirst_ = ScreenFirst::Painting;
            screenFirstCamera_ = partCamera();
            if (const char* to = std::getenv("SF_PICTURE_SHOTS"); to && *to) screenFirstShot(to, 0);
            SDL_Log("picture stroke: %d x %d picture read in %.1f ms, ready in %.1f ms", v.width, v.height, read, msSince(pictureReadNs_));
            PictureTimes& p = pictureTimes_;
            p.width = v.width, p.height = v.height;
            p.read = read, p.readWorst = std::max(p.readWorst, read), ++p.reads;
            p.ready = msSince(pictureReadNs_);
            return true;
        }
    }
    // (OpenGL ES: the depths are on their way and the pen's samples wait for them; the app does not. A second is a graphics card that is stuck.)
    if (!last && renderer_.pictureReading() && msSince(pictureReadNs_) < 1000.0) return false;
    if (!last && !renderer_.pictureFailed() && ++screenFirstWaits_ < 5) return false;
    SDL_Log("picture stroke: no picture to paint on, the mesh takes this stroke");
    renderer_.dropPicture();
    screenFirst_ = ScreenFirst::Off;
    picture_.reset();
    pictureWhy_ = renderer_.pictureFailed() ? "this graphics card" : "the view was not ready";
    ++pictureTimes_.before, pictureTimes_.beforeWhy = pictureWhy_;
    asyncStroke_ = asyncStrokeAllowed(); // (on the solver thread, as beginStroke would have had it: no recipe and no alpha here)
    return true;
}

bool App::screenFirstDab(float x, float y, float pressure) {
    const DabSettings st = dabSettings();
    if (pressure < 0.0f) pressure = strokePressure();
    pressure = st.pressureCurve.apply(pressure);
    const CanvasRect c = canvasRect();
    const float scale = c.h > 0.0f ? picture_->pic.height() / c.h : 1.0f; // (the window's points to pixels)
    ScreenSculpt::Dab d;
    d.x = (x - c.x) * scale;
    d.y = (c.h - (y - c.y)) * scale;
    d.radius = st.radiusPx * scale * (st.pressureSize ? std::max(pressure, 0.05f) : 1.0f);
    d.strength = std::min(st.strength, kStrongest) * (st.pressureStrength ? pressure : 1.0f); // (turned up in mid-stroke: up to the limit)
    d.focal = st.focal;
    d.clay = st.brush == BrushType::Clay;
    d.invert = st.invert;
    // Dabs lie closer here than on the mesh: each does the part of a whole dab that its way is of the usual spacing.
    if (picture_->pic.dabs() > 0)
        if (const float way = glm::distance(glm::vec2(x, y), lastDabScreen_); way > 0.01f) d.share = std::clamp(way / dabSpacingPx(st.radiusPx, 0.15f), 0.004f, 1.0f);
    lastDabScreen_ = glm::vec2(x, y);
    const Uint64 t0 = SDL_GetTicksNS();
    const bool hit = picture_->pic.dab(d);
    picture_->dabMs += msSince(t0);
    return hit;
}

// A dab costs little on the picture and each takes its share, so they lie closer than on the mesh; and closer still under a slow pen, one about
// every 8 ms: at a fixed step the picture would stand and wait until a slow pen has covered it (a big brush's 6 pixels: 70 ms).
float App::screenFirstSpacing(float x, float y, float usual) {
    const Uint64 now = pointerEventNs_ ? pointerEventNs_ : SDL_GetTicksNS();
    const float way = glm::distance(glm::vec2(x, y), glm::vec2(lastX_, lastY_));
    if (picture_->pic.dabs() <= 1 || pictureSampleNs_ == 0) pictureSpeed_ = pictureWay_ = 0.0f, pictureSampleNs_ = now;
    pictureWay_ += way; // (samples of one instant count together)
    if (now > pictureSampleNs_) {
        const float ms = float(double(now - pictureSampleNs_) * 1e-6), speed = std::exchange(pictureWay_, 0.0f) / std::max(ms, 0.5f);
        pictureSpeed_ += (speed - pictureSpeed_) * std::min(ms / 16.0f, 1.0f); // (over about a frame's time: single samples jump)
        pictureSampleNs_ = now;
    }
    return std::clamp(pictureSpeed_ * 8.0f, 1.0f, std::max(usual * 0.2f, 1.0f));
}

void App::screenFirstShow() {
    if (pictureRest_ && (SDL_GetTicksNS() >= pictureRestEnd_ || doc_.undo.undoCount() != pictureRestUndo_ || doc_.mesh.topologyDirty || doc_.mesh.dirtyBegin < doc_.mesh.dirtyEnd || !renderer_.pictureStands()))
        screenFirstRestOver();
    if (screenFirst_ != ScreenFirst::Painting) return;
    if (partCamera().view() != screenFirstCamera_.view() || partCamera().projection() != screenFirstCamera_.projection()) { // (the view moved under the pen: the stroke ends there)
        const Camera now = camera_;
        camera_ = screenFirstCamera_;
        if (screenFirstRelease()) drag_ = Drag::None;
        camera_ = now;
        return;
    }
    const ScreenSculpt::Rect r = picture_->pic.takeChanged();
    if (!r.empty()) { // how long from one frame that shows something new to the next, while the pen moves
        const Uint64 at = SDL_GetTicksNS();
        if (pictureShownNs_) picture_->frames.push_back(float(double(at - pictureShownNs_) * 1e-6));
        pictureShownNs_ = at;
    } else pictureShownNs_ = 0;
    renderer_.setPictureMoved(picture_->pic.moved().data(), r.x0, r.y0, r.x1, r.y1, picture_->pic.pixelsPerDepth(), picture_->pic.orthographic());
}

void App::screenFirstShot(const char* prefix, int which) { // 0 before, 1 as the pen left it, 2 the mesh, 3 turned
    int w = 0, h = 0;
    SDL_GetWindowSizeInPixels(window_, &w, &h);
    if (which < 2) drawSceneViews(w, h, perf_.samplesUsed);
    const Renderer::Viewport v = canvasViewport(w, h);
    Image img;
    img.width = v.w > 0 ? v.w : w;
    img.height = v.h > 0 ? v.h : h;
    img.rgba.resize(size_t(img.width) * size_t(img.height) * 4);
    gl::ReadPixels(v.w > 0 ? v.x : 0, v.w > 0 ? v.y : 0, img.width, img.height, GL_RGBA, GL_UNSIGNED_BYTE, img.rgba.data());
    const std::ptrdiff_t row = std::ptrdiff_t(img.width) * 4;
    for (int y = 0; y < img.height / 2; ++y) std::swap_ranges(img.rgba.begin() + y * row, img.rgba.begin() + (y + 1) * row, img.rgba.begin() + (img.height - 1 - y) * row);
    static int n = -1;
    static const char* const kNames[] = {"-before.png", "-picture.png", "-mesh.png", "-turned.png", "-ahead.png", "-caught-up.png", "-view.png"};
    if (which == 0 || which == 6) ++n;
    std::string error;
    img.savePng(std::string(prefix) + "-" + std::to_string(n) + kNames[which], error);
}

std::unique_ptr<App::PictureStroke> App::newPictureStroke() {
    std::unique_ptr<PictureStroke> p = pictureSpare_ ? std::move(pictureSpare_) : std::make_unique<PictureStroke>();
    p->label = brushLabel(strokeBrush_);
    p->begun = p->laid = false;
    p->dabMs = 0.0, p->lift = 0;
    p->frames.clear();
    pictureShownNs_ = 0;
    return p;
}

bool App::screenFirstRelease() {
    drainStrokeDabs(0.0);
    if (screenFirst_ != ScreenFirst::Painting) return false;
    screenFirstShow();
    if (const char* to = std::getenv("SF_PICTURE_SHOTS"); to && *to) { // the picture as the pen left it, beside the mesh's next frame
        screenFirstShot(to, 1);
        screenFirstShots_ = 1;
    }
    picture_->lift = SDL_GetTicksNS();
    pictureStrokes_.push_back(std::move(picture_));
    screenFirst_ = ScreenFirst::Off;
    asyncStroke_ = strokeFinishing_ = true; // (the solver thread writes it onto the mesh, as a predictive stroke's end work: pumpStroke)
    strokeEndWorkMs_ = 0.0;
    strokeFinalizeCount_ = 0;
    return true;
}

void App::screenFirstLay(PictureStroke& p) {
    const Uint64 t0 = SDL_GetTicksNS();
    std::vector<uint32_t> points;
    std::vector<glm::vec3> moves;
    p.pic.lay(doc_.mesh, pictureScratch_, points, moves);
    const double laid = msSince(t0);
    doc_.sculptor.moveVertices(doc_.mesh, doc_.bvh, points, moves);
    SDL_Log("picture stroke: %zu dabs (%.2f ms each) on %zu points in %.1f ms: laid %.1f (%s), moved with normals and tree %.1f", p.pic.dabs(),
            p.pic.dabs() ? p.dabMs / double(p.pic.dabs()) : 0.0, points.size(), msSince(t0), laid, p.pic.layLog().c_str(), msSince(t0) - laid);
    p.laid = true;
    p.layMs = msSince(t0), p.points = points.size();
}

void App::notePictureStroke(PictureStroke& p) {
    PictureTimes& t = pictureTimes_;
    ++t.strokes;
    t.dabs = p.pic.dabs(), t.points = p.points;
    t.dab = p.pic.dabs() ? p.dabMs / double(p.pic.dabs()) : 0.0;
    t.lay = p.layMs, t.lift = msSince(p.lift);
    t.liftWorst = std::max(t.liftWorst, t.lift);
    if (!p.frames.empty()) {
        std::sort(p.frames.begin(), p.frames.end());
        t.frame = p.frames[p.frames.size() / 2], t.frameWorst = p.frames.back();
    }
}

// Preferences > Performance > Troubleshooting details: what a device we can't measure ourselves tells about these strokes. English, for a bug report.
std::string App::pictureReport() const {
    const PictureTimes& t = pictureTimes_;
    const auto name = [](GLenum what) {
        const char* v = reinterpret_cast<const char*>(gl::GetString(what));
        return std::string(v ? v : "?");
    };
    const auto mb = [](size_t bytes) { return std::to_string(bytes >> 20) + " MB"; };
    char line[256];
    std::string out = std::string("New engine: ") + (!screenFirstOn() ? "off" : renderer_.pictureFailed() ? "on, but this graphics card can't" : "on");
    out += "\nGraphics: " + name(GL_RENDERER) + ", " + name(GL_VERSION);
    out += "\nModel: " + std::to_string(doc_.mesh.vertexCount()) + " points";
    out += "\nStrokes with it: " + std::to_string(t.strokes) + ", as before on a heavy model: " + std::to_string(t.before);
    if (!t.beforeWhy.empty()) out += " (last: " + t.beforeWhy + ")";
    if (t.reads > 0) {
        std::snprintf(line, sizeof line, "\nView read: %d x %d in %.1f ms, slowest %.1f; ready after %.1f ms", t.width, t.height, t.read, t.readWorst, t.ready);
        out += line;
    }
    if (t.strokes > 0) {
        std::snprintf(line, sizeof line, "\nLast stroke: %zu dabs, %.2f ms each; a new picture every %.1f ms, slowest %.1f", t.dabs, t.dab, t.frame, t.frameWorst);
        out += line;
        std::snprintf(line, sizeof line, "\nOnto the model: %zu points in %.0f ms; %.0f ms after the lift, slowest %.0f", t.points, t.lay, t.lift, t.liftWorst);
        out += line;
    }
    const size_t free = availableMemoryBytesCached(), total = totalMemoryBytes();
    out += "\nMemory: " + (free ? mb(free) : std::string("?")) + " free of " + (total ? mb(total) : std::string("?"));
    if (t.leastFree) out += ", least at a stroke " + mb(t.leastFree);
    out += "; a stroke may need " + mb(pictureMemoryNeeded());
    return out;
}

void App::drawPictureReport() {
    if (!ImGui::TreeNodeEx(tr("Troubleshooting details##picture_diag"), ImGuiTreeNodeFlags_SpanAvailWidth)) return;
    const std::string report = pictureReport();
    ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetColorU32(ImGuiCol_TextDisabled));
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextUnformatted(report.c_str());
    ImGui::PopTextWrapPos();
    ImGui::PopStyleColor();
    if (ImGui::SmallButton(tr(ICON_LC_COPY "  Copy details##picture_diag"))) SDL_SetClipboardText(report.c_str());
    ImGui::TreePop();
}

void App::screenFirstStart() {
    PictureStroke& p = *pictureStrokes_.front();
    if (!p.begun) p.begun = doc_.sculptor.beginStroke(doc_.mesh, p.label, doc_.activeLayer);
    if (!solver_) solver_ = std::make_unique<StrokeSolver>(*this);
    solver_->picture = &p;
    startStrokeEndWork();
}

void App::screenFirstPump() {
    if (solver_ && solver_->busy()) return;
    if (solver_ && solver_->done) commitSolverBatch();
    if (pictureStrokes_.front()->laid) screenFirstDone();
    if (!pictureStrokes_.empty()) screenFirstStart();
}

void App::screenFirstDone() {
    const bool waits = firstDabPending_; // (the next stroke's pen, down but not pressing yet)
    finishStrokeNow();
    firstDabPending_ = waits;
    std::unique_ptr<PictureStroke> p = std::move(pictureStrokes_.front());
    pictureStrokes_.pop_front();
    SDL_Log("picture stroke: on the mesh and with the renderer %.1f ms after the lift, %zu more waiting, undo steps %zu", msSince(p->lift), pictureStrokes_.size(), doc_.undo.undoCount());
    notePictureStroke(*p);
    pictureSpare_ = std::move(p); // (cleared by its next begin)
    if (!pictureStrokes_.empty()) {
        asyncStroke_ = strokeFinishing_ = true;
        return;
    }
    if (picture_) { // the one being painted is next: its undo record from here on, as any stroke's
        if (!picture_->begun) picture_->begun = doc_.sculptor.beginStroke(doc_.mesh, picture_->label, doc_.activeLayer);
        return;
    }
    drainNextFrame_ = !drainQueue_.empty(); // what a shortcut asked for meanwhile, in order, next frame
    // The picture stands a little longer (it shows what the mesh now has): the next stroke begins on it, and the whole scene's redraw, the
    // slowest frame there is on a heavy mesh, falls into a pause. Anything but the next stroke ends it (screenFirstRestOver).
    constexpr double kRest = 0.8; // seconds
    if (drainNextFrame_ || !renderer_.pictureStands() || std::getenv("SF_PICTURE_SHOTS")) return renderer_.dropPicture();
    pictureRest_ = std::exchange(pictureSpare_, nullptr);
    pictureRestEnd_ = SDL_GetTicksNS() + Uint64(kRest * 1e9);
    pictureRestUndo_ = doc_.undo.undoCount();
    redrawIn(kRest);
}

void App::screenFirstRestOver() {
    if (!pictureRest_) return;
    pictureSpare_ = std::move(pictureRest_);
    renderer_.dropPicture();
    redrawIn(0.0);
}

bool App::screenFirstFlush() {
    if (asyncStroke_ && !pictureStrokes_.empty()) solverWait();
    if (screenFirst_ != ScreenFirst::Off) screenFirstRelease();
    if (pictureStrokes_.empty()) return false;
    while (!pictureStrokes_.empty()) {
        PictureStroke& p = *pictureStrokes_.front();
        if (!p.begun) p.begun = doc_.sculptor.beginStroke(doc_.mesh, p.label, doc_.activeLayer);
        if (!p.laid) screenFirstLay(p);
        screenFirstDone();
    }
    return true;
}

// The strokes before are still being laid and the solver thread owns the mesh: a plain press on the picture begins the next stroke
// on it, and a drag that moves the camera moves it at once. Neither looks at the mesh. Any other press waits (App::onMouseDown).
bool App::screenFirstPressNow(float x, float y, Uint8 button) {
    const bool rest = pictureStrokes_.empty(); // (every stroke is on the mesh, the picture still stands: only the next stroke is taken here)
    if ((rest && (!pictureRest_ || button != SDL_BUTTON_LEFT)) || holdingPointer_ || !drainQueue_.empty() || drag_ != Drag::None || picture_) return false;
    if (previewLod_ >= 0 || uiPrefs_.splitView || flying_ || spaceHeld_ || erasing() || eyedropperArmed_ || penNavButton_) return false;
    if (!pictureTool_ || !toolNow().same(*pictureTool_)) return false;
    const SDL_Keymod keys = SDL_Keymod((SDL_GetModState() | keyMods() | inputMods()) & (SDL_KMOD_SHIFT | SDL_KMOD_CTRL | SDL_KMOD_ALT | SDL_KMOD_GUI));
    const bool alt = (keys & SDL_KMOD_ALT) != 0, plain = keys == SDL_KMOD_NONE;
    if (!plain && (keys & ~SDL_KMOD_ALT)) return false;
    if (button == SDL_BUTTON_MIDDLE && alt) return false; // (a click centres the view on the surface)
    if (button == SDL_BUTTON_RIGHT && viewFigureOn() && glm::length(glm::vec2(x, y) - viewFigureCentre()) <= viewFigureRadius()) return false; // (its menu)
    const auto down = [&] {
        cancelCameraMove();
        mouseX_ = x, mouseY_ = y;
        dragFromPen_ = lastInputPen_;
        pointerDragMoved_ = false;
        centreClick_.pending = zsMenu_.armed = figMenu_.armed = false;
        rightClick_.down = button == SDL_BUTTON_RIGHT;
        rightClick_.pending = rightClick_.down && plain && uiPrefs_.rightClickQuickMenu;
        rightClick_.x = x, rightClick_.y = y;
        rightClick_.dx = rightClick_.dy = 0.0f;
    };
    if (const int move = navMoveForPress(button); move >= 0) {
        down();
        drag_ = move == 0 ? Drag::Orbit : move == 1 ? Drag::Pan : Drag::Zoom;
        rightClick_.pending = false;
        return true;
    }
    if (mayaStyle() && alt) return down(), mayaNavigationDown(button);
    if (button == SDL_BUTTON_RIGHT || button == SDL_BUTTON_MIDDLE) {
        down();
        if (blenderStyle()) return blenderNavigationDown(button);
        drag_ = button == SDL_BUTTON_MIDDLE || alt ? Drag::Pan : Drag::Orbit;
        panFromAlt_ = alt;
        return true;
    }
    if (button != SDL_BUTTON_LEFT || (alt && blenderStyle())) return false;
    if (touchOrbitPress_) {
        down();
        drag_ = Drag::Orbit;
        return true;
    }
    if (cornerGizmoMouseDown(x, y)) return true;
    const Camera& cam = partCamera();
    if (cam.view() != screenFirstCamera_.view() || cam.projection() != screenFirstCamera_.projection() || !renderer_.pictureStands()) return false;
    const CanvasRect c = canvasRect();
    const PictureStroke& before = rest ? *pictureRest_ : *pictureStrokes_.back();
    const ScreenSculpt& last = before.pic;
    const float scale = c.h > 0.0f ? last.height() / c.h : 1.0f;
    if (!last.shows((x - c.x) * scale, (c.h - (y - c.y)) * scale)) {
        if (uiPrefs_.airStrokes || rest) return false;
        down();
        drag_ = alt ? Drag::Pan : Drag::Orbit; // (dragging on empty space navigates)
        panFromAlt_ = alt;
        rollPending_ = false;
        return true;
    }
    // Strokes waiting: each keeps its picture, up to six values a pixel; no more than half a gigabyte of them, on a phone or tablet 192 MB.
    const size_t most = std::clamp<size_t>((size_t(mobile() ? 192 : 512) << 20) / std::max<size_t>(last.pixels() * 24, 1), mobile() ? 1 : 2, 12);
    if (pictureStrokes_.size() >= most || uiPrefs_.remeshAfterStroke) return false;
    syncBrushSettings(); // (a brush picked since the last frame: with its own size)
    // What beginStroke sets for a stroke that can be one of these, without the mesh.
    strokeBrush_ = activeBrush();
    strokeSlot_ = heldSlot();
    strokePaint_ = strokeBrush_ != BrushType::Smooth && (paintMode_ || paintRgb_);
    strokeColourSmooth_ = false;
    strokeSculpt_ = !(strokePaint_ && paintMode_);
    rollStroke_ = alphaOptions_.roll;
    strokeInvert_ = invertToggle_ != alt; // (before the question below: carving isn't one of these)
    if (screenFirstRefusal()) return false;
    down();
    straight_ = {};
    strokeAlongNormal_ = strokeAltSmooth_ = precisionActive_ = false;
    precision_.reset(glm::vec2(x, y));
    dabAccuracy_ = {};
    steadyCursor_ = grabScreen_ = glm::vec2(x, y);
    grabScreenOffset_ = glm::vec2(0.0f);
    {
        const auto it = brushCurves_.find(pressureCurveKey(strokeBrush_, nullptr));
        strokeCurve_ = it == brushCurves_.end() ? PressurePoints() : it->second;
    }
    discordStrokeAt_ = double(SDL_GetTicksNS()) * 1e-9;
    haveLastDab_ = false;
    lastX_ = x, lastY_ = y;
    strokePath_.reset(x, y);
    dabQueue_.clear();
    queuedViews_.clear();
    pointerLatest_ = glm::vec2(x, y);
    pointerLatestAt_ = pointerEventSeconds();
    penPredictor_.reset(pointerLatest_, pointerLatestAt_);
    lazyMouse_.reset(glm::vec2(x, y));
    const Uint64 t0 = SDL_GetTicksNS();
    picture_ = newPictureStroke();
    picture_->pic.beginOn(last, radiusPx_ * scale, strokeBrush_ == BrushType::Clay);
    screenFirst_ = ScreenFirst::Painting;
    drag_ = Drag::Stroke;
    const Uint64 lift = before.lift;
    if (rest) {
        picture_->begun = doc_.sculptor.beginStroke(doc_.mesh, picture_->label, doc_.activeLayer);
        asyncStroke_ = false;
        pictureSpare_ = std::move(pictureRest_);
    }
    firstDab(x, y);
    SDL_Log("picture stroke: the next one, %.1f ms after the last lift, ready in %.1f ms, %zu before it not on the mesh yet", msSince(lift), msSince(t0), pictureStrokes_.size());
    return true;
}

bool App::screenFirstPress(float x, float y, Uint8 button) {
    if (pictureStrokes_.empty() && !pictureRest_) return false;
    const bool taken = screenFirstPressNow(x, y, button);
    static const bool log = std::getenv("SF_STROKE_LOG") != nullptr;
    if (log)
        SDL_Log("press: button %d at %.0f, %.0f while %zu strokes are being laid: %s (drag %d, tool %d, picture %d, held %d, queued %zu)", int(button), double(x), double(y), pictureStrokes_.size(),
                !taken ? "waits" : drag_ == Drag::Stroke ? "a stroke" : "the camera", int(drag_), pictureTool_ && toolNow().same(*pictureTool_) ? 1 : 0, renderer_.pictureStands() ? 1 : 0, holdingPointer_ ? 1 : 0, drainQueue_.size());
    if (!taken && pictureStrokes_.empty()) screenFirstRestOver();
    return taken;
}

} // namespace sf
