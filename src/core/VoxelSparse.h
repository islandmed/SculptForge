// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The voxel remesh's grid steps above resolution 512 (core/VoxelSparse.cpp), shared helpers with core/Voxel.cpp.
#pragma once

#include "core/SurfaceQuery.h"
#include "core/Voxel.h"

#include <functional>

namespace sf {

// Closest point to `p` on triangle abc.
glm::vec3 closestOnTriangle(const glm::vec3& p, const glm::vec3& a, const glm::vec3& b, const glm::vec3& c);

// Whether voxelRemesh sharpens creases (setVoxelCreaseSnap), and the pass itself (Voxel.cpp snapCreases) on a surface
// made from a grid laid out at `origin`, `cell`, `dims`, with each sample's nearest source triangle (-1: none). Returns
// whether the triangles changed (rebuild the topology).
// `report`: the crease vertices the pass found, how many of them it couldn't bring onto the source (a crease finer
// than the voxels), and those creases' typical width (scene units).
// The least |distance| (in cells) a sample gets: one exactly on the source (the tip line of a crease on a sample plane, Resolution 2048 of
// gh#240) is inside or outside by the sign pass, but +0 reads as outside to the surface nets, which made zero-thickness membranes along it.
constexpr float kOnSurface = 1e-3f;
// Keep thin parts: a sample the sign test put outside, within kThinReach cells of the source, whose distance to the source plus
// the depth of its deepest inside neighbour (26 around it) is under kThinSpan cells sits on or beside a part about a cell thick or
// less (a needle, a horn tip, a blade edge): on a thick surface that sum is the neighbour's offset along the surface normal, at
// least a cell. It is turned inside, kThinReach - its distance deep, so the part comes out at least about a cell across.
constexpr float kThinReach = 0.75f, kThinSpan = 0.85f;
// On a remesh result Keep Thin Parts acts only beside stretched triangles, one edge over this many cells (a spike pulled
// since). The rest already had its turn: thickening it again, pass after pass, creeps and ends in self-intersections.
constexpr float kThinStretched = 2.0f;
inline bool hasEdgeOver(const Mesh& m, size_t t, float length) {
    const glm::uvec3 v = m.triangles[t];
    const glm::vec3 a = m.positions[v.x], b = m.positions[v.y], c = m.positions[v.z];
    return glm::distance(a, b) > length || glm::distance(b, c) > length || glm::distance(c, a) > length;
}

struct CreaseReport {
    size_t creases = 0, fine = 0;
    float fineWidth = 0.0f;
    size_t splitCells = 0;   // (surface-nets cells whose surface is more than one piece: two walls touching)
    size_t sealedOpened = 0; // (samples of a crease the wall closing had sealed that the sign test turned outside again)
    size_t thinKept = 0;     // (samples of a thin part turned inside: Keep thin parts)
};
// Which side of triangle `t` the point `p` is on, by the triangle's own plane at the point on it nearest to `p`: > 0 outside
// (the side its normal points to), < 0 inside.
float sideOfTriangle(const Mesh& mesh, uint32_t t, const glm::vec3& p);
// Parts merged while their shells overlap (a shoulder pushed into a chest, a nudged duplicate) are several closed shells in one
// mesh. The nearest triangle's side only says which side of ITS shell a sample is on: a sample just outside one shell can be
// inside another, and where the other shell's surface is within a few cells the buried-surface probe (the sign pass) misses it,
// so the sample came out outside: pits and pepper along the crossing. This finds those samples: the shells (connected pieces)
// (closed ones) whose boxes overlap another's are marked, and for a sample whose nearest triangle is on one of them a short ray out along
// that triangle's normal says whether it leaves a shell it is inside (a back face met with no front face of the same shell
// before it). Nothing is built, and every query is false, for a mesh whose pieces don't overlap (the usual one Part).
class ShellOverlap {
public:
    void build(const Mesh& mesh);
    bool active() const { return !piece_.empty(); }
    // `p` is outside triangle `t`'s shell (side > 0), `n` that triangle's unit normal, `reach` how far to look (world units).
    bool insideAnotherShell(const glm::vec3& p, const glm::vec3& n, uint32_t t, float reach) const;
    // Per triangle (empty when inactive): 1 when all of it lies inside another shell, tested at points over it lifted a tenth of a `cell`
    // off the surface along its normal (so near-coincident surfaces, a duplicate nudged less than that, both stay). Those triangles
    // aren't part of the union's surface.
    std::vector<uint8_t> buriedTriangles(const Mesh& mesh, float cell, float reach) const;

private:
    bool inside(const glm::vec3& p, const glm::vec3& n, uint32_t skipTriangle, uint32_t skipPiece, float reach) const;
    TriangleBVH bvh_;
    std::vector<uint32_t> piece_;      // per triangle: its connected piece (empty: no piece's box overlaps another's)
    std::vector<uint8_t> overlapped_;  // per piece: it is closed and its box overlaps another closed piece's
    std::vector<uint8_t> live_;        // per piece: closed (a shell; an open patch has no inside, its hits are ignored)
};
// A scan's flipped patches (triangles facing into the solid with the outside right behind them) turned around, so the sign
// test reads their side the right way; without it the surface there follows the voxels (stair steps, Fenix 0.15.4).
// `solidAt` (grid sample, any): 1 solid, 0 outside, -1 off the grid. Fills `oriented` (positions and triangles) and returns
// true only when a triangle was turned.
bool orientBySolid(const Mesh& mesh, const glm::vec3& origin, float cell, const std::function<int(const glm::ivec3&)>& solidAt,
                   Mesh& oriented);
bool voxelCreaseSnap();
bool snapVoxelCreases(Mesh& m, const Mesh& source, const glm::vec3& origin, float cell, const glm::ivec3& dims,
                      const std::function<int32_t(const glm::ivec3&)>& nearestAt, CreaseReport* report = nullptr);

// The surface voxelRemesh builds from `mesh` (closed, or capped) at `resolution`: the same shell, gap closing, outside
// flood, narrow-band distance (`band` cells), sign and surface nets as the dense grid (Voxel.cpp), on a grid stored
// only in 8^3 bricks near the surface, so memory follows the surface area instead of the volume. `checkClosed`: an
// open mesh whose solid stays a thin shell gives an empty result and `error`. `step` (0..1) returning false cancels;
// a grid larger than the free memory gives an empty result and `error` says how much it needs (`allowSwap`: unless it
// is within RAM + the most swap, MemoryTier::NeedsSwap, and the person agreed).
Mesh sparseVoxelSurface(const Mesh& mesh, int resolution, int padding, float band, bool checkClosed, std::string* error,
                        const std::function<bool(float)>& step, bool allowSwap = false, CreaseReport* creases = nullptr,
                        bool keepThin = false, float thinOnlyOver = 0.0f);

} // namespace sf
