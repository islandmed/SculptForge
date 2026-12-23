// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Strokes on heavy meshes (App.h): the solver thread, the per-frame hand-over, the ghost and the pen prediction.
//
// One frame of a stroke on the main thread: events queue dabs (strokeTo); pumpStroke commits the batch the
// solver finished (its packed vertices go up with glBufferSubData, its dabs leave the ghost) and hands it the
// dabs waiting; buildGhost gives the renderer every dab not on the GPU yet; the frame draws and swaps while the
// solver works. The mesh, its BVH and the sculptor belong to the solver while it is busy: nothing on the main
// thread reads or writes them then (syncScene and the pollers wait, and every path that edits the document
// ends the stroke first, which waits for the solver).
#include "core/TraceSpans.h"
#include "app/AsyncStroke.h"

#include "core/Micro.h"
#include "core/HardwareProfile.h"
#include "core/MemoryGuard.h"
#include "core/PerfTrace.h"
#include "core/Sculpt.h"
#include "core/TierConfig.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <cstdlib>
#include <utility>
#if defined(__linux__) && !defined(__ANDROID__)
#include <sched.h>
#endif

namespace sf {

namespace {

constexpr double kBatchSeconds = 0.033; // a batch's dabs: about this much work (the surface updates this often)
constexpr double kPreviewSendSeconds = 0.004; // a frame's share of sending the shown dabs' points; the rest goes with the next
// Background dabs (no preview to cover a batch): batches of about a frame's share of work, as the frame loop places.
constexpr double kBackgroundBatchSeconds = 0.010;
// A fused batch (Fast Big Brushes) takes as many dabs as about this much work: a batch shows only when it is done,
// so on slow cores a long batch is lag, while on fast ones the dabs share the vertex walk, refit and upload.
constexpr double kFusedBatchSeconds = 0.05;
// Meshes from this many vertices place a stroke's dabs on the solver thread even without predictive strokes: one
// 240 px dab there moves millions of vertices (100-300 ms at 33M triangles), more than a frame can hold.
constexpr size_t kBackgroundDabVertices = 2'000'000;

} // namespace

App::StrokeSolver::StrokeSolver(App& a) : app(a) { thread_ = std::thread([this] { loop(); }); }

App::StrokeSolver::~StrokeSolver() {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        quit_ = true;
    }
    wake_.notify_all();
    if (thread_.joinable()) thread_.join();
}

namespace {
int currentCpu() { // (SF_STROKE_LOG: a hybrid CPU's efficiency cores take the same work about twice as long)
#if defined(__linux__) && !defined(__ANDROID__) // (Android: bionic declares sched_getcpu from a later API than our minSdk)
    return sched_getcpu();
#else
    return -1;
#endif
}
} // namespace

static constexpr size_t kCoarsePreviewGroup = 16; // dabs (pumpStroke)

void App::StrokeSolver::start() {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        pending_ = true;
        done = false;
        busy_.store(true, std::memory_order_release);
    }
    wake_.notify_one();
}

void App::StrokeSolver::wait() {
    // The main thread waits here for the stroke thread (it must: the mesh is the stroke's until it is done). A
    // wait of seconds is a frozen window (phoenix, Discord 11-05): say so in the log. (`batch` is only read there.)
    std::unique_lock<std::mutex> lock(mutex_);
    const auto start = std::chrono::steady_clock::now();
    while (!idle_.wait_for(lock, std::chrono::seconds(2), [this] { return !busy_.load(std::memory_order_acquire); }))
        SDL_Log("stroke: the main thread has waited %.0f s for the stroke thread (a batch of %zu dabs)",
                std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count(), batch.size());
}

bool App::StrokeSolver::waitFor(double seconds) {
    std::unique_lock<std::mutex> lock(mutex_);
    return idle_.wait_for(lock, std::chrono::duration<double>(seconds), [this] { return !busy_.load(std::memory_order_acquire); });
}

void App::StrokeSolver::loop() {
    for (;;) {
        {
            spans::Span sp("S.idle");
            std::unique_lock<std::mutex> lock(mutex_);
            wake_.wait(lock, [this] { return pending_ || quit_; });
            if (quit_) return;
            pending_ = false;
        }
        probe.clear();
        radiusProbe.clear();
        hitProbe.clear();
        double spent = 0.0;
        const SculptTimings before = app.doc_.sculptor.timings;
        view.lastHitSeen = false;
        app.dabView_ = &view;
        endWorkSeconds = 0.0;
        if (finalize) { // a draft stroke's end: every normal and cavity term it touched
            const auto t0 = std::chrono::steady_clock::now();
            spans::Span sp("E.normalsBehind");
            app.doc_.sculptor.flushDraft(app.doc_.mesh, app.doc_.bvh);
            endWorkSeconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
            spent += endWorkSeconds;
        }
        static const bool wide = std::getenv("SF_WIDE") != nullptr; // (measuring: ARM's default is one by one)
        if (wide) app.doc_.sculptor.wideKernel = true;
        app.doc_.sculptor.beginBatch(); // (a big brush's dabs go through the vertices together: core/SculptBatch.cpp)
        for (const PathDab& d : batch) {
            const auto t0 = std::chrono::steady_clock::now();
            { spans::Span sp("S.dab", double(batch.size())); app.dabAt(d); }
            static const bool where = std::getenv("SF_COARSE_WHERE") != nullptr; // (where each dab landed, against the preview's)
            if (where && view.lastHitSeen)
                SDL_Log("solved dab %llu %.7g %.7g %.7g", (unsigned long long)d.number, double(view.lastHit.x), double(view.lastHit.y), double(view.lastHit.z));
            spent += std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        }
        {
            const auto t0 = std::chrono::steady_clock::now();
            spans::Span sp("S.endBatch");
            app.doc_.sculptor.endBatch(app.doc_.mesh, app.doc_.bvh);
            // Nothing more waiting: the exact normals behind the brush catch up (a frame's share of them).
            if (catchUp && !finalize) app.doc_.sculptor.catchUpNormals(app.doc_.mesh, app.doc_.bvh, catchUpLeaves);
            // A share of the exact normals the brush has left behind, every batch: lifting the pen then waits for
            // the last stretch only (they cost a tenth of what the dab-by-dab normals did over the stroke).
            else if (!finalize) app.doc_.sculptor.catchUpBehind(app.doc_.mesh, app.doc_.bvh, 0.35);
            spent += std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        }
        app.dabView_ = nullptr;
        if (!kelvinSteps.empty() || kelvinFar) { // a Kelvinlet stroke's moves (PanelKelvinlet.cpp)
            const auto t0 = std::chrono::steady_clock::now();
            for (const KelvinletStep& step : kelvinSteps)
                app.doc_.sculptor.kelvinletStep(app.doc_.mesh, app.doc_.bvh, kelvinBrush, step, kelvinSymmetry);
            if (kelvinSteps.empty() && kelvinFar) app.doc_.sculptor.flushKelvinletFar(app.doc_.mesh, app.doc_.bvh, false);
            spent += std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
            kelvinSteps.clear();
            kelvinFar = false;
        }
        dabSeconds = batch.empty() ? 0.0 : spent / double(batch.size());
        const auto prepStart = std::chrono::steady_clock::now();
        { spans::Span sp("S.packAll"); uploadReady = prepare && !held && app.renderer_.prepareStrokeUpload(uploadId, app.doc_.mesh, upload, app.doc_.sculptor.strokeCurvature()); sp.value = (held ? 0.0 : double(upload.bytes())) / 1e6; }
        spans::Span endSpan(finalize ? "E.bounds" : "S.none");
        if (finalize && uploadReady) app.renderer_.refineStrokeBoundsInto(uploadId, app.doc_.mesh, upload);
        endSpan.end();
        prepSeconds = finalize ? 0.0 : std::chrono::duration<double>(std::chrono::steady_clock::now() - prepStart).count();
        if (finalize) endWorkSeconds += std::chrono::duration<double>(std::chrono::steady_clock::now() - prepStart).count();
        static const bool log = std::getenv("SF_STROKE_LOG") != nullptr;
        if (log) {
            const SculptTimings& t = app.doc_.sculptor.timings;
            SDL_Log("solver: at %.3f s%s on cpu %d, %zu dabs, %llu vertices, %.1f ms (kernel %.1f, normals %.1f, BVH %.1f), upload packed in %.1f ms (vertices %.1f, "
                    "bounds %.1f), %.1f MB",
                    double(SDL_GetTicksNS()) * 1e-9, finalize ? " (finalize)" : catchUp ? " (catch-up)" : "", currentCpu(), batch.size(),
                    (unsigned long long)(t.vertices - before.vertices), spent * 1000.0, t.kernelMs - before.kernelMs, t.normalsMs - before.normalsMs,
                    t.bvhMs - before.bvhMs,
                    std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - prepStart).count(),
                    upload.packMs, upload.boundsMs, double(upload.bytes()) / 1e6);
            SDL_Log("carried normals: %zu dabs so far (last %zu vertices), %zu dabs without", app.doc_.sculptor.carriedDabs, app.doc_.sculptor.carriedRegion,
                    app.doc_.sculptor.exactDabs);
            SDL_Log("four at once: %llu vertices so far", (unsigned long long)app.doc_.sculptor.wideVertices);
        }
        {
            std::lock_guard<std::mutex> lock(mutex_);
            done = true;
            busy_.store(false, std::memory_order_release);
        }
        idle_.notify_all();
        wakeMainLoop();
    }
}

// ---------------------------------------------------------------------------

bool App::predictiveStrokes() const {
    static const int env = [] {
        const char* v = std::getenv("SF_PREDICTIVE_STROKE");
        return v && *v ? (*v == '0' ? 0 : 1) : -1;
    }();
    return env >= 0 ? env == 1 : uiPrefs_.predictiveStrokes;
}

// Only with groups: dab by dab the end of a big stroke takes far longer than anyone waits (Lucy 28M, 240 px: 18.6 s against 2.7). A stroke that
// has the preview is worked through in groups from its first dab to its last on every computer (standCoarsePreview), whatever Fast Big Brushes
// says for the others; turned off by hand, or after a crash, or while the guard holds it off, it means no groups at all, so no preview.
bool App::coarsePreviewAllowed() const {
    if (!CoarsePreview::wanted()) return false;
    if (CoarsePreview::dabByDabToo()) return true;
    static const int env = [] {
        const char* v = std::getenv("SF_ADAPTIVE_DABS");
        return v && *v ? (*v == '0' ? 0 : 1) : -1;
    }();
    return env >= 0 ? env == 1 : !uiPrefs_.fastBigBrushesOff && !uiPrefs_.perfRolledBack.fastBigBrushes && !perfGuardOff_.fastBigBrushes;
}

bool App::previewInGroups() const { return !CoarsePreview::dabByDabToo() || fastBigBrushes(); }

// (the sculptor's own switch follows for this stroke only, finishStrokeNow puts it back: strokes made by commands use the same sculptor)
void App::standCoarsePreview() {
    coarsePreview_.state = 1;
    coarsePreview_.kept = true;
    coarsePreview_.grouped = previewInGroups();
    doc_.sculptor.adaptiveDabs = coarsePreview_.grouped;
}

bool App::fastBigBrushes() const {
    static const int env = [] {
        const char* v = std::getenv("SF_ADAPTIVE_DABS");
        return v && *v ? (*v == '0' ? 0 : 1) : -1;
    }();
    return env >= 0 ? env == 1 : uiPrefs_.fastBigBrushes && !perfGuardOff_.fastBigBrushes;
}

