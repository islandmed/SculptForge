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
#include "core/MemoryGuard.h"
#include "core/ScreenSculptRayBoxes.h"
#include "core/ThreadPool.h"
#include "render/GL.h"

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
    screenFirstAheadDrop(picture_.get());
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
        picture_->pic.pickWith(picture_->pick = std::make_shared<PicturePick>(picture_->from, doc_.mesh, doc_.bvh, picture_->press.weight, picture_->press.atReach));
    else
        picture_->pic.doubt();
    picture_->pic.ground(doc_.mesh, picture_->press, &pictureTaken_);
    pictureTakenAll_ = false;
    if (quiet && !picture_->covered) screenFirstAhead(); // (beside covered faces the weights are only whole at the lay)
    SDL_Log("picture stroke: %zu points of the model go along, taken in %.1f ms (%zu read before the press; by %.1f ms all over, %.1f denser ones, %.1f of no triangle, %.1f end)", picture_->pic.groundPoints(), msSince(t0), before,
            double(picture_->pic.groundMs()[0]), double(picture_->pic.groundMs()[1]), double(picture_->pic.groundMs()[2]), double(picture_->pic.groundMs()[3]));
    static const bool log = std::getenv("SF_STROKE_LOG") != nullptr;
    const float* m = picture_->pic.denserMs();
    if (log)
        SDL_Log("picture stroke: denser ones by piece: enough of them? %.1f ms, counted %.1f, walked %.1f, listed %.1f, outside %.1f, room %.1f, filled %.1f", double(m[0]), double(m[1]), double(m[2]), double(m[3]), double(m[4]),
                double(m[5]), double(m[6]));
}

void App::screenFirstAhead() {
    if (!screenFirstAheadBegin(false)) picture_->laidAhead = PictureStroke::Ahead::Never;
}

bool App::screenFirstAheadBegin(bool again) {
    const char* const set = std::getenv("SF_PICTURE_LAY_AHEAD"); // (tests: 0, without)
    const bool off = set && *set == '0';
    static const int asked = [] { const char* v = std::getenv("SF_PICTURE_LAY_AHEAD_THREADS"); return v ? std::atoi(v) : 0; }(); // (to measure)
    constexpr size_t kLeast = size_t(2) << 30; // free, or none of it
    if (const size_t free = availableMemoryBytesCached(); off || (free && free < kLeast)) return false;
    if (!pictureAhead_) pictureAhead_ = std::make_unique<LayAheadWorker>(asked > 0 ? asked : LayAheadWorker::threadsFor(ThreadPool::shared().threads()));
    LayAheadWorker::Stroke s;
    s.held = picture_, s.mesh = &doc_.mesh;
    s.shows = picture_->pick || again; // (the pen's ray and the planes' normals start from it: PicturePick::ahead)
    if (again) {
        const PictureStroke& p = *picture_;
        picture_->againPick = std::make_shared<PicturePick>(p.from, doc_.mesh, doc_.bvh, p.press.weight, p.press.atReach);
        s.anew = [how = p.pic.anew(), press = p.press, cast = screenFirstCast(p.from.pick.culling), pick = p.againPick, mesh = &doc_.mesh](ScreenSculpt& to, const std::vector<ScreenSculpt::Dab>& first) {
            return how.begin(to, first, *mesh, press, cast, pick) == ScreenSculpt::Again::Done;
        };
        s.tell = [pick = p.againPick](std::shared_ptr<const LayAhead::Seen> seen) { pick->ahead(std::move(seen)); };
    }
    if (s.shows) s.beside = [maker = std::make_shared<RayBoxesMaker>(doc_.mesh, doc_.bvh)](const LayAhead::Seen* before, const LayAhead::Seen& now) { return maker->make(before, now); };
    if (pictureAhead_->begin(std::move(s))) return true;
    SDL_Log("picture stroke: not laid ahead, another one still is");
    return false;
}

