// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Fused batches of big dabs (Sculptor::beginBatch, Sculpt.h). A 240 px dab on a 15M triangle head reaches a few
// million vertices, and the dab-by-dab path visits each of them (query, offset, undo entry, normals, BVH) once per
// dab, then the GPU gets them once per batch: the stroke trailed the pen by the 3-5 dabs waiting. Here the waiting
// dabs go through the vertices together:
//  1. per copy of the symmetry, one query of a sphere around all of the batch's dabs (plus what they could move
//     into it), so each vertex is found once;
//  2. dab by dab, on an even sample of those vertices (moved along as the dabs go): the area plane each dab
//     takes, from the sample as the dabs before it left it, and its centre, picked as the batch began, moved
//     along by the dabs before it (a point on the surface goes where a vertex there would);
//  3. one pass over the vertices: each goes through the dabs in order, taking the offset each gives where the
//     vertex is by then (so it lands where the dab-by-dab stroke puts it, give or take the sampled plane), and
//     its normal goes along (the adaptive normals, Sculpt.cpp);
//  4. the undo entries, the BVH, the GPU's dirty marks and the exact normals' catch-up list, once.
#include "core/AtomicRef.h"
#include "core/Sculpt.h"
#include "core/BrushAlpha.h"
#include "core/SculptKernel.h"
#include "core/IndexBits.h"
#include "core/ThreadPool.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <iterator>
#include <limits>
#include <memory>