bool App::keepStrokesEditable() {
    static const int env = [] {
        const char* v = std::getenv("SF_KEEP_EDITABLE");
        return v && *v ? (*v == '0' ? 0 : 1) : -1;
    }();
    if (!(env >= 0 ? env == 1 : uiPrefs_.keepStrokesEditable && !perfGuardOff_.keepStrokesEditable)) return false;
    // (the history's own memory is small: dabs and hashes; the tiles are the undo history's, inside its budget. What
    // it guards is the replay's working set on a machine that is already short.)
    constexpr size_t kGB = size_t(1) << 30;
    const size_t total = totalMemoryBytes(), avail = availableMemoryBytesCached();
    const bool low = (simulatedFloorTier() && total > 0 && total < 8 * kGB) || (avail > 0 && avail < kGB);
    if (low) {
        if (!inkGuardSaid_) status_ = "Strokes aren't kept editable for now: memory is low (they sculpt as usual)";
        inkGuardSaid_ = true;
        return false;
    }
    inkGuardSaid_ = false;
    return true;
}

bool App::draftStrokes() const {
    static const int env = [] {
        const char* v = std::getenv("SF_DRAFT_STROKE");
        return v && *v ? (*v == '0' ? 0 : 1) : -1;
    }();
    // The hardware profile's tier decides (draft on laptops and on battery, core/TierConfig.h); the preference
    // turns it on whatever the tier.
    return predictiveStrokes() && (env >= 0 ? env == 1 : uiPrefs_.draftStrokes || currentTierConfig().draftBrushMode);
}

bool App::backgroundDabs() const {
    static const int env = [] {
        const char* v = std::getenv("SF_BACKGROUND_DABS");
        return v && *v ? (*v == '0' ? 0 : 1) : -1;
    }();
    // The same dabs in the same order as the frame loop places them, only on the solver thread: the frame keeps
    // drawing what the GPU has while a big dab is worked out, and letting go doesn't wait for the dabs queued.
    return env >= 0 ? env == 1 : doc_.mesh.vertexCount() >= kBackgroundDabVertices;
}

bool App::previewStrokes() const {
    // Background Preview (Preferences > Performance, experimental; SF_BG_GHOST=0 / 1 overrides): background dabs
    // draw the predictive preview too (it never changes the mesh: the solver's dabs are the same), and the frame
    // doesn't wait for them.
    static const int env = [] {
        const char* v = std::getenv("SF_BG_GHOST");
        return v && *v ? (*v == '0' ? 0 : 1) : -1;
    }();
    return predictiveStrokes() || ((env >= 0 ? env == 1 : uiPrefs_.backgroundPreview && !perfGuardOff_.backgroundPreview) && backgroundDabs());
}

bool App::asyncStrokeAllowed() const {
    // Sculpt strokes of queued dabs only: Move, Tendril and the drag strokes work in strokeTo itself; painting,
    // masking and dynamic topology (which changes the layout the renderer packs for) stay in the frame loop.
    const bool recipe = strokeRecipe() != nullptr;
    return interactiveStrokes_ && (predictiveStrokes() || backgroundDabs()) && strokeSculpt_ && !strokePaint_ && !strokeMask_ && !strokeFaceGroup_ &&
           !doc_.sculptor.dyntopo.enabled && previewLod_ < 0 && !faceTakePlaying_ &&
           !doc_.mesh.micro && // (a micro level is sculpted and drawn by core/MicroSculpt and the MicroRenderer)
           (recipe || (strokeBrush_ != BrushType::Move && strokeBrush_ != BrushType::Tendril)) &&
           strokeType_ != StrokeType::DragRect && strokeType_ != StrokeType::DragDot;
}

bool App::solverBusy() const { return solver_ && solver_->busy(); }

bool App::strokeDraining() const { return asyncStroke_ && strokeFinishing_ && drag_ != Drag::Stroke; }

void App::runDrainQueue() {
    std::vector<std::pair<std::string, Args>> queued;
    queued.swap(drainQueue_); // (each runs once; one that queues again waits for the next stroke's end)
    const bool outer = std::exchange(runningQueue_, true);
    for (const auto& [name, args] : queued) {
        if (name == kHeldPress) replayHeldPointer();
        else if (name == kHeldSave) saveProjectTo(argString(args, "path")); // (waits once more when the press before it began a stroke)
        else runCommand(name, args);
    }
    // Not from inside the loop: a stroke drawn after that Save is further down the list, and would be lost with the app or land on
    // the next document. askUnsaved asks again when there is one.
    runningQueue_ = outer;
    if (!outer && afterQueue_) askUnsaved(std::exchange(afterQueue_, nullptr));
}

bool App::saveQueued() const {
    return std::any_of(drainQueue_.begin(), drainQueue_.end(), [](const auto& q) { return q.first == kHeldSave; });
}

bool App::unsaved() const { return doc_.dirty() || doc_.sculptor.strokeActive() || strokesWaiting(); }

bool App::settleStrokes() {
    // The longest one batch may take before it counts as stuck (a biggest brush at 28M vertices: about 15 s). Tests shorten it.
    static const double limit = [] {
        const char* v = std::getenv("SF_SETTLE_LIMIT_S");
        return v && *v ? std::max(0.1, std::strtod(v, nullptr)) : 60.0;
    }();
    auto stuck = [this] {
        status_ = "Not saved: the last stroke is not finished";
        SDL_Log("Strokes: gave up waiting for the last stroke (limit %.0f s a batch): nothing is written", limit);
        return false;
    };
    // A held press replays as a stroke of its own, which can hold the next press again: until nothing is left.
    // (Draining is asked beside the active stroke: were it ever true alone, a replayed press would be held again each round.)
    while (doc_.sculptor.strokeActive() || strokesWaiting()) {
        if (asyncStroke_ && solver_ && !solver_->waitFor(solverStuck_ ? 0.1 : limit)) { // (before endStroke touches anything: the stroke goes on)
            solverStuck_ = true; // (Quit after that doesn't wait a minute once more)
            return stuck();
        }
        // (dabs the coarse preview has shown go to the solver batch by batch, each with the same limit; stuck: endStroke would go on in a mesh
        // the solver still holds)
        if (!finishShownDabs(limit)) {
            solverStuck_ = true;
            return stuck();
        }
        solverStuck_ = false;
        const bool ending = doc_.sculptor.strokeActive() || strokeDraining();
        const size_t queued = drainQueue_.size(), held = heldPointer_.size();
        if (ending) endStroke();
        if (!drainQueue_.empty()) runDrainQueue();
        if (!ending && drainQueue_.size() >= queued && heldPointer_.size() >= held) return stuck(); // (a round that changed nothing)
    }
    return true;
}

App::HeldPointer App::heldNow(HeldPointer::Kind kind, float x, float y, float dx, float dy, Uint8 button, bool fromPen) const {
    return {kind,      x,           y,          dx,            dy,         button,    fromPen,   pointerEventNs_ ? pointerEventNs_ : SDL_GetTicksNS(),
            SDL_GetModState(), penButtons_, penEraser_, lastInputPen_, wintabPen_, penTiltX_, penTiltY_, penTracker_};
}

void App::applyHeld(const HeldPointer& h) {
    SDL_SetModState(h.keys);
    penButtons_ = h.penButtons;
    penEraser_ = h.penEraser;
    lastInputPen_ = h.inputPen;
    wintabPen_ = h.wintabPen;
    penTiltX_ = h.tiltX;
    penTiltY_ = h.tiltY;
    penTracker_ = h.pen;
}

void App::replayHeldPointer() {
    std::vector<HeldPointer> held;
    held.swap(heldPointer_);
    holdingPointer_ = false;
    if (strokeProbe_) strokeProbeSecond_ = strokeProbe_->size(); // (SF_MEASURE_TWO: the first stroke's dabs end here)
    heldReplay_ = std::exchange(heldShow_, HeldShow());
    const HeldPointer live = heldNow(HeldPointer::Up, 0.0f, 0.0f); // (the keys and the pen as they are now: back afterwards)
    // The whole held stroke arrives at once: thinning its backlog would drop most of what was drawn.
    dabQueue_.keep(true);
    for (const HeldPointer& h : held) {
        applyHeld(h);
        pointerEventNs_ = h.ns; // (the pen predictor's sample times: when they happened)
        if (h.kind == HeldPointer::Down) onMouseDown(h.x, h.y, h.button);
        else if (h.kind == HeldPointer::Move) onMouseMove(h.x, h.y, h.dx, h.dy, h.fromPen);
        else {
            // (a pen tap: its first pressure came after the press, with no move to place the dab)
            if (drag_ == Drag::Stroke && firstDabPending_ && penTracker_.readyForFirstDab()) firstDab(lastX_, lastY_);
            onMouseUp();
        }
    }
    dabQueue_.keep(false);
    applyHeld(live);
    pointerEventNs_ = 0;
    dropHeldShown(heldReplay_); // (no stroke came of it)
}

std::string App::drainStatus() const {
    std::string s = "Finishing stroke: ";
    for (size_t i = 0; i < drainQueue_.size(); ++i) s += (i ? ", " : "") + (drainQueue_[i].first == kHeldPress ? std::string("next stroke") : drainQueue_[i].first == kHeldSave ? std::string("save") : drainQueue_[i].first);
    return s + " queued (Esc cancels)";
}

void App::solverWait() {
    if (!solver_) return;
    solver_->wait();
    if (solver_->done) commitSolverBatch();
}

