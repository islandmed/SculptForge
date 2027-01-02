// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/BVH.h"

#include "core/AtomicRef.h"
#include "core/MemoryGuard.h"
#include "core/RayTriangle.h"
#include "core/ThreadPool.h"

#include <algorithm>
#include <array>
#include <limits>
#include <atomic>
#include <chrono>
#include <cmath>

namespace sf {

namespace {

constexpr uint32_t kLeafSize = 16;
constexpr size_t kParallelRefitLeaves = 4096; // fewer: the serial walk up is cheaper than waking threads

bool sphereBox(const AABB& b, const glm::vec3& c, float r2) {
    glm::vec3 d = glm::max(glm::max(b.min - c, c - b.max), glm::vec3(0.0f));
    return glm::dot(d, d) <= r2;
}

// The box lies wholly within the sphere (its farthest corner does).
bool boxInSphere(const AABB& b, const glm::vec3& c, float r2) {
    const glm::vec3 d = glm::max(glm::abs(b.min - c), glm::abs(b.max - c));
    return glm::dot(d, d) <= r2;
}

} // namespace

bool rayTriangleExact(const glm::vec3& origin, const glm::vec3& along, const glm::vec3& corner, const glm::vec3& b, const glm::vec3& c, RayTriangleHit& hit) {
    const glm::dvec3 dir(along), a(corner), e1 = glm::dvec3(b) - a, e2 = glm::dvec3(c) - a;
    const glm::dvec3 p = glm::cross(dir, e2), s = glm::dvec3(origin) - a, q = glm::cross(s, e1);
    const double det = glm::dot(e1, p), sign = det < 0.0 ? -1.0 : 1.0, size = det * sign;
    const double un = glm::dot(s, p) * sign, vn = glm::dot(dir, q) * sign;
    // (what doubles round, as in rayTriangle: a ray within it of an edge meets the faces on both sides)
    const double hair = 0x1p-48 * glm::length(dir) * (glm::length(s) + glm::length(e1) + glm::length(e2)) * (glm::length(e1) + glm::length(e2));
    if (!(size > 16.0 * hair)) return false; // (seen exactly from the side, or no face at all)
    if (!(un >= -hair && vn >= -hair && un + vn <= size + hair)) return false;
    hit.t = float(glm::dot(e2, q) / det);
    const double u = std::clamp(un / size, 0.0, 1.0);
    hit.u = float(u), hit.v = float(std::clamp(vn / size, 0.0, 1.0 - u));
    return true;
}

void BVH::build(const Mesh& mesh) {
    dropVertexOwners(); // (first: an empty mesh returns early below)
    ownersBuildMs_ = ownersLongestMs_ = 0.0;
    const size_t nt = mesh.triangleCount();
    ++structure_;
    nodes_.clear();
    std::vector<uint32_t>().swap(leafCap_);
    editedLeaves_.clear();
    leafEdited_.clear();
    unusedEntries_ = editsSinceBuild_ = 0;
    triIndices_.resize(nt);
    triLeaf_.assign(nt, 0);
    vertBits_.resize(mesh.vertexCount());
    queryLeaves_.clear();
    if (nt == 0) return;

    std::vector<glm::vec3> centroids(nt);
    poolFor(nt, [&](size_t b, size_t e) {
        for (size_t i = b; i < e; ++i) {
            const auto& t = mesh.triangles[i];
            centroids[i] = (mesh.positions[t.x] + mesh.positions[t.y] + mesh.positions[t.z]) / 3.0f;
            triIndices_[i] = uint32_t(i);
        }
    }, 1 << 16);

    // Splits node `ni` of `nodes` at the median centroid along its longest axis (pushing its two children), or
    // leaves it a leaf. Only touches triIndices_ within the node's range, so subtrees can be split in parallel.
    auto split = [&](std::vector<Node>& nodes, uint32_t ni) -> bool {
        const uint32_t first = nodes[ni].first, count = nodes[ni].count;
        AABB cb;
        for (uint32_t i = first; i < first + count; ++i) cb.expand(centroids[triIndices_[i]]);
        const glm::vec3 ext = cb.extent();
        const int axis = ext.x > ext.y ? (ext.x > ext.z ? 0 : 2) : (ext.y > ext.z ? 1 : 2);
        if (count <= kLeafSize || ext[axis] <= 0.0f) return false;
        const uint32_t mid = first + count / 2;
        std::nth_element(triIndices_.begin() + first, triIndices_.begin() + mid, triIndices_.begin() + first + count,
                         [&](uint32_t a, uint32_t b) { return centroids[a][axis] < centroids[b][axis]; });
        const uint32_t left = static_cast<uint32_t>(nodes.size());
        nodes.push_back(Node{AABB{}, first, mid - first, ni});
        nodes.push_back(Node{AABB{}, mid, first + count - mid, ni});
        nodes[ni].first = left;
        nodes[ni].count = 0;
        return true;
    };
    // Splits `nodes` depth first from the nodes in `tasks`, until only leaves are left.
    auto buildFrom = [&](std::vector<Node>& nodes, std::vector<uint32_t> tasks) {
        while (!tasks.empty()) {
            const uint32_t ni = tasks.back();
            tasks.pop_back();
            if (!split(nodes, ni)) continue;
            tasks.push_back(nodes[ni].first);
            tasks.push_back(nodes[ni].first + 1);
        }
    };

    nodes_.reserve(2 * (nt / kLeafSize + 1));
    nodes_.push_back(Node{AABB{}, 0, static_cast<uint32_t>(nt), 0});
    if (nt < (size_t(1) << 18) || ThreadPool::shared().threads() == 1 || ThreadPool::shared().serial()) {
        buildFrom(nodes_, {0});
    } else {
        // Split the top breadth first until there is work for every thread, then build those subtrees in
        // parallel (each into its own node list) and append them. The splits are the same as a serial build's,
        // and children still follow their parents with the right child next to the left one.
        std::vector<uint32_t> open{0};
        const size_t want = size_t(ThreadPool::shared().threads()) * 8;
        while (open.size() < want) {
            std::vector<uint32_t> next;
            for (uint32_t ni : open)
                if (split(nodes_, ni)) {
                    next.push_back(nodes_[ni].first);
                    next.push_back(nodes_[ni].first + 1);
                }
            if (next.empty()) break;
            open = std::move(next);
        }
        std::vector<std::vector<Node>> sub(open.size());
        poolFor(open.size(), [&](size_t b, size_t e) {
            for (size_t k = b; k < e; ++k) {
                const Node& root = nodes_[open[k]];
                sub[k].push_back(Node{AABB{}, root.first, root.count, 0});
                if (root.count > 0) buildFrom(sub[k], {0});
            }
        }, 1);
        for (size_t k = 0; k < open.size(); ++k) {
            // Local node i >= 1 becomes base + i - 1; local 0 is the subtree's root, nodes_[open[k]].
            const uint32_t root = open[k], base = static_cast<uint32_t>(nodes_.size());
            auto global = [&](uint32_t i) { return i == 0 ? root : base + i - 1; };
            const std::vector<Node>& local = sub[k];
            nodes_[root].first = local[0].count > 0 ? local[0].first : global(local[0].first);
            nodes_[root].count = local[0].count;
            for (size_t i = 1; i < local.size(); ++i) {
                Node n = local[i];
                n.parent = global(n.parent);
                if (n.count == 0) n.first = global(n.first);
                nodes_.push_back(n);
            }
        }
    }

    // Leaf bounds (and each triangle's leaf), then inner bounds bottom-up (children have larger indices).
    poolFor(nodes_.size(), [&](size_t b, size_t e) {
        for (size_t i = b; i < e; ++i)
            if (nodes_[i].count > 0) recomputeLeaf(mesh, nodes_[i]);
    }, 1 << 12);
    for (size_t i = nodes_.size(); i-- > 0;) {
        Node& n = nodes_[i];
        if (n.count == 0) {
            n.box = nodes_[n.first].box;
            n.box.expand(nodes_[n.first + 1].box);
        }
    }
    leafBits_.resize(nodes_.size());
}

void BVH::dropVertexOwners() {
    ownValid_ = false;
    ownStage_ = 0;
    std::vector<uint32_t>().swap(ownerVerts_);
    std::vector<uint32_t>().swap(leafOrder_);
    std::vector<uint32_t>().swap(leafPos_);
    std::vector<uint32_t>().swap(vertBegin_);
    std::vector<uint32_t>().swap(ownStack_);
    std::vector<uint64_t>().swap(ownSeen_);
    giveUpCorners();
}

// Room for the corners a leaf borrows: 6 to 8 on a closed surface, whatever the leaves' fill (9 to 15 triangles).
static constexpr size_t kBorrowedPerLeaf = 9;
// A leaf may hold any number of triangles with one centre (a Part scaled to a point). Finding its distinct corners takes time by the square of
// them, so a tree with a leaf above this many goes without the corners.
static constexpr uint32_t kCornersMaxLeaf = 1024;

size_t BVH::vertexOwnersBytes(const Mesh& mesh) const {
    const size_t leaves = (nodes_.size() + 1) / 2;
    return mesh.vertexCount() * sizeof(uint32_t) + nodes_.size() * (2 * sizeof(uint32_t) + sizeof(uint32_t) / 2) + mesh.vertexCount() / 8 +
           leaves * (kBorrowedPerLeaf * sizeof(uint32_t) + sizeof(LeafCorners));
}

void BVH::giveUpCorners() {
    cornersFit_ = false;
    std::vector<uint32_t>().swap(borrowedVerts_);
    std::vector<LeafCorners>().swap(leafCorners_);
}

// A corner of `leaf` seen for the first time in it: its own if no leaf before had it, else borrowed.
void BVH::addCorner(uint32_t v, uint32_t leaf) {
    uint64_t& word = ownSeen_[v >> 6];
    const uint64_t bit = uint64_t(1) << (v & 63);
    if (!(word & bit)) {
        word |= bit;
        ownerVerts_.push_back(v);
        return;
    }
    // (in a leaf too large for the caller's table: its own from an earlier triangle?)
    if (!cornersFit_ || (nodes_[leaf].count > kLeafSize && std::find(ownerVerts_.begin() + vertBegin_[leaf], ownerVerts_.end(), v) != ownerVerts_.end())) return;
    if (borrowedVerts_.size() == borrowedVerts_.capacity()) { // (no room: growing would copy it all in one step)
        giveUpCorners();
        return;
    }
    borrowedVerts_.push_back(v);
}

bool BVH::advanceVertexOwners(const Mesh& mesh, double budgetMs) {
    using Clock = std::chrono::steady_clock;
    const size_t nv = mesh.vertexCount(), nn = nodes_.size();
    if (nn == 0 || nv == 0 || triLeaf_.size() != mesh.triangleCount()) { // (no tree for this mesh: nothing to make)
        if (ownStage_) dropVertexOwners();
        return true;
    }
    if (ownStage_ && (ownTriangles_ != mesh.triangleCount() || ownVertices_ != nv)) dropVertexOwners(); // (another mesh: from the start)
    if (ownValid_) return true;
    const Clock::time_point t0 = Clock::now();
    auto spent = [&] { return std::chrono::duration<double, std::milli>(Clock::now() - t0).count(); };
    auto over = [&] { return budgetMs > 0.0 && spent() >= budgetMs; };
    auto note = [&](bool ready) {
        const double ms = spent();
        ownersBuildMs_ += ms;
        ownersLongestMs_ = std::max(ownersLongestMs_, ms);
        return ready;
    };
    if (ownStage_ == 0) {
        // Memory first, none of it filled here: the lists grow by appending into what is reserved, the two arrays
        // per node are filled a piece at a time below.
        ownersBuildMs_ = ownersLongestMs_ = 0.0;
        ownTriangles_ = mesh.triangleCount();
        ownVertices_ = nv;
        ownerVerts_.reserve(nv);
        leafOrder_.reserve((nn + 1) / 2 + 1);
        borrowedVerts_.reserve((nn + 1) / 2 * kBorrowedPerLeaf);
        leafCorners_.reserve((nn + 1) / 2 + 1);
        cornersFit_ = true;
        leafPos_.reserve(nn);
        vertBegin_.reserve(nn);
        ownSeen_.assign((nv + 63) / 64, 0);
        ownStack_.assign(1, 0);
        ownStage_ = 1;
    }
    if (ownStage_ == 1) {
        constexpr size_t kPiece = size_t(1) << 18; // (1 MB of zeros a step)
        while (leafPos_.size() < nn || vertBegin_.size() < nn) {
            if (over()) return note(false);
            std::vector<uint32_t>& a = leafPos_.size() < nn ? leafPos_ : vertBegin_;
            a.resize(std::min(nn, a.size() + kPiece));
        }
        ownStage_ = 2;
    }
    // One walk in the order a query lists the leaves (depth first, the right child before the left one). A vertex
    // goes to the list of the first leaf that shows it: its owner. Every node notes how many leaves and how many
    // listed vertices came before it, which is where its subtree's ranges begin.
    bool large = false; // (the leaf before had more than the usual triangles: it may have taken a while)
    for (size_t step = 0; !ownStack_.empty(); ++step) {
        if (((step & 63) == 63 || large) && over()) return note(false);
        large = false;
        const uint32_t ni = ownStack_.back();
        ownStack_.pop_back();
        const Node& n = nodes_[ni];
        leafPos_[ni] = static_cast<uint32_t>(leafOrder_.size());
        vertBegin_[ni] = static_cast<uint32_t>(ownerVerts_.size());
        if (n.count > 0) {
            leafOrder_.push_back(ni);
            large = n.count > kLeafSize;
            if (cornersFit_ && n.count > kCornersMaxLeaf) giveUpCorners();
            if (cornersFit_) leafCorners_.push_back({vertBegin_[ni], static_cast<uint32_t>(borrowedVerts_.size())});
            // The leaf's corners met so far, by a few bits of their number: a corner comes back about three times. (A larger leaf, of triangles
            // with one centre or from dynamic edits, goes without: a borrowed corner may then stand there twice, which a box doesn't mind.)
            std::array<uint32_t, 128> met;
            const bool table = n.count <= kLeafSize; // (48 corners at most)
            if (table) met.fill(~0u);
            for (uint32_t i = n.first; i < n.first + n.count; ++i) {
                const auto& t = mesh.triangles[triIndices_[i]];
                for (int c = 0; c < 3; ++c) {
                    const uint32_t v = t[c];
                    if (table) {
                        size_t at = (v * 2654435761u) >> 25;
                        while (met[at] != ~0u && met[at] != v) at = (at + 1) & 127;
                        if (met[at] == v) continue;
                        met[at] = v;
                    }
                    addCorner(v, ni);
                }
            }
            std::sort(ownerVerts_.begin() + vertBegin_[ni], ownerVerts_.end()); // (ascending inside a leaf)
        } else if (n.first != kNoLeaf) {
            ownStack_.push_back(n.first);
            ownStack_.push_back(n.first + 1);
        }
    }
    if (cornersFit_) leafCorners_.push_back({static_cast<uint32_t>(ownerVerts_.size()), static_cast<uint32_t>(borrowedVerts_.size())});
    std::vector<uint32_t>().swap(ownStack_);
    std::vector<uint64_t>().swap(ownSeen_);
    ownStage_ = 3;
    ownValid_ = true;
    return note(true);
}

bool brushListWanted(const BVH& bvh, const Mesh& mesh, bool off) {
    if (bvh.hasVertexOwners()) return false;
    if (off || mesh.triangleCount() < kBrushListMinTriangles || bvh.triangleCount() != mesh.triangleCount()) return false;
    if (bvh.vertexOwnersStarted()) return true; // (room was asked before the first step: what is begun is finished)
    const size_t need = bvh.vertexOwnersBytes(mesh), free = availableMemoryBytesCached();
    return free == 0 || free >= need + memoryMargin(need);
}

std::span<const uint32_t> BVH::ownedUnder(uint32_t node) const {
    uint32_t last = node; // the walk's last node under it: down the left children
    while (nodes_[last].count == 0 && nodes_[last].first != kNoLeaf) last = nodes_[last].first;
    const uint32_t le = leafPos_[last] + (nodes_[last].count > 0 ? 1 : 0);
    const uint32_t from = vertBegin_[node];
    const uint32_t to = le < leafOrder_.size() ? vertBegin_[leafOrder_[le]] : static_cast<uint32_t>(ownerVerts_.size());
    return {ownerVerts_.data() + from, size_t(to - from)};
}

bool advanceBrushList(BVH& bvh, const Mesh& mesh, bool busy, bool off, double budgetMs) {
    if (!brushListWanted(bvh, mesh, off)) return false;
    if (busy) return true; // (waits its turn; frames come anyway while something runs)
    return !bvh.advanceVertexOwners(mesh, budgetMs);
}

AABB BVH::leafBox(const Mesh& mesh, const Node& n) const {
    AABB box;
    for (uint32_t i = n.first; i < n.first + n.count; ++i) {
        const auto& t = mesh.triangles[triIndices_[i]];
        box.expand(mesh.positions[t.x]);
        box.expand(mesh.positions[t.y]);
        box.expand(mesh.positions[t.z]);
    }
    return box;
}

AABB BVH::cornersBox(const Mesh& mesh, uint32_t leaf) const {
    const LeafCorners* at = &leafCorners_[leafPos_[leaf]];
    AABB box;
    for (uint32_t i = at[0].owned; i < at[1].owned; ++i) box.expand(mesh.positions[ownerVerts_[i]]);
    for (uint32_t i = at[0].borrowed; i < at[1].borrowed; ++i) box.expand(mesh.positions[borrowedVerts_[i]]);
    return box;
}

bool BVH::tight(const Mesh& mesh) const {
    for (const Node& n : nodes_) {
        if (n.count > 0) {
            const AABB own = leafBox(mesh, n);
            if (own.min != n.box.min || own.max != n.box.max) return false;
        } else if (n.first != kNoLeaf) {
            for (uint32_t c : {n.first, n.first + 1}) {
                const Node& k = nodes_[c];
                if (k.count == 0 && k.first == kNoLeaf) continue; // (emptied by dynamic edits)
                if (!glm::all(glm::lessThanEqual(n.box.min, k.box.min)) || !glm::all(glm::greaterThanEqual(n.box.max, k.box.max))) return false;
            }
        }
    }
    return true;
}

void BVH::recomputeLeaf(const Mesh& mesh, Node& n) {
    n.box = leafBox(mesh, n);
    for (uint32_t i = n.first; i < n.first + n.count; ++i) triLeaf_[triIndices_[i]] = static_cast<uint32_t>(&n - nodes_.data());
}

bool BVH::raycast(const Mesh& mesh, const glm::vec3& origin, const glm::vec3& dir, RayHit& hit, bool frontOnly) const {
    if (nodes_.empty()) return false;
    const bool skipHidden = mesh.hasHidden();
    const RaySlabs slabs(origin, dir);
    const float dirLength = glm::length(dir);
    float best = std::numeric_limits<float>::max(), reach = best; // (reach: how far boxes are looked at)
    uint32_t bestTri = 0;
    bool found = false;

    // Per thread: the UI (the surface cursor, picks) casts rays while the predictive-stroke thread sculpts;
    // a shared stack mixed their traversals (strokes then differed from the serial path).
    thread_local std::vector<uint32_t> stack;
    stack.clear();
    stack.push_back(0);
    while (!stack.empty()) {
        const Node& n = nodes_[stack.back()];
        stack.pop_back();
        if (!slabs.meets(n.box.min, n.box.max, reach)) continue;
        if (n.count > 0) {
            const RayRounding off(origin, dirLength, n.box.min, n.box.max);
            for (uint32_t i = n.first; i < n.first + n.count; ++i) {
                if (triIndices_[i] >= mesh.triangles.size()) continue; // (a stale tree over a smaller mesh: a tube drag's preview)
                if (skipHidden && mesh.triangleHidden(triIndices_[i])) continue;
                const auto& t = mesh.triangles[triIndices_[i]];
                RayTriangleHit at;
                if (rayTriangle(origin, dir, off, mesh.positions[t.x], mesh.positions[t.y], mesh.positions[t.z], at) && at.t > 0.0f &&
                    (at.t < best || (at.t == best && triIndices_[i] < bestTri)) && // (two faces at one distance, a shared edge: the lower number)
                    !(frontOnly && looksAway(mesh.positions[t.x], mesh.positions[t.y], mesh.positions[t.z], dir))) {
                    best = at.t, reach = RaySlabs::farther(best);
                    bestTri = triIndices_[i];
                    found = true;
                }
            }
        } else if (n.first != kNoLeaf) { // (kNoLeaf: a leaf dynamic edits emptied)
            stack.push_back(n.first);
            stack.push_back(n.first + 1);
        }
    }
    if (!found) return false;

    const auto& t = mesh.triangles[bestTri];
    hit.t = best;
    hit.triangle = bestTri;
    hit.position = origin + dir * best;
    glm::vec3 n = glm::cross(mesh.positions[t.y] - mesh.positions[t.x], mesh.positions[t.z] - mesh.positions[t.x]);
    float len = glm::length(n);
    hit.normal = len > 0.0f ? n / len : -dir;
    return true;
}

void BVH::queryTriangles(const Mesh& mesh, const glm::vec3& center, float radius, std::vector<uint32_t>& out) const {
    out.clear();
    if (nodes_.empty()) return;
    const float r2 = radius * radius;
    // Per thread: the UI (the surface cursor, picks) casts rays while the predictive-stroke thread sculpts;
    // a shared stack mixed their traversals (strokes then differed from the serial path).
    thread_local std::vector<uint32_t> stack;
    stack.clear();
    stack.push_back(0);
    while (!stack.empty()) {
        const Node& n = nodes_[stack.back()];
        stack.pop_back();
        if (!sphereBox(n.box, center, r2)) continue;
        if (n.count > 0) {
            for (uint32_t i = n.first; i < n.first + n.count; ++i) {
                const auto& t = mesh.triangles[triIndices_[i]];
                AABB b;
                b.expand(mesh.positions[t.x]);
                b.expand(mesh.positions[t.y]);
                b.expand(mesh.positions[t.z]);
                if (sphereBox(b, center, r2)) out.push_back(triIndices_[i]);
            }
        } else if (n.first != kNoLeaf) {
            stack.push_back(n.first);
            stack.push_back(n.first + 1);
        }
    }
}

void BVH::queryTrianglesPadded(const Mesh& mesh, const glm::vec3& center, float radius, std::span<const float> pad, float extra,
                               std::vector<uint32_t>& out) const {
    out.clear();
    if (nodes_.empty() || pad.size() != nodes_.size()) return;
    thread_local std::vector<uint32_t> stack;
    stack.clear();
    stack.push_back(0);
    while (!stack.empty()) {
        const uint32_t ni = stack.back();
        stack.pop_back();
        const Node& n = nodes_[ni];
        const float r = radius + pad[ni] + extra;
        if (!sphereBox(n.box, center, r * r)) continue;
        if (n.count > 0) {
            for (uint32_t i = n.first; i < n.first + n.count; ++i) {
                const auto& t = mesh.triangles[triIndices_[i]];
                AABB b;
                b.expand(mesh.positions[t.x]);
                b.expand(mesh.positions[t.y]);
                b.expand(mesh.positions[t.z]);
                if (sphereBox(b, center, r * r)) out.push_back(triIndices_[i]);
            }
        } else if (n.first != kNoLeaf) {
            stack.push_back(n.first);
            stack.push_back(n.first + 1);
        }
    }
}

void BVH::rayTrianglesPadded(const Mesh& mesh, const glm::vec3& origin, const glm::vec3& dir, std::span<const float> pad, float extra,
                             std::vector<uint32_t>& out) const {
    out.clear();
    if (nodes_.empty() || pad.size() != nodes_.size()) return;
    const RaySlabs slabs(origin, dir);
    const float far = std::numeric_limits<float>::max();
    thread_local std::vector<uint32_t> stack;
    stack.clear();
    stack.push_back(0);
    while (!stack.empty()) {
        const uint32_t ni = stack.back();
        stack.pop_back();
        const Node& n = nodes_[ni];
        const glm::vec3 g(pad[ni] + extra);
        if (slabs.enters(n.box.min - g, n.box.max + g, far) < 0.0f) continue;
        if (n.count > 0) {
            for (uint32_t i = n.first; i < n.first + n.count; ++i) out.push_back(triIndices_[i]);
        } else if (n.first != kNoLeaf) {
            stack.push_back(n.first);
            stack.push_back(n.first + 1);
        }
    }
}

void BVH::forEachLeafInSphere(const glm::vec3& center, float radius,
                              const std::function<void(std::span<const uint32_t>)>& fn) const {
    if (nodes_.empty()) return;
    const float r2 = radius * radius;
    std::vector<uint32_t> stack;
    stack.reserve(64);
    stack.push_back(0);
    while (!stack.empty()) {
        const Node& n = nodes_[stack.back()];
        stack.pop_back();
        if (!sphereBox(n.box, center, r2)) continue;
        if (n.count > 0) fn(std::span<const uint32_t>(triIndices_.data() + n.first, n.count));
        else if (n.first != kNoLeaf) {
            stack.push_back(n.first);
            stack.push_back(n.first + 1);
        }
    }
}

uint32_t BVH::nearestVertex(const Mesh& mesh, const glm::vec3& point, float maxDist) const {
    uint32_t best = UINT32_MAX;
    if (nodes_.empty() || !(maxDist > 0.0f)) return best;
    float bestD2 = maxDist * maxDist;
    std::array<uint32_t, 128> stack;
    size_t top = 0;
    stack[top++] = 0;
    while (top > 0) {
        const Node& n = nodes_[stack[--top]];
        if (!sphereBox(n.box, point, bestD2)) continue;
        if (n.count > 0) {
            for (uint32_t i = n.first; i < n.first + n.count; ++i) {
                const glm::uvec3 t = mesh.triangles[triIndices_[i]];
                for (int k = 0; k < 3; ++k) {
                    const glm::vec3 d = mesh.positions[t[k]] - point;
                    const float d2 = glm::dot(d, d);
                    if (d2 < bestD2 || (d2 == bestD2 && best != UINT32_MAX && t[k] < best)) {
                        bestD2 = d2;
                        best = t[k];
                    }
                }
            }
        } else if (n.first != kNoLeaf && top + 2 <= stack.size()) {
            stack[top++] = n.first;
            stack[top++] = n.first + 1;
        }
    }
    return best;
}

template <class Shape>
void BVH::queryVerticesIn(const Mesh& mesh, const Shape& shape, std::vector<uint32_t>& out) const {
    out.clear();
    queryLeaves_.clear();
    if (nodes_.empty()) return;
    if (vertBits_.capacity() < mesh.vertexCount()) vertBits_.resize(mesh.vertexCount());
    // (only for a shape whose inside test gives a box's contents the box's own answer to the last bit: the sphere)
    const bool owned = Shape::kBoxAnswersForContents && ownersFit(mesh);

    // The units of parallel work: the subtrees the sphere touches, split breadth first until there are enough
    // of them (the same ones for any thread count).
    constexpr size_t kTasks = 128, kSerialTriangles = 16384;
    std::vector<uint32_t>& tasks = queryTasks_;
    tasks.clear();
    if (shape.touches(nodes_[0].box)) tasks.push_back(0);
    int depth = 0; // of every inner node in `tasks` (median splits: each holds about nt >> depth triangles)
    for (bool split = true; split && tasks.size() < kTasks; ++depth) {
        split = false;
        queryNext_.clear();
        for (uint32_t ni : tasks) {
            const Node& n = nodes_[ni];
            if (n.count > 0 || n.first == kNoLeaf) {
                queryNext_.push_back(ni);
                continue;
            }
            split = true;
            for (uint32_t c : {n.first, n.first + 1})
                if (shape.touches(nodes_[c].box)) queryNext_.push_back(c);
        }
        tasks.swap(queryNext_);
    }
    // Adds the vertices inside the sphere of the triangles under node `root` that the sphere's boxes touch, and
    // lists (depth first) the leaves holding any of them.
    auto walk = [&](uint32_t root, std::vector<uint32_t>& nodeStack, std::vector<uint32_t>& leaves, IndexBits& found) {
        nodeStack.assign(1, root);
        while (!nodeStack.empty()) {
            const uint32_t ni = nodeStack.back();
            const Node& n = nodes_[ni];
            nodeStack.pop_back();
            if (!shape.touches(n.box) || (n.count == 0 && n.first == kNoLeaf)) continue;
            if (owned && shape.subtreeInside(n.box)) {
                // Everything under this node is inside: its leaves as the walk would list them, and their own vertices
                // (a vertex another leaf owns is inside that leaf's box too, so that leaf is reached and adds it).
                uint32_t last = ni; // the walk's last node under ni: down the left children
                while (nodes_[last].count == 0 && nodes_[last].first != kNoLeaf) last = nodes_[last].first;
                const uint32_t lb = leafPos_[ni], le = leafPos_[last] + (nodes_[last].count > 0 ? 1 : 0);
                const uint32_t vb = vertBegin_[ni];
                const uint32_t ve = le < leafOrder_.size() ? vertBegin_[leafOrder_[le]] : static_cast<uint32_t>(ownerVerts_.size());
                for (uint32_t i = vb; i < ve; ++i) found.insertLocal(ownerVerts_[i]);
                leaves.insert(leaves.end(), leafOrder_.begin() + lb, leafOrder_.begin() + le);
                continue;
            }
            if (n.count == 0) {
                nodeStack.push_back(n.first);
                nodeStack.push_back(n.first + 1);
                continue;
            }
            if (shape.containsBox(n.box)) { // every corner is inside
                for (uint32_t i = n.first; i < n.first + n.count; ++i) {
                    const auto& t = mesh.triangles[triIndices_[i]];
                    found.insertLocal(t.x);
                    found.insertLocal(t.y);
                    found.insertLocal(t.z);
                }
                leaves.push_back(ni);
                continue;
            }
            bool any = false;
            for (uint32_t i = n.first; i < n.first + n.count; ++i) {
                const auto& t = mesh.triangles[triIndices_[i]];
                for (int c = 0; c < 3; ++c) {
                    const uint32_t v = t[c];
                    if (found.contains(v)) { // only vertices inside are ever added
                        any = true;
                        continue;
                    }
                    if (shape.contains(mesh.positions[v])) {
                        found.insertLocal(v);
                        any = true;
                    }
                }
            }
            if (any) leaves.push_back(ni);
        }
    };
    // The set doesn't depend on which thread found what, take() lists it in index order, and the leaves are
    // joined in task order.
    size_t work = 0; // triangles under the tasks, roughly
    for (uint32_t ni : tasks) work += nodes_[ni].count > 0 ? nodes_[ni].count : mesh.triangleCount() >> std::min(depth, 63);
    if (work < kSerialTriangles) { // waking threads would cost more
        for (uint32_t root : tasks) walk(root, stack_, queryLeaves_, vertBits_);
        vertBits_.take(out);
        return;
    }
    if (queryParts_.size() < tasks.size()) queryParts_.resize(tasks.size());
    vertBits_.insertParallel(tasks.size(), 1, [&](size_t b, size_t e, IndexBits& found) {
        std::vector<uint32_t> nodeStack;
        for (size_t k = b; k < e; ++k) {
            queryParts_[k].clear();
            walk(tasks[k], nodeStack, queryParts_[k], found);
        }
    });
    for (size_t k = 0; k < tasks.size(); ++k) queryLeaves_.insert(queryLeaves_.end(), queryParts_[k].begin(), queryParts_[k].end());
    vertBits_.take(out);
}

namespace {

struct SphereShape {
    glm::vec3 c;
    float r2;
    // containsBox(b) true => contains(p) and containsBox(b') true for every point and box inside b, in floats too:
    // per axis the distance only shrinks, and the rounded sum of squares never grows when its terms shrink.
    static constexpr bool kBoxAnswersForContents = true;
    bool touches(const AABB& b) const { return sphereBox(b, c, r2); }
    bool containsBox(const AABB& b) const { return boxInSphere(b, c, r2); }
    bool subtreeInside(const AABB& b) const { return containsBox(b); }
    bool contains(const glm::vec3& p) const { return glm::dot(p - c, p - c) <= r2; }
};

// An infinite cylinder: the points within sqrt(r2) of the line through c along the unit vector a.
struct CylinderShape {
    glm::vec3 c, a;
    static constexpr bool kBoxAnswersForContents = false; // (a corner test in floats: not proven for the box's contents)
    float r, r2;
    float h = std::numeric_limits<float>::infinity(); // half length along `a` (infinite: the whole line)
    float dist2(const glm::vec3& p) const {
        const glm::vec3 d = p - c;
        const glm::vec3 off = d - a * glm::dot(d, a);
        return glm::dot(off, off);
    }
    bool touches(const AABB& b) const { // conservative: the box's bounding sphere against the cylinder
        const glm::vec3 mid = (b.min + b.max) * 0.5f;
        const float reach = r + glm::length(b.max - mid);
        return dist2(mid) <= reach * reach && std::abs(glm::dot(mid - c, a)) <= h + glm::length(b.max - mid);
    }
    bool containsBox(const AABB& b) const {
        for (int k = 0; k < 8; ++k) {
            const glm::vec3 p((k & 1) ? b.max.x : b.min.x, (k & 2) ? b.max.y : b.min.y, (k & 4) ? b.max.z : b.min.z);
            if (dist2(p) > r2 || std::abs(glm::dot(p - c, a)) > h) return false;
        }
        return true;
    }
    bool subtreeInside(const AABB&) const { return false; }
    bool contains(const glm::vec3& p) const { return dist2(p) <= r2 && std::abs(glm::dot(p - c, a)) <= h; }
};

} // namespace

// A capsule: the points within sqrt(r2) of the segment a..a + ab.
struct CapsuleShape {
    glm::vec3 a, ab;
    // subtreeInside(b) true => contains(p), touches(b') and containsBox(b') true for every point and box inside b, in floats
    // too. The exact
    // distance to a segment is convex, so inside a box it is at most the largest corner's. dist2() in floats is off by
    // less than 15 * FLT_EPSILON * M^2 for a point within r of the segment, M = |ab| + r (p - a, the dot, the division and
    // the clamp each add a few rounding steps of size |p - a| <= M; a corner that passes is that near as well). The corners
    // are held to r2 less 64 of those units: twice the error, with room. A capsule far longer than wide then never
    // contains a box, and its leaves are read triangle by triangle as before.
    static constexpr bool kBoxAnswersForContents = true;
    float r, r2, len2;
    float r2Corner = 0.0f; // r2 less the rounding room (make())
    float room = 0.0f;     // touches(): the capsule's share of the rounding room (make())
    static CapsuleShape make(const glm::vec3& a, const glm::vec3& b, float radius) {
        CapsuleShape s{a, b - a, radius, radius * radius, glm::dot(b - a, b - a)};
        const float m = std::sqrt(s.len2) + radius;
        s.r2Corner = s.r2 - 64.0f * std::numeric_limits<float>::epsilon() * m * m;
        s.room = std::max({std::abs(a.x), std::abs(a.y), std::abs(a.z)}) + m;
        return s;
    }
    float dist2(const glm::vec3& p) const {
        const glm::vec3 d = p - a;
        const float t = len2 > 0.0f ? std::clamp(glm::dot(d, ab) / len2, 0.0f, 1.0f) : 0.0f;
        const glm::vec3 off = d - ab * t;
        return glm::dot(off, off);
    }
    // Conservative, in floats too: the box's bounding sphere against the capsule. The box's middle is rounded by up to
    // half a step of the COORDINATE (not of the capsule's size), so the sphere around the rounded middle can fall short
    // of a corner by a few FLT_EPSILON of the largest coordinate C; the length and dist2() add a few more of C and of
    // |a| + |ab| + r (under 16 of C and 8 of the rest in all). The reach gets 32 of their sum. It matters since the
    // owner list: a vertex under an inside subtree comes ONLY from its owner leaf, which may lie outside that subtree,
    // so no box holding an inside point may be missed. A box let through by the room alone adds nothing contains() refuses.
    bool touches(const AABB& b) const {
        const glm::vec3 mid = (b.min + b.max) * 0.5f;
        const glm::vec3 big = glm::max(glm::abs(b.min), glm::abs(b.max));
        const float reach = r + glm::length(b.max - mid) +
                            32.0f * std::numeric_limits<float>::epsilon() * (std::max({big.x, big.y, big.z}) + room);
        return dist2(mid) <= reach * reach;
    }
    bool cornersWithin(const AABB& b, float limit) const {
        for (int k = 0; k < 8; ++k) {
            const glm::vec3 p((k & 1) ? b.max.x : b.min.x, (k & 2) ? b.max.y : b.min.y, (k & 4) ? b.max.z : b.min.z);
            if (!(dist2(p) <= limit)) return false;
        }
        return true;
    }
    bool containsBox(const AABB& b) const { return cornersWithin(b, r2); } // (a leaf: as before)
    bool subtreeInside(const AABB& b) const { return cornersWithin(b, r2Corner); }
    bool contains(const glm::vec3& p) const { return dist2(p) <= r2; }
};

void BVH::queryVerticesCapsule(const Mesh& mesh, const glm::vec3& a, const glm::vec3& b, float radius,
                               std::vector<uint32_t>& out) const {
    queryVerticesIn(mesh, CapsuleShape::make(a, b, radius), out);
}

void BVH::queryVertices(const Mesh& mesh, const glm::vec3& center, float radius, std::vector<uint32_t>& out) const {
    queryVerticesIn(mesh, SphereShape{center, radius * radius}, out);
}

void BVH::queryVerticesCylinder(const Mesh& mesh, const glm::vec3& point, const glm::vec3& axis, float radius,
                                std::vector<uint32_t>& out, float halfLength) const {
    const float len = glm::length(axis);
    if (!(len > 1e-12f)) {
        queryVertices(mesh, point, radius, out);
        return;
    }
    queryVerticesIn(mesh, CylinderShape{point, axis / len, radius, radius * radius, halfLength}, out);
}

void BVH::refit(const Mesh& mesh, std::span<const uint32_t> movedVerts) {
    if (nodes_.empty()) return;
    if (leafBits_.capacity() < nodes_.size()) leafBits_.resize(nodes_.size());
    leafBits_.insertParallel(movedVerts.size(), 4096, [&](size_t b, size_t e, IndexBits& leaves) {
        for (size_t i = b; i < e; ++i)
            for (uint32_t ti : mesh.vertexTriangles(movedVerts[i])) leaves.insertLocal(triLeaf_[ti]);
    });
    scratchLeaves_.clear();
    leafBits_.take(scratchLeaves_);
    refitLeaves(mesh, scratchLeaves_);
}

void BVH::swapTree(BVH& other) {
    const uint64_t next = std::max(structure_, other.structure_) + 1;
    std::swap(*this, other);
    if (!ownValid_) dropVertexOwners(); // (a half-made list goes; the idle step starts again for the mesh shown)
    if (!other.ownValid_) other.dropVertexOwners();
    structure_ = next;
    other.structure_ = next + 1;
}

void BVH::refitQueried(const Mesh& mesh) { refitLeaves(mesh, queryLeaves_); }

void BVH::refitLeaves(const Mesh& mesh, std::span<const uint32_t> leaves) {
    const bool corners = ownersFit(mesh) && hasLeafCorners();
    poolFor(leaves.size(), [&](size_t b, size_t e) {
        for (size_t i = b; i < e; ++i) nodes_[leaves[i]].box = corners ? cornersBox(mesh, leaves[i]) : leafBox(mesh, nodes_[leaves[i]]);
    }, 512);
    if (leaves.size() >= kParallelRefitLeaves) {
        refitAncestors(leaves);
        return;
    }
    // Grow ancestors until one already contains the new bounds (a union, so the order doesn't matter).
    for (uint32_t li : leaves) {
        AABB box = nodes_[li].box;
        uint32_t ni = li;
        while (ni != 0) {
            ni = nodes_[ni].parent;
            AABB& pb = nodes_[ni].box;
            if (glm::all(glm::lessThanEqual(pb.min, box.min)) && glm::all(glm::greaterThanEqual(pb.max, box.max)))
                break;
            pb.expand(box);
            box = pb;
        }
    }
}

// A big brush refits hundreds of thousands of leaves, and walking each one's ancestors on one thread cost more
// than the leaves themselves (13 ms a dab at 21M triangles). Here the ancestors are flagged in parallel (each once:
// the thread that flags a node first goes on up, the others stop there), then recomputed from their children:
// bottom-up within subtrees taken in parallel, then the few nodes above those subtrees. Every box is the union
// of its children's (tighter than growing the old one), so the result doesn't depend on the thread count.
void BVH::refitAncestors(std::span<const uint32_t> leaves) {
    if (nodeDirty_.size() < nodes_.size()) nodeDirty_.resize(nodes_.size(), 0); // (all 0 between calls)
    poolFor(leaves.size(), [&](size_t b, size_t e) {
        for (size_t i = b; i < e; ++i)
            for (uint32_t ni = leaves[i]; ni != 0;) {
                ni = nodes_[ni].parent;
                if (AtomicRef<uint8_t>(nodeDirty_[ni]).exchange(1, std::memory_order_relaxed)) break;
            }
    }, 1024);
    auto inner = [&](uint32_t ni) { return nodes_[ni].count == 0 && nodes_[ni].first != kNoLeaf; };
    auto dirtyInner = [&](uint32_t ni) { return inner(ni) && nodeDirty_[ni]; };
    auto recompute = [&](uint32_t ni) {
        Node& n = nodes_[ni];
        AABB box = nodes_[n.first].box;
        box.expand(nodes_[n.first + 1].box);
        n.box = box;
        nodeDirty_[ni] = 0;
    };
    // The subtrees: dirty nodes split breadth first until there are enough; the split ones are done last.
    constexpr size_t kTasks = 128;
    std::vector<uint32_t>& tasks = queryTasks_;
    std::vector<uint32_t>& next = queryNext_;
    std::vector<uint32_t> aboveNodes;
    tasks.clear();
    if (dirtyInner(0)) tasks.push_back(0);
    for (bool split = true; split && tasks.size() < kTasks;) {
        split = false;
        next.clear();
        for (uint32_t ni : tasks) {
            const uint32_t c = nodes_[ni].first;
            if (!dirtyInner(c) && !dirtyInner(c + 1)) {
                next.push_back(ni);
                continue;
            }
            split = true;
            aboveNodes.push_back(ni);
            for (uint32_t k : {c, c + 1})
                if (dirtyInner(k)) next.push_back(k);
        }
        tasks.swap(next);
    }
    // Each subtree post-order: a node once both its dirty children are done.
    poolFor(tasks.size(), [&](size_t b, size_t e) {
        std::vector<std::pair<uint32_t, bool>> stack;
        for (size_t t = b; t < e; ++t) {
            stack.assign(1, {tasks[t], false});
            while (!stack.empty()) {
                auto [ni, childrenDone] = stack.back();
                stack.pop_back();
                if (childrenDone) {
                    recompute(ni);
                    continue;
                }
                stack.push_back({ni, true});
                const uint32_t c = nodes_[ni].first;
                for (uint32_t k : {c, c + 1})
                    if (dirtyInner(k)) stack.push_back({k, false});
            }
        }
    }, 1, 2);
    // Then the nodes above them, deepest first (they were split in breadth-first order).
    for (auto it = aboveNodes.rbegin(); it != aboveNodes.rend(); ++it) recompute(*it);
}

void BVH::editLeaf(uint32_t leaf) {
    if (ownStage_) dropVertexOwners(); // (a triangle may change its vertices or its leaf)
    if (leafCap_.size() < nodes_.size()) { // the first edit: every leaf full
        const size_t from = leafCap_.size();
        leafCap_.resize(nodes_.size());
        for (size_t i = from; i < nodes_.size(); ++i) leafCap_[i] = nodes_[i].count;
    }
    if (leafEdited_.size() < nodes_.size()) leafEdited_.resize(nodes_.size(), 0);
    if (!leafEdited_[leaf]) {
        leafEdited_[leaf] = 1;
        editedLeaves_.push_back(leaf);
    }
    ++editsSinceBuild_;
}

void BVH::insertTriangle(const Mesh& mesh, uint32_t t, uint32_t nearby) {
    ++structure_;
    if (ownStage_) dropVertexOwners();
    if (nodes_.empty()) {
        nodes_.push_back(Node{AABB{}, kNoLeaf, 0, 0});
        leafBits_.resize(nodes_.size());
    }
    uint32_t leaf = nearby < triLeaf_.size() ? triLeaf_[nearby] : kNoLeaf;
    if (leaf == kNoLeaf) { // down the tree towards the triangle's centroid
        const glm::uvec3& tri = mesh.triangles[t];
        const glm::vec3 c = (mesh.positions[tri.x] + mesh.positions[tri.y] + mesh.positions[tri.z]) / 3.0f;
        leaf = 0;
        while (nodes_[leaf].count == 0 && nodes_[leaf].first != kNoLeaf) {
            const Node& n = nodes_[leaf];
            auto dist = [&](const AABB& b) {
                if (!b.valid()) return std::numeric_limits<float>::max();
                const glm::vec3 d = glm::max(glm::max(b.min - c, c - b.max), glm::vec3(0.0f));
                return glm::dot(d, d);
            };
            leaf = dist(nodes_[n.first].box) <= dist(nodes_[n.first + 1].box) ? n.first : n.first + 1;
        }
    }
    editLeaf(leaf);
    Node& n = nodes_[leaf];
    if (n.count == leafCap_[leaf]) { // full: move the leaf's entries to the end, with room to grow
        const uint32_t cap = std::max(2 * n.count, kLeafSize);
        const uint32_t first = uint32_t(triIndices_.size());
        triIndices_.resize(triIndices_.size() + cap);
        if (n.count > 0) std::copy_n(triIndices_.begin() + n.first, n.count, triIndices_.begin() + first);
        unusedEntries_ += leafCap_[leaf];
        n.first = first;
        leafCap_[leaf] = cap;
    }
    triIndices_[n.first + n.count++] = t;
    if (t >= triLeaf_.size()) triLeaf_.resize(size_t(t) + 1, kNoLeaf);
    triLeaf_[t] = leaf;
}

void BVH::removeTriangle(uint32_t t) {
    ++structure_;
    if (ownStage_) dropVertexOwners();
    const uint32_t leaf = t < triLeaf_.size() ? triLeaf_[t] : kNoLeaf;
    if (leaf == kNoLeaf) return;
    editLeaf(leaf);
    Node& n = nodes_[leaf];
    for (uint32_t i = n.first; i < n.first + n.count; ++i)
        if (triIndices_[i] == t) {
            triIndices_[i] = triIndices_[n.first + n.count - 1];
            --n.count;
            break;
        }
    if (n.count == 0) { // an empty leaf is marked so traversals don't take it for an inner node
        unusedEntries_ += leafCap_[leaf];
        n.first = kNoLeaf;
        leafCap_[leaf] = 0;
    }
    triLeaf_[t] = kNoLeaf;
}

void BVH::renumberTriangle(uint32_t from, uint32_t to) {
    ++structure_;
    if (ownStage_) dropVertexOwners();
    const uint32_t leaf = from < triLeaf_.size() ? triLeaf_[from] : kNoLeaf;
    if (leaf == kNoLeaf) return;
    const Node& n = nodes_[leaf];
    for (uint32_t i = n.first; i < n.first + n.count; ++i)
        if (triIndices_[i] == from) triIndices_[i] = to;
    if (to >= triLeaf_.size()) triLeaf_.resize(size_t(to) + 1, kNoLeaf);
    triLeaf_[to] = leaf;
    triLeaf_[from] = kNoLeaf;
}

void BVH::resizeTriangles(size_t count) {
    ++structure_;
    if (ownStage_) dropVertexOwners();
    triLeaf_.resize(count, kNoLeaf);
}

void BVH::touchTriangle(uint32_t t) {
    if (t < triLeaf_.size() && triLeaf_[t] != kNoLeaf) editLeaf(triLeaf_[t]);
}

// Splits an overfull leaf at the median centroid along its longest axis: its two halves become new leaves
// (appended, so children still follow their parents), each keeping its part of the leaf's room.
void BVH::splitLeaf(const Mesh& mesh, uint32_t leaf) {
    ++structure_;
    if (ownStage_) dropVertexOwners();
    const uint32_t first = nodes_[leaf].first, count = nodes_[leaf].count;
    auto centroid = [&](uint32_t t) {
        const glm::uvec3& tri = mesh.triangles[t];
        return mesh.positions[tri.x] + mesh.positions[tri.y] + mesh.positions[tri.z];
    };
    AABB cb;
    for (uint32_t i = first; i < first + count; ++i) cb.expand(centroid(triIndices_[i]));
    const glm::vec3 ext = cb.extent();
    const int axis = ext.x > ext.y ? (ext.x > ext.z ? 0 : 2) : (ext.y > ext.z ? 1 : 2);
    if (ext[axis] <= 0.0f) return;
    const uint32_t mid = first + count / 2;
    std::nth_element(triIndices_.begin() + first, triIndices_.begin() + mid, triIndices_.begin() + first + count,
                     [&](uint32_t a, uint32_t b) { return centroid(a)[axis] < centroid(b)[axis]; });
    const uint32_t left = uint32_t(nodes_.size()), cap = leafCap_[leaf];
    nodes_.push_back(Node{AABB{}, first, mid - first, leaf});
    nodes_.push_back(Node{AABB{}, mid, first + count - mid, leaf});
    leafCap_.push_back(mid - first);
    leafCap_.push_back(cap - (mid - first));
    leafEdited_.resize(nodes_.size(), 0);
    nodes_[leaf].first = left;
    nodes_[leaf].count = 0;
    leafCap_[leaf] = 0;
    for (uint32_t c : {left, left + 1}) {
        recomputeLeaf(mesh, nodes_[c]);
        AABB box = nodes_[c].box;
        for (uint32_t ni = c; ni != 0;) { // the ancestors hold it (as they held the leaf), but grow them anyway
            ni = nodes_[ni].parent;
            nodes_[ni].box.expand(box);
            box = nodes_[ni].box;
        }
    }
    leafBits_.resize(nodes_.size());
}

void BVH::refitChanged(const Mesh& mesh) {
    constexpr uint32_t kMaxLeaf = 3 * kLeafSize;
    scratchLeaves_.clear();
    for (uint32_t leaf : editedLeaves_) {
        leafEdited_[leaf] = 0;
        if (nodes_[leaf].count > 0) recomputeLeaf(mesh, nodes_[leaf]);
        else nodes_[leaf].box = AABB();
        scratchLeaves_.push_back(leaf);
    }
    editedLeaves_.clear();
    // (refitLeaves recomputes the boxes again: cheap for a few leaves, and it grows the ancestors.)
    refitLeaves(mesh, scratchLeaves_);
    for (uint32_t leaf : scratchLeaves_)
        if (nodes_[leaf].count > kMaxLeaf) splitLeaf(mesh, leaf);
}

void BVH::syncTopologyChange(const Mesh& mesh, std::span<const uint32_t> changedSlots, std::span<const uint32_t> movedVerts) {
    const uint32_t nt = uint32_t(mesh.triangleCount());
    if (nodes_.empty() || triLeaf_.empty()) {
        build(mesh);
        return;
    }
    const uint32_t old = uint32_t(triLeaf_.size());
    for (uint32_t t : changedSlots)
        if (t >= nt) removeTriangle(t);
    for (uint32_t t = nt; t < old; ++t) removeTriangle(t); // (slots the list doesn't name)
    if (nt < old) resizeTriangles(nt);
    auto place = [&](uint32_t t) { // a live slot with no leaf yet: beside a triangle it shares a vertex with
        uint32_t nearby = ~0u;
        const glm::uvec3& tri = mesh.triangles[t];
        for (int c = 0; c < 3 && nearby == ~0u; ++c)
            for (uint32_t u : mesh.vertexTriangles(tri[c]))
                if (u != t && u < triLeaf_.size() && triLeaf_[u] != kNoLeaf) {
                    nearby = u;
                    break;
                }
        insertTriangle(mesh, t, nearby);
    };
    for (uint32_t t : changedSlots) {
        if (t >= nt) continue;
        if (t < triLeaf_.size() && triLeaf_[t] != kNoLeaf) touchTriangle(t);
        else place(t);
    }
    for (uint32_t t = old; t < nt; ++t)
        if (t >= triLeaf_.size() || triLeaf_[t] == kNoLeaf) place(t);
    for (uint32_t v : movedVerts)
        if (v < mesh.vertexCount())
            for (uint32_t t : mesh.vertexTriangles(v)) touchTriangle(t);
    refitChanged(mesh);
    if (degraded()) build(mesh);
}

bool BVH::degraded() const {
    // Rebuild once the edits rival the tree: boxes only grow, and moved leaves leave entries unused.
    const size_t live = triLeaf_.size();
    return unusedEntries_ > live / 2 + 1024 || editsSinceBuild_ > live + 4096;
}

size_t BVH::memoryBytes() const {
    auto bytes = [](const auto& v) { return v.capacity() * sizeof(v[0]); };
    return bytes(nodes_) + bytes(triIndices_) + bytes(triLeaf_) + bytes(leafCap_) + bytes(editedLeaves_) + bytes(leafEdited_) + vertBits_.memoryBytes() + leafBits_.memoryBytes() +
           bytes(queryLeaves_) + bytes(scratchLeaves_) + bytes(stack_) + bytes(nodeDirty_) + bytes(ownerVerts_) + bytes(borrowedVerts_) + bytes(leafCorners_) + bytes(leafOrder_) + bytes(leafPos_) +
           bytes(vertBegin_);
}

// Every box anew, the leaves from their triangles and the others from their two children's, left then right: the same boxes to the bit whoever works them
// out. The tree is cut into subtrees, each done by one thread from its leaves up; then the few nodes above them. Which leaf holds a triangle hasn't
// changed (whoever moves one writes that), so it isn't written again. The pool never makes us wait: inside one of its jobs, or while another thread has
// it, the subtrees are done here one after the other (core/ThreadPool.h).
void BVH::refitAll(const Mesh& mesh) {
    if (nodes_.empty()) return;
    const auto inner = [&](uint32_t ni) { return nodes_[ni].count == 0 && nodes_[ni].first != kNoLeaf; };
    const auto fromChildren = [&](uint32_t ni) {
        Node& n = nodes_[ni];
        AABB box = nodes_[n.first].box;
        box.expand(nodes_[n.first + 1].box);
        n.box = box;
    };
    constexpr size_t kSubtrees = 512, kAlone = 4096; // (so few nodes aren't worth waking threads for: one subtree)
    std::vector<uint32_t> tops{0}, next, above;
    for (bool split = nodes_.size() > kAlone; split && tops.size() < kSubtrees; tops.swap(next)) {
        split = false;
        next.clear();
        for (const uint32_t ni : tops) {
            if (!inner(ni)) {
                next.push_back(ni);
                continue;
            }
            split = true;
            above.push_back(ni);
            next.push_back(nodes_[ni].first), next.push_back(nodes_[ni].first + 1);
        }
    }
    poolFor(tops.size(), [&](size_t b, size_t e) {
        std::vector<uint32_t> open, met; // (no recursion: a tree much edited in one place can be deep)
        for (size_t t = b; t < e; ++t) {
            open.assign(1, tops[t]);
            met.clear();
            while (!open.empty()) {
                const uint32_t ni = open.back();
                open.pop_back();
                Node& n = nodes_[ni];
                if (inner(ni)) met.push_back(ni), open.push_back(n.first + 1), open.push_back(n.first);
                else n.box = n.count > 0 ? leafBox(mesh, n) : AABB(); // (an emptied leaf has none)
            }
            for (auto it = met.rbegin(); it != met.rend(); ++it) fromChildren(*it); // (a parent is met before its children)
        }
    }, 1, 2);
    for (auto it = above.rbegin(); it != above.rend(); ++it) fromChildren(*it);
}

} // namespace sf
