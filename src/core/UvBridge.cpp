// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Seamless patterns through UVs (core/UvBridge.h).
#include "core/UvBridge.h"

#include "core/Mesh.h"
#include "core/Uv.h"

namespace sf {

UvBridge::UvBridge(const Mesh& m, float band) {
    if (m.uvs.size() != m.triangleCount() * 3 || m.triangles.empty()) return;
    ok_ = true;
    const float density = uvMeshDensity(m, 1);
    uvPerWorld_ = density > 0.0f ? density : 1.0f;
    band_ = std::max(band, 1e-6f);
    // Islands by the UVs alone: two sides a rounding apart are one surface (a marked seam that was never split too).
    const std::vector<uint32_t> twin = cornerTwins(m);
    const auto same = [&](uint32_t c, uint32_t o) {
        const glm::vec2 a = m.uvs[c] - m.uvs[cornerNext(o)], b = m.uvs[cornerNext(c)] - m.uvs[o];
        return std::abs(a.x) + std::abs(a.y) + std::abs(b.x) + std::abs(b.y) < 1e-5f;
    };
    island_.resize(m.triangleCount());
    for (uint32_t t = 0; t < uint32_t(island_.size()); ++t) island_[t] = t;
    const auto root = [&](uint32_t t) {
        while (island_[t] != t) t = island_[t] = island_[island_[t]];
        return t;
    };
    for (uint32_t c = 0; c < uint32_t(twin.size()); ++c)
        if (twin[c] != kNoCorner && twin[c] > c && same(c, twin[c])) island_[root(c / 3)] = root(twin[c] / 3);
    for (uint32_t t = 0; t < uint32_t(island_.size()); ++t) island_[t] = root(t);
    vertexCorner_.assign(m.vertexCount(), 0);
    for (uint32_t t = 0; t < uint32_t(m.triangleCount()); ++t)
        for (int k = 0; k < 3; ++k) vertexCorner_[m.triangles[t][k]] = t * 3 + uint32_t(k);

    auto area = [&](uint32_t t) {
        const glm::vec2 a = m.uvs[t * 3 + 1] - m.uvs[t * 3], b = m.uvs[t * 3 + 2] - m.uvs[t * 3];
        return a.x * b.y - a.y * b.x;
    };
    std::vector<uint32_t> cutOfCorner(twin.size(), kNoCorner);
    std::vector<uint32_t> cornerOfCut;
    float total = 0.0f;
    for (uint32_t c = 0; c < uint32_t(twin.size()); ++c) {
        const uint32_t o = twin[c];
        if (o == kNoCorner || same(c, o)) continue;
        const uint32_t t = c / 3, u = o / 3;
        Cut cut;
        cut.p0 = m.positions[m.triangles[t][c % 3]];
        cut.p1 = m.positions[m.triangles[t][cornerNext(c) % 3]];
        cut.a0 = m.uvs[c];
        cut.a1 = m.uvs[cornerNext(c)];
        cut.b0 = m.uvs[cornerNext(o)]; // the twin runs the other way round
        glm::vec2 a = cut.a1 - cut.a0;
        const glm::vec2 b = m.uvs[o] - cut.b0;
        cut.mirrored = area(t) * area(u) < 0.0f;
        if (cut.mirrored) a.y = -a.y;
        const float len2 = glm::dot(a, a);
        if (!(len2 > 1e-20f)) continue;
        cut.m = glm::vec2(a.x * b.x + a.y * b.y, a.x * b.y - a.y * b.x) / len2; // b / a
        cut.island = island_[t];
        cut.other = island_[u];
        cut.twin = uint32_t(cuts_.size());
        cutOfCorner[c] = uint32_t(cuts_.size());
        cornerOfCut.push_back(c);
        total += glm::length(cut.p1 - cut.p0);
        cuts_.push_back(cut);
    }
    if (cuts_.empty()) return;
    for (uint32_t s = 0; s < uint32_t(cuts_.size()); ++s) {
        const uint32_t o = cutOfCorner[twin[cornerOfCut[s]]];
        if (cuts_[s].island == cuts_[s].other && o != kNoCorner) cuts_[s].twin = o;
    }
    // Each cell lists the cuts within `band` of it, so a lookup reads one cell.
    cellSize_ = std::max(band_, total / float(cuts_.size()));
    for (uint32_t s = 0; s < uint32_t(cuts_.size()); ++s) {
        // Walk the cut a cell at a time and list it around each step: a cut costs its length, not the volume of its
        // box (one long diagonal cut among fine ones would fill billions of cells). The mean length is part of the
        // cell size, so all the steps together are at most about twice the number of cuts.
        const Cut& c = cuts_[s];
        const int steps = std::max(1, int(std::ceil(glm::length(c.p1 - c.p0) / cellSize_)));
        const float reach = band_ + 0.5f * cellSize_; // (anywhere within `band` of the cut is this close to a step)
        for (int i = 0; i <= steps; ++i) {
            const glm::vec3 q = glm::mix(c.p0, c.p1, float(i) / float(steps));
            const glm::ivec3 lo = cell(q - reach), hi = cell(q + reach);
            for (int z = lo.z; z <= hi.z; ++z)
                for (int y = lo.y; y <= hi.y; ++y)
                    for (int x = lo.x; x <= hi.x; ++x) {
                        std::vector<uint32_t>& list = cells_[key({x, y, z})];
                        if (list.empty() || list.back() != s) list.push_back(s); // (the steps overlap)
                    }
        }
    }
}

} // namespace sf