void App::commitSolverBatch() {
    StrokeSolver& s = *solver_;
    s.done = false;
    if (strokeFinishing_) strokeEndWorkMs_ += s.endWorkSeconds * 1000.0, s.endWorkSeconds = 0.0;
    if (strokeFinishing_ && s.finalize) ++strokeFinalizeCount_; // (more than one a release: the end work done twice)
    ++commits_;
    // SF_MEASURE_POP: the view before the commit, with and without the batch's preview.
    std::vector<uint8_t> withPreview, withoutPreview, after;
    const CanvasRect canvas = canvasRect();
    const float scale = std::min(1.0f, 640.0f / std::max(canvas.w, canvas.h));
    const int pw = std::max(1, int(canvas.w * scale)), ph = std::max(1, int(canvas.h * scale));
    auto render = [&](std::vector<uint8_t>& out) {
        std::string error;
        Camera cam = camera_;
        cam.aspect = float(pw) / float(ph);
        renderer_.renderToImage(cam, pw, ph, renderSettings_, out, error);
    };
    const bool probe = popProbe_ && !s.batch.empty();
    if (probe) {
        buildGhost();
        render(withPreview);
        std::vector<PathDab> batch;
        batch.swap(s.batch);
        buildGhost();
        render(withoutPreview);
        batch.swap(s.batch);
    }
    if (s.held) { // (shown at the stroke's end: the mesh keeps the list of what changed)
    } else if (s.uploadReady) {
        const auto t0 = std::chrono::steady_clock::now();
        { spans::Span sp("M.commit"); renderer_.commitStrokeUpload(s.upload); }
        s.uploadReady = false;
        static const bool log = std::getenv("SF_STROKE_LOG") != nullptr;
        if (log) SDL_Log("commit: at %.3f s, %.1f ms", double(SDL_GetTicksNS()) * 1e-9, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
    } else {
        syncScene(); // (the regular sync: a new grid, or a mesh the two-part upload doesn't handle)
    }
    if (strokeProbe_) strokeProbe_->insert(strokeProbe_->end(), s.probe.begin(), s.probe.end());
    if (strokeRadiusProbe_) strokeRadiusProbe_->insert(strokeRadiusProbe_->end(), s.radiusProbe.begin(), s.radiusProbe.end());
    if (strokeHitProbe_) strokeHitProbe_->insert(strokeHitProbe_->end(), s.hitProbe.begin(), s.hitProbe.end());
    if (s.prepSeconds > 0.0) prepSeconds_ = prepSeconds_ > 0.0 ? prepSeconds_ * 0.7 + s.prepSeconds * 0.3 : s.prepSeconds;
    if (!s.batch.empty()) {
        lastDabScreen_ = glm::vec2(s.batch.back().x, s.batch.back().y);
        if (s.view.lastHitSeen) noteStrokePoint(s.view.lastHit);
        if (s.dabSeconds > 0.0) dabSeconds_ = dabSeconds_ > 0.0 ? dabSeconds_ * 0.8 + s.dabSeconds * 0.2 : s.dabSeconds;
        // The fused batch size, toward kFusedBatchSeconds of work: scaled by how far this batch was from it (down at once, up
        // at most 2x a batch, kept fractional so it climbs back from 1 where fusing pays). It settles where a batch costs
        // the budget; on cores where one dab alone costs more, at one dab a batch.
        if (s.dabSeconds > 0.0 && doc_.sculptor.fusesBatches()) {
            const double size = double(s.batch.size()), from = size >= std::floor(fusedDabs_) ? fusedDabs_ : size;
            fusedDabs_ = std::clamp(from * std::clamp(kFusedBatchSeconds / (s.dabSeconds * size), 0.0, 2.0), 1.0, 64.0);
        }
    }
    if (doc_.sculptor.lastFrame.valid) {
        // The surface's curvature along the stroke (signed, 1 / radius; > 0 convex), from how the area normal
        // turned since the last frame, smoothed over the batches; small turns count as flat.
        const Sculptor::DabFrame& f = doc_.sculptor.lastFrame;
        const glm::vec3 d = f.center - ghostFrame_.center;
        const float dist = glm::length(d);
        const float angle = std::acos(std::clamp(glm::dot(glm::normalize(f.normal), glm::normalize(ghostFrame_.normal)), -1.0f, 1.0f));
        if (dist > 1e-6f) {
            float k = angle > glm::radians(0.5f) ? angle / dist : 0.0f;
            if (glm::dot(d, f.normal - ghostFrame_.normal) < 0.0f) k = -k; // normals converging: concave
            ghostCurvature_ = ghostCurvature_ == 0.0f ? k : ghostCurvature_ * 0.5f + k * 0.5f;
        }
        ghostFrame_ = f;
    }
    s.batch.clear();
    if (probe) {
        buildGhost();
        render(after);
        auto diff = [&](const std::vector<uint8_t>& a) {
            uint64_t sum = 0;
            for (size_t i = 1; i < a.size() && i < after.size(); i += 4) sum += uint64_t(std::abs(int(a[i]) - int(after[i])));
            return double(sum) / double(std::max<size_t>(1, after.size() / 4));
        };
        const double with = diff(withPreview);
        popWith_ += with;
        popWithout_ += diff(withoutPreview);
        popWorst_ = std::max(popWorst_, with);
        ++popCommits_;
    }
}

namespace {
size_t coarsePreviewMinimum() {
    static const size_t minimum = [] {
        const char* e = std::getenv("SF_COARSE_PREVIEW_REACH");
        return e && *e ? size_t(std::max(0LL, std::atoll(e))) : size_t(150000);
    }();
    return minimum;
}
} // namespace

bool App::coarsePreviewReady() {
    const bool on = coarsePreviewAllowed();
    if (!on || !asyncStroke_ || dabQueue_.empty()) return on && coarsePreview_.state == 1;
    if (coarsePreview_.state != 0) return coarsePreview_.state == 1;
    coarsePreview_.state = 2;
    if (strokeRecipe() || strokeMask_ || !strokeSculpt_ || rollStroke_ || strokeType_ == StrokeType::Spray || symmetry_.bind || strokeAlpha_ ||
        (alphaPool_ && !alphaPool_->empty()) || strokeBrush_ != BrushType::Standard || &displayedMesh() != &doc_.mesh || doc_.mesh.micro)
        return false;
    // An option the points can't follow (CoarsePreview::supports): today's path from the first dab, not a stroke that shows nothing.
    const PathDab& d = dabQueue_.items().front();
    const std::shared_ptr<const QueuedView> v = queuedView(d.number);
    if (!v || !CoarsePreview::supports(v->settings.brush, plainDab(*v, glm::vec3(0.0f), glm::vec3(0.0f), 1.0f, 1.0f))) return false;
    // (the last stroke ended a moment ago: its points aren't in the levels yet)
    if (!solverBusy() && renderer_.coarsePendingClusters() > 0) {
        syncScene();
        renderer_.settleCoarse(doc_.meshKey(doc_.activePart), doc_.mesh);
    }
    if (!renderer_.beginStrokePreview(doc_.meshKey(doc_.activePart), renderSettings_)) return false;
    // Few vertices in reach: the solver keeps up on its own (and shows the mesh in full).
    const size_t minimum = coarsePreviewMinimum();
    glm::vec3 at, n;
    float radius = 0.0f;
    PickSmoother once;
    const bool hit = pickCoarsePreview(renderer_.strokePreview(), once, *v, d.x, d.y, at, n, radius);
    if (hit) coarsePreview_.worldPerPixel = double(v->camera.worldPerPixel(at, v->canvas.h));
    const size_t reach = hit ? renderer_.strokePreviewReach(at, radius) : 0;
    if (std::getenv("SF_COARSE_LOG")) SDL_Log("coarse preview: %zu vertices in reach%s", reach, reach < minimum ? ": today's path" : "");
    if (reach < minimum) {
        renderer_.endStrokePreview(float(coarsePreview_.worldPerPixel));
        return false;
    }
    standCoarsePreview();
    return true;
}

void App::queueDab(const PathDab& d) {
    dabQueue_.push(d);
    if (!CoarsePreview::wanted() || !asyncStroke_) return;
    auto v = std::make_shared<QueuedView>(QueuedView{partCamera(), canvasRect(), dabSettings()});
    if (queuedViews_.empty() || !(*queuedViews_.back().second == *v)) queuedViews_.emplace_back(dabQueue_.given(), std::move(v));
}

std::shared_ptr<const App::QueuedView> App::queuedView(uint64_t number) const {
    for (auto it = queuedViews_.rbegin(); it != queuedViews_.rend(); ++it)
        if (it->first <= number) return it->second;
    return nullptr;
}

DabParams App::plainDab(const QueuedView& v, const glm::vec3& at, const glm::vec3& normal, float radius, float pressure) {
    const DabSettings& st = v.settings;
    pressure = st.pressureCurve.apply(pressure);
    DabParams p;
    p.center = at;
    p.viewDir = v.camera.forward();
    p.eye = v.camera.position(), p.hasEye = !v.camera.ortho;
    p.pickDir = v.camera.ortho ? v.camera.forward() : at - v.camera.position();
    p.pickNormal = normal;
    p.radius = radius * (st.pressureSize ? std::max(pressure, 0.05f) : 1.0f);
    p.strength = st.strength;
    p.pressure = st.pressureStrength ? pressure : 1.0f;
    p.invert = st.invert;
    p.focal = st.focal;
    p.accumulate = st.accumulate;
    p.frontFacesOnly = st.frontFacesOnly;
    p.connectedOnly = st.connectedOnly;
    p.viewFalloff = st.viewFalloff;
    p.surfaceDistance = st.surfaceDistance;
    p.contactFacing = st.contactFacing;
    p.visibleOnly = st.visibleOnly;
    p.autoMask = st.autoMask.any() ? &st.autoMask : nullptr; // (v outlives the dab)
    if (st.stencil.active()) p.stencil.stencil = &st.stencil;
    return p;
}

bool App::pickCoarsePreview(CoarsePreview& preview, PickSmoother& smoother, const QueuedView& v, float x, float y, glm::vec3& at, glm::vec3& normal, float& radius) {
    if (!preview.active()) return false;
    const Camera& cam = v.camera;
    const CanvasRect& c = v.canvas;
    const DabSettings& st = v.settings;
    struct Hit {
        glm::vec3 at{0.0f}, normal{0.0f}, dir{0.0f}, origin{0.0f};
    } hit;
    const auto cast = [&](float px, float py, Hit& h) {
        cam.screenRay(px - c.x, py - c.y, c.w, c.h, h.origin, h.dir);
        return preview.pick(h.origin, h.dir, h.at, h.normal, st.backfaceCulling);
    };
    if (!pickNearCursor(x, y, st.radiusPx, cast, hit)) return false;
    const float base = st.worldRadius > 0.0f ? st.worldRadius : st.radiusPx * cam.worldPerPixel(hit.at, c.h);
    // (the distance along the ray filtered as dabAt filters it)
    const glm::vec3 eye = cam.position(), ray = cam.ortho ? cam.forward() : hit.at - eye;
    if (const float len = glm::length(ray); len > 1e-9f) {
        const glm::vec3 dir = ray / len, from = cam.ortho ? hit.at - dir * glm::dot(hit.at - eye, dir) : eye;
        hit.at = from + dir * smoother.filter(glm::dot(hit.at - from, dir), base * 0.5f);
    }
    at = hit.at, normal = hit.normal, radius = base;
    return true;
}

// One dab of stroke `s`, to be moved on the points shown. The dabs come in their order, each once.
bool App::showDab(CoarsePreviewStroke& s, const PathDab& d, const std::shared_ptr<const QueuedView>& v, uint64_t penNs) {
    if (!v || !CoarsePreview::supports(v->settings.brush, plainDab(*v, glm::vec3(0.0f), glm::vec3(0.0f), 1.0f, 1.0f)) || v->settings.symmetry.bind) return false;
    s.lastNumber = d.number;
    // Groups as pumpStroke makes them: the stroke's first dab alone, then kCoarsePreviewGroup at a time, a new one where the view changes.
    bool group = false;
    if (s.grouped && d.number != s.firstNumber + 1) {
        if (s.groupLeft == 0 || s.groupView != v) group = true, s.groupLeft = kCoarsePreviewGroup, s.groupView = v;
        --s.groupLeft;
    }
    PathDab dab = d;
    if (dab.pressure < 0.0f) dab.pressure = strokePressure();
    renderer_.postStrokePreview([dab, v, group, penNs, postedNs = SDL_GetTicksNS(), pen = s.pen, smooth = pickSmoother_.amount](CoarsePreview& preview) -> std::optional<PreviewDab> {
        const uint64_t startNs = SDL_GetTicksNS();
        PreviewDab done = previewDab(preview, *pen, smooth, dab, *v, group);
        done.stroke = pen;
        done.penNs = penNs;
        done.number = dab.number, done.postedNs = postedNs, done.startNs = startNs, done.doneNs = SDL_GetTicksNS();
        return done;
    });
    return true;
}

// (on the preview's thread: nothing of the app's but what it is given)
PreviewDab App::previewDab(CoarsePreview& preview, PreviewPen& pen, float smooth, const PathDab& d, const QueuedView& v, bool group) {
    const Camera& cam = v.camera;
    const CanvasRect& c = v.canvas;
    const auto t0 = std::chrono::steady_clock::now();
    const auto since = [&] { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count(); };
    PreviewDab done;
    done.screen = glm::vec2(d.x, d.y);
    const double before[4] = {preview.reachMs, preview.planeMs, preview.moveMs, preview.refitMs};
#ifndef _WIN32
    timespec c0{}, c1{};
    clock_gettime(CLOCK_THREAD_CPUTIME_ID, &c0);
#endif
    if (group) preview.beginGroup();
    glm::vec3 at, n;
    float radius = 0.0f;
    pen.smoother.amount = smooth;
    done.found = pickCoarsePreview(preview, pen.smoother, v, d.x, d.y, at, n, radius);
    done.pickMs = since();
    if (!done.found) return done;
    static const bool where = std::getenv("SF_COARSE_WHERE") != nullptr;
    if (where) { // at an outline: a pixel to a side, a far depth or nothing
        const glm::vec3 eye = cam.position(), dir = cam.ortho ? cam.forward() : glm::normalize(at - eye);
        const glm::vec3 a = glm::normalize(glm::cross(dir, std::abs(dir.y) < 0.9f ? glm::vec3(0, 1, 0) : glm::vec3(1, 0, 0))), b = glm::cross(dir, a);
        const float px = cam.worldPerPixel(at, c.h);
        int misses = 0;
        float far = 0.0f;
        for (const glm::vec3& side : {a, -a, b, -b}) {
            const glm::vec3 to = at + side * px, from = cam.ortho ? to - dir * glm::dot(at - eye, dir) : eye;
            glm::vec3 q, m;
            if (!preview.pick(from, cam.ortho ? dir : to - eye, q, m, v.settings.backfaceCulling)) ++misses;
            else far = std::max(far, std::abs(glm::dot(q - at, dir)) / px);
        }
        SDL_Log("edge dab %llu misses %d depth %.1f", (unsigned long long)d.number, misses, double(far));
    }
    DabParams p = plainDab(v, at, n, radius, d.pressure);
    p.strokeDelta = pen.haveLast ? at - pen.lastHit : glm::vec3(0.0f);
    pen.lastHit = at;
    pen.haveLast = true;
    done.worldPerPixel = double(cam.worldPerPixel(at, c.h));
    done.moved = preview.dab(v.settings.brush, p, v.settings.symmetry, d.number);
    done.ms = since();
#ifndef _WIN32
    clock_gettime(CLOCK_THREAD_CPUTIME_ID, &c1);
    done.cpuMs = double(c1.tv_sec - c0.tv_sec) * 1e3 + double(c1.tv_nsec - c0.tv_nsec) * 1e-6;
#endif
    done.reachMs = preview.reachMs - before[0], done.planeMs = preview.planeMs - before[1], done.moveMs = preview.moveMs - before[2], done.refitMs = preview.refitMs - before[3];
    if (where) {
        const glm::vec3 to = preview.lastCentre();
        SDL_Log("shown dab %llu %.7g %.7g %.7g px %.7g r %.7g", (unsigned long long)d.number, double(at.x), double(at.y), double(at.z), done.worldPerPixel, double(p.radius));
        SDL_Log("shown centre %llu %.7g %.7g %.7g", (unsigned long long)d.number, double(to.x), double(to.y), double(to.z));
    }
    return done;
}

void App::takeStrokePreview(double limitSeconds) {
    spans::Span span_("M.takePreview");
    if (!renderer_.strokePreviewActive()) return;
    const auto t0 = std::chrono::steady_clock::now();
    previewTaken_.clear();
    const Renderer::PreviewTaken sent = renderer_.takeStrokePreview(previewTaken_, limitSeconds);
    static const bool log = std::getenv("SF_COARSE_LOG") != nullptr;
    CoarsePreviewStroke* last = &coarsePreview_;
    for (const PreviewDab& d : previewTaken_) {
        CoarsePreviewStroke* s = nullptr; // (none: its stroke was taken back meanwhile)
        for (CoarsePreviewStroke* one : {&coarsePreview_, &heldShow_.stroke, &heldReplay_.stroke})
            if (one->pen == d.stroke) s = one;
        if (!s) continue;
        last = s;
        s->pickMs += d.pickMs;
        if (log) { // (sent = in this frame's picture: the draw and the swap come on top)
            const auto ms = [](uint64_t from, uint64_t to) { return double(to - from) * 1e-6; };
            SDL_Log("split %llu points %zu reach %.2f plane %.2f move %.2f refit %.2f pick %.2f work %.2f cpu %.2f", (unsigned long long)d.number, d.moved, d.reachMs, d.planeMs, d.moveMs, d.refitMs, d.pickMs, d.ms, d.cpuMs);
            SDL_Log("preview dab %llu at %.1f: waited %.1f, worked %.1f (pick %.1f), packed and taken %.1f, posted to sent %.1f ms", (unsigned long long)d.number,
                    double(d.postedNs) * 1e-6, ms(d.postedNs, d.startNs), ms(d.startNs, d.doneNs), d.pickMs, ms(d.doneNs, SDL_GetTicksNS()), ms(d.postedNs, SDL_GetTicksNS()));
        }
        if (!d.found) {
            ++s->missed;
            continue;
        }
        s->worldPerPixel = d.worldPerPixel;
        s->points += d.moved;
        s->totalMs += d.ms;
        s->worstMs = std::max(s->worstMs, d.ms);
        if (d.moved) {
            ++s->shown;
            s->head = d.screen;
            if (proof_ && s == &coarsePreview_) proofDabsShown_.push_back(d.screen);
        } else ++s->unmoved;
        if (s != &coarsePreview_) coarsePreview_.heldShown = s->shown;
        if (log && d.penNs) SDL_Log("held dab %zu: pen to sent %.1f ms", s->shown, double(SDL_GetTicksNS() - d.penNs) * 1e-6);
    }
    last->bytes += sent.bytes;
    last->packMs += sent.packMs;
    previewFrameMs_ += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    last->mainMs += previewFrameMs_;
    last->mainWorstMs = std::max(last->mainWorstMs, previewFrameMs_);
    previewFrameMs_ = 0.0;
}

// The dabs queued since the last call, to be moved on the points shown. Before the pump takes them: every one is shown once.
void App::previewQueuedDabs() {
    spans::Span span_("M.queuePreview");
    const auto t0 = std::chrono::steady_clock::now();
    struct Spent {
        double& ms;
        std::chrono::steady_clock::time_point from;
        ~Spent() { ms += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - from).count(); }
    } spent{previewFrameMs_, t0};
    settleHeldPreview();
    if (coarsePreview_.state == 1 && !renderer_.strokePreviewStands()) { // (its levels are gone: a new layout, the Part removed)
        endCoarsePreview();
        return;
    }
    if (dabQueue_.empty() || dabQueue_.given() == coarsePreview_.lastNumber || !coarsePreviewReady()) return;
    for (const PathDab& d : dabQueue_.items()) {
        if (d.number <= coarsePreview_.lastNumber) continue;
        if (!showDab(coarsePreview_, d, queuedView(d.number))) {
            endCoarsePreview(); // (an option switched on in mid-stroke: from here on the picture is the solver's)
            return;
        }
    }
}

