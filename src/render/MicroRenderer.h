// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Draws a mesh's micro-displacement level (core/Micro.h) without ever building its micro triangles:
//
// - GPU data per base triangle, in a spatial (Morton) order of "slots": its corners and the clusters across its
//   edges (texture buffer), its grid of 16-bit displacements and its shading grid (RGBA8: octahedral normal,
//   curvature, mask; computed on the CPU by MicroShader). Grids live in chunks of at most 2^26 points (texture
//   buffer limits), each a whole number of clusters.
// - Clusters of 16-1024 consecutive slots. Every frame each visible cluster gets a level of detail from its
//   projected size (the micro edge it would draw, in pixels), and the levels are lowered until the triangles
//   drawn fit RenderSettings::renderTriangleBudget: the draw cost depends on the screen, not on the micro level.
// - One instanced draw per run of consecutive clusters at one level: a patch of 4^level triangles per base
//   triangle; the vertex shader evaluates the micro surface (Phong-tessellated base + displacement, the same
//   operations as MicroTriangle::evalWeights). A patch edge whose neighbour draws a coarser level snaps its
//   in-between vertices onto the coarser edge (crack-free). The fragment shader interpolates the full-resolution
//   shading grid, so lighting keeps every micro detail even where the geometry is coarser.
// - Brushes mark base triangles dirty; their displacement tiles are re-sent at once, their shading (and that of
//   their neighbours) within a per-frame budget of grid points (the rest follows on the next frames).
// - A level that streams from a detail file (Focus Detail) keeps a small record per tile and full grids only for
//   the tiles drawn finer than its coarse level (render/MicroFocus.h).
// - Adaptive Detail tiles (core/MicroTiles.h) draw through per-slot delta pages added to the surface at every level
//   (render/MicroTilePages.h).
// GL 3.3 core: texture buffers, instancing, no tessellation or compute shaders (macOS stops at GL 4.1).
#pragma once

#include "core/Micro.h"
#include "render/BufferUpload.h"
#include "render/LiveShade.h"
#include "render/TexelStore.h"
#include "render/Clusters.h"
#include "render/MicroFocus.h"
#include "render/MicroTilePages.h"
#include "render/GL.h"

#include <chrono>
#include <algorithm>
#include <cstdint>
#include <functional>
#include <memory>
#include <span>
#include <vector>

