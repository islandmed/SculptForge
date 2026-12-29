// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Micro-displacement levels: hundreds of millions of sculptable triangles without a mesh that size.
//
// Above the top subdivision level a Part can carry a micro level (Mesh::micro). The surface is then
//
//     micro point = S(t, i, j) + d(t, i, j) * N(t, i, j)
//
// for every base triangle t (the mesh itself: its current, highest subdivision level) and every point (i, j) of
// a regular grid of n = 2^level segments per base edge on it (n^2 micro triangles per base triangle):
//  - S is the base triangle's Phong-tessellated surface (Boubekeur & Alexa 2008, shape factor 3/4): the flat
//    point pulled towards the tangent planes of the three corners, which is smooth across base edges and needs
//    nothing but the base positions and normals;
//  - N is the interpolated base vertex normal (normalised);
//  - d is ONE scalar per grid point, stored as a 16-bit integer times `step` (world units).
// Micro triangles are never stored: positions are generated on the fly (brushes on the CPU, the renderer in its
// vertex shader). Memory is 2 bytes per grid point (+1 with a mask): 300 million micro triangles at level 4 on
// 1.2 million base triangles are about 360 MB, against roughly 30 GB as a plain mesh.
//
// Each base triangle keeps its whole grid, so the points on a base edge exist once per triangle beside it (and a
// corner once per triangle around it): about 20% extra at level 4 for grids that are contiguous per triangle (a
// brush, an undo tile and a GPU upload are one memcpy-able run each). After every edit the copies are made equal
// again ("stitching"), so the surface stays watertight. Positions on shared edges are computed from the base
// corners in ascending vertex-index order on the CPU and GPU alike, so both sides of an edge get bit-identical
// points even where the compiler fuses multiply-adds.
//
// Grid layout per triangle (corners c0, c1, c2 = triangle.x, .y, .z): point (i, j) with i, j >= 0, i + j <= n
// has barycentric weights ((n - i - j) / n, i / n, j / n); row j holds n + 1 - j points, so its index is
// j * (n + 1) - j * (j - 1) / 2 + i. Corner c0 = (0, 0), c1 = (n, 0), c2 = (0, n). Edge e runs from corner e to
// corner e + 1: e0 = (k, 0), e1 = (n - k, k), e2 = (0, n - k), k = 0..n.
//
// What a scalar displacement can't do: move points sideways. Brushes that slide the surface (Move's sideways
// part, Tendril, Nudge, VDM stamps with overhangs) work on real subdivision levels; on a micro level Pinch
// resamples the heights from where its pull would bring the surface (see microBrushSupport).
#pragma once

#include "core/Mesh.h"
#include "core/MicroStore.h"

#include <atomic>
#include <cstdint>
#include <functional>
#include <future>
#include <memory>
#include <mutex>
#include <span>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace sf {

// Front faces only for a grab (Move): the share of its weight a point keeps by how squarely its normal faces the camera
// (`facing` = -dot(normal, view), 1 = straight at it, 0 = edge on). None from the silhouette on, all from kGrabFrontFull
// in, smooth between: a hard cut left the surface just inside the silhouette moving at full weight beside surface that
// stayed, and the drag tore it into a seam (artist-qa 11-23).
constexpr float kGrabFrontFull = 0.6f, kGrabFrontReach = 0.75f; // (the reach: in brush radii)
inline float grabFrontWeight(float facing) {
    const float t = facing <= 0.0f ? 0.0f : facing >= kGrabFrontFull ? 1.0f : facing / kGrabFrontFull;
    return t * t * (3.0f - 2.0f * t);
}
// On a thin part (an ear) the facing flips within a few edges, so the facing alone still jumps from full to none between
// neighbours. Also: a vertex keeps only the share of its weight that its distance along the surface from the nearest vertex
// facing away allows (none at it, all from `reach` on, smooth between). `keep`: the share of each vertex of `region` (0 to 1).
void grabFrontField(const Mesh& mesh, std::span<const uint32_t> region, const glm::vec3& view, float reach, std::vector<float>& keep);

class BVH;
class CommandRegistry;
class MicroHistory;
class FocusDetail;
struct Document;
struct RayHit;
struct MicroTiles;
enum class BrushType;

struct MicroMesh {
    static constexpr int kMaxLevel = 7;       // 128 x 128 segments per base triangle (8,385 points)
    static constexpr float kPhong = 0.75f;    // Phong tessellation shape factor
    static constexpr uint32_t kNone = ~0u;

    int level = 0;            // n = 2^level segments per base edge
    uint32_t n = 1;
    uint32_t samples = 3;     // grid points per base triangle: (n + 1)(n + 2) / 2
    float step = 1e-6f;       // world units per integer unit of `disp`
    uint32_t baseTriangles = 0, baseVertices = 0;
    MicroStore disp;                // baseTriangles * samples (in memory or out of core: core/MicroStore.h)
    std::vector<uint8_t> mask;      // empty, or one per grid point (0 = free, 255 = masked)
    std::vector<uint16_t> triRange; // per base triangle: the largest |disp| (an upper bound; brushes find triangles with it)
    uint16_t rangeMax = 0;          // the largest triRange (an upper bound)
    float bulgeMax = 0.0f;          // the most S leaves a base triangle's plane (world units, an upper bound)
    float baseEdge = 0.0f;          // the base's average edge length

