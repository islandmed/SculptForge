// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/UvTransfer.h"

#include "core/Parallel.h"
#include "core/SurfaceQuery.h"
#include "core/Texture.h"
#include "core/Uv.h"

#include <algorithm>
#include <cstdio>
#include <limits>

namespace sf {

namespace {

// Island borders that lie between two faces (a quad's own diagonal is not one; open edges are not).
size_t seamEdges(const Mesh& m, const UvTopology& topo) {
    size_t n = 0;
    for (uint32_t c = 0; c < topo.border.size(); ++c) {
        const uint32_t d = topo.twin[c];
        if (!topo.border[c] || d == kNoCorner || d < c) continue;
        const uint32_t u = m.quadPartnerAt(c / 3);
        if (u != Mesh::kNoQuad && u == d / 3) continue;
        ++n;
    }
    return n;
}

} // namespace

bool transferUvs(const Mesh& source, Mesh& target, UvTransferStats* stats) {
    const size_t sn = source.triangleCount(), tn = target.triangleCount();
    if (sn == 0 || tn == 0 || source.uvs.size() != sn * 3) return false;
    const UvTopology topo = buildUvTopology(source);
    if (stats) {
        stats->sourceIslands = topo.islandCount;
        stats->sourceSeamEdges = seamEdges(source, topo);
    }

    // One tree per island (its triangles in the source's corner order, so barycentrics index the source's UVs),
    // and one over everything to find the island under a face.
    TriangleBVH whole;
    if (!whole.build(source.positions, source.triangles)) return false;
    std::vector<TriangleBVH> trees(topo.islandCount);
    parallelFor(topo.islandCount, [&](size_t b, size_t e) {
        std::vector<uint32_t> remap(source.positions.size(), ~0u);
        for (size_t i = b; i < e; ++i) {
            std::vector<glm::vec3> pos;
            std::vector<glm::uvec3> tris;
            std::vector<uint32_t> used;
            for (uint32_t k = topo.islandOffsets[i]; k < topo.islandOffsets[i + 1]; ++k) {
                glm::uvec3 tri = source.triangles[topo.islandTriangles[k]];
                for (int c = 0; c < 3; ++c) {
                    uint32_t& r = remap[tri[c]];
                    if (r == ~0u) {
                        r = uint32_t(pos.size());
                        pos.push_back(source.positions[tri[c]]);
                        used.push_back(tri[c]);
                    }
                    tri[c] = r;
                }
                tris.push_back(tri);
            }
            trees[i].build(std::move(pos), std::move(tris));
            for (uint32_t v : used) remap[v] = ~0u;
        }
    }, 16);

    // The island of every target triangle: from the closest source triangle to the centre of its face.
    constexpr float inf = std::numeric_limits<float>::max();
    std::vector<uint32_t> island(tn, 0);
    parallelFor(tn, [&](size_t b, size_t e) {
        for (size_t t = b; t < e; ++t) {
            const uint32_t u = target.quadPartnerAt(uint32_t(t));
            if (u != Mesh::kNoQuad && u < t) continue; // (the lower half decides for both)
            glm::vec3 centre(0.0f);
            int n = 0;
            for (uint32_t h : {uint32_t(t), u}) {
                if (h == Mesh::kNoQuad) continue;
                const glm::uvec3 tv = target.triangles[h];
                centre += target.positions[tv.x] + target.positions[tv.y] + target.positions[tv.z];
                n += 3;
            }
            SurfaceHit hit;
            const bool found = whole.closestPoint(centre / float(n), inf, hit);
            island[t] = found ? topo.island[hit.prim] : 0;
        }
    }, 4096);
    for (size_t t = 0; t < tn; ++t) {
        const uint32_t u = target.quadPartnerAt(uint32_t(t));
        if (u != Mesh::kNoQuad && u < t) island[t] = island[u];
    }

    // A face alone in an island of its own (every neighbour across an edge is in another one) joins the island most
    // of its neighbours are in: near a rounded corner the centre of a face can land on the wrong side of a seam.
    {
        const std::vector<uint32_t> twin = cornerTwins(target);
        std::vector<uint32_t> fixed = island;
        for (size_t t = 0; t < tn; ++t) {
            const uint32_t u = target.quadPartnerAt(uint32_t(t));
            if (u != Mesh::kNoQuad && u < t) continue;
            std::vector<uint32_t> around;
            bool same = false;
            for (uint32_t h : {uint32_t(t), u}) {
                if (h == Mesh::kNoQuad) continue;
                for (uint32_t k = 0; k < 3; ++k) {
                    const uint32_t d = twin[h * 3 + k];
                    if (d == kNoCorner || d / 3 == uint32_t(t) || d / 3 == u) continue;
                    around.push_back(island[d / 3]);
                    same = same || island[d / 3] == island[t];
                }
            }
            if (same || around.empty()) continue;
            std::sort(around.begin(), around.end());
            uint32_t best = around[0], bestCount = 0;
            for (size_t i = 0, run = 0; i < around.size(); ++i) {
                run = i && around[i] == around[i - 1] ? run + 1 : 1;
                if (run > bestCount) bestCount = uint32_t(run), best = around[i];
            }
            fixed[t] = best;
            if (u != Mesh::kNoQuad) fixed[u] = best;
        }
        island = std::move(fixed);
    }

    std::vector<glm::vec2> uvs(tn * 3, glm::vec2(0.0f));
    std::vector<uint8_t> missed(tn, 0);
    parallelFor(tn, [&](size_t b, size_t e) {
        for (size_t t = b; t < e; ++t) {
            const TriangleBVH& tree = trees[island[t]];
            const uint32_t* first = &topo.islandTriangles[topo.islandOffsets[island[t]]];
            for (int c = 0; c < 3; ++c) {
                SurfaceHit hit;
                if (!tree.closestPoint(target.positions[target.triangles[t][c]], inf, hit)) {
                    missed[t] = 1;
                    continue;
                }
                const size_t s = size_t(first[hit.prim]) * 3;
                uvs[t * 3 + size_t(c)] = source.uvs[s] * hit.bary.x + source.uvs[s + 1] * hit.bary.y + source.uvs[s + 2] * hit.bary.z;
            }
        }
    }, 4096);
    if (std::find(missed.begin(), missed.end(), 1) != missed.end()) return false;
    target.uvs = std::move(uvs);

    // Marked seams: a target edge between two islands is one (a marked seam may run where the UVs are still
    // continuous, which the UVs alone would not show).
    target.uvFlags.clear();
    const bool marked = source.uvFlags.size() == sn * 3 &&
                        std::any_of(source.uvFlags.begin(), source.uvFlags.end(), [](uint8_t f) { return f & kUvSeam; });
    if (marked) {
        target.uvFlags.assign(tn * 3, 0);
        const std::vector<uint32_t> twin = cornerTwins(target);
        for (uint32_t c = 0; c < twin.size(); ++c)
            if (twin[c] != kNoCorner && island[c / 3] != island[twin[c] / 3]) target.uvFlags[c] |= kUvSeam;
    }
    if (stats) {
        const UvTopology after = buildUvTopology(target);
        stats->islands = after.islandCount;
        stats->seamEdges = seamEdges(target, after);
    }
    return true;
}

std::string carryUvsNote(const Mesh& source, Mesh& target, bool keepTexture) {
    if (source.uvs.empty() || (hasTexture(source) && keepTexture)) return {};
    UvTransferStats st;
    if (!transferUvs(source, target, &st)) {
        target.uvs.clear();
        target.uvFlags.clear();
        return "; the UV map could not be kept (Auto UV makes a new one)";
    }
    char buf[160];
    std::snprintf(buf, sizeof buf, "; UV map kept (%u islands, %zu seam edges, was %zu)", st.islands, st.seamEdges,
                  st.sourceSeamEdges);
    return buf;
}

} // namespace sf
