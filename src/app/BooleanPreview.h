// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The view's Boolean preview: its state (App::boolPreview_, app/BooleanPreview.cpp).
#pragma once

#include "core/BVH.h"
#include "core/Mesh.h"
#include "core/PartBoolean.h"

#include <cstdint>
#include <atomic>
#include <future>
#include <memory>
#include <string>
#include <vector>

namespace sf {

// The split drag's region (BooleanPreview.cpp): the dragged cutters' box where the far result had them (was) and a box
// around where they are now (now, a little bigger, so it moves only in steps). A triangle is in it when it meets either.
struct BooleanSplitRegion {
    AABB was, now;
    bool valid() const { return was.valid() && now.valid(); }
    bool operator==(const BooleanSplitRegion& o) const {
        return was.min == o.was.min && was.max == o.was.max && now.min == o.now.min && now.max == o.now.max;
    }
};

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
    // What the run was made from apart from where the Gizmo draws the dragged Parts (their matrix): every other input,
    // and where each cutter (operand after the base) was, by Part id, in the scene. Two results with the same restKey
    // differ only inside the boxes of the Parts the Gizmo moved between them (BooleanPreview.cpp, the split drag).
    uint64_t restKey = 0;
    std::vector<std::pair<uint32_t, AABB>> boxes;
    // A heavy Gizmo drag (the split drag): the triangles of `mesh` whose bounds meet the region, as their own small mesh
    // (with the ring around them, hidden, so the curvature at its edge is the full mesh's). The view draws it over
    // `nearOver` (BooleanPreviewState::far, the result already on the GPU) with that one's triangles in the region hidden
    // (overHidden: the flags for it, empty when it already hides that region), so a run uploads only what changed.
    std::shared_ptr<Mesh> near;
    BooleanSplitRegion nearRegion;
    const Mesh* nearOver = nullptr;
    std::vector<uint8_t> overHidden;
    uint64_t overSum = 0, overCount = 0; // with overHidden: the far result's shown triangles (BooleanPreview.cpp, triangleSum)
    // Nothing to show (the drag falls back): the region held more than a drag can upload, or the result's triangles outside
    // it are not the far result's shown ones (another cutter's cut shared a triangle with the moved one's).
    bool nearTooBig = false;
};

struct BooleanPreviewState {
    static constexpr uint32_t kKey = 0xFFFFFF00u; // its renderer slot (Part keys count up from 1)
    static constexpr uint32_t kNearKey = 0xFFFFFF03u; // the split drag's near mesh (BooleanPreview.cpp)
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
    // The split drag (BooleanPreview.cpp): a result already uploaded that the view keeps drawing while a heavy cutter is
    // dragged, its triangles in farRegion hidden, with each run's near mesh drawn over them. farRest, farBoxes: its
    // restKey and cutter boxes. region: what the next run cuts out (its `now` box moves in steps as the cutter travels, so
    // the far result's triangles are re-hidden only now and then). splitFailed: the region outgrew a drag's upload, the
    // rest of the drag moves the cutter over the last result.
    std::shared_ptr<Mesh> far;
    BooleanSplitRegion farRegion;
    float farEdge = 0.0f; // its triangles' typical edge (the region's margin)
    uint64_t farSum = 0, farCount = 0; // the far result's shown triangles (each run checks its own outside the region match)
    uint64_t farRest = 0;
    std::vector<std::pair<uint32_t, AABB>> farBoxes;
    std::unique_ptr<BooleanPreviewResult> farShown; // the far result's own record: back at once when the state returns to it (Esc)
    BooleanSplitRegion region;
    bool split = false;
    bool splitFailed = false;
    uint64_t splitRuns = 0; // split results shown (UI tests)
    // The operands of a Gizmo drag, copied once at its start (they don't change while the Gizmo moves Parts by a matrix):
    // each run copies them on the worker instead of on the main thread. opsKey: the restKey they are for.
    std::shared_ptr<const std::vector<BooleanOperand>> ops;
    uint64_t opsKey = 0;
    std::vector<std::pair<uint32_t, AABB>> opsBoxes; // each cutter's box in `ops` (before the Gizmo's matrix)
    bool opsBlended = false;                          // one of them has a blend (it reaches past the cutter: no split)
    ~BooleanPreviewState() {
        cancel->store(true);
        if (job.valid()) job.wait();
    }
};

} // namespace sf
