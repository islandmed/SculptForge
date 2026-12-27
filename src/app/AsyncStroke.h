// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The solver thread of a sculpt stroke (App::StrokeSolver, see App.h "Strokes on heavy meshes").
#pragma once

#include "app/App.h"

#include <atomic>
#include <condition_variable>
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
    bool grab = false;            // a finalize batch's Move drag the graphics card drew (App::LiveMove): the whole move, first
    int grabWaitMs = 0; // (tests: SF_MOVE_LAY_MS, the lay takes that much longer, so the next input comes while it runs)
    glm::vec3 grabDelta{0.0f};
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

private:
    void loop();
    std::thread thread_;
    std::mutex mutex_;
    std::condition_variable wake_, idle_;
    bool pending_ = false, quit_ = false;
    std::atomic<bool> busy_{false};
};

} // namespace sf
