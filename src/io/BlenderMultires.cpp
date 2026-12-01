// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "io/BlenderMultires.h"

#include "core/Multires.h"

#include <glm/glm.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace sf {

namespace {

using Key = std::array<uint32_t, 4>;

// Every face of `m` as its sorted vertices (a quad: its two triangles' four; a triangle: three and ~0), sorted.
std::vector<Key> faceKeys(const Mesh& m) {
    std::vector<Key> keys;
    keys.reserve(m.triangleCount());
    for (uint32_t t = 0; t < m.triangleCount(); ++t) {
        const uint32_t u = m.quadPartners.size() == m.triangleCount() ? m.quadPartners[t] : Mesh::kNoQuad;
        Key k = {m.triangles[t].x, m.triangles[t].y, m.triangles[t].z, ~0u};
        if (u != Mesh::kNoQuad && u < m.triangleCount() && m.quadPartners[u] == t) {
            if (u < t) continue; // the pair is listed once, from its first triangle
            for (uint32_t c = 0; c < 3; ++c) {
                const uint32_t v = m.triangles[u][int(c)];
                if (v != k[0] && v != k[1] && v != k[2]) k[3] = v;
            }
        }
        std::sort(k.begin(), k.end());
        keys.push_back(k);
    }
    std::sort(keys.begin(), keys.end());
    return keys;
}

// For every vertex of `a`, the vertex of `b` nearest to it (a grid of b's mean edge length); false when one has none
// nearby or two vertices of `a` share one.
bool pairVertices(const std::vector<glm::vec3>& a, const Mesh& bm, std::vector<uint32_t>& pair, std::string& why) {
    const std::vector<glm::vec3>& b = bm.positions;
    if (a.size() != b.size() || a.empty()) {
        why = "the two levels have different numbers of vertices (" + std::to_string(a.size()) + " and " + std::to_string(b.size()) + ")";
        return false;
    }
    double edge = 0.0;
    size_t n = 0;
    for (size_t t = 0; t < bm.triangles.size() && n < 200000; t += std::max<size_t>(1, bm.triangles.size() / 100000), ++n)
        edge += glm::length(b[bm.triangles[t].x] - b[bm.triangles[t].y]);
    glm::vec3 lo(1e30f), hi(-1e30f);
    for (const glm::vec3& p : b) {
        lo = glm::min(lo, p);
        hi = glm::max(hi, p);
    }
    const double cell = n ? edge / double(n) : 0.0;
    if (!(cell > 1e-12) || !std::isfinite(cell) || !std::isfinite(hi.x + hi.y + hi.z + lo.x + lo.y + lo.z)) {
        why = "the level has no usable size";
        return false;
    }
    const glm::dvec3 span = glm::dvec3(hi) - glm::dvec3(lo);
    const int64_t nx = int64_t(span.x / cell) + 3, ny = int64_t(span.y / cell) + 3, nz = int64_t(span.z / cell) + 3;
    if (nx * ny > (int64_t(1) << 40) / std::max<int64_t>(nz, 1)) {
        why = "the level is too spread out to pair";
        return false;
    }
    auto cellOf = [&](const glm::vec3& p, int64_t& cx, int64_t& cy, int64_t& cz) {
        cx = int64_t((double(p.x) - lo.x) / cell) + 1;
        cy = int64_t((double(p.y) - lo.y) / cell) + 1;
        cz = int64_t((double(p.z) - lo.z) / cell) + 1;
    };
    std::vector<std::pair<int64_t, uint32_t>> grid(b.size());
    for (uint32_t i = 0; i < b.size(); ++i) {
        int64_t x, y, z;
        cellOf(b[i], x, y, z);
        grid[i] = {(z * ny + y) * nx + x, i};
    }
    std::sort(grid.begin(), grid.end());
    pair.assign(a.size(), ~0u);
    std::vector<uint8_t> used(b.size(), 0);
    for (uint32_t i = 0; i < a.size(); ++i) {
        int64_t x, y, z;
        cellOf(a[i], x, y, z);
        float best = 1e30f;
        uint32_t bi = ~0u;
        for (int64_t dz = -1; dz <= 1; ++dz)
            for (int64_t dy = -1; dy <= 1; ++dy)
                for (int64_t dx = -1; dx <= 1; ++dx) {
                    const int64_t cx = x + dx, cy = y + dy, cz = z + dz;
                    if (cx < 0 || cy < 0 || cz < 0 || cx >= nx || cy >= ny || cz >= nz) continue;
                    const int64_t key = (cz * ny + cy) * nx + cx;
                    for (auto it = std::lower_bound(grid.begin(), grid.end(), std::make_pair(key, 0u));
                         it != grid.end() && it->first == key; ++it) {
                        const float d = glm::dot(a[i] - b[it->second], a[i] - b[it->second]);
                        if (d < best) {
                            best = d;
                            bi = it->second;
                        }
                    }
                }
        if (bi == ~0u || best > float(cell * cell)) {
            why = "a vertex has no counterpart nearby";
            return false;
        }
        if (used[bi]) {
            why = "two vertices share a counterpart";
            return false;
        }
        used[bi] = 1;
        pair[i] = bi;
    }
    return true;
}

bool dividedLevels(const Mesh& base, int levels, Mesh& out, std::string& why) {
    out = base;
    out.multires.reset();
    out.creases.clear();
    for (int i = 0; i < levels; ++i)
        if (!subdivDivide(out, true, why, nullptr, kBlenderMultiresMaxTriangles * 2)) return false;
    return true;
}

} // namespace