    // Base topology this level needs (derived, not saved; rebuilt when the base changes): per triangle edge the
    // neighbouring triangle (tri << 2 | its edge), or kNone on a boundary.
    std::vector<uint32_t> edgeNeighbor;

    // Picks and brushes find the base triangles a displaced surface may reach through the BVH, each node grown by the
    // largest displacement under it (not the level's largest everywhere: one tall stroke made every query on a
    // dense base visit millions of triangles). Derived, per BVH: microQueryTriangles / microRayTriangles keep it.
    struct Reach {
        std::mutex lock;
        const void* bvh = nullptr;
        uint64_t structure = 0;
        float step = 0.0f;
        std::vector<float> pad;     // per BVH node, world units (upper bounds: they only shrink on a full pass)
        std::vector<uint64_t> bits; // base triangles changed since (markDirty)
        bool all = true;            // everything (markAllDirty, a rescale, a new level)
        Reach() = default;
        Reach(const Reach&) {} // (a copy starts over: it may be checked against another BVH)
        Reach& operator=(const Reach&) {
            all = true, bvh = nullptr;
            return *this;
        }
    };
    mutable Reach reach;
    // Forge Ink: the level's stroke history (core/MicroHistory.h; null until a stroke is kept editable). A copy starts
    // without one (its strokes' undo steps belong to the original); mutableMicro hands it to the copy that goes on.
    struct Ink {
        std::shared_ptr<MicroHistory> history;
        Ink() = default;
        Ink(const Ink&) {}
        Ink& operator=(const Ink&) {
            history.reset();
            return *this;
        }
        Ink(Ink&&) = default;
        Ink& operator=(Ink&&) = default;
    } ink;

    // What changed since the renderer last looked: per base triangle a bit, or everything.
    std::vector<uint64_t> dirtyBits;
    bool allDirty = true;
    bool maskDirty = false; // the mask was added or removed (the renderer's shading changes everywhere)
    bool maskUndone = false; // undo or redo put back mask values: their patches are shaded at once, never drawn live (MicroRenderer)
    bool stroking = false;  // a stroke is running (TierConfig draft normals: the renderer shades less meanwhile)
    bool grabbing = false;  // the running stroke is a Move (MicroStroke::beginGrab): its shading shows on each frame, never budgeted
    bool shadeNow = false;  // an edit whose shading must show on the next frame in full (undo, redo, a Move's end; #184)
    bool strokeEnded = false; // a stroke ended since the renderer last looked: the base its last dabs moved is the stroke's (budgeted)
    bool rescaled = false;  // `step` grew and every value was rescaled (same surface: the renderer re-sends the values only)
    bool resendLater = false; // a stroke's widen took its frame's budget: the renderer re-sends on the next frame (App, #184)
    float widenMs = 0.0f;   // what the last widen took
    // Which heights and mask these are: a new number after every change, never one another level (or another copy of this one) has or had. Two levels
    // with the same number hold the same values, so whoever keeps something made from them compares this alone. A copy keeps it: it holds the same.
    uint64_t revision = newRevision();
    static uint64_t newRevision();
    void changed() { revision = newRevision(); }
    // Which level this is (new on Divide / load; kept by copies, which hold the same values): the renderer keeps
    // its GPU copy while the serial stays.
    uint64_t serial = 0;
    static uint64_t newSerial();
    // Focus Detail (core/FocusDetail.h, prototype): set when the level streams from a detail file. Tiles outside
    // the focus hold a coarse grid; brushes and undo make the tiles they change full first (ensureFull).
    std::shared_ptr<FocusDetail> focus;
    // Adaptive Detail tiles (core/MicroTiles.h, prototype, SF_MICRO_TILES=1): detail finer than this level's grid,
    // only where a brush put it. Null = none. Owned by this level (mutableMicro copies it with the level).
    std::shared_ptr<MicroTiles> tiles;

    size_t microTriangles() const { return size_t(baseTriangles) * n * n; }
    size_t microVertices() const; // unique grid points (shared edges and corners counted once)
    size_t bytes() const;
    bool hasMask() const { return !mask.empty(); }
    // One base triangle's grid (and mask: null without one). Code that reads whole tiles goes through these, so a tile
    // of its own size (variable-depth detail tiles, later) is read one way everywhere.
    uint32_t tileSamples(uint32_t) const { return samples; }
    const int16_t* tileDisp(uint32_t tri) const { return disp.data() + size_t(tri) * samples; }
    const uint8_t* tileMask(uint32_t tri) const { return hasMask() ? mask.data() + size_t(tri) * samples : nullptr; }
    float rangeWorld() const { return 32767.0f * step; } // the largest |d| `step` can hold

