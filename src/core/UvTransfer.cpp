// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/UvTransfer.h"

#include "core/Parallel.h"
#include "core/SurfaceQuery.h"
#include "core/Texture.h"
#include "core/Uv.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <limits>

namespace sf {

namespace {

// Per source triangle: within reach of a slit (a UV border between two triangles of one island: a seam that ends inside
// the island), as far as a face of `target` can reach. Others take the plain closest point of their island.
std::vector<uint8_t> slitNeighbourhood(const Mesh& source, const UvTopology& topo, const Mesh& target) {
    const size_t sn = source.triangleCount();
    std::vector<uint8_t> near(sn, 0);
    std::vector<uint32_t> frontier;
    for (uint32_t t = 0; t < sn; ++t)
        for (uint32_t k = 0; k < 3; ++k) {
            const uint32_t d = topo.twin[t * 3 + k];
            if (d != kNoCorner && topo.border[t * 3 + k] && topo.island[d / 3] == topo.island[t] && !near[t]) {
                near[t] = 1;
                frontier.push_back(t);
            }
        }
    if (frontier.empty()) return near;
    // How many rings of triangles: a few, and as many as a target face is long in source edges.
    const auto meanEdge = [](const Mesh& m) {
        double sum = 0.0;
        size_t n = 0;
        const size_t step = std::max<size_t>(1, m.triangleCount() / 4096);
        for (size_t t = 0; t < m.triangleCount(); t += step, ++n) {
            const glm::uvec3 v = m.triangles[t];
            sum += glm::length(m.positions[v.y] - m.positions[v.x]) + glm::length(m.positions[v.z] - m.positions[v.y]) +
                   glm::length(m.positions[v.x] - m.positions[v.z]);
        }
        return n ? sum / double(3 * n) : 0.0;
    };
    const double ratio = meanEdge(target) / std::max(meanEdge(source), 1e-12);
    const int rings = 4 + int(std::min(40.0, std::ceil(3.0 * ratio)));
    std::vector<uint32_t> next;
    for (int r = 0; r < rings && !frontier.empty(); ++r) {
        next.clear();
        for (uint32_t t : frontier)
            for (uint32_t k = 0; k < 3; ++k) {
                const uint32_t d = topo.twin[t * 3 + k];
                if (d == kNoCorner || near[d / 3] || topo.island[d / 3] != topo.island[t]) continue;
                near[d / 3] = 1;
                next.push_back(d / 3);
            }
        frontier.swap(next);
    }
    return near;
}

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

bool transferUvs(const Mesh& source, Mesh& target, UvTransferStats* stats, const UvTransferProgress& progress) {
    // The shares of the bar, about as the parts take: the trees, a closest point per face, three or more per corner.
    float at = 0.0f;
    const auto step = [&](float f) { return !progress || progress(at = std::max(at, f)); };
    const auto still = [&] { return step(at); };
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
    if (!step(0.05f) || !whole.build(source.positions, source.triangles, still) || !step(0.15f)) return false;
    std::vector<TriangleBVH> trees(topo.islandCount);
    // `remap`: ~0 at every point, and again so on return.
    const auto buildTree = [&](size_t i, std::vector<uint32_t>& remap, const std::function<bool()>& stop) {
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
        for (uint32_t v : used) remap[v] = ~0u;
        return trees[i].build(std::move(pos), std::move(tris), stop);
    };
    // The big islands from this thread: the build spreads its own work, and Cancel is asked inside it (one island of a 10M sculpt is
    // seconds). The small ones side by side.
    constexpr uint32_t kBigIsland = 200000;
    const auto big = [&](size_t i) { return topo.islandOffsets[i + 1] - topo.islandOffsets[i] >= kBigIsland; };
    {
        std::vector<uint32_t> remap;
        for (size_t i = 0; i < topo.islandCount; ++i) {
            if (!big(i)) continue;
            remap.resize(source.positions.size(), ~0u);
            if (!still() || !buildTree(i, remap, still)) return false;
            if (!step(0.15f + 0.15f * float(topo.islandOffsets[i + 1]) / float(sn))) return false;
        }
    }
    const bool built = parallelForPolled(topo.islandCount, [&](size_t b, size_t e) {
        std::vector<uint32_t> remap;
        for (size_t i = b; i < e; ++i) {
            if (big(i)) continue;
            remap.resize(source.positions.size(), ~0u);
            buildTree(i, remap, {});
        }
    }, [&](float f) { return step(0.15f + 0.15f * f); }, std::max<size_t>(1024, size_t(topo.islandCount) / 4));
    if (!built) return false;

    // The island of every target triangle: from the closest source triangle to the centre of its face.
    constexpr float inf = std::numeric_limits<float>::max();
    std::vector<uint32_t> island(tn, 0);
    const bool faces = parallelForPolled(tn, [&](size_t b, size_t e) {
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
    }, [&](float f) { return step(0.3f + 0.15f * f); });
    if (!faces) return false;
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

    // Corner UVs: each corner reads the closest point of its face's island. Where a face reaches a seam that ends
    // inside the island (a slit: the surface goes on round its end, so the island is still one), the closest point
    // can lie on the far lip of the slit. Faces near a slit look among the triangles round the face's own, reached
    // without crossing a UV border and within reach of the face, and skip those across one of the slit's edges from
    // the face's own triangle, so they stay on their side of the slit, and the slit becomes a seam.
    std::vector<uint8_t> nearSlit = slitNeighbourhood(source, topo, target);
    std::vector<glm::vec2> uvs(tn * 3, glm::vec2(0.0f));
    std::vector<uint8_t> missed(tn, 0), suspect(tn, 0);
    const auto sourceUv = [&](size_t s, const glm::vec3& bary) {
        return source.uvs[s * 3] * bary.x + source.uvs[s * 3 + 1] * bary.y + source.uvs[s * 3 + 2] * bary.z;
    };
    const auto centroid = [&](uint32_t tri) {
        const glm::uvec3 v = source.triangles[tri];
        return (source.positions[v.x] + source.positions[v.y] + source.positions[v.z]) / 3.0f;
    };
    const bool cornersRead = parallelForPolled(tn, [&](size_t b, size_t e) {
        std::vector<uint32_t> patch;
        struct SlitEdge {
            glm::vec3 from, dir; // dir: unit
            float length;
            glm::vec3 side;      // unit, in the surface and across the edge
        };
        std::vector<SlitEdge> slitEdges;
        // Does the way from `own` (the corner's closest point on the anchor, whose middle is `inside`) to `p` cross one of
        // `slitEdges` from the anchor's side to the other, on the edge itself? A corner beyond a slit has its closest point
        // on the anchor ON the slit's edge, and a point beyond the slit's end is not across (the surface goes on there).
        const auto crossesSlit = [&](const glm::vec3& own, const glm::vec3& inside, const glm::vec3& p, float margin) {
            for (const SlitEdge& e : slitEdges) {
                const float sInside = glm::dot(inside - e.from, e.side), sOwn = glm::dot(own - e.from, e.side), sP = glm::dot(p - e.from, e.side);
                if (std::abs(sP) <= margin || sInside * sP >= 0.0f) continue; // (p on the line, or on the anchor's side)
                // where the way crosses the edge's line (at `own` when it starts on it)
                const float lambda = std::abs(sOwn) <= margin || sOwn * sInside <= 0.0f ? 0.0f : std::clamp(sOwn / (sOwn - sP), 0.0f, 1.0f);
                const float along = glm::dot(own + (p - own) * lambda - e.from, e.dir);
                if (along >= -margin && along <= e.length + margin) return true;
            }
            return false;
        };
        for (size_t t = b; t < e; ++t) {
            const TriangleBVH& tree = trees[island[t]];
            const uint32_t* first = &topo.islandTriangles[topo.islandOffsets[island[t]]];
            SurfaceHit mid;
            glm::vec3 centre(0.0f);
            uint32_t anchor = 0;
            float diam = 0.0f;
            for (int c = 0; c < 3; ++c) {
                SurfaceHit hit;
                if (!tree.closestPoint(target.positions[target.triangles[t][c]], inf, hit)) {
                    missed[t] = 1;
                    continue;
                }
                uvs[t * 3 + size_t(c)] = sourceUv(size_t(first[hit.prim]), hit.bary);
            }
            if (missed[t]) continue;
            // The face (a quad's two halves together): its centre, size, and the source triangle under it.
            const uint32_t u = target.quadPartnerAt(uint32_t(t));
            int n = 0;
            for (uint32_t h : {uint32_t(t), u}) {
                if (h == Mesh::kNoQuad) continue;
                const glm::uvec3 tv = target.triangles[h];
                centre += target.positions[tv.x] + target.positions[tv.y] + target.positions[tv.z];
                n += 3;
            }
            centre /= float(n);
            if (!tree.closestPoint(centre, inf, mid)) continue;
            anchor = first[mid.prim];
            if (!nearSlit[anchor]) continue;
            suspect[t] = 1;
            for (uint32_t h : {uint32_t(t), u}) {
                if (h == Mesh::kNoQuad) continue;
                for (int c = 0; c < 3; ++c) diam = std::max(diam, glm::length(target.positions[target.triangles[h][c]] - centre));
            }

            // The patch: triangles reached from the anchor without crossing a UV border, within reach of the face.
            const glm::uvec3 av = source.triangles[anchor];
            const float reach = 2.5f * diam;
            const auto distance = [&](uint32_t tri) { // (to the triangle itself: a big triangle's centroid is far from its edge)
                const glm::uvec3 v = source.triangles[tri];
                glm::vec3 bary;
                return glm::length(closestPointOnTriangle(centre, source.positions[v.x], source.positions[v.y], source.positions[v.z], bary) - centre);
            };
            patch.assign(1, anchor);
            for (size_t q = 0; q < patch.size() && patch.size() < 768; ++q) {
                const uint32_t tri = patch[q];
                for (uint32_t k = 0; k < 3; ++k) {
                    const uint32_t cn = tri * 3 + k, d = topo.twin[cn];
                    if (d == kNoCorner || topo.border[cn]) continue;
                    const uint32_t next = d / 3;
                    if (distance(next) > reach) continue;
                    if (std::find(patch.begin(), patch.end(), next) == patch.end()) patch.push_back(next);
                }
            }
            // The slit's edges in the patch: UV borders inside the island (the lips of a slit are the same edge twice).
            slitEdges.clear();
            for (uint32_t tri : patch)
                for (uint32_t k = 0; k < 3; ++k) {
                    const uint32_t cn = tri * 3 + k, d = topo.twin[cn];
                    if (d == kNoCorner || !topo.border[cn] || topo.island[d / 3] != topo.island[tri] || d / 3 < tri) continue;
                    const glm::uvec3 tv = source.triangles[tri];
                    const glm::vec3 from = source.positions[tv[k]], to = source.positions[tv[(k + 1) % 3]];
                    const glm::vec3 normal = glm::cross(source.positions[tv.y] - source.positions[tv.x], source.positions[tv.z] - source.positions[tv.x]);
                    const float length = glm::length(to - from);
                    if (length < 1e-12f || glm::length(normal) < 1e-20f) continue;
                    const glm::vec3 dir = (to - from) / length;
                    slitEdges.push_back({from, dir, length, glm::normalize(glm::cross(normal, dir))});
                }
            const glm::vec3 inside = centroid(anchor);
            // Each corner reads the closest point of the patch on its side of the slit: a candidate is across it when
            // the way from the corner's closest point on the anchor to the candidate's crosses one of the slit's edges.
            // (Only triangles within reach of the face are in the patch, so the far lip is there only near a slit's end.)
            for (int c = 0; c < 3; ++c) {
                const glm::vec3 x = target.positions[target.triangles[t][c]];
                glm::vec3 ownBary;
                const glm::vec3 ownAt = closestPointOnTriangle(x, source.positions[av.x], source.positions[av.y], source.positions[av.z], ownBary);
                float best = glm::length(ownAt - x);
                uvs[t * 3 + size_t(c)] = sourceUv(anchor, ownBary);
                for (uint32_t cand : patch) {
                    if (cand == anchor) continue;
                    const glm::uvec3 cv = source.triangles[cand];
                    glm::vec3 bary;
                    const glm::vec3 p = closestPointOnTriangle(x, source.positions[cv.x], source.positions[cv.y], source.positions[cv.z], bary);
                    const float d = glm::length(p - x);
                    if (d >= best - 1e-5f * diam) continue; // (a tie stays on the anchor's lip)
                    if (crossesSlit(ownAt, inside, p, 1e-4f * diam)) continue;
                    best = d;
                    uvs[t * 3 + size_t(c)] = sourceUv(cand, bary);
                }
            }
        }
    }, [&](float f) { return step(0.5f + 0.4f * f); }, 200000);
    if (!cornersRead) return false;
    if (std::find(missed.begin(), missed.end(), 1) != missed.end()) return false;

    // The corners of one vertex that a slit's lip put on the same side meet again: the lookups of neighbouring faces
    // differ by a hair (the closest point of a faceted bevel), so those within a fraction of the UV size of the faces
    // round the vertex take their mean (UV connectivity is exact equality). A split of the faces' own size is a slit.
    if (std::find(suspect.begin(), suspect.end(), 1) != suspect.end()) {
        std::vector<uint8_t> touched(target.positions.size(), 0);
        for (size_t t = 0; t < tn; ++t)
            if (suspect[t])
                for (int c = 0; c < 3; ++c) touched[target.triangles[t][c]] = 1;
        std::vector<uint32_t> corners;
        for (uint32_t c = 0; c < tn * 3; ++c)
            if (touched[target.triangles[c / 3][c % 3]]) corners.push_back(c);
        std::sort(corners.begin(), corners.end(), [&](uint32_t a, uint32_t b) {
            const uint32_t va = target.triangles[a / 3][a % 3], vb = target.triangles[b / 3][b % 3];
            return va != vb ? va < vb : a < b;
        });
        std::vector<float> lens;
        std::vector<glm::vec2> sums, centres;
        for (size_t i = 0; i < corners.size();) {
            size_t j = i;
            const uint32_t v = target.triangles[corners[i] / 3][corners[i] % 3];
            while (j < corners.size() && target.triangles[corners[j] / 3][corners[j] % 3] == v) ++j;
            centres.clear();
            sums.clear();
            lens.clear();
            for (size_t k = i; k < j; ++k)
                for (int e = 0; e < 3; ++e) {
                    const uint32_t from = corners[k] - corners[k] % 3 + uint32_t(e), to = cornerNext(from);
                    lens.push_back(glm::length(uvs[to] - uvs[from]));
                }
            std::nth_element(lens.begin(), lens.begin() + lens.size() / 2, lens.end());
            const float cell = 0.4f * lens[lens.size() / 2];
            std::vector<uint32_t> counts, label(j - i);
            for (size_t k = i; k < j; ++k) {
                const glm::vec2 uv = uvs[corners[k]];
                size_t found = centres.size();
                for (size_t g = 0; g < centres.size(); ++g)
                    if (glm::length(uv - centres[g]) <= cell) { found = g; break; }
                if (found == centres.size()) {
                    centres.push_back(uv);
                    sums.push_back(glm::vec2(0.0f));
                    counts.push_back(0);
                }
                sums[found] += uv;
                ++counts[found];
                label[k - i] = uint32_t(found);
            }
            for (size_t k = i; k < j; ++k) uvs[corners[k]] = sums[label[k - i]] / float(counts[label[k - i]]);
            i = j;
        }
    }
    target.uvs = std::move(uvs);

    // Marked seams: a target edge between two islands, or where the UVs split (a slit inside an island), is one (a
    // marked seam may run where the UVs are still continuous, which the UVs alone would not show).
    target.uvFlags.clear();
    const bool marked = source.uvFlags.size() == sn * 3 &&
                        std::any_of(source.uvFlags.begin(), source.uvFlags.end(), [](uint8_t f) { return f & kUvSeam; });
    if (marked) {
        target.uvFlags.assign(tn * 3, 0);
        const std::vector<uint32_t> twin = cornerTwins(target);
        const auto uvSplit = [&](uint32_t c, uint32_t d) {
            return target.uvs[c] != target.uvs[cornerNext(d)] || target.uvs[cornerNext(c)] != target.uvs[d];
        };
        for (uint32_t c = 0; c < twin.size(); ++c)
            if (twin[c] != kNoCorner && (island[c / 3] != island[twin[c] / 3] || uvSplit(c, twin[c]))) target.uvFlags[c] |= kUvSeam;
    }
    if (stats) {
        const UvTopology after = buildUvTopology(target);
        stats->islands = after.islandCount;
        stats->seamEdges = seamEdges(target, after);
    }
    return true;
}

bool carriesUvs(const Mesh& source, bool keepTexture) { return !source.uvs.empty() && !(hasTexture(source) && keepTexture); }

std::string carryUvsNote(const Mesh& source, Mesh& target, bool keepTexture, const UvTransferProgress& progress) {
    if (!carriesUvs(source, keepTexture)) return {};
    bool stopped = false;
    const auto ask = [&](float f) { return !(stopped = stopped || (progress && !progress(f))); };
    UvTransferStats st;
    if (!transferUvs(source, target, &st, ask)) {
        if (stopped) return {};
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