namespace sf {

class MicroRenderer {
public:
    ~MicroRenderer();
    void release();
    // Uploads what changed since the last call (everything the first time, or after the base or the level
    // changed); clears the micro level's dirty state. Returns false when the GPU ran out of memory.
    bool sync(Mesh& mesh);
    // Draws with `program` bound (the mesh program with MICRO): sets the micro uniforms and issues the draws.
    // `budget`: most triangles to draw; `targetPx`: the micro edge length to aim for on screen. Returns the
    // triangles drawn. `liveProgram`: the same for the clusters whose shading waits (LIVE); 0: they draw with `program`. Given while none waits, it only
    // gets ready: a draw with its own matrix, which should let nothing show.
    size_t draw(GLuint program, GLuint liveProgram, const CullView& cull, const glm::mat4& proj, const glm::vec4& viewport, size_t budget,
                float targetPx);
    size_t gpuBytes() const;
    // The heights beside a chunk's edge (sendGhosts) are a 2D texture on a card whose buffer textures hold less than a whole chunk (2^26 texels; a Mali: 65536),
    // else a buffer texture, whose upload costs a fraction. Read from the card (or a test's lowered limit).
    static bool ghostsWide();
    int ghostWay() const { return ghostWay_; } // (tests) how the last draw read them: 1 the 2D texture, 0 the buffer texture, -1 not at all
    static inline bool tryNoGhosts = false; // (tests only) live clusters without the heights beside their chunk's edges: which pixels those decide
    bool closed() const { return closed_; }
    // Grid points whose shading still waits for a frame (budget), for tests and the benchmark.
    // Tests: count this sync's dirty and shaded base triangles by the side of the mesh (x >= 0, x < 0) they sit on.
    size_t sideDirty(int side) const { return sideDirty_[side]; }
    size_t sideShaded(int side) const { return sideShaded_[side]; }
    size_t liveClusters() const { return liveCount_; } // whose shading waits
    const LiveWait& liveWait() const { return liveWait_; } // (the last such wait, or this one so far)
    size_t focusShadingOff(const Mesh& mesh) { return focus_ ? focus_->shadingOff(mesh, *this) : 0; } // (tests)
    std::vector<uint32_t> readShading() const;         // (tests: the shading the GPU holds, per base triangle in the mesh's order)
    size_t pendingShading() const { return pendingCount_ + staleCount_ + (sweepEnd_ - sweepNext_); }
    // Base triangles whose coarse shading waits for a frame's budget (MicroFocus: a stroke's changed tiles, a few frames' work).
    size_t pendingCoarse() const { return focus_ ? focus_->pendingCoarse() : 0; }
    // Strokes' range widens shown a frame late (sync), for tests.
    size_t widenDeferrals() const { return widenDeferrals_; }
    // Pages (full grid and shading) of full tiles that wait for a frame's budget to be shaded (MicroFocus: pores come in with them).
    size_t pendingPages() const { return focus_ ? focus_->pendingPages() : 0; }
    // Grid points of shading recomputed per sync at most (0 = no limit).
    size_t shadeBudget = size_t(3) << 20;
    // While a stroke runs: this sync's changed patches are shaded whatever the budget (#184: a frame's dab changed
    // 20-35K patches at Micro 3, the budget took ~7K, and the stroke showed only once released). High and Extreme tiers
    // (TierConfig::strokeShadeKeepPace).
    bool keepPace = false;
    // The view moves (set by the Renderer before sync: Fast Navigation's proxy frames): shading gets a time cap.
    bool viewMoving = false;
    bool cameraMoving = false; // the camera moved since the last frame (set by the Renderer before sync)
    // The last draw: the level used by each visible cluster (-1 = culled), and the target it settled on.
    float lastTargetPx = 0.0f;
    // Levels a cluster may draw ABOVE the stored one (TierBudgets::microDrawAbove; 0 = the stored level caps the draw,
    // as before 0.13.5): the vertex shader evaluates the Phong base at the finer point and the height linear between
    // the stored grid points (an exact integer sum, so both sides of a shared edge agree to the bit), so a close-up
    // past the stored resolution shows a smooth surface instead of the stored facets. Never past kMaxDrawLevel (the
    // patch index buffers are 16-bit), and the triangle budget still rules.
    int drawAbove = 0;
    // Flat shading shows the stored grid itself: nothing above level_ (11-17 artist-qa: neighbouring clusters drawn one
    // level apart above the stored grid read as a seam in flat shading, ~10 px facets next to the stored ones with a
    // dark column between; smooth shading, which interpolates the stored normals, never showed it). Set per draw.
    bool flatShading = false;
    static constexpr int kMaxDrawLevel = 8;
    int maxDrawLevel() const { return flatShading ? level_ : tilePageLevel(); }
    // Adaptive Detail tiles' page level: the finest level smooth shading draws (flat shading's coarser draws read the same
    // pages, so switching shading keeps them).
    int tilePageLevel() const { return std::min(level_ + std::max(drawAbove, 0), kMaxDrawLevel); }
    // Focus Detail's per-tile GPU levels (null for a level in memory), for tests and the benchmark.
    const MicroFocus* focus() const { return focus_.get(); }
    MicroFocus* focus() { return focus_.get(); }
    // Adaptive Detail tiles' delta pages (null for a Focus Detail level), for tests and the benchmark.
    const MicroTilePages* tilePages() const { return tilePages_.get(); }
    // The tile pages want one more frame (MicroTilePages::wantsFrame).
    bool tilePagesWantFrame() const { return tilePages_ && tilePages_->wantsFrame(); }
    // Tile pages to draw: the plain program's TILES variant (without pages the draw is the program without tiles).
    bool wide() const { return wide_; } // the tables are 2D textures (the programs are built with WIDE)
    bool tilePagesOn() const { return tilePages_ && tilePages_->pages() > 0; }

private:
    friend class MicroFocus;
    friend class MicroTilePages;
    void buildLayout(const Mesh& mesh);
    void uploadTris(const Mesh& mesh);
    void uploadBase(const Mesh& mesh);
    void updateClusterBounds(const Mesh& mesh, const std::vector<uint32_t>& clusters);
    // The same after only displacement changed (the base didn't move): the clusters' displacement range only.
    void updateClusterRanges(const Mesh& mesh, const std::vector<uint32_t>& clusters);
    void ensurePatches(int level);
    void uploadDispTiles(const Mesh& mesh, std::vector<uint32_t>& slots, bool all);
    void shadePending(const Mesh& mesh, bool all);
    size_t shadeSeeds(const Mesh& mesh, std::span<const uint32_t> seeds, std::vector<uint32_t>* outer);
    void sweepShading(const Mesh& mesh, bool viewMoving);
    // A big undo, redo or Move (more shading than a frame can hold): the clusters that wait are drawn "live" (the fragment stage
    // works the normal out from the base and the heights as they are now, never from the old shading) and are shaded a few a frame.
    void deferShading(const Mesh& mesh);
    bool tooMuchForAFrame(const MicroMesh& mm) const;
    void shadeLive(const Mesh& mesh, size_t patches);