// A stroke begun on others' picture is done again at the lay if it comes near what they moved. From the moment they are on the mesh that can go on beside the pen.
void App::screenFirstAheadNext() {
    using Ahead = PictureStroke::Ahead;
    PictureStroke& p = *picture_;
    static const bool keep = [] { const char* v = std::getenv("SF_PICTURE_AGAIN"); return v && *v == '0'; }(); // (screenFirstLay)
    if (p.pic.strokesOn() < 2 || p.laidAhead == Ahead::Never || p.covered) return;
    if (p.laidAhead != Ahead::Again) {
        // (The mesh is the solver thread's until the last of them is on it.)
        if (!pictureStrokes_.empty() || (solver_ && solver_->busy()) || doc_.mesh.dirty() || doc_.mesh.changeStamp == 0) return;
        const bool again = !keep && (p.pic.doubted() || p.pic.crosses(p.lookedAt));
        p.lookedAt = p.pic.askedFor();
        if (again || p.laidAhead == Ahead::No) {
            screenFirstAheadDrop(&p);
            p.laidAhead = !screenFirstAheadBegin(again) ? Ahead::Never : again ? Ahead::Again : Ahead::Drawn;
        }
    }
    if (p.laidAhead == Ahead::Again) pictureAhead_->ask(&p, p.pic.askedFrom(pictureAhead_->asked(&p)));
}

void App::screenFirstForget() {
    if (const int part = pictureUndone_.empty() || !pictureUndone_.back()->after ? -2 : doc_.partIndex(pictureUndone_.back()->part);
        part == -1 || (part >= 0 && pictureUndone_.back()->forgotten != doc_.partUndo(part).forgotten()))
        pictureUndone_.clear(); // (no way leads back to them)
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
    if (pictureAhead_ && picture_->pick) picture_->pick->ahead(pictureAhead_->seen(picture_.get()));
    const bool hit = picture_->pic.pen(d);
    screenFirstAheadNext();
    if (pictureAhead_ && picture_->laidAhead != PictureStroke::Ahead::Again) {
        const PictureStroke* p = picture_.get();
        if (p->pic.stand()) pictureAhead_->feed(p, p->pic.settled(pictureAhead_->fed(p)));
        else pictureAhead_->drop(p); // (its planes come from the mesh at the lay, so none of it is settled)
    }
    const double ms = msSince(t0);
    picture_->dabMs += ms, picture_->frameMs += ms;
    return hit;
}

