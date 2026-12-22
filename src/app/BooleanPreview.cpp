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
            ++p.finished;
            p.shown = std::move(r);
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
    if (p.synced && booleanPreviewDrawn(basePart.id)) syncBase(p.shown, baseMesh, basePart.transform, basePart.moved());
    if (p.job.valid() || sig == p.started) return;
    // Too slow to follow every frame: a stroke waits for its release (the exact run then). A Gizmo drag of a cutter (not of
    // the base) keeps following at the pace runs allow, the newest place each time: the cutter is drawn as it is meanwhile,
    // see-through over the last result (booleanGhostPart). Only while a result lands within about a frame, though: each one
    // is uploaded whole (a 1.3M result is a 55 ms frame, cto 12-18); above kDragTriangles the drag shows the cutter over the
    // last result and the release lands the new one.
    const char* capEnv = std::getenv("SF_BOOLEAN_DRAG_TRIANGLES"); // (UI tests and benches: the cap; 0 = never during a drag)
    const size_t cap = capEnv && *capEnv ? size_t(std::atof(capEnv)) : kDragTriangles;
    const bool light = !p.shown.mesh || p.shown.mesh->triangleCount() <= cap;
    if (drag_ == Drag::Gizmo && !light) return;
    const bool follow = drag_ == Drag::Gizmo && !baseEdited && !baseDragged;
    if (interacting && slow && !follow) return; // (the release starts the exact run)
    p.started = sig;
    p.cancel = std::make_shared<std::atomic<bool>>(false);
    std::vector<BooleanOperand> ops = booleanOperands(doc_, true);
    for (BooleanOperand& op : ops)
        for (const auto& [id, m] : dragged)
            if (op.partId == id)
                parallelFor(op.mesh.positions.size(), [&, m = m](size_t b, size_t e) {
                    for (size_t v = b; v < e; ++v) op.mesh.positions[v] = glm::vec3(m * glm::vec4(op.mesh.positions[v], 1.0f));
                });
    p.blended = false;
    for (size_t k = 1; k < ops.size(); ++k) p.blended = p.blended || ops[k].blend > 0.0f;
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
    // unmasked) are what each result vertex takes the nearest mask of (transferVertexAttributes).
    Mesh maskSource;
    for (int i : parts) {
        const Mesh& m = doc_.partMesh(i);
        if (doc_.parts[size_t(i)].id != activeId || !m.hasMask() || m.mask.size() != m.positions.size()) continue;
        for (const BooleanOperand& op : ops) {
            maskSource.positions.insert(maskSource.positions.end(), op.mesh.positions.begin(), op.mesh.positions.end());
            if (op.partId == activeId && op.mesh.positions.size() == m.mask.size()) maskSource.mask.insert(maskSource.mask.end(), m.mask.begin(), m.mask.end());
            else maskSource.mask.resize(maskSource.positions.size(), 0.0f);
        }
        break;
    }
    // The base vertex map (syncBase): for a base big enough that its strokes outrun the runs.
    std::vector<glm::vec3> basePositions;
    if (baseMesh.positions.size() >= kMapVertices || (liveEnv && *liveEnv)) basePositions = ops.front().mesh.positions;
    const uint64_t shape = baseShape(basePart.id, baseMesh);
    std::vector<glm::uvec3> sample = basePositions.empty() ? std::vector<glm::uvec3>() : triangleSample(baseMesh);
    p.job = std::async(std::launch::async, [ops = std::move(ops), o, sig, ids = std::move(ids), cancel = p.cancel, baseKey,
                                            basePositions = std::move(basePositions), shape, place = basePart.transform,
                                            sample = std::move(sample), maskSource = std::move(maskSource)]() mutable {
        BooleanPreviewResult r;
        const auto t0 = std::chrono::steady_clock::now();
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