    uint64_t serial_ = 0;
    uint32_t baseTriangles_ = 0, baseVertices_ = 0;
    int level_ = 0;
    uint32_t n_ = 1, samples_ = 3;
    float step_ = 0.0f;
    bool rescaleDeferred_ = false; // a stroke's range widen waits one frame (sync)
    size_t widenDeferrals_ = 0;
    bool closed_ = false;
    std::vector<uint32_t> order_;   // slot -> base triangle
    std::vector<uint32_t> slotOf_;  // base triangle -> slot
    uint32_t clusterShift_ = 8;
    std::vector<ClusterBounds> bounds_;
    std::vector<float> clusterEdge_; // average base edge per cluster
    // Per cluster, from the base alone: the sphere's radius and the normal cone's angle before the displacement's
    // share (updateClusterRanges: a micro edit only changes that share).
    std::vector<float> clusterRadius_, clusterAngle_;
    AABB box_;
    struct Chunk {
        uint32_t firstSlot = 0, slots = 0;
        GLuint disp = 0, dispTex = 0, shade = 0, shadeTex = 0;
    };
    std::vector<Chunk> chunks_;
    uint32_t chunkSlots_ = 0;
    // The per-slot and per-vertex tables the shader indexes: buffer textures, or 2D ones past the GPU's buffer-texture limit (wide_).
    TexelStore triStore_, baseStore_, levelStore_;
    bool wide_ = false;
    struct Patch {
        GLuint vao = 0, vbo = 0, ibo = 0;
        GLsizei indices = 0;
        std::vector<GLint> corners; // levels 0-2: the triangles' corners, packed i | j << 16 (uCorners)
    };
    GLuint emptyVao_ = 0;
    static constexpr int kUnrolledLevels = 1;
    std::vector<Patch> patches_;
    size_t bytes_ = 0;
    MicroShader shader_;
    std::vector<uint64_t> pending_; // per base triangle: shading out of date
    std::vector<uint64_t> stale_;   // ... only where a neighbour changed (shared edges and corners: shadePending)
    size_t staleCount_ = 0;
    bool deferStale = false;        // a stroke runs: stale_ waits for its end
    std::vector<uint32_t> outer_;
    double shadeNsPerPoint_ = 0.0;  // what shading a grid point (and sending it) took lately (TierConfig::strokeShadeMs)
    size_t pendingCount_ = 0;
    uint32_t shadeCursor_ = 0;      // where the next over-budget pick starts in pending_ (shadePending: fair across syncs)
    void sendGhosts(const Mesh& mesh, std::span<const int16_t> heights, size_t samples);
    // `per` values a base vertex, `make`d on the CPU (MicroFocus: two).
    void sendCorners(const Mesh& mesh, bool allLive, size_t per, const std::function<void(uint32_t, uint32_t*)>& make);
    void sendCorners(const Mesh& mesh, bool allLive);
    double liveBudgetMs(bool smooth); // what this frame can give the live clusters' shading
    TexelStore cornerStore_;          // per base vertex: microCornerShade, while clusters are live
    std::vector<uint32_t> corners_;
    std::vector<int32_t> ghosts_;   // slots that touch another chunk's (sendGhosts)
    bool ghostsListed_ = false;
    TexelStore ghostStore_; // wide by the card (ghostsWide), not by the base mesh as the tables above
    int ghostWay_ = -1;
    std::vector<uint8_t> live_;     // per cluster: drawn live, its shading waits (deferShading)
    size_t liveCount_ = 0;
    std::chrono::steady_clock::time_point liveSync_{}; // the last sync with live clusters, and what its shading took
    double liveShadeMs_ = 0.0;
    LivePrice livePrice_;      // per grid point
    LiveWait liveWait_;
    size_t livePatches_ = 0;   // this frame's share of them (sync)
    std::vector<uint8_t> visible_;  // per cluster, the last draw's: those on screen are shaded first
    size_t sideDirty_[2] = {}, sideShaded_[2] = {};
    bool countSides = false;
    void countBySide(const Mesh& mesh, std::span<const uint32_t> tris, size_t (&counts)[2]) const;
    // Without Focus Detail, after a range widen (MicroMesh::rescaled: the heights re-sent, the shading kept, a step's
    // rounding off): every patch's shading again, base triangles sweepNext_ .. sweepEnd_ still to go, within the rest
    // budget once nothing else waits and no stroke runs (MicroFocus's sweep, for Windows and macOS).
    uint32_t sweepNext_ = 0, sweepEnd_ = 0;
    std::vector<uint32_t> scratch_, written_, stageIndex_;
    std::vector<uint8_t> clusterSeen_;
    std::vector<uint64_t> slotBits_, baseBits_;
    std::vector<std::vector<std::pair<uint32_t, uint32_t>>> baseRuns_; // per block of moved vertices: [first, end) runs
    std::vector<uint8_t> staging_;
    BufferUpload upload_; // partial updates of the buffers above, as GPU copies (render/BufferUpload.h)
    std::vector<uint32_t> levels_;
    std::vector<int8_t> want_;
    struct Uniforms {
        GLuint program = 0;
        GLint slotBase = -1, chunkSlot = -1, level = -1, stored = -1, n = -1, samples = -1, clusterShift = -1, step = -1,
              unrolled = -1, corners = -1, chunkSlots = -1, ghosts = -1;
        bool ghostWide = false; // (this program reads the heights beside a chunk from a 2D texture)
    } u_, liveU_;
    std::unique_ptr<MicroFocus> focus_;
    std::unique_ptr<MicroTilePages> tilePages_;
};

// The micro mesh shader's vertex stage (with the mesh fragment shader under MICRO).
const char* microVertexShaderSource();

} // namespace sf
