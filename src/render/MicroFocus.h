// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Per-tile GPU levels for a micro level that streams from a detail file (Focus Detail, core/FocusDetail.h;
// docs/design/focus-detail.md): MicroRenderer's GPU copy follows the focus instead of holding every tile's full grid.
//
// - Every tile ("slot") has a record in MicroRenderer's chunks instead of its full grid: its coarse grid (level
//   FocusDetail::kCoarseLevel, 45 points) and the inner points of its three edges at full resolution (3 (n - 1)),
//   426 values at level 7 against 8,385. The vertex shader rebuilds the grid from it the way FocusDetail upsamples
//   (the same integer sums), and the edges are the CPU's own, so a coarse tile draws exactly what `disp` holds and
//   meets its neighbours, coarse or full, without cracks. Its shading grid is the coarse level's (45 points), shaded
//   on that level (MicroShader::shadeLevel): opening shades 45 points a tile, not the full grid.
// - Full tiles that the last frame drew finer than the coarse level get a page in a pool: the full grid and its
//   full shading grid, as MicroRenderer holds every tile without Focus Detail. Pages go to the finest-drawn tiles
//   first, within poolBudgetBytes; a tile's shading follows within the frame's shading budget (until then it
//   lights with its coarse shading). Tiles that go coarse on the CPU give their page back at once.
// - Per slot a page table texture (0 = none, else page + 1, bit 31: its shading is in).
#pragma once

#include "core/Micro.h"
#include "render/GL.h"
#include "render/LiveShade.h"
#include "render/TexelStore.h"

#include <cstdint>
#include <span>
#include <vector>

namespace sf {

class MicroRenderer;

class MicroFocus {
public:
    ~MicroFocus();
    void release();
    // Sizes for MicroRenderer's chunks (per slot: record values, coarse shading points) and the coarse level.
    void setup(const Mesh& mesh, uint32_t slots);
    uint32_t recordPoints() const { return record_; }
    uint32_t shadePoints() const { return coarseSamples_; }
    // Everything from scratch (opening, a new level): records, coarse shading, no pages.
    void syncAll(Mesh& mesh, MicroRenderer& r);
    // The height step grew (MicroMesh::widen: every value divided, the same surface): records, coarse grids and the
    // pages' heights at once; the shading (off by the rounding only) follows tile by tile when the frames have room
    // (#184: a Draw stroke's first widen re-shaded every tile in one frame, 1-2 s on a 2.6M base).
    void resendHeights(const Mesh& mesh, MicroRenderer& r);
    // A sync: `dirty` base triangles whose heights changed, `moved` (bitset or empty) those whose base moved.
    // Updates their records and shading, frees the pages of tiles that went coarse, gives pages to the tiles the
    // last draw wanted finer than the coarse level and shades pages within the budget.
    void sync(Mesh& mesh, MicroRenderer& r, const std::vector<uint32_t>& dirty, const std::vector<uint64_t>& moved,
              bool stroking, bool viewMoving);
    // draw(): binds the pool and the page table and sets the shader's focus uniforms; remembers the levels drawn
    // (`levels` per cluster, -1 = not drawn) for the next sync.
    void bind(GLuint program, const std::vector<uint8_t>& visible, const std::vector<int8_t>& levels);
    static void unbind();
    size_t gpuBytes() const { return bytes_; }
    size_t pages() const { return pageCount_; }
    size_t pagesShaded() const { return shadedPages_; }
    // Work for the next frames: pages shading, pages the frame's budget left, tiles the last draw drew finer than their page.
    size_t pendingPages() const { return stalePages_ + pendingShade_.size() + unpaged_ + (levelsChanged_ ? 1 : 0); }
    // Base triangles whose coarse shading waits for a frame's budget (a stroke re-shades its tiles over several frames).
    size_t pendingCoarse() const { return liveTiles_ + queuedCoarse() + (sweepEnd_ - sweepNext_); }

    // Main-thread ms since the last takeSplit(), by part (the benchmark's focus_split_ms): coarse grids, records,
    // coarse shading, page heights, page shading, whole rebuilds (syncAll).
    enum Part { kCoarse, kRecords, kShadeCoarse, kPages, kShadePages, kSyncAll, kParts };
    void takeSplit(double* out) { for (int k = 0; k < kParts; ++k) out[k] += splitMs_[k], splitMs_[k] = 0; }