    static uint32_t index(uint32_t i, uint32_t j, uint32_t n) { return j * (n + 1) - j * (j - 1) / 2 + i; }
    // The grid point of edge e at k (from corner e towards corner e + 1).
    static void edgePoint(int e, uint32_t k, uint32_t n, uint32_t& i, uint32_t& j) {
        if (e == 0) i = k, j = 0;
        else if (e == 1) i = n - k, j = k;
        else i = 0, j = n - k;
    }
    void markDirty(uint32_t tri) {
        dirtyBits[tri >> 6] |= uint64_t(1) << (tri & 63);
        if (!reach.bits.empty()) reach.bits[tri >> 6] |= uint64_t(1) << (tri & 63);
    }
    // Grows `step` (by powers of two, at least 4x) until +/-`need` world units fit, rescaling every value (each
    // loses its lowest bits). Returns the divisor applied (1 = it fitted already).
    int widen(float need);
    void markAllDirty() { allDirty = true, reach.all = true; }
    void clearDirty();
    // Builds edgeNeighbor for `base` (if it doesn't fit already).
    void ensureTopology(const Mesh& base);
};

// --- The two-tier engine's vocabulary ---
// BaseCage: the coarse surface the brushes for big forms (Move, transforms) deform: the Part's mesh, its highest
// subdivision level. Its polygons are triangles (a quad of the cage is a triangle pair, one patch each).
using BaseCage = Mesh;
// MicroPatch: one base triangle's regular grid of scalar heights (n + 1)(n + 2) / 2, implicit topology (no index
// buffer anywhere), heights 16-bit in memory and packed to their range (0-16 bits) on disk and in undo steps.
struct MicroPatch {
    uint32_t id = 0;   // the base triangle
    uint32_t n = 0;    // segments per edge
    int16_t* heights = nullptr;
    uint8_t* mask = nullptr; // null without a mask
    size_t points() const { return size_t(n + 1) * (n + 2) / 2; }
};
MicroPatch microPatch(Mesh& m, uint32_t id); // (to write into: counts as a change; call MicroMesh::changed after writing later on)
// PatchPageTable: which patches are resident. In memory every patch is; out of core (MicroStore::mapped) a patch
// is resident when its pages are, cold ones live in the sparse file (untouched = a hole) and come back on touch;
// the operating system's page cache keeps the LRU order and trim() enforces TierConfig::residentCacheCapMB.
class PatchPageTable {
public:
    explicit PatchPageTable(MicroMesh& mm) : mm_(mm) {}
    bool resident(uint32_t patch) const;
    size_t residentPatches() const;
    size_t residentBytes() const { return mm_.disp.residentBytes(); }
    size_t trim(size_t maxBytes) { return mm_.disp.trim(maxBytes); }

private:
    MicroMesh& mm_;
};

// The base triangle's corners and normals, sorted by vertex index, for evaluating its grid points.
struct MicroTriangle {
    glm::vec3 p[3], nrm[3]; // in vertex-index order
    uint8_t slot[3];        // which corner (0..2 of the triangle) each is
    float invN = 1.0f;
    uint32_t n = 1;
    void set(const Mesh& base, uint32_t tri, uint32_t n);
    // The reference surface S and direction N at grid point (i, j).
    void eval(uint32_t i, uint32_t j, glm::vec3& surface, glm::vec3& normal) const;
    // ... and at barycentric weights of corners 0..2 (sum 1).
    void evalWeights(const float w[3], glm::vec3& surface, glm::vec3& normal) const;
    // The flat point (no Phong) at grid point (i, j): what displacement maps are measured from.
    glm::vec3 flat(uint32_t i, uint32_t j) const;
};

// --- Queries ---
inline bool hasMicro(const Mesh& m) { return m.micro != nullptr; }
int microLevel(const Mesh& m); // 0 = none
size_t microTriangleCount(const Mesh& m);
size_t microBytes(const Mesh& m);
// "Micro 4 (300.0M)" or "".
std::string microText(const Mesh& m);
// True when the micro level still fits the mesh (base triangle and vertex counts).
bool microMatches(const Mesh& m);
// The micro level to change in place: copied first when another Mesh (an undo snapshot, a copy) shares it.
MicroMesh& mutableMicro(Mesh& m);
// The most micro triangles this computer is allowed to make (RAM: about 4 bytes a grid point with the GPU's share).
size_t microMaxTriangles();
// The level that brings the mesh closest to `targetTriangles` micro triangles (1..kMaxLevel).
int microLevelFor(const Mesh& m, size_t targetTriangles);

