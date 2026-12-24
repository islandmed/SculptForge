// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Seamless patterns through UVs: a pattern tiled in UV space breaks at every island border, because the two sides
// of a cut have unrelated UVs. The mesh still knows which edges meet, so each cut edge gives a map from one side's
// UVs into the other's (the similarity that lines the two copies of the edge up: continuing one island's layout
// past its border). Within `band` of a cut, sample() blends the pattern at the point's own UVs with the pattern at
// its UVs carried into the other side; on the cut both weigh the same, so the two sides give the same value. No
// projection: the pattern keeps following the UVs, only the borders are joined.
#pragma once

#include <glm/glm.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <unordered_map>
#include <vector>

namespace sf {

class Mesh;

class UvBridge {
public:
    // `m` needs UVs (ok() is false without). `band`: how far from a cut (world units) the two sides blend.
    UvBridge(const Mesh& m, float band);
    bool ok() const { return ok_; }
    // UV units per world unit over the whole mesh (to size the pattern the same as in world space).
    float uvPerWorld() const { return uvPerWorld_; }
    // A triangle corner at each vertex (any one: sample() gives the same value from every side of a cut).
    uint32_t vertexCorner(uint32_t v) const { return vertexCorner_[v]; }

    // The pattern (a function of UV, `mean` its average) at surface point `p` of triangle `t`, whose own UV there
    // is `uv`. The blend keeps the pattern's contrast (it does not wash out towards the mean).
    template <class Pattern>
    float sample(uint32_t t, const glm::vec3& p, const glm::vec2& uv, float mean, const Pattern& pattern) const {
        const float own = pattern(uv);
        const auto it = cells_.find(key(cell(p)));
        if (it == cells_.end()) return own;
        // Per neighbouring island: the carried UV (inverse-square weighted over its cut edges, so on an edge only
        // that edge counts) and the nearest distance.
        struct Side {
            uint32_t island;
            float nearest, weight;
            glm::vec2 uv;
        };
        Side sides[kMaxSides];
        int n = 0;
        const uint32_t isl = island_[t];
        for (const uint32_t s : it->second) {
            const Cut& c = cuts_[s];
            if (c.island != isl) continue;
            const glm::vec3 ab = c.p1 - c.p0;
            const float len2 = glm::dot(ab, ab);
            const float h = len2 > 0.0f ? std::clamp(glm::dot(p - c.p0, ab) / len2, 0.0f, 1.0f) : 0.0f;
            const float d = glm::length(p - c.p0 - ab * h);
            if (d >= band_) continue;
            // A cut with the same island on both sides: only the side the point's UVs are on.
            if (c.twin != s && uvDistance(c, uv) > uvDistance(cuts_[c.twin], uv)) continue;
            int k = 0;
            while (k < n && sides[k].island != c.other) ++k;
            if (k == kMaxSides) continue;
            if (k == n) sides[n++] = {c.other, d, 0.0f, glm::vec2(0.0f)};
            const float q = (band_ - d) / (band_ * std::max(d / band_, 1e-6f));
            sides[k].nearest = std::min(sides[k].nearest, d);
            sides[k].weight += q * q;
            sides[k].uv += c.carry(uv) * (q * q);
        }
        float sum = own - mean, squares = 1.0f;
        for (int k = 0; k < n; ++k) {
            if (sides[k].weight <= 0.0f) continue;
            const float f = 1.0f - sides[k].nearest / band_, w = f * f;
            sum += w * (pattern(sides[k].uv / sides[k].weight) - mean);
            squares += w * w;
        }
        return std::clamp(mean + sum / std::sqrt(squares), 0.0f, 1.0f);
    }

private:
    static constexpr int kMaxSides = 4;
    // One side of a cut edge.
    struct Cut {
        glm::vec3 p0, p1;
        glm::vec2 a0, a1, b0; // own UVs at p0, p1; the other side's at p0
        glm::vec2 m;          // complex factor of the similarity own -> other
        bool mirrored;        // the other side's UVs are wound the other way
        uint32_t island, other, twin; // twin: the other side's Cut when it is on the same island, else itself
        glm::vec2 carry(const glm::vec2& uv) const {
            glm::vec2 z = uv - a0;
            if (mirrored) z.y = -z.y;
            return b0 + glm::vec2(m.x * z.x - m.y * z.y, m.x * z.y + m.y * z.x);
        }
    };
    static float uvDistance(const Cut& c, const glm::vec2& uv) {
        const glm::vec2 ab = c.a1 - c.a0;
        const float len2 = glm::dot(ab, ab);
        const float h = len2 > 0.0f ? std::clamp(glm::dot(uv - c.a0, ab) / len2, 0.0f, 1.0f) : 0.0f;
        return glm::length(uv - c.a0 - ab * h);
    }
    glm::ivec3 cell(const glm::vec3& p) const { return glm::ivec3(glm::floor(p / cellSize_)); }
    static uint64_t key(const glm::ivec3& c) {
        return (uint64_t(uint32_t(c.x) & 0x1FFFFF) << 42) | (uint64_t(uint32_t(c.y) & 0x1FFFFF) << 21) |
               uint64_t(uint32_t(c.z) & 0x1FFFFF);
    }

    bool ok_ = false;
    float band_ = 0.0f, cellSize_ = 1.0f, uvPerWorld_ = 1.0f;
    std::vector<uint32_t> island_, vertexCorner_;
    std::vector<Cut> cuts_;
    std::unordered_map<uint64_t, std::vector<uint32_t>> cells_; // the cuts within `band` of each cell
};

} // namespace sf