// The held press and its moves so far, as onMouseDown, firstDab and strokeTo will take them in the replay: a plain stroke of the brush the
// last one used. Anything else (another key or button, a tool, a steadied or rolled stroke) waits for the replay unshown.
void App::layHeldDabs() {
    HeldShow& hs = heldShow_;
    if (hs.stopped || hs.seen == heldPointer_.size()) return;
    const HeldPointer live = heldNow(HeldPointer::Up, 0.0f, 0.0f);
    const auto add = [&](PathDab d, bool stamp, Uint64 ns) {
        d.stamp = stamp;
        d.number = coarsePreview_.lastNumber + hs.dabs.size() + 1; // (the queue's next: nothing else is given one before the replay)
        QueuedView view{partCamera(), canvasRect(), dabSettings()}; // (with what beginStroke sets anew)
        DabSettings& st = view.settings;
        const auto curve = brushCurves_.find(pressureCurveKey(BrushType::Standard, nullptr));
        st.pressureCurve = curve == brushCurves_.end() ? PressurePoints() : curve->second;
        st.strength = strength_;
        st.smoothKeepVolume = smoothKeepVolume_;
        st.invert = invertToggle_ != (((inputMods() & SDL_KMOD_ALT) != 0) || (erasing() && eraserAction() == PenAction::Invert));
        if (hs.dabs.empty() || !(*hs.dabs.back().second == view)) hs.dabs.emplace_back(d, std::make_shared<QueuedView>(std::move(view)));
        else hs.dabs.emplace_back(d, hs.dabs.back().second);
        hs.when.push_back(ns);
    };
    for (; hs.seen < heldPointer_.size() && !hs.stopped; ++hs.seen) {
        const HeldPointer& h = heldPointer_[hs.seen];
        const bool pen = h.kind == HeldPointer::Move ? h.fromPen : h.inputPen;
        // (its first pressure may still come, and goes with this sample: PEN_AXIS in Tablet.cpp)
        if (h.kind != HeldPointer::Up && pen && !h.pen.readyForFirstDab() && hs.seen + 1 == heldPointer_.size()) break;
        if (dabQueue_.size() + hs.dabs.size() >= kHeldDabsShown) {
            status_ = "The model is catching up: the rest of this stroke shows shortly";
            break;
        }
        applyHeld(h);
        lastInputPen_ = pen;
        const SDL_Keymod mods = inputMods();
        if (h.kind == HeldPointer::Down) {
            const bool plain = hs.seen == 0 && h.button == SDL_BUTTON_LEFT && !(mods & (SDL_KMOD_SHIFT | SDL_KMOD_CTRL | SDL_KMOD_GUI)) &&
                               (!(mods & SDL_KMOD_ALT) || (!blenderStyle() && !mayaStyle() && doc_.partCount() == 1)) && !spaceHeld_ && !touchOrbitPress_;
            const bool brush = activeBrush() == BrushType::Standard && strokeBrush_ == BrushType::Standard && strokeSlot_ == ModifierSlot::None &&
                               heldSlot() == ModifierSlot::None && !strokeRecipe() && !paintMode_ && !paintRgb_ && !faceGroupMode_ && doc_.brushAlpha.empty() &&
                               !(alphaPool_ && !alphaPool_->empty()) && !(erasing() && eraserAction() != PenAction::Invert);
            const bool stroke = strokeType_ == StrokeType::Dots && !steadyOn() && !alphaOptions_.roll && !precisionActive_ && !symmetry_.local &&
                                !(worldSize_ && worldRadius_ > 0.0f) && insertType_.empty() && previewLod_ < 0;
            glm::vec3 origin, dir, at, n;
            partRay(h.x, h.y, origin, dir);
            if (!plain || !brush || !stroke || !renderer_.strokePreview().pick(origin, dir, at, n, renderSettings_.backfaceCulling)) {
                hs.stopped = true;
                break;
            }
            hs.mods = mods;
            hs.path.reset(h.x, h.y);
            hs.lastX = h.x, hs.lastY = h.y;
            hs.firstPending = pen && !penTracker_.readyForFirstDab();
            if (!hs.firstPending) {
                hs.lastPressure = strokePressure();
                add({h.x, h.y, hs.lastPressure}, true, h.ns);
            }
        } else if (h.kind == HeldPointer::Up) {
            if (hs.firstPending && penTracker_.readyForFirstDab()) add({hs.lastX, hs.lastY, strokePressure()}, true, h.ns);
            hs.stopped = true; // (its last dab; a press after it waits for this stroke)
        } else {
            if (mods != hs.mods) {
                hs.stopped = true;
                break;
            }
            if (hs.firstPending) {
                if (!penTracker_.readyForFirstDab() && penTracker_.everSampled()) {
                    hs.lastX = h.x, hs.lastY = h.y;
                    hs.path.reset(h.x, h.y);
                    continue;
                }
                hs.firstPending = false;
                hs.lastPressure = strokePressure();
                add({hs.lastX, hs.lastY, hs.lastPressure}, true, h.ns);
            }
            const float p1 = strokePressure();
            std::vector<PathDab> laid;
            hs.path.addSample(h.x, h.y, hs.lastPressure, p1, dabSpacingPx(radiusPx_, 0.15f), interactiveStrokes_, laid);
            for (const PathDab& d : laid) add(d, false, h.ns);
            hs.lastX = h.x, hs.lastY = h.y, hs.lastPressure = p1;
        }
    }
    applyHeld(live);
}

