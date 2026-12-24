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
#include <utility>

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
    const float k = p.radius / lastRegionRadius_;
    return double(lastRegion_) * double(k * k) >= double(kAdaptiveMinVertices);
}

void Sculptor::endBatch(Mesh& mesh, BVH& bvh) {
    if (!pending_.empty()) flushBatch(mesh, bvh);
    batching_ = false;
}

const Sculptor::ShellMap& Sculptor::shellsOf(const Mesh& mesh) {
    ShellMap& m = shells_;
    const size_t nv = mesh.vertexCount(), nt = mesh.triangles.size();
    uint64_t sig = 1469598103934665603ull; // (a few triangles' corners: an edit that keeps the counts and the arrays but rewires)
    for (size_t i = 0, step = std::max<size_t>(1, nt / 61); i < nt; i += step)
        for (int k = 0; k < 3; ++k) sig = (sig ^ mesh.triangles[i][k]) * 1099511628211ull;
    if (m.positions == mesh.positions.data() && m.triangles == mesh.triangles.data() && m.vertices == nv && m.triangleCount == nt && m.sig == sig &&
        m.id.size() == nv)
        return m;
    m.positions = mesh.positions.data(), m.triangles = mesh.triangles.data(), m.vertices = nv, m.triangleCount = nt, m.sig = sig;
    // Union-find over the triangles' corners (a pass of 3 finds a triangle: a second for 28M).
    std::vector<uint32_t> parent(nv);
    for (size_t v = 0; v < nv; ++v) parent[v] = uint32_t(v);
    std::vector<uint8_t> used(nv, 0);
    const auto find = [&](uint32_t v) {
        while (parent[v] != v) v = parent[v] = parent[parent[v]];
        return v;
    };
    for (const glm::uvec3& t : mesh.triangles) {
        used[t.x] = used[t.y] = used[t.z] = 1;
        const uint32_t a = find(t.x), b = find(t.y), c = find(t.z);
        parent[b] = a;
        parent[find(c)] = find(a);
    }
    m.id.assign(nv, ~0u);
    std::vector<uint32_t> label(nv, ~0u);
    m.count = 0;
    for (size_t v = 0; v < nv; ++v) {
        if (!used[v]) continue;
        uint32_t& l = label[find(uint32_t(v))];
        if (l == ~0u) l = m.count++;
        m.id[v] = l;
    }
    return m;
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
    // (a batch worked out again with a wider reach, or a part of one that was cut: "Did it collect enough?" below)
    const int attempt = std::exchange(batchTry_, 0);
    const float wider = std::exchange(batchWider_, 0.0f);
    const bool part = std::exchange(batchPart_, false);
    const auto dabsBefore = timings.dabs;
    const size_t centresBefore = groupCentres ? groupCentres->size() : 0;
    const auto placeOneByOne = [&] {
        const bool was = batching_;
        batching_ = false;
        // (dab() starts the list of the last batch's leaves anew. After a cut the parts before this one are in it: without them those leaves
        // would go on counting as this batch's own, and their exact normals would wait for the stroke's end instead of catchUpBehind.)
        std::vector<uint32_t> before;
        if (part) before = lastLazyLeaves_;
        for (const PendingDab& d : dabs) dab(mesh, bvh, d.type, d.p, d.sym);
        lastLazyLeaves_.insert(lastLazyLeaves_.end(), before.begin(), before.end());
        batching_ = was;
    };
    if (dabs.empty() || (dabs.size() < 2 && !part)) { // (nothing to fuse)
        placeOneByOne();
        return;
    }
    auto clock = std::chrono::steady_clock::now();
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
    // A dab's kernel on the plane given.
    const auto kernelOf = [&](const DabParams& p, const glm::vec3& areaNormal, const glm::vec3& areaCenter) {
        PlaneKernel k;
        k.type = type;
        k.center = p.center;
        k.viewDir = p.viewDir;
        k.areaNormal = areaNormal;
        k.areaCenter = areaCenter;
        const float strokeLen = glm::length(p.strokeDelta);
        k.strokeDir = strokeLen > 1e-12f ? p.strokeDelta / strokeLen : glm::vec3(0.0f);
        k.r = p.radius;
        k.s = std::clamp(p.strength, 0.0f, 1.0f) * std::clamp(p.pressure, 0.0f, 1.0f);
        k.sign = p.invert ? -1.0f : 1.0f;
        k.focal = p.focal;
        k.invert = p.invert;
        k.viewFalloff = p.viewFalloff;
        return k;
    };
    // Where the pick's ray meets the surface that the dabs before `before` left, and the normal there. The picked point goes where they move
    // it (with its normal, from the last dab's plane), and back onto the ray through the tangent plane there. The one place that carries a
    // pick: for a dab's centre, for the picks that go on into the next part when a batch is cut, and for the guess below.
    const auto carriedPick = [&](const DabParams& p, const Group& g, size_t before) {
        const glm::vec3 c0 = p.center;
        glm::vec3 c = c0, n = p.pickNormal;
        bool moved = false;
        for (size_t i : g.passes) { // (in the dabs' order)
            if (passes[i].dab >= before) break;
            if (!passes[i].valid) continue;
            const PlaneKernel& k = passes[i].k;
            if (glm::length(n) == 0.0f) n = k.areaNormal;
            if (!k.reaches(c)) continue;
            glm::vec3 d;
            n = k.offsetAndNormal(c, n, std::exp2(2.0f * std::clamp(k.focal, -1.0f, 1.0f)), d);
            c += d;
            moved = true;
        }
        if (moved) {
            const glm::vec3 ray = glm::length(p.pickDir) > 0.0f ? glm::normalize(p.pickDir) : glm::normalize(p.viewDir);
            const float across = glm::dot(ray, n);
            if (std::abs(across) > 0.2f) c = c0 + ray * (glm::dot(c - c0, n) / across);
        }
        return std::pair{c, n};
    };
    // A guess at where the carry will take each centre, before a vertex is read, so that the vertices are collected there too: the picks go
    // through the batch's own dabs with kernels made from the picks alone (the pick's normal for the area's, the pick for its centre). It is
    // no bound: the check after the real carry stands behind it, and where it falls short (rough ground, an outline) the batch is worked out
    // a second time. It takes this batch's dabs and nothing of the batches before.
    std::vector<glm::vec3> guessed;
    if (batchGuess && batchTriesMost > 0) {
        guessed.reserve(passes.size());
        for (Pass& ps : passes) {
            const auto [at, normal] = carriedPick(ps.p, groups[ps.group], ps.dab);
            guessed.push_back(at);
            DabParams q = ps.p;
            q.center = at;
            const float toward = glm::length(q.viewDir);
            const glm::vec3 up = glm::length(normal) > 0.0f ? normal : toward > 0.0f ? -q.viewDir / toward : glm::vec3(0.0f, 0.0f, 1.0f);
            ps.k = kernelOf(q, up, at);
            ps.valid = true;
        }
        for (Pass& ps : passes) ps.valid = false; // (the real ones are still to come)
    }
    // What a vertex outside a dab's sphere could be moved into it by the dabs before it (near the rim, where
    // their falloff is all but 0): a twentieth of the radius.
    const float margin = 0.05f * maxRadius + wider;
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
        if (!guessed.empty()) { // (only where it leaves what is collected anyway: elsewhere the batch is what it was, to the bit)
            float need = 0.0f;
            for (size_t j : g.passes) {
                const glm::vec3 d = guessed[j] - a;
                const float t = len2 > 0.0f ? std::clamp(glm::dot(d, ab) / len2, 0.0f, 1.0f) : 0.0f;
                need = std::max(need, glm::length(d - ab * t) + passes[j].p.radius);
            }
            if (need > reach + margin) reach = need;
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
    const std::vector<Capsule> collected = caps; // (per copy; `caps` grow as copies join)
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
    if (const ShellMap& sh = shellsOf(mesh); sh.count > 1) {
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
        const glm::vec3 c0 = ps.p.center;
        const glm::vec3 c = carriedPick(ps.p, g, ps.dab).first; // (a copy's centre is its dab's mirrored pick: the other copies of the dab don't move it)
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
        ps.k = kernelOf(p, nlen > 1e-12f ? sum.normal / nlen : -p.viewDir, sum.center / sum.weight);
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

    // Did it collect enough? The vertices were collected round the centres as PICKED, and the centres have moved since, by the dabs before
    // them (dense strong dabs on a surface that leans away: by the brush's own radius). A dab whose sphere now leaves the capsule misses
    // vertices, which stayed put while their neighbours rose, and its plane missed them too. Nothing of the batch is in the mesh yet: it
    // is worked out again with the reach it needed. (Asked for is the bare sphere: a dab carried right to the edge has used up the twentieth
    // kept for vertices the earlier dabs push in, which is let be: the falloff there is all but 0. The wider reach is not kept for the next
    // batch: what a batch gives must not depend on the ones before it.) The wider set gives slightly other planes, so that is looked at again; after the last
    // try the batch is cut before the first dab that still sticks out (all its copies with it), so it always ends. All of it happens
    // in here: whoever waits for the batch gets all its dabs, and which dabs make a batch does not change.
    if (batchTriesMost > 0) {
        float out = 0.0f;
        size_t firstOut = dabs.size();
        for (size_t j = 0; j < passes.size(); ++j) { // (also one that met no sample: it may have left the set altogether)
            const Capsule& c = collected[j % cs.size()];
            const glm::vec3 ab = c.b - c.a, d = passes[j].p.center - c.a;
            const float len2 = glm::dot(ab, ab), t = len2 > 0.0f ? std::clamp(glm::dot(d, ab) / len2, 0.0f, 1.0f) : 0.0f;
            const float past = glm::length(d - ab * t) + passes[j].p.radius - c.radius;
            if (past > 1e-5f * maxRadius) out = std::max(out, past), firstOut = std::min(firstOut, passes[j].dab);
        }
        if (firstOut > 0 && firstOut < dabs.size()) { // (the first dab is never carried)
            timings.dabs = dabsBefore;
            if (groupCentres) groupCentres->resize(centresBefore);
            if (attempt + 1 < batchTriesMost) {
                ++batchRetries;
                batchTry_ = attempt + 1, batchPart_ = part;
                batchWider_ = wider + out + 0.05f * maxRadius;
                pending_.swap(dabs);
                flushBatch(mesh, bvh);
                return;
            }
            ++batchCuts;
            // The rest were picked as this batch began: they go on from where its first part carries them.
            std::vector<PendingDab> rest(dabs.begin() + std::ptrdiff_t(firstOut), dabs.end());
            for (size_t r = 0; r < rest.size(); ++r)
                for (size_t c = 0; c < cs.size(); ++c) {
                    const Pass& own = passes[(firstOut + r) * cs.size() + c];
                    if (!own.identity) continue;
                    DabParams& p = rest[r].p;
                    const auto [at, normal] = carriedPick(p, groups[own.group], firstOut);
                    p.center = at, p.pickNormal = normal;
                    break;
                }
            dabs.resize(firstOut);
            for (std::vector<PendingDab>* half : {&dabs, &rest}) {
                batchPart_ = true;
                pending_.swap(*half);
                flushBatch(mesh, bvh);
            }
            return;
        }
    }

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
        poolFor(n, [&](size_t b, size_t e) {
            for (size_t i = b; i < e; ++i) {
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
        displaceAll(mesh, g.verts, scratch_, false, givenInfluence_.data());
        timings.kernelMs += lapMs(clock);
        bvh.refitLeaves(mesh, g.leaves);
        timings.bvhMs += lapMs(clock);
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
