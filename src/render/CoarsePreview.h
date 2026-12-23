// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// A dab shown on a coarse level (render/Clusters.h CoarseLevels) before the solver has run it on the mesh. A 240 px dab on 28M
// triangles reaches 3.6M vertices, twenty to a pixel; the level drawn has a point a pixel or so: the brush moves those points, by the
// solver's own formula (core/SculptKernel.h), and the surface follows the pen. The mesh is never read or written here.
//
// Two sets of points. EXACT: the means of the vertices as the solver left them (render/CoarseFollower), always taken in, never shown
// while a dab's preview stands on a point. SHOWN: what is drawn. A dab's preview moves SHOWN points and marks them with its number
// (core/StrokePath.h DabQueue); once the solver has passed that number, the point takes its exact place, whether or not the solver
// moved it (a masked vertex, the falloff's edge, a dropped dab). So a point never goes back to before a dab and forward again.
//
// CPU only, one thread at a time: from begin to end the renderer's PreviewWorker runs the dabs, and Renderer::strokePreview() waits for it.
#pragma once

#include "core/BVH.h"
#include "core/Mesh.h"
#include "core/Sculpt.h"
#include "core/SculptKernel.h"
#include "render/Clusters.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <memory>
#include <span>
#include <utility>
#include <vector>

namespace sf {

// A level's triangles and their search tree. Made with the levels, off the main thread (0.12 s for 1.8M triangles; the renderer frees the
// triangles once they are on the GPU), and kept with them from stroke to stroke.
struct PickSurface {
    Mesh mesh;
    BVH tree;
};

// One dab shown (Renderer::takeStrokePreview), for the stroke's own count.
struct PreviewDab {
    std::shared_ptr<const void> stroke; // whose it is
    bool found = false;                 // the pen's ray met the surface
    size_t moved = 0;                   // points
    glm::vec2 screen{0.0f};
    double worldPerPixel = 0.0, pickMs = 0.0, ms = 0.0;
    double reachMs = 0.0, planeMs = 0.0, moveMs = 0.0, refitMs = 0.0, cpuMs = 0.0; // (measuring)
    uint64_t penNs = 0; // its pointer event, or 0
    uint64_t number = 0, postedNs = 0, startNs = 0, doneNs = 0; // its way (SDL_GetTicksNS): handed to the thread, begun, moved (SF_COARSE_LOG)
};

class CoarsePreview {
public:
    // SF_COARSE_PREVIEW: off unless set.
    static bool wanted();
    // SF_COARSE_PREVIEW=2: also dab by dab, whatever the setting for groups says (tests and comparisons).
    static bool dabByDabToo();
    // Makes levels.pick (level 0) while the levels still have their triangles. Any thread.
    static void prepare(CoarseLevels& levels);
    // Whether this dab's preview comes out as the solver's result does, as far as a point a pixel can show it. False: today's path.
    static bool supports(BrushType type, const DabParams& p);

    // Starts on one level, its points where `levels` has them (exact). The levels stay alive and as built until end().
    void begin(const CoarseLevels& levels, int level);
    void end();
    bool active() const { return levels_ != nullptr; }
    int level() const { return level_; }

    // One dab and its symmetry copies (Sculptor::copies: all under the one number), in the order the solver places them.
    // Returns the points moved. Numbers rise from dab to dab.
    size_t dab(BrushType type, const DabParams& p, Symmetry symmetry, uint64_t number);

    // The solver's side, from the follower: these cells (ids into CoarseLevels::positions, any level; others than this level's are
    // passed over) are now here. `lastDab`: every dab up to this number has been run or dropped (0: all of them). Points
    // whose last preview dab it has passed go to their exact place, the ones named and the ones not.
    void exact(std::span<const uint32_t> cells, std::span<const glm::vec3> positions, std::span<const glm::vec3> normals, uint64_t lastDab);
    // Undo, a new position grid, an edit from outside the stroke, the regular sync: nothing waits any more.
    void showExact() { release(0); }