void App::showHeldStroke() {
    spans::Span span_("M.showHeld");
    HeldShow& hs = heldShow_;
    if (!holdingPointer_ || heldPointer_.empty() || coarsePreview_.state != 1 || dabQueue_.given() != coarsePreview_.lastNumber || !renderer_.strokePreviewStands()) return;
    layHeldDabs();
    if (hs.drawn == hs.dabs.size()) return;
    if (hs.drawn == 0) {
        PoolInline alone; // (the pool is the solver's)
        CoarsePreview& preview = renderer_.strokePreview();
        preview.endGroups(); // (as a stroke begins: its first dab on the surface the last one left)
        const PathDab& d = hs.dabs.front().first;
        glm::vec3 at, n;
        float radius = 0.0f;
        PickSmoother once;
        const QueuedView& v = *hs.dabs.front().second;
        if (!pickCoarsePreview(preview, once, v, d.x, d.y, at, n, radius) || renderer_.strokePreviewReach(at, radius) < coarsePreviewMinimum()) {
            hs.stopped = true; // (the replay will decide the same: today's path)
            hs.dabs.clear();
            return;
        }
        preview.tryOut();
        hs.stroke = CoarsePreviewStroke();
        hs.stroke.grouped = previewInGroups();
        hs.stroke.firstNumber = hs.stroke.lastNumber = coarsePreview_.lastNumber;
    }
    for (; hs.drawn < hs.dabs.size(); ++hs.drawn) {
        const auto& [d, v] = hs.dabs[hs.drawn];
        if (showDab(hs.stroke, d, v, hs.when[hs.drawn])) continue;
        hs.stopped = true;
        hs.dabs.resize(hs.drawn);
        break;
    }
}

bool App::takeHeldPreview() {
    HeldShow& h = heldReplay_;
    if (h.drawn == 0 || h.stroke.firstNumber != dabQueue_.given() || !asyncStrokeAllowed() || !renderer_.strokePreviewStands()) return false;
    h.dabs.resize(h.drawn);
    coarsePreview_ = std::move(h.stroke);
    standCoarsePreview();
    coarsePreview_.expected = std::move(h.dabs);
    h = HeldShow();
    return true;
}

void App::settleHeldPreview() {
    if (coarsePreview_.expected.empty()) return;
    const auto shown = std::exchange(coarsePreview_.expected, {});
    size_t same = 0;
    for (const PathDab& d : dabQueue_.items()) {
        if (same == shown.size()) break;
        const PathDab& e = shown[same].first;
        const std::shared_ptr<const QueuedView> v = queuedView(d.number);
        if (d.number != e.number || d.x != e.x || d.y != e.y || d.pressure != e.pressure || d.stamp != e.stamp || !v || !(*v == *shown[same].second)) break;
        ++same;
    }
    renderer_.postStrokePreview([](CoarsePreview& preview) -> std::optional<PreviewDab> {
        preview.keep();
        return std::nullopt;
    });
    if (same == shown.size()) return;
    // Another stroke than the one shown (the view, the brush or its size changed meanwhile): the preview starts over, as for any stroke.
    ++heldTakenBack_;
    if (std::getenv("SF_COARSE_LOG")) SDL_Log("held stroke: taken back, dab %zu of %zu came out otherwise", same + 1, shown.size());
    renderer_.endStrokePreview(float(coarsePreview_.worldPerPixel));
    const uint64_t first = coarsePreview_.firstNumber;
    coarsePreview_ = CoarsePreviewStroke();
    coarsePreview_.firstNumber = coarsePreview_.lastNumber = first;
}

// What a waiting press showed goes: it is dropped (Esc), or it was no stroke. The stroke before it, if still being solved, stays as shown.
void App::dropHeldShown(HeldShow& h) {
    if (h.drawn > 0 && renderer_.strokePreviewStands()) {
        ++heldTakenBack_;
        if (asyncStroke_ && coarsePreview_.state == 1) {
            renderer_.postStrokePreview([](CoarsePreview& preview) -> std::optional<PreviewDab> {
                preview.takeBack();
                return std::nullopt;
            });
        } else {
            renderer_.endStrokePreview(float(h.stroke.worldPerPixel));
        }
        coarsePreview_.heldShown = 0;
    }
    h = HeldShow();
}

void App::endCoarsePreview() {
    if (coarsePreview_.state != 1) return;
    coarsePreview_.state = 2;
    const bool over = !heldPreviewStands(); // (else a waiting stroke is shown on it: it goes on into that one)
    if (over) renderer_.cancelStrokePreview();
    takeStrokePreview();
    if (std::getenv("SF_COARSE_LOG") && coarsePreview_.shown) {
        const double k = 1.0 / double(coarsePreview_.shown);
        if (over) {
            const CoarsePreview& v = renderer_.strokePreview();
            SDL_Log("coarse preview: search tree %.1f ms at the press, following the points %.1f ms over the stroke", v.treeMs, v.refitMs);
            SDL_Log("coarse preview: ms a dab on its thread: pick %.2f, reach %.2f, plane %.2f, move %.2f; pack %.2f", coarsePreview_.pickMs * k, v.reachMs * k,
                    v.planeMs * k, v.moveMs * k, coarsePreview_.packMs * k);
        }
        SDL_Log("coarse preview: on the main thread %.2f ms a dab, %.2f the worst frame", coarsePreview_.mainMs * k, coarsePreview_.mainWorstMs);
    }
    if (over) renderer_.endStrokePreview(float(coarsePreview_.worldPerPixel));
    if (std::getenv("SF_STROKE_LOG") || std::getenv("SF_COARSE_LOG"))
        SDL_Log("coarse preview: %llu dabs queued, %zu shown, %zu not found, %zu moved nothing; a dab %.2f ms mean, %.2f worst, %zu points, %.2f MB sent a dab",
                (unsigned long long)(dabQueue_.given() - coarsePreview_.firstNumber), coarsePreview_.shown, coarsePreview_.missed, coarsePreview_.unmoved,
                coarsePreview_.shown ? coarsePreview_.totalMs / double(coarsePreview_.shown) : 0.0, coarsePreview_.worstMs,
                coarsePreview_.shown ? coarsePreview_.points / coarsePreview_.shown : size_t(0),
                coarsePreview_.shown ? double(coarsePreview_.bytes) / 1e6 / double(coarsePreview_.shown) : 0.0);
}

