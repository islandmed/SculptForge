// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The solver thread of a sculpt stroke (App::StrokeSolver, see App.h "Strokes on heavy meshes").
#pragma once

#include "app/App.h"
#include "core/CardSteps.h"
#include "core/ThreadPool.h"
#include "core/Timeline.h"

#include <atomic>
#include <condition_variable>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

namespace sf {

struct App::StrokeSolver {
    explicit StrokeSolver(App& app);
    ~StrokeSolver();
    StrokeSolver(const StrokeSolver&) = delete;
    StrokeSolver& operator=(const StrokeSolver&) = delete;

    // Main thread: hands over `batch` (and view); the thread places the dabs, then packs the upload.
    void start();
    bool busy() const { return busy_.load(std::memory_order_acquire); }
    void wait(); // until the batch in flight is done
    bool waitFor(double seconds); // ... or at most this long; true: it is done

    App& app;
    // While busy, owned by the thread (the main thread only reads batch, to draw the preview).
    std::vector<PathDab> batch;
    DabView view;
    std::vector<glm::vec2> probe; // --measure-stroke: where the batch's dabs went
    std::vector<float> radiusProbe;
    std::vector<uint8_t> hitProbe;
    double dabSeconds = 0.0;      // the batch's mean cost per dab
    double prepSeconds = 0.0;     // what packing its upload cost
    double endWorkSeconds = 0.0;  // a finalize batch's end work: the flush and the upload's packing (not its dabs)
    uint32_t uploadId = 0;        // the active Part's renderer slot
    bool prepare = true;          // pack the upload on the thread
    App::PictureStroke* picture = nullptr; // a finalize batch's stroke on the picture, to lay first
    bool moveSet = false;         // only this: the set of a Move with Visible surface only, and its weights for the card (App::MoveSet)
    std::shared_ptr<App::PictureStroke> held; // ... kept as long as the thread may read it
    std::shared_ptr<App::PictureStroke::Lay> lay, goBack; // this laying of it; goBack: nothing but that, it was ready already
    bool wentBack = false; // nothing to hand over
    bool grab = false;            // a finalize batch's Move drag the graphics card drew (App::LiveMove): the whole move, first
    int grabWaitMs = 0; // (tests: SF_MOVE_LAY_MS, a stroke's end takes that much longer once the pen is up, so the next input comes while it runs)
    std::atomic<bool> grabHeld{false}; // (tests: SF_MOVE_LAY_MS=held, until that is set to something else or somebody waits for the stroke: no machine is too slow for it)
    glm::vec3 grabDelta{0.0f};
    bool grabSteps = false; // ... or a drag of steps (App::LiveMove::steps)
    CardRun grabRun;
    std::vector<SymCopy> grabCopies;
    std::shared_ptr<const GrabField> grabShares;
    size_t laySteps = 0; // a round that lays this many steps (all of grabRun) while the pen is down: App::liveStepsLay
    bool brokenOff = false; // ... its packing, then: the mesh keeps its dirty points
    std::atomic<bool> stopPacking{false}; // the pen has lifted meanwhile: the round's points go to the card with the last lay's (App::liveMoveRelease)
    // For the main thread to take over at the stroke's end (App::takeStrokeEnd), so that no frame after the lift reads every changed point:
    bool forTimeline = false, allPoints = false; // (set by start(): the history wants them)
    Timeline::Prepared timeline;
    AABB partBox; // the size readout's, as Mesh::bounds() gives it; `boxStroke` is the stroke it was measured after (0: none)
    uint64_t boxStroke = 0;
    bool finalize = false;        // before the batch and after it: Sculptor::flushDraft (a stroke's end)
    bool catchUp = false;         // after the batch (no dabs were waiting): Sculptor::catchUpNormals, this many leaves
    size_t catchUpLeaves = 16384; // (about 150,000 vertices: a few ms)
    // Kelvinlet strokes (PanelKelvinlet.cpp): after the batch's dabs, these moves (taken on the main thread, by
    // value) and, when kelvinFar, one group of the deferred far field.
    std::vector<KelvinletStep> kelvinSteps;
    BrushType kelvinBrush = BrushType::KelvinGrab;
    Symmetry kelvinSymmetry;
    bool kelvinFar = false;
    Renderer::StrokeUpload upload;
    bool uploadReady = false; // packed (else the main thread's syncScene sends the change)
    bool done = false;        // a finished batch waits for its commit
    MeshRight meshRight;      // the stroke whose points, normals and tree the mesh has, from before its packing until its commit (App::strokeMeshRight)

private:
    void loop();
    std::unique_ptr<ThreadPool> layPool_; // laying a stroke on the picture, beside the pen's next one: the shared pool stays the pen's (solver thread only)
    std::thread thread_;
    std::mutex mutex_;
    std::condition_variable wake_, idle_;
    bool pending_ = false, quit_ = false;
    std::atomic<bool> busy_{false};
};

} // namespace sf