void App::screenFirstShow() {
    screenFirstGather();
    screenFirstForget();
    if (pictureRest_) {
        const Mesh& mesh = doc_.mesh;
        PictureRest now;
        now.sameMesh = doc_.undo.undoCount() == pictureRestUndo_ && mesh.changeStamp == pictureRestMesh_ && !mesh.dirty();
        now.sameView = renderer_.pictureStands() && screenFirstSameView() && screenFirstScene() == pictureRestScene_; // (the picture shows the other Parts too)
        now.busy = afterLiftBusy() || !pictureOnMesh_.empty();
        now.owed = renderer_.coarsePendingClusters() > 0;
        now.syncMs = syncMs_, now.strokes = pictureRest_->pic.strokesOn(), now.frames = pictureRestFrames_++;
        if (now.stays()) {
            redrawIn(0.0);
        } else {
            SDL_Log("picture stroke: the scene again after %d frames of the picture, %d strokes on it (%s)", now.frames, now.strokes, !now.sameMesh ? "the mesh is another" : !now.sameView ? "the view is another" : now.strokes >= PictureRest::kStrokes ? "strokes enough" : now.frames >= PictureRest::kMost ? "long enough" : "nothing left to do");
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
    pictureUndone_.clear(); // (a new stroke: as any new step)
    std::shared_ptr<PictureStroke> p = pictureSpare_ && pictureSpare_.use_count() == 1 ? std::move(pictureSpare_) : std::make_shared<PictureStroke>();
    pictureSpare_.reset();
    p->label = brushLabel(strokeBrush_);
    p->begun = p->laid = false, p->pick.reset();
    p->laidAhead = PictureStroke::Ahead::No, p->againPick.reset(), p->lookedAt = 0;
    p->turn = PictureStroke::Open, p->after.reset();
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
    if (undoBroken() == 2) now.clear();
    if (now == pictureWaiting_) return;
    std::vector<const ScreenSculpt*> strokes;
    if (!now.empty())
        for (const auto* list : {&pictureOnMesh_, &pictureStrokes_})
            for (const auto& p : *list) strokes.push_back(&p->pic);
    const Uint64 t0 = SDL_GetTicksNS();
    const ScreenSculpt::Waiting w = ScreenSculpt::waiting(strokes);
    renderer_.setWaiting(doc_.meshKey(doc_.activePart), w); // (the mesh on the card: a linked copy shares it)
    if (!now.empty()) SDL_Log("picture stroke: the view turned with %zu not on the card yet, handed to the card in %.1f ms (%zu KB)", now.size(), msSince(t0), w.data.size() * 16 / 1024);
    pictureWaiting_ = std::move(now);
}

bool App::screenFirstRelease() {
    SF_SPAN("picture: release");
    drainStrokeDabs(0.0);
    if (screenFirst_ != ScreenFirst::Painting) return false;
    picture_->pic.lift(); // (every end of a stroke comes through here: the dab it had only begun goes off the picture)
    picture_->pick.reset(), picture_->pic.pickWith(nullptr); // (the mesh was only lent while the pen was down: whatever ended the stroke may change it now)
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
    struct Rest { // the points laid ahead go with the stroke, laid or taken back
        LayAheadWorker* worker;
        PictureStroke* p;
        ~Rest() {
            if (worker) worker->rest(p);
            p->againPick.reset(); // (nor what it kept of the mesh)
        }
    } rest{pictureAhead_.get(), &p};
    LayAhead* const ahead = pictureAhead_ ? pictureAhead_->take(&p) : nullptr;
    size_t againAhead = 0;
    ScreenSculpt* anew = pictureAhead_ ? pictureAhead_->again(&p, againAhead) : nullptr; // done again beside the pen, so far
    const std::function<bool()> stopped = [&p] { return p.turn.load(std::memory_order_relaxed) == PictureStroke::Dropped; };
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
            if (anew) { // the rest of it
                const std::vector<ScreenSculpt::Dab> rest = p.pic.askedFrom(againAhead);
                for (size_t i = 0; i < rest.size() && !stopped(); ++i) anew->dab(rest[i]);
                if (!anew->stand() || anew->dabs() == 0) anew = nullptr;
                p.againPick->ahead(nullptr);
            }
            const ScreenSculpt::Again how = anew ? ScreenSculpt::Again::Done
                                                 : p.pic.again(pictureAgain_, doc_.mesh, press, screenFirstCast(p.from.pick.culling),
                                                               std::make_shared<PicturePick>(p.from, doc_.mesh, doc_.bvh, press.weight, press.atReach), stopped);
            (anew ? *anew : pictureAgain_).pickWith(nullptr); // (the mesh is about to move)
            redone = how == ScreenSculpt::Again::Done;
            if (how == ScreenSculpt::Again::Wrong) SDL_Log("picture stroke: WRONG: done again it would lack its image, its mask or the brush's own formula; laid as it was drawn");
            if (redone) covered = now;
            pictureAgainRuns_ = AgainRuns::Over;
            if (stopped()) return;
        }
        pictureRedone_ += redone;
        const double ms = msSince(t0);
        // (How far from what was shown is only for whoever measures: it lays the whole picture's points anew, and the mesh waits for it.)
        static const bool measure = std::getenv("SF_STROKE_LOG") != nullptr;
        std::string far;
        if (redone && measure) {
            const ScreenSculpt::Apart by = p.pic.apart(anew ? *anew : pictureAgain_);
            char text[160];
            std::snprintf(text, sizeof text, ": %.2f px of depth from what was shown at most, %zu pixels over 1 px, %zu shown in one only", double(by.most), by.over, by.oneOnly);
            far = text;
        }
        SDL_Log("picture stroke: number %d on its picture, %s, in %.1f ms%s (%zu of %zu such strokes so far)", p.pic.strokesOn(),
                redone ? "done again on the mesh" : keep ? "kept, as set" : crosses ? "kept, nothing found on the mesh" : "kept, it touches nothing the others moved", ms, far.c_str(), pictureRedone_, pictureSeconds_);
    }
    ScreenSculpt& pic = !redone ? p.pic : anew ? *anew : pictureAgain_;
    const bool fits = !covered && (p.laidAhead == PictureStroke::Ahead::Again ? redone && anew : !redone); // (what is laid ahead is of these very dabs)
    pictureScratch_.weights = {};
    // The lay asks an object of its own (done again, it has one): what it keeps a pixel is this mesh's, and p.covered is the next stroke's and the pen's too.
    if (covered && !redone) covered = std::make_shared<const CoveredShells>(*covered, covered->depth());
    if (covered) {
        const Uint64 asked = SDL_GetTicksNS();
        pictureWeights_.begin(doc_.mesh);
        dropCoveredShells(doc_.mesh, pic, *covered, pictureWeights_, nullptr, stopped);
        pictureScratch_.weights = pictureWeights_.list();
        SDL_Log("picture stroke: covered faces at the lay in %.1f ms: %s", msSince(asked), covered->counts().c_str());
    }
    pictureScratch_.stopped = stopped;
    pic.lay(doc_.mesh, pictureScratch_, points, moves, fits ? ahead : nullptr);
    if (ahead || anew) {
        pictureAheadUsed_ += fits, pictureAgainAhead_ += fits && againAhead > 0;
        const LayAheadWorker::Figures f = pictureAhead_->figures();
        SDL_Log("picture stroke: laid ahead: %zu of %zu dabs in %zu batches, %.1f ms, the longest %.1f, %.0f MB; %zu done again beside the pen, %.1f ms of it%s", f.dabs, pic.dabs(), f.batches, f.ms, f.longest, double(f.bytes) * 1e-6, againAhead, f.again, fits ? "" : ", not used");
    }
    pictureScratch_.stopped = {};
    pictureKeptDeep_ = pic.keptDeep();
    int open = PictureStroke::Open;
    if (!p.turn.compare_exchange_strong(open, PictureStroke::Moves)) return; // (taken back: nothing has changed)
    // The points for the strokes to come, before this one moves the mesh. (Beside covered faces every stroke is done again: there they aren't missed.)
    if (p.points && !p.covered) {
        const Uint64 t1 = SDL_GetTicksNS();
        const PicturePoints::Did did = p.points->laying(p.pic, pic, doc_.mesh, p.press);
        if (did != PicturePoints::Did::Nothing) SDL_Log("picture stroke: number %d %s the points for the next ones in %.1f ms", p.pic.strokesOn(), did == PicturePoints::Did::Took ? "takes" : "moves", msSince(t1));
    }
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
    if (!pictureStrokes_.empty()) screenFirstStart();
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
    screenFirstUndoneAfter();
    if (picture_) { // the one being painted is next: its undo record from here on, as any stroke's
        if (!picture_->begun) picture_->begun = doc_.sculptor.beginStroke(doc_.mesh, picture_->label, doc_.activeLayer);
        return;
    }
    drainNextFrame_ = !drainQueue_.empty(); // what a shortcut asked for meanwhile, in order, next frame
    // The scene is drawn anew as soon as nothing is left to do for the stroke, in a frame of its own: the slowest there is on a heavy mesh. The
    // picture goes along the line of sight, the mesh out of the surface: strokes that went on from an old one drifted, a third too low at a rim.
    // Until then it stands, and a stroke that begins now goes on from it. Anything else ends it (screenFirstRestOver).
    if (drainNextFrame_ || !renderer_.pictureStands() || std::getenv("SF_PICTURE_SHOTS")) return renderer_.dropPicture();
    pictureRest_ = std::exchange(pictureSpare_, nullptr);
    pictureRestFrames_ = 0;
    pictureRestMesh_ = doc_.mesh.changeStamp;
    pictureRestUndo_ = doc_.undo.undoCount(), pictureRestScene_ = screenFirstScene();
    redrawIn(0.0);
}