// Where base point v is shown: moved along its normal by the height at its corner of the grid. (What a brush that moves the base measures from.)
// `normal`: that normal, unit length.
glm::vec3 microShownCorner(const Mesh& m, uint32_t v, glm::vec3* normal = nullptr);
// The micro surface point at grid point (i, j) of base triangle t (reads the stored displacement).
glm::vec3 microPoint(const Mesh& m, uint32_t tri, uint32_t i, uint32_t j);
// What the renderer draws at grid point (i, j) of `level` on base triangle t (render/MicroRenderer.cpp posAt; the
// same operations in the same order): at or below the stored level a stored point; above it (close-ups past the
// stored resolution, TierBudgets::microDrawAbove) the linear mix of the three displaced stored corners of the micro
// triangle holding it, pulled towards the corners' tangent planes (`shading`: the renderer's shading grid, the
// stored normals; null = no pull, the flat micro triangle). Corner terms in one order on both sides of a shared
// base edge: bit-identical seams. `pageLevel` >= 0 (Adaptive Detail tiles drawn, render/MicroTilePages.h): plus the
// tiles' delta page (MicroTiles::pageValue at that level, the drawn point's index shifted up to it) along the base's
// Phong normal at the page point's weights; nothing where the page is 0 (the same bits as without tiles).
glm::vec3 microDrawPoint(const Mesh& m, uint32_t tri, int level, uint32_t i, uint32_t j, const uint32_t* shading = nullptr,
                         int pageLevel = -1);
// The light of Adaptive Detail tiles (render/MicroTilePages.h): per point of `tri`'s delta page (`m` segments,
// `values` = MicroTiles::pageValues), the delta's slope along the page's i and j directions, in units of step per
// page cell (`out`: 2 floats per point). Central differences inside, one-sided at the border; a shared edge or corner
// takes the average of the surface gradient over the triangles that share it (0 where one of them has no tiles), so
// both sides light alike.
void microTileSlopes(const Mesh& m, uint32_t tri, uint32_t pageSegments, const int16_t* values, float* out);
// The normal in a shading grid value (encodeShade's octahedral bytes, as the shaders decode it).
glm::vec3 decodeShadeNormal(uint32_t v);
// The shading of the grid point at base vertex v, summed over every triangle around it as MicroShader does, for the renderer's live
// shading (a big undo's patches that wait): the normal's octahedral bytes, then 32768 + 127 times the signed square root of how far the
// heights beside it lie above it, in steps.
uint32_t microCornerShade(const Mesh& m, const MicroMesh& mm, uint32_t v);
// The micro surface at barycentric weights of base triangle t (displacement interpolated on the micro triangle
// holding the point), with its geometric normal. `height`: of a grid point (i, j) of that triangle, where it isn't the level's own.
glm::vec3 microPointAt(const Mesh& m, uint32_t tri, const float w[3], glm::vec3* normal = nullptr, const std::function<float(uint32_t i, uint32_t j)>& height = {});
// Where microRaycast puts a ray that meets the base but none of the heights: the micro point under the base's hit.
glm::vec3 microUnderBase(const Mesh& m, const RayHit& base, glm::vec3* normal = nullptr, const std::function<float(uint32_t i, uint32_t j)>& height = {});

// --- Operations (no undo; see the commands) ---
// Adds a micro level of `level` (1..kMaxLevel) to the mesh: its current level must be the highest (or it has no
// subdivision levels). The surface starts as S (smooth, d = 0).
// `outOfCore`: 1 = keep the displacements in a memory-mapped file (core/MicroStore.h), 0 = in memory, -1 = decide
// (out of core when they'd take more than a quarter of this computer's memory, or SF_MICRO_OUT_OF_CORE=1).
bool microDivide(Mesh& m, int level, std::string& error, int outOfCore = -1);
// The -1 rule of microDivide for `points` grid points.
bool microWantsOutOfCore(size_t points);
// Removes the micro level.
void microDelete(Mesh& m);
// Gives a loaded mesh (with normals) a micro level from saved data: `disp` holds baseTriangles * samples values
// (`mask` that many or none). Works out the derived data (ranges, bulge, edge neighbours).
bool microAttach(Mesh& m, int level, float step, MicroStore disp, std::vector<uint8_t> mask, std::string& error);
// A regular mesh of the micro surface at micro level `level` (<= the micro level): shared points welded, the base
// triangles' UVs, face groups and hidden flags carried to their micro triangles, mask from the micro mask. Fails
// when it would exceed `maxTriangles` (0 = what subdivision Divide allows on this computer).
bool microBakeMesh(const Mesh& m, int level, Mesh& out, std::string& error, size_t maxTriangles = 0);
// Displacement maps over the base UVs (needs UVs): `vector` = object-space offset of the micro surface from the
// flat base triangles (RGB), else the height along the interpolated normal from the flat base triangles.
// `format` "exr" (32-bit float, world units) or "png" (16-bit; scalar: 32768 = 0 and +/-`scaleOut` at white /
// black; vector: each channel likewise). Writes `path`.
bool microExportDisplacement(const Mesh& m, const std::string& path, int size, bool vector, const std::string& format,
                             float& scaleOut, std::string& error);
// How far a height can stand from the base anywhere under this node of `bvh`, for whoever walks the tree itself: ready() once before, while nothing changes the level.
void microNodeRoomReady(const Mesh& m, const BVH& bvh);
// A streamed level: the tiles these balls (middle, radius) reach are there in full afterwards, unedited. No streamed level: nothing.
void microFullNear(Mesh& m, const BVH& bvh, std::span<const glm::vec4> balls);
float microNodeRoom(const Mesh& m, const BVH& bvh, uint32_t node);