    size_t waiting() const { return waiting_.size(); }
    std::span<const glm::vec3> shown() const { return shown_; }          // by the level's cell (id - base)
    std::span<const glm::vec3> shownNormals() const { return shownN_; }
    uint32_t base() const { return base_; }

    // The shown points that changed since the last call, as runs [begin, end) of the level's cells, near ones joined.
    void takeChanged(std::vector<std::pair<uint32_t, uint32_t>>& runs);

    // The solver works a group of dabs through at once: it finds the surface for all of them as it was when the group began, then carries each
    // centre through the group's earlier dabs (core/SculptBatch.cpp step 2). beginGroup keeps the shown points as that surface, and dab() carries
    // the centres likewise until the next one. endGroups: each dab on the surface its earlier ones left, as dab by dab.
    void beginGroup();
    void endGroups();

    // From here on what a dab moves can be taken back (a stroke shown before it is certain): takeBack puts those points as they were shown,
    // keep lets them stand. One such stretch at a time; begin and end drop it.
    void tryOut();
    void takeBack();
    void keep();
    float cellSize() const { return cell_; }
    glm::vec3 lastCentre() const { return lastCentre_; } // where the last dab went, carried
    glm::vec3 middle() const { return middle_; } // of the points as the preview began
    double reachMs = 0.0, planeMs = 0.0, moveMs = 0.0; // where dab()'s time went, summed since begin

    // Where a ray meets the shown surface (a group's: as it was when the group began), on the level's triangles, as App::frontRaycast finds the
    // mesh's: with `front`, past those facing away. (Its points alone, a pixel apart, were 94 px off at p99 on Lucy 28M, the triangles 0.24: at an
    // outline a ray slips past them to the body behind.) The exact mesh may be dabs behind.
    bool pick(const glm::vec3& origin, const glm::vec3& direction, glm::vec3& position, glm::vec3& normal, bool front = true);
    double treeMs = 0.0, refitMs = 0.0; // the search tree brought up to date at begin, and following the moved points since

private:
    size_t dabSingle(BrushType type, const DabParams& p, uint64_t number);
    void release(uint64_t lastDab);
    void show(uint32_t k, const glm::vec3& p, const glm::vec3& n);
    void changed(uint32_t k) {
        if (!changedFlag_[k]) changedFlag_[k] = 1, changed_.push_back(k);
        if (!groundFlag_[k]) groundFlag_[k] = 1, groundMoved_.push_back(k);
    }

    const CoarseLevels* levels_ = nullptr;
    int level_ = 0;
    uint32_t base_ = 0;
    float cell_ = 0.0f;
    std::vector<glm::vec3> exact_, exactN_, shown_, shownN_;
    std::vector<uint64_t> mark_;    // per cell: the last dab previewed on it (0: shown is exact)
    std::vector<uint32_t> waiting_; // the cells with a mark
    std::vector<uint8_t> changedFlag_;
    std::vector<uint32_t> changed_;
    std::vector<uint32_t> reached_; // scratch
    struct Before {
        uint32_t cell;
        glm::vec3 position, normal;
        uint64_t mark;
    };
    bool trying_ = false;
    std::vector<Before> before_;      // the points moved since tryOut, as they were
    std::vector<uint8_t> beforeFlag_; // per cell: it is in there
    std::shared_ptr<PickSurface> ground_; // the surface picked
    bool grouped_ = false;              // it stays as the group began
    std::vector<uint8_t> groundFlag_;   // per cell: moved since the ground last followed
    std::vector<uint32_t> groundMoved_; // those cells
    bool beginGround();
    void followGround();
    std::vector<PlaneKernel> group_; // the group's dabs so far, every copy
    glm::vec3 carried(const DabParams& p) const;
    glm::vec3 middle_{0.0f}, lastCentre_{0.0f};
    std::vector<PlaneKernel> dabKernels_; // this dab's copies
};

} // namespace sf