    bool cameraMoving = false; // set before sync: the camera moved since the last frame (the coarse shading queue drains slowly)
    // Set before sync: this frame shades every tile waiting, outside the budget (undo, redo, Move, a moved base at rest:
    // only a Clay-type stroke's own tiles catch up over frames; #184 0.13.10 showed undo's stale shading for seconds).
    bool shadeAll = false;
    size_t shadingOff(const Mesh& mesh, MicroRenderer& r); // (tests: points of the coarse shading and of the pages' that differ from ones made afresh)
    size_t poolBudgetBytes = size_t(384) << 20; // the pool's most (full grid + full shading: 6 bytes a point)

private:
    void buildCoarse(const Mesh& mesh, const MicroMesh& mm, const std::vector<uint32_t>& tris);
    void writeRecords(const MicroMesh& mm, MicroRenderer& r, std::vector<uint32_t>& slots, bool all);
    void shadeCoarse(const Mesh& mesh, MicroRenderer& r, const std::vector<uint32_t>& tris, bool all, bool ring = true);
    // More than a frame holds after an undo, a redo or a Move: MicroRenderer's live clusters (deferShading), for the coarse grids and the pages.
    bool tooMuchForAFrame(const MicroMesh& mm, const MicroRenderer& r) const;
    void defer(const Mesh& mesh, MicroRenderer& r);
    void shadeLive(const Mesh& mesh, MicroRenderer& r, double ms, size_t atLeast);
    void shadeSlots(const Mesh& mesh, MicroRenderer& r, std::vector<uint32_t>& seeds); // (the full shading of these base triangles' pages)
    void sendCorners(const Mesh& mesh, MicroRenderer& r, bool allLive); // (else this sync's changed triangles)
    bool growPool(uint32_t pages);
    void sendPages(const MicroMesh& mm, MicroRenderer& r, const std::vector<uint32_t>& slots);
    void shadePages(const Mesh& mesh, MicroRenderer& r, size_t budgetPoints);
    void trimScratch(size_t slice); // (after a big batch: staging and the coarse shader's scratch back to a few slices)
    void freePage(uint32_t slot);

    size_t unpaged_ = 0; // wanted pages beyond the last frame's upload budget
    bool levelsChanged_ = false; // a draw drew some cluster finer than the coarse level since the last sync
    double splitMs_[kParts] = {};
    uint32_t n_ = 1, samples_ = 3, coarseN_ = 1, coarseSamples_ = 3, shift_ = 0, record_ = 0, slots_ = 0;
    MicroMesh coarse_;               // the coarse level: every tile's coarse grid (shading only)
    MicroShader shader_;             // coarse shading
    // The pool
    GLuint poolDisp_ = 0, poolDispTex_ = 0, poolShade_ = 0, poolShadeTex_ = 0;
    TexelStore pageStore_;           // the page table (2D when the renderer's tables are: MicroRenderer::wide)
    uint32_t capacity_ = 0;          // pages the pool holds
    std::vector<uint32_t> page_;     // per slot: 0 = none, else page + 1 | shaded << 31 (the page table)
    std::vector<uint32_t> owner_;    // per page: its slot (~0 = free)
    std::vector<uint32_t> free_;
    std::vector<uint32_t> lastUse_;  // per page: the frame its tile was last drawn fine
    size_t pageCount_ = 0, shadedPages_ = 0;
    bool pageTableDirty_ = true;
    std::vector<uint32_t> pendingShade_; // slots whose page waits for its full shading
    uint32_t shadeCursor_ = 0;           // the next shadePages round starts at this slot (fair across frames)
    std::vector<int8_t> drawn_;          // per cluster: the level the last draw used (-1 = not drawn)
    uint32_t frame_ = 0;
    double shadeNsPerPoint_ = 0.0;
    // The coarse shading of changed tiles, within a time budget each frame (#184: a Clay stroke at micro level 4 spent
    // 20-380 ms of every frame re-shading the tiles under the brush, the same ones again each frame): queued once
    // (coarseQueued_), taken oldest first from coarseHead_, the rest follows on the next frames.
    std::vector<uint32_t> pendingCoarse_;
    std::vector<uint8_t> coarseQueued_;
    size_t coarseHead_ = 0;
    std::vector<uint64_t> liveBits_; // base triangles of live clusters whose coarse shading waits
    LivePrice livePrice_, livePagePrice_; // per tile; per grid point of a page (the queue's own: its few tiles at a time, each with its ring, cost more)
    size_t liveTiles_ = 0, stalePages_ = 0; // ... and the pages marked kStale
    size_t queuedCoarse() const { return pendingCoarse_.size() - coarseHead_; }
    // After resendHeights: every tile's coarse shading again, base triangles sweepNext_ .. sweepEnd_ still to go, at
    // the queue's rest budget once the queue is empty and no stroke runs (never all at once).
    uint32_t sweepNext_ = 0, sweepEnd_ = 0;
    double coarseNsPerTile_ = 0.0; // measured: a tile handed to shadeCoarse, its ring of neighbours included
    size_t bytes_ = 0;
    std::vector<int16_t> staging_;
    std::vector<uint32_t> shadeStaging_, written_;
    struct Uniforms {
        GLuint program = 0;
        GLint cn = -1, cSamples = -1, record = -1, shift = -1;
    } u_;
};

} // namespace sf