// Adds procedural detail (value noise of `frequency` cycles per unit, `amplitude` world units) over the whole
// micro surface, for demos and benchmarks.
void microNoise(Mesh& m, float amplitude, float frequency, uint32_t seed = 1);

// Ray against the micro surface: the base triangle hit (BVH) and its neighbourhood within the displacement range,
// at full micro resolution. hit.triangle is the base triangle; hit.position / normal are on the micro surface.
// `without`: triangles (ascending) whose heights are looked through; then only a height on the ray counts, not the point under the base.
bool microRaycast(const Mesh& m, const BVH& bvh, const glm::vec3& origin, const glm::vec3& dir, RayHit& hit, bool frontOnly = false, std::span<const uint32_t> without = {});
// After the base moved under a micro level (brushes on the base: Sculptor::microBaseDab, Move): its bulge bound
// raised to what the base's triangles now need.
void microRaiseBulge(Mesh& m);
// The base triangles whose displaced surface may come within `radius` of `center` (each BVH node grown by the
// largest displacement and bulge under it, MicroMesh::Reach), for the caller's exact test per triangle.
void microQueryTriangles(const Mesh& m, const BVH& bvh, const glm::vec3& center, float radius, std::vector<uint32_t>& out);
// True when any grid point (or base corner) within `radius` of `center`, and the two base edges around it, is masked at all:
// the base cage can't hold a mask finer than its triangles, so the Kelvinlets leave a masked micro level alone there.
bool microMaskNear(const Mesh& m, const BVH& bvh, const glm::vec3& center, float radius);
// ... and those whose displaced surface the ray may cross.
void microRayTriangles(const Mesh& m, const BVH& bvh, const glm::vec3& origin, const glm::vec3& dir, std::vector<uint32_t>& out);
// bvh.raycast, or microRaycast on a mesh with a micro level: what brushes and the cursor pick. frontOnly (Backface culling, #68): the first face that looks at the
// eye, on a micro level by the micro faces themselves.
bool surfaceRaycast(const Mesh& m, const BVH& bvh, const glm::vec3& origin, const glm::vec3& dir, RayHit& hit, bool frontOnly = false);

// --- Shading for the renderer: per grid point an octahedral normal (2 x 8 bits), curvature (8 bits,
// sign(c) sqrt|c| like the mesh shader's) and mask (8 bits), packed little-endian in a uint32. ---
class MicroShader {
public:
    // Recomputes what changes when base triangles `dirty` changed (all of them when `all`): the shading of those
    // and of every base triangle sharing a vertex with one (whose shared edges and corners average with them).
    // out(tri) gives where that triangle's `samples` values go (each written whole). `written` lists them.
    // `prepare`, if given, sees the triangles about to be written (before any out() call), once per batch.
    // `grow` false: the dirty triangles alone are written (exact: their neighbours' edge sums are read, not written);
    // the neighbours whose shared points changed (those sharing a vertex) go to `outer`, to write later.
    using Prepare = std::function<void(std::span<const uint32_t> tris)>;
    void shade(const Mesh& m, std::span<const uint32_t> dirty, bool all, std::vector<uint32_t>& written,
               const std::function<uint32_t*(uint32_t tri)>& out, const Prepare& prepare = {}, bool grow = true,
               std::vector<uint32_t>* outer = nullptr);
    // shade() for another level of the same base: `level` instead of base.micro (Focus Detail's coarse grids,
    // render/MicroFocus.h). It needs the base's edge neighbours (edgeNeighbor).
    void shadeLevel(const Mesh& base, const MicroMesh& level, std::span<const uint32_t> dirty, bool all,
                    std::vector<uint32_t>& written, const std::function<uint32_t*(uint32_t tri)>& out, bool grow = true,
                    const Prepare& prepare = {});
    // Gives back scratch over `maxBytes` (it grows to the largest set ever shaded: a whole-queue Undo on a streamed
    // 2.6M base kept ~1 GB of edge sums).
    void trimScratch(size_t maxBytes);

private:
    const MicroMesh* level_ = nullptr; // (shadeLevel)
    // shade() for the triangles `seeds` (grown by the triangles sharing a vertex when `grow`); appends to `written`.
    void shadeSet(const Mesh& m, std::span<const uint32_t> seeds, bool grow, std::vector<uint32_t>& written,
                  const std::function<uint32_t*(uint32_t tri)>& out, const Prepare& prepare, std::vector<uint32_t>* outer = nullptr);
    std::vector<uint32_t> seed_, grown_;
    std::vector<uint32_t> stamp_, slot_; // per base triangle: in a set of this call (stamp), its partials (slot)
    std::vector<uint32_t> vstamp_;       // per base vertex
    uint32_t epoch_ = 0;
    std::vector<uint32_t> ring_, ring2_;
    std::vector<float> partial_;         // per slot: 3n edge points x 6 floats
};

// --- Brushes (driven by Sculptor, which calls these when the mesh has a micro level) ---

// Whether a brush works on micro levels: 2 = as on a mesh, 1 = approximated (Pinch, Crease and Sharp Crease
// resample the heights from where their pull would bring the surface; Move moves along the normal), 0 = not at all.
int microBrushSupport(BrushType type);

