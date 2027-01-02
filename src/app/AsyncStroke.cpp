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
#include "app/AsyncStroke.h"
#include "core/FrameSpans.h"

#include "core/Micro.h"
#include "core/HardwareProfile.h"
#include "core/MemoryGuard.h"
#include "core/PerfTrace.h"
#include "core/Sculpt.h"
#include "core/ThreadPool.h"
#include "core/TierConfig.h"

#include <algorithm>
#include <chrono>
#include <thread>
#include <tuple>
#include <cmath>
#include <cstdlib>
#include <iterator>
#include <optional>
#include <utility>
#if defined(__linux__) && !defined(__ANDROID__)
#include <sched.h>
#endif

namespace sf {

namespace {

constexpr double kBatchSeconds = 0.033; // a batch's dabs: about this much work (the surface updates this often)
// Background dabs (no preview to cover a batch): batches of about a frame's share of work, as the frame loop places.
constexpr double kBackgroundBatchSeconds = 0.010;
// A fused batch (Fast Big Brushes) takes as many dabs as about this much work: a batch shows only when it is done,
// so on slow cores a long batch is lag, while on fast ones the dabs share the vertex walk, refit and upload.
constexpr double kFusedBatchSeconds = 0.05;
// Meshes from this many vertices place a stroke's dabs on the solver thread even without predictive strokes: one
// 240 px dab there moves millions of vertices (100-300 ms at 33M triangles), more than a frame can hold.
constexpr size_t kBackgroundDabVertices = 2'000'000;
// A drag of steps on the graphics card: from this many (times the symmetry's copies) they go onto the mesh while the pen goes on.
constexpr size_t kCardLayFrom = 48;

} // namespace

App::StrokeSolver::StrokeSolver(App& a) : app(a) { thread_ = std::thread([this] { loop(); }); }

App::StrokeSolver::~StrokeSolver() {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        quit_ = true, grabHeld = false;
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

void App::StrokeSolver::start() {
    const Timeline* t = finalize ? Timeline::of(app.doc_.undo) : nullptr;
    forTimeline = t != nullptr;
    allPoints = t && t->checkpointNext(app.doc_.mesh);
    timeline = Timeline::Prepared();
    boxStroke = 0;
    meshRight.begin(finalize && !goBack ? app.doc_.sculptor.strokeId() : 0);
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
    grabHeld = false, app.pictureHold_ = 0;
    std::unique_lock<std::mutex> lock(mutex_);
    const auto start = std::chrono::steady_clock::now();
    while (!idle_.wait_for(lock, std::chrono::seconds(2), [this] { return !busy_.load(std::memory_order_acquire); }))
        SDL_Log("stroke: the main thread has waited %.0f s for the stroke thread (a batch of %zu dabs)",
                std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count(), batch.size());
}

bool App::StrokeSolver::waitFor(double seconds) {
    grabHeld = false, app.pictureHold_ = 0; // (tests: whoever waits here gets no frame to let go in)
    std::unique_lock<std::mutex> lock(mutex_);
    return idle_.wait_for(lock, std::chrono::duration<double>(seconds), [this] { return !busy_.load(std::memory_order_acquire); });
}

void App::StrokeSolver::loop() {
    for (;;) {
        {
            std::unique_lock<std::mutex> lock(mutex_);
            wake_.wait(lock, [this] { return pending_ || quit_; });
            if (quit_) return;
            pending_ = false;
        }
        const auto over = [this] {
            {
                std::lock_guard<std::mutex> lock(mutex_);
                done = true;
                busy_.store(false, std::memory_order_release);
            }
            idle_.notify_all();
            wakeMainLoop();
        };
        if (moveSet) { // (reads the mesh, changes nothing of it: nothing to pack)
            const auto t0 = std::chrono::steady_clock::now();
            App::MoveSet& set = app.moveSet_;
            while (set.held.load(std::memory_order_relaxed) && !set.stop.load(std::memory_order_relaxed)) std::this_thread::sleep_for(std::chrono::milliseconds(2));
            app.doc_.sculptor.beginGrab(app.doc_.mesh, app.doc_.bvh, set.params, set.symmetry);
            set.ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
            set.ready = set.onCard && !set.stop.load(std::memory_order_relaxed) && app.liveMoveWeights();
            over();
            continue;
        }
        if (const auto back = std::exchange(goBack, nullptr)) {
            app.screenFirstBack(*back);
            wentBack = true;
            over();
            continue;
        }
        probe.clear();
        radiusProbe.clear();
        hitProbe.clear();
        double spent = 0.0;
        const SculptTimings before = app.doc_.sculptor.timings;
        view.lastHitSeen = false;
        dabView_ = &view;
        if (finalize && picture) app.screenFirstHoldStage(6, *lay);
        endWorkSeconds = 0.0;
        // A stroke on the picture is laid while the pen may draw the next: on a pool of its own, so the pen's dabs never find theirs taken. At the pen's own
        // priority, on layThreads threads (no more than the shared pool has). SF_PICTURE_LAY_POOL=0: without; SF_PICTURE_LAY_LOWER=1: below the pen, to
        // compare (never on a Mac, where lower means the small cores).
        // A drag's steps too, beside the pen or after it: a few long jobs, and one that finds the shared pool taken by a frame runs on this thread alone.
        std::optional<PoolInstead> beside;
        static const bool own = [] { const char* v = std::getenv("SF_PICTURE_LAY_POOL"); return !v || *v != '0'; }();
        if (((finalize && (picture || (grab && grabSteps))) || laySteps > 0) && own) {
            if (!layPool_) {
#if defined(__APPLE__)
                const bool lower = false;
#else
                const char* low = std::getenv("SF_PICTURE_LAY_LOWER");
                const bool lower = low && *low == '1';
#endif
                constexpr int layThreads = 8;
                layPool_ = std::make_unique<ThreadPool>(std::min(layThreads, ThreadPool::shared().threads()), lower);
                if (const char* v = std::getenv("SF_LAY_GIVES_WAY"); !v || *v != '0') layPool_->giveWay(); // (while a stroke's first dab is placed: PenFirst. =0: as before, to compare)
                SDL_Log("picture stroke: laid on a pool of its own, %d threads%s", layPool_->threads(), lower ? ", below the pen's" : "");
            }
            layPool_->setSerial(ThreadPool::shared().serial());
            beside.emplace(*layPool_);
        }
        if (finalize) { // a draft stroke's end: every normal and cavity term it touched
            const auto t0 = std::chrono::steady_clock::now();
            app.doc_.sculptor.flushDraft(app.doc_.mesh, app.doc_.bvh);
            endWorkSeconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
            spent += endWorkSeconds;
        }
        app.doc_.sculptor.beginBatch(); // (a big brush's dabs go through the vertices together: core/SculptBatch.cpp)
        for (const PathDab& d : batch) {
            const auto t0 = std::chrono::steady_clock::now();
            app.dabAt(d);
            spent += std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        }
        {
            const auto t0 = std::chrono::steady_clock::now();
            app.doc_.sculptor.endBatch(app.doc_.mesh, app.doc_.bvh);
            // Nothing more waiting: the exact normals behind the brush catch up (a frame's share of them).
            if (catchUp && !finalize) app.doc_.sculptor.catchUpNormals(app.doc_.mesh, app.doc_.bvh, catchUpLeaves);
            // A share of the exact normals the brush has left behind, every batch: lifting the pen then waits for
            // the last stretch only (they cost a tenth of what the dab-by-dab normals did over the stroke).
            else if (!finalize) app.doc_.sculptor.catchUpBehind(app.doc_.mesh, app.doc_.bvh, 0.35);
            spent += std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        }
        dabView_ = nullptr;
        const auto hold = [&](int most) { // (tests; not for a stroke Undo took back)
            for (int ms = 0; (ms < most || grabHeld) && !(lay && lay->turn.load() == App::PictureStroke::Dropped); ms += 5) std::this_thread::sleep_for(std::chrono::milliseconds(5));
        };
        if (finalize) hold(grabWaitMs);
        const bool painted = finalize && picture;
        bool dropped = false; // (Undo took the stroke back: no point has moved, and Undo waits for this thread, so nothing below has to run)
        if (painted) { // a stroke on the picture: ScreenFirst.cpp
            // (tests: SF_PICTURE_LAY_DELAY_MS holds the laying, so it is still under way when the next input comes)
            static const int delayMs = [] {
                const char* v = std::getenv("SF_PICTURE_LAY_DELAY_MS");
                return v && *v ? std::max(0, std::atoi(v)) : 0;
            }();
            hold(delayMs);
            app.screenFirstLay(*picture);
            dropped = lay->turn.load() == App::PictureStroke::Dropped, picture = nullptr;
            if (!dropped) app.screenFirstHoldStage(1, *lay);
        }
        if (laySteps > 0) hold(grabWaitMs);
        if (laySteps > 0) app.doc_.sculptor.layCard(app.doc_.mesh, app.doc_.bvh, grabRun, grabCopies, grabShares.get()), grabRun = {}, grabShares.reset();
        // From here on Undo may still want it back: nothing below has to be finished then.
        const auto back = [l = painted ? lay : nullptr] { return l && l->turn.load(std::memory_order_relaxed) == App::PictureStroke::Back; };
        upload.before.kept = false; // (what it kept is an earlier stroke's until this one is packed)
        if (painted && !dropped) upload.stopped = [this, back] { return app.screenFirstHoldStage(2, *lay), back(); };
        else if (laySteps > 0) upload.stopped = [this] { return stopPacking.load(std::memory_order_relaxed); }; // (the pen has lifted: the last lay packs these points with its own)
        else upload.stopped = nullptr;
        if (finalize && grab) {
            if (grabSteps) app.doc_.sculptor.layCard(app.doc_.mesh, app.doc_.bvh, grabRun, grabCopies, grabShares.get()), grabRun = {}, grabShares.reset(); // (what a kind has of its own is big)
            else app.doc_.sculptor.grab(app.doc_.mesh, app.doc_.bvh, grabDelta);
        }
        if (!kelvinSteps.empty() || kelvinFar) { // a Kelvinlet stroke's moves (PanelKelvinlet.cpp)
            const auto t0 = std::chrono::steady_clock::now();
            for (const KelvinletStep& step : kelvinSteps)
                app.doc_.sculptor.kelvinletStep(app.doc_.mesh, app.doc_.bvh, kelvinBrush, step, kelvinSymmetry);
            if (kelvinSteps.empty() && kelvinFar) app.doc_.sculptor.flushKelvinletFar(app.doc_.mesh, app.doc_.bvh, false);
            spent += std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
            kelvinSteps.clear();
            kelvinFar = false;
        }
        if (finalize && !dropped && !back()) { // ... and what this round's own dabs left behind: else the main thread works it out, and packs those points once more
            const auto t0 = std::chrono::steady_clock::now();
            app.doc_.sculptor.flushDraft(app.doc_.mesh, app.doc_.bvh);
            endWorkSeconds += std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        }
        if (finalize && !dropped && !back()) { // who only reads the mesh may begin: all that follows only reads it too
            const Sculptor& sc = app.doc_.sculptor;
            if (painted) app.screenFirstHoldStage(7, *lay); // (tests: Undo comes between that look and the word)
            if (sc.normalsPending() || sc.draftPending()) SDL_Log("stroke: WRONG: normals are still owed at its end");
            else if (App::undoBroken() == 5) meshRight.rightWhateverCame(sc.strokeId());
            else if (meshRight.right(sc.strokeId()) && app.meshRightWanted_.load(std::memory_order_relaxed)) wakeMainLoop();
        }
        dabSeconds = batch.empty() ? 0.0 : spent / double(batch.size());
        const auto prepStart = std::chrono::steady_clock::now();
        uploadReady = !dropped && !back() && prepare && !(laySteps > 0 && stopPacking) && app.renderer_.prepareStrokeUpload(uploadId, app.doc_.mesh, upload, app.doc_.sculptor.strokeCurvature());
        brokenOff = laySteps > 0 && !uploadReady && stopPacking; // (the slot and the mesh's dirty points are as before it: takeBackUpload)
        if (finalize && uploadReady && !back()) app.renderer_.refineStrokeBoundsInto(uploadId, app.doc_.mesh, upload);
        if (finalize && !dropped && uploadReady && (painted || grab) && !back()) app.renderer_.coarseBaseInto(uploadId, app.doc_.mesh, upload);
        if (finalize && !dropped && !back()) { // (nothing moves a point after this: finishStrokeNow looks)
            const Sculptor& sc = app.doc_.sculptor;
            if (forTimeline) Timeline::prepare(sc.strokePositions(), app.doc_.mesh, sc.strokeId(), allPoints, timeline);
            partBox = app.doc_.mesh.bounds();
            boxStroke = sc.strokeId();
        }
        prepSeconds = finalize ? 0.0 : std::chrono::duration<double>(std::chrono::steady_clock::now() - prepStart).count();
        if (finalize) endWorkSeconds += std::chrono::duration<double>(std::chrono::steady_clock::now() - prepStart).count();
        static const bool log = std::getenv("SF_STROKE_LOG") != nullptr;
        if (log) {
            const SculptTimings& t = app.doc_.sculptor.timings;
            SDL_Log("solver: at %.3f s%s on cpu %d, %zu dabs %.1f ms (kernel %.1f, normals %.1f, BVH %.1f), upload packed in %.1f ms (vertices %.1f, "
                    "bounds %.1f), %.1f MB",
                    double(SDL_GetTicksNS()) * 1e-9, finalize ? " (finalize)" : catchUp ? " (catch-up)" : "", currentCpu(), batch.size(),
                    spent * 1000.0, t.kernelMs - before.kernelMs, t.normalsMs - before.normalsMs,
                    t.bvhMs - before.bvhMs,
                    std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - prepStart).count(),
                    upload.packMs, upload.boundsMs, double(upload.bytes()) / 1e6);
        }
        upload.stopped = nullptr;
        if (painted && !dropped) {
            app.screenFirstHoldStage(3, *lay);
            int moves = App::PictureStroke::Moves;
            if (!lay->turn.compare_exchange_strong(moves, App::PictureStroke::Laid)) app.screenFirstBack(*lay), wentBack = true;
        }
        lay = nullptr;
        over();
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

bool App::fastBigBrushes() const { // no setting (it could change a stroke's shape): SF_ADAPTIVE_DABS=1, for benches and tests
    static const bool on = [] {
        const char* v = std::getenv("SF_ADAPTIVE_DABS");
        return v && *v && *v != '0';
    }();
    return on;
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

void App::layGo() {
    if (solver_) solver_->grabHeld = false;
}

uint64_t App::strokeMeshRight() const {
    if (!solver_) return 0;
    if (const auto& p = solver_->held) // (Undo may have it already)
        if (const int turn = p->lay->turn.load(); turn == PictureStroke::Dropped || turn == PictureStroke::Back) return 0;
    return solver_->meshRight.stroke();
}

bool App::meshRightSaid() const { return solver_ && solver_->meshRight.stroke(); }

bool App::meshHold(MeshReaders::Reader reader) {
    if (solverBusy() && !strokeMeshRight()) return false;
    if (drag_ == Drag::Stroke && screenFirst_ != ScreenFirst::Painting) return false; // (its dabs go onto the mesh)
    return meshReaders_.hold(std::move(reader)), true;
}

bool App::meshMayWrite() {
    if (meshReaders_.none() || meshReaders_.mayWrite(double(SDL_GetTicksNS()) * 1e-9)) return true;
    return redrawIn(0.0), false;
}

void App::meshReadForTests() {
    const char* v = pictureHoldOver_ ? nullptr : std::getenv("SF_MESH_READ");
    const bool ends = v && std::string_view(v) == "ends";
    if (!ends && !(v && std::string_view(v) == "stays")) return meshRelease("test");
    meshRightWanted_ = true;
    const uint64_t stroke = strokeMeshRight();
    if (!stroke || stroke == meshReadStroke_) return;
    MeshReaders::Reader r;
    r.name = "test", r.seconds = 1e9, r.undoEnds = ends;
    r.ask = [this] { ++meshReadsAsked_; };
    r.finish = [this] { ++meshReadsFinished_; };
    if (meshHold(std::move(r))) meshReadStroke_ = stroke, ++meshReads_, meshReadHash_ = meshStateHash(doc_.mesh);
}

bool App::solverBusy() const { return solver_ && solver_->busy(); }

// It can get done in the middle of a frame, after that frame's pumpStroke. Its points wait for the last lay: synced here, they would all go up on this
// thread (.7 s at 28 million triangles), and the card would draw the whole drag over points that have most of it.
bool App::roundUnpacked() {
    if (!solver_ || solver_->laySteps == 0 || !strokeFinishing_ || !liveMove_.active) return false;
    if (const char* v = std::getenv("SF_CARD_DONE_LATE"); v && *v == '1') solver_->wait(); // (tests: that very moment)
    return !solver_->busy() && solver_->done && solver_->brokenOff;
}

// (pictureLiftWaits_: the pen is up and the stroke is still catching up on the picture only, nothing of it on the mesh yet)
bool App::strokeDraining() const { return pictureLiftWaits_ || (asyncStroke_ && strokeFinishing_ && drag_ != Drag::Stroke); }

void App::runDrainQueue() {
    std::vector<std::pair<std::string, Args>> queued;
    queued.swap(drainQueue_); // (each runs once; one that queues again waits for the next stroke's end)
    const bool outer = std::exchange(runningQueue_, true);
    for (size_t i = 0; i < queued.size(); ++i) {
        if (moveSet_.waiting) { // (the press replayed just now waits for its set: the rest goes on behind that stroke, not on this thread in front of it)
            drainQueue_.insert(drainQueue_.begin(), std::make_move_iterator(queued.begin() + ptrdiff_t(i)), std::make_move_iterator(queued.end()));
            break;
        }
        const auto& [name, args] = queued[i];
        if (i && queued[i - 1].first == kHeldPress && strokesWaiting()) { // (that press began a stroke: the rest came after it, and waits for it)
            drainQueue_.insert(drainQueue_.end(), queued.begin() + ptrdiff_t(i), queued.end());
            break;
        }
        if (name == kHeldPress && heldPressWaitsForFrame()) { // (it and what came after it, in their order, before anything queued since)
            drainQueue_.insert(drainQueue_.begin(), std::make_move_iterator(queued.begin() + ptrdiff_t(i)), std::make_move_iterator(queued.end()));
            drainNextFrame_ = true;
            redrawIn(0.0);
            break;
        }
        if (name == kHeldPress) replayHeldPointer();
        else if (name == kHeldSave) saveProjectTo(argString(args, "path")); // (waits once more when the press before it began a stroke)
        else {
            Args now = args;
            const bool orInvert = now.erase(kOrInvert) > 0, masks = (name == "mask_rect" || name == "mask_lasso") && somethingMasked();
            runCommand(name, now);
            if (orInvert && !lastCommandOk_ && doc_.mesh.hasHidden()) runCommand("invert_visibility");
            noteMaskCleared(masks);
        }
    }
    // Not from inside the loop: a stroke drawn after that Save is further down the list, and would be lost with the app or land on
    // the next document. askUnsaved asks again when there is one.
    runningQueue_ = outer;
    if (drainQueue_.empty() && status_.starts_with("Finishing stroke: ")) status_.clear(); // (nothing waits any more)
    if (!outer && afterQueue_) askUnsaved(std::exchange(afterQueue_, nullptr));
}

// What ran before a held press in the same go (an undo) changed the model, and the picture of it is drawn at the end of this frame: the press waits for
// that one, else its stroke would be laid by the brush on the mesh. One frame at most, drawn or not (a hidden window), and none where nobody draws (settleStrokes).
bool App::heldPressWaitsForFrame() {
    const char* v = std::getenv("SF_HELD_PRESS_FRAME"); // (0: as it was; a test plays both)
    const bool off = v && *v == '0';
    const bool waited = std::exchange(heldPressWaited_, false);
    if (off || waited || settling_ || !screenFirstOn() || screenFirstRefusal(true)) return false;
    if (!doc_.mesh.topologyDirty && doc_.mesh.dirtyBegin >= doc_.mesh.dirtyEnd) return false;
    ++heldPressFrames_;
    return heldPressWaited_ = true;
}

bool App::saveQueued() const {
    return std::any_of(drainQueue_.begin(), drainQueue_.end(), [](const auto& q) { return q.first == kHeldSave; });
}

bool App::unsaved() const { return doc_.dirty() || strokeInHand() || strokesWaiting(); }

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
    const struct Settling {
        bool& now;
        bool was = std::exchange(now, true);
        ~Settling() { now = was; }
    } settling{settling_};
    meshReadOver(); // (whoever asks is about to change the mesh, or to write it out)
    // A held press replays as a stroke of its own, which can hold the next press again: until nothing is left.
    // (Draining is asked beside the active stroke: were it ever true alone, a replayed press would be held again each round.)
    while (strokeInHand() || strokesWaiting()) {
        if (pictureLiftWaits_) drainStrokeDabs(0.0); // (no frame comes to place them while this waits)
        moveSet_.held.store(false, std::memory_order_relaxed);
        if (asyncStroke_ && solver_ && !solver_->waitFor(solverStuck_ ? 0.1 : limit)) { // (before endStroke touches anything: the stroke goes on)
            solverStuck_ = true; // (Quit after that doesn't wait a minute once more)
            return stuck();
        }
        solverStuck_ = false;
        const bool ending = strokeInHand() || strokeDraining();
        const size_t queued = drainQueue_.size(), held = heldPointer_.size();
        if (ending) endStroke();
        if (!drainQueue_.empty()) runDrainQueue();
        if (!ending && drainQueue_.size() >= queued && heldPointer_.size() >= held) return stuck(); // (a round that changed nothing)
    }
    return true;
}

App::HeldPointer App::heldNow(HeldPointer::Kind kind, float x, float y, float dx, float dy, Uint8 button, bool fromPen) const {
    return {kind,      x,           y,          dx,            dy,         button,    fromPen,   pointerEventNs_ ? pointerEventNs_ : SDL_GetTicksNS(),
            SDL_GetModState(), penButtons_, penEraser_, lastInputPen_, wintabPen_, penTiltX_, penTiltY_, penTracker_, navHoldMove_, spaceHeld_, altBeforeCtrl_,
            {camera_, canvasRect(), radiusPx_, worldRadius_, worldSyncedPx_, worldSize_, strength_, smoothStrength_, focalShift_, symmetry_}};
}

App::PressTool App::toolNow() const {
    return {gizmo_.mode, polyMode_, edgesMode_, guidesMode_, tubeDraw_, facePlacing_, loopPick_, insertType_, strokeLatch_,
            curvePushMode_, stencil_.adjust, gradient_.armed, refUi_.adjust, maskBrush_.on, faceGroupMode_, eyedropperArmed_, capture_.armed,
            garmentPlacing_, uvTool(), !cutPolyline_.empty()};
}

void App::useTool(const PressTool& t) {
    gizmo_.mode = t.gizmo;
    polyMode_ = t.polygon;
    edgesMode_ = t.edges;
    guidesMode_ = t.guides;
    tubeDraw_ = t.tube;
    facePlacing_ = t.face;
    loopPick_ = t.loop;
    insertType_ = t.insert;
    strokeLatch_ = t.latch;
    curvePushMode_ = t.push;
    stencil_.adjust = t.stencil;
    if (gradient_.armed && !t.gradient) endGradientEdit(); // (a line drawn by the replayed press stays as painted)
    gradient_.armed = t.gradient;
    refUi_.adjust = t.reference;
    maskBrush_.on = t.maskBrush;
    faceGroupMode_ = t.faceGroup;
    eyedropperArmed_ = t.eyedropper;
    capture_.armed = t.capture;
    garmentPlacing_ = t.garment;
    setUvTool(t.uv);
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
    navHoldMove_ = h.navHold;
    spaceHeld_ = h.space;
    altBeforeCtrl_ = h.altFirst;
}

void App::applyDrawn(const HeldPointer::Drawn& d) {
    camera_ = d.camera;
    radiusPx_ = d.radiusPx;
    worldRadius_ = d.worldRadius;
    worldSyncedPx_ = d.worldSyncedPx;
    worldSize_ = d.worldSize;
    strength_ = d.strength;
    smoothStrength_ = d.smoothStrength;
    focalShift_ = d.focal;
    symmetry_ = d.symmetry;
}

App::HeldPointer App::pressNow(float x, float y, Uint8 button) {
    syncBrushSettings(); // (a brush picked since the last frame: with its own size)
    HeldPointer down = heldNow(HeldPointer::Down, x, y, 0.0f, 0.0f, button);
    down.brush = std::make_shared<const PressBrush>(brushNow());
    down.tool = std::make_shared<const PressTool>(toolNow());
    if (gizmoActive()) down.handle = gizmoHandleAt(x, y);
    return down;
}

void App::holdPress(HeldPointer down) {
    down.entry = !holdingPointer_ || drainQueue_.empty() || drainQueue_.back().first != kHeldPress; // (a cut or an undo came after the press before it)
    if (down.entry) drainQueue_.emplace_back(kHeldPress, Args{});
    holdingPointer_ = true;
    heldPointer_.push_back(std::move(down));
}

void App::replayHeldPointer() {
    std::vector<HeldPointer> held;
    held.swap(heldPointer_);
    behind_ = {}; // (the mesh has what it was shown over: this is its stroke)
    // Up to the next entry's press: what waits between the two runs first.
    const auto next = held.empty() ? held.end() : std::find_if(held.begin() + 1, held.end(), [](const HeldPointer& h) { return h.entry; });
    std::vector<HeldPointer> later(std::make_move_iterator(next), std::make_move_iterator(held.end()));
    held.erase(next, held.end());
    holdingPointer_ = false;
    std::vector<ImVec2> points; // (of a Cut Polyline begun meanwhile: these presses are not its)
    if (!polylineIsMask_) points.swap(cutPolyline_);
    // (The view may be turned or a cut drawn meanwhile, viewPress and cutPress: that drag goes on where it was.)
    const auto viewDrag = [this] { return std::tie(drag_, mouseX_, mouseY_, dragFromPen_, pointerDragMoved_, rightClick_, centreClick_, orbitStarted_, orbitPivotPicked_, orbitPivot_, panFromAlt_, rollPending_, rollSideways_,
                                                      selectTarget_, selectShape_, selectPath_, selectMoved_, selectSpace_, selectLast_, selectCorner_, selectShiftAtPress_); };
    const auto asItIs = [&] { return std::apply([](const auto&... v) { return std::make_tuple(v...); }, viewDrag()); };
    std::optional<decltype(asItIs())> turning;
    if (std::exchange(viewWhileHeld_, false)) turning.emplace(asItIs()), drag_ = Drag::None;
    HeldPointer live = heldNow(HeldPointer::Up, 0.0f, 0.0f); // (the keys, the pen, the view and the brush as they are now: back afterwards)
    // A press that turns the view or drags the size works on what is there now, and what it does stays.
    const auto changesView = [this] { return drag_ == Drag::Orbit || drag_ == Drag::Pan || drag_ == Drag::Zoom || drag_ == Drag::Roll || drag_ == Drag::NavWidget || drag_ == Drag::SizeScrub; };
    // The whole held stroke arrives at once: thinning its backlog would drop most of what was drawn.
    dabQueue_.keep(true);
    replayingHeld_ = true;
    pictureFrame_ = PictureFrame::No;
    std::optional<PressBrush> picked; // the brush as it is now, where a press had another one
    std::optional<PressTool> switched; // and the mode switched on meanwhile, while a press from before it is replayed
    const auto switchBack = [&] {
        if (switched) useTool(*switched);
        switched.reset();
    };
    std::shared_ptr<const PressTool> pressed; // what the press being replayed went to
    const auto usedUp = [&] {
        if (!pressed) return;
        const PressTool is = toolNow();
        if (switched) switched->takeOver(*pressed, is);
        for (auto* waiting : {&held, &later})
            for (HeldPointer& h : *waiting)
                if (h.tool && h.tool != pressed) {
                    PressTool t = *h.tool;
                    t.takeOver(*pressed, is);
                    h.tool = std::make_shared<const PressTool>(std::move(t));
                }
        pressed.reset();
    };
    for (HeldPointer& h : held) {
        applyHeld(h);
        if (h.brush && !brushIs(*h.brush)) {
            if (!picked) picked = brushNow();
            useBrush(*h.brush);
        }
        if (h.tool) {
            switchBack();
            pressed = h.tool;
            if (PressTool now = toolNow(); !now.same(*h.tool)) {
                switched = std::move(now);
                useTool(*h.tool);
            }
        }
        pointerEventNs_ = h.ns; // (the pen predictor's sample times: when they happened)
        const bool view = changesView();
        applyDrawn(view ? live.drawn : h.drawn);
        if (view) replayCanvas_.reset();
        else replayCanvas_ = h.drawn.canvas;
        heldHandle_ = h.handle;
        if (h.kind == HeldPointer::Down) onMouseDown(h.x, h.y, h.button);
        else if (h.kind == HeldPointer::Move) onMouseMove(h.x, h.y, h.dx, h.dy, h.fromPen);
        else {
            // (a pen tap: its first pressure came after the press, with no move to place the dab)
            if (drag_ == Drag::Stroke && firstDabPending_ && penTracker_.readyForFirstDab()) firstDab(lastX_, lastY_);
            onMouseUp();
            usedUp();
            switchBack();
            if (!holdingPointer_) pressAskedFrame_ = false; // (through, painted or waited for: the held one behind it has a frame of its own)
        }
        heldHandle_.reset();
        replayCanvas_.reset();
        if (view) live.drawn = heldNow(HeldPointer::Up, 0.0f, 0.0f).drawn;
    }
    switchBack(); // (still pressed: the stroke is under way, its moves need no mode)
    dabQueue_.keep(false);
    replayingHeld_ = false;
    applyHeld(live);
    if (picked && drag_ == Drag::Stroke) { // (still pressed: the stroke goes on with its own brush, syncBrushSettings brings the picked one after it)
        camera_ = live.drawn.camera;
        symmetry_ = live.drawn.symmetry;
        brushAfterHeld_ = std::move(picked);
    } else {
        if (picked) useBrush(*picked);
        applyDrawn(live.drawn);
    }
    if (!points.empty()) cutPolyline_ = std::move(points);
    if (!later.empty()) heldPointer_.insert(heldPointer_.end(), std::make_move_iterator(later.begin()), std::make_move_iterator(later.end())), holdingPointer_ = true;
    if (turning) viewDrag() = *turning, viewWhileHeld_ = holdingPointer_;
    pointerEventNs_ = 0;
}

std::string App::drainStatus() const {
    std::string s = "Finishing stroke: ";
    for (size_t i = 0; i < drainQueue_.size(); ++i) s += (i ? ", " : "") + (drainQueue_[i].first == kHeldPress ? std::string("next stroke") : drainQueue_[i].first == kHeldSave ? std::string("save") : drainQueue_[i].first);
    return s + " queued (Esc cancels)";
}

void App::solverWait() {
    SF_SPAN("wait for the solver");
    if (!solver_) return;
    moveSet_.held.store(false, std::memory_order_relaxed);
    solver_->wait();
    if (solver_->done) commitSolverBatch();
    if (moveSet_.waiting && moveSet_.sending) moveSetReady(true);
}

void App::commitSolverBatch(bool lastLayNext) {
    SF_SPAN("commit batch");
    StrokeSolver& s = *solver_;
    s.done = false;
    if (!s.wentBack) s.meshRight.none(); // (else Undo has said so)
    if (std::exchange(s.wentBack, false)) { // (Undo: the mesh is as the card has it)
        s.finalize = s.uploadReady = false, solverStuck_ = false;
        return;
    }
    // A round whose packing the lift broke off: its steps are on the mesh, the card has none of it and goes on drawing all of the drag from the points it
    // holds. The last lay, next in this frame, lays the steps after them and sends the points of both. (Somebody who waits for the mesh gets it synced, below.)
    if (lastLayNext && s.laySteps > 0 && s.brokenOff && liveMove_.active) {
        liveMove_.ahead = std::exchange(s.laySteps, 0);
        s.brokenOff = false;
        const double packed = std::exchange(s.prepSeconds, 0.0) * 1000.0;
        ++roundsUnpacked_;
        if (static const bool log = std::getenv("SF_STROKE_LOG") != nullptr; log)
            SDL_Log("drag: %zu steps x %zu laid, their packing broken off after %.0f ms; %zu more to lay", liveMove_.ahead, liveMove_.mirrors.size(), packed, liveMove_.run.count() - liveMove_.ahead);
        return;
    }
    // (a batch came through: whatever held the solver up is over, and the next save waits for the stroke's rest as any save does. Without this a
    // save right after the stuck one gave up after a tenth of a second on a stroke that was being placed again: ui_save_after_stuck)
    solverStuck_ = false;
    if (std::exchange(s.moveSet, false)) return moveSetReady();
    if (strokeFinishing_) strokeEndWorkMs_ += s.endWorkSeconds * 1000.0, s.endWorkSeconds = 0.0;
    if (s.finalize) strokeClosingDabs_ = int(s.batch.size());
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
    if (s.uploadReady) {
        const auto t0 = std::chrono::steady_clock::now();
        // A stroke laid from its picture: over the next frames, the picture stands or (a turned view) the stroke is drawn over what the card has. A drag the
        // card draws the same: from the old points until the swap, which ends it (afterLiftOver). Everything else at once.
        renderer_.spreadOver = [this] { afterLiftOver(); };
        const char* least = std::getenv("SF_MOVE_SPREAD_FROM"); // (bytes; tests: small models too)
        const bool drawn = s.grab && liveMove_.active && !liveMoveHeld() && s.upload.bytes() >= (least && *least ? size_t(std::max(0LL, std::atoll(least))) : size_t(8) << 20);
        const bool spread = s.finalize && (drawn || (!pictureStrokes_.empty() && pictureStrokes_.front()->lay->laid)) &&
                            renderer_.spreadStrokeUpload(s.upload, freeCardMemoryMB());
        if (!spread) renderer_.spreadFinish("the next upload"), renderer_.commitStrokeUpload(s.upload);
        s.uploadReady = false;
        static const bool log = std::getenv("SF_STROKE_LOG") != nullptr;
        if (log) SDL_Log("commit: at %.3f s, %.1f ms", double(SDL_GetTicksNS()) * 1e-9, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
    } else {
        syncScene(); // (the regular sync: a new grid, or a mesh the two-part upload doesn't handle)
    }
    if (const size_t n = std::exchange(s.laySteps, 0); n > 0 && liveMove_.active) { // (this frame draws the rest of the list from the new points)
        if (static const bool log = std::getenv("SF_STROKE_LOG") != nullptr; log)
            SDL_Log("drag: %zu steps x %zu laid under way in %.0f ms, %zu more came in meanwhile", n, liveMove_.mirrors.size(), double(SDL_GetTicksNS() - layBegan_) * 1e-6, liveMove_.run.count() - n);
        liveMove_.run.drop(n);
        liveMove_.onMesh += n;
        SF_SPAN("drag: goes on from the new points");
        if (!behind_.shown) renderer_.setCardRun(s.uploadId, liveMove_.run, liveMove_.mirrors, Renderer::CardRunAt::NewStart); // (false: buildGhost finds out and lays the rest)
        s.prepSeconds = 0.0;
        if (!strokeFinishing_) asyncStroke_ = false;
    }
    if (std::exchange(s.grab, false)) {
        liveMove_.laid = true;
        if (static const bool log = std::getenv("SF_STROKE_LOG") != nullptr; log)
            SDL_Log("move: the mesh has it %.1f ms after the pen lifted", double(SDL_GetTicksNS() - liveMove_.lift) * 1e-6);
        if (!liveMoveHeld() && !afterLiftBusy()) liveMoveLanded(); // (else with the swap)
    }
    if (strokeProbe_) strokeProbe_->insert(strokeProbe_->end(), s.probe.begin(), s.probe.end());
    if (strokeRadiusProbe_) strokeRadiusProbe_->insert(strokeRadiusProbe_->end(), s.radiusProbe.begin(), s.radiusProbe.end());
    if (strokeHitProbe_) strokeHitProbe_->insert(strokeHitProbe_->end(), s.hitProbe.begin(), s.hitProbe.end());
    if (s.prepSeconds > 0.0) prepSeconds_ = prepSeconds_ > 0.0 ? prepSeconds_ * 0.7 + s.prepSeconds * 0.3 : s.prepSeconds;
    if (!s.batch.empty()) {
        notePressDab();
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

void App::queueDab(const PathDab& d) {
    ++dabsMade_;
    dabQueue_.push(d);
    if (!asyncStroke_) return;
    auto v = std::make_shared<QueuedView>(QueuedView{partCamera(), canvasRect(), dabSettings()});
    if (queuedViews_.empty() || !(*queuedViews_.back().second == *v)) queuedViews_.emplace_back(dabQueue_.given(), std::move(v));
}

std::shared_ptr<const App::QueuedView> App::queuedView(uint64_t number) const {
    for (auto it = queuedViews_.rbegin(); it != queuedViews_.rend(); ++it)
        if (it->first <= number) return it->second;
    return nullptr;
}

void App::startStrokeEndWork() {
    StrokeSolver& s = *solver_;
    s.batch.clear();
    s.finalize = true;
    s.grab = liveMove_.active && !liveMove_.laid; // (the card draws the drag until its points are there; a move the mesh has already is not laid again)
    s.grabDelta = liveMove_.delta;
    s.grabSteps = liveMove_.steps;
    if (liveMove_.steps) s.grabRun = liveMove_.run, s.grabRun.drop(liveMove_.ahead), s.grabCopies = liveMove_.mirrors, s.grabShares = liveMove_.shares;
    const char* wait = std::getenv("SF_MOVE_LAY_MS");
    s.grabWaitMs = wait && *wait ? std::max(0, std::atoi(wait)) : 0;
    s.grabHeld = wait && std::string_view(wait) == "held";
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
    s.start();
}

void App::pumpStroke() {
    SF_SPAN("pump stroke");
    if (!asyncStroke_) return;
    if (!pictureStrokes_.empty()) {
        if (screenFirst_ == ScreenFirst::Painting) drainStrokeDabs(kBackgroundBatchSeconds); // (the next stroke, while the last ones are laid)
        return screenFirstPump();
    }
    if (kelvinStrokeBrush() && !kelvinOnCard_) return; // (Kelvinlet strokes hand their moves over in kelvinCatchUp)
    if (!solver_) solver_ = std::make_unique<StrokeSolver>(*this);
    if (moveSet_.waiting) moveSet_.held.store(moveSetHold_, std::memory_order_relaxed);
    if (solver_->busy()) return;
    if (solver_->done) commitSolverBatch(strokeFinishing_);
    else if (moveSet_.waiting && moveSet_.sending) moveSetReady(); // (its next share)
    if (moveSet_.waiting) return;
    if (!asyncStroke_) return; // (a Move's set was all there was to do on the thread: the pen is still down)
    if (dabQueue_.empty() && strokeFinishing_ && !solver_->finalize) {
        // Released: the stroke's end work on the solver thread too (a draft's normals and cavities, the exact
        // culling bounds of what it moved), then the end.
        startStrokeEndWork();
        return;
    }
    if (dabQueue_.empty()) {
        if (strokeFinishing_) {
            static const bool log = std::getenv("SF_STROKE_LOG") != nullptr;
            const auto t0 = std::chrono::steady_clock::now();
            finishStrokeNow(); // released, and every dab is on the GPU
            drainNextFrame_ = !drainQueue_.empty(); // then what a shortcut asked for meanwhile, in order, next frame
            if (log) SDL_Log("stroke end: at %.3f s, %.1f ms", double(SDL_GetTicksNS()) * 1e-9, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
            return;
        }
        // The pen rests (no dabs for a tenth of a second): the exact normals behind the brush (Fast Big Brushes)
        // catch up meanwhile. (Not while dabs keep coming: a catch-up batch would hold the next one back.)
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
    s.batch.clear();
    // Each dab with the view it was queued with: a batch ends where that changes.
    const std::shared_ptr<const QueuedView> kept = queuedView(dabQueue_.items().front().number);
    while (!dabQueue_.empty() && s.batch.size() < n && queuedView(dabQueue_.items().front().number) == kept) s.batch.push_back(dabQueue_.pop());
    s.finalize = strokeFinishing_ && dabQueue_.empty();
    s.catchUp = false; // (dabs are coming: the exact normals wait for a pause or the release)
    lastDabsQueued_ = double(SDL_GetTicksNS()) * 1e-9;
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
    while (queuedViews_.size() > 1 && queuedViews_[1].first <= dabQueue_.taken() + 1) queuedViews_.pop_front(); // (no waiting dab has it)
    s.start();
    // Background dabs: a batch is waited for here up to a frame's share of work, so a light one shows in this frame
    // as in the frame loop's own path; a heavier one goes on while the frame draws, and the next frame commits it.
    // (How often the batch isn't done in time: a stroke whose solver is the bottleneck. The frame loop then stops
    // overlapping the GPU with it: see App::run.)
    if (!previewStrokes() && dabSeconds_ > 0.0) {
        const bool inTime = s.waitFor(kBackgroundBatchSeconds * 1.25);
        solverLateShare_ += 0.1 * ((inTime ? 0.0 : 1.0) - solverLateShare_);
        // (On above a fifth late, off below one in twenty: Lucy 28M's ~35% stays on between its late runs.)
        if (solverLateShare_ > 0.2) solverBound_ = true;
        else if (solverLateShare_ < 0.05) solverBound_ = false;
        if (inTime && s.done) commitSolverBatch();
    }
}

bool App::liveMoveEnabled() { // (SF_LIVE_MOVE=0: the mesh moves with every frame, as it did: to compare, in benches and tests)
    const char* v = std::getenv("SF_LIVE_MOVE");
    return !(v && *v == '0');
}

// The grab has its set and weights (Sculptor::beginGrab).
void App::moveBegun(const DabParams& p, double ms) {
    if (static const bool log = std::getenv("SF_STROKE_LOG") != nullptr; log)
        SDL_Log("move: press, the region's weights %.1f ms%s", ms,
                p.visibleOnly ? (" (Visible only: " + std::to_string(visibleRaysCast.load()) + " rays, " + std::to_string(visibleRaysMet.load()) + " of them met a face; map " + std::to_string(visibleCost.mapMs) + " ms, rays " + std::to_string(visibleCost.raysMs) + " ms)").c_str() : "");
    frontHeldToasted_ = false;
    // Front faces only holds what faces away still, and that can be the surface round the grabbed point (a slit's wall): say
    // so once per brush a session, not while the setting is off, so a grab that won't follow the pen is not a mystery.
    if (p.frontFacesOnly && doc_.sculptor.grabFrontKeep() < 0.6f && !frontHeldHinted_.test(size_t(strokeBrush_))) {
        frontHeldHinted_.set(size_t(strokeBrush_));
        frontHeldToasted_ = true;
        toastInViewport(tr("Front faces only is holding part of this surface still. Turn it off to pull it fully."), 5.0); // (also the status; its bar shows the first words only)
    }
}

bool App::moveSetBegin(const DabParams& p) {
    if (!interactiveStrokes_ || !liveMoveEnabled() || doc_.mesh.micro) return false; // (scripts and recordings: one after the other)
    const char* from = std::getenv("SF_MOVE_FORMULA_FROM"); // (as liveMoveWeights; SF_MOVE_EARLY=0: the press waits for its points, to compare)
    const char* early = std::getenv("SF_MOVE_EARLY");
    const bool big = doc_.mesh.vertexCount() >= (from && *from ? size_t(std::max(1LL, std::atoll(from))) : GrabField::kFormulaFrom);
    GrabField formula;
    const bool ahead = !p.visibleOnly && big && !(early && *early == '0') && &displayedMesh() == &doc_.mesh && !doc_.mesh.topologyDirty && doc_.mesh.changedTriangles.empty() &&
                       doc_.sculptor.grabFormulaAhead(doc_.mesh, p, symmetry_, formula);
    if (!p.visibleOnly && !ahead) return false;
    if (!solver_) solver_ = std::make_unique<StrokeSolver>(*this);
    StrokeSolver& s = *solver_;
    if (s.busy() || s.done) return false;
    moveSet_.params = p;
    moveSet_.autoMask = autoMask_;
    moveSet_.params.autoMask = p.autoMask ? &moveSet_.autoMask : nullptr;
    moveSet_.params.stop = &moveSet_.stop;
    moveSet_.stop.store(false, std::memory_order_relaxed);
    moveSet_.held.store(moveSetHold_, std::memory_order_relaxed);
    moveSet_.symmetry = symmetry_;
    moveSet_.delta = glm::vec3(0.0f);
    moveSet_.ready = moveSet_.sending = false;
    moveSet_.onCard = &displayedMesh() == &doc_.mesh;
    moveSet_.since = SDL_GetTicksNS();
    moveSet_.waiting = true;
    asyncStroke_ = true;
    s.batch.clear();
    s.finalize = s.catchUp = s.uploadReady = false;
    s.moveSet = true;
    s.start();
    // A small brush's is there in no time: the model follows from this frame on.
    if (s.waitFor(ahead ? 0.004 : 0.012) && s.done) commitSolverBatch();
    else if (ahead && renderer_.setGrab(doc_.meshKey(doc_.activePart), formula)) { // (its clusters' boxes, no point of the mesh)
        moveSet_.early = liveMove_.active = true;
        liveMove_.center = p.center;
        liveMove_.radius = p.radius;
        liveMove_.scale = formula.scale;
        liveMove_.copies = formula.copies;
    }
    return true;
}

void App::moveSetReady(bool atOnce) {
    constexpr double kShareMs = 5.0;
    if (moveSet_.ready && !moveSet_.dropped) { // (65 ms in one go for a big brush at 28 million triangles)
        SF_SPAN("move: weights to the card");
        // (early, and the formula it is: the card has it. Early with a list after all: a small grab, in one go, or the picture would stand without either.)
        const GrabWeights::Sent sent = moveSet_.early && grabField_.formula ? GrabWeights::Sent::Done
                                                                           : renderer_.setGrabMore(doc_.meshKey(doc_.activePart), grabField_, !moveSet_.sending, atOnce || moveSet_.early ? 1e9 : kShareMs);
        moveSet_.sending = sent == GrabWeights::Sent::More;
        if (moveSet_.sending) return redrawIn(0.0);
        moveSet_.ready = sent == GrabWeights::Sent::Done;
    }
    moveSet_.waiting = moveSet_.sending = false;
    const glm::vec3 pulled = std::exchange(moveSet_.delta, glm::vec3(0.0f));
    if (static const bool log = std::getenv("SF_STROKE_LOG") != nullptr; log)
        SDL_Log("move: the set was there %.1f ms after the press%s%s", double(SDL_GetTicksNS() - moveSet_.since) * 1e-6, strokeFinishing_ ? ", the pen had lifted" : "",
                moveSet_.dropped ? ", the move was dropped" : "");
    if (!strokeFinishing_) asyncStroke_ = false; // (from here on as any Move: the card draws it, the thread lays it at the lift)
    const bool still = !(glm::dot(pulled, pulled) > 0.0f);
    if (std::exchange(moveSet_.early, false)) { // (from here on the move of the set, or none)
        const Uint64 at = liveMove_.lift;
        liveMove_ = {};
        liveMove_.lift = at;
    }
    if (moveSet_.dropped || (strokeFinishing_ && still)) return; // (nothing moves: the stroke ends without a step)
    moveBegun(moveSet_.params, moveSet_.ms);
    const Uint64 lift = liveMove_.lift;
    if (moveSet_.ready) liveMoveBegin(moveSet_.params, true);
    else if (moveSet_.onCard) grabStill_ = grabField_.still;
    liveMove_.lift = lift;
    if (liveMove_.active) liveMove_.delta = pulled;
    else if (!still) { // (what the card can't hold moves the mesh, as any such Move: all of the way so far at once)
        queueGrab(pulled);
        flushGrab();
    }
}

void App::moveSetDrop() {
    moveSet_.dropped = true;
    if (std::exchange(moveSet_.early, false)) liveMove_ = {}; // (the picture is as before the press at once)
    moveSet_.stop.store(true, std::memory_order_relaxed); // (the thread is done with it in a moment)
    status_ = "Move cancelled";
}

void App::drawMoveSetCursor() {
    moveSetShown_ = moveSet_.waiting && !moveSet_.dropped && !moveSet_.early && SDL_GetTicksNS() - moveSet_.since > 150'000'000;
    if (!moveSetShown_) return;
    const ImVec2 c(mouseX_, mouseY_);
    const float r = 11.0f * uiScale_, from = float(std::fmod(ImGui::GetTime(), 1.0)) * 6.2832f;
    ImDrawList* dl = ImGui::GetForegroundDrawList();
    dl->AddCircle(c, r, IM_COL32(0, 0, 0, 150), 32, 5.0f * uiScale_);
    dl->PathArcTo(c, r, from, from + 4.2f, 24);
    dl->PathStroke(IM_COL32(255, 255, 255, 240), 0, 2.5f * uiScale_);
}

bool App::liveMoveWeights() {
    static const bool log = std::getenv("SF_STROKE_LOG") != nullptr;
    const auto t0 = std::chrono::steady_clock::now();
    const char* from = std::getenv("SF_MOVE_FORMULA_FROM"); // (tests: the falloff's formula on small grabs too; as many points a copy)
    grabField_.still = false;
    grabField_.formulaFrom = from && *from ? size_t(std::max(1LL, std::atoll(from))) : GrabField::kFormulaFrom;
    if (doc_.mesh.topologyDirty || !doc_.mesh.changedTriangles.empty() || !doc_.sculptor.grabField(doc_.mesh, grabField_)) {
        if (log) SDL_Log("move: %s (%zu points)", grabField_.still ? "every point under the brush is held, nothing moves" : "not on the graphics card", doc_.sculptor.grabVertices());
        return false;
    }
    liveMoveWeightsMs_ = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    return true;
}

void App::liveMoveBegin(const DabParams& p, bool sent) {
    static const bool log = std::getenv("SF_STROKE_LOG") != nullptr;
    const auto t1 = std::chrono::steady_clock::now();
    if (!sent && !renderer_.setGrab(doc_.meshKey(doc_.activePart), grabField_)) {
        if (log) SDL_Log("move: the graphics card can't hold the weights (%zu points)", grabField_.verts.size());
        return;
    }
    if (log)
        SDL_Log("move: press, %zu points, %zu entries%s: weights %.1f ms, to the card %.1f ms", doc_.sculptor.grabVertices(), grabField_.words.size() / 2, grabField_.formula ? " (the falloff's formula)" : "",
                liveMoveWeightsMs_, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t1).count());
    liveMove_.active = true;
    liveMove_.center = p.center;
    liveMove_.radius = p.radius;
    liveMove_.scale = std::clamp(p.strength * 2.0f, 0.0f, 1.0f);
    liveMove_.copies = grabField_.copies;
}

// The pen lifts: the whole move goes onto the mesh on the solver thread (pumpStroke), and the card draws the drag as the pen left it until
// the mesh has it. (On the main thread it was a freeze: the region's points, their normals and tree, and the upload.)
bool App::liveMoveRelease() {
    if (moveSet_.waiting) { // (the pen was quicker than the set: laid once it is there, as any other)
        strokeFinishing_ = true;
        strokeEndWorkMs_ = 0.0;
        strokeFinalizeCount_ = 0;
        liveMove_.lift = SDL_GetTicksNS();
        return true;
    }
    if (!liveMove_.active || liveMove_.laid || !interactiveStrokes_ || !liveMove_.moves()) return false;
    if (const char* v = std::getenv("SF_CARD_PACK_ON"); solver_ && solver_->laySteps > 0 && !(v && *v == '1')) solver_->stopPacking = true; // (=1: to compare)
    asyncStroke_ = strokeFinishing_ = true;
    strokeEndWorkMs_ = 0.0;
    strokeFinalizeCount_ = 0;
    liveMove_.lift = SDL_GetTicksNS();
    return true;
}

bool App::liveStepsBegin(CardRun run, const glm::vec3& center, std::shared_ptr<const GrabField> shares, std::vector<SymCopy> mirrors) {
    Sculptor& sc = doc_.sculptor;
    const Mesh& mesh = doc_.mesh;
    if (!liveMoveEnabled() || &displayedMesh() != &doc_.mesh || mesh.topologyDirty || !mesh.changedTriangles.empty() || (!shares && (!mesh.mask.empty() || mesh.hasHidden())) ||
        !sc.laysCard(mesh))
        return false;
    const uint32_t id = doc_.meshKey(doc_.activePart);
    if (shares && renderer_.setGrabMore(id, *shares, true, 1e9, true) != GrabWeights::Sent::Done) return false;
    LiveMove live;
    live.mirrors = mirrors.empty() ? sc.cardCopies(mesh, doc_.bvh, symmetry_, center, run.radius) : std::move(mirrors);
    if (!renderer_.setCardRun(id, run, live.mirrors, Renderer::CardRunAt::Press, shares.get())) return false;
    live.active = live.steps = true;
    live.center = center;
    live.radius = run.radius;
    live.run = std::move(run);
    live.shares = std::move(shares);
    liveMove_ = std::move(live);
    return true;
}

void App::cardAheadSoon() {
    const char* keep = std::getenv("SF_CARD_KEEP");
    const bool soon = liveMoveEnabled() && !(keep && *keep == '0') && !paintMode_ && !activeRecipe() && activeBrush() == BrushType::KelvinGrab;
    const uint32_t id = soon ? doc_.meshKey(doc_.activePart) : 0;
    const bool room = id && !cardRoomShort(id); // (tells cardBesideShort_ too)
    renderer_.setCardAhead(room ? id : 0, room && !cardBesideShort_);
}

bool App::liveElasticBegin() {
    if (strokeBrush_ != BrushType::KelvinGrab) return false;
    // (Options that hold some of the surface still need each point's weight on the card: not yet.)
    if (frontFacesOnly_ || uiPrefs_.connectedOnly || uiPrefs_.surfaceDistance) return false;
    ElasticPath path;
    path.begin(kelvinCenter_, kelvinRadius_, doc_.sculptor.kelvinlet);
    if (!liveStepsBegin(path.run(), kelvinCenter_)) return false;
    liveMove_.path = path;
    elasticTool_ = std::make_shared<const PressTool>(toolNow());
    return true;
}

void App::behindFollow() {
    if (heldPointer_.empty() || behind_.taken > heldPointer_.size()) return behindBack();
    if (behind_.over || drainQueue_.empty() || drainQueue_.front().first != kHeldPress) return; // (something else comes first: another surface by then)
    if (drainQueue_.size() > 1 && drainQueue_[1].first == "undo") { // (it runs in its turn; the picture has it at once)
        behindBack();
        behind_.over = true;
        return;
    }
    for (; behind_.taken < heldPointer_.size() && !behind_.over; ++behind_.taken) {
        const HeldPointer& h = heldPointer_[behind_.taken];
        if (behind_.taken > 0 && h.entry) break; // (a command comes before it)
        if (h.kind == HeldPointer::Down) behind_.down = behindPress(h), behind_.over = !behind_.down;
        else if (h.kind == HeldPointer::Up) behind_.down = false;
        else if (behind_.down) behindMove(h);
    }
}

// Only what begins a plain Elastic Grab stroke and nothing else, by the press as it came: whatever may take it otherwise waits. Nothing here reads the mesh: the
// solver thread has it.
bool App::behindPress(const HeldPointer& h) {
    static const bool log = std::getenv("SF_STROKE_LOG") != nullptr;
    const auto start = std::chrono::steady_clock::now();
    if (const char* v = std::getenv("SF_MOVE_BEHIND"); v && *v == '0') return false; // (to compare)
    if (!liveMoveEnabled() || !interactiveStrokes_ || drag_ == Drag::Stroke || previewLod_ >= 0 || renderer_.cardBesideBytes() == 0) return false;
    if (uiPrefs_.splitView && h.drawn.canvas != canvasRect()) return false; // (pressed in the pane that isn't the working one any more)
    if (!behind_.shown && !(liveMove_.active && liveMove_.steps && !liveMove_.shares && liveMove_.run.kind == &elasticGrabCard())) return false;
    const uint32_t pen = h.penButtons & ~1u;
    if (h.button != SDL_BUTTON_LEFT || h.handle || (h.keys & (SDL_KMOD_SHIFT | SDL_KMOD_CTRL | SDL_KMOD_ALT | SDL_KMOD_GUI)) || pen || h.penEraser) return false;
    if (touchOrbitPress_ || h.space || h.navHold >= 0 || uiPrefs_.alongNormal == 1) return false;
    if (!h.brush || h.brush->brush != BrushType::KelvinGrab || h.brush->paint || h.brush->mask || h.brush->faceGroup || !brushIs(*h.brush) || activeRecipe()) return false;
    if (!h.tool || !elasticTool_ || !h.tool->same(*elasticTool_) || tubeActive() || forgesphereActive()) return false;
    if (frontFacesOnly_ || uiPrefs_.connectedOnly || uiPrefs_.surfaceDistance) return false; // (as liveElasticBegin)
    if (mouseClicks_ >= 3 && !h.inputPen && !h.wintabPen && doc_.partCount() > 1) return false; // (a triple-click picks a Part)
    const Symmetry& sym = h.drawn.symmetry;
    std::vector<SymCopy> mirrors = sym.bind ? std::vector<SymCopy>() : symmetryCopies(sym);
    if (mirrors.empty() || (sym.local && mirrors.size() > 1)) return false; // (pose mirror, and the Part's centre as it will be: both ask the mesh)
    if (axisGizmoRect().w > 0.0f && uiPrefs_.showAxes && axisGizmoOnDisc(axisGizmoCentre(), kAxisGizmoDisc * axisGizmoUnit(), h.x, h.y)) return false; // (the orientation widget's)

    const uint32_t id = doc_.meshKey(doc_.activePart);
    const Camera camera = h.drawn.camera.inSpaceOf(doc_.activePartInfo().transform);
    const CanvasRect& c = h.drawn.canvas;
    glm::vec3 place(0.0f);
    const glm::vec2 at(2.0f * (h.x - c.x) / std::max(c.w, 1.0f) - 1.0f, 1.0f - 2.0f * (h.y - c.y) / std::max(c.h, 1.0f));
    const CardPick::Said said = renderer_.dragPlace(id, camera, at, glm::vec2(c.w, c.h), renderSettings_.backfaceCulling, place);
    if (said != CardPick::Said::Place) {
        if (log) SDL_Log("drag: a press on the picture at %.0f, %.0f waits for the mesh: %s", double(h.x), double(h.y), said == CardPick::Said::Nothing ? "no model there" : "the card can't say where it is");
        return false;
    }
    const float radius = h.drawn.radiusPx * camera.worldPerPixel(place, c.h);
    ElasticPath path;
    path.begin(place, radius, doc_.sculptor.kelvinlet);
    const CardRun run = path.run();
    // The last drag's open piece goes into the places now, the pen that could change it is up: no more of it is to come, should they be taken back.
    if (!behind_.shown) liveMove_.run.whole = liveMove_.run.count();
    if (!renderer_.setCardRun(id, run, mirrors, Renderer::CardRunAt::Behind)) return false;
    if (!behind_.shown && !renderer_.cardKeepBeside(id)) return false; // (nothing of the second is in them)
    behind_.shown = true;
    behind_.path = path;
    behind_.mirrors = std::move(mirrors);
    behind_.center = behind_.target = place;
    behind_.radius = radius;
    behind_.at = h.ns;
    ++behindShown_;
    if (log)
        SDL_Log("drag: a press on the picture, %.1f ms after it came, in %.1f ms: begins at %.5f %.5f %.5f", double(SDL_GetTicksNS() - h.ns) * 1e-6,
                std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count(), double(place.x), double(place.y), double(place.z));
    return true;
}

void App::behindMove(const HeldPointer& h) { // (as kelvinTo will)
    if ((h.keys & SDL_KMOD_SHIFT) && (h.keys & SDL_KMOD_ALT)) return void(behind_.over = true); // (Precision: the brush leaves the pen)
    const Camera camera = h.drawn.camera.inSpaceOf(doc_.activePartInfo().transform);
    const CanvasRect& c = h.drawn.canvas;
    glm::vec3 origin, dir;
    camera.screenRay(h.x - c.x, h.y - c.y, c.w, c.h, origin, dir);
    const glm::vec3 n = camera.forward();
    const float denom = glm::dot(dir, n);
    if (std::abs(denom) < 1e-6f) return;
    behind_.target = origin + dir * (glm::dot(behind_.target - origin, n) / denom);
    const float pressure = pressureStrengthOn() && (h.inputPen || h.wintabPen) ? uiPrefs_.tablet.curve.apply(h.pen.pressure()) : 1.0f;
    behind_.path.dragTo(behind_.target, std::min(1.0f, 2.0f * h.drawn.strength) * pressure);
}

void App::behindBack() {
    const bool was = behind_.shown;
    behind_ = {};
    if (was) renderer_.cardGoBack(doc_.meshKey(doc_.activePart)); // (buildGhost draws on from there, or ends it when the mesh has the last drag by now)
}

void App::liveStepsGo(CardRun run) {
    run.drop(liveMove_.onMesh);
    if (const char* v = std::getenv("SF_CARD_OPEN"); v && *v == '1') run.whole = 0; // (tests: a kind that keeps its steps open until the lift)
    liveMove_.run = std::move(run);
}

void App::liveStepsLay() {
    SF_SPAN("drag: a round begins");
    if (!liveMove_.active || !liveMove_.steps || liveMove_.laid || drag_ != Drag::Stroke || strokeFinishing_ || asyncStroke_ || !interactiveStrokes_ || !liveMove_.run.kind->pieces) return;
    // (Steps times copies: what a point goes through. SF_CARD_LAY_FROM: tests and measurements; 0: never.)
    const char* v = std::getenv("SF_CARD_LAY_FROM");
    const size_t from = v && *v ? size_t(std::max(0, std::atoi(v))) : kCardLayFrom;
    if (from == 0 || liveMove_.run.whole * liveMove_.mirrors.size() < from) return;
    if (!solver_) solver_ = std::make_unique<StrokeSolver>(*this);
    StrokeSolver& s = *solver_;
    if (s.busy() || s.done) return;
    s.batch.clear();
    s.finalize = s.catchUp = s.grab = false;
    s.laySteps = liveMove_.run.whole;
    s.stopPacking = false;
    s.grabRun = liveMove_.run;
    s.grabRun.steps.resize(s.laySteps * s.grabRun.kind->step.size());
    s.grabCopies = liveMove_.mirrors;
    s.grabShares = liveMove_.shares;
    const char* wait = std::getenv("SF_CARD_LAY_MS"); // (tests: a lay takes that much longer, so the next input comes while it runs)
    s.grabWaitMs = wait && *wait ? std::max(0, std::atoi(wait)) : 0;
    s.grabHeld = false;
    s.view.camera = partCamera();
    s.view.canvas = canvasRect();
    s.view.probe = nullptr;
    s.view.radiusProbe = nullptr;
    s.view.hitProbe = nullptr;
    s.view.settings = dabSettings();
    s.uploadId = doc_.meshKey(doc_.activePart);
    {
        SF_SPAN("drag: a round's upload readied");
        renderer_.setPersistentUpload(fastUploadOn());
        renderer_.bindStrokeUpload(s.uploadId, s.upload);
    }
    s.prepare = &displayedMesh() == &doc_.mesh;
    layBegan_ = SDL_GetTicksNS();
    asyncStroke_ = true; // (the mesh is the solver thread's: whoever needs it waits, pumpStroke takes the round in; a lift meanwhile lays the rest after it)
    s.start();
}

bool App::liveMoveHeld() {
    const char* v = std::getenv("SF_MOVE_HOLD");
    return v && *v == '1';
}

// The points the card holds have the move from this frame on: it draws them without the drag.
void App::liveMoveLanded() {
    if (!liveMove_.active) return;
    if (static const bool log = std::getenv("SF_STROKE_LOG") != nullptr; log)
        SDL_Log("move: on the mesh %.1f ms after the pen lifted", double(SDL_GetTicksNS() - liveMove_.lift) * 1e-6);
    liveMove_ = {};
}

void App::commitLiveMove() {
    if (solver_ && solver_->laySteps > 0) solverWait(); // (the first steps are on their way onto the mesh)
    if (moveSet_.waiting) solverWait(); // (its points are being collected)
    if (!liveMove_.active || liveMove_.laid) return; // (laid: the solver thread has moved the mesh; the drag goes off with liveMoveLanded)
    liveMove_.active = false;
    // One grab with the whole move: the weights are the grab's own, so this is the sum of the per-frame grabs.
    if (liveMove_.steps) liveMove_.run.drop(liveMove_.ahead), doc_.sculptor.layCard(doc_.mesh, doc_.bvh, liveMove_.run, liveMove_.mirrors, liveMove_.shares.get()), liveMove_.run = {}, liveMove_.shares.reset();
    else if (liveMove_.moves()) doc_.sculptor.grab(doc_.mesh, doc_.bvh, liveMove_.delta);
    if (!behind_.shown) renderer_.setGhost(0, GhostStroke());
}

// The stroke's step has just been pushed: it takes the points and boxes the solver thread worked out, whole and in this call, or none of them
// (then the next frame works them out here, as it always did; why not is one line in the log).
void App::takeStrokeEnd() {
    if (!solver_) return;
    StrokeSolver& s = *solver_;
    const uint64_t stroke = doc_.sculptor.strokeId();
    const bool same = doc_.mesh.dirtyBegin >= doc_.mesh.dirtyEnd && !doc_.mesh.topologyDirty; // (no point marked since they were packed)
    const char* why = nullptr;
    if (Timeline* t = Timeline::of(doc_.undo)) why = same ? t->takePrepared(s.timeline, stroke, doc_.mesh) : "the mesh changed after it";
    if (same && s.boxStroke == stroke) {
        sizeBounds_.key = sizeKey();
        sizeBounds_.part = s.partBox;
        ++sizeWalks_;
    }
    s.timeline = Timeline::Prepared();
    s.boxStroke = 0;
    static const bool log = std::getenv("SF_STROKE_LOG") != nullptr;
    if (why && log) SDL_Log("stroke end: the timeline's copy is made on the main thread: %s", why);
}

void App::finishStrokeNow() {
    SF_SPAN("finish stroke");
    const auto endStart = std::chrono::steady_clock::now();
    struct EndWork { // (the bench's release_end_ms: this too is the stroke's end work)
        App& app;
        std::chrono::steady_clock::time_point t0;
        ~EndWork() { app.strokeEndWorkMs_ += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count(); }
    } endWork{*this, endStart};
    commitLiveMove();
    if (solver_) solver_->finalize = false;
    if (asyncStroke_ && (doc_.sculptor.normalsPending() || doc_.sculptor.draftPending())) ++strokeEndLeftovers_;
    { SF_SPAN("flush draft"); doc_.sculptor.flushDraft(doc_.mesh, doc_.bvh); } // (a draft stroke ended here rather than on the solver thread)
    if (asyncStroke_ && doc_.mesh.dirtyBegin < doc_.mesh.dirtyEnd) ++strokeEndRepacks_;
    renderer_.setDraftNormals(0);
    if (SF_SPAN("refine bounds"); asyncStroke_) renderer_.refineStrokeBounds(doc_.meshKey(doc_.activePart), displayedMesh()); // (the quick ones)
    strokeFinishing_ = false;
    asyncStroke_ = false;
    if (!liveMove_.active && !behind_.shown) renderer_.setGhost(0, GhostStroke()); // (a Move whose points are still on their way to the card is drawn on)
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
        SDL_Log("stroke: %zu dabs of %s dropped: the brush computed a non-finite offset, or its layer's weight was 0 (pressure %.3f)", bad,
                brushLabel(strokeBrush_), double(strokePressure()));
    framespans::Span ending("end stroke: undo record");
    UndoRecord r = doc_.sculptor.endStroke();
    ending.end();
    if (!doc_.sculptor.droppedSetsNote.empty()) toastInViewport(doc_.sculptor.droppedSetsNote, 5.0); // (also the status line)
    if (traceStroke) tracePerfStroke(r.label);
    finishPaintStroke(r);
    if (const size_t fixed = doc_.sculptor.lastFixedStrokes())
        status_ = fixed == 1 ? "1 editable stroke under this one is now fixed in place"
                             : std::to_string(fixed) + " editable strokes under this one are now fixed in place";
    { SF_SPAN("stretch check"); strokeEndedForRemesh(r); } // Tool > Remesh > Remesh after each stroke (#121): stretched enough to remesh?
    if (!r.empty()) {
        // A stroke that wrote no face group leaves the answer to 'more than one group?' as it was, so the frame it ends in does not read
        // every triangle's group again (PanelParts.cpp keys it on the undo step: 28M entries on a 28M-triangle Part of one group).
        // (Not a stroke that edited triangles: it can take a group's last one away and end on the same count.)
        const bool groupsKept = r.facegroups.empty() && !r.topology && splitGroupsKey_ == splitGroupsKeyNow();
        { SF_SPAN("undo push"); doc_.undo.push(std::move(r)); }
        takeStrokeEnd();
        if (groupsKept) splitGroupsKey_ = splitGroupsKeyNow();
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
    st.backfaceCulling = renderSettings_.backfaceCulling;
    st.autoMask = autoMask_;
    st.mask = strokeMask_;
    st.faceGroup = strokeFaceGroup_;
    st.faceGroupId = strokeFaceGroupId_;
    st.paint = strokePaint_;
    st.sculpt = strokeSculpt_;
    st.visible = doc_.activePartInfo().visible;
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
    return frontRaycast(origin, dir, view.settings.backfaceCulling, hit); // (as it was when the dab was queued)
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
    SF_SPAN("what is drawn over the model");
    ghostHeadValid_ = false;
    renderer_.setScreenStroke(GhostStroke()); // (set again below when this frame's dabs draw on the screen)
    const uint32_t id = doc_.meshKey(doc_.activePart); // (the renderer's slot: linked Parts share it)
    if (behind_.shown) { // the next drag, over the last one, whether the mesh has that by now or not: the kept places are where the points stand
        if (renderer_.setCardRun(id, behind_.path.run(), behind_.mirrors, Renderer::CardRunAt::GoesOn)) {
            GhostStroke g;
            g.kind = GhostKind::Move;
            g.focal = focalShift_;
            g.weights = true;
            GhostDab d;
            d.center = d.areaCenter = behind_.center;
            d.radius = behind_.radius;
            g.dabs.push_back(d);
            renderer_.setGhost(id, g);
            return;
        }
        SDL_Log("drag: the one behind the last is off the graphics card, its press waits for the mesh");
        behind_.shown = false, behind_.over = true;
    }
    if (liveMove_.active) { // Live Move: one "dab" per mirror, the whole move so far
        GhostStroke g;
        g.kind = GhostKind::Move;
        g.focal = focalShift_;
        g.weights = true;
        if (liveMove_.steps) { // (its steps are the renderer's; the dab only says that there is a drag)
            if (!renderer_.setCardRun(id, liveMove_.run, liveMove_.mirrors, Renderer::CardRunAt::GoesOn)) { // (the Part's layout has changed: laid now, and in steps from here)
                SDL_Log("drag: off the graphics card after %zu steps", liveMove_.run.count());
                if (!liveMove_.laid && drag_ == Drag::Stroke) commitLiveMove(), kelvinOnCard_ = false, syncScene();
                else renderer_.setGhost(id, GhostStroke());
                return;
            }
            GhostDab d;
            d.center = d.areaCenter = liveMove_.center;
            d.radius = liveMove_.radius;
            g.dabs.push_back(d);
        } else for (uint32_t c = 0; c < liveMove_.copies.size(); ++c) {
            GhostDab d;
            d.center = liveMove_.center;
            d.radius = liveMove_.radius;
            d.normal = liveMove_.copies[c] * liveMove_.delta;
            d.strength = liveMove_.scale;
            d.areaCenter = d.center;
            g.dabs.push_back(d);
        }
        renderer_.setGhost(id, g);
        return;
    }
    static const bool noGhost = [] { // SF_GHOST=0: the solver thread without the preview (for comparison)
        const char* v = std::getenv("SF_GHOST");
        return v && *v == '0';
    }();
    if (!asyncStroke_ || !solver_ || !previewStrokes() || noGhost) {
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
        const Camera* camera; // (what it was drawn with)
        const DabSettings* settings;
    };
    const Camera liveCamera = partCamera();
    const DabSettings liveSettings = dabSettings();
    std::vector<Screen> pending;
    for (const PathDab& d : solver_->batch) pending.push_back({d.x, d.y, d.pressure, 1.0f, &solver_->view.camera, &solver_->view.settings});
    for (const PathDab& d : dabQueue_.items()) {
        const std::shared_ptr<const QueuedView> v = queuedView(d.number); // (queuedViews_ keeps it for this frame)
        pending.push_back({d.x, d.y, d.pressure, 1.0f, v ? &v->camera : &liveCamera, v ? &v->settings : &liveSettings});
    }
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
            pending.push_back({head.x, head.y, lastStrokePressure_, std::min(1.0f, gap / spacing), &liveCamera, &liveSettings});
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
    for (const Screen& sd : pending) {
        const Camera& cam = *sd.camera;
        if (base.size() >= perMirror) break;
        glm::vec3 origin, dir, n;
        cam.screenRay(sd.x - c.x, sd.y - c.y, c.w, c.h, origin, dir);
        GhostDab d;
        if (!ghostSurface(origin, dir, d.center, n)) continue;
        d.radius = (sd.settings->worldRadius > 0.0f ? sd.settings->worldRadius : sd.settings->radiusPx * cam.worldPerPixel(d.center, c.h)) *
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

static uint64_t positionsHash(const Mesh& mesh) {
    uint64_t h = 1469598103934665603ull;
    const auto* p = reinterpret_cast<const uint8_t*>(mesh.positions.data());
    for (size_t i = 0; i < mesh.positions.size() * sizeof(glm::vec3); ++i) h = (h ^ p[i]) * 1099511628211ull;
    return h;
}

bool App::verifyStroke(uint64_t before, const std::vector<glm::vec2>& dabs, const std::vector<float>& radii) {
    const uint64_t after = meshStateHash(doc_.mesh);
    const uint64_t afterPositions = positionsHash(doc_.mesh);
    const std::vector<glm::vec3> afterNormals = doc_.mesh.normals;
    runCommand("undo", {});
    const uint64_t undone = meshStateHash(doc_.mesh);
    const bool undoOk = undone == before;
    // The same dabs, placed here (as with predictive strokes off).
    const bool wasAsync = asyncStroke_;
    asyncStroke_ = false;
    haveLastDab_ = false;
    const auto place = [&] {
        doc_.syncBvh();
        haveLastDab_ = false;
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