namespace sf {

bool Sculptor::batchable(const Mesh& mesh, BrushType type, const DabParams& p, const Symmetry& sym) const {
    if (sym.bind) return false; // (each dab's mirror copies differ: no fused run)
    if (!adaptiveDabs || !isPlaneKernelBrush(type) || type == BrushType::Trim || (!p.accumulate && brushAccumulates(type)) || dyntopo.enabled || draft_ || (mesh.micro && !(microBase_ == 1 && microBaseFuse)))
        return false;
    if ((p.alpha && !p.alpha->empty()) || p.stencil.active() || p.frontFacesOnly || p.visibleOnly || p.connectedOnly || p.viewFalloff || p.contactFacing || p.autoMask) return false;
    if (mesh.normals.size() != mesh.vertexCount()) return false;
    if (!pending_.empty()) {
        const PendingDab& f = pending_.front();
        if (f.type != type || f.sym.x != sym.x || f.sym.y != sym.y || f.sym.z != sym.z || f.sym.radialOn() != sym.radialOn() ||
            f.sym.radial != sym.radial || f.sym.radialAxis != sym.radialAxis || f.sym.local != sym.local ||
            f.sym.pivot != sym.pivot || f.sym.frame != sym.frame)
            return false;
        if (pending_.size() >= 64 || f.p.focal != p.focal) return false;
    }
    // Big enough: the last region, scaled to this radius (the first dab of a stroke is placed as it comes).
    if (lastRegionRadius_ <= 0.0f || lastRegion_ == 0) return false;
    if (fuseStroke >= 0) return fuseStroke == 1; // (decided for the stroke: Sculpt.h)
    const float k = p.radius / lastRegionRadius_;
    return double(lastRegion_) * double(k * k) >= double(kAdaptiveMinVertices);
}

void Sculptor::endBatch(Mesh& mesh, BVH& bvh) {
    if (!pending_.empty()) flushBatch(mesh, bvh);
    batching_ = false;
}

namespace {
constexpr size_t kShellBlock = 1 << 16;
constexpr auto kRelaxed = std::memory_order_relaxed;
} // namespace

// Union-find over the triangles' corners, every core at once: a root is only ever hung under a smaller one (compare and swap), so whatever the order, each
// piece ends under its smallest vertex, and the numbers don't depend on the threads nor on the parts it is done in.
ShellSearch::ShellSearch(const Mesh& mesh) {
    const size_t nv = mesh.vertexCount();
    parent_ = std::make_unique_for_overwrite<uint32_t[]>(nv); // (each block first touched by the thread that fills it)
    used_ = std::make_unique_for_overwrite<uint8_t[]>(nv);
    roots_.resize((nv + kShellBlock - 1) / kShellBlock);
    found.id.reserve(nv);
}

uint32_t ShellSearch::up(uint32_t v) const { return AtomicRef<uint32_t>(parent_[v]).load(kRelaxed); }

uint32_t ShellSearch::find(uint32_t v) {
    for (uint32_t p = up(v); p != v; p = up(v)) {
        const uint32_t over = up(p);
        if (over != p) AtomicRef<uint32_t>(parent_[v]).compare_exchange_weak(p, over, kRelaxed); // (a shorter way for the next one)
        v = over;
    }
    return v;
}

void ShellSearch::join(uint32_t a, uint32_t b) {
    while (up(a) != up(b)) { // (most corners hang under one vertex already: no walk up)
        a = find(a), b = find(b);
        if (a == b) return;
        if (a < b) std::swap(a, b);
        uint32_t root = a;
        if (AtomicRef<uint32_t>(parent_[a]).compare_exchange_weak(root, b, kRelaxed)) return;
    }
}

bool ShellSearch::step(const Mesh& mesh, size_t items) {
    if (at_ == At::Done) return true;
    const size_t nv = mesh.vertexCount(), all = at_ == At::Join ? mesh.triangles.size() : nv;
    const size_t from = next_, blocks = std::max<size_t>(1, items / kShellBlock); // (whole blocks: each has its own list of roots)
    const size_t to = blocks >= (all - from + kShellBlock - 1) / kShellBlock ? all : from + blocks * kShellBlock;
    const auto each = [&](auto&& one) {
        poolFor(to - from, [&](size_t b, size_t e) { one(from + b, from + e); }, kShellBlock);
    };
    switch (at_) {
    case At::Start:
        each([&](size_t b, size_t e) {
            for (size_t v = b; v < e; ++v) parent_[v] = uint32_t(v), used_[v] = 0;
        });
        break;
    case At::Join:
        each([&](size_t b, size_t e) {
            for (size_t i = b; i < e; ++i) {
                const glm::uvec3& t = mesh.triangles[i];
                for (int k = 0; k < 3; ++k) {
                    const AtomicRef<uint8_t> u(used_[t[k]]);
                    if (!u.load(kRelaxed)) u.store(1, kRelaxed);
                }
                join(t.x, t.y);
                join(t.y, t.z);
            }
        });
        break;
    case At::Roots: // the pieces numbered by their first vertex (= their root): the roots of each block, in order, then everyone by its root's number
        each([&](size_t b, size_t e) {
            for (size_t v = b; v < e; ++v)
                if (used_[v] && up(uint32_t(v)) == uint32_t(v)) roots_[b / kShellBlock].push_back(uint32_t(v));
        });
        break;
    case At::Room: // (a list as long as the model, emptied in one go, is a slow frame by itself)
        found.id.resize(to);
        if (to < all) break;
        for (const std::vector<uint32_t>& block : roots_)
            for (const uint32_t v : block) found.id[v] = found.count++;
        break;
    case At::Number:
        each([&](size_t b, size_t e) {
            for (size_t v = b; v < e; ++v)
                if (!used_[v]) found.id[v] = ~0u;
                else if (const uint32_t root = find(uint32_t(v)); root != uint32_t(v)) found.id[v] = found.id[root];
        });
        break;
    case At::Done: break;
    }
    next_ = to;
    if (to < all) return false;
    next_ = 0, at_ = At(int(at_) + 1);
    if (at_ != At::Done) return false;
    parent_.reset(), used_.reset(), roots_ = {};
    return true;
}

uint32_t connectedShells(const Mesh& mesh, std::vector<uint32_t>& id) {
    ShellSearch s(mesh);
    while (!s.step(mesh, ~size_t(0))) {}
    id = std::move(s.found.id);
    return s.found.count;
}

std::shared_ptr<const Shells> shellsIn(const Mesh& mesh) {
    auto s = std::make_shared<Shells>();
    s->count = connectedShells(mesh, s->id);
    return s;
}

Sculptor::ShellMap::Of Sculptor::ShellMap::from(const Mesh& mesh) {
    const size_t nt = mesh.triangles.size();
    uint64_t sig = 1469598103934665603ull; // (a few triangles' corners: an edit that keeps the counts and the arrays but rewires)
    for (size_t i = 0, step = std::max<size_t>(1, nt / 61); i < nt; i += step)
        for (int k = 0; k < 3; ++k) sig = (sig ^ mesh.triangles[i][k]) * 1099511628211ull;
    return {mesh.positions.data(), mesh.triangles.data(), mesh.vertexCount(), nt, sig};
}

// (Half found pieces go by the triangles' stamp too: a few triangles rewired in between, which `sig` may miss, would leave a list that was never true.)
bool Sculptor::ShellMap::goesOn(const Mesh& mesh, const Of& now) const {
    return ahead && aheadOf == now && aheadStamp == mesh.triangleStamp && !mesh.trianglesDirty();
}

const std::shared_ptr<const Shells>& Sculptor::shellsOf(const Mesh& mesh) {
    ShellMap& m = shells_;
    const ShellMap::Of now = ShellMap::from(mesh);
    if (m.is && m.of == now && m.is->id.size() == now.vertices) return m.is;
    m.is.reset(); // (first: not two lists at once)
    if (m.goesOn(mesh, now)) {
        while (!m.ahead->step(mesh, ~size_t(0))) {}
        m.is = std::make_shared<const Shells>(std::move(m.ahead->found));
    }
    m.ahead.reset();
    if (!m.is) m.is = shellsIn(mesh);
    m.of = now;
    return m.is;
}

bool Sculptor::shellsKnown(const Mesh& mesh) const {
    return shells_.is && shells_.of == ShellMap::from(mesh) && shells_.is->id.size() == mesh.vertexCount();
}

bool Sculptor::shellsAhead(const Mesh& mesh, size_t items) {
    if (shellsKnown(mesh)) return true;
    ShellMap& m = shells_;
    m.is.reset(); // (another model's)
    if (active_ || dynTopo_.active() || mesh.trianglesDirty()) { // (triangles still changing: nothing to begin on, and nothing to come back for)
        m.ahead.reset();
        return true;
    }
    const ShellMap::Of now = ShellMap::from(mesh);
    if (!m.goesOn(mesh, now)) {
        m.ahead.reset(); // (first: not two at once)
        m.ahead = std::make_shared<ShellSearch>(mesh), m.aheadOf = now, m.aheadStamp = mesh.triangleStamp;
    }
    if (!m.ahead->step(mesh, items)) return false;
    m.is = std::make_shared<const Shells>(std::move(m.ahead->found)), m.of = now;
    m.ahead.reset();
    return true;
}

namespace {

// A dab's frame on the surface from points with normals (the dab-by-dab path's areaSums, over a sample).
struct Frame {
    glm::vec3 normal{0.0f}, center{0.0f};
    float weight = 0.0f;
};

// A copy of the symmetry's share of the batch: its dabs' indices (in order), the sphere around them, the vertices
// in it (increasing), the BVH leaves holding them, and the sample.
struct Group {
    std::vector<size_t> passes;
    glm::vec3 center{0.0f};
    float radius = 0.0f;
    std::vector<uint32_t> verts, leaves, sample;
    bool merged = false; // holds more than one copy's query (its leaves may repeat)
    std::vector<glm::vec3> samplePos, sampleNrm;
};

} // namespace

void Sculptor::flushBatch(Mesh& mesh, BVH& bvh) {
    std::vector<PendingDab> dabs;
    dabs.swap(pending_);
    const auto placeOneByOne = [&] {
        const bool was = batching_;
        batching_ = false;
        for (const PendingDab& d : dabs) dab(mesh, bvh, d.type, d.p, d.sym);
        batching_ = was;
    };
    if (dabs.size() < 2) { // (nothing to fuse)
        placeOneByOne();
        return;
    }
    auto clock = std::chrono::steady_clock::now();
    auto stage = clock; // (the parts of kernelMs, as the dab-by-dab path gives them: SculptTimings)
    const BrushType type = dabs.front().type;
    const std::vector<SymCopy> cs = copies(dabs.front().sym);

    // The passes, dab by dab and copy by copy (the dab-by-dab path's order), and a group per copy.
    struct Pass {
        DabParams p;
        size_t group = 0, dab = 0; // (dab: the pending dab it is a copy of)
        bool identity = false, valid = false;
        PlaneKernel k;
    };
    std::vector<Pass> passes;
    std::vector<Group> groups(cs.size());
    float maxRadius = 0.0f;
    for (size_t di = 0; di < dabs.size(); ++di)
        for (size_t c = 0; c < cs.size(); ++c) {
            const PendingDab& d = dabs[di];
            Pass ps;
            ps.dab = di;
            ps.p = cs[c].identity() ? d.p : transformed(d.p, cs[c]);
            ps.group = c;
            ps.identity = cs[c].identity();
            groups[c].passes.push_back(passes.size());
            passes.push_back(ps);
            maxRadius = std::max(maxRadius, d.p.radius);
        }
    // What a vertex outside a dab's sphere could be moved into it by the dabs before it (near the rim, where
    // their falloff is all but 0): a twentieth of the radius.
    const float margin = 0.05f * maxRadius;
    // Per copy: the capsule from its first dab's centre to its last one's, wide enough for every dab's sphere.
    struct Capsule {
        glm::vec3 a, b;
        float radius;
    };
    std::vector<Capsule> caps(groups.size());
    for (size_t gi = 0; gi < groups.size(); ++gi) {
        Group& g = groups[gi];
        const glm::vec3 a = passes[g.passes.front()].p.center, b = passes[g.passes.back()].p.center;
        const glm::vec3 ab = b - a;
        const float len2 = glm::dot(ab, ab);
        float reach = 0.0f;
        for (size_t j : g.passes) {
            const glm::vec3 d = passes[j].p.center - a;
            const float t = len2 > 0.0f ? std::clamp(glm::dot(d, ab) / len2, 0.0f, 1.0f) : 0.0f;
            reach = std::max(reach, glm::length(d - ab * t) + passes[j].p.radius);
        }
        caps[gi] = {a, b, reach + margin};
        g.center = (a + b) * 0.5f;
        g.radius = 0.5f * std::sqrt(len2) + reach + margin; // (a sphere around the capsule: which copies meet)
        bvh.queryVerticesCapsule(mesh, a, b, reach + margin, g.verts);
        if (mesh.hasHidden()) // (brushVertices: no fully hidden vertices; such regions go one by one below)
            std::erase_if(g.verts, [&](uint32_t v) { return mesh.vertexHidden(v); });
        const auto leaves = bvh.queriedLeaves();
        g.leaves.assign(leaves.begin(), leaves.end());
    }
    // Copies whose capsules meet (a stroke over the mirror plane) share vertices, which go through both copies'
    // dabs in the dab-by-dab order: such copies become one group (every pass of it is tried on each vertex).
    const auto meet = [&](size_t x, size_t y) {
        if (glm::distance(groups[x].center, groups[y].center) >= groups[x].radius + groups[y].radius) return false;
        // segment to segment, sampled finely enough for a conservative answer
        float best = std::numeric_limits<float>::max();
        for (int i = 0; i <= 16; ++i) {
            const glm::vec3 p = glm::mix(caps[x].a, caps[x].b, float(i) / 16.0f);
            const glm::vec3 ab = caps[y].b - caps[y].a;
            const float l2 = glm::dot(ab, ab);
            const float t = l2 > 0.0f ? std::clamp(glm::dot(p - caps[y].a, ab) / l2, 0.0f, 1.0f) : 0.0f;
            best = std::min(best, glm::distance(p, caps[y].a + ab * t));
        }
        return best < caps[x].radius + caps[y].radius + glm::distance(caps[x].a, caps[x].b) / 16.0f;
    };
    IndexBits merged;
    for (size_t x = 0; x < groups.size(); ++x)
        for (size_t y = x + 1; y < groups.size();) {
            if (!meet(x, y)) {
                ++y;
                continue;
            }
            Group& gx = groups[x];
            Group& gy = groups[y];
            if (merged.capacity() < mesh.vertexCount()) merged.resize(mesh.vertexCount());
            for (const std::vector<uint32_t>* list : {&gx.verts, &gy.verts})
                merged.insertParallel(list->size(), 16384, [&](size_t b, size_t e, IndexBits& set) {
                    for (size_t i = b; i < e; ++i) set.insertLocal((*list)[i]);
                });
            gx.verts.clear();
            merged.take(gx.verts);
            gx.leaves.insert(gx.leaves.end(), gy.leaves.begin(), gy.leaves.end()); // (deduplicated below)
            gx.merged = true;
            gx.passes.insert(gx.passes.end(), gy.passes.begin(), gy.passes.end());
            std::sort(gx.passes.begin(), gx.passes.end());
            gx.radius = std::max(gx.radius, glm::distance(gx.center, gy.center) + gy.radius);
            caps[x].radius = std::max(caps[x].radius, caps[y].radius + glm::distance(caps[x].a, caps[y].a)); // (covers both)
            groups.erase(groups.begin() + std::ptrdiff_t(y));
            caps.erase(caps.begin() + std::ptrdiff_t(y));
            y = x + 1; // (the grown group may now meet one passed over)
        }
    for (Group& g : groups) { // leaves listed by more than one copy's query: once
        if (!g.merged) continue;
        IndexBits bits;
        bits.resize(bvh.nodeCount());
        bits.insertParallel(g.leaves.size(), 16384, [&](size_t b, size_t e, IndexBits& set) {
            for (size_t i = b; i < e; ++i) set.insertLocal(g.leaves[i]);
        });
        g.leaves.clear();
        bits.take(g.leaves);
    }
    for (Group& g : groups)
        for (size_t j : g.passes) passes[j].group = size_t(&g - groups.data());
    // A mask or hidden faces in reach: their edges are steps the adaptive normals don't see (the dab-by-dab path).
    if (mesh.mask.size() == mesh.vertexCount() || mesh.hasHidden()) {
        std::atomic<bool> masked{false};
        for (const Group& g : groups)
            poolFor(g.verts.size(), [&](size_t b, size_t e) {
                for (size_t i = b; i < e && !masked.load(std::memory_order_relaxed); ++i)
                    if (vertexInfluence(mesh, g.verts[i]) < 1.0f) masked.store(true, std::memory_order_relaxed);
            }, 65536);
        if (masked.load()) {
            placeOneByOne();
            return;
        }
    }

    // Covered by another shell (dropCoveredFront, Sculpt.cpp, for the dab-by-dab path): a vertex facing the camera with a triangle of a
    // DIFFERENT shell between it and the camera is the inside of the shell the brush crosses. It would tilt the plane, set Clay Slab's
    // depth and be moved with the rest; the batch takes it out of the group first. Shells are the mesh's connected pieces (shellsOf), so
    // a model of one shell (a scan, a head: folds cover themselves) is not tested at all, and a few rays say whether the rest is.
    if (const Shells& sh = *shellsOf(mesh); sh.count > 1) {
        constexpr float kLift = 0.03f, kFacing = 0.1f; // (Sculpt.cpp's kVisibleLift, kCoveredFacing)
        constexpr size_t kProbe = 96;
        constexpr float kDeepCover = 0.1f; // (of the radius: how far under the other skin a vertex lies before the batch leaves it out)
        for (Group& g : groups) {
            if (g.verts.size() < 2) continue;
            const DabParams& p0 = passes[g.passes.front()].p;
            const float len = glm::length(p0.viewDir);
            if (len < 1e-9f) continue;
            const glm::vec3 parallel = -p0.viewDir / len;
            const auto coveredByOther = [&](uint32_t v) {
                glm::vec3 toward = parallel;
                if (p0.hasEye) {
                    toward = p0.eye - mesh.positions[v];
                    const float d = glm::length(toward);
                    toward = d > 1e-9f ? toward / d : parallel;
                }
                if (glm::dot(mesh.normals[v], toward) <= kFacing || sh.id[v] == ~0u) return false;
                RayHit hit;
                if (!bvh.raycast(mesh, mesh.positions[v] + toward * (kLift * maxRadius), toward, hit)) return false;
                const uint32_t other = sh.id[mesh.triangles[hit.triangle].x];
                // (not a vertex a hair under the other skin: where the shells cross, which of them is on top changes dab by dab as the batch moves
                // the surface, and this test is made once for the batch; the dab-by-dab path decides it dab by dab)
                return other != ~0u && other != sh.id[v] && hit.t > kDeepCover * maxRadius;
            };
            const size_t stride = std::max<size_t>(1, g.verts.size() / kProbe);
            bool any = false;
            for (size_t i = 0; i < g.verts.size() && !any; i += stride) any = coveredByOther(g.verts[i]);
            if (!any) continue;
            std::vector<uint8_t> keep(g.verts.size());
            poolFor(g.verts.size(), [&](size_t b, size_t e) {
                for (size_t i = b; i < e; ++i) keep[i] = !coveredByOther(g.verts[i]);
            }, 4096);
            size_t n = 0;
            for (size_t i = 0; i < g.verts.size(); ++i)
                if (keep[i]) g.verts[n++] = g.verts[i];
            g.verts.resize(n);
        }
    }

    timings.queryMs += lapMs(stage);
    // 2. Dab by dab on the samples: each one's centre and area plane, then its move of the samples.
    const auto& pos = mesh.positions;
    std::vector<glm::vec3>& normals = mesh.normals;
    for (Group& g : groups) {
        // About kAreaSamples in each dab's own sphere, as the dab-by-dab path takes them. The sample is one for the group, so its
        // density comes from the dab that reaches the FEWEST vertices (a lighter pen, the model's edge), counted here on a thin
        // scatter of the group: taken from the stroke's first dab, a group whose dabs are smaller than that one left them a
        // fraction of the sample, and where a brush reaches the front and the back of a model, whose normals nearly cancel, their
        // area normals turned by 20 degrees and more. Never more than kGroupSamples in all: a dab at the very edge gets fewer.
        // A vertex is in the sample by its number alone, so neither the group's order nor an even step through it can lean it.
        const auto scattered = [](uint32_t v, size_t one) { return one <= 1 || (uint64_t(v) * 0x9E3779B97F4A7C15ull >> 32) % one == 0; };
        const size_t n = g.verts.size();
        const size_t thin = std::max<size_t>(1, n / (4 * kAreaSamples));
        const size_t np = g.passes.size();
        constexpr size_t kCount = 1 << 18;
        const size_t blocks = (n + kCount - 1) / kCount;
        // How many of the group's vertices each dab reaches: on every `one`-th (scattered), the dabs in `which` (empty: all).
        const auto count = [&](size_t one, const std::vector<size_t>& which, std::vector<size_t>& reach) {
            std::vector<size_t> part(blocks * np, 0);
            poolFor(n, [&](size_t b, size_t e) {
                size_t* r = &part[(b / kCount) * np];
                for (size_t i = b; i < e; ++i) {
                    const uint32_t v = g.verts[i];
                    if (!scattered(v, one)) continue;
                    const glm::vec3& x = pos[v];
                    if (which.empty()) {
                        for (size_t j = 0; j < np; ++j)
                            if (brushDistance(passes[g.passes[j]].p, x) <= passes[g.passes[j]].p.radius) ++r[j];
                    } else
                        for (size_t j : which)
                            if (brushDistance(passes[g.passes[j]].p, x) <= passes[g.passes[j]].p.radius) ++r[j];
                }
            }, kCount);
            for (size_t b = 0; b < blocks; ++b)
                for (size_t j = 0; j < np; ++j) reach[j] += part[b * np + j] * one;
        };
        std::vector<size_t> reach(np, 0), none, missed;
        count(thin, none, reach);
        // A dab the thin count met nowhere (at the model's outline, or a mirrored copy beside the model) is counted on every
        // vertex: it is the smallest of the group if it reaches anything at all.
        for (size_t j = 0; j < np; ++j)
            if (reach[j] == 0) missed.push_back(j);
        if (!missed.empty() && thin > 1) count(1, missed, reach);
        size_t fewest = n;
        for (size_t r : reach)
            if (r > 0) fewest = std::min(fewest, r);
        constexpr size_t kGroupSamples = 32 * kAreaSamples;
        const size_t stride = std::max<size_t>({size_t(1), std::min(fewest / kAreaSamples, n), (n + kGroupSamples - 1) / kGroupSamples});
        std::vector<std::vector<uint32_t>> picked(blocks); // (block by block, so the sample's order is the group's on any number of threads)
        poolFor(n, [&](size_t b, size_t e) {
            std::vector<uint32_t>& out = picked[b / kCount];
            for (size_t i = b; i < e; ++i)
                if (scattered(g.verts[i], stride)) out.push_back(g.verts[i]);
        }, kCount);
        g.sample.clear();
        for (const std::vector<uint32_t>& part : picked) g.sample.insert(g.sample.end(), part.begin(), part.end());
        g.samplePos.resize(g.sample.size());
        g.sampleNrm.resize(g.sample.size());
        for (size_t i = 0; i < g.sample.size(); ++i) {
            g.samplePos[i] = pos[g.sample[i]];
            g.sampleNrm[i] = normals[g.sample[i]];
        }
    }
    constexpr size_t kBlock = 32768; // (few jobs: waking a 12-thread pool costs more than these do)
    std::vector<Frame> parts;
    for (size_t j = 0; j < passes.size(); ++j) {
        Pass& ps = passes[j];
        Group& g = groups[ps.group];
        // The centre: where the pick's ray meets the surface the dabs before it left. The picked point goes where
        // they move it (with its normal, from the last dab's plane), and back onto the ray through the tangent
        // plane there.
        const glm::vec3 c0 = ps.p.center;
        glm::vec3 c = c0, n = ps.p.pickNormal;
        bool moved = false;
        for (size_t i : g.passes) {
            if (i >= j) break;
            if (!passes[i].valid || passes[i].dab == ps.dab) continue; // (a copy's centre is its dab's mirrored pick: the other copies of the dab don't move it)
            const PlaneKernel& k = passes[i].k;
            if (glm::length(n) == 0.0f) n = k.areaNormal;
            if (!k.reaches(c)) continue;
            glm::vec3 d;
            n = k.offsetAndNormal(c, n, std::exp2(2.0f * std::clamp(k.focal, -1.0f, 1.0f)), d);
            c += d;
            moved = true;
        }
        if (moved) {
            const glm::vec3 ray = glm::length(ps.p.pickDir) > 0.0f ? glm::normalize(ps.p.pickDir) : glm::normalize(ps.p.viewDir);
            const float across = glm::dot(ray, n);
            if (std::abs(across) > 0.2f) c = c0 + ray * (glm::dot(c - c0, n) / across);
        }
        ps.p.center = c;
        if (groupCentres && ps.identity) groupCentres->emplace_back(c0, c);
        const DabParams& p = ps.p;
        const size_t ns = g.sample.size();
        parts.assign((ns + kBlock - 1) / kBlock, Frame{});
        poolFor(ns, [&](size_t b, size_t e) {
            Frame& acc = parts[b / kBlock];
            for (size_t i = b; i < e; ++i) {
                const glm::vec3& x = g.samplePos[i];
                const float dist = brushDistance(p, x);
                if (dist > p.radius) continue;
                const float w = brushFalloff(dist, p.radius, p.focal);
                acc.normal += g.sampleNrm[i] * w;
                acc.center += x * w;
                acc.weight += w;
            }
        }, kBlock);
        Frame sum;
        for (const Frame& f : parts) {
            sum.normal += f.normal;
            sum.center += f.center;
            sum.weight += f.weight;
        }
        if (sum.weight <= 0.0f) continue; // (the dab-by-dab path: a dab that reaches nothing does nothing)
        const float nlen = glm::length(sum.normal);
        ps.k = PlaneKernel::forDab(type, p, nlen > 1e-12f ? sum.normal / nlen : -p.viewDir, sum.center / sum.weight);
        const PlaneKernel& k = ps.k;
        ps.valid = true;
        if (ps.identity) lastFrame = {p.center, k.areaNormal, k.areaCenter, true};
        const float kexp = std::exp2(2.0f * std::clamp(k.focal, -1.0f, 1.0f));
        poolFor(ns, [&](size_t b, size_t e) {
            for (size_t i = b; i < e; ++i) {
                const glm::vec3 x = g.samplePos[i];
                if (!k.reaches(x)) continue;
                glm::vec3 d;
                g.sampleNrm[i] = k.offsetAndNormal(x, g.sampleNrm[i], kexp, d);
                g.samplePos[i] = x + d;
            }
        }, kBlock);
        ++timings.dabs;
    }

    timings.planeMs += lapMs(stage);
    // 3. Every vertex through its dabs; 4. the undo entries and the moves (displaceAll), once.
    if (curvature_.size() != mesh.vertexCount() || curvatureMesh_ != &mesh) {
        curvature_.assign(mesh.vertexCount(), 0.0f);
        curvatureFilled_ = false;
        curvatureMesh_ = &mesh;
    }
    if (curvatureStamp_.size() != mesh.vertexCount()) curvatureStamp_.assign(mesh.vertexCount(), 0);
    const uint32_t stamp = uint32_t(strokeId_);
    for (Group& g : groups) {
        const size_t n = g.verts.size();
        scratch_.resize(n);
        givenInfluence_.resize(n);
        std::vector<const PlaneKernel*> ks;
        for (size_t j : g.passes)
            if (passes[j].valid) ks.push_back(&passes[j].k);
        const float kexp = ks.empty() ? 1.0f : std::exp2(2.0f * std::clamp(ks.front()->focal, -1.0f, 1.0f)); // (one brush)
        if (ks.empty()) continue;
        // Four vertices at once through the group's dabs, each with the bits of the loop below (PlaneKernel::carry4): the brushes
        // and settings wide4() names, every dab of the group.
        bool wide = wideKernel;
        for (const PlaneKernel* k : ks) wide = wide && k->wide4();
        std::atomic<size_t> tookWide{0};
#ifdef SF_KERNEL_WIDE4
        std::vector<PlaneKernel::Wide> ws;
        if (wide)
            for (const PlaneKernel* k : ks) ws.push_back(k->wide());
#endif
        poolFor(n, [&](size_t b, size_t e) {
            size_t i = b;
#ifdef SF_KERNEL_WIDE4
            if (wide) {
                for (; i + 4 <= e; i += 4) {
                    const glm::vec3* xs[4];
                    const glm::vec3* ns[4];
                    for (size_t j = 0; j < 4; ++j) xs[j] = &pos[g.verts[i + j]], ns[j] = &normals[g.verts[i + j]];
                    const PlaneKernel::V4 X0 = PlaneKernel::load4(xs), N = PlaneKernel::load4(ns);
                    PlaneKernel::V4 X = X0, t1, t2, D;
                    PlaneKernel::tangents4(N, t1, t2);
                    PlaneKernel::I4 reached = {0, 0, 0, 0};
                    for (const PlaneKernel::Wide& w : ws) {
                        const PlaneKernel::I4 outside = PlaneKernel::carry4(w, X, t1, t2, D);
                        if (PlaneKernel::all4Set(outside)) continue; // (none of the four is in this dab)
                        X = PlaneKernel::pick4(outside, X, PlaneKernel::V4{X.x + D.x, X.y + D.y, X.z + D.z});
                        reached |= ~outside;
                    }
                    const PlaneKernel::V4 nn = PlaneKernel::normal4(t1, t2, N);
                    for (size_t j = 0; j < 4; ++j) {
                        const uint32_t v = g.verts[i + j];
                        scratch_[i + j] = glm::vec3(X.x[j], X.y[j], X.z[j]) - *xs[j];
                        givenInfluence_[i + j] = reached[j] ? 1.0f : 0.0f;
                        if (!reached[j]) continue;
                        if (curvatureStamp_[v] != stamp) {
                            curvatureStamp_[v] = stamp;
                            curvature_[v] = kKeepCurvature;
                        }
                        normals[v] = glm::vec3(nn.x[j], nn.y[j], nn.z[j]);
                    }
                }
                tookWide.fetch_add(i - b, std::memory_order_relaxed);
            }
#endif
            for (; i < e; ++i) {
                const uint32_t v = g.verts[i];
                const glm::vec3 x0 = pos[v];
                glm::vec3 x = x0, t1, t2;
                bool reached = false;
                for (const PlaneKernel* k : ks) {
                    if (!reached) { // (the first dab that reaches it: its cavity term from before, its tangents)
                        const glm::vec3 o = x - k->center;
                        if (glm::dot(o, o) >= k->r * k->r) continue;
                        if (curvatureStamp_[v] != stamp) {
                            curvatureStamp_[v] = stamp;
                            curvature_[v] = kKeepCurvature;
                        }
                        PlaneKernel::tangents(normals[v], t1, t2);
                        reached = true;
                    }
                    glm::vec3 d;
                    if (k->offsetAndCarry(x, kexp, d, t1, t2)) x += d;
                }
                scratch_[i] = x - x0;
                givenInfluence_[i] = reached ? 1.0f : 0.0f;
                if (reached) normals[v] = PlaneKernel::carriedNormal(t1, t2, normals[v]);
            }
        }, 2048);
        wideVertices += tookWide.load();
        timings.offsetMs += lapMs(stage);
        displaceAll(mesh, g.verts, scratch_, false, givenInfluence_.data());
        timings.applyMs += lapMs(stage);
        timings.kernelMs += lapMs(clock);
        bvh.refitLeaves(mesh, g.leaves);
        timings.bvhMs += lapMs(clock);
        stage = clock;
        timings.vertices += n;
        addLazyLeaves(bvh, g.leaves);
        lastLazyLeaves_.insert(lastLazyLeaves_.end(), g.leaves.begin(), g.leaves.end());
        // The GPU's dirty marks of what moved, in parallel straight into the mesh's bits: the list is increasing,
        // so each stretch of it starts and ends at a dirty block's edge and no two threads share a word.
        size_t first = 0, last = n;
        while (first < n && givenInfluence_[first] <= 0.0f) ++first;
        while (last > first && givenInfluence_[last - 1] <= 0.0f) --last;
        if (first < last) {
            const std::vector<uint32_t>& vs = g.verts;
            mesh.growDirtyBlocks((size_t(vs[last - 1]) >> Mesh::kDirtyBlockShift) + 1);
            mesh.maskOnlyDirty = false;
            mesh.dirtyBegin = std::min(mesh.dirtyBegin, vs[first]);
            mesh.dirtyEnd = std::max(mesh.dirtyEnd, vs[last - 1] + 1);
            const auto block = [&](size_t i) { return vs[i] >> Mesh::kDirtyBlockShift; };
            poolFor(n, [&](size_t b, size_t e) {
                size_t i = b, end = e;
                if (b > 0)
                    while (i < n && block(i) == block(b - 1)) ++i; // (the stretch before has that block)
                while (end < n && block(end) == block(end - 1)) ++end;
                for (; i < end; ++i)
                    if (givenInfluence_[i] > 0.0f) {
                        const uint32_t v = vs[i];
                        mesh.dirtyBlocks[v >> Mesh::kDirtyBlockShift] = 1;
                        mesh.dirtyBits[v >> 6] |= uint64_t(1) << (v & 63);
                    }
            }, 16384);
        }
        timings.normalsMs += lapMs(clock);
    }
    lazyMesh_ = &mesh;
    lazyBvh_ = &bvh;
}

} // namespace sf