struct BrushAlpha;
struct MicroUndo;
class MicroStroke {
public:
    void begin(Mesh& m);
    // One dab (one mirror) of a displacement brush, or the mask brush (`maskBrush`: raises the mask to 1, or
    // lowers it with invert). `alpha` (null/empty = round) shapes a displacement dab as on a mesh, its top edge
    // toward `alphaUp` (#92).
    void dab(Mesh& m, const BVH& bvh, BrushType type, const glm::vec3& center, const glm::vec3& viewDir, float radius,
             float strength, bool invert, float focal, const glm::vec3& alphaUp, bool maskBrush, float maskStrength,
             const BrushAlpha* alpha = nullptr, const std::function<float(const glm::vec3&)>& texture = {},
             const glm::vec3& strokeDir = glm::vec3(0.0f), float pxPerUnit = 0.0f);
    // (texture: a brush recipe's surface pattern, 0..1 at a surface point, times the tip; #120. strokeDir: where the
    // stroke is heading, for Sharp Crease's pull across it; 0 = none. pxPerUnit: screen pixels per world unit at the
    // dab, for Adaptive Detail tiles' depth (core/MicroTiles.h); 0 = unknown, the radius alone decides)
    // A whole stroke at once, the way dab() would have left it dab by dab: each grid point takes all the dabs that reach it in order, along its base
    // normal, and is rounded once. The dabs' centres lie on the surface as the stroke found it; each is where its ray (viewDir) meets what the dabs before it leave. The stroke's only change
    // (undo as after dabs). False, and nothing done: not a brush for this (layTakes), Adaptive Detail tiles, the stroke has dabs already, or a dab that went more than a radius past where all of them were to lie. Then the
    // caller lays the dabs one by one (app/MicroLay.h).
    struct LayDab {
        glm::vec3 center{0.0f}, viewDir{0.0f, 0.0f, -1.0f};
        float radius = 0.0f, strength = 0.0f, focal = 0.0f;
        float share = 1.0f; // of a whole dab
        bool invert = false;
    };
    static bool layTakes(BrushType type);
    // Asks the surface as the dabs before the one in hand leave it: the first face along the ray (frontOnly: that looks at the eye). As surfaceRaycast.
    using LayCast = std::function<bool(const glm::vec3& origin, const glm::vec3& dir, bool frontOnly, RayHit& hit)>;
    // Called once for each dab, in order, when its turn comes: where the pen puts it by then and how large (pickDabAgain, with the stroke's own smoother).
    // `dabs` then only say where to look. False: the pen is off the model there, no dab. Dab 0 again: from the start, all of them (the smoother too); nothing was written.
    using LayPlace = std::function<bool(size_t k, const LayCast& cast, LayDab& dab)>;
    bool lay(Mesh& m, const BVH& bvh, BrushType type, std::span<const LayDab> dabs, const LayPlace& place = {});
    double layFindMs = 0, layCoverMs = 0, laySaveMs = 0, layPlaneMs = 0, layAskMs = 0 /* of the planes: where the pen touches */, layPointsMs = 0, layStitchMs = 0; // the last lay()'s parts
    size_t layLeaveAt = ~size_t(0); // (tests: this dab counts as fallen outside what was looked for, each time)
    struct LayRay { // (tests: every ray asked for a dab's place, and what answered: the stroke's own triangles, the rest, the point under the base, nothing)
        size_t dab;
        glm::vec3 from, way;
        bool front;
        float t;
        uint32_t triangle;
        const char* by;
    };
    std::vector<LayRay>* layRays = nullptr;
    struct LayProof { // (tests: at every dab its rays, and some that skim an outline, against every face the triangles found have as the dabs before left them)
        size_t dabs = 0, rays = 0, skim = 0, met = 0, differ = 0;
        float worst = 0.0f; // in base edges; a ray only one of the two meets counts 1e9
    };
    LayProof* layProof = nullptr;
    static inline float tryPlaneOff = 0.0f; // (tests only) lay()'s planes set off along their normals by this much: a fault made on purpose
    int layLooks = 0; // how often it looked for triangles: once, and once more round each dab that went past those
    float layEnough = 2000.0f; // grid points under the smallest dab that steady its plane, at least (where the level has them)
    std::vector<LayDab> layPlaced; // its dabs where they touched, each after the ones before it (as many as it got; radius 0: none)
    // Move: captures the points within the dab (with each mirror's signs), then moves them along their normals.
    // Widens now when the range is within two of the last dab's additions of full (App: at the start of a frame's
    // dabs, so the widen's frame holds nothing else, #184). True when it widened.
    bool widenAhead(MicroMesh& mm);
    // `frontOnly`: grid points whose surface normal faces away from `view` (into the scene) keep weight 0 and those near the
    // silhouette fade in (grabFrontWeight, Front faces only).
    void beginGrab(Mesh& m, const BVH& bvh, const glm::vec3& center, float radius, float focal, const glm::mat3& mirror,
                   const glm::vec3& view = glm::vec3(0.0f, 0.0f, -1.0f), bool frontOnly = false);
    void grab(Mesh& m, const glm::vec3& delta);
    // Puts every grid point the stroke changed back (the stroke stays open).
    void restore(Mesh& m);
    // The stroke's undo step (null when nothing changed).
    std::unique_ptr<MicroUndo> end(Mesh& m);
    bool active() const { return active_; }
    // Scale-adaptive brushing: a dab is evaluated on grid points about radius / kBrushSamples apart (a power-of-two
    // stride of the micro grid) and interpolated in between, so its evaluation cost doesn't grow with the micro
    // level. Off: every grid point (tests compare).
    static constexpr int kBrushSamples = 48;
    // The brush plane samples coarser than every second grid point only while the brush still covers this many
    // (tests set it huge: every second point).
    float planeSamples = 7000.0f;
    bool adaptive = true;
    uint32_t tryStride = 0; // (tests: dab() works on points this far apart; 0: as its radius says)
    // Contact facing (DabParams::contactFacing) for the next dabs: the hint (the picked normal, unit length; zero = off). A dab
    // finds the contact normal from it on the micro surface under the cursor and weighs each point by its own micro
    // surface normal against that (facingWeight), and by the falloff along the base surface (a slot in the base: the
    // far wall fades by the long way round). Adaptive Detail tiles weigh by the base normal there (their points' own
    // normals are the root grid's plus deltas finer than any fold the brush meets).
    glm::vec3 facingNormal{0.0f};
    float facingAngle = 180.0f;
    uint32_t lastStride = 1; // the stride the last dab used
    // lay()'s work. Left: a dab went too far past where all of them were to lie, nothing is written.
    enum class Laid { Done, Left, Not };
    Laid layWithin(Mesh& m, const BVH& bvh, BrushType type, std::span<const LayDab> dabs, const LayPlace& place);
    uint32_t lastPlaneStride = 1; // ... and its brush plane
    // Timings of the last dabs (ms): finding the triangles + saving undo tiles, the kernel, stitching.
    double findMs = 0, kernelMs = 0, stitchMs = 0;
    uint64_t points = 0; // grid points visited
    // Forge Ink (core/MicroHistory.h): end() also hashes each changed tile as the stroke found it and left it
    // (microTileHash), in the order of the undo step's tiles.
    bool hashTiles = false;
    std::vector<uint64_t> tilePre, tilePost;
    // Adaptive Detail tiles (core/MicroTiles.h): the depth the last dab wrote at (0 = the root grid) and the tiles it wrote.
    int lastDepth = 0;
    size_t lastTiles = 0;

private:
    // Adaptive Detail tiles of this stroke: those born in it (undo frees them) and the deltas of those it changed
    // that existed before (first touch), by key.
    std::vector<uint64_t> bornKeys_;
    uint32_t strokeStamp_ = 0; // MicroTiles::useStamp when the stroke began (its tiles are the ones used since)
    std::unordered_set<uint64_t> bornSet_; // (the same keys: a later dab of the stroke finds them, not an old tile)
    std::unordered_map<uint64_t, std::vector<int16_t>> oldTiles_;
    // The dab's write at `depth` > 0 (true: written to tiles, the root untouched; false: not a tile brush, write the root).
    void endTiles(MicroUndo& u, const MicroTiles& tiles);
    bool dabTiles(Mesh& m, BrushType type, const glm::vec3& center, float r, float strength, bool invert, float focal,
                  const glm::vec3& areaNormal, const glm::vec3& areaCenter, const glm::vec3& right, const glm::vec3& up,
                  const BrushAlpha* alpha, const std::function<float(const glm::vec3&)>& texture, int depth,
                  const std::function<float(uint32_t, const float*, const glm::vec3&, float)>& facing = {});
    std::vector<uint8_t> changed_;        // per candidate of the last dab: the kernel changed its grid
    std::vector<int16_t> snap_;           // Pinch, Crease, Sharp Crease: the grids of this dab's triangles as it found them
    std::vector<uint32_t> snapOf_;        // per base triangle: its grid in snap_ + 1 (0 = none)
    std::vector<uint32_t> stitchStamp_;   // per base triangle: dabEpoch_ when the stitch changed a point of it
    void touch(MicroMesh& mm, std::span<const uint32_t> tris);
    void widen(MicroMesh& mm, float need); // MicroMesh::widen, keeping this stroke's saved tiles in step
    // `changed` (per entry of tris, or null: all): the triangles the kernel wrote; only they and those the stitch
    // changed are marked dirty (the renderer re-sends, re-bounds and re-shades what's marked).
    void stitch(const Mesh& m, MicroMesh& mm, std::span<const uint32_t> tris, const uint8_t* changed = nullptr);
    bool active_ = false;
    float strokeStep_ = 0.0f;
    float lastAdd_ = 0.0f; // what the last dab could add to the range (widenAhead)
    std::vector<uint32_t> tileOf_;        // per base triangle: its undo tile + 1 (0 = not yet touched)
    std::vector<uint32_t> tiles_;         // the touched base triangles, in order
    std::vector<int16_t> oldDisp_;        // tiles_.size() * samples
    std::vector<uint8_t> oldMask_;        // likewise, while the mask exists
    bool maskAdded_ = false;              // the stroke allocated the mask
    std::vector<uint32_t> cand_;          // this dab's base triangles
    std::vector<uint32_t> dabStamp_;      // per base triangle: == dabEpoch_ when in cand_
    uint32_t dabEpoch_ = 0;
    std::vector<uint32_t> vertStamp_;
    std::vector<uint32_t> corners_;
    float baseEdge_ = 0.0f; // the base's average edge length
    // Contact facing: the base vertices' distance along the base surface from the dab's centre (keepConnected's flood:
    // a slot in the base fades by the long way round), valid where floodStamp_ == floodReached_.
    std::vector<uint32_t> floodVerts_, floodStamp_, floodQueue_;
    std::vector<float> floodDist_, floodSurface_;
    uint32_t floodEpoch_ = 0, floodReached_ = 0, floodClosed_ = 0; // (markClosedPieces' stamps, the last dab's)
    std::vector<uint32_t> floodWide_;
    // Move: per mirror its triangles and, per triangle, weight and direction of its coarse grid points.
    struct GrabMirror {
        glm::mat3 mirror{1.0f};
        uint32_t stride = 1, firstTri = 0, tris = 0;
    };
    std::vector<GrabMirror> grabMirrors_;
    std::vector<uint32_t> grabTris_;
    std::vector<float> grabWeight_;
    std::vector<glm::vec3> grabNormal_;
    glm::vec3 grabTotal_{0.0f}; // the drag so far (grab: each event writes the change of the whole drag, rounded once)
};