bool blenderMultiresFromMesh(const Mesh& mesh, BlenderMultires& out, std::string& why) {
    why.clear();
    const int count = subdivLevelCount(mesh);
    if (count < 2) return false;
    const int levels = count - 1;
    for (int k = 1; k <= levels; ++k) {
        const SubdivLevel& l = subdivLevel(mesh, k);
        if (!l.topo || !l.topo->catmullClark || !l.topo->smooth || !l.topo->generated) {
            why = "its levels are not smooth Catmull-Clark levels";
            return false;
        }
    }
    if (!mesh.layers.empty()) {
        why = "it has sculpt layers";
        return false;
    }
    if (subdivLevelTriangles(mesh, levels) > kBlenderMultiresMaxTriangles) {
        why = "its top level is bigger than " + std::to_string(kBlenderMultiresMaxTriangles / 1'000'000) + " million triangles";
        return false;
    }
    BlenderMultires r;
    r.levels = levels;
    r.base = subdivLevelMesh(mesh, 0);
    r.top = subdivLevelMesh(mesh, levels);
    if (!dividedLevels(r.base, levels, r.pure, why)) return false;
    if (r.pure.vertexCount() != r.top.vertexCount() || r.pure.triangles != r.top.triangles) {
        why = "its levels do not follow Divide's numbering";
        return false;
    }
    r.pure = subdivLevelMesh(r.pure, levels);
    out = std::move(r);
    return true;
}

bool blenderMultiresToMesh(Mesh& base, const Mesh& top, const Mesh& pure, int levels, std::string& why) {
    why.clear();
    if (levels < 1 || levels > 8 || base.triangleCount() == 0 || base.vertexCount() == 0) {
        why = "no usable levels";
        return false;
    }
    if (base.quadCount() == 0) {
        why = "the base has no quads (Blender subdivides triangles with another scheme)";
        return false;
    }
    Mesh mine;
    if (!dividedLevels(base, levels, mine, why)) return false;
    mine = subdivLevelMesh(mine, levels);
    if (top.vertexCount() != pure.vertexCount() || top.triangles != pure.triangles) {
        why = "Blender's two levels differ";
        return false;
    }
    std::vector<uint32_t> pair;
    if (!pairVertices(mine.positions, pure, pair, why)) return false;
    // Same faces under the pairing (a sort-of isomorphism check: the two subdivisions must agree on every face).
    std::vector<Key> theirs = faceKeys(pure), ours = faceKeys(mine);
    for (Key& k : ours) {
        const bool tri = k[3] == ~0u;
        for (size_t c = 0; c < (tri ? 3u : 4u); ++c) k[c] = pair[k[c]];
        std::sort(k.begin(), k.end());
    }
    std::sort(ours.begin(), ours.end());
    if (ours != theirs) {
        why = "the two subdivisions do not have the same faces";
        return false;
    }
    Mesh result = base;
    result.multires.reset();
    result.creases.clear();
    for (int i = 0; i < levels; ++i)
        if (!subdivDivide(result, true, why, nullptr, kBlenderMultiresMaxTriangles * 2)) return false;
    if (result.vertexCount() != mine.vertexCount()) {
        why = "the levels do not follow Divide's numbering";
        return false;
    }
    for (size_t i = 0; i < result.positions.size(); ++i) result.positions[i] = top.positions[pair[i]];
    result.recomputeAllNormals();
    subdivCommit(result);
    base = std::move(result);
    return true;
}

} // namespace sf
