// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/KeepMasked.h"

#include "core/FaceGroups.h"
#include "core/Parallel.h"
#include "core/QRemesh.h"
#include "core/Parts.h"
#include "core/SurfaceQuery.h"

#include <algorithm>
#include <functional>
#include <string>
#include <limits>
#include <map>
#include <unordered_map>
#include <unordered_set>

namespace sf {

std::vector<uint8_t> keepMaskedTriangles(const Mesh& mesh) {
    if (!mesh.hasMask() || mesh.mask.size() != mesh.vertexCount()) return {};
    std::vector<uint8_t> keep(mesh.triangleCount(), 0);
    for (size_t t = 0; t < keep.size(); ++t) {
        const glm::uvec3& tri = mesh.triangles[t];
        keep[t] = mesh.mask[tri.x] >= kKeepMaskedThreshold && mesh.mask[tri.y] >= kKeepMaskedThreshold &&
                  mesh.mask[tri.z] >= kKeepMaskedThreshold;
    }
    return keep;
}

Mesh unmaskedPart(const Mesh& source, const std::vector<uint8_t>& keep) {
    std::vector<uint8_t> rest(source.triangleCount(), 1);
    for (size_t t = 0; t < rest.size() && t < keep.size(); ++t) rest[t] = !keep[t];
    return extractTriangles(source, rest);
}

namespace {

uint64_t directedKey(uint32_t a, uint32_t b) { return (uint64_t(a) << 32) | b; }

// The closed loops of open edges of `tris`, each in the direction its triangle runs along it (the triangle on
// its left). An edge is open where more triangles run along it one way than the other, so an edge where the
// surface meets itself (four triangles, as voxel remeshing leaves where two parts of a model touch) is not
// open (#67: the stitch used to refuse every such surface). False when the open edges aren't a set of simple
// loops: an edge open twice over, or a vertex where two loops meet (each such vertex is added to `pinches`).
bool boundaryLoops(const std::vector<glm::uvec3>& tris, std::vector<std::vector<uint32_t>>& loops,
                   std::vector<uint32_t>* pinches = nullptr) {
    loops.clear();
    std::unordered_map<uint64_t, int> used;
    used.reserve(tris.size() * 3);
    for (const glm::uvec3& t : tris)
        for (int e = 0; e < 3; ++e)
            if (t[e] != t[(e + 1) % 3]) ++used[directedKey(t[e], t[(e + 1) % 3])];
    std::unordered_map<uint32_t, uint32_t> next;
    std::unordered_map<uint32_t, int> outs, ins;
    bool ok = true;
    for (const auto& [key, n] : used) {
        const uint32_t a = uint32_t(key >> 32), b = uint32_t(key & 0xffffffffu);
        const auto back = used.find(directedKey(b, a));
        const int open = n - (back == used.end() ? 0 : back->second);
        if (open <= 0) continue;
        if (open > 1) {
            ok = false;
            if (pinches) pinches->push_back(a);
        }
        next.emplace(a, b);
        ++outs[a];
        ++ins[b];
    }
    for (const auto& [v, n] : outs)
        if (n > 1 || ins[v] > 1) {
            ok = false;
            if (pinches) pinches->push_back(v);
        }
    if (!ok) return false;
    std::unordered_set<uint32_t> seen;
    std::vector<uint32_t> starts;
    for (const auto& [a, b] : next) starts.push_back(a);
    std::sort(starts.begin(), starts.end()); // the same loops in the same order every run
    for (uint32_t start : starts) {
        if (seen.count(start)) continue;
        std::vector<uint32_t> loop;
        uint32_t v = start;
        do {
            if (!seen.insert(v).second) return false;
            loop.push_back(v);
            const auto it = next.find(v);
            if (it == next.end()) return false;
            v = it->second;
        } while (v != start);
        if (loop.size() < 3) return false;
        loops.push_back(std::move(loop));
    }
    return true;
}

// For each point in `query`, the value of the nearest point in `points` (transferVertexAttributes' search,
// with the value carried in the colour's red channel: whole numbers come through exactly).
std::vector<float> nearestValues(std::vector<glm::vec3> points, const std::vector<float>& values, std::vector<glm::vec3> query) {
    Mesh from, to;
    from.positions = std::move(points);
    from.colors.reserve(values.size());
    for (float v : values) from.colors.emplace_back(v, 0.0f, 0.0f);
    to.positions = std::move(query);
    transferVertexAttributes(from, to);
    std::vector<float> out(to.positions.size(), -1.0f);
    for (size_t i = 0; i < out.size() && i < to.colors.size(); ++i) out[i] = to.colors[i].x;
    return out;
}

// The kept triangles as their own plain mesh (no layers, levels, paint layers or texture), and which source
// vertex each of its vertices is.
Mesh keptPiece(const Mesh& source, const std::vector<uint8_t>& keep, std::vector<uint32_t>& sourceVertex) {
    const size_t nt = source.triangleCount();
    std::vector<uint32_t> remap(source.vertexCount(), ~0u), triRemap(nt, ~0u);
    sourceVertex.clear();
    Mesh k;
    for (uint32_t t = 0; t < nt; ++t) {
        if (!keep[t]) continue;
        glm::uvec3 tri = source.triangles[t];
        for (int c = 0; c < 3; ++c) {
            uint32_t& r = remap[tri[c]];
            if (r == ~0u) {
                r = uint32_t(sourceVertex.size());
                sourceVertex.push_back(tri[c]);
            }
            tri[c] = r;
        }
        triRemap[t] = uint32_t(k.triangles.size());
        k.triangles.push_back(tri);
    }
    for (uint32_t v : sourceVertex) k.positions.push_back(source.positions[v]);
    if (source.mask.size() == source.vertexCount())
        for (uint32_t v : sourceVertex) k.mask.push_back(source.mask[v]);
    if (source.colors.size() == source.vertexCount())
        for (uint32_t v : sourceVertex) k.colors.push_back(source.colors[v]);
    for (uint32_t t = 0; t < nt; ++t) {
        if (!keep[t]) continue;
        if (source.facegroups.size() == nt) k.facegroups.push_back(source.facegroups[t]);
        if (source.hidden.size() == nt) k.hidden.push_back(source.hidden[t]);
        if (source.uvs.size() == nt * 3)
            for (int c = 0; c < 3; ++c) k.uvs.push_back(source.uvs[size_t(t) * 3 + size_t(c)]);
        if (source.quadPartners.size() == nt) {
            const uint32_t u = source.quadPartners[t];
            k.quadPartners.push_back(u < nt && triRemap[u] != ~0u ? triRemap[u] : Mesh::kNoQuad);
        }
    }
    k.sanitizeAttributes();
    return k;
}

uint64_t edgeKey(uint32_t a, uint32_t b) { return directedKey(std::min(a, b), std::max(a, b)); }

// The typical edge length of `mesh` (the median of a sample of its edges).
float typicalEdge(const Mesh& mesh) {
    std::vector<float> len;
    const size_t nt = mesh.triangleCount(), step = std::max<size_t>(1, nt / 4096);
    for (size_t t = 0; t < nt; t += step) {
        const glm::uvec3& f = mesh.triangles[t];
        len.push_back(glm::distance(mesh.positions[f.x], mesh.positions[f.y]));
    }
    if (len.empty()) return 0.0f;
    std::nth_element(len.begin(), len.begin() + std::ptrdiff_t(len.size() / 2), len.end());
    return len[len.size() / 2];
}

// gh#244: on a sparse mesh the masked area's edges are many times longer than the new surface's, and the strip
// joining them fanned one coarse corner out to 10-20 new ones; with a finely detailed mask it is the other way round
// and the cut's edge gets the same treatment. This splits the edges of `k` along its loops
// (those in `loopEdge`) down to `targetAt` (a length wanted near a point) with longest-edge bisection, which refines the triangles behind them in
// a graded band of well-shaped ones (the kept area's own shape is unchanged: every new vertex is the midpoint of
// a kept edge, so it lies on the kept surface; triangles away from the edge stay as they were), adding at most
// `maxNew` vertices. New vertices take
// the average of their edge's mask and colour and `sourceVertex` of its first end; `onHole` (vertices of the
// source's own holes) is passed to a split of an edge between two of them.
void refineKeptEdge(Mesh& k, std::vector<uint32_t>& sourceVertex, std::vector<uint8_t>& onHole,
                    std::unordered_set<uint64_t>& loopEdge, const std::function<float(const glm::vec3&)>& targetAt, size_t maxNew,
                    bool examineNew = false) {
    std::unordered_map<uint64_t, std::vector<uint32_t>> edgeTris;
    edgeTris.reserve(k.triangles.size() * 3);
    for (uint32_t t = 0; t < k.triangles.size(); ++t)
        for (int c = 0; c < 3; ++c) edgeTris[edgeKey(k.triangles[t][c], k.triangles[t][(c + 1) % 3])].push_back(t);
    const bool hasUv = k.uvs.size() == k.triangles.size() * 3, hasQuads = k.quadPartners.size() == k.triangles.size();
    auto length2 = [&](uint64_t e) {
        const glm::vec3 d = k.positions[uint32_t(e >> 32)] - k.positions[uint32_t(e & 0xffffffffu)];
        return glm::dot(d, d);
    };
    // A strict order of edges (length, then key), so every triangle has exactly one longest edge.
    auto longer = [&](uint64_t a, uint64_t b) {
        const float la = length2(a), lb = length2(b);
        return la != lb ? la > lb : a > b;
    };
    auto longestOf = [&](uint32_t t) {
        const glm::uvec3 f = k.triangles[t];
        uint64_t best = edgeKey(f.x, f.y);
        for (uint64_t e : {edgeKey(f.y, f.z), edgeKey(f.z, f.x)})
            if (longer(e, best)) best = e;
        return best;
    };
    auto unlink = [&](uint64_t e, uint32_t t) {
        auto& v = edgeTris[e];
        v.erase(std::remove(v.begin(), v.end(), t), v.end());
    };
    // Splits edge e at its midpoint and each triangle on it in two.
    auto split = [&](uint64_t e) {
        const uint32_t a = uint32_t(e >> 32), b = uint32_t(e & 0xffffffffu);
        const uint32_t m = uint32_t(k.positions.size());
        k.positions.push_back(0.5f * (k.positions[a] + k.positions[b]));
        if (k.mask.size() == m) k.mask.push_back(0.5f * (k.mask[a] + k.mask[b]));
        if (k.colors.size() == m) k.colors.push_back(0.5f * (k.colors[a] + k.colors[b]));
        sourceVertex.push_back(sourceVertex[a]);
        onHole.push_back(onHole[a] && onHole[b] && edgeTris[e].size() == 1);
        const bool addEdges = examineNew; // (a band of the surface, not a loop: the edges a split makes are looked at too)
        if (loopEdge.erase(e) || addEdges) {
            loopEdge.insert(edgeKey(a, m));
            loopEdge.insert(edgeKey(m, b));
        }
        const std::vector<uint32_t> tris = edgeTris[e];
        edgeTris.erase(e);
        for (uint32_t t : tris) {
            const glm::uvec3 f = k.triangles[t];
            int c = 0;
            while (edgeKey(f[c], f[(c + 1) % 3]) != e) ++c;
            const uint32_t u = f[c], v = f[(c + 1) % 3], w = f[(c + 2) % 3];
            const uint32_t t2 = uint32_t(k.triangles.size());
            glm::uvec3 first = f;
            first[(c + 1) % 3] = m;
            k.triangles[t] = first; // (u, m, w) in t's own corner order
            k.triangles.push_back(glm::uvec3(m, v, w));
            if (!k.facegroups.empty()) k.facegroups.push_back(k.facegroups[t]);
            if (!k.hidden.empty()) k.hidden.push_back(k.hidden[t]);
            if (hasUv) {
                const glm::vec2 uu = k.uvs[size_t(t) * 3 + size_t(c)], uv = k.uvs[size_t(t) * 3 + size_t((c + 1) % 3)],
                                uw = k.uvs[size_t(t) * 3 + size_t((c + 2) % 3)], um = 0.5f * (uu + uv);
                k.uvs[size_t(t) * 3 + size_t((c + 1) % 3)] = um;
                k.uvs.push_back(um);
                k.uvs.push_back(uv);
                k.uvs.push_back(uw);
            }
            if (hasQuads) {
                const uint32_t partner = k.quadPartners[t];
                if (partner < k.quadPartners.size()) k.quadPartners[partner] = Mesh::kNoQuad;
                k.quadPartners[t] = Mesh::kNoQuad;
                k.quadPartners.push_back(Mesh::kNoQuad);
            }
            unlink(edgeKey(v, w), t);
            edgeTris[edgeKey(v, w)].push_back(t2);
            edgeTris[edgeKey(u, m)].push_back(t);
            edgeTris[edgeKey(m, v)].push_back(t2);
            edgeTris[edgeKey(m, w)].push_back(t);
            edgeTris[edgeKey(m, w)].push_back(t2);
            if (addEdges) loopEdge.insert(edgeKey(m, w));
        }
    };
    // Rivara's refinement: an edge is split only once it is the longest of every triangle on it; a triangle where it
    // isn't has its own longest edge split first (that path of ever longer edges is short), so no sliver is made.
    auto refine = [&](uint64_t e) {
        std::vector<uint64_t> stack{e};
        while (!stack.empty()) {
            const uint64_t top = stack.back();
            const auto it = edgeTris.find(top);
            if (it == edgeTris.end() || it->second.empty()) { // (split already, on the way)
                stack.pop_back();
                continue;
            }
            uint64_t first = top;
            for (uint32_t t : it->second)
                if (const uint64_t l = longestOf(t); l != top) {
                    first = l;
                    break;
                }
            if (first != top && stack.size() < 64) {
                stack.push_back(first);
                continue;
            }
            split(top);
            stack.pop_back();
        }
    };
    auto tooLong = [&](uint64_t e) {
        const float target = targetAt(0.5f * (k.positions[uint32_t(e >> 32)] + k.positions[uint32_t(e & 0xffffffffu)]));
        return length2(e) > target * target;
    };
    // (a guard: the band needs fewer new vertices than the new surface has; past it the strip just fans, as before)
    const size_t cap = k.positions.size() + maxNew;
    for (int pass = 0; pass < 24 && k.positions.size() < cap; ++pass) {
        std::vector<uint64_t> todo;
        for (uint64_t e : loopEdge)
            if (tooLong(e)) todo.push_back(e);
        if (todo.empty()) break;
        std::sort(todo.begin(), todo.end()); // (the same result every run)
        for (uint64_t e : todo)
            if (k.positions.size() < cap && loopEdge.count(e)) refine(e);
    }
    k.sanitizeAttributes();
}

// Why one stitch failed, for stitchKeptTriangles to adjust the kept area and try again.
struct StitchFailure {
    enum Kind { None, KeptPinch, OpenEdge, Cut, Unmatched, Join } kind = None;
    std::vector<uint32_t> pinches;  // KeptPinch: source vertices where the masked area's edge touches itself
    std::vector<uint32_t> tooSmall; // Unmatched: a source vertex of each kept piece no cut was made around
};

// One stitch. `cutRings`: cut that many more rings of the new surface away round the masked area (a wider strip
// for the bridge, past spots where the new surface folds or meets itself next to the mask's edge).
bool stitchOnce(const Mesh& source, const std::vector<uint8_t>& keep, const Mesh& newSurface, Mesh& out,
                std::string& error, StitchFailure& why, int cutRings) {
    const float typ = typicalEdge(newSurface); // (of the new surface as the remesher made it: refining it below doesn't change it)
    std::vector<uint32_t> keptSource;
    Mesh kept = keptPiece(source, keep, keptSource);

    // The masked area's edge loops (in the kept piece's numbering). A loop made only of the source's own open
    // edges is a hole the source already had: it stays open. One partly on them can't be joined up.
    std::vector<std::vector<uint32_t>> keptLoops;
    {
        std::vector<uint32_t> pinches;
        if (!boundaryLoops(kept.triangles, keptLoops, &pinches)) {
            error = "The masked area's edge touches itself; smooth or grow the mask a little";
            why.kind = StitchFailure::KeptPinch;
            for (uint32_t v : pinches) why.pinches.push_back(keptSource[v]);
            return false;
        }
    }
    {
        std::unordered_set<uint64_t> sourceEdges;
        for (const glm::uvec3& t : source.triangles)
            for (int e = 0; e < 3; ++e) sourceEdges.insert(directedKey(t[e], t[(e + 1) % 3]));
        std::vector<std::vector<uint32_t>> inner;
        for (auto& loop : keptLoops) {
            size_t open = 0;
            for (size_t i = 0; i < loop.size(); ++i) {
                const uint32_t a = keptSource[loop[i]], b = keptSource[loop[(i + 1) % loop.size()]];
                open += !sourceEdges.count(directedKey(b, a));
            }
            if (open == loop.size()) continue;
            if (open > 0) {
                error = "The masked area reaches an open edge of the mesh; unmask the strip along the open edge";
                why.kind = StitchFailure::OpenEdge;
                return false;
            }
            inner.push_back(std::move(loop));
        }
        keptLoops = std::move(inner);
    }

    // Grade the kept piece's edge down to the new surface's spacing (gh#244), then find its loops again.
    if (const float target = 1.5f * typ; target > 0.0f && !keptLoops.empty()) {
        std::unordered_set<uint64_t> loopEdge;
        for (const auto& loop : keptLoops)
            for (size_t i = 0; i < loop.size(); ++i) loopEdge.insert(edgeKey(loop[i], loop[(i + 1) % loop.size()]));
        std::vector<uint8_t> onHole(kept.vertexCount(), 1);
        for (const auto& loop : keptLoops)
            for (uint32_t v : loop) onHole[v] = 0;
        // (vertices inside the kept area are flagged too; a split only marks a vertex that lies on an open edge
        // between two flagged ones, which a loop of the masked area's edge never has)
        refineKeptEdge(kept, keptSource, onHole, loopEdge, [target](const glm::vec3&) { return target; },
                       std::max<size_t>(newSurface.vertexCount(), 1024));
        std::vector<std::vector<uint32_t>> all;
        if (!boundaryLoops(kept.triangles, all)) {
            error = "Couldn't cut the remeshed surface cleanly around the mask";
            why.kind = StitchFailure::Cut;
            return false;
        }
        keptLoops.clear();
        for (auto& loop : all)
            if (std::any_of(loop.begin(), loop.end(), [&](uint32_t v) { return !onHole[v]; })) keptLoops.push_back(std::move(loop));
    }

    // gh#244 follow-up: a kept edge much finer than the new polygons (a mask over Dynamic topology's small triangles, at a
    // Resolution that makes voxels many times larger) is a voxel or two from the cut, so the strip between them is a row
    // of long thin triangles, however evenly the cut's edge is graded. The new surface is refined first towards the kept
    // edge, its triangles shrinking from the voxel's size to the kept edge's spacing over about a voxel and a half
    // (midpoint splits: the surface is unchanged), and the cut is made within 0.4 of the kept spacing of the edge, so the strip is
    // a row of even triangles instead of long thin ones.
    Mesh refined;
    std::vector<float> keptEdgeLen;
    SegmentBVH keptEdges;
    {
        std::vector<glm::vec3> ea, eb;
        for (const auto& loop : keptLoops)
            for (size_t i = 0; i < loop.size(); ++i) {
                ea.push_back(kept.positions[loop[i]]);
                eb.push_back(kept.positions[loop[(i + 1) % loop.size()]]);
                keptEdgeLen.push_back(glm::distance(ea.back(), eb.back()));
            }
        keptEdges.build(std::move(ea), std::move(eb));
    }
    const float fineBelow = 0.6f * typ, grade = 0.6f;
    // (the cut's band below: the new surface keeps a vertex 0.4 spacings from the edge only where it has been refined to such a spacing)
    // The length wanted at p: the nearest kept edge's spacing (1.5 times it) growing with the distance from it, up to
    // the new surface's own; 1e30 where the kept edge isn't much finer than that.
    const auto fineTargetAt = [&](const glm::vec3& p) {
        SurfaceHit hit;
        if (keptEdges.empty() || !keptEdges.closestPoint(p, 2.0f * typ, hit)) return 1e30f;
        const float len = keptEdgeLen[hit.prim];
        if (len >= fineBelow) return 1e30f;
        return std::min(typ, std::max(1.5f * len, 0.1f * typ) + grade * hit.distance);
    };
    if (!keptEdges.empty() && std::any_of(keptEdgeLen.begin(), keptEdgeLen.end(), [&](float l) { return l < fineBelow; })) {
        refined = newSurface;
        std::unordered_set<uint64_t> look;
        std::unordered_set<uint64_t> seen;
        for (const glm::uvec3& f : refined.triangles)
            for (int c = 0; c < 3; ++c) {
                const uint64_t e = edgeKey(f[c], f[(c + 1) % 3]);
                if (!seen.insert(e).second) continue;
                if (fineTargetAt(0.5f * (refined.positions[f[c]] + refined.positions[f[(c + 1) % 3]])) < 1e29f) look.insert(e);
            }
        std::vector<uint32_t> noSource(refined.vertexCount(), 0);
        std::vector<uint8_t> noHole(refined.vertexCount(), 0);
        refineKeptEdge(refined, noSource, noHole, look, fineTargetAt, std::min(48 * keptEdgeLen.size(), 2 * newSurface.vertexCount()) + 4096, true);
    }
    const Mesh& remeshed = refined.vertexCount() ? refined : newSurface;

    // Cut the new surface away over the masked area: every new triangle with a corner whose nearest point of the
    // source lies on a kept triangle (so the cut follows the kept piece's edge a new polygon away), and the other
    // half of any quad cut in two. (gh#244: by nearest source VERTEX, on a sparse mesh the cut reached half a
    // coarse polygon past the mask's edge, and narrow unmasked strips were cut away whole.)
    // A new vertex within `band` of the kept area's edge goes too: the cut's edge is then an even offset of the
    // mask's edge (a lone vertex a hair over the edge made a slot the strip folded into).
    std::vector<uint8_t> overKept(remeshed.vertexCount(), 0), nearEdge(remeshed.vertexCount(), 0);
    {
        TriangleBVH bvh;
        bvh.build(source);
        const float band = typ;
        const AABB box = source.bounds();
        const float far = box.valid() ? 2.0f * glm::length(box.extent()) + 1.0f : 1e30f;
        parallelFor(remeshed.vertexCount(), [&](size_t b, size_t e) {
            for (size_t v = b; v < e; ++v) {
                SurfaceHit hit;
                overKept[v] = bvh.closestPoint(remeshed.positions[v], far, hit) && hit.prim < keep.size() && keep[hit.prim];
                // (within a voxel of a kept edge as coarse as the new surface; closer to a finer one, where the new surface was refined)
                nearEdge[v] = overKept[v];
                if (!nearEdge[v] && !keptEdges.empty() && keptEdges.closestPoint(remeshed.positions[v], band, hit)) {
                    const float len = keptEdgeLen[hit.prim];
                    nearEdge[v] = len >= fineBelow || hit.distance <= 0.4f * len;
                }
            }
        });
    }
    const size_t rt = remeshed.triangleCount();
    std::vector<uint8_t> stay(rt, 1);
    for (size_t t = 0; t < rt; ++t) {
        const glm::uvec3& tri = remeshed.triangles[t];
        if (nearEdge[tri.x] || nearEdge[tri.y] || nearEdge[tri.z]) stay[t] = 0;
    }
    auto dropHalfQuads = [&] {
        if (remeshed.quadPartners.size() != rt) return;
        for (size_t t = 0; t < rt; ++t) {
            const uint32_t u = remeshed.quadPartners[t];
            if (u < rt && !stay[u]) stay[t] = 0;
        }
    };
    dropHalfQuads();
    for (int ring = 0; ring < cutRings; ++ring) {
        std::vector<uint8_t> cutCorner(remeshed.vertexCount(), 0);
        for (size_t t = 0; t < rt; ++t)
            if (!stay[t])
                for (int c = 0; c < 3; ++c) cutCorner[remeshed.triangles[t][c]] = 1;
        for (size_t t = 0; t < rt; ++t) {
            const glm::uvec3& tri = remeshed.triangles[t];
            if (cutCorner[tri.x] || cutCorner[tri.y] || cutCorner[tri.z]) stay[t] = 0;
        }
        dropHalfQuads();
    }
    // Smooth the cut's edge (gh#244): a new triangle sticking out into the cut (two of its edges on it) goes, and a
    // notch or slot one triangle wide (every corner on the surface that stays, none near the kept edge) comes back,
    // so the strip below doesn't fan into a slot and fold over. A convex corner of a quad staircase (a quad's tip on
    // the edge, its diagonal running inward from the tip: Quad Remesh) has the diagonal flipped and the tip's half
    // cut, so the edge is chamfered there instead of stepping back against the strip.
    Mesh flipped; // (the new surface with flipped diagonals, made at the first flip)
    const Mesh* surf = &remeshed;
    for (int pass = 0; pass < 8; ++pass) {
        std::vector<uint8_t> cutCorner(remeshed.vertexCount(), 0);
        for (size_t t = 0; t < rt; ++t)
            if (!stay[t])
                for (int c = 0; c < 3; ++c) cutCorner[surf->triangles[t][c]] = 1;
        std::vector<uint32_t> band;
        for (size_t t = 0; t < rt; ++t) {
            const glm::uvec3& tri = surf->triangles[t];
            if (cutCorner[tri.x] || cutCorner[tri.y] || cutCorner[tri.z]) band.push_back(uint32_t(t));
        }
        std::unordered_map<uint64_t, std::vector<uint32_t>> edgeTris;
        edgeTris.reserve(band.size() * 3);
        for (uint32_t t : band)
            for (int c = 0; c < 3; ++c) edgeTris[edgeKey(surf->triangles[t][c], surf->triangles[t][(c + 1) % 3])].push_back(t);
        std::vector<uint8_t> stayCorner(remeshed.vertexCount(), 0);
        for (uint32_t t : band)
            if (stay[t])
                for (int c = 0; c < 3; ++c) stayCorner[surf->triangles[t][c]] = 1;
        bool changed = false;
        for (uint32_t t : band) {
            // (a triangle at a time: a quad cut in two here just loses its pairing, as extractTriangles does)
            const glm::uvec3& tri = surf->triangles[t];
            int against = 0; // edges shared with a triangle of the other kind
            for (int c = 0; c < 3; ++c)
                for (uint32_t w : edgeTris[edgeKey(tri[c], tri[(c + 1) % 3])])
                    if (w != t && stay[w] != stay[t]) {
                        ++against;
                        break;
                    }
            if (stay[t]) {
                if (against >= 2) { // sticking out into the cut
                    stay[t] = 0;
                    changed = true;
                }
                continue;
            }
            // A notch or a slot one triangle wide: every corner is on the surface that stays.
            if (stayCorner[tri.x] && stayCorner[tri.y] && stayCorner[tri.z] && !nearEdge[tri.x] && !nearEdge[tri.y] &&
                !nearEdge[tri.z]) {
                stay[t] = 1;
                changed = true;
            }
        }
        if (remeshed.uvs.empty() && remeshed.quadPartners.size() == rt) { // (per-corner UVs would need moving too)
            std::unordered_map<uint32_t, std::vector<uint32_t>> stayAt; // loop vertex -> its staying triangles
            for (uint32_t t : band)
                if (stay[t])
                    for (int c = 0; c < 3; ++c)
                        if (cutCorner[surf->triangles[t][c]]) stayAt[surf->triangles[t][c]].push_back(t);
            std::vector<uint32_t> corners;
            for (const auto& [v, ts] : stayAt)
                if (ts.size() == 2) corners.push_back(v);
            std::sort(corners.begin(), corners.end()); // (the same result every run)
            std::unordered_set<uint32_t> touched;
            for (uint32_t v : corners) {
                const uint32_t t1 = stayAt[v][0], t2 = stayAt[v][1];
                // (the two halves of one quad, as the remesher made it: a flipped pair is no longer one, so never flips back)
                if (touched.count(t1) || touched.count(t2) || surf->quadPartners.size() != rt || surf->quadPartners[t1] != t2)
                    continue;
                const glm::uvec3 f1 = surf->triangles[t1], f2 = surf->triangles[t2];
                int c1 = 0;
                while (f1[c1] != v) ++c1;
                const uint32_t p = f1[(c1 + 1) % 3], q = f1[(c1 + 2) % 3];
                // The shared edge (v, w): t1 = (v, a, w) or (v, w, a); the quad round v is then v a w b or v b w a.
                auto has = [&](const glm::uvec3& f, uint32_t x) { return f.x == x || f.y == x || f.z == x; };
                const bool qShared = has(f2, q), pShared = has(f2, p);
                if (qShared == pShared) continue;
                const uint32_t w = qShared ? q : p, a = qShared ? p : q;
                uint32_t b = ~0u;
                for (int c = 0; c < 3; ++c)
                    if (f2[c] != v && f2[c] != w) b = f2[c];
                if (b == ~0u || b == a) continue;
                const uint32_t quad[4] = {v, qShared ? a : b, w, qShared ? b : a};
                // Only a convex quad: v and w on either side of the new diagonal.
                const auto& P = surf->positions;
                const glm::vec3 n = glm::cross(P[f1.y] - P[f1.x], P[f1.z] - P[f1.x]) + glm::cross(P[f2.y] - P[f2.x], P[f2.z] - P[f2.x]);
                auto side = [&](uint32_t x) { return glm::dot(glm::cross(P[quad[3]] - P[quad[1]], P[x] - P[quad[1]]), n); };
                if (side(v) * side(w) >= 0.0f) continue;
                if (surf != &flipped) {
                    flipped = remeshed;
                    surf = &flipped;
                }
                flipped.triangles[t1] = glm::uvec3(quad[1], quad[2], quad[3]);
                flipped.triangles[t2] = glm::uvec3(quad[3], quad[0], quad[1]);
                if (flipped.quadPartners.size() == rt)
                    for (uint32_t t : {t1, t2}) {
                        const uint32_t u = flipped.quadPartners[t];
                        if (u < rt && flipped.quadPartners[u] == t) flipped.quadPartners[u] = Mesh::kNoQuad;
                        flipped.quadPartners[t] = Mesh::kNoQuad;
                    }
                stay[t1] = 1;
                stay[t2] = 0;
                touched.insert(t1);
                touched.insert(t2);
                changed = true;
            }
        }
        if (!changed) break;
    }
    // Where the cut leaves two open loops meeting at a vertex (or runs along a spot where the new surface meets
    // itself), cut the triangles around it too.
    for (int pass = 0; pass < 32; ++pass) {
        std::vector<glm::uvec3> stayed;
        for (size_t t = 0; t < rt; ++t)
            if (stay[t]) stayed.push_back(surf->triangles[t]);
        std::vector<std::vector<uint32_t>> loops;
        std::vector<uint32_t> pinches;
        if (boundaryLoops(stayed, loops, &pinches) || pinches.empty()) break;
        const std::unordered_set<uint32_t> pinch(pinches.begin(), pinches.end());
        for (size_t t = 0; t < rt; ++t) {
            const glm::uvec3& tri = surf->triangles[t];
            if (pinch.count(tri.x) || pinch.count(tri.y) || pinch.count(tri.z)) stay[t] = 0;
        }
    }

    // Match each of the kept piece's loops with the cut's loop around it (the cut's loop whose points are
    // mostly nearest to it). A small leftover piece of the new surface with a loop nothing matches (a sliver
    // inside the masked area) is dropped; anything else that doesn't match up is reported.
    Mesh rest;
    std::vector<std::vector<uint32_t>> restLoops;
    std::vector<int> match(keptLoops.size(), -1);
    for (int attempt = 0; attempt < 2; ++attempt) {
        rest = extractTriangles(*surf, stay);
        rest.layers.clear();
        rest.base.clear();
        if (!boundaryLoops(rest.triangles, restLoops)) {
            error = "Couldn't cut the remeshed surface cleanly around the mask";
            why.kind = StitchFailure::Cut;
            return false;
        }
        std::vector<glm::vec3> keptPoints, restPoints;
        std::vector<float> keptLoopId;
        for (size_t l = 0; l < keptLoops.size(); ++l)
            for (uint32_t v : keptLoops[l]) {
                keptPoints.push_back(kept.positions[v]);
                keptLoopId.push_back(float(l));
            }
        for (const auto& loop : restLoops)
            for (uint32_t v : loop) restPoints.push_back(rest.positions[v]);
        const std::vector<float> nearestLoop =
            keptPoints.empty() ? std::vector<float>(restPoints.size(), -1.0f) : nearestValues(keptPoints, keptLoopId, restPoints);
        std::vector<int> votedFor(restLoops.size(), -1);
        std::vector<uint8_t> voted(keptLoops.size(), 0); // a cut's loop runs near it at all
        size_t at = 0;
        for (size_t r = 0; r < restLoops.size(); ++r) {
            std::map<int, size_t> votes;
            for (size_t i = 0; i < restLoops[r].size(); ++i) {
                const int id = int(nearestLoop[at++]);
                ++votes[id];
                if (id >= 0 && size_t(id) < voted.size()) voted[size_t(id)] = 1;
            }
            size_t best = 0;
            for (const auto& [id, n] : votes)
                if (id >= 0 && n > best) {
                    best = n;
                    votedFor[r] = id;
                }
        }
        std::fill(match.begin(), match.end(), -1);
        for (size_t r = 0; r < restLoops.size(); ++r) {
            const int k = votedFor[r];
            if (k >= 0 && (match[size_t(k)] < 0 || restLoops[r].size() > restLoops[size_t(match[size_t(k)])].size()))
                match[size_t(k)] = int(r);
        }
        std::vector<uint8_t> matched(restLoops.size(), 0);
        for (int r : match)
            if (r >= 0) matched[size_t(r)] = 1;
        if (std::find(match.begin(), match.end(), -1) != match.end()) {
            // No cut's loop of its own: a masked spot smaller than the new surface's polygons (no new vertex lies
            // nearest to it, so nothing was cut around it), or two masked areas so close that one cut opened
            // round both.
            error = "Part of the mask is too thin for this resolution";
            why.kind = StitchFailure::Unmatched;
            for (size_t l = 0; l < keptLoops.size(); ++l)
                if (match[l] < 0 && !voted[l]) why.tooSmall.push_back(keptSource[keptLoops[l][0]]);
            return false;
        }
        if (std::find(matched.begin(), matched.end(), 0) == matched.end()) break;
        if (attempt == 1) {
            error = "Couldn't match the remeshed surface to the mask's edge";
            why.kind = StitchFailure::Unmatched;
            return false;
        }
        // Leftover loops: drop the small pieces of the new surface they belong to, then look again.
        std::vector<uint32_t> parent(rest.vertexCount());
        for (uint32_t v = 0; v < parent.size(); ++v) parent[v] = v;
        auto find = [&](uint32_t v) {
            while (parent[v] != v) v = parent[v] = parent[parent[v]];
            return v;
        };
        for (const glm::uvec3& t : rest.triangles) {
            parent[find(t.y)] = find(t.x);
            parent[find(t.z)] = find(t.x);
        }
        std::unordered_map<uint32_t, size_t> pieceTris;
        for (const glm::uvec3& t : rest.triangles) ++pieceTris[find(t.x)];
        std::unordered_set<uint32_t> neededPieces, strayPieces;
        for (size_t r = 0; r < restLoops.size(); ++r) (matched[r] ? neededPieces : strayPieces).insert(find(restLoops[r][0]));
        for (uint32_t p : strayPieces)
            if (neededPieces.count(p) || pieceTris[p] * 10 > rest.triangleCount()) {
                error = "Couldn't match the remeshed surface to the mask's edge";
                why.kind = StitchFailure::Unmatched;
                return false;
            }
        // Map the stray pieces back to the remeshed triangles (extractTriangles keeps the order).
        size_t r = 0;
        for (size_t t = 0; t < rt; ++t)
            if (stay[t] && strayPieces.count(find(rest.triangles[r++].x))) stay[t] = 0;
    }

    // A finely detailed mask at a low Resolution: the kept piece's edge is denser than the cut's, and the strip would
    // fan each new corner out to a dozen kept ones. Grade the cut's edge down to the kept edge's spacing (the
    // same bisection as for the kept piece, on the new surface), so the two sides of the strip match. Each cut
    // loop keeps its place: new vertices only join the loops, and the old vertices say which is which.
    // Only where the mask's edge is well under a new polygon (0.6 of it): where the two are alike the strip is even
    // already, and splitting the cut's edge there only adds corners to the new surface.
    if (const float floorLen = 0.1f * typ; floorLen > 0.0f && !keptLoops.empty()) {
        std::vector<glm::vec3> ea, eb;
        std::vector<float> len;
        size_t keptLoopVertices = 0;
        for (const auto& loop : keptLoops)
            for (size_t i = 0; i < loop.size(); ++i) {
                ea.push_back(kept.positions[loop[i]]);
                eb.push_back(kept.positions[loop[(i + 1) % loop.size()]]);
                len.push_back(glm::distance(ea.back(), eb.back()));
            }
        keptLoopVertices = ea.size();
        SegmentBVH keptEdges;
        keptEdges.build(std::move(ea), std::move(eb));
        const auto targetAt = [&](const glm::vec3& p) {
            SurfaceHit hit;
            if (!keptEdges.closestPoint(p, 1e30f, hit)) return 1e30f;
            if (len[hit.prim] >= 0.6f * typ) return 1e30f;
            return std::max(1.5f * len[hit.prim], floorLen);
        };
        Mesh graded = rest;
        std::unordered_set<uint64_t> loopEdge;
        std::vector<int> oldLoop(rest.vertexCount(), -1);
        for (size_t r = 0; r < restLoops.size(); ++r)
            for (size_t i = 0; i < restLoops[r].size(); ++i) {
                loopEdge.insert(edgeKey(restLoops[r][i], restLoops[r][(i + 1) % restLoops[r].size()]));
                oldLoop[restLoops[r][i]] = int(r);
            }
        std::vector<uint32_t> noSource(rest.vertexCount(), 0);
        std::vector<uint8_t> noHole(rest.vertexCount(), 0);
        refineKeptEdge(graded, noSource, noHole, loopEdge, targetAt, 4 * keptLoopVertices + 1024);
        std::vector<std::vector<uint32_t>> gradedLoops;
        std::vector<int> where(restLoops.size(), -1);
        bool ok = graded.vertexCount() > rest.vertexCount() && boundaryLoops(graded.triangles, gradedLoops) &&
                  gradedLoops.size() == restLoops.size();
        for (size_t r = 0; ok && r < gradedLoops.size(); ++r) {
            int id = -1;
            for (uint32_t v : gradedLoops[r])
                if (v < oldLoop.size() && oldLoop[v] >= 0) {
                    id = oldLoop[v];
                    break;
                }
            ok = id >= 0 && where[size_t(id)] < 0;
            if (ok) where[size_t(id)] = int(r);
        }
        if (ok) {
            for (int& m : match) m = where[size_t(m)];
            rest = std::move(graded);
            restLoops = std::move(gradedLoops);
        }
    }

    Mesh merged = mergeMeshes({&kept, &rest});
    const uint32_t offset = uint32_t(kept.vertexCount());
    const size_t keptTris = kept.triangleCount();
    const uint32_t bridgeGroup = merged.facegroups.size() > keptTris ? merged.facegroups[keptTris] : 0u;
    const size_t joinStart = merged.triangleCount(); // (the bridge triangles are appended from here)
    std::vector<glm::uvec3> bridge;
    for (size_t l = 0; l < keptLoops.size(); ++l) {
        const auto& P = keptLoops[l];
        const auto& Q = restLoops[size_t(match[l])];
        // The cut's loop runs the other way round the gap: walk it backwards from its point nearest P's start.
        size_t j0 = 0;
        float bestD = std::numeric_limits<float>::max();
        for (size_t j = 0; j < Q.size(); ++j) {
            const float d = glm::distance(kept.positions[P[0]], rest.positions[Q[j]]);
            if (d < bestD) {
                bestD = d;
                j0 = j;
            }
        }
        const size_t n = P.size(), m = Q.size();
        auto p = [&](size_t i) { return P[i % n]; };
        auto s = [&](size_t k) { return Q[(j0 + m - (k % m)) % m] + offset; };
        auto pos = [&](uint32_t v) { return merged.positions[v]; };
        // Zip the two loops together, each step taking the shorter new diagonal, unless that makes a sliver (an
        // angle under 6 degrees, at an inner corner of the mask's edge) and the other doesn't. Every triangle runs
        // along both loops the opposite way to the surfaces they edge, so the result stays consistently wound.
        auto sliver = [&](uint32_t a, uint32_t b, uint32_t c) {
            const glm::vec3 q[3] = {pos(a), pos(b), pos(c)};
            for (int e = 0; e < 3; ++e) {
                const glm::vec3 u = q[(e + 1) % 3] - q[e], v = q[(e + 2) % 3] - q[e];
                if (glm::dot(u, v) > 0.9945f * glm::length(u) * glm::length(v)) return true; // (cos 6 degrees)
            }
            return false;
        };
        size_t i = 0, k = 0;
        while (i < n || k < m) {
            bool advanceP =
                k >= m || (i < n && glm::distance(pos(p(i + 1)), pos(s(k))) <= glm::distance(pos(p(i)), pos(s(k + 1))));
            if (i < n && k < m) {
                const bool sliverP = sliver(p(i + 1), p(i), s(k)), sliverQ = sliver(s(k), s(k + 1), p(i));
                if (sliverP != sliverQ) advanceP = sliverQ;
            }
            if (advanceP) {
                bridge.emplace_back(p(i + 1), p(i), s(k));
                ++i;
            } else {
                bridge.emplace_back(s(k), s(k + 1), p(i));
                ++k;
            }
        }
    }
    for (const glm::uvec3& t : bridge) {
        merged.triangles.push_back(t);
        if (!merged.facegroups.empty()) merged.facegroups.push_back(bridgeGroup);
        if (!merged.hidden.empty()) merged.hidden.push_back(0);
        if (!merged.uvs.empty()) merged.uvs.insert(merged.uvs.end(), 3, glm::vec2(0.0f));
        if (!merged.quadPartners.empty()) merged.quadPartners.push_back(Mesh::kNoQuad);
    }
    // A bridge triangle is as hidden as the source surface nearest it (#244), not shown by default.
    if (source.hasHidden() && merged.hidden.size() == merged.triangleCount() && merged.triangleCount() > joinStart) {
        TriangleBVH tree;
        if (tree.build(source.positions, source.triangles) && !tree.empty()) {
            const float reach = glm::length(source.bounds().extent()) * 2.0f;
            for (size_t t = joinStart; t < merged.triangleCount(); ++t) {
                const glm::uvec3 a = merged.triangles[t];
                SurfaceHit hit;
                const glm::vec3 c = (merged.positions[a.x] + merged.positions[a.y] + merged.positions[a.z]) / 3.0f;
                merged.hidden[t] = tree.closestPoint(c, reach, hit) && source.triangleHidden(hit.prim) ? 1 : 0;
            }
        }
    }
    merged.sanitizeAttributes();
    merged.rebuildTopology();
    merged.recomputeAllNormals();

    // The join must not add defects: the result may only meet itself where the new surface or the kept piece
    // already did (voxel remeshing leaves such spots where parts of a model touch), and stays closed when the
    // source was.
    const TopologyReport after = topologyReport(merged), restReport = topologyReport(rest), keptReport = topologyReport(kept);
    if (after.nonManifoldEdges > restReport.nonManifoldEdges + keptReport.nonManifoldEdges ||
        after.nonManifoldVertices > restReport.nonManifoldVertices + keptReport.nonManifoldVertices ||
        (topologyReport(source).boundaryEdges == 0 && after.boundaryEdges != 0)) {
        error = "Couldn't join the masked area to the remeshed surface cleanly";
        why.kind = StitchFailure::Join;
        return false;
    }
    out = std::move(merged);
    return true;
}

// Every triangle of `keep` connected (through shared corners) to one with a corner in `seeds`, unkept.
void dropPieces(const Mesh& source, std::vector<uint8_t>& keep, const std::vector<uint32_t>& seeds) {
    std::vector<uint32_t> parent(source.vertexCount());
    for (uint32_t v = 0; v < parent.size(); ++v) parent[v] = v;
    auto find = [&](uint32_t v) {
        while (parent[v] != v) v = parent[v] = parent[parent[v]];
        return v;
    };
    for (size_t t = 0; t < keep.size(); ++t)
        if (keep[t]) {
            const glm::uvec3& tri = source.triangles[t];
            parent[find(tri.y)] = find(tri.x);
            parent[find(tri.z)] = find(tri.x);
        }
    std::unordered_set<uint32_t> drop;
    for (uint32_t v : seeds) drop.insert(find(v));
    for (size_t t = 0; t < keep.size(); ++t)
        if (keep[t] && drop.count(find(source.triangles[t].x))) keep[t] = 0;
}

// Morphological closing of the kept area by `rings` rings of vertices (grown, then shrunk back): gaps and notches
// up to about 2 x rings edges across are filled with the source's own triangles, the rest of the edge stays.
void closeKept(const Mesh& source, std::vector<uint8_t>& keep, int rings) {
    const size_t nv = source.vertexCount();
    std::vector<uint8_t> in(nv, 0), next(nv, 0);
    for (size_t t = 0; t < keep.size(); ++t)
        if (keep[t])
            for (int c = 0; c < 3; ++c) in[source.triangles[t][c]] = 1;
    for (int pass = 0; pass < 2 * rings; ++pass) {
        const bool grow = pass < rings;
        for (uint32_t v = 0; v < nv; ++v) {
            uint8_t x = in[v];
            for (uint32_t n : source.neighbors(v)) x = grow ? uint8_t(x | in[n]) : uint8_t(x & in[n]);
            next[v] = x;
        }
        in.swap(next);
    }
    for (size_t t = 0; t < keep.size(); ++t) {
        const glm::uvec3& tri = source.triangles[t];
        if (in[tri.x] && in[tri.y] && in[tri.z]) keep[t] = 1;
    }
}

// A mask a brush drew, or one Dynamic topology split and moved vertices of, holds in-between values that no longer follow
// the surface they sit on: the 0.5 contour zigzags at the scale of the source's edges, and when those are much finer than
// the new polygons the strip joining it to the new surface fans and folds along every zigzag. The in-between values are
// smoothed over about one new polygon (a Laplacian pass per squared ratio of the new edge to the source's, at most 150; the 0
// and 1 vertices held), the triangles whose corners were in between are chosen again, and all others stay as they were. A mask
// with no in-between values (or a source as coarse as the new surface) is unchanged. `keep` is only tidied when it is the
// mask's own (keepMaskedTriangles).
void tidyKeptEdge(const Mesh& source, std::vector<uint8_t>& keep, float newEdge) {
    const size_t nv = source.vertexCount(), nt = source.triangleCount();
    if (!source.hasMask() || source.mask.size() != nv || keep != keepMaskedTriangles(source)) return;
    const float srcEdge = typicalEdge(source);
    if (!(srcEdge > 0.0f) || !(newEdge > 2.0f * srcEdge)) return;
    const int passes = std::min(150, int(std::lround((newEdge / srcEdge) * (newEdge / srcEdge))));
    std::vector<uint32_t> soft;
    for (uint32_t v = 0; v < nv; ++v)
        if (source.mask[v] > 0.0f && source.mask[v] < 1.0f) soft.push_back(v);
    if (soft.empty() || passes < 2) return;
    std::vector<float> f = source.mask, next = source.mask;
    for (int pass = 0; pass < passes; ++pass) { // (Jacobi: each pass reads `f` and writes `next`, so it splits over the vertices)
        parallelFor(soft.size(), [&](size_t b, size_t e) {
            for (size_t i = b; i < e; ++i) {
                const uint32_t v = soft[i];
                float sum = 0.0f;
                size_t n = 0;
                for (uint32_t w : source.neighbors(v)) {
                    sum += f[w];
                    ++n;
                }
                next[v] = n ? sum / float(n) : f[v];
            }
        });
        for (uint32_t v : soft) f[v] = next[v];
    }
    std::vector<uint8_t> inBetween(nv, 0);
    for (uint32_t v : soft) inBetween[v] = 1;
    for (size_t t = 0; t < nt; ++t) {
        const glm::uvec3& tri = source.triangles[t];
        if (inBetween[tri.x] || inBetween[tri.y] || inBetween[tri.z])
            keep[t] = f[tri.x] >= kKeepMaskedThreshold && f[tri.y] >= kKeepMaskedThreshold && f[tri.z] >= kKeepMaskedThreshold;
    }
}

} // namespace

bool stitchKeptTriangles(const Mesh& source, const std::vector<uint8_t>& keepIn, const Mesh& remeshed, Mesh& out,
                         std::string& error, std::string* note, std::vector<uint8_t>* used) {
    const size_t nt = source.triangleCount();
    if (keepIn.size() != nt || std::find(keepIn.begin(), keepIn.end(), 1) == keepIn.end()) {
        error = "Nothing is masked";
        return false;
    }
    // A mask edge the stitch can't follow is tidied and tried again (#67): where the edge touches itself, the
    // triangles at that corner are remeshed; masked spots smaller than the new polygons are remeshed with the
    // rest; a join that folds gets a wider cut (1, then 2 more rings of the new surface); narrow gaps and notches
    // between masked areas are kept too (a closing of 1, 2, then 4 rings).
    std::vector<uint8_t> keep = keepIn;
    tidyKeptEdge(source, keep, typicalEdge(remeshed));
    if (std::find(keep.begin(), keep.end(), 1) == keep.end()) keep = keepIn; // (a small soft spot smoothed away: as it was)
    StitchFailure first;
    size_t pinchFixes = 0;
    int rings = 0, cutRings = 0;
    for (int attempt = 0; attempt < 24; ++attempt) {
        StitchFailure why;
        std::string err;
        if (stitchOnce(source, keep, remeshed, out, err, why, cutRings)) {
            if (used) *used = keep;
            if (note) {
                size_t added = 0, removed = 0;
                for (size_t t = 0; t < nt; ++t) {
                    added += keep[t] && !keepIn[t];
                    removed += !keep[t] && keepIn[t];
                }
                note->clear();
                if (added || removed) {
                    *note = "the mask's edge was tidied to fit the new surface (";
                    if (added) *note += std::to_string(added) + " triangles in narrow gaps kept";
                    if (added && removed) *note += ", ";
                    if (removed) *note += std::to_string(removed) + " triangles at tight corners or small spots remeshed";
                    *note += ")";
                }
            }
            return true;
        }
        if (first.kind == StitchFailure::None) {
            first = why;
            error = err;
        }
        bool changed = false;
        if (why.kind == StitchFailure::KeptPinch && !why.pinches.empty() && pinchFixes < 8) {
            const std::unordered_set<uint32_t> pinch(why.pinches.begin(), why.pinches.end());
            for (size_t t = 0; t < nt; ++t) {
                const glm::uvec3& tri = source.triangles[t];
                if (keep[t] && (pinch.count(tri.x) || pinch.count(tri.y) || pinch.count(tri.z))) {
                    keep[t] = 0;
                    changed = true;
                }
            }
            ++pinchFixes;
        } else if (why.kind == StitchFailure::Unmatched && !why.tooSmall.empty()) {
            dropPieces(source, keep, why.tooSmall);
            changed = true;
        } else if ((why.kind == StitchFailure::Join || why.kind == StitchFailure::Cut) && cutRings < 2) {
            ++cutRings;
            changed = true;
        } else if (why.kind != StitchFailure::OpenEdge && rings < 4) {
            rings = rings ? rings * 2 : 1;
            const std::vector<uint8_t> before = keep;
            closeKept(source, keep, rings);
            changed = keep != before;
        }
        if (!changed) break;
        if (std::find(keep.begin(), keep.end(), 1) == keep.end()) break;
        if (std::find(keep.begin(), keep.end(), 0) == keep.end()) break;
    }
    // Still no clean join: say what to change.
    switch (first.kind) {
    case StitchFailure::KeptPinch:
        error = "The masked area's edge touches itself (" + std::to_string(first.pinches.size()) +
                (first.pinches.size() == 1 ? " place" : " places") +
                "); blur the mask (Tool > Masking > Blur) or grow it by 2 passes, then try again";
        break;
    case StitchFailure::OpenEdge:
        break; // (its own message says what to do)
    case StitchFailure::Unmatched:
        error = "Two masked areas are too close together, one is too small for this resolution, or the mask runs inside "
                "another part of the model; grow the mask by 2-3 passes (Tool > Masking > Grow) to join them, unmask the "
                "small spots, or unmask where the parts overlap";
        break;
    default:
        error = "Couldn't join the masked area to the remeshed surface; blur the mask (Tool > Masking > Blur) so its "
                "edge is smoother, or grow it by 2 passes, then try again";
        break;
    }
    return false;
}

} // namespace sf