void App::screenFirstUndoneAfter() {
    if (pictureUndone_.empty() || pictureUndone_.back()->after) return;
    PictureStroke& p = *pictureUndone_.back();
    p.after = doc_.undo.topSeq(), p.forgotten = doc_.undo.forgotten();
    p.part = doc_.activePartInfo().id;
}

bool App::screenFirstUndo() {
    if (pictureStrokes_.empty() || picture_ || drag_ == Drag::Stroke || holdingPointer_ || !drainQueue_.empty() || polyMode_ || liveMove_.active || macros_.runDepth > 0 ||
        macros_.recorder.active())
        return false;
    const Uint64 t0 = SDL_GetTicksNS();
    const std::shared_ptr<PictureStroke> p = pictureStrokes_.back();
    int open = PictureStroke::Open;
    if (!p->turn.compare_exchange_strong(open, PictureStroke::Dropped)) return false; // (it moves the mesh: it gets there, and is undone as any step)
    if (pictureStrokes_.size() == 1 && solver_) { // the thread may have it in hand: it looks up often, and is out in a moment
        solver_->wait();
        if (p->begun) solver_->done = solver_->finalize = false; // (nothing to hand over)
        else if (solver_->done) commitSolverBatch();
    }
    screenFirstAheadDrop(p.get()), p->againPick.reset(); // (not in the thread's hand yet, but laid ahead)
    pictureStrokes_.pop_back(), ++pictureDropped_;
    p->points.reset(); // (the others' go on without it)
    pictureUndone_.push_back(p);
    undoFrames_.frames.clear(), undoFrames_.on = true, ++undoFrames_.round; // (tests)
    // The picture has it: the mesh is shown, moved by those still waiting (screenFirstWaiting).
    if (undoBroken() != 1) renderer_.dropPicture();
    if (pictureStrokes_.empty()) {
        if (p->begun) finishStrokeNow(); // (its record is empty: no step)
        pictureAgain_ = {}; // (nobody waits: its memory back)
        strokeFinishing_ = asyncStroke_ = false;
        screenFirstUndoneAfter();
    }
    p->begun = false;
    redrawIn(0.0);
    pictureDropMs_ = msSince(t0);
    SDL_Log("picture stroke: number %d taken back before it was on the mesh, %.1f ms after its lift, in %.1f ms, %zu still waiting", p->pic.strokesOn(), msSince(p->lift), pictureDropMs_, pictureStrokes_.size());
    return true;
}

