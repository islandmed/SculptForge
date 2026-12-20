// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The Boolean preview in the view (App.h, boolPreview_). While two or more shown Parts have a Boolean, the view draws their
// result in their place. The result is worked out on another thread from copies of the Parts' shapes, whenever any of
// them changes (its history, its place, its Boolean, or its vertices this frame). While a stroke or a gizmo drag
// changes an operand, runs follow it back to back when they are quick (live); when the last one took longer than a
// frame budget, the last result stays and the Part being moved or sculpted is drawn as it is over it, until the edit
// ends and the result of the release lands. Sculpting the base itself: the result keeps each base vertex's copy (a map
// built with the run, syncBase), and the vertices the stroke moves are copied into it, so the cuts stay in view and the
// sculpt moves with the brush; the release brings the exact result. (Without a map, after a stroke that changed the
// base's triangles: the Parts are drawn as they are meanwhile. Switching the whole view back to the Parts uploads every
// one of them again: half a second on a 5M base.)
//
// A Gizmo drag of a cutter over a heavy result (the split drag): each run's whole result would be a whole upload (55 ms at
// 1.3M triangles), so the view keeps drawing the result it already has on the GPU (the far result) with its triangles in a
// region around the cutter hidden, and each run sends only its own triangles there (the near mesh). The region is two
// boxes: the dragged cutters' where the far result has them, and one around where they are now, a little bigger so it
// moves only in steps as they travel (each step re-hides the far result's triangles: an index upload, not a vertex one).
// Outside the region both results are the same triangles: the cut changes only the triangles that meet a moved cutter,
// and every piece of a cut triangle keeps a corner on the cutter, so the two draw the new result with no seam
// (booleanSplitExact checks it). A blend reaches past its cutter: no split then. The release lands the whole result.

#include "app/App.h"
#include "app/BooleanPreview.h"
#include "core/Parallel.h"

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <queue>