void App::pumpStroke() {
    if (!asyncStroke_) return;
    if (kelvinStrokeBrush()) return; // (Kelvinlet strokes hand their moves over in kelvinCatchUp)
    previewQueuedDabs();
    showHeldStroke();
    if (!solver_) solver_ = std::make_unique<StrokeSolver>(*this);
    spans::point("M.pump", spans::now(), solver_->busy() ? 1 : 0);
    if (solver_->busy()) return;
    if (solver_->done) commitSolverBatch();
    if (dabQueue_.empty() && strokeFinishing_ && !solver_->finalize) {
        // Released: the stroke's end work on the solver thread too (a draft's normals and cavities, the exact
        // culling bounds of what it moved), then the end.
        StrokeSolver& s = *solver_;
        s.batch.clear();
        s.finalize = true;
        s.catchUp = false;
        s.view.camera = partCamera();
        s.view.canvas = canvasRect();
        s.view.probe = nullptr;
        s.view.radiusProbe = nullptr;
        s.view.hitProbe = nullptr;
        s.view.settings = dabSettings();
        s.uploadId = doc_.meshKey(doc_.activePart);
        renderer_.setPersistentUpload(fastUploadOn());
    renderer_.bindStrokeUpload(s.uploadId, s.upload); // (the slot, found here: the thread doesn't walk the renderer's list)
        s.prepare = &displayedMesh() == &doc_.mesh;
        s.upload.lastDab = dabQueue_.taken(); // (none waits: the last one given)
        s.held = coarsePreview_.state == 1 && heldPreviewStands(); // (the next stroke is shown already: nobody sees this one's end alone)
        s.start();
        return;
    }
    if (dabQueue_.empty()) {
        if (strokeFinishing_) {
            static const bool log = std::getenv("SF_STROKE_LOG") != nullptr;
            const auto t0 = std::chrono::steady_clock::now();
            { spans::Span sp("E.finish"); finishStrokeNow(); } // released, and every dab is on the GPU
            drainNextFrame_ = !drainQueue_.empty(); // then what a shortcut asked for meanwhile, in order, next frame
            if (log) SDL_Log("stroke end: at %.3f s, %.1f ms", double(SDL_GetTicksNS()) * 1e-9, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
            return;
        }
        // The pen rests (no dabs for a tenth of a second): the exact normals behind the brush (Fast Big Brushes)
        // catch up meanwhile. (Not while dabs keep coming: a catch-up batch would hold the next one back.)
        // (nor in fixed groups: how long the pen rests would show in the mesh)
        if (coarsePreview_.kept && coarsePreview_.grouped) return;
        if (!doc_.sculptor.normalsPending() || double(SDL_GetTicksNS()) * 1e-9 - lastDabsQueued_ < 0.1) return;
        StrokeSolver& s = *solver_;
        s.batch.clear();
        s.finalize = false;
        s.catchUp = true;
        s.view.camera = partCamera();
        s.view.canvas = canvasRect();
        s.view.probe = nullptr;
        s.view.radiusProbe = nullptr;
        s.view.hitProbe = nullptr;
        s.view.settings = dabSettings();
        s.uploadId = doc_.meshKey(doc_.activePart);
        renderer_.bindStrokeUpload(s.uploadId, s.upload);
        s.prepare = &displayedMesh() == &doc_.mesh;
        s.upload.lastDab = dabQueue_.taken(); // (none waits: the last one given)
        s.held = false;
        s.start();
        return;
    }
    // The next batch, oldest first: about kBatchSeconds of work, or as much as packing its upload costs (so the
    // packing, per batch, stays at most about half the work), at least one dab; once the pen has lifted, every
    // dab left (the preview shows them all: only the end result is waited for), with the stroke's end work.
    StrokeSolver& s = *solver_;
    // (Background dabs: about a frame of work, which the solver does while the frame draws: at least as many dabs
    // a frame as the frame loop placed, however long the frame.)
    const double target = std::max(predictiveStrokes() ? kBatchSeconds : std::max(kBackgroundBatchSeconds, frameSeconds_ * 0.8),
                                   prepSeconds_);
    size_t n = dabSeconds_ > 0.0 ? size_t(std::clamp(target / dabSeconds_, 1.0, 64.0)) : 1;
    // A big brush's batch goes through the vertices together (Fast Big Brushes): about kFusedBatchSeconds of
    // dabs at once (every dab left once the pen has lifted).
    if (doc_.sculptor.fusesBatches()) n = size_t(fusedDabs_);
    if (strokeFinishing_) n = 64;
    // Shown on the coarse level, with Fast Big Brushes: the stroke's first dab alone, then groups of 16 by the dabs' order, the rest once the pen
    // has lifted. A group is worked through together, so what the mesh becomes must not depend on how many were waiting.
    const bool grouped = coarsePreview_.kept && coarsePreview_.grouped;
    if (grouped) n = dabQueue_.items().front().number == coarsePreview_.firstNumber + 1 ? 1 : kCoarsePreviewGroup;
    // Each dab with the view it was queued (and shown) with: a batch ends where that changes.
    std::shared_ptr<const QueuedView> kept;
    if (coarsePreview_.kept) {
        kept = queuedView(dabQueue_.items().front().number);
        size_t same = 0;
        for (const PathDab& d : dabQueue_.items()) {
            if (same == n || queuedView(d.number) != kept) break;
            ++same;
        }
        if (grouped && !strokeFinishing_ && same < n && same == dabQueue_.size()) return; // (the rest of the group is still to come)
        n = std::max<size_t>(1, same);
    }
    s.batch.clear();
    while (!dabQueue_.empty() && s.batch.size() < n) s.batch.push_back(dabQueue_.pop());
    // (the end work brings every normal up to date before the batch's dabs: for groups it is a batch of its own, after the last)
    s.finalize = strokeFinishing_ && dabQueue_.empty() && !grouped;
    s.catchUp = false; // (dabs are coming: the exact normals wait for a pause or the release)
    lastDabsQueued_ = double(SDL_GetTicksNS()) * 1e-9;
    spans::point("M.start", spans::now(), double(dabQueue_.size()));
    s.view.camera = kept ? kept->camera : partCamera();
    s.view.canvas = kept ? kept->canvas : canvasRect();
    s.view.probe = strokeProbe_ ? &s.probe : nullptr;
    s.view.radiusProbe = strokeProbe_ ? &s.radiusProbe : nullptr;
    s.view.hitProbe = strokeHitProbe_ ? &s.hitProbe : nullptr;
    s.view.settings = kept ? kept->settings : dabSettings();
    s.uploadId = doc_.activePartInfo().id;
    renderer_.setPersistentUpload(fastUploadOn());
    renderer_.bindStrokeUpload(s.uploadId, s.upload); // (the slot, found here: the thread doesn't walk the renderer's list)
    s.prepare = &displayedMesh() == &doc_.mesh; // (a previewed LOD shows instead: nothing to pack)
    renderer_.setDraftNormals(doc_.sculptor.draftActive() ? s.uploadId : 0);
    s.upload.lastDab = dabQueue_.taken(); // (this batch's last: those still waiting are after it)
    while (queuedViews_.size() > 1 && queuedViews_[1].first <= dabQueue_.taken() + 1) queuedViews_.pop_front(); // (no waiting dab has it)
    s.held = coarsePreview_.state == 1 && (!s.finalize || heldPreviewStands()); // (nobody sees it while the preview stands: up to 313 MB a batch on 28M)
    s.start();
    // Background dabs: a batch is waited for here up to a frame's share of work, so a light one shows in this frame
    // as in the frame loop's own path; a heavier one goes on while the frame draws, and the next frame commits it.
    // (How often the batch isn't done in time: a stroke whose solver is the bottleneck. The frame loop then stops
    // overlapping the GPU with it: see App::run.)
    if (!previewStrokes() && dabSeconds_ > 0.0) {
        spans::Span waitSpan("M.waitSolver");
        const bool inTime = s.waitFor(kBackgroundBatchSeconds * 1.25);
        waitSpan.end();
        solverLateShare_ += 0.1 * ((inTime ? 0.0 : 1.0) - solverLateShare_);
        // (On above a fifth late, off below one in twenty: Lucy 28M's ~35% stays on between its late runs.)
        if (solverLateShare_ > 0.2) solverBound_ = true;
        else if (solverLateShare_ < 0.05) solverBound_ = false;
        if (inTime && s.done) commitSolverBatch();
    }
}

bool App::liveMoveEnabled(size_t region) const {
    static const int env = [] {
        const char* v = std::getenv("SF_LIVE_MOVE");
        return v && *v ? (*v == '0' ? 0 : 1) : -1;
    }();
    // Big grabs on dense meshes always (floor tier, a 3.5M triangle Voxel Remesh: a 240 px Move otherwise trails the pen
    // by over 100 ms, a whole-head one by 400 ms; a 60 px one keeps up on the CPU, which then draws the mesh coarse).
    // The preference turns it on for every mesh and grab.
    auto number = [](const char* name, size_t fallback) { // (UI tests: a small sphere)
        const char* v = std::getenv(name);
        return v && *v ? size_t(std::max(1LL, std::atoll(v))) : fallback;
    };
    if (env >= 0) return env == 1;
    return uiPrefs_.liveMove || (doc_.mesh.vertexCount() >= number("SF_LIVE_MOVE_VERTICES", kLiveMoveAutoVertices) &&
                                 region >= number("SF_LIVE_MOVE_REGION", kLiveMoveAutoRegion));
}

void App::commitLiveMove() {
    if (!liveMove_.active) return;
    liveMove_.active = false;
    // One grab with the whole move: the weights are the grab's own, so this is the sum of the per-frame grabs.
    if (glm::dot(liveMove_.delta, liveMove_.delta) > 0.0f) doc_.sculptor.grab(doc_.mesh, doc_.bvh, liveMove_.delta);
    renderer_.setGhost(0, GhostStroke());
}

// A stroke the coarse preview has shown, ended before its waiting dabs are solved (a save, a command, closing): the rest goes to the solver as it
// would have gone, each dab with the size, settings and view it was queued with and in the same groups, only waited for here. With a limit: false
// when one batch takes longer than that. The solver then still has the mesh, so nothing may end the stroke; it goes on as it was.
bool App::finishShownDabs(double limitSeconds) {
    if (!asyncStroke_ || !coarsePreview_.kept) return true;
    const bool released = strokeFinishing_;
    while (!dabQueue_.empty()) {
        const size_t waiting = dabQueue_.size();
        pumpStroke();
        if (limitSeconds > 0.0 && solver_ && !solver_->waitFor(limitSeconds)) {
            strokeFinishing_ = released; // (the pen still down: more dabs come, and full groups wait for them)
            return false;
        }
        solverWait();
        if (dabQueue_.size() < waiting) continue;
        if (strokeFinishing_) break; // (it took none: they are placed by endStroke, as without the preview)
        // (Left as it is: given up in this short rest with the pen still down, the dabs drawn afterwards are in other groups than without the save.)
        strokeFinishing_ = true;     // (only the rest, less than a group, is left: no dab comes after it)
    }
    return true;
}

void App::finishStrokeNow() {
    const auto endStart = std::chrono::steady_clock::now();
    struct EndWork { // (the bench's release_end_ms: this too is the stroke's end work)
        App& app;
        std::chrono::steady_clock::time_point t0;
        ~EndWork() { app.strokeEndWorkMs_ += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count(); }
    } endWork{*this, endStart};
    commitLiveMove();
    if (solver_) solver_->finalize = false;
    doc_.sculptor.flushDraft(doc_.mesh, doc_.bvh); // (a draft stroke ended here rather than on the solver thread)
    renderer_.setDraftNormals(0);
    if (asyncStroke_) renderer_.refineStrokeBounds(doc_.meshKey(doc_.activePart), displayedMesh()); // (the quick ones)
    endCoarsePreview(); // (every dab is in the mesh)
    if (const char* v = std::getenv("SF_MEASURE_VERIFY"); v && *v == '1') { // (the check can tell a pass from a preview that never ran)
        std::printf("coarse preview: %zu dabs\n", coarsePreview_.shown);
        std::fflush(stdout);
    }
    strokeFinishing_ = false;
    asyncStroke_ = false;
    renderer_.setGhost(0, GhostStroke());
    ghostHeadValid_ = false;
    strokeMask_ = false;
    strokeFaceGroup_ = false;
    maskClickPending_ = false;
    firstDabPending_ = false;
    // Preferences > Performance shows what the stroke cost (and Help > Record a performance trace writes it).
    const bool traceStroke = doc_.sculptor.timings.dabs > 0 && perftrace::on();
    if (doc_.sculptor.timings.dabs > 0) {
        perf_.lastStroke = doc_.sculptor.timings;
        perf_.lastStrokeSyncMs = perf_.strokeSyncMs;
        perf_.lastStrokeFrames = perf_.strokeFrames;
    }
    doc_.sculptor.timings = {};
    perf_.strokeSyncMs = 0.0;
    perf_.strokeFrames = 0;
    if (const size_t bad = doc_.sculptor.nonFiniteDabs) // (gh#229: the dabs were dropped, the mesh is as it was)
        SDL_Log("stroke: %zu dabs of %s dropped: the brush computed a non-finite offset (pressure %.3f)", bad,
                brushLabel(strokeBrush_), double(strokePressure()));
    UndoRecord r = doc_.sculptor.endStroke();
    if (coarsePreview_.kept) doc_.sculptor.adaptiveDabs = fastBigBrushes();
    if (!doc_.sculptor.droppedSetsNote.empty()) toastInViewport(doc_.sculptor.droppedSetsNote, 5.0); // (also the status line)
    if (traceStroke) tracePerfStroke(r.label);
    finishPaintStroke(r);
    if (const size_t fixed = doc_.sculptor.lastFixedStrokes())
        status_ = fixed == 1 ? "1 editable stroke under this one is now fixed in place"
                             : std::to_string(fixed) + " editable strokes under this one are now fixed in place";
    strokeEndedForRemesh(r); // Tool > Remesh > Remesh after each stroke (#121): stretched enough to remesh?
    if (!r.empty()) {
        doc_.undo.push(std::move(r));
        doc_.modified = true;
        updateTitle();
    }
}

App::DabSettings App::dabSettings() const {
    DabSettings st;
    st.radiusPx = radiusPx_;
    st.worldRadius = worldSize_ && worldRadius_ > 0.0f ? worldRadius_ : 0.0f;
    st.pressureCurve = strokeCurve_;
    st.strength = precisionActive_ ? precisionIntensity_ : strokeStrength(); // Shift+Alt mid-stroke (Precision.cpp)
    st.smoothStrength = smoothStrength_;
    st.smoothKeepVolume = smoothKeepVolume_ != strokeAltSmooth_;
    st.smoothGroupBorders = smoothGroupBorders_;
    st.accumulate = accumulate_;
    st.focal = focalShift_;
    st.maskStrength = maskStrength_;
    st.sprayScatter = sprayScatter_;
    st.alphaOptions = alphaOptions_;
    st.pressureSize = pressureSizeOn();
    st.pressureStrength = pressureStrengthOn();
    st.invert = strokeInvert_;
    st.frontFacesOnly = strokeMask_ ? uiPrefs_.maskPenFrontFaces : frontFacesOnly_; // (the Mask Pen has its own, on by default)
    st.connectedOnly = uiPrefs_.connectedOnly;
    st.viewFalloff = uiPrefs_.viewFalloff;
    st.surfaceDistance = uiPrefs_.surfaceDistance;
    st.contactFacing = uiPrefs_.contactFacing;
    st.visibleOnly = uiPrefs_.visibleOnly;
    st.facingAngle = uiPrefs_.facingAngle;
    st.autoMask = autoMask_;
    st.mask = strokeMask_;
    st.faceGroup = strokeFaceGroup_;
    st.faceGroupId = strokeFaceGroupId_;
    st.paint = strokePaint_;
    st.sculpt = strokeSculpt_;
    st.visible = doc_.activePartInfo().visible;
    st.backfaceCulling = renderSettings_.backfaceCulling;
    st.brush = strokeBrush_;
    st.strokeType = strokeType_;
    st.symmetry = symmetry_;
    // A predictive stroke works from its own copies of the recipe and alpha (made when it began).
    st.recipe = asyncStroke_ ? strokeRecipe_.get() : strokeRecipe();
    st.alpha = asyncStroke_ ? strokeAlpha_.get() : &doc_.brushAlpha; // (null: round)
    st.pool = alphaPool_;
    st.stencil = doc_.stencil;
    st.vdmOwner = doc_.brushVdm;
    st.vdm = st.vdmOwner.get();
    return st;
}

bool App::pickWith(const DabView& view, float x, float y, RayHit& hit) const {
    if (!view.settings.visible) return false;
    glm::vec3 origin, dir;
    view.camera.screenRay(x - view.canvas.x, y - view.canvas.y, view.canvas.w, view.canvas.h, origin, dir);
    return frontRaycast(origin, dir, hit, view.settings.backfaceCulling);
}

double App::pointerEventSeconds() const {
    // SDL stamps events with SDL_GetTicksNS's clock; one in the future (a clock skew) counts as now.
    const Uint64 now = SDL_GetTicksNS();
    return double(pointerEventNs_ && pointerEventNs_ <= now ? pointerEventNs_ : now) * 1e-9;
}

glm::vec2 App::predictedPointer() const {
    if (!previewStrokes() || drag_ != Drag::Stroke || !asyncStroke_) return glm::vec2(mouseX_, mouseY_);
    // To when this frame reaches the screen: about a frame after the newest sample.
    const double ahead = std::clamp(frameSeconds_, 0.004, PenPredictor::kMaxAhead);
    return penPredictor_.predict(pointerLatestAt_ + ahead, pointerLatest_);
}

bool App::ghostSurface(const glm::vec3& origin, const glm::vec3& dir, glm::vec3& at, glm::vec3& normal) const {
    const glm::vec3 n0 = glm::normalize(ghostFrame_.normal);
    const float denom = glm::dot(dir, n0);
    if (std::abs(denom) < 1e-4f) return false;
    const float tp = glm::dot(ghostFrame_.center - origin, n0) / denom; // the tangent plane
    if (tp <= 0.0f) return false;
    at = origin + dir * tp;
    normal = n0;
    if (ghostCurvature_ == 0.0f) return true;
    // The sphere: centre one radius behind (convex) or in front of (concave) the last dab, along its normal.
    const float R = 1.0f / std::abs(ghostCurvature_), side = ghostCurvature_ > 0.0f ? 1.0f : -1.0f;
    const glm::vec3 C = ghostFrame_.center - n0 * (side * R);
    const glm::vec3 oc = origin - C;
    const float b = glm::dot(oc, dir), cc = glm::dot(oc, oc) - R * R, disc = b * b - cc;
    if (disc < 0.0f) return true; // (the ray misses it: the plane)
    const float sq = std::sqrt(disc);
    const float t = std::abs(-b - sq - tp) < std::abs(-b + sq - tp) ? -b - sq : -b + sq; // the root nearer the plane's
    if (t <= 0.0f) return true;
    at = origin + dir * t;
    normal = glm::normalize(at - C) * side;
    return true;
}

void App::buildGhost() {
    takeStrokePreview(kPreviewSendSeconds);
    ghostHeadValid_ = false;
    renderer_.setScreenStroke(GhostStroke()); // (set again below when this frame's dabs draw on the screen)
    const uint32_t id = doc_.meshKey(doc_.activePart); // (the renderer's slot: linked Parts share it)
    if (liveMove_.active) { // Live Move: one "dab" per mirror, the whole move so far
        GhostStroke g;
        g.kind = GhostKind::Move;
        g.focal = focalShift_;
        std::vector<SymCopy> mirrors = Sculptor::copies(symmetry_);
        if (mirrors.size() > GhostStroke::kMaxMirrors) mirrors.resize(GhostStroke::kMaxMirrors);
        for (uint32_t m = 0; m < mirrors.size(); ++m) {
            GhostDab d;
            d.center = mirrors[m].point(liveMove_.center);
            d.radius = liveMove_.radius;
            d.normal = mirrors[m].m * liveMove_.delta;
            d.strength = liveMove_.scale;
            d.areaCenter = d.center;
            d.mirror = m;
            g.dabs.push_back(d);
        }
        renderer_.setGhost(id, g);
        return;
    }
    static const bool noGhost = [] { // SF_GHOST=0: the solver thread without the preview (for comparison)
        const char* v = std::getenv("SF_GHOST");
        return v && *v == '0';
    }();
    if (!asyncStroke_ || !solver_ || (!previewStrokes() && coarsePreview_.state != 1) || noGhost) {
        renderer_.setGhost(id, GhostStroke());
        return;
    }
    if (coarsePreview_.state == 1) { // (the points already show every queued dab)
        ghostHead_ = coarsePreview_.head;
        ghostHeadValid_ = coarsePreview_.shown > 0;
        renderer_.setGhost(id, GhostStroke());
        return;
    }
    GhostStroke g;
    g.kind = strokeRecipe() ? GhostKind::None : ghostKindForBrush(int(strokeBrush_));
    g.invert = strokeInvert_;
    g.focal = focalShift_;
    g.edge = ghostEdge_;
    // Where the dabs not on the GPU yet are on screen: those in flight, those waiting, and the head.
    struct Screen {
        float x, y, pressure, weight;
    };
    std::vector<Screen> pending;
    for (const PathDab& d : solver_->batch) pending.push_back({d.x, d.y, d.pressure, 1.0f});
    for (const PathDab& d : dabQueue_.items()) pending.push_back({d.x, d.y, d.pressure, 1.0f});
    // The head: from the last dab to where the pen will be when this frame shows (not for strokes that move the
    // pointer's path: Steady Stroke, the precision drag, a Shift line, jitter or spray), in part, as the dabs the pen is about to lay.
    const float spacing = dabSpacingPx(radiusPx_, strokeRecipe() ? strokeRecipe()->spacing : 0.15f);
    if (drag_ == Drag::Stroke && !steadyOn() && !precisionActive_ && precision_.caughtUp() &&
        strokeType_ != StrokeType::Spray && !straight_.active && !rollStroke_ && // (Roll: a tile is laid once the pen has passed it)
        !(strokeRecipe() && strokeRecipe()->jitter > 0.0f)) {
        const glm::vec2 head = predictedPointer();
        const glm::vec2 from = !pending.empty() ? glm::vec2(pending.back().x, pending.back().y) : lastDabScreen_;
        const float gap = glm::distance(head, from);
        const bool moving = glm::length(penPredictor_.velocity()) > 20.0f; // px / s
        if (moving && gap > 0.2f * spacing)
            pending.push_back({head.x, head.y, lastStrokePressure_, std::min(1.0f, gap / spacing)});
    }
    if (!pending.empty()) {
        ghostHead_ = glm::vec2(pending.back().x, pending.back().y);
        ghostHeadValid_ = true;
    }
    // (a bind-pose mirror lands each dab by the skin: the preview would draw the world-plane copies, so it waits for the dabs)
    if (g.kind == GhostKind::None || pending.empty() || !ghostFrame_.valid || symmetry_.bind) {
        renderer_.setGhost(id, GhostStroke());
        return;
    }
    // Each dab's surface point and normal: where its ray meets the surface as the last dabs placed describe it, a
    // sphere through the last one with the curvature the last two show (their normals turn by an angle over the
    // distance between them), or its tangent plane where they don't turn. The solver's result replaces the
    // estimate when it arrives.
    const CanvasRect c = canvasRect();
    const glm::vec3 n0 = glm::normalize(ghostFrame_.normal);
    const float depth = glm::dot(ghostFrame_.center - ghostFrame_.areaCenter, n0); // area centre below the surface
    std::vector<SymCopy> mirrors = Sculptor::copies(symmetry_);
    if (mirrors.size() > GhostStroke::kMaxMirrors) mirrors.resize(GhostStroke::kMaxMirrors); // (the shader's groups)
    const size_t perMirror = GhostStroke::kMaxDabs / std::max<size_t>(1, mirrors.size());
    std::vector<GhostDab> base;
    const Camera cam = partCamera();
    for (const Screen& sd : pending) {
        if (base.size() >= perMirror) break;
        glm::vec3 origin, dir, n;
        cam.screenRay(sd.x - c.x, sd.y - c.y, c.w, c.h, origin, dir);
        GhostDab d;
        if (!ghostSurface(origin, dir, d.center, n)) continue;
        d.radius = (worldSize_ && worldRadius_ > 0.0f ? worldRadius_ : radiusPx_ * cam.worldPerPixel(d.center, c.h)) *
                   (pressureSizeOn() ? std::max(sd.pressure, 0.05f) : 1.0f);
        d.normal = n;
        d.strength = std::clamp(strokeIntensity(), 0.0f, 1.0f) *
                     std::clamp(pressureStrengthOn() ? sd.pressure : 1.0f, 0.0f, 1.0f);
        d.areaCenter = d.center - n * depth;
        d.weight = sd.weight;
        d.up = screenUpVector(lastDabAngle_); // (the square tip of Clay Block turns with the dabs' angle)
        base.push_back(d);
    }
    for (uint32_t m = 0; m < mirrors.size(); ++m)
        for (const GhostDab& b : base) {
            GhostDab d = b;
            d.center = mirrors[m].point(b.center);
            d.normal = mirrors[m].dir(b.normal);
            d.areaCenter = mirrors[m].point(b.areaCenter);
            d.up = mirrors[m].dir(b.up);
            d.mirror = m;
            g.dabs.push_back(d);
        }
    // Research (render/ScreenStroke.h; SF_SCREEN_STROKE=1): the pending dabs drawn on the view, not the geometry.
    static const bool screenStroke = [] {
        const char* v = std::getenv("SF_SCREEN_STROKE");
        return v && *v == '1';
    }();
    if (screenStroke && ScreenStroke::supports(g) && renderSettings_.litsphere >= 0 && !renderSettings_.pbr()) {
        renderer_.setScreenStroke(g);
        renderer_.setGhost(id, GhostStroke());
        return;
    }
    renderer_.setGhost(id, g);
}

// --measure-stroke with SF_MEASURE_VERIFY=1: the stroke just drawn must come out of the frame loop's own path the
// same, bit for bit, and its undo must give back the mesh it started from. Undoes it, checks the mesh, places the
// same dabs (the probe's screen points, the mouse's pressure) with the solver thread off, and compares.
uint64_t App::meshStateHash(const Mesh& mesh) {
    uint64_t h = 1469598103934665603ull;
    auto add = [&](const void* data, size_t bytes) {
        const auto* p = static_cast<const uint8_t*>(data);
        for (size_t i = 0; i < bytes; ++i) h = (h ^ p[i]) * 1099511628211ull;
    };
    add(mesh.positions.data(), mesh.positions.size() * sizeof(glm::vec3));
    add(mesh.normals.data(), mesh.normals.size() * sizeof(glm::vec3));
    return h;
}

uint64_t App::measurePositionsHash(const std::vector<glm::vec3>& positions) {
    uint64_t h = 1469598103934665603ull;
    const auto* p = reinterpret_cast<const uint8_t*>(positions.data());
    for (size_t i = 0; i < positions.size() * sizeof(glm::vec3); ++i) h = (h ^ p[i]) * 1099511628211ull;
    return h;
}

static uint64_t positionsHash(const Mesh& mesh) {
    uint64_t h = 1469598103934665603ull;
    const auto* p = reinterpret_cast<const uint8_t*>(mesh.positions.data());
    for (size_t i = 0; i < mesh.positions.size() * sizeof(glm::vec3); ++i) h = (h ^ p[i]) * 1099511628211ull;
    return h;
}

size_t App::strokeReach(float x, float y, float radiusPx, glm::vec3* centre, float* radius) {
    RayHit hit;
    if (!pickNearCursor(x, y, radiusPx, [&](float px, float py, RayHit& h) { return pick(px, py, h); }, hit)) return 0;
    const float r = radiusPx * partCamera().worldPerPixel(hit.position, canvasRect().h);
    if (centre) *centre = hit.position;
    if (radius) *radius = r;
    size_t n = 0;
    for (const glm::vec3& p : doc_.mesh.positions) n += glm::dot(p - hit.position, p - hit.position) <= r * r;
    return n;
}

bool App::measureEdgePath(float cx, float cy, float& x0, float& x1) {
    RayHit hit;
    if (!pick(cx, cy, hit)) return std::printf("edge: nothing under the view's middle\n"), false;
    float left = cx, right = cx;
    while (right < cx + 4000.0f && pick(right + 1.0f, cy, hit)) right += 1.0f;
    while (left > cx - 4000.0f && pick(left - 1.0f, cy, hit)) left -= 1.0f;
    size_t most = 0, least = 0;
    for (int round = 0; round < 4; ++round) { // (the reach grows about with the square of the size)
        x0 = std::max(left + 0.5f * radiusPx_, right - 8.0f * radiusPx_), x1 = right + 0.95f * radiusPx_;
        size_t reach[17];
        for (int k = 0; k <= 16; ++k) reach[k] = strokeReach(x0 + (x1 - x0) * float(k) / 16.0f, cy, radiusPx_);
        most = *std::max_element(reach, reach + 17), least = *std::min_element(reach, reach + 17);
        if (least == 0) return std::printf("edge: a stretch of the line has no surface\n"), false;
        if (reach[0] < reach[16]) std::swap(x0, x1); // (the dense end first)
        if (round < 3) radiusPx_ = std::clamp(radiusPx_ * float(std::sqrt(double(Sculptor::kAdaptiveMinVertices) / std::sqrt(double(most) * double(least)))), 2.0f, 800.0f);
    }
    // Beside what it reaches: what it would on one unbroken surface of the mesh's average density (what a build may decide by).
    double area = 0.0;
    const Mesh& m = doc_.mesh;
    for (const glm::uvec3& t : m.triangles) area += 0.5 * double(glm::length(glm::cross(m.positions[t.y] - m.positions[t.x], m.positions[t.z] - m.positions[t.x])));
    glm::vec3 c(0.0f);
    float r = 0.0f;
    strokeReach(0.5f * (x0 + x1), cy, radiusPx_, &c, &r);
    std::printf("verify: edge from x %.0f to %.0f, brush %.1f px, %zu to %zu vertices in reach, %.0f by the mesh's average density\n", double(x0), double(x1), double(radiusPx_), least, most,
                area > 0.0 ? double(m.vertexCount()) / area * 3.14159265358979 * double(r) * double(r) : 0.0);
    return most > Sculptor::kAdaptiveMinVertices && least < Sculptor::kAdaptiveMinVertices;
}

bool App::verifyStroke(uint64_t before, const std::vector<glm::vec2>& dabs, const std::vector<float>& radii, const std::vector<Sculptor::DabProbe>& placed_,
                       const std::vector<double>& passed) {
    const uint64_t after = meshStateHash(doc_.mesh);
    const uint64_t afterPositions = positionsHash(doc_.mesh);
    const std::vector<glm::vec3> afterNormals = doc_.mesh.normals;
    // (to compare with another run of the same pointer path: SF_MEASURE_STEP)
    uint64_t placed = 1469598103934665603ull;
    const auto* bytes = reinterpret_cast<const uint8_t*>(dabs.data());
    for (size_t i = 0; i < dabs.size() * sizeof(glm::vec2); ++i) placed = (placed ^ bytes[i]) * 1099511628211ull;
    std::printf("verify: mesh %016llx of dabs %016llx\n", static_cast<unsigned long long>(after), static_cast<unsigned long long>(placed));
    std::string runs; // "1 single, 32 fused, 3 single"
    for (size_t i = 0, j; i < placed_.size(); i = j) {
        for (j = i; j < placed_.size() && placed_[j].fused == placed_[i].fused;) ++j;
        runs += (runs.empty() ? "" : ", ") + std::to_string(j - i) + (placed_[i].fused ? " fused" : " single");
        if (j - i < 2) continue;
        // The run's time a dab, and how long after the pen passed a dab it was done (not yet on screen): median and worst.
        char text[96];
        std::snprintf(text, sizeof text, " (%.1f ms a dab", (placed_[j - 1].done - placed_[i ? i - 1 : 0].done) / double(i ? j - i : j - i - 1) * 1000.0);
        runs += text;
        std::vector<double> late;
        for (size_t k = i; k < j && k < passed.size(); ++k) late.push_back((placed_[k].done - passed[k]) * 1000.0);
        std::sort(late.begin(), late.end());
        if (!late.empty()) std::snprintf(text, sizeof text, ", done %.0f ms after the pen, worst %.0f", late[late.size() / 2], late.back()), runs += text;
        runs += ")";
    }
    std::printf("verify: placed %s\n", runs.c_str());
    const char* outEnv = std::getenv("SF_MEASURE_OUT"); // the stroke's mesh and its dabs, for sf_heavy_bench --along
    const std::vector<glm::vec3> live = outEnv && *outEnv ? doc_.mesh.positions : std::vector<glm::vec3>();
    runCommand("undo", {});
    const uint64_t undone = meshStateHash(doc_.mesh);
    const bool undoOk = undone == before;
    // Apart: a position not given back is lost work; a normal is only stale (main 12-22: a vertex whose faces have no area keeps the
    // stroke's normal after the undo). One stale normal in a dab's plane moves all it reaches by a hair, so every replay starts from the start's own.
    size_t movedBack = 0, stale = 0;
    for (size_t i = 0; i < measureStartPositions_.size() && i < doc_.mesh.positions.size(); ++i) movedBack += measureStartPositions_[i] != doc_.mesh.positions[i];
    for (size_t i = 0; i < measureStartNormals_.size() && i < doc_.mesh.normals.size(); ++i) stale += measureStartNormals_[i] != doc_.mesh.normals[i];
    std::printf("verify: after the undo %zu positions and %zu normals of %zu differ from the start\n", movedBack, stale, doc_.mesh.positions.size());
    if (!dabs.empty()) std::printf("verify: the first dab reaches %zu vertices\n", strokeReach(dabs[0].x, dabs[0].y, radii.empty() ? radiusPx_ : radii[0]));
    // The same dabs, placed here (as with predictive strokes off).
    const bool wasAsync = asyncStroke_;
    asyncStroke_ = false;
    haveLastDab_ = false;
    const auto place = [&] {
        doc_.syncBvh();
        haveLastDab_ = false;
        pickSmoother_.reset(); // (as onMouseDown does)
        if (measureStartNormals_.size() == doc_.mesh.normals.size()) doc_.mesh.normals = measureStartNormals_;
        doc_.sculptor.draftStrokes = draftStrokes(); // (the measured stroke is one the solver thread takes)
        doc_.sculptor.beginStroke(doc_.mesh, brushLabel(strokeBrush_), doc_.activeLayer);
        const float radius = radiusPx_;
        for (size_t i = 0; i < dabs.size(); ++i) {
            if (i < radii.size()) radiusPx_ = radii[i]; // (the size each dab had: it may change mid-stroke)
            dabAt(dabs[i].x, dabs[i].y, 1.0f);
        }
        radiusPx_ = radius;
        doc_.sculptor.flushDraft(doc_.mesh, doc_.bvh);
        doc_.undo.push(doc_.sculptor.endStroke());
        return meshStateHash(doc_.mesh);
    };
    if (!live.empty()) {
        const std::vector<glm::vec3> start = doc_.mesh.positions;
        std::vector<glm::vec4> at; // each dab's centre on the untouched surface and its radius
        std::vector<uint64_t> reach;
        for (size_t i = 0; i < dabs.size(); ++i) {
            glm::vec3 c(0.0f);
            float r = 0.0f;
            reach.push_back(strokeReach(dabs[i].x, dabs[i].y, i < radii.size() ? radii[i] : radiusPx_, &c, &r));
            at.push_back(glm::vec4(c, r));
        }
        // One dab alone: the depth the difference is measured in.
        doc_.sculptor.beginStroke(doc_.mesh, brushLabel(strokeBrush_), doc_.activeLayer);
        if (!dabs.empty()) dabAt(dabs[0].x, dabs[0].y, 1.0f);
        doc_.sculptor.flushDraft(doc_.mesh, doc_.bvh);
        doc_.undo.push(doc_.sculptor.endStroke());
        float depth = 0.0f;
        for (size_t v = 0; v < start.size(); ++v) depth = std::max(depth, glm::distance(doc_.mesh.positions[v], start[v]));
        runCommand("undo", {});
        std::ofstream f(outEnv, std::ios::binary);
        const uint64_t head[3] = {start.size(), dabs.size(), placed};
        f.write(reinterpret_cast<const char*>(head), sizeof head);
        f.write(reinterpret_cast<const char*>(&depth), sizeof depth);
        f.write(reinterpret_cast<const char*>(at.data()), std::streamsize(at.size() * sizeof(glm::vec4)));
        f.write(reinterpret_cast<const char*>(reach.data()), std::streamsize(reach.size() * sizeof(uint64_t)));
        std::vector<uint8_t> how;
        for (const Sculptor::DabProbe& d : placed_) how.push_back(d.fused);
        how.resize(dabs.size(), 2); // (2: not known)
        f.write(reinterpret_cast<const char*>(how.data()), std::streamsize(how.size()));
        f.write(reinterpret_cast<const char*>(live.data()), std::streamsize(live.size() * sizeof(glm::vec3)));
        std::printf("verify: written %s, one dab moves the surface by %.6g\n", outEnv, double(depth));
    }
    const uint64_t replay = place();
    const bool samePositions = positionsHash(doc_.mesh) == afterPositions;
    size_t normalDiffs = 0;
    float maxNormalDiff = 0.0f;
    for (size_t i = 0; i < afterNormals.size() && i < doc_.mesh.normals.size(); ++i)
        if (afterNormals[i] != doc_.mesh.normals[i]) {
            ++normalDiffs;
            maxNormalDiff = std::max(maxNormalDiff, glm::length(afterNormals[i] - doc_.mesh.normals[i]));
        }
    std::printf("verify: positions %s; %zu normals differ (largest %.3g)\n", samePositions ? "identical" : "DIFFERENT",
                normalDiffs, double(maxNormalDiff));
    // And once more: the frame-loop path against itself (anything here that isn't deterministic shows).
    runCommand("undo", {});
    const uint64_t again = place();
    asyncStroke_ = wasAsync;
    const bool same = replay == after;
    std::printf("verify: undo %s; %zu dabs replayed without the solver thread: %s (replayed twice: %s)\n",
                undoOk ? "restores the mesh" : "DIFFERS", dabs.size(), same ? "identical" : "DIFFERENT",
                again == replay ? "identical" : "DIFFERENT");
    std::fflush(stdout);
    return undoOk && same;
}

} // namespace sf

