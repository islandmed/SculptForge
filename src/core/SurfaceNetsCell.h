// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Surface nets with one vertex per connected piece of the surface inside a cell (Voxel.cpp and VoxelSparse.cpp share it).
// A cell whose corners are inside on a diagonal (a 1-3 voxel slit seen end on, two walls touching along a line) used to get
// ONE vertex for both walls, so the mesh pinched there: an edge with 4 faces. Here the crossings of a cell are joined by the
// cube's faces: on a face with two crossings they are one piece; on a face with four (a diagonal) each inside corner keeps
// its own piece, so the two walls are two sheets that touch. The rule reads signs only, and a face is shared by two cells,
// so both cells decide it alike and the surface stays manifold. A quad's four corners are the pieces holding its grid edge.
// (Joining the inside across a diagonal instead leaves the walls welded and a crease's far end as a sealed air tube; the
// loose solid bits this rule leaves along a groove's rim are dropped by dropSpecks in Voxel.cpp.)
//
// One case the table cannot settle (gh#240, crease phase): a cell whose two walls on a diagonal face are one piece again through
// its other faces (a groove one voxel wide, a 1-voxel ridge over a 1-voxel pit). The piece then meets that face twice, so it meets
// the neighbour across it twice: four quads on one edge. A face is shared by two cells, so the table can't cut the piece without
// the neighbour cutting its own the same way; the sample is changed instead (`repairBadCells`): the corner of that face nearest the
// surface changes side, a move of its distance (a fraction of a voxel: the surface is within that of the sample).
#pragma once

#include <glm/glm.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <set>
#include <tuple>
#include <vector>

namespace sf {

struct SurfaceNetsCells {
    // Per sign configuration (bit k = corner k inside; k = x | y << 1 | z << 2): the piece of each edge (a corner without the
    // axis bit, times 3, plus the axis; -1 where the edge has no crossing) and how many pieces there are.
    std::vector<std::array<int8_t, 24>> piece;
    std::vector<uint8_t> count;
    // Per configuration: the corners (bit k) of every diagonal face whose two walls are one piece of the cell; 0 = fine.
    std::vector<uint8_t> badCorners;

    static int edgeId(int lowCorner, int axis) { return lowCorner * 3 + axis; }

    // The table index of a cell: its signs.
    static int key(const std::array<float, 8>& c, float iso) {
        int cfg = 0;
        for (int k = 0; k < 8; ++k) cfg |= int(c[size_t(k)] > iso) << k;
        return cfg;
    }

    SurfaceNetsCells() : piece(256), count(256), badCorners(256, 0) {
        for (int cfg = 0; cfg < 256; ++cfg) {
            std::array<int, 24> parent;
            for (int i = 0; i < 24; ++i) parent[size_t(i)] = i;
            auto find = [&](int i) {
                while (parent[size_t(i)] != i) i = parent[size_t(i)] = parent[size_t(parent[size_t(i)])];
                return i;
            };
            auto inside = [&](int corner) { return (cfg >> corner & 1) != 0; };
            auto crossing = [&](int a, int b) { return inside(a) != inside(b); };
            auto edgeOf = [&](int a, int b) {
                const int lo = a < b ? a : b, hi = a < b ? b : a;
                int axis = 0;
                while ((hi ^ lo) != (1 << axis)) ++axis;
                return edgeId(lo, axis);
            };
            for (int axis = 0; axis < 3; ++axis) {
                const int u = (axis + 1) % 3, v = (axis + 2) % 3;
                for (int side = 0; side < 2; ++side) {
                    const int ring[4] = {side << axis, side << axis | 1 << u, side << axis | 1 << u | 1 << v,
                                         side << axis | 1 << v};
                    int edges[4], n = 0;
                    for (int i = 0; i < 4; ++i) {
                        const int a = ring[i], b = ring[(i + 1) % 4];
                        edges[i] = crossing(a, b) ? edgeOf(a, b) : -1;
                        n += edges[i] >= 0;
                    }
                    if (n == 2) {
                        int first = -1;
                        for (int i = 0; i < 4; ++i)
                            if (edges[i] >= 0) {
                                if (first < 0) first = edges[i];
                                else parent[size_t(find(first))] = find(edges[i]);
                            }
                    } else if (n == 4) {
                        for (int i = 0; i < 4; ++i)
                            if (inside(ring[i])) parent[size_t(find(edges[(i + 3) % 4]))] = find(edges[i]);
                    }
                }
            }
            for (int axis = 0; axis < 3; ++axis) { // (a diagonal face whose two walls ended up in one piece)
                const int u = (axis + 1) % 3, v = (axis + 2) % 3;
                for (int side = 0; side < 2; ++side) {
                    const int ring[4] = {side << axis, side << axis | 1 << u, side << axis | 1 << u | 1 << v,
                                         side << axis | 1 << v};
                    if (inside(ring[0]) != inside(ring[2]) || inside(ring[1]) != inside(ring[3]) || inside(ring[0]) == inside(ring[1])) continue;
                    int edges[4];
                    for (int i = 0; i < 4; ++i) edges[i] = edgeOf(ring[i], ring[(i + 1) % 4]);
                    if (find(edges[0]) == find(edges[1]) && find(edges[1]) == find(edges[2]) && find(edges[2]) == find(edges[3]))
                        for (int i = 0; i < 4; ++i) badCorners[size_t(cfg)] |= uint8_t(1 << ring[i]);
                }
            }
            std::array<int, 24> number;
            number.fill(-1);
            int pieces = 0;
            for (int a = 0; a < 8; ++a)
                for (int axis = 0; axis < 3; ++axis) {
                    int8_t& out = piece[size_t(cfg)][size_t(edgeId(a, axis))];
                    out = -1;
                    if (a >> axis & 1) continue;
                    if (!crossing(a, a | 1 << axis)) continue;
                    int& n = number[size_t(find(edgeId(a, axis)))];
                    if (n < 0) n = pieces++;
                    out = int8_t(n);
                }
            count[size_t(cfg)] = uint8_t(pieces);
        }
    }

