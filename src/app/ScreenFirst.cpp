// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Strokes on the picture (core/ScreenSculpt.h). On a heavy mesh a stroke moves the picture under the pen, and is laid on the mesh once, when
// the pen lifts, through the stroke's normal undo record. Strokes it doesn't take are drawn as always; the log and the button on the view say why.
#include "app/App.h"
#include "app/PictureRest.h"
#include "core/FrameSpans.h"
#include "app/AsyncStroke.h"
#include "app/I18n.h"
#include "app/Theme.h"
#include "app/Ui.h"

#include "core/Image.h"
#include "render/GL.h"

#include <cstring>
#include <tuple>
#include <SDL3/SDL.h>
#include <imgui.h>

#include <algorithm>
#include <cstdlib>
#include <string>

namespace sf {

namespace {

double msSince(Uint64 t0) { return double(SDL_GetTicksNS() - t0) * 1e-6; }

} // namespace

// Points from which strokes are worked out on the picture.
size_t heavyFrom() {
    static const size_t least = [] { // (SF_SCREEN_FIRST_VERTICES: tests with a smaller mesh)
        const char* v = std::getenv("SF_SCREEN_FIRST_VERTICES");
        return v && *v ? size_t(std::max(1LL, std::atoll(v))) : size_t(2'000'000);
    }();
    return least;
}

// One of how many points of the mesh goes along with a stroke: about a million in all.
static size_t groundEach(const Mesh& mesh) {
    size_t each = 1;
    while (mesh.vertexCount() / each > (size_t(1) << 20)) each *= 2;
    return each;
}

bool App::screenFirstOn() const {
#if defined(SF_IOS) || defined(__ANDROID__)
    return false;
#else
    static const int env = [] { // (SF_SCREEN_FIRST: 1 and 0 for tests, else the preference)
        const char* v = std::getenv("SF_SCREEN_FIRST");
        return v && (*v == '0' || *v == '1') ? *v - '0' : -1;
    }();
    return env >= 0 ? env == 1 : uiPrefs_.pictureStrokes;
#endif
}

void App::setPictureStrokes(bool on) {
    screenFirstRestOver();
    uiPrefs_.pictureStrokes = on;
    uiPrefs_.pictureCrashed = false;
    pictureWhy_.clear();
    status_ = on ? "New engine on" : "New engine off: strokes work as before";
}

const char* App::screenFirstRefusal(bool anyBrush) {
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
    if (!anyBrush) {
        if (!strokeSculpt_ || strokePaint_ || strokeMask_ || strokeFaceGroup_) return "painting and masking";
        if (strokeRecipe() || !(strokeBrush_ == BrushType::Standard || strokeBrush_ == BrushType::Clay)) return "this brush";
        if (strokeType_ != StrokeType::Dots && strokeType_ != StrokeType::LazyMouse) return "this stroke type";
        if (!doc_.brushAlpha.empty() || (alphaPool_ && !alphaPool_->empty()) || rollStroke_ || doc_.stencil.active()) return "an alpha or a stencil";
        if (!accumulate_ || autoMask_.any() || uiPrefs_.connectedOnly || uiPrefs_.viewFalloff || uiPrefs_.contactFacing || uiPrefs_.visibleOnly) return "a brush option";
    }
    if (Sculptor::copies(symmetry_).size() != 1) return "symmetry";
    if (!mesh.layers.empty()) return "layers";
    if (mesh.hasMask()) return "a mask";
    if (mesh.micro || mesh.hasHidden() || doc_.sculptor.dyntopo.enabled) return "Micro, hidden faces or Dynamic";
    if (doc_.sculptor.partBlend) return "more than one Part"; // (Blend across Parts, set for Smooth only)
    if (const char* why = screenFirstPlaceRefusal()) return why; // (ScreenFirstParts.cpp)
    if (renderSettings_.xray || doc_.activePartInfo().glass.active()) return "a see-through Part";
    return nullptr;
}

// On the view while a heavy model is open: the new strokes by name, on or off, a click turns them; and why a stroke went the way it did before.
void App::drawPictureStrokesChip() {
#if !defined(SF_IOS) && !defined(__ANDROID__)
    if (cleanView_ || moreSpace2027() || phoneSizedWindow() || doc_.mesh.vertexCount() < heavyFrom()) return;
    const CanvasRect c = wholeCanvasRect();
    const float s = uiScale_;
    ImGui::SetNextWindowPos(ImVec2(c.x + 12.0f * s, c.y + c.h - 12.0f * s), ImGuiCond_Always, ImVec2(0.0f, 1.0f));
    ImGui::SetNextWindowBgAlpha(0.85f);
    constexpr ImGuiWindowFlags kFlags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
                                        ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoFocusOnAppearing;
    if (ImGui::Begin("##picture_strokes", nullptr, kFlags)) {
        const bool on = screenFirstOn();
        if (ImGui::Button((std::string(on ? tr("New engine: on") : tr("New engine: off")) + "##picture_strokes_button").c_str())) setPictureStrokes(!on);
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
        if (!note.empty()) {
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
    waitingSamples_.clear();
    picture_.reset();
    if (!screenFirstOn()) return;
    screenFirstRestOver();
    renderer_.dropPicture();
    if (const char* why = screenFirstRefusal()) {
        pictureWhy_ = doc_.mesh.vertexCount() < heavyFrom() ? "" : why;
        SDL_Log("picture stroke: not this one (%s)", why);
        return;
    }
    pictureWhy_.clear();
    afterLiftFinish();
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
    // The card moves the picture by the dabs (SF_PICTURE_CARD=0: the processor, pixel by pixel, as before).
    static const bool card = [] { const char* s = std::getenv("SF_PICTURE_CARD"); return !s || *s != '0'; }();
    if (fresh && screenFirstHold(v, card)) {
        const double read = msSince(t0);
        if (picture_->pic.begin(v, screenDepth_)) {
            pictureByCard_ = card && renderer_.pictureByDabs(v.view, v.proj);
            if (pictureByCard_ || !renderer_.pictureOnlyByDabs()) { // (else the stroke would not show: the mesh takes it)
                if (pictureByCard_) picture_->pic.roam();
                pictureView_ = v;
                screenFirstGround();
                screenFirst_ = ScreenFirst::Painting;
                screenFirstCamera_ = camera_, screenFirstPlace_ = doc_.activePartInfo().transform, screenFirstPart_ = doc_.activePartInfo().id;
                if (const char* to = std::getenv("SF_PICTURE_SHOTS"); to && *to) screenFirstShot(to, 0);
                if (std::getenv("SF_PICTURE_CAST")) { // (is the mesh, asked pixel by pixel, where the card drew it?)
                    const Uint64 t1 = SDL_GetTicksNS();
                    ScreenSculpt cast;
                    cast.begin(v, ScreenSculpt::castDepth(v, {0, 0, v.width, v.height}, screenFirstCast()));
                    const double ms = msSince(t1);
                    const ScreenSculpt::Apart by = picture_->pic.apart(cast);
                    SDL_Log("picture stroke: the mesh cast beside the picture drawn: %.4f px of depth at most, %zu of %zu pixels over 1 px, %zu shown in one only, %.1f ms", double(by.most), by.over, by.pixels, by.oneOnly, ms);
                }
                SDL_Log("picture stroke: %d x %d picture read in %.1f ms, ready in %.1f ms, moved by the %s", v.width, v.height, read, msSince(t0), pictureByCard_ ? "card" : "processor");
                return true;
            }
        }
    }
    if (!last && !renderer_.pictureFailed() && ++screenFirstWaits_ < 5) return false;
    SDL_Log("picture stroke: no picture to paint on, the mesh takes this stroke");
    renderer_.dropPicture();
    screenFirst_ = ScreenFirst::Off;
    picture_.reset();
    pictureWhy_ = renderer_.pictureFailed() ? "this graphics card" : "the view was not ready";
    asyncStroke_ = asyncStrokeAllowed(); // (on the solver thread, as beginStroke would have had it: no recipe and no alpha here)
    return true;
}

// The brush at a place of the window, for the picture. As small as the pen can make it, near enough: its points must do for that too.
ScreenSculpt::Dab App::screenFirstBrush(const ScreenSculpt& pic, float x, float y) {
    const DabSettings st = dabSettings();
    const CanvasRect c = canvasRect();
    const float scale = c.h > 0.0f ? pic.height() / c.h : 1.0f;
    ScreenSculpt::Dab d;
    d.x = (x - c.x) * scale, d.y = (c.h - (y - c.y)) * scale, d.radius = st.radiusPx * scale * (st.pressureSize ? 0.3f : 1.0f), d.brush = st.brush;
    return d;
}

// The view, the canvas and the brush the dabs of a stroke on this picture are picked with, as dabAt has them.
PicturePickFrom App::screenFirstPickFrom(const ScreenSculpt& pic) const {
    const DabSettings st = dabSettings();
    const CanvasRect c = canvasRect();
    PicturePickFrom f;
    f.pick.camera = partCamera(), f.pick.canvas = glm::vec4(c.x, c.y, c.w, c.h), f.pick.worldRadius = st.worldRadius, f.pick.culling = st.backfaceCulling;
    f.scale = c.h > 0.0f ? pic.height() / c.h : 1.0f;
    f.filter = pickSmoother_, f.filter.reset();
    return f;
}

// The points of the mesh that go along with the strokes on this picture: about a million, and as many again round a brush too small for those.
void App::screenFirstGround() {
    const Uint64 t0 = SDL_GetTicksNS();
    picture_->press = {groundEach(doc_.mesh), screenFirstBrush(picture_->pic, lastX_, lastY_), {}, false, {}, {}, {}, {}, {}};
    const size_t before = pictureTaken_.holds(doc_.mesh, picture_->press.each) ? pictureTaken_.who.size() : 0;
    // Not one with marks still waiting for the renderer: a change under the pen couldn't be told from them. That stroke is done again instead.
    const bool quiet = pictureStrokes_.empty() && !(solver_ && solver_->busy()) && !doc_.mesh.dirty() && doc_.mesh.changeStamp != 0;
    // Covered faces of another shell are out of the dabs' planes here and of their moves at the lay (ScreenSculptCover.h).
    picture_->covered.reset();
    picture_->points = std::make_shared<PicturePoints>();
    if (const std::shared_ptr<const Shells> shells = doc_.sculptor.pressShells(doc_.mesh)) {
        const auto depth = std::make_shared<const std::vector<float>>(screenDepth_);
        const ScreenSculpt::Dab& at = *picture_->press.brush;
        const float brush = brushInMesh(pictureView_, *depth, at.x, at.y, at.radius);
        picture_->covered = std::make_shared<const CoveredShells>(doc_.mesh, doc_.bvh, pictureView_, depth, shells, brush);
        // (a mask and hidden faces join here: PictureWeights::of)
        // Point by point as the brush comes to them, where the mesh stands still till the lift. Else nothing is asked: that stroke is done again, and asks then.
        if (quiet)
            picture_->press.atReach = ScreenSculpt::askedOnce([c = picture_->covered](uint32_t v) { return (*c)(v) ? PictureWeights::kCovered : 1.0f; }, doc_.mesh.vertexCount());
    }
    // (A new picture: nothing is being laid, so the mesh can be asked, until this stroke's own laying begins.)
    picture_->from = screenFirstPickFrom(picture_->pic);
    if (quiet)
        picture_->pic.pickWith(std::make_shared<PicturePick>(picture_->from, doc_.mesh, doc_.bvh, picture_->press.weight, picture_->press.atReach));
    else
        picture_->pic.doubt();
    picture_->pic.ground(doc_.mesh, picture_->press, &pictureTaken_);
    pictureTakenAll_ = false;
    SDL_Log("picture stroke: %zu points of the model go along, taken in %.1f ms (%zu read before the press; by %.1f ms all over, %.1f denser ones, %.1f of no triangle, %.1f end)", picture_->pic.groundPoints(), msSince(t0), before,
            double(picture_->pic.groundMs()[0]), double(picture_->pic.groundMs()[1]), double(picture_->pic.groundMs()[2]), double(picture_->pic.groundMs()[3]));
    static const bool log = std::getenv("SF_STROKE_LOG") != nullptr;
    const float* m = picture_->pic.denserMs();
    if (log)
        SDL_Log("picture stroke: denser ones by piece: enough of them? %.1f ms, counted %.1f, walked %.1f, listed %.1f, outside %.1f, room %.1f, filled %.1f", double(m[0]), double(m[1]), double(m[2]), double(m[3]), double(m[4]),
                double(m[5]), double(m[6]));
}

void App::screenFirstForget() {
    static const double keep = [] { const char* v = std::getenv("SF_PICTURE_KEEP_S"); return v && *v ? std::max(std::atof(v), 0.0) : 20.0; }(); // (tests: less)
    if (screenFirst_ != ScreenFirst::Off || picture_ || pictureRest_ || !pictureStrokes_.empty() || !pictureOnMesh_.empty() || renderer_.pictureStands() || renderer_.pictureBytes() == 0) {
        pictureGoneAt_ = 0.0;
        return;
    }
    const double now = double(SDL_GetTicksNS()) * 1e-9;
    if (pictureGoneAt_ == 0.0) pictureGoneAt_ = now;
    if (const double left = pictureGoneAt_ + keep - now; left > 0.0 && screenFirstOn()) return redrawIn(left + 0.01);
    SDL_Log("picture stroke: no picture for %.0f s, %.0f MB of the card's memory given back", now - pictureGoneAt_, double(renderer_.pictureBytes()) * 1e-6);
    renderer_.forgetPicture();
    pictureSpare_.reset(), screenDepth_ = {}, pictureGoneAt_ = 0.0;
}

void App::screenFirstGather() {
    const Mesh& mesh = doc_.mesh;
    if (!screenFirstOn() || mesh.vertexCount() < heavyFrom()) {
        if (pictureTaken_.each) pictureTaken_ = {};
        pictureTakenAll_ = false;
        return;
    }
    // (While strokes are laid the mesh is the solver thread's: not even a look at its marks. While their picture stands the next stroke goes on from it and
    // needs none, and the frames have the last one's work.)
    if (screenFirst_ != ScreenFirst::Off || picture_ || pictureRest_ || !pictureStrokes_.empty() || (solver_ && solver_->busy()) || drag_ != Drag::None || strokeDraining() || doc_.sculptor.strokeActive()) return;
    if (!pictureTaken_.holds(mesh, groundEach(mesh))) {
        pictureTaken_ = {}, pictureTakenAll_ = false;
        if (mesh.dirty() || mesh.changeStamp == 0 || mesh.normals.size() != mesh.vertexCount()) return; // (not with the renderer yet)
    }
    // (Whatever the brush: what a stroke is made of is set at its press, so after a Smooth it is still the Smooth's.)
    if (pictureTakenAll_ || paintMode_ || screenFirstRefusal(true)) return;
    if (pictureTaken_.each == 0) pictureTaken_.start(mesh, groundEach(mesh));
    pictureTakenAll_ = pictureTaken_.take(mesh, size_t(1) << 17); // (some 2 ms)
    if (!pictureTakenAll_) redrawIn(0.0);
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
    d.full = st.radiusPx * scale;
    d.strength = st.strength * (st.pressureStrength ? pressure : 1.0f);
    d.focal = st.focal;
    d.brush = st.brush;
    d.invert = st.invert;
    d.share = glm::distance(glm::vec2(x, y), lastDabScreen_) / dabSpacingPx(st.radiusPx, 0.15f); // (ScreenSculpt::pen: the way since the last call; at the press whatever)
    lastDabScreen_ = glm::vec2(x, y);
    const Uint64 t0 = SDL_GetTicksNS();
    const bool hit = picture_->pic.pen(d);
    const double ms = msSince(t0);
    picture_->dabMs += ms, picture_->frameMs += ms;
    return hit;
}

void App::screenFirstShow() {
    screenFirstGather();
    const bool landing = afterLiftBusy(); // (also in the frame of the swap: the card copies the whole stroke there, and the scene drawn behind it made 34 ms of 25)
    afterLiftStep();
    screenFirstForget();
    if (pictureRest_) {
        const Mesh& mesh = doc_.mesh;
        PictureRest now;
        now.sameMesh = doc_.undo.undoCount() == pictureRestUndo_ && mesh.changeStamp == pictureRestMesh_ && !mesh.dirty();
        now.sameView = renderer_.pictureStands() && screenFirstSameView() && screenFirstScene() == pictureRestScene_; // (the picture shows the other Parts too)
        now.busy = landing || afterLiftBusy() || !pictureOnMesh_.empty();
        now.owed = renderer_.coarsePendingClusters() > 0;
        now.syncMs = syncMs_, now.strokes = pictureRest_->pic.strokesOn(), now.frames = pictureRestFrames_++;
        if (now.stays()) {
            redrawIn(0.0);
        } else {
            SDL_Log("picture stroke: the scene again after %d frames of the picture, %d strokes on it (%s)", now.frames, now.strokes, !now.sameMesh ? "the mesh is another" : !now.sameView ? "the view is another" : now.strokes >= PictureRest::kStrokes ? "strokes enough" : now.frames >= PictureRest::kMost ? "long enough" : "nothing left to do");
            afterLiftAtOnce_ += landing && !afterLiftBusy() && now.sameMesh && now.sameView;
            screenFirstRestOver();
        }
    }
    if (screenFirst_ != ScreenFirst::Painting) return;
    if (!screenFirstSameView()) { // (the view moved under the pen: the stroke ends there)
        const Camera now = camera_;
        camera_ = screenFirstCamera_;
        if (screenFirstRelease()) drag_ = Drag::None;
        camera_ = now;
        return;
    }
    const Uint64 t0 = SDL_GetTicksNS();
    const auto took = [&] {
        const double ms = msSince(t0);
        picture_->shownMs += ms;
        picture_->worstMs = std::max(picture_->worstMs, std::exchange(picture_->frameMs, 0.0) + ms);
    };
    if (pictureByCard_) {
        const ScreenSculpt::News news = picture_->pic.takeNews();
        took();
        renderer_.addPictureDabs(news);
        return;
    }
    const ScreenSculpt::Rect r = picture_->pic.takeChanged();
    took();
    renderer_.setPictureMoved(picture_->pic.moved().data(), r.x0, r.y0, r.x1, r.y1, screenFirstPixelsPerDepth(picture_->pic), picture_->pic.orthographic());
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

std::shared_ptr<App::PictureStroke> App::newPictureStroke() {
    std::shared_ptr<PictureStroke> p = pictureSpare_ && pictureSpare_.use_count() == 1 ? std::move(pictureSpare_) : std::make_shared<PictureStroke>();
    pictureSpare_.reset();
    p->label = brushLabel(strokeBrush_);
    p->begun = p->laid = false;
    p->dabMs = p->shownMs = p->frameMs = p->worstMs = 0.0, p->lift = 0;
    p->number = ++pictureNumber_;
    return p;
}

// Before each frame: what the mesh on the card does not have yet. The picture shows its own view; any other moves the mesh by these.
void App::screenFirstWaiting() {
    std::vector<uint64_t> now;
    if (!renderer_.pictureStands() || !screenFirstSameView())
        for (const auto* list : {&pictureOnMesh_, &pictureStrokes_}) // oldest first
            for (const auto& p : *list) now.push_back(p->number);
    if (!now.empty()) renderer_.setWaitingOnMesh(pictureOnMesh_.size()); // (the same strokes, one of them on the mesh since)
    if (now == pictureWaiting_) return;
    std::vector<const ScreenSculpt*> strokes;
    if (!now.empty())
        for (const auto* list : {&pictureOnMesh_, &pictureStrokes_})
            for (const auto& p : *list) strokes.push_back(&p->pic);
    const Uint64 t0 = SDL_GetTicksNS();
    const ScreenSculpt::Waiting w = ScreenSculpt::waiting(strokes);
    renderer_.setWaiting(doc_.meshKey(doc_.activePart), w, now.empty() ? 0 : pictureOnMesh_.size()); // (the mesh on the card: a linked copy shares it)
    if (!now.empty()) SDL_Log("picture stroke: the view turned with %zu not on the card yet, handed to the card in %.1f ms (%zu KB)", now.size(), msSince(t0), w.data.size() * 16 / 1024);
    pictureWaiting_ = std::move(now);
}

bool App::screenFirstRelease() {
    SF_SPAN("picture: release");
    drainStrokeDabs(0.0);
    if (screenFirst_ != ScreenFirst::Painting) return false;
    picture_->pic.lift(); // (every end of a stroke comes through here: the dab it had only begun goes off the picture)
    picture_->pic.pickWith(nullptr); // (the mesh was only lent while the pen was down: whatever ended the stroke may change it now)
    screenFirstShow();
    if (const char* to = std::getenv("SF_PICTURE_SHOTS"); to && *to) { // the picture as the pen left it, beside the mesh's next frame
        screenFirstShot(to, 1);
        screenFirstShots_ = 1;
    }
    picture_->lift = liftAt_ = SDL_GetTicksNS();
    pictureStrokes_.push_back(std::move(picture_));
    screenFirst_ = ScreenFirst::Off;
    asyncStroke_ = strokeFinishing_ = true; // (the solver thread writes it onto the mesh, as a predictive stroke's end work: pumpStroke)
    strokeEndWorkMs_ = 0.0;
    strokeFinalizeCount_ = 0;
    return true;
}

// The mesh along a line of sight, for ScreenSculpt::again. On the thread that has the mesh, and its helpers.
ScreenSculpt::Cast App::screenFirstCast(bool frontOnly) const {
    return [this, frontOnly](const glm::vec3& from, const glm::vec3& way, glm::vec3& at) {
        RayHit hit;
        if (!doc_.bvh.raycast(doc_.mesh, from, way, hit, frontOnly)) return false;
        at = hit.position;
        return true;
    };
}

// Once a frame, before the picture is shown.
void App::screenFirstAgainFrame() {
    const Uint64 last = pictureFrameAt_;
    pictureFrameAt_ = screenFirst_ == ScreenFirst::Painting ? SDL_GetTicksNS() : 0;
    AgainRuns runs = pictureAgainRuns_;
    if (runs == AgainRuns::No) return;
    if (last && pictureFrameAt_) ++pictureAgainFrames_, pictureAgainWorst_ = std::max(pictureAgainWorst_, double(pictureFrameAt_ - last) * 1e-6);
    if (runs != AgainRuns::Over || !pictureAgainRuns_.compare_exchange_strong(runs, AgainRuns::No)) return;
    if (pictureAgainFrames_) SDL_Log("picture stroke: while one was done again the pen was down in %d frames, the longest %.1f ms", pictureAgainFrames_, pictureAgainWorst_);
    pictureAgainFrames_ = 0, pictureAgainWorst_ = 0.0;
}

void App::screenFirstLay(PictureStroke& p) {
    const Uint64 t0 = SDL_GetTicksNS();
    std::vector<uint32_t> points;
    std::vector<glm::vec3> moves;
    // Begun while the strokes before it were not on the mesh: they are now, so what they changed for it is taken from there.
    static const bool keep = [] { const char* v = std::getenv("SF_PICTURE_AGAIN"); return v && *v == '0'; }(); // (to measure what it would be without)
    bool redone = false;
    std::shared_ptr<const CoveredShells> covered = p.covered;
    if (p.pic.strokesOn() > 1 || p.pic.doubted()) {
        ++pictureSeconds_;
        const bool crosses = p.pic.crosses() || p.pic.doubted();
        if (crosses && !keep) {
            pictureAgainRuns_ = AgainRuns::Now;
            // The second time leaves the covered faces out too, asked of the mesh as it is now: by rays, its picture from the mesh covers only its box.
            ScreenSculpt::Press press = p.press;
            std::shared_ptr<const CoveredShells> now;
            if (p.covered) {
                now = std::make_shared<const CoveredShells>(*p.covered, nullptr);
                press.weight = {};
                press.atReach = ScreenSculpt::askedOnce([now](uint32_t v) { return (*now)(v) ? PictureWeights::kCovered : 1.0f; }, doc_.mesh.vertexCount());
            }
            const ScreenSculpt::Again how = p.pic.again(pictureAgain_, doc_.mesh, press, screenFirstCast(p.from.pick.culling),
                                                        std::make_shared<PicturePick>(p.from, doc_.mesh, doc_.bvh, press.weight, press.atReach));
            pictureAgain_.pickWith(nullptr); // (the mesh is about to move)
            redone = how == ScreenSculpt::Again::Done;
            if (how == ScreenSculpt::Again::Wrong) SDL_Log("picture stroke: WRONG: done again it would lack its image, its mask or the brush's own formula; laid as it was drawn");
            if (redone) covered = now;
            pictureAgainRuns_ = AgainRuns::Over;
        }
        pictureRedone_ += redone;
        const double ms = msSince(t0);
        // (How far from what was shown is only for whoever measures: it lays the whole picture's points anew, and the mesh waits for it.)
        static const bool measure = std::getenv("SF_STROKE_LOG") != nullptr;
        std::string far;
        if (redone && measure) {
            const ScreenSculpt::Apart by = p.pic.apart(pictureAgain_);
            char text[160];
            std::snprintf(text, sizeof text, ": %.2f px of depth from what was shown at most, %zu pixels over 1 px, %zu shown in one only", double(by.most), by.over, by.oneOnly);
            far = text;
        }
        SDL_Log("picture stroke: number %d on its picture, %s, in %.1f ms%s (%zu of %zu such strokes so far)", p.pic.strokesOn(),
                redone ? "done again on the mesh" : keep ? "kept, as set" : crosses ? "kept, nothing found on the mesh" : "kept, it touches nothing the others moved", ms, far.c_str(), pictureRedone_, pictureSeconds_);
    }
    ScreenSculpt& pic = redone ? pictureAgain_ : p.pic;
    // The points for the strokes to come, before this one moves the mesh. (Beside covered faces every stroke is done again: there they aren't missed.)
    if (p.points && !p.covered) {
        const Uint64 t1 = SDL_GetTicksNS();
        const PicturePoints::Did did = p.points->laying(p.pic, pic, doc_.mesh, p.press);
        if (did != PicturePoints::Did::Nothing) SDL_Log("picture stroke: number %d %s the points for the next ones in %.1f ms", p.pic.strokesOn(), did == PicturePoints::Did::Took ? "takes" : "moves", msSince(t1));
    }
    pictureScratch_.weights = {};
    // The lay asks an object of its own (done again, it has one): what it keeps a pixel is this mesh's, and p.covered is the next stroke's and the pen's too.
    if (covered && !redone) covered = std::make_shared<const CoveredShells>(*covered, covered->depth());
    if (covered) {
        const Uint64 asked = SDL_GetTicksNS();
        pictureWeights_.begin(doc_.mesh);
        dropCoveredShells(doc_.mesh, pic, *covered, pictureWeights_);
        pictureScratch_.weights = pictureWeights_.list();
        SDL_Log("picture stroke: covered faces at the lay in %.1f ms: %s", msSince(asked), covered->counts().c_str());
    }
    pic.lay(doc_.mesh, pictureScratch_, points, moves);
    pictureKeptDeep_ = pic.keptDeep();
    const double laid = msSince(t0);
    doc_.sculptor.moveVertices(doc_.mesh, doc_.bvh, points, moves);
    SDL_Log("picture stroke: %zu dabs (%.2f ms each, shown in between %.1f ms in all, at most %.1f ms in a frame) on %zu points in %.1f ms: laid %.1f (%s), moved with normals and tree %.1f", pic.dabs(),
            p.pic.dabs() ? p.dabMs / double(p.pic.dabs()) : 0.0, p.shownMs, p.worstMs, points.size(), msSince(t0), laid, pic.layLog().c_str(), msSince(t0) - laid);
    const double *whole = p.pic.dabParts(false), *shown = p.pic.dabParts(true);
    SDL_Log("picture stroke: its dabs, ms in all: whole ones: place %.1f, plane %.1f, points %.1f, picture %.1f; shown ones: place %.1f, plane %.1f, picture %.1f", whole[0], whole[1], whole[2], whole[3],
            shown[0], shown[1], shown[3]);
    std::string from; // one letter a dab, in order
    for (const ScreenSculpt::OnMesh& d : pic.onMesh(nullptr, nullptr)) from += "-pma"[size_t(d.from)];
    SDL_Log("picture stroke: its dabs' places, p from a pixel, m from the points' mean, a asked of the mesh, - from the picture alone: %s", from.c_str());
    p.laid = true;
}

void App::screenFirstStart() {
    SF_SPAN("picture: start laying");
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
    // (The next one waits until the card has this one: a second list of packed points beside the first would be up to 400 MB more.)
    if (!pictureStrokes_.empty() && !afterLiftBusy()) screenFirstStart();
}

void App::screenFirstDone() {
    SF_SPAN("picture: done");
    const bool waits = firstDabPending_; // (the next stroke's pen, down but not pressing yet)
    finishStrokeNow();
    firstDabPending_ = waits;
    std::shared_ptr<PictureStroke> p = std::move(pictureStrokes_.front());
    pictureStrokes_.pop_front(), ++pictureLaid_;
    if (afterLiftBusy()) pictureOnMesh_.push_back(p);
    SDL_Log("picture stroke: on the mesh and with the renderer %.1f ms after the lift, %zu more waiting, undo steps %zu", msSince(p->lift), pictureStrokes_.size(), doc_.undo.undoCount());
    pictureSpare_ = std::move(p); // (cleared by its next begin)
    if (!pictureStrokes_.empty()) {
        asyncStroke_ = strokeFinishing_ = true;
        return;
    }
    if (!picture_ && pictureAgain_.pixels()) pictureAgain_ = {}; // (nobody waits: its memory back)
    if (picture_) { // the one being painted is next: its undo record from here on, as any stroke's
        if (!picture_->begun) picture_->begun = doc_.sculptor.beginStroke(doc_.mesh, picture_->label, doc_.activeLayer);
        return;
    }
    drainNextFrame_ = !drainQueue_.empty(); // what a shortcut asked for meanwhile, in order, next frame
    // The scene is drawn anew as soon as nothing is left to do for the stroke, in a frame of its own: the slowest there is on a heavy mesh. The
    // picture goes along the line of sight, the mesh out of the surface: strokes that went on from an old one drifted, a third too low at a rim.
    // Until then it stands, and a stroke that begins now goes on from it. Anything else ends it (screenFirstRestOver).
    // A turned view has no picture left to stand: it ends here, and the stroke goes on to the card in shares, drawn over what the card has (screenFirstWaiting).
    if (!drainNextFrame_ && !renderer_.pictureStands() && afterLiftBusy()) return renderer_.dropPicture(), redrawIn(0.0);
    if (drainNextFrame_ || !renderer_.pictureStands() || std::getenv("SF_PICTURE_SHOTS")) return afterLiftFinish(), renderer_.dropPicture();
    pictureRest_ = std::exchange(pictureSpare_, nullptr);
    pictureRestFrames_ = 0;
    pictureRestMesh_ = doc_.mesh.changeStamp;
    pictureRestUndo_ = doc_.undo.undoCount(), pictureRestScene_ = screenFirstScene();
    redrawIn(0.0);
}

bool App::afterLiftBusy() const { return renderer_.spreading(); }

void App::afterLiftFinish() {
    renderer_.spreadFinish("a new picture or a shortcut");
    screenFirstOnCard();
}

// The card has the stroke (Renderer::spreadOver), whoever finished it: a sync, a still, the swap. In a turned view it is among those drawn over what
// the card has (screenFirstWaiting): out of them in the same moment, or the next picture shows it twice.
void App::afterLiftOver() {
    screenFirstOnCard();
    if (!pictureWaiting_.empty()) screenFirstWaiting();
}

// Nothing covers the model in a turned view: each frame has to show the whole stroke, before the swap and after it.
void App::afterLiftWatch() {
    AfterLiftFrames& a = afterLiftFrames_;
    if (a.bare == 1 && partCamera().view() != a.bareFrom) a.bare = 2;
    if (a.bare == 3 && !a.frames.empty() && partCamera().view() != a.frames.back().view) a.frames.clear(), a.bare = 2; // (it moved on before the rest: this turn is the one)
    if (a.bare == 2 && !perf_.movingNow) a.bare = 3; // (its frames are in: against the picture at rest, below)
    const bool waits = a.bare == 2 || !pictureWaiting_.empty() || afterLiftBusy() || !pictureStrokes_.empty();
    if (!waits && a.frames.empty()) return;
    redrawIn(0.0);
    if (waits && !a.bare && !renderer_.pictureStands()) a.missing += pictureWaiting_.size() != pictureOnMesh_.size() + pictureStrokes_.size();
    if (waits && ((!a.bare && (renderer_.pictureStands() || partCamera().view() == screenFirstCamera_.view())) || a.frames.size() >= 200)) return;
    a.quiet = waits || renderer_.coarsePendingClusters() > 0 ? 0 : a.quiet + 1;
    if (!waits && (a.quiet < 20 || renderSettings_.stillSeconds < 0.5)) return; // (at rest: every triangle again, not the coarse levels)
    AfterLiftFrames::Frame f{partCamera().view(), partCamera().projection(), renderSettings_.resolutionScale, renderSettings_.motionProxy, afterLiftBusy(), 0, 0, perf_.samplesUsed, renderer_.coarseDrawnClusters() > 0, {}};
    int w = 0, h = 0;
    SDL_GetWindowSizeInPixels(window_, &w, &h);
    const Renderer::Viewport v = canvasViewport(w, h);
    f.w = v.w > 0 ? v.w : w;
    f.h = v.h > 0 ? v.h : h;
    f.rgba.resize(size_t(f.w) * size_t(f.h) * 4);
    gl::ReadPixels(v.w > 0 ? v.x : 0, v.w > 0 ? v.y : 0, f.w, f.h, GL_RGBA, GL_UNSIGNED_BYTE, f.rgba.data());
    if (waits) return a.frames.push_back(std::move(f));
    int compared = 0, sent = 0, most = 0, turning = 0, coarser = 0, pairs = 0;
    long long worst = 0, changed = 0, excused = 0, outline = 0;
    const auto same = [](const AfterLiftFrames::Frame& p, const AfterLiftFrames::Frame& q) {
        return p.view == q.view && p.projection == q.projection && p.scale == q.scale && p.proxy == q.proxy && p.samples == q.samples && p.coarse == q.coarse && p.w == q.w && p.h == q.h;
    };
    // Before the swap the card's points are the old ones and the stroke is drawn over them: the same picture to the bit, as long as the view stands.
    for (size_t k = 1; k < a.frames.size(); ++k)
        if (const auto &p = a.frames[k - 1], &q = a.frames[k]; same(p, q)) {
            ++pairs;
            long long n = 0;
            for (size_t i = 0; i < q.rgba.size(); i += 4) n += std::memcmp(&p.rgba[i], &q.rgba[i], 3) != 0;
            changed = std::max(changed, n);
        }
    // Pixels of g apart from the picture f, edge pixels excused, those apart near an edge, the largest difference away from edges.
    const auto apart = [](const AfterLiftFrames::Frame& g, const AfterLiftFrames::Frame& f) {
        long long off = 0, let = 0, near = 0;
        int far = 0;
        for (size_t i = 0; i < f.rgba.size(); i += 4) {
            int d = 0;
            for (size_t c = 0; c < 3; ++c) d = std::max(d, std::abs(int(f.rgba[i + c]) - int(g.rgba[i + c])));
            // For a moment after every turn the model is drawn in coarse levels, its outline a little elsewhere: an edge may be what the finished picture has
            // beside it (the same turn without a stroke says how many pixels that is); anywhere else 3 of 255.
            const int x = int(i / 4) % f.w, y = int(i / 4) / f.w;
            int lo[3] = {255, 255, 255}, hi[3] = {0, 0, 0}, out = 0;
            if (d > 3)
                for (int yy = std::max(0, y - 1); yy <= std::min(f.h - 1, y + 1); ++yy)
                    for (int xx = std::max(0, x - 1); xx <= std::min(f.w - 1, x + 1); ++xx)
                        for (int c = 0; c < 3; ++c) {
                            const int v = f.rgba[(size_t(yy) * size_t(f.w) + size_t(xx)) * 4 + size_t(c)];
                            lo[c] = std::min(lo[c], v), hi[c] = std::max(hi[c], v);
                        }
            bool edge = false;
            for (int c = 0; c < 3 && d > 3; ++c) edge |= hi[c] - lo[c] > 12, out = std::max({out, lo[c] - int(g.rgba[i + size_t(c)]), int(g.rgba[i + size_t(c)]) - hi[c]});
            if (edge && out <= 8) {
                ++let;
                continue;
            }
            if (d > 3) // (an edge of the finished picture within 6 pixels: the outline is elsewhere)
                for (int k = 0; k < 13 * 13; ++k) {
                    const int xx = std::clamp(x + k % 13 - 6, 1, f.w - 1), yy = std::clamp(y + k / 13 - 6, 1, f.h - 1);
                    const uint8_t* q = &f.rgba[(size_t(yy) * size_t(f.w) + size_t(xx)) * 4];
                    if (std::abs(int(q[1]) - int(q[-3])) > 12 || std::abs(int(q[1]) - int(q[1 - f.w * 4])) > 12) {
                        ++near;
                        break;
                    }
                }
            far = std::max(far, d);
            off += d > 3;
        }
        return std::tuple(off, let, near, far);
    };
    const AfterLiftFrames::Frame* worstFrame = nullptr;
    for (const AfterLiftFrames::Frame& g : a.frames) { // (a frame while the view still moved is of another view, or drawn coarser: not compared, counted)
        if (g.view != f.view || g.projection != f.projection) { ++turning; continue; }
        if (g.w != f.w || g.h != f.h) { ++turning; continue; }
        coarser += !same(g, f);
        ++compared, sent += g.sent;
        const auto [off, let, near, far] = apart(g, f);
        most = std::max(most, far);
        if (!worstFrame || off > worst) worstFrame = &g;
        worst = std::max(worst, off), excused = std::max(excused, let), outline = std::max(outline, near);
    }
    if (const char* to = std::getenv("SF_AFTER_LIFT_FRAMES"); worstFrame && to && std::strchr(to, '/')) { // (a prefix: the worst frame, the finished one, the difference times 4)
        static int n = 0;
        Image img;
        img.width = f.w, img.height = f.h;
        for (int k = 0; k < 3; ++k) {
            img.rgba = k == 1 ? f.rgba : worstFrame->rgba;
            for (size_t i = 0; k == 2 && i < img.rgba.size(); ++i) img.rgba[i] = i % 4 == 3 ? 255 : uint8_t(std::min(255, 4 * std::abs(int(f.rgba[i]) - int(img.rgba[i]))));
            std::string error;
            img.savePng(std::string(to) + std::to_string(n) + (k == 0 ? "-way.png" : k == 1 ? "-done.png" : "-apart.png"), error); // (upside down, as the card has it)
        }
        ++n;
    }
    SDL_Log("after the lift, turned view: %d pairs of frames before the swap, at most %lld pixels changed; %d while the view turned (no finished one to compare), %d drawn coarser than the finished one, %lld frames without a stroke the card lacks", pairs, changed, turning, coarser, a.missing);
    a.changed = std::max(a.changed, changed);
    SDL_Log("after the lift, turned view: %d frames against the finished one (%d while the stroke was on its way), %d of another view, at most %lld pixels off, the most %d of 255 (edges apart)", compared, sent,
            int(a.frames.size()) - compared, worst, most);
    if (!a.bare) {
        a.kept.clear();
        for (const AfterLiftFrames::Frame& g : a.frames)
            if (g.coarse && g.view == f.view && g.projection == f.projection) a.kept.push_back(g);
        a.empty += sent == 0 || a.kept.empty();
    } else if (!a.kept.empty() && a.kept[0].view == f.view && a.kept[0].projection == f.projection) {
        const auto done = std::find_if(a.frames.begin(), a.frames.end(), [&](const AfterLiftFrames::Frame& g) { return same(g, a.kept[0]); });
        long long worstOff = 0, worstLet = 0;
        int furthest = 0, n = 0;
        for (const AfterLiftFrames::Frame& g : a.kept)
            if (done != a.frames.end() && same(g, *done)) {
                const auto [off, let, near, far] = apart(g, *done);
                ++n, worstOff = std::max(worstOff, off), worstLet = std::max(worstLet, let), furthest = std::max(furthest, far);
            }
        SDL_Log("after the lift, turned view: %d coarse frames against the finished model's coarse levels: at most %lld pixels off, the most %d of 255, %lld edge pixels excused", n, worstOff, furthest, worstLet);
        a.empty += n == 0;
        a.coarseCompared += n, a.coarseOff = std::max(a.coarseOff, worstOff);
        a.kept.clear();
    }
    if (compared || !a.bare) a.excused[a.bare ? 1 : 0].emplace_back(f.view, excused); // (nothing compared says nothing about edges)
    SDL_Log("after the lift, turned view%s: at most %lld edge pixels excused in a frame; of those off, %lld at the outline", a.bare ? ", no stroke" : "", excused, outline);
    a.bare = 0;
    a.comparedSent += sent;
    a.off = std::max(a.off, worst);
    a.frames.clear();
    a.quiet = 0;
}

// Once a frame, before the scene is synced (screenFirstShow).
void App::afterLiftStep() {
    renderer_.setCoarseHold(picture_ != nullptr || drag_ == Drag::Stroke);
    if (renderer_.spreading()) {
        const bool still = renderer_.pictureStands() && screenFirstSameView();
        // The last stroke this picture may carry is laid, or the next one waits for the thread: big shares.
        if (!pictureStrokes_.empty() || (pictureRest_ && pictureRest_->pic.strokesOn() >= PictureRest::kStrokes)) renderer_.spreadHurry(!pictureStrokes_.empty());
        renderer_.spreadStep(still && !picture_ && drag_ == Drag::None, !renderer_.pictureStands());
        redrawIn(0.0);
    }
}

void App::screenFirstRestOver() {
    SF_SPAN("picture: rest over");
    if (!pictureRest_) return;
    pictureSpare_ = std::move(pictureRest_);
    renderer_.dropPicture();
    redrawIn(0.0);
}

bool App::screenFirstFlush() {
    SF_SPAN("picture: flush");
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
    if (!screenFirstSameView() || !renderer_.pictureStands() || (rest && screenFirstScene() != pictureRestScene_)) return false;
    if (doc_.partCount() > 1 && (alt || mouseClicks_ >= 3 || (uiPrefs_.blendParts && doc_.sculptor.dyntopo.enabled))) return false; // (a click may pick another Part, a stroke may merge them)
    const CanvasRect c = canvasRect();
    const PictureStroke& before = rest ? *pictureRest_ : *pictureStrokes_.back();
    const ScreenSculpt& last = before.pic;
    const float scale = c.h > 0.0f ? last.height() / c.h : 1.0f;
    if (!last.shows((x - c.x) * scale, (c.h - (y - c.y)) * scale)) {
        if (uiPrefs_.airStrokes || rest) return false;
        if (last.unseen((x - c.x) * scale, (c.h - (y - c.y)) * scale)) { // (a carved outline: is it the model or beside it? The mesh says, once they are laid)
            SDL_Log("press: waits for %zu strokes being laid: they carved the model away there, and what was behind it is not in the picture", pictureStrokes_.size());
            return false;
        }
        down();
        drag_ = alt ? Drag::Pan : Drag::Orbit; // (dragging on empty space navigates)
        panFromAlt_ = alt;
        rollPending_ = false;
        return true;
    }
    // Strokes waiting: each keeps its picture, up to six values a pixel; no more than half a gigabyte of them.
    const size_t most = std::clamp<size_t>((size_t(512) << 20) / std::max<size_t>(last.pixels() * 24, 1), 2, 12);
    if (pictureStrokes_.size() + pictureOnMesh_.size() >= most || uiPrefs_.remeshAfterStroke) return false;
    syncBrushSettings(); // (a brush picked since the last frame: with its own size)
    // What beginStroke sets for a stroke that can be one of these, without the mesh.
    strokeBrush_ = activeBrush();
    strokeSlot_ = heldSlot();
    strokePaint_ = strokeBrush_ != BrushType::Smooth && (paintMode_ || paintRgb_);
    strokeColourSmooth_ = false;
    strokeSculpt_ = !(strokePaint_ && paintMode_);
    rollStroke_ = alphaOptions_.roll;
    strokeInvert_ = invertToggle_ != alt;
    if (screenFirstRefusal()) return false;
    const ScreenSculpt::Dab press = screenFirstBrush(last, x, y);
    if (!last.thinned() && !last.grounded(press)) return false; // (thinned: that stroke is done again whatever its points)
    // (a brush made much smaller: once those strokes are laid, a new picture and more points)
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
    picture_->pic.beginOn(last);
    picture_->from = screenFirstPickFrom(picture_->pic); // (for when it is done again: the mesh is being moved now)
    picture_->press = before.press, picture_->press.brush = press; // (one model, one picture: all the rest is the same)
    if (pictureByCard_) picture_->pic.roam(), renderer_.pictureNextStroke();
    picture_->points = before.points;
    if (picture_->points && last.thinned()) {
        const Uint64 t1 = SDL_GetTicksNS();
        std::vector<const ScreenSculpt*> waiting;
        for (const auto& s : pictureStrokes_) waiting.push_back(&s->pic);
        const bool taken = picture_->points->press(picture_->pic, press, waiting);
        SDL_Log("picture stroke: number %d %s the points taken since the first, %zu strokes waiting, in %.1f ms", picture_->pic.strokesOn(), taken ? "goes on with" : "does without", waiting.size(), msSince(t1));
    }
    picture_->covered = before.covered;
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
    SF_SPAN("picture: press");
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