int App::undoBroken() {
    static const int which = [] { const char* v = std::getenv("SF_UNDO_BROKEN"); return v ? std::atoi(v) : 0; }();
    return which;
}

void App::undoFrameDrawn(int fbW, int fbH, int samples) {
    static const bool wanted = std::getenv("SF_UNDO_FRAMES") != nullptr;
    if (!wanted) return;
    UndoFrames& u = undoFrames_;
    if (!u.on && pictureStrokes_.empty()) return; // (reading a frame back costs one)
    const Renderer::Viewport v = canvasViewport(fbW, fbH);
    const int x = v.w > 0 ? v.x : 0, y = v.w > 0 ? v.y : 0, w = v.w > 0 ? v.w : fbW, h = v.h > 0 ? v.h : fbH;
    UndoFrames::Frame f;
    if (!u.on) f.rgba = std::move(u.now.rgba); // (its memory)
    f.rgba.resize(size_t(w) * size_t(h) * 4);
    gl::ReadPixels(x, y, w, h, GL_RGBA, GL_UNSIGNED_BYTE, f.rgba.data());
    f.view = 1469598103934665603ull;
    const auto mix = [&f](const void* p, size_t n) { for (size_t i = 0; i < n; ++i) f.view = (f.view ^ static_cast<const uint8_t*>(p)[i]) * 1099511628211ull; };
    const glm::mat4 look = camera_.view();
    const int how[] = {w, h, samples, int(renderSettings_.motionProxy)}; // (a frame of the turning view is drawn coarser)
    mix(&look, sizeof look), mix(how, sizeof how), mix(&renderSettings_.resolutionScale, sizeof(float));
    f.waits = !pictureStrokes_.empty();
    u.w = w, u.h = h;
    if (!u.on) return void(u.now = std::move(f));
    if (!u.frames.empty() && u.frames.back().view == f.view && u.frames.back().waits == f.waits && u.frames.back().rgba == f.rgba) ++u.frames.back().times;
    else u.frames.push_back(std::move(f));
}

