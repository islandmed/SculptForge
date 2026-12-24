// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The view's Boolean preview: its state (App::boolPreview_, app/BooleanPreview.cpp).
#pragma once

#include "core/BVH.h"
#include "core/Mesh.h"

#include <cstdint>
#include <atomic>
#include <future>
#include <memory>
#include <string>
#include <vector>

namespace sf {

struct BooleanPreviewResult {
    std::shared_ptr<Mesh> mesh; // null: the run failed (`error`)
    std::string error;
    bool voxel = false;
    bool hasMask = false; // the mesh carries the active Part's mask (the view draws it like on any Part)
    bool cancelled = false; // stopped (a newer run replaces it): nothing to show
    double ms = 0.0;
    uint64_t signature = 0;
    std::vector<uint32_t> ids; // the Parts it stands for
    uint64_t closedBase = 0;   // the base's key (BooleanPreview.cpp baseKey) when the exact run found it closed, else 0
    // For a big base (or slow runs): each base vertex's vertex in `mesh` (kNoVertex: cut away or moved by the cut), so a
    // stroke on the base moves the result's copies while the next run is under way (BooleanPreview.cpp syncBase).
    static constexpr uint32_t kNoVertex = 0xFFFFFFFFu;
    std::vector<uint32_t> baseTo;
    uint64_t baseShape = 0; // the base it was built for: id, vertex and triangle counts
    std::vector<glm::uvec3> baseSample; // and some of its triangles (a remesh that kept the counts: no longer the same)
    glm::mat4 baseTransform{1.0f};
    // The vertices the cut made beside the base's own (its rim: no base vertex has their place) follow the mean move of
    // their neighbours that have one, else they would stay behind while the stroke moves those and stretch spikes between.
    // rim[i]: the result vertex; its neighbours rimNb[rimStart[i] .. rimStart[i+1]); the places all of them had at the run.
    std::vector<uint32_t> rim, rimStart, rimNb;
    std::vector<glm::vec3> rimP0, rimNbP0;
    // The rest of the cut's surface (walls, floor) takes part of its nearest rim vertex's move, less the farther it is
    // along the surface (to nothing at the farthest of its piece), else the walls shear into streaks between the moved
    // rim and the still floor. wall[i]: result vertex, wallRim[i]: its rim index, wallWeight[i]: 1 .. 0.
    std::vector<uint32_t> wall, wallRim;
    std::vector<float> wallWeight;
    std::vector<glm::vec3> wallP0;
};

struct BooleanPreviewState {
    static constexpr uint32_t kKey = 0xFFFFFF00u; // its renderer slot (Part keys count up from 1)
    std::future<BooleanPreviewResult> job;
    uint64_t started = 0; // signature of the inputs of the run under way (or last started)
    uint64_t edits = 0;   // bumps every frame an operand's mesh changes (a stroke, a gizmo drag)
    BooleanPreviewResult shown; // the last finished run
    bool raw = false;     // draw the Parts as they are this frame (the base is being edited, and runs are slow)
    uint32_t rawPart = 0; // a Part being edited (not the base) while runs are slow: drawn as it is over the last result
    bool synced = false;  // the base is being edited while runs are slow: its moved vertices are copied into the last result
    double lastMs = 0.0;
    // For the camera's picks (App::pickShown): the shown result's BVH, built at the first pick for what is drawn now.
    BVH bvh;
    const Mesh* bvhMesh = nullptr;
    uint64_t bvhKey = 0;
    // A run with a blend can take many seconds on big Parts: an edit that makes it stale, or closing the app, stops it
    // (the blend checks this between its blocks) instead of waiting it out.
    std::shared_ptr<std::atomic<bool>> cancel = std::make_shared<std::atomic<bool>>(false);
    bool blended = false; // the run under way has a blend
    uint64_t closedBase = 0; // the base (its key) a run found closed: the next runs skip that check while it stays so
    uint64_t finished = 0;   // runs finished (UI tests: how many followed a drag)
    ~BooleanPreviewState() {
        cancel->store(true);
        if (job.valid()) job.wait();
    }
};

} // namespace sf
