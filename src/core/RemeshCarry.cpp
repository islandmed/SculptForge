// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/RemeshCarry.h"

#include "core/Multires.h"
#include "core/Parallel.h"
#include "core/SurfaceQuery.h"
#include "core/Texture.h"
#include "core/TextureTransfer.h"
#include "core/UvTransfer.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <unordered_map>

namespace sf {

bool transferCreases(const Mesh& source, Mesh& target, CreaseTransferStats* stats) {
    const std::vector<float> creases = source.multires ? subdivCornerCreases(source) : source.creases;
    if (creases.size() != source.triangleCount() * 3 || target.triangleCount() == 0) return false;
    // The creased edges once each, with the larger of their two sides (edgeCrease).
    std::unordered_map<uint64_t, uint32_t> seen;
    std::vector<glm::vec3> a, b;
    std::vector<float> value;
    double sourceLength = 0.0;
    for (size_t c = 0; c < creases.size(); ++c) {
        if (!(creases[c] > 0.0f)) continue;
        const glm::uvec3 t = source.triangles[c / 3];
        const uint32_t u = t[int(c % 3)], v = t[int((c + 1) % 3)];
        const auto [it, fresh] = seen.try_emplace(uint64_t(std::min(u, v)) << 32 | std::max(u, v), uint32_t(value.size()));
        if (!fresh) {
            value[it->second] = std::max(value[it->second], creases[c]);
            continue;
        }
        a.push_back(source.positions[u]), b.push_back(source.positions[v]), value.push_back(creases[c]);
        sourceLength += double(glm::distance(a.back(), b.back()));
    }
    if (value.empty()) return false;
    if (stats) *stats = {0, sourceLength, 0.0};
    SegmentBVH lines;
    lines.build(a, b);
    // An edge lies along a crease when its ends and its middle do, within a quarter of its length, and the two run the same way
    // (the rungs of the quads beside a crease touch it with one end only).
    std::vector<float> out(target.triangleCount() * 3, 0.0f);
    parallelFor(target.triangleCount(), [&](size_t first, size_t last) {
        for (size_t t = first; t < last; ++t) {
            const glm::uvec3 q = target.triangles[t];
            const uint32_t partner = t < target.quadPartners.size() ? target.quadPartners[t] : Mesh::kNoQuad;
            for (int k = 0; k < 3; ++k) {
                const uint32_t u = q[k], v = q[(k + 1) % 3];
                if (partner != Mesh::kNoQuad) {
                    const glm::uvec3 p = target.triangles[partner];
                    const auto has = [&](uint32_t x) { return p.x == x || p.y == x || p.z == x; };
                    if (has(u) && has(v)) continue; // (the diagonal)
                }
                // From the lower vertex to the higher, so both faces of the edge decide the same.
                const glm::vec3 from = target.positions[std::min(u, v)], to = target.positions[std::max(u, v)], way = to - from;
                const float length = glm::length(way), reach = 0.25f * length;
                SurfaceHit hit;
                if (!(length > 0.0f) || !lines.closestPoint(from, reach, hit) || !lines.closestPoint(to, reach, hit) ||
                    !lines.closestPoint(0.5f * (from + to), reach, hit))
                    continue;
                const glm::vec3 line = b[hit.prim] - a[hit.prim];
                if (std::abs(glm::dot(line, way)) < 0.7f * glm::length(line) * length) continue;
                out[t * 3 + size_t(k)] = value[hit.prim];
            }
        }
    });
    CreaseTransferStats st;
    st.sourceLength = sourceLength;
    std::unordered_map<uint64_t, uint8_t> counted;
    for (size_t c = 0; c < out.size(); ++c) {
        if (out[c] == 0.0f) continue;
        const glm::uvec3 t = target.triangles[c / 3];
        const uint32_t u = t[int(c % 3)], v = t[int((c + 1) % 3)];
        if (!counted.try_emplace(uint64_t(std::min(u, v)) << 32 | std::max(u, v), uint8_t(1)).second) continue;
        ++st.edges;
        st.length += double(glm::distance(target.positions[u], target.positions[v]));
    }
    if (stats) *stats = st;
    if (!st.edges) return false;
    target.creases = std::move(out);
    return true;
}

std::string carryCreasesNote(const Mesh& source, Mesh& target) {
    CreaseTransferStats st;
    if (!transferCreases(source, target, &st)) return st.sourceLength == 0.0 ? std::string() : "; the edge creases were dropped (no edge of the quads runs along them: Keep Hard Edges, Follow Face Groups or a guide makes one)";
    char s[200];
    const double share = std::min(1.0, st.length / std::max(st.sourceLength, 1e-30));
    if (share > 0.97) std::snprintf(s, sizeof s, "; edge creases kept (%zu edges)", st.edges);
    else std::snprintf(s, sizeof s, "; edge creases kept where the quads have an edge along them (%zu edges, %.0f%% of their length)", st.edges, 100.0 * share);
    return s;
}

float quadRemeshShare(const Mesh& source, bool keepTexture) {
    if (hasTexture(source) && keepTexture) return 0.8f; // (Auto UV of the result and every texel's closest point)
    return carriesUvs(source, keepTexture) ? 0.85f : 1.0f;
}

std::string carryAfterQuadRemesh(const Mesh& source, Mesh& target, bool keepTexture, const std::function<bool(float)>& progress) {
    const float share = quadRemeshShare(source, keepTexture);
    bool stopped = false;
    const auto step = [&](float f) { return !(stopped = stopped || (progress && !progress(share + (1.0f - share) * f))); };
    std::string note = carryTextureNote(source, target, keepTexture, step);
    if (!stopped) note += carryUvsNote(source, target, keepTexture, step);
    if (!stopped && step(1.0f)) note += carryCreasesNote(source, target);
    return note;
}

} // namespace sf