namespace sf {

namespace {

constexpr double kLiveMs = 120.0; // runs this quick follow an edit live
// Results up to this many land during a Gizmo drag: laptop, drag frames while runs land, p95 12 ms at 82k and 15.7 ms at
// 325k triangles; 60.7 ms at 1.3M (each landing a whole upload), 8.9 ms there with the cutter alone over the last result.
// Above it the split drag (the header) follows, its near mesh held to the same count.
constexpr size_t kDragTriangles = 350000;

uint64_t mix(uint64_t h, uint64_t v) {
    h ^= v + 0x9E3779B97F4A7C15ull + (h << 6) + (h >> 2);
    return h;
}

constexpr size_t kMapVertices = 200000; // bases this big get the vertex map (smaller ones run live anyway)

uint64_t baseShape(uint32_t id, const Mesh& m) { return mix(mix(0x5A9Eull, id), m.vertexCount() * 31 + m.triangleCount()); }

uint64_t positionHash(glm::vec3 p) {
    p += glm::vec3(0.0f); // (-0 and +0 are the same place: one hash)
    uint32_t b[3];
    std::memcpy(b, &p, sizeof b);
    uint64_t h = uint64_t(b[0]) * 0x9E3779B97F4A7C15ull ^ uint64_t(b[1]) * 0xC2B2AE3D27D4EB4Full ^ uint64_t(b[2]) * 0x165667B19E3779F9ull;
    return h ^ (h >> 29);
}

constexpr size_t kSampleTriangles = 64;

std::vector<glm::uvec3> triangleSample(const Mesh& m) {
    std::vector<glm::uvec3> out;
    const size_t n = m.triangles.size();
    for (size_t k = 0; k < kSampleTriangles && n > 0; ++k) out.push_back(m.triangles[k * n / kSampleTriangles]);
    return out;
}

// Each base vertex's vertex in the result: the one at exactly its place (the cut copies the base's untouched vertices
// through as they are; a vertex the cut moved or removed has none).
std::vector<uint32_t> baseMap(const std::vector<glm::vec3>& base, const Mesh& out) {
    constexpr uint32_t kNone = BooleanPreviewResult::kNoVertex;
    size_t cap = 16;
    while (cap < out.positions.size() * 2) cap <<= 1;
    std::vector<uint32_t> table(cap, kNone);
    for (uint32_t v = 0; v < uint32_t(out.positions.size()); ++v)
        for (size_t at = positionHash(out.positions[v]) & (cap - 1);; at = (at + 1) & (cap - 1)) {
            if (table[at] == kNone) {
                table[at] = v;
                break;
            }
            if (out.positions[table[at]] == out.positions[v]) break; // (welded twins: the first)
        }
    std::vector<uint32_t> to(base.size(), kNone);
    parallelFor(base.size(), [&](size_t b, size_t e) {
        for (size_t i = b; i < e; ++i)
            for (size_t at = positionHash(base[i]) & (cap - 1); table[at] != kNone; at = (at + 1) & (cap - 1))
                if (out.positions[table[at]] == base[i]) {
                    to[i] = table[at];
                    break;
                }
    });
    return to;
}

// The rim (BooleanPreviewResult::rim): each result vertex without a base vertex that shares a triangle with one that has.
void rimMap(BooleanPreviewResult& r, const std::vector<uint32_t>& baseTo) {
    const Mesh& out = *r.mesh;
    std::vector<uint8_t> mapped(out.positions.size(), 0);
    for (uint32_t o : baseTo)
        if (o != BooleanPreviewResult::kNoVertex) mapped[o] = 1;
    std::vector<std::pair<uint32_t, uint32_t>> edges; // (unmapped, mapped)
    for (const glm::uvec3& t : out.triangles)
        for (int k = 0; k < 3; ++k) {
            const uint32_t a = t[k];
            if (mapped[a]) continue;
            for (int j = 1; j < 3; ++j) {
                const uint32_t b = t[(k + j) % 3];
                if (mapped[b]) edges.emplace_back(a, b);
            }
        }
    std::sort(edges.begin(), edges.end());
    edges.erase(std::unique(edges.begin(), edges.end()), edges.end());
    for (size_t i = 0; i < edges.size(); ++i) {
        if (i == 0 || edges[i].first != edges[i - 1].first) {
            r.rim.push_back(edges[i].first);
            r.rimStart.push_back(uint32_t(r.rimNb.size()));
            r.rimP0.push_back(out.positions[edges[i].first]);
        }
        r.rimNb.push_back(edges[i].second);
        r.rimNbP0.push_back(out.positions[edges[i].second]);
    }
    r.rimStart.push_back(uint32_t(r.rimNb.size()));
    if (r.rim.empty()) return;

    // The walls: the unmapped vertices reached from the rim over edges between unmapped vertices, by distance along them.
    const uint32_t n = uint32_t(out.positions.size()), kNone = BooleanPreviewResult::kNoVertex;
    std::vector<uint32_t> rimOf(n, kNone);
    for (uint32_t i = 0; i < uint32_t(r.rim.size()); ++i) rimOf[r.rim[i]] = i;
    std::vector<std::pair<uint32_t, uint32_t>> links; // both directions, between unmapped vertices
    for (const glm::uvec3& t : out.triangles)
        for (int k = 0; k < 3; ++k) {
            const uint32_t a = t[k], b = t[(k + 1) % 3];
            if (!mapped[a] && !mapped[b] && a != b) {
                links.emplace_back(a, b);
                links.emplace_back(b, a);
            }
        }
    std::sort(links.begin(), links.end());
    links.erase(std::unique(links.begin(), links.end()), links.end());
    std::vector<uint32_t> first(n + 1, 0);
    for (const auto& l : links) ++first[l.first + 1];
    for (uint32_t v = 0; v < n; ++v) first[v + 1] += first[v];
    std::vector<float> dist(n, std::numeric_limits<float>::max());
    std::vector<uint32_t> src(n, kNone), piece(n, kNone); // (piece: a flood over the same links)
    using Item = std::pair<float, uint32_t>;
    std::priority_queue<Item, std::vector<Item>, std::greater<Item>> todo;
    for (uint32_t i = 0; i < uint32_t(r.rim.size()); ++i) {
        dist[r.rim[i]] = 0.0f;
        src[r.rim[i]] = i;
        todo.emplace(0.0f, r.rim[i]);
    }
    while (!todo.empty()) {
        const auto [d, v] = todo.top();
        todo.pop();
        if (d > dist[v]) continue;
        for (uint32_t k = first[v]; k < first[v + 1]; ++k) {
            const uint32_t w = links[k].second;
            const float nd = d + glm::length(out.positions[w] - out.positions[v]);
            if (nd < dist[w]) {
                dist[w] = nd;
                src[w] = src[v];
                todo.emplace(nd, w);
            }
        }
    }
    std::vector<float> reach; // the farthest vertex of each piece
    std::vector<uint32_t> stack;
    for (uint32_t s = 0; s < n; ++s) {
        if (src[s] == kNone || piece[s] != kNone) continue;
        const uint32_t id = uint32_t(reach.size());
        reach.push_back(0.0f);
        piece[s] = id;
        stack.push_back(s);
        while (!stack.empty()) {
            const uint32_t v = stack.back();
            stack.pop_back();
            reach[id] = std::max(reach[id], dist[v]);
            for (uint32_t k = first[v]; k < first[v + 1]; ++k)
                if (piece[links[k].second] == kNone) {
                    piece[links[k].second] = id;
                    stack.push_back(links[k].second);
                }
        }
    }
    for (uint32_t v = 0; v < n; ++v) {
        if (src[v] == kNone || rimOf[v] != kNone || reach[piece[v]] <= 0.0f) continue;
        const float w = 1.0f - dist[v] / reach[piece[v]];
        if (w <= 0.0f) continue;
        r.wall.push_back(v);
        r.wallRim.push_back(src[v]);
        r.wallWeight.push_back(w);
        r.wallP0.push_back(out.positions[v]);
    }
}

// Copies the base vertices a stroke moved (its dirty marks: the base isn't uploaded while the result stands in for it,
// so they hold everything since the result's run) into the result, and marks them for upload.
void syncBase(BooleanPreviewResult& r, const Mesh& base, const glm::mat4& transform, bool moved) {
    Mesh& out = *r.mesh;
    const glm::mat3 turn = glm::transpose(glm::inverse(glm::mat3(transform))); // (normals: a stretch too)
    const bool normals = base.normals.size() == base.positions.size() && out.normals.size() == out.positions.size();
    const bool maskOn = r.hasMask && out.mask.size() == out.positions.size() && base.mask.size() == base.positions.size();
    const uint32_t end = std::min<uint32_t>(base.dirtyEnd, uint32_t(base.positions.size()));
    const size_t lastBlock = end == 0 ? 0 : std::min(base.dirtyBlocks.size(), size_t((end - 1) >> Mesh::kDirtyBlockShift) + 1);
    for (size_t blk = base.dirtyBegin >> Mesh::kDirtyBlockShift; blk < lastBlock; ++blk) {
        if (!base.dirtyBlocks[blk]) continue;
        const uint32_t b = std::max<uint32_t>(base.dirtyBegin, uint32_t(blk << Mesh::kDirtyBlockShift));
        const uint32_t e = std::min<uint32_t>(end, uint32_t((blk + 1) << Mesh::kDirtyBlockShift));
        for (uint32_t v = b; v < e; ++v) {
            if (!(base.dirtyBits[v >> 6] >> (v & 63) & 1)) continue;
            const uint32_t o = r.baseTo[v];
            if (o == BooleanPreviewResult::kNoVertex) continue;
            if (maskOn) { // (a mask stroke on the base shows as it is drawn)
                const float m = base.maskAt(v);
                if (out.mask[o] != m) {
                    out.mask[o] = m;
                    out.markDirty(o);
                }
            }
            const glm::vec3 p = moved ? glm::vec3(transform * glm::vec4(base.positions[v], 1.0f)) : base.positions[v];
            glm::vec3 n = normals ? base.normals[v] : glm::vec3(0.0f);
            if (normals && moved) {
                n = turn * n;
                const float len = glm::length(n);
                n = len > 0.0f ? n / len : base.normals[v];
            }
            // (A vertex beside the brush keeps its place while its normal turns: either one changed.)
            if (out.positions[o] == p && (!normals || out.normals[o] == n)) continue;
            out.positions[o] = p;
            if (normals) out.normals[o] = n;
            out.markDirty(o);
        }
    }
    // The rim follows the mean move of its neighbours, the walls part of its (a pass costs those, not the base).
    std::vector<glm::vec3> move(r.rim.size());
    for (size_t i = 0; i < r.rim.size(); ++i) {
        glm::vec3 d(0.0f);
        for (uint32_t k = r.rimStart[i]; k < r.rimStart[i + 1]; ++k) d += out.positions[r.rimNb[k]] - r.rimNbP0[k];
        move[i] = d / float(r.rimStart[i + 1] - r.rimStart[i]);
        const glm::vec3 p = r.rimP0[i] + move[i];
        if (out.positions[r.rim[i]] == p) continue;
        out.positions[r.rim[i]] = p;
        out.markDirty(r.rim[i]);
    }
    for (size_t i = 0; i < r.wall.size(); ++i) {
        const glm::vec3 p = r.wallP0[i] + move[r.wallRim[i]] * r.wallWeight[i];
        if (out.positions[r.wall[i]] == p) continue;
        out.positions[r.wall[i]] = p;
        out.markDirty(r.wall[i]);
    }
}

// The split drag's predicate (the header): a triangle meets a box when its bounds overlap it. The far result hides
// exactly the triangles that meet the region and the near mesh holds exactly the new result's that do, by the same arithmetic.
bool meets(const Mesh& m, const glm::uvec3& t, const AABB& b) {
    const glm::vec3 &p = m.positions[t.x], &q = m.positions[t.y], &r = m.positions[t.z];
    const glm::vec3 lo = glm::min(p, glm::min(q, r)), hi = glm::max(p, glm::max(q, r));
    return lo.x <= b.max.x && lo.y <= b.max.y && lo.z <= b.max.z && hi.x >= b.min.x && hi.y >= b.min.y && hi.z >= b.min.z;
}

std::vector<uint8_t> trianglesMeeting(const Mesh& m, const BooleanSplitRegion& g) {
    std::vector<uint8_t> in(m.triangles.size(), 0);
    parallelFor(m.triangles.size(), [&](size_t s, size_t e) {
        for (size_t t = s; t < e; ++t) in[t] = meets(m, m.triangles[t], g.was) || meets(m, m.triangles[t], g.now) ? 1 : 0;
    });
    return in;
}

// A triangle as its corner places, from its first corner in a fixed order (so its winding counts, not where it starts).
uint64_t triangleKey(const Mesh& m, uint32_t t) {
    uint64_t h[3];
    for (int k = 0; k < 3; ++k) h[k] = positionHash(m.positions[m.triangles[t][k]]);
    const int first = h[0] <= h[1] && h[0] <= h[2] ? 0 : h[1] <= h[2] ? 1 : 2;
    uint64_t v = 0x7A1Bull;
    for (int k = 0; k < 3; ++k) v = mix(v, h[(first + k) % 3]);
    return v * 0x9E3779B97F4A7C15ull ^ (v >> 31);
}

// The multiset of the triangles t with pick(t) (order free: a sum of their keys, and their count).
template <class Pick>
void triangleSum(const Mesh& m, Pick pick, uint64_t& sum, uint64_t& count) {
    std::atomic<uint64_t> s{0}, c{0};
    parallelFor(m.triangles.size(), [&](size_t b, size_t e) {
        uint64_t ls = 0, lc = 0;
        for (size_t t = b; t < e; ++t)
            if (pick(t)) ls += triangleKey(m, uint32_t(t)), ++lc;
        s += ls;
        c += lc;
    });
    sum = s;
    count = c;
}

bool holds(const AABB& outer, const AABB& inner) {
    return glm::all(glm::lessThanEqual(outer.min, inner.min)) && glm::all(glm::greaterThanEqual(outer.max, inner.max));
}

// The near mesh (the header): the result's triangles meeting the region, and the ring of triangles around them, hidden (the
// renderer's curvature at the edge then reads the same neighbours as on the far result). Normals are the result's own,
// so the shading at its edge is the far result's too. Null, with tooBig, past `cap` drawn triangles.
// outSum, outCount: the result's triangles outside the region (triangleSum), which must be the far result's shown ones.
std::shared_ptr<Mesh> nearMesh(const Mesh& r, const BooleanSplitRegion& region, size_t cap, bool& tooBig, uint64_t& outSum,
                               uint64_t& outCount) {
    std::vector<uint8_t> keep = trianglesMeeting(r, region);
    size_t drawn = 0;
    for (uint8_t k : keep) drawn += k;
    if (drawn > cap) {
        tooBig = true;
        return nullptr;
    }
    triangleSum(r, [&](size_t t) { return keep[t] == 0; }, outSum, outCount);
    const size_t nv = r.positions.size(), nt = r.triangles.size();
    std::vector<uint8_t> touched(nv, 0);
    for (size_t t = 0; t < nt; ++t)
        if (keep[t])
            for (int k = 0; k < 3; ++k) touched[r.triangles[t][k]] = 1;
    parallelFor(nt, [&](size_t s, size_t e) {
        for (size_t t = s; t < e; ++t)
            if (!keep[t] && (touched[r.triangles[t].x] || touched[r.triangles[t].y] || touched[r.triangles[t].z])) keep[t] = 2;
    });
    constexpr uint32_t kNone = 0xFFFFFFFFu;
    std::vector<uint32_t> remap(nv, kNone), kept;
    auto out = std::make_shared<Mesh>();
    const bool groups = r.facegroups.size() == nt;
    bool ring = false;
    for (size_t t = 0; t < nt; ++t) {
        if (!keep[t]) continue;
        glm::uvec3 tri;
        for (int k = 0; k < 3; ++k) {
            uint32_t& m = remap[r.triangles[t][k]];
            if (m == kNone) {
                m = uint32_t(kept.size());
                kept.push_back(r.triangles[t][k]);
            }
            tri[k] = m;
        }
        out->triangles.push_back(tri);
        out->hidden.push_back(keep[t] == 2 ? 1 : 0);
        ring = ring || keep[t] == 2;
        if (groups) out->facegroups.push_back(r.facegroups[t]);
    }
    if (!ring) out->clearHidden();
    out->positions.reserve(kept.size());
    for (uint32_t v : kept) out->positions.push_back(r.positions[v]);
    if (r.normals.size() == nv)
        for (uint32_t v : kept) out->normals.push_back(r.normals[v]);
    if (r.mask.size() == nv)
        for (uint32_t v : kept) out->mask.push_back(r.mask[v]);
    if (r.colors.size() == nv)
        for (uint32_t v : kept) out->colors.push_back(r.colors[v]);
    out->rebuildTopology();
    if (out->normals.size() != out->positions.size()) out->recomputeAllNormals();
    out->topologyDirty = true;
    return out;
}

// The end of a split drag: the far result goes (shown again whole, if it is what is shown, without its hidden triangles).
void endSplit(BooleanPreviewState& p) {
    if (p.far && p.far == p.shown.mesh && p.far->hasHidden()) {
        p.far->clearHidden();
        p.far->facesDirty = true;
    }
    p.far.reset();
    p.farShown.reset();
    p.farRegion = {};
    p.farSum = p.farCount = 0;
    p.farBoxes.clear();
    p.farRest = 0;
    p.region = {};
    p.split = false;
}

} // namespace

void App::updateBooleanPreview() {
    if (!booleanPreview_) {
        if (boolPreview_ && !boolPreview_->job.valid()) boolPreview_.reset();
        return;
    }
    const std::vector<int> parts = booleanPartIndices(doc_);
    if (parts.size() < 2) {
        if (boolPreview_ && !boolPreview_->job.valid()) boolPreview_.reset();
        else if (boolPreview_) boolPreview_->shown = {};
        return;
    }
    if (!boolPreview_) boolPreview_ = std::make_unique<BooleanPreviewState>();
    BooleanPreviewState& p = *boolPreview_;
    // What the result depends on.
    const bool interacting = drag_ == Drag::Stroke || drag_ == Drag::Gizmo;
    bool editing = false;
    uint64_t sig = 0x51F0B001ull;
    const uint32_t activeId = doc_.activePartInfo().id;
    for (int i : parts) {
        const Part& s = doc_.parts[size_t(i)];
        const Mesh& m = doc_.partMesh(i);
        sig = mix(sig, s.id);
        sig = mix(sig, uint64_t(s.boolean));
        {
            uint32_t bits;
            std::memcpy(&bits, &s.booleanBlend, sizeof bits);
            sig = mix(sig, bits);
        }
        sig = mix(sig, doc_.partUndo(i).revision());
        if (s.id == activeId && m.hasMask()) sig = mix(sig, 0x4D41534Bull); // (its mask is drawn on the result: Part switches and mask edits re-run)
        sig = mix(sig, m.vertexCount() * 31 + m.triangleCount());
        for (int c = 0; c < 4; ++c)
            for (int r = 0; r < 4; ++r) {
                float f = s.transform[c][r];
                uint32_t bits;
                std::memcpy(&bits, &f, sizeof bits);
                sig = mix(sig, bits);
            }
        // (Only the active Part's vertices change under a stroke or a drag; the others' dirty marks wait for an
        // upload that doesn't come while the result stands in for them.)
        if (interacting && doc_.checkedOut(i) && (m.dirtyBegin < m.dirtyEnd || m.topologyDirty)) editing = true;
    }
    if (editing) ++p.edits;
    const uint64_t rest = mix(sig, p.edits); // (BooleanPreviewResult::restKey: everything but the Gizmo's matrices)
    if (drag_ != Drag::Gizmo) { // (the split drag's state lives as long as the drag)
        p.splitFailed = false;
        p.ops.reset();
    }
    if (interacting || editing) sig = mix(sig, p.edits);
    // A whole Part the gizmo drags is drawn moved by one matrix and its vertices move only at the release
    // (Gizmo.cpp, gizmo_.gpu): the runs take it where it is drawn, so the result follows the drag.
    const std::vector<std::pair<uint32_t, glm::mat4>> dragged = gizmoMatrixDrags();
    for (const auto& [id, m] : dragged) {
        sig = mix(sig, id);
        for (int c = 0; c < 4; ++c)
            for (int r = 0; r < 4; ++r) {
                float f = m[c][r];
                uint32_t bits;
                std::memcpy(&bits, &f, sizeof bits);
                sig = mix(sig, bits);
            }
    }
    // A finished run.
    if (p.job.valid() && p.job.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
        BooleanPreviewResult r = p.job.get();
        if (r.cancelled) { // (stopped for a newer state: keep what is shown, and start the run for the new state below)
            p.started = 0;
        } else {
            p.lastMs = r.ms;
            p.closedBase = r.closedBase;
            if (r.nearTooBig) {
                p.splitFailed = true; // (the region outgrew a drag's upload: the rest of the drag moves the cutter over the last result)
            } else {
                ++p.finished;
                BooleanPreviewResult before = std::move(p.shown);
                p.shown = std::move(r);
                if (p.shown.near && p.far && p.shown.nearOver == p.far.get()) {
                    if (!p.farShown && before.mesh == p.far) p.farShown = std::make_unique<BooleanPreviewResult>(std::move(before));
                    if (!p.shown.overHidden.empty()) { // (the region moved: the far result hides the triangles in the new one)
                        p.far->hidden = std::move(p.shown.overHidden);
                        p.far->facesDirty = true;
                        p.farSum = p.shown.overSum;
                        p.farCount = p.shown.overCount;
                        p.farRegion = p.shown.nearRegion;
                    }
                    p.split = true;
                    ++p.splitRuns;
                } else {
                    endSplit(p);
                }
            }
        }
    } else if (p.job.valid() && p.blended && sig != p.started) {
        p.cancel->store(true); // a blended run for a state that has gone: stop it, a new one follows
    }
    const char* liveEnv = std::getenv("SF_BOOLEAN_LIVE_MS"); // (UI tests: runs this quick follow an edit; 0 = never)
    const bool slow = p.lastMs > (liveEnv && *liveEnv ? std::atof(liveEnv) : kLiveMs);
    const bool behind = interacting && slow && p.shown.signature != sig;
    const bool baseEdited = doc_.activePart == parts.front();
    bool baseDragged = false; // (moved by the gizmo's matrix: its result's vertex map doesn't follow that)
    for (const auto& d : dragged) baseDragged = baseDragged || d.first == doc_.parts[size_t(parts.front())].id;
    const Part& basePart = doc_.parts[size_t(parts.front())];
    const Mesh& baseMesh = doc_.partMesh(parts.front());
    // The result can follow the base's own edits: its map is for this base, which still has those triangles, in that place.
    const bool mapped = p.shown.mesh && p.shown.baseTo.size() == baseMesh.positions.size() &&
                        p.shown.baseShape == baseShape(basePart.id, baseMesh) && p.shown.baseTransform == basePart.transform &&
                        baseMesh.changedTriangles.empty() && !baseDragged && p.shown.ids.size() == parts.size() && p.shown.ids.front() == basePart.id &&
                        (!behind || !baseEdited || p.shown.baseSample == triangleSample(baseMesh));
    p.synced = behind && baseEdited && mapped;
    p.raw = behind && baseEdited && !mapped;
    p.rawPart = behind && !baseEdited ? doc_.activePartInfo().id : 0;
    // (Only while the base's stroke runs: its dirty marks hold everything since the base was last drawn, so a pass costs
    // more the more of it was sculpted; the release's run brings the exact result.)
    // (Not into the far result while a split run reads it: the stroke's release brings the exact result.)
    const bool farRead = p.job.valid() && p.far && p.shown.mesh == p.far;
    if (p.synced && !farRead && booleanPreviewDrawn(basePart.id)) syncBase(p.shown, baseMesh, basePart.transform, basePart.moved());
    // Back to the far result's state (Esc during the drag, or let go where it began): it is shown again whole at once.
    if (p.farShown && !p.job.valid() && drag_ != Drag::Gizmo && sig == p.farShown->signature) {
        p.shown = std::move(*p.farShown);
        endSplit(p);
        p.started = sig;
    }
    if (p.job.valid() || sig == p.started) return;
    // Too slow to follow every frame: a stroke waits for its release (the exact run then). A Gizmo drag of a cutter (not of
    // the base) keeps following at the pace runs allow, the newest place each time: the cutter is drawn as it is meanwhile,
    // see-through over the last result (booleanGhostPart). Only while a result lands within about a frame, though: each one
    // is uploaded whole (a 1.3M result is a 55 ms frame, cto 12-18); above kDragTriangles the split drag follows instead.
    const char* capEnv = std::getenv("SF_BOOLEAN_DRAG_TRIANGLES"); // (UI tests and benches: the cap; 0 = never during a drag)
    const size_t cap = capEnv && *capEnv ? size_t(std::atof(capEnv)) : kDragTriangles;
    const bool light = !p.shown.mesh || p.shown.mesh->triangleCount() <= cap;
    const bool follow = drag_ == Drag::Gizmo && !baseEdited && !baseDragged;
    // A Gizmo drag's operands don't change while it moves Parts by a matrix: copied once (the copy of a big base is several
    // milliseconds on the main thread), each run copies them on the worker.
    if (follow && !dragged.empty() && (!p.ops || p.opsKey != rest)) {
        auto ops = std::make_shared<std::vector<BooleanOperand>>(booleanOperands(doc_, true));
        p.opsBoxes.clear();
        p.opsBlended = false;
        for (size_t k = 1; k < ops->size(); ++k) {
            p.opsBoxes.emplace_back((*ops)[k].partId, (*ops)[k].mesh.bounds());
            p.opsBlended = p.opsBlended || (*ops)[k].blend > 0.0f;
        }
        p.ops = std::move(ops);
        p.opsKey = rest;
    }
    // Over the cap, the split drag (the header) follows; without one (the base is dragged, a blend reaches past the cutter,
    // the region outgrew a drag's upload, a voxel result) the cutter moves over the last result and the release lands the new one.
    BooleanSplitRegion splitBox;
    if (drag_ == Drag::Gizmo && !light) {
        const bool canSplit = [&] {
            const char* splitEnv = std::getenv("SF_BOOLEAN_SPLIT"); // (UI tests and benches: 0 = the drag without it)
            if (splitEnv && std::string(splitEnv) == "0") return false;
            if (!follow || p.splitFailed || dragged.empty() || !p.ops || p.opsKey != rest || p.opsBlended || cap == 0) return false;
            if (!p.far) { // (anchored on what is shown: the same inputs but for the Gizmo's matrices)
                const BooleanPreviewResult& s = p.shown;
                if (!s.mesh || s.voxel || s.restKey != rest || s.mesh->hasHidden() || s.boxes.empty()) return false;
                p.far = s.mesh;
                p.farRest = s.restKey;
                { // its triangles' typical size (a sample): the region's margin
                    const Mesh& f = *s.mesh;
                    const size_t n = f.triangles.size(), step = std::max<size_t>(1, n / 4096);
                    double area = 0.0;
                    size_t k = 0;
                    for (size_t t = 0; t < n; t += step, ++k) {
                        const glm::uvec3& tri = f.triangles[t];
                        area += 0.5 * glm::length(glm::cross(f.positions[tri.y] - f.positions[tri.x], f.positions[tri.z] - f.positions[tri.x]));
                    }
                    p.farEdge = k ? float(std::sqrt(2.0 * area / double(k))) : 0.0f;
                }
                p.farBoxes = s.boxes;
                p.farRegion = {};
                p.region = {};
            } else if (p.farRest != rest) {
                return false;
            }
            AABB was, now;
            for (const auto& [id, m] : dragged) {
                bool operand = false, before = false;
                for (const auto& [bid, b] : p.opsBoxes) {
                    if (bid != id || !b.valid()) continue;
                    operand = true;
                    for (int c = 0; c < 8; ++c)
                        now.expand(glm::vec3(m * glm::vec4(c & 1 ? b.max.x : b.min.x, c & 2 ? b.max.y : b.min.y, c & 4 ? b.max.z : b.min.z, 1.0f)));
                }
                for (const auto& [bid, b] : p.farBoxes)
                    if (bid == id && b.valid()) {
                        was.expand(b);
                        before = true;
                    }
                if (operand && !before) return false;
            }
            if (!now.valid() || !was.valid()) return false;
            // Margins: float slack, and a few triangles' room so a vertex shared with the far result's shown triangles
            // keeps its normal (the cut stays inside each box). From each box's own size and the far result's triangles: a
            // turn or a scale changes `now` every run, `was` stays (the far result is re-hidden only when the region moves).
            const float edge = p.farEdge;
            const auto pad = [edge](AABB& b) {
                const glm::vec3 m(3.0f * edge + 1e-4f * glm::length(b.extent()) + 1e-6f);
                b.min -= m;
                b.max += m;
            };
            pad(was);
            const glm::vec3 e = now.extent();
            pad(now);
            p.region.was = was;
            if (!p.region.now.valid() || !holds(p.region.now, now)) {
                // Moves in steps of about a third of the cutter per axis (a thin cutter's box doesn't become a big cube).
                const float longest = std::max({e.x, e.y, e.z});
                const glm::vec3 grow = 0.3f * glm::max(e, glm::vec3(0.25f * longest));
                p.region.now.min = now.min - grow;
                p.region.now.max = now.max + grow;
            }
            splitBox = p.region;
            return true;
        }();
        if (!canSplit) {
            if (p.far && !p.split) endSplit(p); // (anchored but never shown)
            return;
        }
    }
    if (interacting && slow && !follow) return; // (the release starts the exact run)
    p.started = sig;
    p.cancel = std::make_shared<std::atomic<bool>>(false);
    // The operands: the drag's copy (copied again on the worker), else made now.
    std::shared_ptr<const std::vector<BooleanOperand>> sharedOps = follow && !dragged.empty() && p.ops && p.opsKey == rest ? p.ops : nullptr;
    std::vector<BooleanOperand> freshOps;
    if (!sharedOps) freshOps = booleanOperands(doc_, true);
    const std::vector<BooleanOperand>& opsNow = sharedOps ? *sharedOps : freshOps;
    p.blended = false;
    for (size_t k = 1; k < opsNow.size(); ++k) p.blended = p.blended || opsNow[k].blend > 0.0f;
    BooleanSceneOptions o = booleanOptions_;
    o.weld = true;
    o.cleanTouching = false; // (a few needles in a preview cost nothing; the exact run cleans them)
    o.voxelResolution = 128; // (the preview's fallback: quick)
    o.blendSegments = 4;     // (the fillet: coarser than Make Boolean Mesh's, quick)
    // The base's closed check reads all of it: once per shape of it (a drag moves the others; a stroke keeps its triangles).
    const uint64_t baseKey = mix(mix(mix(0xBA5Eull, doc_.parts[size_t(parts.front())].id), doc_.partUndo(parts.front()).revision()),
                                 baseMesh.vertexCount() * 31 + baseMesh.triangleCount());
    o.baseClosed = p.closedBase == baseKey;
    std::vector<uint32_t> ids;
    for (int i : parts) ids.push_back(doc_.parts[size_t(i)].id);
    // The active Part's mask, drawn on the result like on any Part: its vertices (with its mask, the other Parts' places
    // unmasked) are what each result vertex takes the nearest mask of (transferVertexAttributes; put together on the worker).
    std::vector<float> activeMask;
    for (int i : parts) {
        const Mesh& m = doc_.partMesh(i);
        if (doc_.parts[size_t(i)].id == activeId && m.hasMask() && m.mask.size() == m.positions.size()) activeMask = m.mask;
    }
    // The base vertex map (syncBase): for a base big enough that its strokes outrun the runs (not for a split drag's runs:
    // the release's run makes it).
    const bool wantMap = (baseMesh.positions.size() >= kMapVertices || (liveEnv && *liveEnv)) && !splitBox.valid();
    const uint64_t shape = baseShape(basePart.id, baseMesh);
    std::vector<glm::uvec3> sample = wantMap ? triangleSample(baseMesh) : std::vector<glm::uvec3>();
    p.job = std::async(std::launch::async, [sharedOps = std::move(sharedOps), freshOps = std::move(freshOps), dragged, o, sig, rest,
                                            ids = std::move(ids), cancel = p.cancel, baseKey, wantMap, shape, place = basePart.transform,
                                            sample = std::move(sample), activeMask = std::move(activeMask), activeId, splitBox, cap,
                                            far = splitBox.valid() ? p.far : nullptr, farRegion = p.farRegion,
                                            farSum = p.farSum, farCount = p.farCount]() mutable {
        BooleanPreviewResult r;
        const auto t0 = std::chrono::steady_clock::now();
        std::vector<BooleanOperand> ops = sharedOps ? *sharedOps : std::move(freshOps);
        sharedOps.reset();
        for (BooleanOperand& op : ops)
            for (const auto& [id, m] : dragged)
                if (op.partId == id)
                    parallelFor(op.mesh.positions.size(), [&, m = m](size_t b, size_t e) {
                        for (size_t v = b; v < e; ++v) op.mesh.positions[v] = glm::vec3(m * glm::vec4(op.mesh.positions[v], 1.0f));
                    });
        r.restKey = rest;
        for (size_t k = 1; k < ops.size(); ++k) r.boxes.emplace_back(ops[k].partId, ops[k].mesh.bounds());
        Mesh maskSource;
        if (!activeMask.empty())
            for (const BooleanOperand& op : ops) {
                maskSource.positions.insert(maskSource.positions.end(), op.mesh.positions.begin(), op.mesh.positions.end());
                if (op.partId == activeId && op.mesh.positions.size() == activeMask.size()) maskSource.mask.insert(maskSource.mask.end(), activeMask.begin(), activeMask.end());
                else maskSource.mask.resize(maskSource.positions.size(), 0.0f);
            }
        std::vector<glm::vec3> basePositions;
        if (wantMap && !ops.empty()) basePositions = ops.front().mesh.positions;
        Mesh out;
        BooleanInfo info;
        o.cancel = cancel.get();
        if (combineOperands(std::move(ops), o, out, r.error, &info)) {
            out.topologyDirty = true;
            if (!maskSource.mask.empty() && !cancel->load()) {
                transferVertexAttributes(maskSource, out, false);
                r.hasMask = out.mask.size() == out.positions.size();
            }
            r.mesh = std::make_shared<Mesh>(std::move(out));
            r.voxel = info.voxel;
            if (info.voxel) r.error = info.exactError;
            else r.closedBase = baseKey; // (an exact result: every operand was closed)
            if (!basePositions.empty() && !info.voxel && !cancel->load()) {
                r.baseTo = baseMap(basePositions, *r.mesh);
                rimMap(r, r.baseTo);
                r.baseShape = shape;
                r.baseTransform = place;
                r.baseSample = std::move(sample);
            }
            std::vector<glm::vec3>().swap(basePositions);
            if (far && splitBox.valid() && !info.voxel && !cancel->load()) { // the split drag (the header)
                uint64_t outSum = 0, outCount = 0;
                r.near = nearMesh(*r.mesh, splitBox, cap, r.nearTooBig, outSum, outCount);
                if (r.near) {
                    r.nearRegion = splitBox;
                    r.nearOver = far.get();
                    if (!(splitBox == farRegion)) {
                        r.overHidden = trianglesMeeting(*far, splitBox);
                        triangleSum(*far, [&](size_t t) { return r.overHidden[t] == 0; }, r.overSum, r.overCount);
                        farSum = r.overSum;
                        farCount = r.overCount;
                    }
                    // Exact or nothing: the result's triangles outside the region must be the far result's shown ones (a
                    // triangle cut by this cutter and a still one could be split differently beyond the region).
                    if (outSum != farSum || outCount != farCount) {
                        r.near.reset();
                        r.overHidden.clear();
                        r.nearTooBig = true;
                    }
                }
            }
        } else if (info.cancelled) {
            r.cancelled = true;
            r.error.clear();
        }
        r.ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        r.signature = sig;
        r.ids = std::move(ids);
        return r;
    });
}

Mesh* App::booleanPreviewNear() {
    if (!booleanPreviewMesh()) return nullptr;
    const BooleanPreviewState& p = *boolPreview_;
    return p.split && p.far && p.shown.near && p.shown.nearOver == p.far.get() ? p.shown.near.get() : nullptr;
}

// UI tests: whether a split drag draws exactly the run's result: the far result's shown triangles and the near mesh's,
// as a multiset of corner places (each triangle from its first corner in a fixed order, so its winding counts), are the
// result's. 1 yes, 0 no, -1 no split drawn.
int App::booleanSplitExact() {
    const Mesh* near = booleanPreviewNear();
    const Mesh* far = booleanPreviewFar();
    const Mesh* whole = booleanPreviewMesh();
    if (!near || !far || !whole) return -1;
    const auto add = [](const Mesh& m, bool all, uint64_t& sum, size_t& count) {
        for (uint32_t t = 0; t < uint32_t(m.triangles.size()); ++t) {
            if (!all && m.triangleHidden(t)) continue;
            sum += triangleKey(m, t);
            ++count;
        }
    };
    uint64_t a = 0, b = 0;
    size_t na = 0, nb = 0;
    add(*far, false, a, na);
    add(*near, false, a, na);
    add(*whole, true, b, nb);
    return a == b && na == nb ? 1 : 0;
}

Mesh* App::booleanPreviewFar() { return booleanPreviewNear() ? boolPreview_->far.get() : nullptr; }

Mesh* App::booleanPreviewMesh() {
    if (!booleanPreview_ || !boolPreview_ || boolPreview_->raw || !boolPreview_->shown.mesh) return nullptr;
    // Only while the Parts it stands for still all take part (one hidden or set to None since: wait for the next run).
    const std::vector<int> parts = booleanPartIndices(doc_);
    if (parts.size() != boolPreview_->shown.ids.size()) return nullptr;
    for (size_t k = 0; k < parts.size(); ++k)
        if (doc_.parts[size_t(parts[k])].id != boolPreview_->shown.ids[k]) return nullptr;
    return boolPreview_->shown.mesh.get();
}

std::vector<int> App::hiddenCutters() const {
    if (!booleanPreview_) return {};
    std::vector<int> cutters = booleanCutterParts(doc_);
    // Only the cutter picked to work on counts (and draws as itself); the others stay out of the way, so a far cutter
    // does not stretch Frame and the orbit while its neighbour is selected.
    cutters.erase(std::remove(cutters.begin(), cutters.end(), doc_.activePart), cutters.end());
    return cutters;
}

int App::pickShown(float x, float y, RayHit* out) {
    glm::vec3 origin, dir;
    canvasRay(x, y, origin, dir);
    doc_.syncBvh();
    std::vector<int> skip = hiddenCutters();
    Mesh* result = booleanPreviewMesh();
    int base = -1;
    if (result) {
        const std::vector<int> parts = booleanPartIndices(doc_);
        for (int i : parts)
            if (booleanPreviewDrawn(doc_.parts[size_t(i)].id)) {
                skip.push_back(i); // (the result stands in for it)
                if (base < 0) base = i;
            }
    }
    RayHit best;
    int part = nearestPartOnRayExcept(doc_, origin, dir, skip, best);
    if (result && base >= 0 && result->triangles.size()) {
        BooleanPreviewState& p = *boolPreview_;
        const uint64_t key = p.shown.signature * 1099511628211ull ^ (p.edits + 1) * 31u ^ result->triangles.size();
        if (p.bvhMesh != result || p.bvhKey != key) {
            p.bvh.build(*result);
            p.bvhMesh = result;
            p.bvhKey = key;
        }
        RayHit hit;
        if (p.bvh.raycast(*result, origin, dir, hit) && (part < 0 || hit.t < best.t)) {
            best = hit;
            part = base;
        }
    }
    if (out && part >= 0) *out = best;
    return part;
}

int App::booleanGhostPart() {
    if (!booleanGhost_ || doc_.activePart < 0 || !booleanPreviewMesh()) return -1;
    const Part& s = doc_.parts[size_t(doc_.activePart)];
    if (s.glass.active() || !s.visible) return -1; // (glass already shows what is behind it)
    const std::vector<int> cutters = booleanCutterParts(doc_);
    return std::find(cutters.begin(), cutters.end(), doc_.activePart) != cutters.end() ? doc_.activePart : -1;
}

bool App::booleanPreviewDrawn(uint32_t partId) const {
    if (!booleanPreview_ || !boolPreview_ || boolPreview_->raw || !boolPreview_->shown.mesh) return false;
    if (partId == boolPreview_->rawPart) return false; // (being moved or sculpted: drawn as it is)
    if (partId == doc_.activePartInfo().id) { // a cutter picked to work on: drawn as itself, over the result
        const std::vector<int> cutters = booleanCutterParts(doc_);
        if (std::find(cutters.begin(), cutters.end(), doc_.activePart) != cutters.end()) return false;
    }
    const auto& ids = boolPreview_->shown.ids;
    return std::find(ids.begin(), ids.end(), partId) != ids.end();
}

} // namespace sf