double App::undoFramesOver() {
    UndoFrames& u = undoFrames_;
    if (!u.on || u.frames.empty()) return -1.0;
    u.on = false;
    const UndoFrames::Frame& last = u.frames.back();
    const auto off = [&](const UndoFrames::Frame& f, int& most) { // the pixels over 8 of 255 in a channel, and the most
        size_t n = 0;
        for (size_t i = 0; i + 3 < f.rgba.size() && f.rgba.size() == last.rgba.size(); i += 4) {
            const int d = std::max({std::abs(f.rgba[i] - last.rgba[i]), std::abs(f.rgba[i + 1] - last.rgba[i + 1]), std::abs(f.rgba[i + 2] - last.rgba[i + 2])});
            n += d > 8, most = std::max(most, d);
        }
        return n;
    };
    size_t drawn = 0, compared = 0, waiting = 0, worst = 0;
    int most = 0, before = 0;
    for (const UndoFrames::Frame& f : u.frames) {
        drawn += f.times;
        if (f.view != last.view) continue;
        const size_t times = f.times - (&f == &last); // (the last one itself; those before it that are the same to the bit count)
        compared += times, waiting += f.waits ? times : 0;
        const size_t n = off(f, most);
        if (n > worst || (n && std::getenv("SF_STROKE_LOG"))) SDL_Log("undo frames %d: a frame with %zu pixels off, %s", u.round, n, f.waits ? "strokes waiting" : "none waiting");
        worst = std::max(worst, n);
    }
    const size_t gone = u.now.view == last.view ? off(u.now, before) : 0;
    SDL_Log("undo frames %d: %zu drawn, %zu compared with the last, %zu of them while strokes waited: %zu pixels over 8 at the worst, %d the most; the frame before the undo %zu pixels, %d", u.round, drawn,
            compared, waiting, worst, most, gone, before);
    return double(worst);
}

bool App::screenFirstCanRedo() const {
    if (pictureUndone_.empty() || picture_) return false;
    const PictureStroke& p = *pictureUndone_.back();
    if (!pictureStrokes_.empty()) return !p.after; // (it was drawn after these)
    return p.after && *p.after == doc_.undo.topSeq() && p.forgotten == doc_.undo.forgotten() && p.part == doc_.activePartInfo().id; // (the same place in the same history: the same mesh, also after a remesh undone and redone)
}

bool App::screenFirstRedo() {
    if (!screenFirstCanRedo() || drag_ == Drag::Stroke || holdingPointer_ || !drainQueue_.empty() || polyMode_ || macros_.runDepth > 0 || macros_.recorder.active()) return false;
    if (pictureStrokes_.empty() && (doc_.sculptor.strokeActive() || strokeDraining() || solverBusy())) return false;
    screenFirstRestOver();
    std::shared_ptr<PictureStroke> p = std::move(pictureUndone_.back());
    pictureUndone_.pop_back();
    p->turn = PictureStroke::Open, p->after.reset(), p->begun = p->laid = false;
    p->lift = SDL_GetTicksNS();
    SDL_Log("picture stroke: number %d comes back, %zu before it still waiting", p->pic.strokesOn(), pictureStrokes_.size());
    pictureStrokes_.push_back(std::move(p));
    asyncStroke_ = strokeFinishing_ = true;
    redrawIn(0.0);
    return true;
}

bool App::afterLiftBusy() const { return false; }
void App::afterLiftFinish() {}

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