// One micro step: the old grid points of the base triangles a stroke touched (in units of `step`), or a whole
// micro level swapped in or out (Divide to micro, Delete micro: `whole`, with `swapWhole`).
//
// Strokes keep a journal (`journal`): the touched tiles sorted by a Morton code of their centre (`keys`, so the
// journal of a region is contiguous and can be looked up), each as the stroke's change (new - old, stored as the
// difference to the point before it in its row, or below it for a row's first) packed with the tile codec (core/MicroStore.h): untouched points cost nothing, a smooth change a few bits
// per point, so a typical stroke's step is tens of KB instead of 2 bytes per point. `applied`: the change is in
// the mesh (undo subtracts it, redo adds it back).
struct MicroUndo {
    float step = 0.0f;
    uint32_t samples = 0;
    std::vector<uint32_t> tris;
    std::vector<int16_t> disp;       // whole-tile old values (no journal)
    bool journal = false;
    bool applied = true;
    std::vector<uint64_t> keys;      // journal: Morton code of each tile's centre, ascending
    std::vector<uint8_t> packed;     // journal: the tiles' changes (each point less its predecessor), packed
    std::vector<int16_t> firsts;     // journal: each tile's first change
    std::vector<uint8_t> mask;
    bool maskAdded = false; // the step allocated the mask: undo frees it again (redo brings it back)
    // Adaptive Detail tiles (core/MicroTiles.h) the stroke changed: each tile's change as a journal (as above, 153
    // points), `tileBorn`: 1 = the tile did not exist before the stroke (undo frees it, redo makes it again).
    std::vector<uint64_t> tileKeys;
    std::vector<uint8_t> tileBorn;
    std::vector<int16_t> tileFirsts;
    std::vector<uint8_t> tilePacked;
    bool tilesApplied = true; // (as `applied`, for the tiles' journal)
    bool swapWhole = false;
    std::shared_ptr<MicroMesh> whole;
    // A stroke's journal still being packed on a background thread (MicroStroke::end: #184, ~0.5-1 s of the release
    // frame on a few million tiles). `tris` and `keys` are final already; settle() waits for the rest and takes it
    // (swapWith does, so an undo pressed at once is still exact).
    struct Pack;
    std::shared_ptr<Pack> pending;
    void settle();
    void swapWith(Mesh& m);
    size_t bytes() const; // (while packing: the unpacked size, an upper bound)
};

// MicroUndo::pending: what the background packing hands over (MicroUndo::settle).
struct MicroUndo::Pack {
    std::shared_future<void> done;
    std::atomic<bool> hurry{false}; // (someone waits: no more pauses for strokes)
    ~Pack() {
        hurry = true;
        if (done.valid()) done.wait(); // (the work writes into this: never freed under it)
    }
    bool journal = false;
    std::vector<uint8_t> packed;
    std::vector<int16_t> firsts, disp;
    size_t rawBytes = 0; // the unpacked change (bytes() meanwhile)
};

// --- Undoable document operations ---
bool microDivideUndoable(Document& doc, int level, std::string& message);
bool microDeleteUndoable(Document& doc, std::string& message);
// An undo step holding every grid tile (whole-surface edits: micro_noise, noise_apply).
std::unique_ptr<MicroUndo> microCaptureAll(const Mesh& m);

// micro_divide, micro_delete, micro_info, micro_bake, micro_export_displacement, micro_noise.
void registerMicroCommands(CommandRegistry& registry);

} // namespace sf
