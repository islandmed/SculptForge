// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Strokes on the picture (core/ScreenSculpt.h). On a heavy mesh a stroke moves the picture under the pen, and is laid on the mesh once, when
// the pen lifts, through the stroke's normal undo record. Strokes it doesn't take are drawn as always; the log says why.
#include "app/App.h"
#include "app/PictureRest.h"
#include "core/FocusDetail.h"
#include "core/FrameSpans.h"
#include "app/AirStroke.h"
#include "app/AsyncStroke.h"
#include "app/I18n.h"
#include "app/Theme.h"
#include "app/SpaceCamera.h"
#include "app/Ui.h"

#include "core/Image.h"
#include "core/Micro.h"
#include "core/Sculpt.h"
#include "core/MemoryGuard.h"
#include "core/Parts.h"
#include "core/ScreenSculptRayBoxes.h"
#include "core/ThreadPool.h"
#include "core/Utf8Path.h"
#include "render/GL.h"

#include <cstring>
#include <tuple>
#include <SDL3/SDL.h>
#include <imgui.h>

#include <algorithm>
#include <bit>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <future>
#include <string>
#include <thread>

namespace sf {

namespace {

double msSince(Uint64 t0) { return double(SDL_GetTicksNS() - t0) * 1e-6; }
bool ctrlDown(SDL_Keymod mod) { return (mod & (SDL_KMOD_CTRL | SDL_KMOD_GUI)) != 0; } // as App.cpp
// (Tests, SF_PICTURE_TWINS=held: the list made aside counts as not done yet.)
bool twinsHeld() {
    const char* v = std::getenv("SF_PICTURE_TWINS");
    return v && std::strcmp(v, "held") == 0;
}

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
    static const char* const few = std::getenv("SF_PICTURE_POINTS"); // (tests: so few are taken of a small mesh as of a heavy one)
    static const size_t most = few ? std::max<size_t>(std::strtoul(few, nullptr, 10), 1000) : size_t(1) << 20;
    size_t each = 1;
    while (mesh.vertexCount() / each > most) each *= 2;
    return each;
}

bool App::screenFirstOn() const {
#if defined(SF_IOS) || defined(__ANDROID__)
    return false;
#else
    const char* v = std::getenv("SF_SCREEN_FIRST"); // (1 and 0, for tests, which also turn it while the app runs)
    return v && (*v == '0' || *v == '1') ? *v == '1' : !pictureOff_;
#endif
}

bool App::screenFirstTakes(BrushType b) { return b == BrushType::Standard || b == BrushType::Clay; }

// A graphics card in software draws a frame slower than the brush works.
static bool softwareCard() {
    static const bool software = [] {
        for (const char* test : {"SF_SCREEN_FIRST", "SF_PICTURE_SOFTWARE"}) // (tests on a computer without a graphics card)
            if (const char* v = std::getenv(test); v && *v == '1') return false;
        const char* r = reinterpret_cast<const char*>(gl::GetString(GL_RENDERER));
        const std::string name = r ? r : "";
        for (const char* s : {"llvmpipe", "softpipe", "SwiftShader", "GDI Generic", "Microsoft Basic Render", "Software", "WARP"})
            if (name.find(s) != std::string::npos) return true;
        return name.empty();
    }();
    return software;
}

// The card moves the picture by the dabs (SF_PICTURE_CARD=0: the processor, pixel by pixel, as before).
static bool cardMoves() {
    static const bool card = [] { const char* s = std::getenv("SF_PICTURE_CARD"); return !s || *s != '0'; }();
    return card;
}

// The processor's picture moves a pixel only along the view: across a hollow it isn't what is laid, and the picture jumps at the lift. So nobody gets it, whether the card
// can't move the picture or has no formula for the brush: the mesh takes the stroke. SF_PICTURE_BY_PROCESSOR=1 (tests) lets it through.
static bool processorMay() {
    static const bool may = [] { const char* s = std::getenv("SF_PICTURE_BY_PROCESSOR"); return s && *s == '1'; }();
    return may;
}

// The shown model is one for strokes on the picture, whatever stands in the way of the next one (symmetry, a brush): their programs are made at rest.
bool App::screenFirstSoon() const { return screenFirstOn() && !softwareCard(); }

// Strokes on the picture of a Micro level: not yet for anyone (SF_PICTURE_MICRO=1: tests and measurements).
static bool pictureMicro() {
    static const bool on = [] { const char* v = std::getenv("SF_PICTURE_MICRO"); return v && *v == '1'; }();
    return on;
}

bool App::screenFirstMicroBig(const ScreenSculpt& pic, float x, float y, float pressure) const {
    const Mesh& mesh = doc_.mesh;
    if (!mesh.micro) return true;
    const DabSettings st = dabSettings(); // (as screenFirstDab: today's stroke is decided by its first dab too)
    const CanvasRect c = canvasRect();
    const float scale = c.h > 0.0f ? pic.height() / c.h : 1.0f, size = st.pressureSize ? std::max(st.pressureCurve.apply(pressure), 0.05f) : 1.0f;
    return Sculptor::microBaseBig(*mesh.micro, brushInMesh(pictureView_, screenDepth_, (x - c.x) * scale, (c.h - (y - c.y)) * scale, st.radiusPx * scale * size));
}

bool App::screenFirstAhead() const {
    return screenFirstOn() && doc_.mesh.vertexCount() >= heavyFrom() && (!doc_.mesh.micro || pictureMicro()) && !softwareCard() && !renderer_.pictureFailed();
}

// This stroke's picture would be moved by the processor, not by the card.
static constexpr const char* kByProcessor = "by the processor"; // (the log's words; the note on the view says what a person knows: the card)
bool App::screenFirstProcessors() const { return !cardMoves() || renderer_.pictureDabsFailed(); }

const char* App::screenFirstRefusal(bool anyBrush, bool anySymmetry) {
    const Mesh& mesh = doc_.mesh;
    if (mesh.vertexCount() < heavyFrom()) return "a light model";
    if (softwareCard() || renderer_.pictureFailed()) return "this graphics card";
    if (screenFirstProcessors() && !processorMay()) return kByProcessor;
    if (!anyBrush) {
        if (!strokeSculpt_ || strokePaint_ || strokeMask_ || strokeFaceGroup_) return "painting and masking";
        if (strokeRecipe() || !screenFirstTakes(strokeBrush_)) return "this brush";
        if (strokeType_ == StrokeType::Count) return "this stroke type";
        if (mesh.micro && strokeType_ == StrokeType::Spray) return "Spray on a Micro level"; // (its dabs differ in size: some would be too small for the base)
        if (mesh.micro && strokeType_ != StrokeType::Dots && strokeType_ != StrokeType::LazyMouse) return "a stamp on a Micro level"; // (nobody has measured one there)
        if (!doc_.brushAlpha.empty() || (alphaPool_ && !alphaPool_->empty()) || rollStroke_ || doc_.stencil.active()) return "an alpha or a stencil";
        if (!accumulate_ || autoMask_.any() || uiPrefs_.connectedOnly || uiPrefs_.viewFalloff || uiPrefs_.contactFacing || uiPrefs_.visibleOnly) return "a brush option";
    }
    if (!anySymmetry && Sculptor::copies(symmetry_).size() != 1 && !screenFirstCopy()) return "symmetry";
    // (Trim is laid at the lift with no mirror: until both sides are, never one. screenFirstTakes() doesn't take it yet; this holds when it does.)
    if (!anyBrush && strokeBrush_ == BrushType::Trim && Sculptor::copies(symmetry_).size() != 1) return "symmetry";
    if (!mesh.layerTakesOffsets(doc_.activeLayer)) return "layers"; // (its weight is 0: the usual way says so)
    if ((mesh.micro && !pictureMicro()) || doc_.sculptor.dyntopo.enabled) return "Micro or Dynamic";
    // (On a Micro level the plain mesh only: beside a mask, hidden faces, a layer or a mirror nobody has measured it. Masked itself, or streamed: its heights come and go under the pen.)
    if (mesh.micro && (!microMatches(mesh) || mesh.micro->hasMask() || mesh.micro->focus || !doc_.sculptor.microBaseDabs || mesh.hasMask() || mesh.hasHidden() || !mesh.layers.empty() ||
                       Sculptor::copies(symmetry_).size() != 1)) return "Micro or Dynamic";
    if (doc_.sculptor.partBlend) return "more than one Part"; // (Blend across Parts, set for Smooth only)
    if (const char* why = screenFirstPlaceRefusal()) return why; // (ScreenFirstParts.cpp)
    if (renderSettings_.xray || doc_.activePartInfo().glass.active()) return "a see-through Part";
    return nullptr;
}

// One mirror plane, and only behind its switch until its row (SF_PICTURE_SYMMETRY=1). Several planes, radial copies and following a pose: as before.
std::optional<SymCopy> App::screenFirstCopy() {
    static const bool on = [] { const char* v = std::getenv("SF_PICTURE_SYMMETRY"); return v && *v == '1'; }();
    if (!on || symmetry_.radialOn() || (symmetry_.bind && bindMirror_)) return std::nullopt;
    refreshSymmetryPivot(); // (a moved Part, local axes)
    const std::vector<SymCopy> copies = Sculptor::copies(symmetry_);
    if (copies.size() != 2) return std::nullopt;
    if (!ScreenSculpt::mirrors(copies[1])) { // (never a stroke on one side alone with symmetry on: refused, today's brush takes it)
        static glm::mat3 told(0.0f);
        if (std::exchange(told, copies[1].m) != copies[1].m) SDL_Log("picture stroke: this mirror can't be painted from the picture, the mesh takes its strokes");
        return std::nullopt;
    }
    return copies[1];
}

// A session that crashes after its first stroke on the picture turns them off at the next start (rollBackPictureStrokes): a small file says it had begun to.
// Written by a thread of its own: beside ui.json, which this was part of, a scanner or a sync client can hold the file for most of a second
// (core/FileReplace.cpp waits for that), and the first press would stand still for it. True: it is on disk, or can't be.
bool App::screenFirstMark(const char* when) {
    if (pictureMarked_) return true;
    if (configDir_.empty()) return pictureMarked_ = true;
    if (!pictureMark_.valid()) {
        pictureMark_ = std::async(std::launch::async, [path = pictureMarkPath(), when] {
            static const int slow = [] { const char* v = std::getenv("SF_PICTURE_MARK_MS"); return v ? std::atoi(v) : 0; }(); // (tests: a disk that takes its time)
            const Uint64 t0 = SDL_GetTicksNS();
            if (slow > 0) std::this_thread::sleep_for(std::chrono::milliseconds(slow));
            bool ok = false;
            {
                std::ofstream f(pathFromUtf8(path), std::ios::binary | std::ios::trunc);
                f << "Strokes on the picture were in use. SculptForge removes this file when it closes.\n";
                f.flush();
                ok = bool(f);
            }
            SDL_Log("picture stroke: this session's mark %s after %.1f ms, begun with %s", ok ? "is on disk" : "could NOT be written", msSince(t0), when);
        });
    }
    if (pictureMark_.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return false;
    pictureMark_.get();
    return pictureMarked_ = true;
}

std::string App::pictureMarkPath() const { return configDir_ + "picture-strokes-in-use"; }

bool App::screenFirstWasMarked() {
    if (pictureMark_.valid()) pictureMark_.get();
    std::error_code ec;
    return !configDir_.empty() && std::filesystem::exists(pathFromUtf8(pictureMarkPath()), ec);
}

void App::screenFirstUnmark() {
    if (pictureMark_.valid()) pictureMark_.get();
    pictureMarked_ = false;
    std::error_code ec; // (one that stays, held by somebody: read only after a session that did not close)
    if (!configDir_.empty()) std::filesystem::remove(pathFromUtf8(pictureMarkPath()), ec);
}

void App::screenFirstBegin() {
    // (Either engine: a figure of a big model counts only with all of it drawn.)
    if (doc_.mesh.vertexCount() >= heavyFrom())
        SDL_Log("a stroke begins on a view of %zu triangles, %s", renderer_.lastDrawnTriangles(),
                renderer_.coarsePreviewOnly()       ? "coarse: Preview"
                : renderer_.coarseStillWanted()     ? "coarse until still"
                : renderer_.coarseDrawnClusters()   ? "coarse"
                                                    : "full detail");
    screenFirst_ = ScreenFirst::Off;
    waitingSamples_.clear();
    screenFirstAheadDrop(picture_.get());
    picture_.reset();
    if (!screenFirstOn()) {
        if (doc_.mesh.vertexCount() >= heavyFrom() && !std::exchange(pictureOffSaid_, true)) sayPictureOff();
        return;
    }
    screenFirstRestOver();
    renderer_.dropPicture();
    if (const char* why = screenFirstRefusal()) {
        pictureWhy_ = doc_.mesh.vertexCount() < heavyFrom() ? "" : why == kByProcessor ? "this graphics card" : why;
        SDL_Log("picture stroke: not this one (%s)", why);
        return;
    }
    // Its programs are made while the view rests (RendererAhead.cpp). A press before that, right after a model is opened the first time, would stand
    // still for them, 1.8 s with an empty shader cache: this one stroke goes the way it did before. (Tests press at once; SF_PICTURE_AT_ONCE=0: as for a person.)
    static const bool atOnce = [] {
        if (const char* v = std::getenv("SF_PICTURE_AT_ONCE"); v && *v) return *v != '0';
        const char* on = std::getenv("SF_SCREEN_FIRST");
        return std::getenv("SF_SCREEN_FIRST_VERTICES") || (on && *on == '1');
    }();
    if (!atOnce && !renderer_.pictureProgramsReady()) {
        pictureWhy_ = "the view was not ready";
        SDL_Log("picture stroke: not this one (its programs are still being made)");
        return;
    }
    pictureWhy_.clear();
    afterLiftFinish();
    screenFirstMark("the press"); // (doesn't wait for it)
    uiPrefs_.pictureTrial = true; // (a close from here on proves them; near the pen alone doesn't)
    screenFirst_ = ScreenFirst::Waiting;
    pictureTool_ = std::make_shared<const PressTool>(toolNow());
    picture_ = newPictureStroke();
    picture_->begun = true;
    screenFirstWaits_ = 0;
}

bool App::screenFirstReady(bool last) {
    if (screenFirst_ != ScreenFirst::Waiting) return true;
    static const int late = [] { const char* s = std::getenv("SF_PICTURE_LATE"); return s ? std::atoi(s) : 0; }(); // (tests: not before the pen has gone on so many times. Never by looks: a fast card has them all before it moves)
    if (!last && int(waitingSamples_.size()) < late) return false;
    // The picture must show the mesh as it is now, from here: else the next frame's.
    const Uint64 t0 = SDL_GetTicksNS();
    ScreenSculpt::View v;
    const bool fresh = !doc_.mesh.topologyDirty && !doc_.mesh.facesDirty && doc_.mesh.dirtyBegin >= doc_.mesh.dirtyEnd && !perf_.proxyNow;
    const bool card = !screenFirstProcessors();
    bool small = false; // (on a Micro level: its grid takes the stroke)
    const std::optional<SymCopy> copy = screenFirstCopy();
    if (fresh && screenFirstHold(v, card)) {
        const double read = msSince(t0);
        const size_t given = renderer_.pictureAheadGiven(), on = std::exchange(picture_->ahead, 0);
        const bool begun = given != 0 && on == given && picture_->pic.beganOn(v);
        if (begun) screenFirstCheck(v);
        if (begun || picture_->pic.begin(v, screenDepth_)) {
            const double deep = msSince(t0) - read;
            pictureView_ = v;
            small = !screenFirstMicroBig(picture_->pic, lastX_, lastY_, waitingSamples_.empty() ? lastStrokePressure_ : waitingSamples_.front().p0);
            pictureByCard_ = card && renderer_.pictureByDabs(v.view, v.proj);
            const double ready = msSince(t0) - read - deep;
            // (By the processor only where it may, and none that wouldn't show there, or roams for its mirror image: else the mesh takes the stroke.)
            if (!small && (pictureByCard_ || (screenFirstProcessors() && processorMay() && !renderer_.pictureOnlyByDabs() && !copy))) {
                if (pictureByCard_) picture_->pic.roam();
                if (copy && picture_->pic.mirror(*copy)) picture_->copy = copy;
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
                SDL_Log("picture stroke: %d x %d picture read in %.1f ms%s, ready in %.1f ms, moved by the %s", v.width, v.height, read, renderer_.pictureWasAhead() ? " (taken ahead)" : "", msSince(t0), pictureByCard_ ? "card" : "processor");
                SDL_Log("picture stroke: beside the picture read: its depths %.1f ms%s, the card made ready %.1f, the points %.1f", deep, begun ? " (begun ahead)" : "", ready, msSince(t0) - read - deep - ready);
                return true;
            }
        }
    }
    const bool processors = screenFirstProcessors() && !processorMay(), never = renderer_.pictureFailed() || processors; // (never: nothing to wait for)
    if (!small && !last && !never && ++screenFirstWaits_ < 5) return false;
    SDL_Log("picture stroke: %s, the mesh takes this stroke%s", small ? "a small brush on a Micro level" : "no picture to paint on", processors && !small ? " (it would go by the processor)" : "");
    renderer_.dropPicture();
    screenFirst_ = ScreenFirst::Off;
    picture_.reset();
    pictureWhy_ = small ? "this brush" : never ? "this graphics card" : "the view was not ready";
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

ScreenSculpt::Weight App::screenFirstAsks(const std::shared_ptr<const CoveredShells>& covered) const {
    return ScreenSculpt::askedOnce([c = covered](uint32_t v) { return (*c)(v) ? PictureWeights::kCovered : 1.0f; }, doc_.mesh.vertexCount());
}

// At every press: what it has for an edge. (Those begun on others' picture have what the first had.)
static void saySparse(const MeshNow* now) {
    if (now && now->sparse) SDL_Log("picture stroke: the press knows the model's coarse surfaces, %zu points", now->sparse->who.size());
    else SDL_Log("picture stroke: the press does NOT know the model's coarse surfaces: %s", now ? "not found yet, at an edge it goes by the points that came along" : "it has no reader of the mesh");
}

// The points of the mesh that go along with the strokes on this picture: about a million, and as many again round a brush too small for those.
void App::screenFirstGround() {
    const Uint64 t0 = SDL_GetTicksNS();
    picture_->press = {groundEach(doc_.mesh), screenFirstBrush(picture_->pic, lastX_, lastY_), screenFirstWeight(), false, {}, {}, {}, {}, {}};
    const size_t before = pictureTaken_.holds(doc_.mesh, picture_->press.each) ? pictureTaken_.who.size() : 0;
    // Not one with marks still waiting for the renderer: a change under the pen couldn't be told from them. That stroke is done again instead.
    const bool quiet = pictureStrokes_.empty() && !(solver_ && solver_->busy()) && !doc_.mesh.dirty() && doc_.mesh.changeStamp != 0;
    if (picture_->copy && quiet) { // (the list from aside: 5 ms for it at most; without it the stroke is done again with it at the lay)
        if (pictureTwinsAhead_.making.valid() && !twinsHeld() && pictureTwinsAhead_.making.wait_for(std::chrono::milliseconds(5)) == std::future_status::ready) screenFirstTwinsTaken();
        if (pictureTwins_ && pictureTwins_->fits(doc_.mesh, *picture_->copy)) picture_->press.twins = pictureTwins_, ++pictureTwinPresses_;
    }
    // Covered faces of another shell are out of the dabs' planes here and of their moves at the lay (ScreenSculptCover.h).
    picture_->covered.reset();
    picture_->points = std::make_shared<PicturePoints>();
    picture_->now = std::make_shared<MeshNow>(doc_.mesh, dabSettings().backfaceCulling, screenFirstWeight());
    if (pictureSparse_ && quiet && pictureSparse_->of(doc_.mesh)) picture_->now->sparse = pictureSparse_->made();
    saySparse(picture_->now.get());
    const bool known = doc_.sculptor.shellsKnown(doc_.mesh);
    const Uint64 t1 = SDL_GetTicksNS();
    const std::shared_ptr<const Shells> shells = doc_.sculptor.pressShells(doc_.mesh);
    if (!known) SDL_Log("picture stroke: the model's pieces were not all found before the press: %.1f ms", msSince(t1));
    if (shells) {
        const auto depth = std::make_shared<const std::vector<float>>(screenDepth_);
        const ScreenSculpt::Dab& at = *picture_->press.brush;
        const float brush = brushInMesh(pictureView_, *depth, at.x, at.y, at.radius);
        const CoveredSides sides = coveredSides(doc_.mesh, doc_.bvh, pictureView_, depth, shells, brush, picture_->copy ? &*picture_->copy : nullptr);
        picture_->covered = sides.own, picture_->coveredImage = sides.image;
        // Point by point as the brush comes to them, where the mesh stands still till the lift. Else nothing is asked: that stroke is done again, and asks then.
        if (quiet)
        {
            picture_->press.atReach = screenFirstAsks(picture_->covered);
            if (picture_->coveredImage) picture_->press.imageAtReach = screenFirstAsks(picture_->coveredImage);
        }
    }
    // (A new picture: nothing is being laid, so the mesh can be asked, until this stroke's own laying begins.)
    picture_->from = screenFirstPickFrom(picture_->pic);
    if (quiet)
        picture_->pic.pickWith(picture_->pick = std::make_shared<PicturePick>(picture_->from, doc_.mesh, doc_.bvh, picture_->press.weight, picture_->press.atReach, picture_->press.imageWeight, picture_->press.imageAtReach));
    else
        picture_->pic.doubt();
    picture_->pic.ground(doc_.mesh, picture_->press, &pictureTaken_);
    pictureTakenAll_ = false;
    const char* const freeMb = std::getenv("SF_PICTURE_FREE_MB"); // (tests: a machine with so much free)
    PictureMemory::shared().press(freeMb && *freeMb ? size_t(std::max(1, std::atoi(freeMb))) << 20 : availableMemoryBytesCached());
    if (quiet && !picture_->covered) screenFirstLayAhead(); // (beside covered faces the weights are only whole at the lay)
    SDL_Log("picture stroke: %zu points of the model go along, taken in %.1f ms (%zu read before the press; by %.1f ms all over, %.1f denser ones, %.1f of no triangle, %.1f end)", picture_->pic.groundPoints(), msSince(t0), before,
            double(picture_->pic.groundMs()[0]), double(picture_->pic.groundMs()[1]), double(picture_->pic.groundMs()[2]), double(picture_->pic.groundMs()[3]));
    static const bool log = std::getenv("SF_STROKE_LOG") != nullptr;
    const float* m = picture_->pic.denserMs();
    if (log)
        SDL_Log("picture stroke: denser ones by piece: enough of them? %.1f ms, counted %.1f, walked %.1f, listed %.1f, outside %.1f, room %.1f, filled %.1f", double(m[0]), double(m[1]), double(m[2]), double(m[3]), double(m[4]),
                double(m[5]), double(m[6]));
}

void App::screenFirstLayAhead() {
    if (!screenFirstAheadBegin(false)) picture_->laidAhead = PictureStroke::Ahead::Never;
}

bool App::screenFirstAheadBegin(bool again) {
    if (doc_.mesh.micro) return false; // (its points hang on their neighbours at every dab: Ride)
    const char* const set = std::getenv("SF_PICTURE_LAY_AHEAD"); // (tests: 0, without)
    const bool off = set && *set == '0';
    static const int asked = [] { const char* v = std::getenv("SF_PICTURE_LAY_AHEAD_THREADS"); return v ? std::atoi(v) : 0; }(); // (to measure)
    constexpr size_t kLeast = size_t(2) << 30; // free, or none of it
    if (const size_t free = availableMemoryBytesCached(); off || (free && free < kLeast)) return false;
    if (!pictureAhead_) pictureAhead_ = std::make_unique<LayAheadWorker>(asked > 0 ? asked : LayAheadWorker::threadsFor(ThreadPool::shared().threads()));
    LayAheadWorker::Stroke s;
    s.held = picture_, s.mesh = &doc_.mesh;
    s.image = picture_->pic.image(); // (as long as picture_; done again it has the same)
    // What a mask and hidden faces hold is held in what is laid ahead too: as screenFirstLay has it, for the same mesh. (Nothing held: no list.)
    s.weigh = [p = picture_.get(), mesh = &doc_.mesh] { // (p: `held` keeps it)
        p->weights.begin(*mesh), p->weighed = true;
        return p->weights.list();
    };
    s.shows = picture_->pick || again; // (the pen's ray and the planes' normals start from it: PicturePick::ahead)
    if (again) {
        const PictureStroke& p = *picture_;
        picture_->againPick = std::make_shared<PicturePick>(p.from, doc_.mesh, doc_.bvh, p.press.weight, p.press.atReach, p.press.imageWeight, p.press.imageAtReach);
        s.anew = [how = p.pic.anew(), press = p.press, cast = screenFirstCast(p.from.pick.culling), pick = p.againPick, mesh = &doc_.mesh](ScreenSculpt& to, const std::vector<ScreenSculpt::Dab>& first) {
            return how.begin(to, first, *mesh, press, cast, pick) == ScreenSculpt::Again::Done;
        };
        s.tell = [pick = p.againPick](std::shared_ptr<const LayAhead::Seen> seen) { pick->ahead(std::move(seen)); };
    }
    s.account = &PictureMemory::shared();
    if (s.shows) s.beside = [maker = std::make_shared<RayBoxesMaker>(doc_.mesh, doc_.bvh)](const LayAhead::Seen* before, const LayAhead::Seen& now, const std::function<bool()>& unread) {
        auto boxes = maker->make(before, now, unread);
        PictureMemory::shared().has(PictureMemory::Kind::Boxes, RayBoxes::kept(boxes.get(), before));
        return boxes;
    };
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

// A second after the last stroke, never between two quick ones: the next would only take the same pages again, and may not wait for the allocator's lock.
void App::screenFirstGiveBack() {
    constexpr size_t kLeast = size_t(32) << 20;
    constexpr double kStill = 1.0;
    static const bool off = [] { const char* v = std::getenv("SF_PICTURE_GIVE_BACK"); return v && *v == '0'; }(); // (to measure what it would be without)
    if (off || !pictureAhead_ || pictureAhead_->owed() < kLeast) return;
    if (screenFirst_ != ScreenFirst::Off || picture_ || !pictureStrokes_.empty() || !pictureOnMesh_.empty() || drag_ != Drag::None || holdingPointer_ || strokeDraining() || solverBusy() || afterLiftBusy()) {
        pictureStillAt_ = 0.0; // (the frame after it is done asks again)
        return;
    }
    const double now = double(SDL_GetTicksNS()) * 1e-9;
    if (pictureStillAt_ == 0.0) pictureStillAt_ = now;
    if (const double left = pictureStillAt_ + kStill - now; left > 0.0) return redrawIn(left + 0.01);
    pictureStillAt_ = 0.0;
    pictureAhead_->giveBack([this] {
        const Uint64 t0 = SDL_GetTicksNS();
        const size_t bytes = trimProcessMemory();
        SDL_Log("picture stroke: at rest: %.0f MB of what strokes laid ahead left behind given back in %.1f ms", double(bytes) * 1e-6, msSince(t0));
        ++pictureGivenBack_;
    });
}

// Whoever changes the mesh ends the stroke first (settleStrokes, screenFirstUndo), and that waits for the thread. If somebody marked it all the same (a panel, another
// level of detail shown), the thread stops reading here, and the stroke is laid whole once the pen has lifted.
void App::screenFirstAheadGuard() {
    if (!pictureAhead_ || !pictureAhead_->reads()) return; // (first: once a stroke is taken to be laid, the marks are that thread's)
    if (!doc_.mesh.dirty() && !doc_.mesh.facesDirty) return; // (hiding faces marks no point)
    const void* const held = pictureAhead_->dropReader();
    if (!held) return;
    ++pictureAheadCaught_;
    const auto whole = [&](PictureStroke* p) { // (its weights too: made of the mask and the hidden faces as they were before the mark)
        if (p == held) p->laidAhead = PictureStroke::Ahead::Never, p->weights = {}, p->weighed = false;
    };
    whole(picture_.get());
    for (const auto& p : pictureStrokes_) whole(p.get());
    SDL_Log("picture stroke: WRONG: the mesh was marked while a stroke was laid ahead on it; that one is laid whole at its lift");
}

void App::screenFirstAway() {
    if (screenFirst_ != ScreenFirst::Off || picture_ || pictureRest_ || !pictureStrokes_.empty() || !pictureOnMesh_.empty() || renderer_.pictureStands() || renderer_.pictureBytes() == 0) return;
    SDL_Log("picture stroke: the window is away, %.0f MB of the card's memory given back", double(renderer_.pictureBytes()) * 1e-6);
    renderer_.forgetPicture();
    pictureSpare_.reset(), screenDepth_ = {}, pictureGoneAt_ = 0.0;
}

// Seconds without a picture until its memory is given back (tests: less).
static double pictureKeep() {
    static const double keep = [] { const char* v = std::getenv("SF_PICTURE_KEEP_S"); return v && *v ? std::max(std::atof(v), 0.0) : 20.0; }();
    return keep;
}

void App::screenFirstNear() {
    const glm::vec2 at(mouseX_, mouseY_);
    const double now = double(SDL_GetTicksNS()) * 1e-9;
    if (at != pictureNear_ && canvasRect().contains(at.x, at.y) && !ImGui::GetIO().WantCaptureMouse) pictureNearAt_ = now, pictureNearFrames_ = std::max(pictureNearFrames_, 1);
    pictureNear_ = at;
    if (pictureNearAt_ == 0.0 || now - pictureNearAt_ > pictureKeep()) return; // (long still, or elsewhere)
    // When a stroke could be a picture's: the same rests as for its points (screenFirstGather), and a brush it takes.
    if (!screenFirstOn() || doc_.mesh.vertexCount() < heavyFrom() || screenFirst_ != ScreenFirst::Off || picture_ || pictureRest_ || !pictureStrokes_.empty() || !pictureOnMesh_.empty() ||
        renderer_.pictureStands() || drag_ != Drag::None || strokeDraining() || paintMode_ || (solver_ && solver_->busy()) || screenFirstRefusal(true) ||
        afterLiftBusy() || // (a stroke on its way to the card: the picture would be one without it)
        !screenFirstTakes(activeBrush())) {
        pictureNearFrames_ = 0, pictureNearWorst_ = pictureNearFrame_ = 0.0, pictureNearLast_ = 0;
        return;
    }
    if (renderer_.strokeProgramsWantFrame() && !renderer_.pictureProgramsReady()) return; // (first the programs, from their one list: RendererAhead.cpp; those frames come by themselves)
    const Uint64 t0 = SDL_GetTicksNS();
    if (pictureNearLast_) pictureNearFrame_ = std::max(pictureNearFrame_, double(t0 - pictureNearLast_) * 1e-6); // (the card's share of a piece is in the frame after it)
    pictureNearLast_ = 0;
    glm::ivec2 pixels{0};
    bool all = renderer_.pictureAtHand(pixels);
    if (all && pixels.x > 0 && pixels.y > 0) { // (then the processor's side of it)
        const size_t n = size_t(pixels.x) * size_t(pixels.y);
        if (screenDepth_.size() < n) screenDepth_.assign(n, 1.0f), all = false;
        else {
            if (!pictureSpare_) pictureSpare_ = std::make_shared<PictureStroke>();
            all = pictureSpare_->pic.reserve(n);
        }
    }
    if (!all) {
        ++pictureNearFrames_, pictureNearWorst_ = std::max(pictureNearWorst_, msSince(t0)), pictureNearLast_ = t0;
        return redrawIn(0.0);
    }
    if (pictureNearFrames_ > 1)
        SDL_Log("picture stroke: the pen is near, %.0f MB of the card's memory taken in %d frames, the longest %.1f ms, its own piece at most %.1f ms", double(renderer_.pictureBytes()) * 1e-6, pictureNearFrames_ - 1, pictureNearFrame_, pictureNearWorst_);
    pictureNearFrames_ = 0, pictureNearWorst_ = pictureNearFrame_ = 0.0;
    // And the picture itself, while the view rests: its depths are what a press waits for longest.
    const Mesh& mesh = doc_.mesh;
    const bool fresh = !mesh.topologyDirty && !mesh.facesDirty && mesh.dirtyBegin >= mesh.dirtyEnd && !perf_.proxyNow && !perf_.movingNow;
    if (!fresh) return;
    const bool marked = screenFirstMark("the pen near");
    if (!renderer_.pictureAhead(camera_, screenFirstShown(), now, screenDepth_)) return redrawIn(0.0);
    // Its depths are there: a stroke begins on them now, in a frame of its own, and the press finds that done.
    ScreenSculpt::View v;
    const size_t number = renderer_.pictureAheadReady(v.width, v.height);
    if (number == 0 || number == pictureEmpty_ || pictureSpare_.use_count() != 1) return; // (use_count: 0 while there is none)
    const bool begun = pictureSpare_->ahead == number;
    if (!begun && std::exchange(pictureBegins_, number) != number) return redrawIn(0.0);
    const Camera here = partCamera(); // (as screenFirstHold)
    v.view = here.view(), v.proj = here.projection();
    const Uint64 t1 = SDL_GetTicksNS();
    if (begun) { // Then the card's side of that, a piece a frame: the first press spent 5 ms of its frame on it.
        if (screenFirstProcessors() || pictureCardBegun_ == number) return;
        if (!marked) return redrawIn(0.0); // (the card works for a stroke from here on: a crash must find the mark)
        const bool all = renderer_.pictureByDabsAhead(v.view, v.proj, int(std::ceil(3.0f * radiusPx_)) + 16); // (a dab's box, and half as much again for the pen's way)
        const double ms = msSince(t1);
        pictureCardMs_ = std::max(pictureCardMs_, ms), ++pictureCardFrames_;
        if (!all) return redrawIn(0.0);
        pictureCardBegun_ = number;
        if (renderer_.pictureBegunPieces() == PictureSurface::kPieces) // (else there was nothing to begin, or no way to)
            SDL_Log("picture stroke: number %zu taken at rest is begun on the card, in %d frames, the longest piece %.1f ms", number, pictureCardFrames_, pictureCardMs_);
        pictureCardMs_ = 0.0, pictureCardFrames_ = 0;
        return;
    }
    if (pictureSpare_->ahead && pictureSpare_->ahead != pictureCardBegun_ && !screenFirstProcessors())
        SDL_Log("picture stroke: number %zu taken at rest let go before it was begun on the card: number %zu is there", pictureSpare_->ahead, number);
    pictureSpare_->ahead = pictureSpare_->pic.begin(v, screenDepth_) ? number : 0;
    if (!pictureSpare_->ahead) pictureEmpty_ = number;
    else SDL_Log("picture stroke: number %zu taken at rest has its depths begun in %.1f ms", number, msSince(t1)), redrawIn(0.0);
}

// SF_PICTURE_AHEAD=check: begun now, is it the same?
void App::screenFirstCheck(const ScreenSculpt::View& v) {
    static const bool check = [] { const char* e = std::getenv("SF_PICTURE_AHEAD"); return e && std::string_view(e) == "check"; }();
    if (!check) return;
    ScreenSculpt now;
    now.begin(v, screenDepth_);
    SDL_Log("picture stroke: its depths begun ahead beside begun now: %s", now.sameStart(picture_->pic) ? "alike to the bit" : "NOT THE SAME");
}

// The model as the frames show it, beside the view: 0 while it is changing.
uint64_t App::screenFirstShown() const {
    if (!pictureStrokes_.empty()) { // (the solver thread has the mesh till the last of them is laid: whoever asks then has to do without)
        SDL_Log("picture stroke: WRONG: the mesh was asked for a picture taken at rest while strokes are being laid");
        return 0;
    }
    if (doc_.mesh.dirty() || doc_.mesh.changeStamp == 0) return 0;
    uint64_t h = screenFirstScene();
    const auto add = [&](uint64_t v) { h = (h ^ v) * 1099511628211ull; };
    add(uint64_t(doc_.undo.undoCount())), add(doc_.mesh.changeStamp), add(doc_.mesh.vertexCount());
    add(renderer_.viewCoarse()); // (taken of the coarse view, it isn't the picture of the full one that followed)
    for (const Part& p : doc_.parts) add(p.data ? p.data->mesh.changeStamp : 0);
    return h ? h : 1;
}

void App::screenFirstForget() {
    if (pictureRest_ && !screenFirstOn()) screenFirstRestOver(); // (turned off by a test while the last picture stood)
    if (const int part = pictureUndone_.empty() || !pictureUndone_.back()->after ? -2 : doc_.partIndex(pictureUndone_.back()->part);
        part == -1 || (part >= 0 && pictureUndone_.back()->forgotten != doc_.partUndo(part).forgotten()))
        pictureUndone_.clear(); // (no way leads back to them)
    const double keep = pictureKeep();
    if (screenFirst_ != ScreenFirst::Off || picture_ || pictureRest_ || !pictureStrokes_.empty() || !pictureOnMesh_.empty() || renderer_.pictureStands() || renderer_.pictureBytes() == 0) {
        pictureGoneAt_ = 0.0;
        return;
    }
    const double now = double(SDL_GetTicksNS()) * 1e-9;
    if (pictureGoneAt_ == 0.0) pictureGoneAt_ = now;
    if (lastInputFinger_ && screenFirstOn()) return; // (nothing says that a finger is coming: kept while the window is there)
    if (const double left = std::max(pictureGoneAt_, pictureNearAt_) + keep - now; left > 0.0 && screenFirstOn()) return redrawIn(left + 0.01);
    SDL_Log("picture stroke: no picture for %.0f s, %.0f MB of the card's memory given back", now - pictureGoneAt_, double(renderer_.pictureBytes()) * 1e-6);
    renderer_.forgetPicture();
    pictureSpare_.reset(), screenDepth_ = {}, pictureGoneAt_ = 0.0;
}

void App::screenFirstSparse(bool looks) {
    const Mesh& mesh = doc_.mesh;
    if (!screenFirstOn() || mesh.vertexCount() < heavyFrom()) {
        if (pictureSparse_) pictureSparse_.reset(), PictureMemory::shared().has(PictureMemory::Kind::Sparse, 0);
        return;
    }
    // (While strokes are laid the mesh is the solver thread's.)
    const bool up = drag_ == Drag::None || drag_ == Drag::Orbit || drag_ == Drag::Pan || drag_ == Drag::Zoom || drag_ == Drag::Roll || drag_ == Drag::NavWidget;
    if (!up || screenFirst_ != ScreenFirst::Off || picture_ || !pictureStrokes_.empty() || (solver_ && solver_->busy()) || strokeDraining() || doc_.sculptor.strokeActive()) return;
    if (mesh.trianglesDirty() || mesh.triangleStamp == 0 || !mesh.hasRings()) return;
    if (!pictureSparse_) pictureSparse_ = std::make_unique<SparseSearch>();
    if (!pictureSparse_->of(mesh)) PictureMemory::shared().has(PictureMemory::Kind::Sparse, 0), pictureSparse_->begin(mesh);
    if (!looks || pictureSparse_->made()) return;
    if (!pictureSparse_->step(mesh, 1.5)) return redrawIn(0.0);
    const SparsePoints& made = *pictureSparse_->made();
    const SparseSearch::Figures& f = pictureSparse_->figures();
    PictureMemory::shared().has(PictureMemory::Kind::Sparse, made.who.capacity() * sizeof(uint32_t));
    SDL_Log("picture stroke: the coarse surfaces found in %.0f ms, %zu points of %zu kinds kept; in %zu frames, %.1f ms in all, %.2f in one at most", made.ms, made.who.size(), made.kinds.size(), f.steps, f.ms, f.most);
}

bool App::screenFirstGather() {
    const Mesh& mesh = doc_.mesh;
    if (!screenFirstOn() || mesh.vertexCount() < heavyFrom()) {
        if (pictureTaken_.each) pictureTaken_ = {};
        pictureTakenAll_ = false;
        return false;
    }
    // (While strokes are laid the mesh is the solver thread's: not even a look at its marks. While their picture stands the next stroke goes on from it and
    // needs none, and the frames have the last one's work.)
    if (screenFirst_ != ScreenFirst::Off || picture_ || pictureRest_ || !pictureStrokes_.empty() || (solver_ && solver_->busy()) || drag_ != Drag::None || strokeDraining() || doc_.sculptor.strokeActive()) return false;
    if (!pictureTaken_.holds(mesh, groundEach(mesh))) {
        pictureTaken_ = {}, pictureTakenAll_ = false;
        if (mesh.dirty() || mesh.facesDirty || mesh.changeStamp == 0 || mesh.normals.size() != mesh.vertexCount()) return false; // (not with the renderer yet)
    }
    // (Whatever the brush: what a stroke is made of is set at its press, so after a Smooth it is still the Smooth's.)
    const bool known = doc_.sculptor.shellsKnown(mesh);
    if ((known && pictureTakenAll_ && pictureTaken_.makeRoom(0)) || paintMode_ || screenFirstRefusal(true, true)) return false;
    // (With a mirror on, only the pieces: they are the triangles' alone, and it is often turned off right before the stroke.)
    const bool points = !screenFirstRefusal(true);
    if (!points && known) return false;
    if (points && !pictureTakenAll_) {
        if (pictureTaken_.each == 0) pictureTaken_.start(mesh, groundEach(mesh));
        pictureTakenAll_ = pictureTaken_.take(mesh, size_t(1) << (pictureTaken_.held ? 16 : 17)); // (some 2 ms)
        redrawIn(0.0);
        return true;
    }
    if (mesh.dirty()) return false;
    // Then the model's connected pieces, which a press needs too and which are found once for these triangles: some 2 ms a frame as well.
    // (Before the room: a press without them waits up to 20 ms, one without the room 3.)
    if (!known) {
        const Uint64 t0 = SDL_GetTicksNS();
        bool all = false;
        while (!(all = doc_.sculptor.shellsAhead(mesh, size_t(1) << 19)) && msSince(t0) < 2.0) {}
        if (!all) {
            redrawIn(0.0);
            return true;
        }
    }
    if (points && !pictureTaken_.makeRoom(size_t(1) << 16)) { // (2.4 MB a frame)
        redrawIn(0.0);
        return true;
    }
    return false; // (done: nobody else asks for the next frame)
}

bool App::screenFirstDab(float x, float y, float pressure, float share) {
    const DabSettings st = pictureLiftSettings_ ? *pictureLiftSettings_ : dabSettings();
    if (pressure < 0.0f) pressure = strokePressure();
    pressure = st.pressureCurve.apply(pressure);
    const CanvasRect c = pictureLiftCanvas_ ? *pictureLiftCanvas_ : canvasRect();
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
    d.share = share; // (ScreenSculpt::pen: the way since the last call, as the path has it; at the press whatever)
    lastDabScreen_ = glm::vec2(x, y);
    const Uint64 t0 = SDL_GetTicksNS();
    std::optional<PenFirst> first; // (a stroke's first dab: a lay that gives way waits between its blocks)
    if (picture_->pic.dabs() == 0) first.emplace();
    if (pictureAhead_ && picture_->pick) picture_->pick->ahead(pictureAhead_->seen(picture_.get()));
    if (testPictureDabMs_ > 0) SDL_Delay(uint32_t(testPictureDabMs_));
    // (Spray: whole dabs at the mesh's spacing, each with its own place and size)
    d.share = st.strokeType == StrokeType::Spray ? 1.0f : d.share;
    const bool hit = st.strokeType == StrokeType::Spray ? picture_->pic.dab(ScreenSculpt::sprayed(d, spray_.next(st.radiusPx, st.sprayScatter), scale)) : picture_->pic.pen(d);
    screenFirstAheadNext();
    if (pictureAhead_ && picture_->laidAhead != PictureStroke::Ahead::Again) {
        const PictureStroke* p = picture_.get();
        if (p->pic.stand()) pictureAhead_->feed(p, p->pic.settled(pictureAhead_->fed(p)));
        else pictureAhead_->drop(p); // (its planes come from the mesh at the lay, so none of it is settled)
    }
    const double ms = msSince(t0);
    picture_->dabMs += ms, picture_->frameMs += ms;
    picture_->dearestMs = std::max(picture_->dearestMs, ms), picture_->over50 += ms > 50.0, picture_->over100 += ms > 100.0;
    return hit;
}

static std::atomic<std::chrono::steady_clock::time_point> twinsBegun{}; // when the thread below had its turn (for the log; not App's: it may end after that)

// The mirrored points' list (ScreenSculpt::twins), made away from the pen: the mesh is copied 2 ms a frame, the list made from the copy on a thread of its own
// with its own few threads. A list from before a change is never wrong (Twins::at looks at the points), only short of pairs.
void App::screenFirstTwins() {
    PictureTwinsAhead& a = pictureTwinsAhead_;
    // (While strokes are laid the mesh, and the list, are the solver thread's.)
    if (!pictureStrokes_.empty() || (solver_ && solver_->busy())) return;
    if (a.making.valid()) {
        if (!twinsHeld() && a.making.wait_for(std::chrono::seconds(0)) == std::future_status::ready) screenFirstTwinsTaken();
        else redrawIn(0.05);
        return;
    }
    const Mesh& mesh = doc_.mesh;
    const std::optional<SymCopy> copy = screenFirstOn() && mesh.vertexCount() >= heavyFrom() ? screenFirstCopy() : std::nullopt;
    const auto drop = [&a] { a.positions = {}, a.used = {}, a.change = 0; };
    if (!copy) return drop();
    if (screenFirst_ != ScreenFirst::Off || picture_ || drag_ != Drag::None || strokeDraining() || doc_.sculptor.strokeActive() || mesh.dirty() || mesh.trianglesDirty() || mesh.changeStamp == 0) return;
    if (pictureTwins_ && pictureTwins_->fits(mesh, *copy)) {
        // (undo or redo back to a position the list is whole at: kept, not made anew. Only when the history has moved: a layer's slider moves the mesh
        // without a step, at a position that was whole.)
        if (const uint64_t at = doc_.undo.revision(); at != pictureTwinsRevision_) {
            pictureTwinsRevision_ = at;
            if (std::find(pictureTwinsAtSteps_.begin(), pictureTwinsAtSteps_.end(), doc_.undo.topSeq()) != pictureTwinsAtSteps_.end()) pictureTwinsAt_ = mesh.changeStamp;
        }
        if (pictureTwinsAt_ == mesh.changeStamp) return drop();
    }
    if (const char* v = std::getenv("SF_PICTURE_TWINS"); v && *v == '0') return; // (tests: none is made at rest, so a press comes before it)
    // Only after 1 s without a pen: a list made between two strokes of a hand would mostly be thrown away.
    const Uint64 quiet = SDL_GetTicksNS() - std::max<Uint64>(lastPenNs_, liftAt_);
    if (quiet < SDL_NS_PER_SECOND) return redrawIn(double(SDL_NS_PER_SECOND - quiet) * 1e-9);
    const Uint64 t0 = SDL_GetTicksNS();
    const size_t n = mesh.vertexCount();
    if (a.change != mesh.changeStamp || a.stamp != mesh.triangleStamp || a.copy.m != copy->m || a.copy.pivot != copy->pivot) {
        a.positions.clear(), a.used.clear(), a.positions.reserve(n), a.used.reserve(n);
        a.copy = *copy, a.change = mesh.changeStamp, a.stamp = mesh.triangleStamp, a.frames = 0, a.ms = a.worst = 0.0;
    }
    while (a.positions.size() < n && msSince(t0) < 2.0) {
        const size_t from = a.positions.size(), to = std::min(n, from + (size_t(1) << 16));
        a.positions.insert(a.positions.end(), mesh.positions.begin() + from, mesh.positions.begin() + to);
        for (size_t v = from; v < to; ++v) {
            const auto ring = mesh.neighbors(uint32_t(v));
            a.used.push_back(ring.begin() != ring.end());
        }
    }
    const double took = msSince(t0);
    ++a.frames, a.ms += took, a.worst = std::max(a.worst, took);
    if (a.positions.size() == n) {
        a.askedAt = std::chrono::steady_clock::now();
        a.making = std::async(std::launch::async, [positions = std::move(a.positions), used = std::move(a.used), copy = a.copy, stamp = a.stamp] {
            const auto t1 = std::chrono::steady_clock::now(); // (SDL's clock starts anew when the app closes, and this may end after that)
            LowerThreadPriority lower;
            ThreadPool own(std::max(1, ThreadPool::shared().threads() / 2)); // (the frame's work never waits for this one's, or goes on one thread for it)
            PoolInstead beside(own);
            auto made = ScreenSculpt::twins(positions, used, copy, stamp);
            SDL_Log("picture stroke: twins made at rest in %.1f ms on %d threads, %.0f MB kept, %.0f MB while made", std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t1).count(), own.threads(), double(made->of.size()) * sizeof(uint32_t) * 1e-6,
                    double(positions.size()) * (sizeof(glm::vec3) + 1 + (made->exact ? 2 + 2 * sizeof(uint32_t) : 1 + 3 * sizeof(uint32_t))) * 1e-6);
            twinsBegun = t1;
            return made;
        });
        a.positions = {}, a.used = {};
    }
    redrawIn(0.0);
}

void App::screenFirstTwinsTaken() {
    std::shared_ptr<const ScreenSculpt::Twins> made = pictureTwinsAhead_.making.get();
    // Of a model that is gone by now, while a lay has made this one's: that one stays.
    if (const std::optional<SymCopy> copy = picture_ ? picture_->copy : screenFirstCopy(); copy && pictureTwins_ && pictureTwins_->fits(doc_.mesh, *copy) && !(made && made->fits(doc_.mesh, *copy))) {
        SDL_Log("picture stroke: twins made at rest for a model that is gone, the ones there kept");
        return;
    }
    pictureTwins_ = std::move(made);
    pictureTwinsAt_ = pictureTwinsAhead_.change;
    pictureTwinsAtSteps_.clear(), pictureTwinsRevision_ = doc_.undo.revision();
    if (pictureTwinsAt_ == doc_.mesh.changeStamp) pictureTwinsAtSteps_.push_back(doc_.undo.topSeq());
    const auto since = [asked = pictureTwinsAhead_.askedAt](std::chrono::steady_clock::time_point t) { return std::chrono::duration<double, std::milli>(t - asked).count(); };
    SDL_Log("picture stroke: the mesh copied for the twins in %d frames, %.1f ms in all, the longest %.1f; the list begun %.1f ms after it was asked for, taken over after %.1f", pictureTwinsAhead_.frames, pictureTwinsAhead_.ms,
            pictureTwinsAhead_.worst, since(twinsBegun.load()), since(std::chrono::steady_clock::now()));
}

void App::screenFirstShow() {
    if (const char* v = pictureHoldOver_ ? nullptr : std::getenv("SF_PICTURE_HOLD")) { // (tests)
        int stages = 0, bit = 1;
        for (const char* stage : {"moved", "packing", "packed", "back", "moving", "starts", "right"}) stages |= std::strstr(v, stage) ? bit : 0, bit *= 2;
        pictureHold_ = stages;
    }
    meshReadForTests();
    screenFirstSparse(!screenFirstGather());
    screenFirstTwins();
    const bool landing = afterLiftBusy(); // (also in the frame of the swap: the card copies the whole stroke there, and the scene drawn behind it made 34 ms of 25)
    afterLiftStep();
    screenFirstNear();
    screenFirstForget();
    screenFirstGiveBack();
    if (pictureRest_) {
        const Mesh& mesh = doc_.mesh;
        PictureRest now;
        now.sameMesh = doc_.undo.undoCount() == pictureRestUndo_ && mesh.changeStamp == pictureRestMesh_ && (mesh.micro ? mesh.micro->revision : 0) == pictureRestHeights_ && !mesh.dirty() && !mesh.facesDirty; // (hiding faces marks no point)
        now.sameView = renderer_.pictureStands() && screenFirstSameView() && screenFirstScene() == pictureRestScene_; // (the picture shows the other Parts too)
        now.busy = landing || afterLiftBusy() || !pictureOnMesh_.empty();
        now.owed = renderer_.coarsePendingClusters() > 0;
        now.syncMs = syncMs_, now.strokes = pictureRest_->pic.strokesOn(), now.frames = pictureRestFrames_++;
        if (now.stays()) {
            redrawIn(0.0);
        } else {
            const glm::ivec2 drawn = renderer_.pictureFrames();
            SDL_Log("picture stroke: drawn in %d frames, %d of them whole", drawn.x, drawn.y);
            SDL_Log("picture stroke: the scene again after %d frames of the picture, %d strokes on it (%s)", now.frames, now.strokes, !now.sameMesh ? "the mesh is another" : !now.sameView ? "the view is another" : now.strokes >= PictureRest::kStrokes ? "strokes enough" : now.frames >= PictureRest::kMost ? "long enough" : "nothing left to do");
            afterLiftAtOnce_ += landing && !afterLiftBusy() && now.sameMesh && now.sameView;
            screenFirstRestOver();
        }
    }
    if (screenFirst_ != ScreenFirst::Painting) return;
    if (!pictureEnds_ && (pictureLiftTurned_ || !screenFirstSameView())) { // (the view moved under the pen: the stroke ends there)
        // The pen is up and only the camera has moved: the dabs still waiting go on by the frame's budget, on the view they were drawn on (drainStrokeDabs).
        if (pictureLiftWaits_ && doc_.activePartInfo().id == screenFirstPart_ && doc_.activePartInfo().transform == screenFirstPlace_) {
            pictureLiftTurned_ = true;
            picture_->worstMs = std::max(picture_->worstMs, std::exchange(picture_->frameMs, 0.0)); // (nothing is shown of it, a frame is over all the same)
            redrawIn(0.0);
            return;
        }
        const Camera now = camera_;
        if (doc_.mesh.micro) camera_ = screenFirstCamera_; // (laid in here, on the view it was drawn on)
        if (screenFirstRelease() && drag_ == Drag::Stroke) drag_ = Drag::None; // (any other drag is a new one: the stroke was catching up)
        if (doc_.mesh.micro) screenFirstFlush();
        camera_ = now;
        return;
    }
    const Uint64 t0 = SDL_GetTicksNS();
    const auto took = [&] {
        const double ms = msSince(t0);
        picture_->shownMs += ms, picture_->dearestShownMs = std::max(picture_->dearestShownMs, ms);
        picture_->worstMs = std::max(picture_->worstMs, std::exchange(picture_->frameMs, 0.0) + ms);
    };
    picture_->pic.holdShown(!dabQueue_.empty());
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
    p->begun = false, p->pick.reset(); // (p->ahead: its picture may be this press's)
    p->covered.reset(), p->coveredImage.reset(), p->copy.reset(), p->now.reset();
    p->laidAhead = PictureStroke::Ahead::No, p->againPick.reset(), p->weights = {}, p->weighed = false, p->lookedAt = 0;
    p->lay = std::make_shared<PictureStroke::Lay>(), p->goesBack.reset(), p->after.reset();
    p->dabMs = p->shownMs = p->frameMs = p->worstMs = p->dearestMs = p->dearestShownMs = 0.0, p->over50 = p->over100 = 0, p->lift = 0;
    p->taken = ThreadPool::takenHere();
    p->number = ++pictureNumber_;
    return p;
}

// Before each frame: what the mesh on the card does not have yet. The picture shows its own view; any other moves the mesh by these.
void App::screenFirstWaiting() {
    std::vector<uint64_t> now;
    if (!renderer_.pictureStands() || !screenFirstSameView())
        for (const auto* list : {&pictureOnMesh_, &pictureStrokes_}) // oldest first
            for (const auto& p : *list)
                if (!p->goesBack) now.push_back(p->number);
    const bool catchingUp = pictureLiftTurned_ && picture_ && picture_->pic.dabs() > 0; // (the stroke whose dabs still come: another drawing with each of them)
    if (catchingUp) now.push_back(picture_->number + (uint64_t(picture_->pic.dabs()) << 40));
    if (undoBroken() == 2) now.clear();
    if (!now.empty()) renderer_.setWaitingOnMesh(pictureOnMesh_.size()); // (the same strokes, one of them on the mesh since)
    if (now == pictureWaiting_) return;
    std::vector<const ScreenSculpt*> strokes;
    if (!now.empty())
        for (const auto* list : {&pictureOnMesh_, &pictureStrokes_})
            for (const auto& p : *list)
                if (!p->goesBack) strokes.push_back(&p->pic);
    if (!now.empty() && catchingUp) strokes.push_back(&picture_->pic);
    const Uint64 t0 = SDL_GetTicksNS();
    const ScreenSculpt::Waiting w = ScreenSculpt::waiting(strokes);
    renderer_.setWaiting(doc_.meshKey(doc_.activePart), w, now.empty() ? 0 : pictureOnMesh_.size()); // (the mesh on the card: a linked copy shares it)
    if (catchingUp || pictureHanded_.times) { // (each dab, and the frame of the last one, when the stroke is a finished one)
        const double ms = msSince(t0);
        auto& h = pictureHanded_;
        h.worst = std::max(h.worst, ms), h.sum += ms, ++h.times, h.strokes = std::max(h.strokes, strokes.size()), h.most = std::max(h.most, w.data.size());
        if (catchingUp) h.dabs = size_t(picture_->pic.dabs());
        else {
            SDL_Log("picture stroke: caught up in a turned view: %zu strokes handed to the card %d times, %.2f ms the dearest, %.1f in all, %zu KB at most, %zu dabs", h.strokes, h.times, h.worst, h.sum, h.most * 16 / 1024, h.dabs);
            h = {};
        }
    }
    if (now.size() > pictureWaiting_.size()) SDL_Log("picture stroke: the view turned with %zu not on the card yet, handed to the card in %.1f ms (%zu KB)", now.size(), msSince(t0), w.data.size() * 16 / 1024);
    pictureWaitingWhole_ = w.left == 0;
    pictureWaiting_ = std::move(now);
}

bool App::screenFirstRelease(bool mayWait) {
    SF_SPAN("picture: release");
    // Pen up with dabs still waiting: the frames go on placing them by their budget and the last one ends the stroke (drainStrokeDabs). Whoever needs
    // the stroke ended calls this, or drainStrokeDabs(0.0): all at once.
    if (mayWait && !doc_.mesh.micro && screenFirst_ == ScreenFirst::Painting && !dabQueue_.empty()) return pictureLiftSettings_ = dabSettings(), pictureLiftCanvas_ = canvasRect(), pictureLiftWaits_ = true;
    pictureLiftWaits_ = pictureLiftTurned_ = false;
    // On the view the stroke was drawn on, whatever it has been turned to since: the dabs still waiting and the picture that goes to the card.
    const Camera now = camera_;
    if (screenFirst_ == ScreenFirst::Painting) camera_ = screenFirstCamera_;
    drainStrokeDabs(0.0);
    pictureLiftSettings_.reset(), pictureLiftCanvas_.reset();
    if (screenFirst_ != ScreenFirst::Painting) return camera_ = now, false;
    screenFirstStampLast();
    picture_->pic.lift(); // (every end of a stroke comes through here: the dab it had only begun goes off the picture)
    picture_->pick.reset(), picture_->pic.pickWith(nullptr); // (the mesh was only lent while the pen was down: whatever ended the stroke may change it now)
    pictureEnds_ = true; // (its last dab can come after the view has turned: it must not be ended once more in here)
    screenFirstShow();
    pictureEnds_ = false;
    if (const char* to = std::getenv("SF_PICTURE_SHOTS"); to && *to) { // the picture as the pen left it, beside the mesh's next frame
        screenFirstShot(to, 1);
        screenFirstShots_ = 1;
    }
    camera_ = now;
    picture_->lift = liftAt_ = SDL_GetTicksNS();
    picture_->taken = ThreadPool::takenHere() - picture_->taken;
    pictureStrokes_.push_back(std::move(picture_));
    screenFirst_ = ScreenFirst::Off;
    asyncStroke_ = strokeFinishing_ = !doc_.mesh.micro; // (the solver thread writes it onto the mesh, as a predictive stroke's end work: pumpStroke; on a Micro level the caller, at once)
    strokeEndWorkMs_ = 0.0;
    strokeFinalizeCount_ = 0;
    return true;
}

// What a mask holds and what is hidden, asked for single points: the same as the list for lay() says. Empty: nothing. (Covered faces of another shell are dear to
// ask: ScreenSculpt::Press::atReach.)
ScreenSculpt::Weight App::screenFirstWeight() const {
    const Mesh& mesh = doc_.mesh; // (lives as long as the app; whoever lays has it then)
    if (!mesh.hasMask() && !mesh.hasHidden()) return {};
    return [&mesh](uint32_t v) { return PictureWeights::of(mesh, v); };
}

// The mesh along a line of sight, for ScreenSculpt::again. On the thread that has the mesh, and its helpers.
ScreenSculpt::Cast App::screenFirstCast(bool frontOnly) const {
    return [this, frontOnly](const glm::vec3& from, const glm::vec3& way, glm::vec3& at) {
        RayHit hit;
        if (!surfaceRaycast(doc_.mesh, doc_.bvh, from, way, hit, frontOnly)) return false; // (a Micro level where it is shown)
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
    const std::shared_ptr<PictureStroke::Lay> lay = p.lay; // (once it moves the mesh, Undo and Redo may give the stroke another)
    const Uint64 t0 = SDL_GetTicksNS();
    // A streamed level stands still until this is over, by whatever way; before that, what lies under the stroke is there in full: the pen's first ray and the
    // picture for a stroke done again read every height (the points themselves only their own, which a coarse tile has too).
    const FocusDetail::Hold still(doc_.mesh.micro ? doc_.mesh.micro->focus : nullptr);
    // Pressed before the mirrored points' list was there: its planes were made of points without their twins. Done again with the list it lands as if that had been there,
    // both sides each other's image to the bit. (Kept as shown they'd be a hair apart, and no later stroke would find those pairs.)
    const bool late = p.pic.needsTwins();
    if (p.pic.strokesOn() > 1 || p.pic.doubted() || late) {
        std::vector<glm::vec4> under;
        for (const ScreenSculpt::OnMesh& d : p.pic.onMesh(nullptr, nullptr)) under.emplace_back(d.kernel.center, 1.5f * d.reach()); // (half a radius more: asked of the mesh a dab may stand elsewhere)
        microFullNear(doc_.mesh, doc_.bvh, under);
    }
    std::vector<uint32_t> points;
    std::vector<glm::vec3> moves;
    struct Rest { // the points laid ahead go with the stroke, laid or taken back
        LayAheadWorker* worker;
        PictureStroke* p;
        ScreenSculpt::Scratch* scratch;
        PictureWeights* image;
        ~Rest() {
            if (worker) worker->rest(p);
            p->againPick.reset(); // (nor what it kept of the mesh)
            scratch->weights = {}, p->weights = {}, p->weighed = false;
            scratch->imageWeights = {}, *image = {}; // (as large, and the next lay makes its own)
            PictureMemory::shared().has(PictureMemory::Kind::Lists, 0);
        }
    } rest{pictureAhead_.get(), &p, &pictureScratch_, &pictureImageWeights_};
    LayAhead* const ahead = pictureAhead_ ? pictureAhead_->take(&p) : nullptr;
    size_t againAhead = 0;
    ScreenSculpt* anew = pictureAhead_ ? pictureAhead_->again(&p, againAhead) : nullptr; // done again beside the pen, so far
    const std::function<bool()> stopped = [lay] { return lay->turn.load(std::memory_order_relaxed) == PictureStroke::Dropped; };
    // Begun while the strokes before it were not on the mesh: they are now, so what they changed for it is taken from there.
    static const bool keep = [] { const char* v = std::getenv("SF_PICTURE_AGAIN"); return v && *v == '0'; }(); // (to measure what it would be without)
    bool redone = false;
    std::shared_ptr<const CoveredShells> covered = p.covered, coveredImage = p.coveredImage;
    // The mirrored points, each with its twin: the pen may not wait for them, the lay does.
    pictureScratch_.twins = nullptr;
    if (p.copy) {
        // Being made aside: that one, not a second beside it. (Only once its thread runs: the copy before it goes on only while the pen rests, and who draws on would wait for that.) (While strokes are laid it is this thread's: screenFirstTwins.) It never lands without: its points would have no twins for good.
        if (PictureTwinsAhead& a = pictureTwinsAhead_; a.making.valid() && a.stamp == doc_.mesh.triangleStamp && a.copy.m == p.copy->m && a.copy.pivot == p.copy->pivot && (!pictureTwins_ || !pictureTwins_->fits(doc_.mesh, *p.copy))) {
            const Uint64 t1 = SDL_GetTicksNS();
            while (a.making.wait_for(std::chrono::milliseconds(2)) != std::future_status::ready)
                if (stopped()) return;
            pictureTwins_ = a.making.get(), pictureTwinsAt_ = a.change;
            SDL_Log("picture stroke: waited %.1f ms at the lay for the mirrored points' list", msSince(t1));
        }
        if (!pictureTwins_ || !pictureTwins_->fits(doc_.mesh, *p.copy)) {
            const Uint64 t1 = SDL_GetTicksNS();
            pictureTwins_ = ScreenSculpt::twins(doc_.mesh, *p.copy);
            pictureTwinsAt_ = doc_.mesh.changeStamp;
            SDL_Log("picture stroke: the mirrored points found their twins in %.1f ms", msSince(t1));
        }
        pictureScratch_.twins = pictureTwins_.get();
        pictureTwinsCurrent_ = pictureTwinsAt_ == doc_.mesh.changeStamp;
    }
    if (p.pic.strokesOn() > 1 || p.pic.doubted() || late) {
        ++pictureSeconds_;
        const bool crosses = p.pic.crosses() || p.pic.doubted() || late;
        static const bool measure = std::getenv("SF_STROKE_LOG") != nullptr;
        double took = 0.0;
        bool drew = false; // (a picture of the mesh, for some dab)
        if (crosses && !keep) {
            pictureAgainRuns_ = AgainRuns::Now;
            // The second time leaves the covered faces out too, asked of the mesh as it is now: by rays, its picture from the mesh covers only its box.
            ScreenSculpt::Press press = p.press; // (a copy: the next press may be reading p's meanwhile; what a mask and hidden faces hold is in it, for both sides)
            std::shared_ptr<const CoveredShells> now, nowImage;
            if (p.copy) press.twins = pictureTwins_;
            if (p.coveredImage) {
                nowImage = std::make_shared<const CoveredShells>(*p.coveredImage, nullptr);
                press.imageAtReach = screenFirstAsks(nowImage);
            }
            if (p.covered) {
                now = std::make_shared<const CoveredShells>(*p.covered, nullptr);
                press.atReach = screenFirstAsks(now);
            }
            if (anew) { // the rest of it
                const std::vector<ScreenSculpt::Dab> rest = p.pic.askedFrom(againAhead);
                for (size_t i = 0; i < rest.size() && !stopped(); ++i) anew->dab(rest[i]);
                if (!anew->stand() || anew->dabs() == 0) anew = nullptr;
                p.againPick->ahead(nullptr);
            }
            const ScreenSculpt::Again how = anew ? ScreenSculpt::Again::Done
                                                 : p.pic.again(pictureAgain_, doc_.mesh, press, screenFirstCast(p.from.pick.culling),
                                                               std::make_shared<PicturePick>(p.from, doc_.mesh, doc_.bvh, press.weight, press.atReach, press.imageWeight, press.imageAtReach), stopped);
            took = msSince(t0), drew = (anew ? *anew : pictureAgain_).drew();
            if (measure && how == ScreenSculpt::Again::Done) (anew ? *anew : pictureAgain_).draw(); // (to be compared with what was shown)
            (anew ? *anew : pictureAgain_).pickWith(nullptr); // (the mesh is about to move)
            if (!anew && pictureAgain_.letGo()) SDL_Log("picture stroke: WRONG: the mesh changed while the stroke was done again on it");
            redone = how == ScreenSculpt::Again::Done;
            if (how == ScreenSculpt::Again::Wrong) SDL_Log("picture stroke: WRONG: done again it would lack its image, its mask or the brush's own formula; laid as it was drawn");
            if (redone) covered = now, coveredImage = nowImage;
            pictureAgainRuns_ = AgainRuns::Over;
            if (stopped()) return;
        }
        pictureRedone_ += redone;
        const double ms = took > 0.0 ? took : msSince(t0);
        // (How far from what was shown is only for whoever measures: it lays the whole picture's points anew, and the mesh waits for it.)
        std::string far = !drew ? "" : p.copy ? ", with a picture of it (mirrored)" : ", with a picture of it";
        if (redone && measure) {
            const ScreenSculpt::Apart by = p.pic.apart(anew ? *anew : pictureAgain_);
            char text[160];
            std::snprintf(text, sizeof text, ": %.2f px of depth from what was shown at most, %zu pixels over 1 px, %zu shown in one only", double(by.most), by.over, by.oneOnly);
            far += text;
        }
        SDL_Log("picture stroke: number %d on its picture, %s, in %.1f ms%s (%zu of %zu such strokes so far)", p.pic.strokesOn(),
                redone ? "done again on the mesh" : keep ? "kept, as set" : crosses ? "kept, nothing found on the mesh" : "kept, it touches nothing the others moved", ms, far.c_str(), pictureRedone_, pictureSeconds_);
    }
    ScreenSculpt& pic = !redone ? p.pic : anew ? *anew : pictureAgain_;
    const bool fits = !covered && (p.laidAhead == PictureStroke::Ahead::Again ? redone && anew : !redone); // (what is laid ahead is of these very dabs)
    if (!p.weighed) p.weights.begin(doc_.mesh); // (else made beside the pen, of the same mask: whatever changes one has the strokes laid first, runCommand and onMouseDown)
    pictureScratch_.imageWeights = {}; // (as p.weights: a mask holds a point from either side)
    // The lay asks an object of its own (done again, it has one): what it keeps a pixel is this mesh's, and p.covered is the next stroke's and the pen's too.
    if (covered && !redone) covered = std::make_shared<const CoveredShells>(*covered, covered->depth());
    if (covered) {
        const Uint64 asked = SDL_GetTicksNS();
        dropCoveredShells(doc_.mesh, pic, *covered, p.weights, nullptr, stopped);
        SDL_Log("picture stroke: covered faces at the lay in %.1f ms: %s", msSince(asked), covered->counts().c_str());
    }
    pictureScratch_.weights = p.weights.list();
    if (coveredImage && p.copy) {
        if (!redone) coveredImage = std::make_shared<const CoveredShells>(*coveredImage, coveredImage->depth());
        pictureImageWeights_.begin(doc_.mesh);
        dropCoveredShells(doc_.mesh, pic, *coveredImage, pictureImageWeights_, &*p.copy, stopped);
        pictureScratch_.imageWeights = pictureImageWeights_.list();
    }
    pictureScratch_.stopped = stopped;
    pic.lay(doc_.mesh, pictureScratch_, points, moves, fits ? ahead : nullptr);
    {
        using Kind = PictureMemory::Kind;
        PictureMemory& m = PictureMemory::shared();
        m.has(Kind::Lists, points.capacity() * sizeof(uint32_t) + moves.capacity() * sizeof(glm::vec3));
        const auto mb = [](size_t bytes) { return double(bytes) * 1e-6; };
        const LayAheadWorker::Figures f = pictureAhead_ ? pictureAhead_->figures() : LayAheadWorker::Figures{};
        const auto parts = [&](const auto& of) {
            char text[384];
            std::snprintf(text, sizeof text, "at rest %.0f, the ray's corners %.0f and boxes %.0f, laid ahead %.0f, older pages %.0f, boxes %.0f, a mask's list %.0f, Smooth's points %.0f, the lay's lists %.0f, a layer's places %.0f, coarse surfaces %.1f", mb(of(Kind::Rest)), mb(of(Kind::Corners)),
                          mb(of(Kind::RayBoxes)), mb(of(Kind::Ahead)), mb(of(Kind::Copies)), mb(of(Kind::Boxes)), mb(of(Kind::Weights)), mb(of(Kind::Walk)), mb(of(Kind::Lists)), mb(of(Kind::Places)), mb(of(Kind::Sparse)));
            return std::string(text);
        };
        SDL_Log("picture stroke: kept beside the model, MB: %s; at the most since the last press %.0f of %.0f: %s%s%s", parts([&](Kind k) { return m.of(k); }).c_str(), mb(m.peak()), mb(m.limit()),
                parts([&](Kind k) { return m.atPeak(k); }).c_str(), f.over ? "; SHORT: not laid ahead" : "", f.unshown ? "; SHORT: the pen was given no newer pages" : "");
    }
    if (ahead || anew) {
        pictureAheadUsed_ += fits, pictureAgainAhead_ += fits && againAhead > 0;
        const LayAheadWorker::Figures f = pictureAhead_->figures();
        SDL_Log("picture stroke: laid ahead: %zu of %zu dabs in %zu batches, %.1f ms, the longest %.1f, %.0f MB; %zu done again beside the pen, %.1f ms of it%s", f.dabs, pic.dabs(), f.batches, f.ms, f.longest, double(f.bytes) * 1e-6, againAhead, f.again, fits ? "" : ", not used");
    }
    pictureScratch_.stopped = {};
    pictureKeptDeep_ = pic.keptDeep();
    // Undo may want it back once it moves the mesh. With layers that takes where the points are now, beside the record: is there no room for that, Undo waits.
    if (doc_.mesh.dirty()) lay->noWay = "the mesh had changes the renderer did not have";
    else if (doc_.mesh.micro) lay->noWay = "a Micro level";
    else if (!doc_.mesh.layers.empty() && !points.empty() && !(PictureMemory::shared().roomBeside(points.size() * sizeof(glm::vec3)) && doc_.sculptor.keepPlaces(points.size())))
        lay->noWay = "layers, and no memory for where its points were";
    lay->stamp = lay->noWay ? 0 : doc_.mesh.changeStamp;
    const std::shared_ptr<PicturePoints> next = p.points; // (Undo takes them from it)
    int open = PictureStroke::Open;
    if (!lay->turn.compare_exchange_strong(open, PictureStroke::Moves)) return void(doc_.sculptor.keepPlaces(0)); // (taken back: nothing has changed)
    screenFirstHoldStage(5, *lay);
    if (size_t n = 0; anew && pictureAhead_->again(&p, n) != anew) ++pictureTakenAway_, SDL_Log("picture stroke: WRONG: what it was done again on is gone while the thread reads it");
    // The points for the strokes to come, before this one moves the mesh. (Beside covered faces every stroke is done again: there they aren't missed.)
    if (next && !p.covered) {
        const Uint64 t1 = SDL_GetTicksNS();
        const PicturePoints::Did did = next->laying(p.pic, pic, doc_.mesh, p.press);
        if (did != PicturePoints::Did::Nothing) SDL_Log("picture stroke: number %d %s the points for the next ones in %.1f ms", p.pic.strokesOn(), did == PicturePoints::Did::Took ? "takes" : "moves", msSince(t1));
    }
    const double laid = msSince(t0);
    doc_.mesh.normalsChange = lay->stamp ? &lay->normals : nullptr;
    if (lay->now = p.now) p.now->moves(points);
    doc_.sculptor.layMoves(doc_.mesh, doc_.bvh, points, moves);
    if (p.now) p.now->moved(p.pic.strokesOn());
    if (p.pic.strokesOn() > 1) SDL_Log("picture stroke: number %d asked the model at an edge for %zu dabs, %.2f ms in all, %.2f at most", p.pic.strokesOn(), p.pic.atEdges(), p.pic.atEdgeMs(), p.pic.atEdgeMost());
    if (const auto& e = p.pic.edgeCells(); e.times) {
        if (e.shortOf > 0.0f) SDL_Log("picture stroke: its cells for an edge made %zu times, %.2f ms at most, %zu points of coarse surfaces in them; SHORT of those %.1f px apart", e.times, e.most, e.sparse, double(e.shortOf));
        else SDL_Log("picture stroke: its cells for an edge made %zu times, %.2f ms at most, %zu points of coarse surfaces in them", e.times, e.most, e.sparse);
    }
    doc_.mesh.normalsChange = nullptr;
    SDL_Log("picture stroke: its dearest dab %.1f ms, %d over 50, %d over 100, its dearest showing of one begun %.1f ms, %zu pool runs on one thread as it was taken", p.dearestMs, p.over50, p.over100, p.dearestShownMs, p.taken);
    SDL_Log("picture stroke: %zu dabs (%.2f ms each, shown in between %.1f ms in all, at most %.1f ms in a frame) on %zu points in %.1f ms: laid %.1f (%s), moved with normals and tree %.1f", pic.dabs(),
            p.pic.dabs() ? p.dabMs / double(p.pic.dabs()) : 0.0, p.shownMs, p.worstMs, points.size(), msSince(t0), laid, pic.layLog().c_str(), msSince(t0) - laid);
    const double *whole = p.pic.dabParts(false), *shown = p.pic.dabParts(true);
    SDL_Log("picture stroke: its dabs, ms in all: whole ones: place %.1f, plane %.1f, points %.1f, picture %.1f; shown ones: place %.1f, plane %.1f, picture %.1f", whole[0], whole[1], whole[2], whole[3],
            shown[0], shown[1], shown[3]);
    std::string from; // one letter a dab, in order
    for (const ScreenSculpt::OnMesh& d : pic.onMesh(nullptr, nullptr)) from += "-pma"[size_t(d.from)];
    SDL_Log("picture stroke: its dabs' places, p from a pixel, m from the points' mean, a asked of the mesh, - from the picture alone: %s", from.c_str());
    if (static const bool asked = std::getenv("SF_STROKE_LOG") != nullptr; asked) { // (tests: two plays by the clock may ask for a place one float step apart; only the same asking has to give the same bits)
        uint64_t h = 1469598103934665603ull;
        for (const ScreenSculpt::Dab& d : p.pic.askedFrom(0))
            for (const float f : {d.x, d.y, d.radius, d.full, d.strength, d.focal, d.share, float(d.brush), d.invert ? 1.0f : 0.0f}) h = (h ^ std::bit_cast<uint32_t>(f)) * 1099511628211ull;
        SDL_Log("picture stroke: its dabs as asked: %016llx", (unsigned long long)h);
    }
    lay->laid = true;
}

void App::screenFirstHoldStage(int stage, const PictureStroke::Lay& lay) {
    const int bit = 1 << (stage - 1);
    if (!(pictureHold_.load(std::memory_order_relaxed) & bit)) return;
    pictureStage_ = stage;
    while ((pictureHold_.load() & bit) && (stage >= 4 || lay.turn.load() != PictureStroke::Back)) std::this_thread::sleep_for(std::chrono::milliseconds(2));
    pictureStage_ = 0;
}

// Undo came while the stroke was on the mesh and not yet with the renderer: the thread that has the mesh puts it back.
void App::screenFirstBack(PictureStroke::Lay& lay) {
    const Uint64 t0 = SDL_GetTicksNS();
    Mesh& mesh = doc_.mesh;
    mesh.normalsChange = &lay.normals;
    if (lay.now) lay.now->end();
    const bool back = doc_.sculptor.takeBack(mesh, doc_.bvh); // (with layers too: screenFirstLay kept the places, or it has no stamp and Undo leaves it alone)
    mesh.normalsChange = nullptr;
    renderer_.takeBackUpload(solver_->uploadId, mesh, solver_->upload);
    solver_->uploadReady = false;
    if (!back) { // (can't be: then the stroke is still there, with its record, and becomes a step; the renderer has to see it)
        SDL_Log("picture stroke: WRONG: it can't be put back, it stays on the mesh");
        mesh.markDirtyRange(0, uint32_t(mesh.vertexCount()));
    }
    // The places are the record's own. Are the normals the old ones too, nothing has changed for anybody; else the marks stay, and the renderer gets them.
    const bool whole = back && lay.normals == 0;
    if (whole) mesh.backTo(lay.stamp);
    pictureBacksWhole_ += whole;
    screenFirstHoldStage(4, lay);
    lay.wentBack = true;
    SDL_Log("picture stroke: put back on the mesh in %.1f ms, %s", msSince(t0), whole ? "as it was to the bit" : "WRONG: its normals are not the ones it had, the renderer gets them anew");
}

void App::screenFirstStart() {
    SF_SPAN("picture: start laying");
    PictureStroke& p = *pictureStrokes_.front();
    if (!p.begun) p.begun = doc_.sculptor.beginStroke(doc_.mesh, p.label, doc_.activeLayer);
    if (!solver_) solver_ = std::make_unique<StrokeSolver>(*this);
    solver_->picture = &p, solver_->held = pictureStrokes_.front(), solver_->lay = p.lay;
    startStrokeEndWork();
}

void App::screenFirstPump() {
    if (solver_ && solver_->busy()) return;
    if (solver_ && solver_->done) commitSolverBatch();
    if (pictureStrokes_.front()->goesBack ? pictureStrokes_.front()->lay->wentBack : pictureStrokes_.front()->lay->laid) screenFirstDone();
    // (The next one waits until the card has this one: a second list of packed points beside the first would be up to 400 MB more.)
    if (!pictureStrokes_.empty() && !afterLiftBusy() && meshMayWrite()) screenFirstStart();
}

void App::screenFirstDone() {
    SF_SPAN("picture: done");
    if (solver_) solver_->held.reset();
    if (pictureStrokes_.front()->goesBack) return screenFirstBackDone();
    const bool waits = firstDabPending_; // (the next stroke's pen, down but not pressing yet)
    finishStrokeNow();
    firstDabPending_ = waits;
    std::shared_ptr<PictureStroke> p = std::move(pictureStrokes_.front());
    pictureStrokes_.pop_front(), ++pictureLaid_;
    if (p->copy && pictureTwinsCurrent_) pictureTwinsAt_ = doc_.mesh.changeStamp, pictureTwinsAtSteps_.push_back(doc_.undo.topSeq()), pictureTwinsRevision_ = doc_.undo.revision(); // (a mirrored stroke keeps the pairs)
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
    // A turned view has no picture left to stand: it ends here, and the stroke goes on to the card in shares, drawn over what the card has (screenFirstWaiting).
    if (!drainNextFrame_ && !renderer_.pictureStands() && afterLiftBusy()) return renderer_.dropPicture(), redrawIn(0.0);
    if (drainNextFrame_ || !renderer_.pictureStands() || std::getenv("SF_PICTURE_SHOTS")) return afterLiftFinish(), renderer_.dropPicture();
    pictureRest_ = std::exchange(pictureSpare_, nullptr);
    pictureRestFrames_ = 0;
    pictureRestMesh_ = doc_.mesh.changeStamp;
    pictureRestHeights_ = doc_.mesh.micro ? doc_.mesh.micro->revision : 0;
    pictureRestUndo_ = doc_.undo.undoCount(), pictureRestScene_ = screenFirstScene();
    redrawIn(0.0);
}

// The mesh is as it was before the stroke that was taken back: as if that had never been laid.
void App::screenFirstBackDone() {
    const bool waits = firstDabPending_;
    finishStrokeNow(); // (its record is empty: no step)
    firstDabPending_ = waits;
    pictureStrokes_.pop_front();
    if (!pictureStrokes_.empty()) {
        asyncStroke_ = strokeFinishing_ = true;
        return;
    }
    if (!picture_) pictureAgain_ = {};
    screenFirstUndoneAfter();
    if (picture_) {
        if (!picture_->begun) picture_->begun = doc_.sculptor.beginStroke(doc_.mesh, picture_->label, doc_.activeLayer);
        return;
    }
    drainNextFrame_ = !drainQueue_.empty();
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
    if (p->goesBack) return false; // (the step before it: once the mesh is back)
    if (!p->lay->turn.compare_exchange_strong(open, PictureStroke::Dropped)) return screenFirstUndoMoved(p);
    if (pictureAhead_) pictureAhead_->stop(p.get()); // (the thread below may be waiting for a batch of it)
    double waited = 0.0, aheadWaited = 0.0;
    if (pictureStrokes_.size() == 1 && solver_) { // the thread may have it in hand: it looks up often, and is out in a moment
        solver_->wait();
        waited = msSince(t0);
        if (p->begun) solver_->done = solver_->finalize = false; // (nothing to hand over)
        else if (solver_->done) commitSolverBatch();
    }
    // Undone while it moved the mesh, brought back and undone again: the thread may still be reading what it was laid with, and lets go of that itself (screenFirstLay).
    const bool busy = solver_ && solver_->busy();
    const Uint64 t1 = SDL_GetTicksNS();
    if (!(busy && solver_->held == p) || undoBroken() == 4) screenFirstAheadDrop(p.get()), p->againPick.reset(); // (else not in the thread's hand yet, but laid ahead)
    aheadWaited = msSince(t1);
    if (solver_ && !busy) solver_->held.reset(); // (the thread is through: nor its memory)
    pictureStrokes_.pop_back(), ++pictureDropped_;
    p->points.reset(); // (the others' go on without it)
    if (p->now) p->now->end(); // (its dabs are still among those the points went through)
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
    SDL_Log("picture stroke: number %d taken back before it was on the mesh, %.1f ms after its lift, in %.1f ms, %zu still waiting (waited %.1f for the laying thread, %.1f for what was laid ahead)", p->pic.strokesOn(), msSince(p->lift), pictureDropMs_, pictureStrokes_.size(), waited, aheadWaited);
    return true;
}

// The same, once it moves the mesh and until the renderer has it: gone from the view at once (the card still has the mesh without it), the thread puts the points back.
bool App::screenFirstUndoMoved(const std::shared_ptr<PictureStroke>& p) {
    const Uint64 t0 = SDL_GetTicksNS();
    const std::shared_ptr<PictureStroke::Lay> lay = p->lay;
    // Else it gets there, and is undone as any step.
    const auto late = [&](const char* why) { return SDL_Log("picture stroke: undo waits until the stroke is on the mesh: %s", why), false; };
    if (undoBroken() == 3 || !solver_) return late("switched off");
    if (pictureStrokes_.size() != 1) return late("others are laid before it");
    if (lay->stamp == 0) return late(lay->noWay ? lay->noWay : "it has no way back");
    if (afterLiftBusy()) return late("it is on its way to the card");
    if (!meshReaders_.finishForUndo()) return meshReaders_.ask(double(SDL_GetTicksNS()) * 1e-9), late("the mesh is being read");
    int moves = PictureStroke::Moves;
    if (!lay->turn.compare_exchange_strong(moves, PictureStroke::Back)) {
        if (moves != PictureStroke::Laid) return late("it was not being laid");
        solver_->wait(); // (it is only just out, or was before this frame)
        if (!solver_->done) return late("the renderer has it");
        lay->turn = PictureStroke::Back, lay->laid = false;
        solver_->goBack = lay;
        solver_->start();
    }
    solver_->meshRight.none(); // (the thread may be about to say that it is right)
    const auto place = std::make_shared<PictureStroke>(); // (what the next press asks of the one before it: the model is the same)
    place->goesBack = p, place->lay = lay, place->begun = true;
    place->label = p->label, place->lift = p->lift, place->press = p->press, place->copy = p->copy, place->covered = p->covered, place->coveredImage = p->coveredImage;
    pictureStrokes_.back() = place;
    p->lay = std::make_shared<PictureStroke::Lay>(), p->begun = false;
    p->points.reset(); // (they went along with it)
    pictureUndone_.push_back(p), ++pictureDropped_, ++pictureBacks_;
    undoFrames_.frames.clear(), undoFrames_.on = true, ++undoFrames_.round; // (tests)
    pictureBackDrawn_ = false;
    if (undoBroken() != 1) renderer_.dropPicture();
    redrawIn(0.0);
    pictureDropMs_ = msSince(t0);
    SDL_Log("picture stroke: number %d taken back while it moved the mesh, %.1f ms after its lift, in %.1f ms", p->pic.strokesOn(), msSince(p->lift), pictureDropMs_);
    return true;
}

bool App::pictureStrokeKept() const { return solver_ && solver_->held; }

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
    p->lay = std::make_shared<PictureStroke::Lay>(), p->after.reset(), p->begun = false;
    p->lift = SDL_GetTicksNS();
    SDL_Log("picture stroke: number %d comes back, %zu before it still waiting", p->pic.strokesOn(), pictureStrokes_.size());
    pictureStrokes_.push_back(std::move(p));
    asyncStroke_ = strokeFinishing_ = true;
    redrawIn(0.0);
    return true;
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
    if (waits && !a.bare && !renderer_.pictureStands()) a.missing += pictureWaiting_.size() != pictureOnMesh_.size() + pictureStrokes_.size() - size_t(!pictureStrokes_.empty() && pictureStrokes_.front()->goesBack) + size_t(pictureLiftTurned_ && picture_ && picture_->pic.dabs() > 0);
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
    const bool pressed = strokesSeen_.anew(strokesBegun_); // (every frame, spreading or not)
    if (renderer_.spreading()) {
        const bool still = renderer_.pictureStands() && screenFirstSameView();
        // The last stroke this picture may carry is laid, or the next one waits for the thread: big shares.
        if (!pictureStrokes_.empty() || (pictureRest_ && pictureRest_->pic.strokesOn() >= PictureRest::kStrokes)) renderer_.spreadHurry(!pictureStrokes_.empty());
        renderer_.spreadStep(still && !picture_ && drag_ == Drag::None, !renderer_.pictureStands(), pressed);
        if (static const bool log = std::getenv("SF_STROKE_LOG") != nullptr; log && pressed) SDL_Log("landing: no share in this press's frame");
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
    meshReadOver();
    while (!pictureStrokes_.empty()) {
        PictureStroke& p = *pictureStrokes_.front();
        if (!p.begun) p.begun = doc_.sculptor.beginStroke(doc_.mesh, p.label, doc_.activeLayer);
        if (!p.goesBack && !p.lay->laid) screenFirstLay(p); // (one that goes back is by now: solverWait)
        screenFirstDone();
    }
    return true;
}

// The view was turned (or its picture is gone) while strokes are being laid: the last frame drew the mesh with their dabs on it, and that drawing is a picture to
// paint on. The mesh can't be asked and gives no points: the stroke is doubted, and done again once those are on it. Null: it can't be had, the press waits.
std::shared_ptr<App::PictureStroke> App::screenFirstTurned() {
    const auto none = [this](const char* why) { return pictureWaitWhy_ = why, std::shared_ptr<PictureStroke>(); };
    if (doc_.activePartInfo().id != screenFirstPart_ || doc_.activePartInfo().transform != screenFirstPlace_) return none("another Part, or it was moved");
    // The drawing must have every one of them, and no other: what the renderer was given before the last frame.
    std::vector<uint64_t> all;
    for (const auto* list : {&pictureOnMesh_, &pictureStrokes_})
        for (const auto& p : *list)
            if (!p->goesBack) all.push_back(p->number);
    // While the view moves, and for some frames after, it is drawn coarser and with fewer pixels: the press ends that, the very next frame is a whole one, and the
    // press, held with the pen's way since, begins on it (screenFirstHeld). Once: a frame that doesn't do either leaves it to the usual wait.
    const auto frame = [&](const char* why) {
        if (pressMayAskFrame()) pictureFrame_ = PictureFrame::Asked, cancelCameraMove(), redrawIn(0.0);
        return none(why);
    };
    if (all != pictureWaiting_) return frame("the turned view is not drawn yet");
    if (perf_.movingNow) return frame("one whole frame of the turned view");
    if (!all.empty() && !pictureWaitingWhole_) return none("the turned view is drawn without those strokes");
    if (all.empty() && !pictureBackDrawn_) return frame("the model without the stroke taken back is not drawn yet");
    if (!all.empty() && !renderer_.showsWaiting(doc_.meshKey(doc_.activePart))) return frame("the last frame left those strokes out");
    const Uint64 t0 = SDL_GetTicksNS();
    ScreenSculpt::View v;
    if (!screenFirstHold(v, true, false)) return frame("no picture of the turned view"); // (not one taken at rest: that has none of those strokes, and to tell it the mesh is asked)
    const double read = msSince(t0);
    std::shared_ptr<PictureStroke> p = newPictureStroke();
    p->ahead = 0; // (it begins on this drawing)
    if (!p->pic.begin(v, screenDepth_) || !renderer_.pictureByDabs(v.view, v.proj)) {
        renderer_.dropPicture();
        pictureSpare_ = std::move(p);
        return none("this graphics card or material");
    }
    p->pic.roam();
    p->pic.doubt();
    pictureView_ = v;
    SDL_Log("picture stroke: the turned view's drawing with %zu strokes in it, %d x %d, read in %.1f ms, ready in %.1f ms", all.size(), v.width, v.height, read, msSince(t0));
    return p;
}

// The strokes before are still being laid and the solver thread owns the mesh: a plain press on the picture begins the next stroke
// on it, and a drag that moves the camera moves it at once. Neither looks at the mesh. Any other press waits (App::onMouseDown).
void App::viewBegins() {
    viewWhileHeld_ = holdingPointer_;
}

// A press that only moves the view never waits for strokes being laid, whatever tool is up: nothing in it asks for the mesh. One that may be more (a handle
// of the gizmo where it is shown, a point, a menu) is not taken here. Beside the model with another tool: screenFirstPressNow, which has the picture.
// Is the button of the last press that waits still down? What the pointer does after it came up is in the list too (it moves to the next press).
bool App::heldButtonDown() const {
    if (!holdingPointer_) return false;
    const auto last = std::find_if(heldPointer_.rbegin(), heldPointer_.rend(), [](const HeldPointer& h) { return h.kind != HeldPointer::Move; });
    return last == heldPointer_.rend() || last->kind == HeldPointer::Down;
}

bool App::viewPress(float x, float y, Uint8 button) {
    const bool rest = pictureStrokes_.empty() && !pictureLiftWaits_; // (every stroke is on the mesh, the picture still stands: only the left button is taken here)
    if ((rest && (!pictureRest_ || button != SDL_BUTTON_LEFT)) || drag_ != Drag::None || previewLod_ >= 0 || uiPrefs_.splitView || flying_ || penNavButton_) return false;
    if (heldButtonDown()) return false; // (the button that waits is still down)
    const SDL_Keymod keys = SDL_GetModState(), mod = inputMods(), nav = inputMods(false);
    const bool plain = !((keys | keyMods() | mod) & (SDL_KMOD_SHIFT | SDL_KMOD_CTRL | SDL_KMOD_ALT | SDL_KMOD_GUI)), right = button == SDL_BUTTON_RIGHT;
    const auto begin = [&](Drag d) {
        viewBegins();
        cancelCameraMove();
        mouseX_ = x, mouseY_ = y;
        dragFromPen_ = lastInputPen_;
        pointerDragMoved_ = false;
        centreClick_.pending = zsMenu_.armed = figMenu_.armed = false;
        rightClick_.down = right;
        rightClick_.pending = right && plain && uiPrefs_.rightClickQuickMenu;
        rightClick_.x = x, rightClick_.y = y;
        rightClick_.dx = rightClick_.dy = 0.0f;
        drag_ = d;
        return true;
    };
    const auto key = [&](Drag d) { return begin(d), rightClick_.pending = false, true; }; // (a key's move: no click in it)
    if (const int move = navMoveForPress(button); move >= 0) return key(move == 0 ? Drag::Orbit : move == 1 ? Drag::Pan : Drag::Zoom);
    if (spaceHeld_) {
        const SpaceCameraMove m = spaceCameraMove(button, ctrlDown(keys));
        return m != SpaceCameraMove::None && key(m == SpaceCameraMove::Orbit ? Drag::Orbit : m == SpaceCameraMove::Pan ? Drag::Pan : Drag::Zoom);
    }
    if (right && ctrlDown(keys) && (keys & SDL_KMOD_SHIFT) && !(keys & SDL_KMOD_ALT)) return false; // (the size)
    if (right && plain && (forgesphereActive() || tubeActive() || (viewFigureOn() && glm::length(glm::vec2(x, y) - viewFigureCentre()) <= viewFigureRadius()))) return false; // (a menu)
    if (button == SDL_BUTTON_LEFT && quickRemeshDragKey_ != SDLK_UNKNOWN && quickRemeshOn()) return false;
    if (blenderStyle() && (button != SDL_BUTTON_LEFT || ((keys & SDL_KMOD_ALT) && (uiPrefs_.emulate3Button || (!ctrlDown(keys) && (keys & SDL_KMOD_SHIFT)))))) {
        begin(Drag::None);
        return blenderNavigationDown(button);
    }
    if (mayaStyle() && (keys & SDL_KMOD_ALT) && !(keys & SDL_KMOD_SHIFT) && (!ctrlDown(keys) || (button == SDL_BUTTON_LEFT && altBeforeCtrl_ && (keys & SDL_KMOD_CTRL)))) {
        begin(Drag::None);
        return mayaNavigationDown(button);
    }
    if (button == SDL_BUTTON_MIDDLE && (keys & SDL_KMOD_ALT)) return false; // (a click centres the view on the surface)
    if (button == SDL_BUTTON_MIDDLE) return begin((nav & SDL_KMOD_CTRL) ? Drag::Zoom : Drag::Pan);
    if (right) return begin((nav & SDL_KMOD_ALT) ? Drag::Pan : ctrlDown(nav) ? Drag::Zoom : Drag::Orbit), panFromAlt_ = (nav & SDL_KMOD_ALT) != 0, true;
    if (button != SDL_BUTTON_LEFT) return false;
    if (cornerGizmoMouseDown(x, y)) { // (nothing has turned yet)
        const Drag d = std::exchange(drag_, Drag::None);
        viewBegins();
        return drag_ = d, true;
    }
    if (eyedropperArmed_) return false;
    if (touchOrbitPress_) return key(Drag::Orbit);
    // Off the gizmo's handles a drag turns the view, on the model too (gizmoMouseDown). What comes before the gizmo there may want the press.
    if (rest || !gizmoActive() || gizmo_.snapNext || erasing() || !insertType_.empty() || forgesphereActive() || tubeActive() || tubeDraw_ || curvePushMode_ || polyMode_ || edgesMode_ ||
        loopPick_ != LoopPick::Off || refUi_.adjust || stencil_.adjust || gradient_.armed || !cutPolyline_.empty() || ctrlDown(mod) || (mod & SDL_KMOD_ALT) ||
        gizmoHandleAt(x, y) != GizmoHandle::None || (skeletonPosing() && skeletonJointAt(x, y) >= 0))
        return false;
    return key(Drag::Orbit);
}

// A Cut's line, rectangle, lasso, circle or next point is drawn at once, and so is a hide or a mask box: it is of the screen. The command is asked for at the
// release, with the view, the shape and the options of then (runCut, runSelection), and waits in drainQueue_ behind what came before it.
bool App::cutPress(float x, float y, Uint8 button) {
    if (button != SDL_BUTTON_LEFT || !strokesWaiting() || drag_ != Drag::None || previewLod_ >= 0 || uiPrefs_.splitView || flying_ || spaceHeld_ || penNavButton_ || erasing() || eyedropperArmed_ || touchOrbitPress_)
        return false;
    if (heldButtonDown()) return false; // (the button that waits is still down)
    // What moves the view: a camera key, an own drag gesture, Maya's and Blender's Alt. Without a picture viewPress leaves those to wait, and they are no box.
    if (navMoveForPress(button) >= 0) return false;
    if (const SDL_Keymod keys = SDL_GetModState(); keys & SDL_KMOD_ALT) {
        if (mayaStyle() && !(keys & SDL_KMOD_SHIFT) && (!ctrlDown(keys) || (altBeforeCtrl_ && (keys & SDL_KMOD_CTRL)))) return false;
        if (blenderStyle() && (uiPrefs_.emulate3Button || !ctrlDown(keys))) return false; // (its mask on the model too: beside the model it turns the view)
    }
    // (what takes such a press before it, onMouseDown)
    if ((quickRemeshDragKey_ != SDLK_UNKNOWN && quickRemeshOn()) || forgesphereActive() || tubeActive() || tubeDraw_ || curvePushMode_ || polyMode_ || edgesMode_ || loopPick_ != LoopPick::Off) return false;
    settleHideLatch();
    const SDL_Keymod mod = inputMods();
    const bool placing = !cutPolyline_.empty() && !polylineIsMask_ && !refUi_.adjust && !stencil_.adjust && !gradient_.armed;
    const bool shift = (mod & SDL_KMOD_SHIFT) != 0, hide = !placing && cutPolyline_.empty() && ctrlDown(mod) && shift;
    const bool mask = !placing && cutPolyline_.empty() && ctrlDown(mod) && !shift && (maskShape_ == SelectShape::Rect || maskShape_ == SelectShape::Lasso || maskShape_ == SelectShape::Circle);
    const bool box = mask || (hide && !isCutShape(hideShape_));
    if (box && (refUi_.adjust || stencil_.adjust || gradient_.armed)) return false;
    if (!placing && !hide && !mask) return false;
    std::optional<HeldPointer> press;
    if (box) press = pressNow(x, y, button);
    if (!(mask ? maskSelectMouseDown(x, y, mod) : facegroupMouseDown(x, y, mod))) return false; // (a handle of the gizmo)
    boxPress_ = std::move(press);
    viewWhileHeld_ = holdingPointer_;
    cancelCameraMove();
    mouseX_ = x, mouseY_ = y;
    dragFromPen_ = lastInputPen_;
    pointerDragMoved_ = false;
    centreClick_.pending = zsMenu_.armed = figMenu_.armed = rightClick_.down = rightClick_.pending = false;
    return true;
}

// Another Part under the pointer or a few points off it, as a click finds one (pickPartNear). The active one is left out: its mesh is being moved.
bool App::screenFirstNearOther(float x, float y) {
    if (doc_.linkCount(doc_.activePart) > 1) return true; // (a linked copy is that mesh too)
    for (int i = 0; i <= 24; ++i) {
        const float a = float(i) * 0.7853982f, r = i ? kPartPickTolerance * (i > 16 ? 1.0f : i > 8 ? 0.66f : 0.33f) : 0.0f;
        glm::vec3 origin, dir;
        canvasRay(x + r * std::cos(a), y + r * std::sin(a), origin, dir);
        if (RayHit hit; nearestPartOnRayExcept(doc_, origin, dir, {doc_.activePart}, hit) >= 0) return true;
    }
    return false;
}

bool App::screenFirstPressNow(float x, float y, Uint8 button) {
    const bool rest = pictureStrokes_.empty(); // (every stroke is on the mesh, the picture still stands: only the next stroke is taken here)
    const auto waits = [this](const char* why) { return pictureWaitWhy_ = why, false; };
    if ((rest && !pictureRest_) || drag_ != Drag::None || picture_) return waits("a drag is under way");
    if (previewLod_ >= 0 || uiPrefs_.splitView || flying_ || spaceHeld_ || erasing() || eyedropperArmed_ || penNavButton_) return waits("a view or pen mode");
    const SDL_Keymod keys = SDL_Keymod((SDL_GetModState() | keyMods() | inputMods()) & (SDL_KMOD_SHIFT | SDL_KMOD_CTRL | SDL_KMOD_ALT | SDL_KMOD_GUI));
    const bool alt = (keys & SDL_KMOD_ALT) != 0, shift = (keys & SDL_KMOD_SHIFT) != 0;
    if (button != SDL_BUTTON_LEFT || (alt && blenderStyle())) return waits("another button or a menu");
    if (keys & ~(SDL_KMOD_ALT | SDL_KMOD_SHIFT)) return waits("a key is held");
    // No stroke now, but beside the model such a press turns the view, and that waits for nothing.
    const char* const noStroke = holdingPointer_ ? "a press before it waits" : !drainQueue_.empty() ? "undo or another command waits"
                                 : !pictureTool_ || !toolNow().same(*pictureTool_) ? "another tool or option" : shift ? "a key is held" : nullptr;
    if (gizmoActive() || polyMode_ || tubeDraw_ || strokeLatch() != StrokeLatch::None || refUi_.adjust || stencil_.adjust || gradient_.armed || capture_.armed ||
        garmentPlacing_ >= 0 || !cutPolyline_.empty()) { // (they take a press beside the model too)
        if (noStroke) return waits(noStroke);
    }
    if (heldButtonDown()) return waits(noStroke);
    if (rest && noStroke) return waits(noStroke);
    const auto down = [&] {
        cancelCameraMove();
        mouseX_ = x, mouseY_ = y;
        dragFromPen_ = lastInputPen_;
        pointerDragMoved_ = false;
        centreClick_.pending = zsMenu_.armed = figMenu_.armed = false;
        rightClick_.down = rightClick_.pending = false;
        rightClick_.x = x, rightClick_.y = y;
        rightClick_.dx = rightClick_.dy = 0.0f;
    };
    const bool stands = screenFirstSameView() && renderer_.pictureStands();
    if (rest && (!stands || screenFirstScene() != pictureRestScene_)) return false;
    // (a click may pick another Part, a stroke may merge them)
    const bool parts = doc_.partCount() > 1 && (alt || mouseClicks_ >= 3 || (uiPrefs_.blendParts && doc_.sculptor.dyntopo.enabled));
    if (!stands && noStroke) return waits(noStroke);
    if (!stands && parts) return waits("it may be on another Part");
    const CanvasRect c = canvasRect();
    const PictureStroke& before = rest ? *pictureRest_ : *pictureStrokes_.back();
    // What beginStroke sets for a stroke that can be one of these, without the mesh.
    const auto setBrush = [&] {
        syncBrushSettings(); // (a brush picked since the last frame: with its own size)
        strokeBrush_ = activeBrush();
        strokeSlot_ = heldSlot();
        strokePaint_ = strokeBrush_ != BrushType::Smooth && (paintMode_ || paintRgb_);
        strokeColourSmooth_ = false;
        strokeSculpt_ = !(strokePaint_ && paintMode_);
        rollStroke_ = alphaOptions_.roll;
        strokeInvert_ = invertToggle_ != alt;
        return screenFirstRefusal();
    };
    // Strokes waiting: each keeps its picture, up to six values a pixel; no more than half a gigabyte of them.
    const size_t most = std::clamp<size_t>((size_t(512) << 20) / std::max<size_t>(before.pic.pixels() * 24, 1), 2, 12);
    const bool full = pictureStrokes_.size() + pictureOnMesh_.size() >= most;
    const auto noPlace = [&] { return picturePlaces_ = most, waits("too many strokes wait"); };
    std::shared_ptr<PictureStroke> turned; // the view was turned: a stroke on the drawing of it, which has those strokes in it
    if (!stands) {
        if (full) return noPlace();
        if (uiPrefs_.remeshAfterStroke) return waits("a remesh after each stroke");
        if (const char* why = setBrush()) return waits(why);
        if (!(turned = screenFirstTurned())) return false;
    }
    const ScreenSculpt& last = turned ? turned->pic : before.pic;
    // (What a press holds is for one mirror: another one, or none, begins on a new picture.)
    const std::optional<SymCopy> copy = screenFirstCopy();
    if (copy.has_value() != before.copy.has_value() || (copy && (copy->m != before.copy->m || copy->pivot != before.copy->pivot || !pictureByCard_))) {
        if (turned) renderer_.dropPicture(), pictureSpare_ = std::move(turned);
        return waits("symmetry");
    }
    const float scale = c.h > 0.0f ? last.height() / c.h : 1.0f;
    if (!last.shows((x - c.x) * scale, (c.h - (y - c.y)) * scale)) {
        if (turned) renderer_.dropPicture(), pictureSpare_ = std::move(turned);
        if (uiPrefs_.airStrokes || rest) return waits("beside the model");
        if (parts && screenFirstNearOther(x, y)) return waits("it may be on another Part");
        if (noStroke && last.unseen((x - c.x) * scale, (c.h - (y - c.y)) * scale)) return waits(noStroke);
        if (!turned && last.unseen((x - c.x) * scale, (c.h - (y - c.y)) * scale)) { // (a carved outline: the model or beside it? One whole frame says, as when the view was turned)
            if (full) return noPlace();
            if (uiPrefs_.remeshAfterStroke) return waits("a remesh after each stroke");
            if (const char* why = setBrush()) return waits(why);
            if (pressMayAskFrame()) renderer_.dropPicture(), pictureFrame_ = PictureFrame::Asked, cancelCameraMove(), redrawIn(0.0);
            return waits("carved away there, what was behind it is not in the picture");
        }
        // (Just off it a press draws too, once the pen reaches the model: App::pressNearPart. Here as the picture shows it, the mesh hasn't got the strokes yet.
        // Asked after the carved outline: a press in the strip carved away lies close to the model too, and one whole frame says what it is on.)
        const auto shown = [&](float px, float py) { return last.shows((px - c.x) * scale, (c.h - (py - c.y)) * scale); };
        if (nearPress(x, y, kPartPickTolerance, shown)) return waits("beside the model");
        down();
        drag_ = alt || (shift && blenderStyle()) ? Drag::Pan : Drag::Orbit; // (dragging on empty space navigates)
        panFromAlt_ = alt;
        rollPending_ = drag_ == Drag::Orbit && shift; // (as onMouseDown)
        rollStartX_ = x, rollStartY_ = y;
        viewBegins();
        return true;
    }
    if (noStroke) return waits(noStroke);
    if (parts) return waits("it may be on another Part");
    if (!turned) {
        if (full) return noPlace();
        if (uiPrefs_.remeshAfterStroke) return waits("a remesh after each stroke");
        if (const char* why = setBrush()) return waits(why);
    }
    const ScreenSculpt::Dab press = screenFirstBrush(last, x, y);
    // (thinned, or begun on a turned drawing: that stroke is done again whatever its points)
    if (!screenFirstMicroBig(last, x, y, strokePressure())) return waits("a small brush on a Micro level");
    const bool bare = last.doubted() && last.groundPoints() == 0;
    // (A brush made much smaller waits: once those strokes are laid, a new picture and more points. Not on a view the points were taken along to: the first stroke there
    // went on with few of them or by the drawing alone, and so does each after it.)
    const bool alone = !turned && !bare && last.least() < ScreenSculpt::kLeast && !last.grounded(press, last.least());
    if (!last.thinned() && !bare && !alone && !last.grounded(press, last.least())) return waits("the brush is much smaller");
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
    const bool anew = turned != nullptr;
    picture_ = anew ? std::move(turned) : newPictureStroke();
    if (anew) {
        pictureByCard_ = true;
        screenFirstCamera_ = camera_, screenFirstPlace_ = doc_.activePartInfo().transform, screenFirstPart_ = doc_.activePartInfo().id;
    } else {
        picture_->ahead = 0; // (what it had begun on is gone)
        picture_->pic.beginOn(last);
        if (alone) picture_->pic.withoutPoints();
    }
    picture_->from = screenFirstPickFrom(picture_->pic); // (for when it is done again: the mesh is being moved now)
    picture_->press = before.press, picture_->press.brush = press; // (one model, one picture: all the rest is the same)
    if (!anew && pictureByCard_) picture_->pic.roam(), renderer_.pictureNextStroke();
    // (A new drawing, of a turned view or for a place carved away: the points and the dabs since go along. A dab's plane from the pixels alone lacks what the eye doesn't
    // see and weighs the rest by its size, not by its points: 22 degrees off at a temple.)
    // (Only with the stroke before's reader of the mesh: after a stroke by the drawing alone, or one taken back, there are covers but none, and nothing could be asked anew.)
    const bool goesOn = anew ? before.now && picture_->pic.goesOnFrom(before.pic, &press) : !alone;
    if (static const bool count = std::getenv("SF_STROKE_LOG") != nullptr; anew && (count || !goesOn))
        SDL_Log("picture stroke: on the new drawing %s, %zu of the model's points under the brush of %zu", goesOn ? "with the points taken before" : "BY THE PICTURE ALONE", picture_->pic.pointsUnder(press, before.pic),
                before.pic.groundPoints());
    if (copy && picture_->pic.mirror(*copy)) picture_->copy = copy;
    picture_->points = goesOn ? before.points : std::make_shared<PicturePoints>();
    if (goesOn) picture_->now = before.now, picture_->pic.withMesh(before.now);
    if (goesOn && picture_->points && before.pic.thinned()) {
        const Uint64 t1 = SDL_GetTicksNS();
        std::vector<const ScreenSculpt*> waiting;
        for (const auto& s : pictureStrokes_)
            if (!s->goesBack) waiting.push_back(&s->pic);
        const bool taken = picture_->points->press(picture_->pic, press, waiting);
        SDL_Log("picture stroke: number %d %s the points taken since the first, %zu strokes waiting, in %.1f ms", picture_->pic.strokesOn(), taken ? "goes on with" : "does without", waiting.size(), msSince(t1));
    }
    picture_->covered = before.covered, picture_->coveredImage = before.coveredImage;
    if (anew && before.covered) { // (asked only at the lay, by rays from this view)
        const float brush = brushInMesh(pictureView_, screenDepth_, press.x, press.y, press.radius);
        picture_->covered = std::make_shared<const CoveredShells>(*before.covered, pictureView_, brush);
        if (before.coveredImage) picture_->coveredImage = std::make_shared<const CoveredShells>(*before.coveredImage, viewOfImage(pictureView_, *picture_->copy), brush);
        if (goesOn) { // (its points know what the old view covered)
            const Uint64 t1 = SDL_GetTicksNS();
            const ScreenSculpt::Covering by = picture_->pic.coverAnew(picture_->covered->shells().id, picture_->covered->lift(), [now = picture_->now.get()](uint32_t v) { return now->weight(v); },
                                                                      picture_->coveredImage ? &picture_->coveredImage->view() : nullptr);
            SDL_Log("picture stroke: what covers what, from the points for the new view: %zu covered, %zu no longer, %zu outside it and not known, in %.1f ms", by.covered, by.back, by.unknown, msSince(t1));
        }
    }
    screenFirst_ = ScreenFirst::Painting;
    drag_ = Drag::Stroke;
    ++strokesBegun_;
    const Uint64 lift = before.lift;
    if (rest) {
        picture_->begun = doc_.sculptor.beginStroke(doc_.mesh, picture_->label, doc_.activeLayer);
        asyncStroke_ = false;
        pictureSpare_ = std::move(pictureRest_);
    }
    saySparse(picture_->now.get());
    if (!screenFirstStampPress(x, y)) firstDab(x, y);
    SDL_Log("picture stroke: the next one%s, %.1f ms after the last lift, ready in %.1f ms, %zu before it not on the mesh yet", !anew ? "" : goesOn ? ", on the turned drawing with the points of the one before" : ", on the turned drawing", msSince(lift), msSince(t0), pictureStrokes_.size());
    return true;
}

// Before anything is laid or put on the mesh: the frame a held press asked for is drawn.
void App::screenFirstHeld() {
    // A press held only because as many strokes waited as may goes as soon as one has its place free, if nothing stands before it; what came after it keeps its order.
    if (picturePlaces_ && !pictureStrokes_.empty() && pictureStrokes_.size() + pictureOnMesh_.size() < picturePlaces_ && !drainQueue_.empty() && drainQueue_.front().first == kHeldPress) {
        picturePlaces_ = 0; // (a press that has to wait again says so anew)
        return runDrainQueue();
    }
    if (pictureFrame_ != PictureFrame::Drawn) return;
    pictureFrame_ = PictureFrame::No;
    if (!pictureStrokes_.empty() && drainQueue_.size() == 1 && drainQueue_.front().first == kHeldPress) runDrainQueue(); // (more than the press waits: in its order, then)
}

// One whole frame a press, asked for at its first real try: that is a held one where the press came while the stroke before still had dabs to place.
bool App::pressMayAskFrame() { return !std::exchange(pressAskedFrame_, true); }

bool App::screenFirstPress(float x, float y, Uint8 button) {
    SF_SPAN("picture: press");
    if (viewPress(x, y, button) || cutPress(x, y, button)) return true;
    if (!replayingHeld_) pictureWaited_ = nullptr;
    if (!replayingHeld_ && !holdingPointer_) pressAskedFrame_ = false;
    if (pictureLiftWaits_) return false; // (held with its movements until the stroke before has all its dabs: onMouseDown)
    if (pictureStrokes_.empty() && !pictureRest_) return false;
    pictureWaitWhy_ = "?", picturePlaces_ = 0;
    const bool taken = screenFirstPressNow(x, y, button);
    if (!taken && !pictureStrokes_.empty()) {
        if (!pictureWaited_) pictureWaitedFrom_ = SDL_GetTicksNS();
        pictureWaited_ = pictureWaitWhy_; // (held once more: the last reason, and all of the time)
        ++picturePressWaits_;
        SDL_Log("press: waits for %zu strokes being laid: %s", pictureStrokes_.size(), pictureWaited_);
    }
    static const bool log = std::getenv("SF_STROKE_LOG") != nullptr;
    if (log)
        SDL_Log("press: button %d at %.0f, %.0f while %zu strokes are being laid: %s (drag %d, tool %d, picture %d, held %d, queued %zu)", int(button), double(x), double(y), pictureStrokes_.size(),
                !taken ? "waits" : drag_ == Drag::Stroke ? "a stroke" : "the camera", int(drag_), pictureTool_ && toolNow().same(*pictureTool_) ? 1 : 0, renderer_.pictureStands() ? 1 : 0, holdingPointer_ ? 1 : 0, drainQueue_.size());
    if (!taken && pictureStrokes_.empty()) screenFirstRestOver();
    return taken;
}

} // namespace sf