    // `work`: cells (lowest corner) whose configuration is bad; `value(x, y, z)` reads a sample, `patch(x, y, z, v)` writes it and
    // says whether it could (a sample in a brick that isn't stored can't be). A sample's side changes by mirroring its value about
    // `iso` (never closer than 1e-3), the one of the bad faces' corners nearest the surface (ties: the lowest corner), and the cells
    // around it are looked at again; the loop is bounded. Returns the samples changed. Same work, same result (cells in z, y, x order).
    template <class Value, class Patch>
    size_t repairBadCells(const std::vector<glm::ivec3>& work, const glm::ivec3& cells, float iso, Value value, Patch patch) const {
        using Key = std::tuple<int, int, int>; // z, y, x
        std::set<Key> todo, changed; // (a sample changes at most once: two bad cells sharing it would flip it back and forth)
        for (const glm::ivec3& c : work) todo.insert({c.z, c.y, c.x});
        const size_t cap = 4096 + 64 * work.size();
        size_t flips = 0;
        while (!todo.empty() && flips < cap) {
            const auto [z, y, x] = *todo.begin();
            todo.erase(todo.begin());
            float c[8];
            int cfg = 0;
            for (int k = 0; k < 8; ++k) {
                c[k] = value(x + (k & 1), y + ((k >> 1) & 1), z + ((k >> 2) & 1));
                cfg |= int(c[k] > iso) << k;
            }
            const uint8_t mask = badCorners[size_t(cfg)];
            if (!mask) continue;
            // The corner whose change leaves the fewest bad cells around it, then the nearest the surface, then the lowest.
            int best = -1, bestBad = 99;
            for (int k = 0; k < 8; ++k) {
                if (!(mask >> k & 1) || changed.count({z + (k >> 2 & 1), y + (k >> 1 & 1), x + (k & 1)})) continue;
                const int kx = x + (k & 1), ky = y + (k >> 1 & 1), kz = z + (k >> 2 & 1);
                const float flipped = c[k] > iso ? iso - std::max(std::abs(c[k] - iso), 1e-3f) : iso + std::max(std::abs(c[k] - iso), 1e-3f);
                int badAfter = 0;
                for (int j = 0; j < 8; ++j) {
                    const int cx = kx - (j & 1), cy = ky - (j >> 1 & 1), cz = kz - (j >> 2 & 1);
                    if (cx < 0 || cy < 0 || cz < 0 || cx >= cells.x || cy >= cells.y || cz >= cells.z) continue;
                    int cf = 0;
                    for (int i = 0; i < 8; ++i) {
                        const int ix = cx + (i & 1), iy = cy + (i >> 1 & 1), iz = cz + (i >> 2 & 1);
                        const float v = (ix == kx && iy == ky && iz == kz) ? flipped : value(ix, iy, iz);
                        cf |= int(v > iso) << i;
                    }
                    badAfter += badCorners[size_t(cf)] != 0;
                }
                if (best < 0 || badAfter < bestBad || (badAfter == bestBad && std::abs(c[k] - iso) < std::abs(c[best] - iso))) best = k, bestBad = badAfter;
            }
            if (best < 0) continue;
            const int sx = x + (best & 1), sy = y + ((best >> 1) & 1), sz = z + ((best >> 2) & 1);
            const float d = std::max(std::abs(c[best] - iso), 1e-3f);
            if (!patch(sx, sy, sz, c[best] > iso ? iso - d : iso + d)) continue;
            ++flips;
            changed.insert({sz, sy, sx});
            for (int k = 0; k < 8; ++k) {
                const int cx = sx - (k & 1), cy = sy - ((k >> 1) & 1), cz = sz - ((k >> 2) & 1);
                if (cx >= 0 && cy >= 0 && cz >= 0 && cx < cells.x && cy < cells.y && cz < cells.z) todo.insert({cz, cy, cx});
            }
        }
        return flips;
    }

    static const SurfaceNetsCells& get() {
        static const SurfaceNetsCells t;
        return t;
    }
};

} // namespace sf
