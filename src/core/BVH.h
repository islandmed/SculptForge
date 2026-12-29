// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <limits>

#include "core/IndexBits.h"
#include "core/Mesh.h"

#include <functional>
#include <span>
#include <vector>

namespace sf {

struct RayHit {
    float t = 0.0f;
    uint32_t triangle = 0;
    glm::vec3 position{0.0f};
    glm::vec3 normal{0.0f}; // geometric normal of the hit triangle
};

// Bounding volume hierarchy over a mesh's triangles. Supports ray casts,
// sphere queries for brushes, and cheap incremental refits while sculpting.
class BVH {
public:
    void build(const Mesh& mesh);
    // Nearest hit along the ray; hidden triangles (Mesh::hidden) are skipped, and with `frontOnly` (Backface culling, #68) those that look away from the
    // eye: they are passed over inside the search, so a face just behind one, or at the same distance, is not.
    bool raycast(const Mesh& mesh, const glm::vec3& origin, const glm::vec3& dir, RayHit& hit, bool frontOnly = false) const;
    // Whether raycast would hit anything, without looking for the nearest: the first face found, `by`. `most`: nothing lies farther along the ray than that (the caller knows).
    bool blocked(const Mesh& mesh, const glm::vec3& origin, const glm::vec3& dir, uint32_t& by, float most = std::numeric_limits<float>::max()) const;
    // Appends every vertex within `radius` of `center` to `out` (cleared first), in increasing index order.
    // Ignores visibility; brushes use sf::brushVertices, which filters hidden ones.
    void queryVertices(const Mesh& mesh, const glm::vec3& center, float radius, std::vector<uint32_t>& out) const;
    // queryVertices for an infinite cylinder: every vertex within `radius` of the line through `point` along
    // `axis` (a brush whose falloff is measured on screen reaches through the model along the view), or only
    // those within `halfLength` of `point` along it.
    void queryVerticesCylinder(const Mesh& mesh, const glm::vec3& point, const glm::vec3& axis, float radius,
                               std::vector<uint32_t>& out,
                               float halfLength = std::numeric_limits<float>::infinity()) const;
    // queryVertices for a capsule: every vertex within `radius` of the segment a..b (a fused batch of dabs along
    // a stroke, core/SculptBatch.cpp).
    void queryVerticesCapsule(const Mesh& mesh, const glm::vec3& a, const glm::vec3& b, float radius,
                              std::vector<uint32_t>& out) const;
    // Appends every triangle whose bounds touch the sphere (cleared first; hidden ones included).
    void queryTriangles(const Mesh& mesh, const glm::vec3& center, float radius, std::vector<uint32_t>& out) const;
    // Calls fn(triangles of the leaf) for every leaf whose box touches the sphere (hidden triangles included);
    // no per-triangle test, for callers that only need where the triangles are (texture painting's tiles).
    void forEachLeafInSphere(const glm::vec3& center, float radius,
                             const std::function<void(std::span<const uint32_t>)>& fn) const;
    // The vertex nearest `point` within `maxDist` (UINT32_MAX when none), by a depth-first walk with a fixed stack: no heap
    // allocation, and it leaves the leaves of the last queryVertices() alone (a bind-pose mirror asks per dab).
    uint32_t nearestVertex(const Mesh& mesh, const glm::vec3& point, float maxDist) const;
    // Updates bounds after the given vertices moved. A few leaves grow their ancestors' bounds (conservatively,
    // which keeps queries correct); many leaves (a big brush) recompute their ancestors from their children, in
    // parallel.
    void refit(const Mesh& mesh, std::span<const uint32_t> movedVerts);
    // refit() after only vertices the last queryVertices() returned moved (brush dabs): the query already
    // found the leaves holding them, so this skips looking them up.
    void refitQueried(const Mesh& mesh);
    // The leaves holding the vertices the last queryVertices() returned, and refit() given such leaves (from
    // one or more queries, each once: the Move brush keeps them for its whole stroke).
    std::span<const uint32_t> queriedLeaves() const { return queryLeaves_; }
    // The triangles of a leaf (empty for an inner node): every triangle with a vertex a query found is in one of
    // the leaves it listed.
    std::span<const uint32_t> leafTriangles(uint32_t leaf) const {
        const Node& n = nodes_[leaf];
        return n.count > 0 ? std::span<const uint32_t>(triIndices_.data() + n.first, n.count) : std::span<const uint32_t>();
    }
    void refitLeaves(const Mesh& mesh, std::span<const uint32_t> leaves);
    // Recomputes every box (same tree) after most of the mesh moved, e.g. a whole Part transformed: the leaves on every core.
    void refitAll(const Mesh& mesh);

    // Dynamic topology (core/Dyntopo.h): a few triangles at a time added, removed or renumbered without a
    // rebuild. insertTriangle puts triangle t (a new last index, or one removeTriangle freed) in the leaf of
    // triangle `nearby` (or, if that isn't in the tree, the leaf its centroid falls in); refitChanged() then
    // recomputes the boxes of every leaf edited since the last call (growing ancestors, as refit does) and
    // splits leaves that grew too big. Boxes only grow, so after many edits rebuild when degraded() says so.
    void insertTriangle(const Mesh& mesh, uint32_t t, uint32_t nearby);
    void removeTriangle(uint32_t t);
    // Triangle `from` is now numbered `to` (a free index); a freed last index can then be dropped with resizeTriangles.
    void renumberTriangle(uint32_t from, uint32_t to);
    void resizeTriangles(size_t count);
    // Marks the leaf holding t for refitChanged (its triangle moved).
    void touchTriangle(uint32_t t);
    void refitChanged(const Mesh& mesh);
    bool degraded() const;
    // Brings the tree up to date after the mesh's triangles changed in the listed slots and/or the vertices
    // `movedVerts` moved (an undo of a dynamic-topology stroke: the mesh now has its adjacency for this state, no
    // dead slots). Slots at or past the mesh's triangle count leave the tree, new ones join the leaf of a neighbour,
    // changed ones are refitted in place; every other triangle keeps its leaf. Falls back to build() when the tree
    // doesn't match (empty) or has degraded.
    void syncTopologyChange(const Mesh& mesh, std::span<const uint32_t> changedSlots, std::span<const uint32_t> movedVerts);
    size_t triangleCount() const { return triLeaf_.size(); }

    size_t nodeCount() const { return nodes_.size(); }

    // Per-node padding (micro levels: the largest displacement under each node, core/Micro.cpp MicroReach). The
    // padded queries grow every node's box, and each leaf triangle's, by pad[node] (one value per node) plus
    // `extra`; the caller then tests each triangle exactly. Leaves and parents for keeping pads up to date:
    // structureSerial() changes whenever nodes or the triangle-to-leaf map do (build, dynamic edits).
    uint64_t structureSerial() const { return structure_; }
    uint32_t leafOf(uint32_t tri) const { return tri < triLeaf_.size() ? triLeaf_[tri] : kNoLeaf; }
    uint32_t parentOf(uint32_t node) const { return nodes_[node].parent; }
    // Child nodes have larger indices than their parent (a reverse sweep sees children first).
    bool isInner(uint32_t node) const { return nodes_[node].count == 0 && nodes_[node].first != kNoLeaf; }
    uint32_t leftChild(uint32_t node) const { return nodes_[node].first; }
    const AABB& nodeBox(uint32_t node) const { return nodes_[node].box; }
    void queryTrianglesPadded(const Mesh& mesh, const glm::vec3& center, float radius, std::span<const float> pad, float extra,
                              std::vector<uint32_t>& out) const;
    // The triangles of every leaf whose padded box the ray (from origin along dir, t >= 0) crosses.
    void rayTrianglesPadded(const Mesh& mesh, const glm::vec3& origin, const glm::vec3& dir, std::span<const float> pad, float extra,
                            std::vector<uint32_t>& out) const;
    size_t memoryBytes() const;
    // Each vertex has one owner leaf (the first leaf holding it, in the order queryVertices walks), listed leaf by leaf
    // in that order. A sphere or capsule query then takes a leaf, or a whole subtree, that lies inside the shape as one
    // range of that list instead of reading every triangle's corners (a vertex is in six triangles): the same vertices,
    // the same leaves, in the same order. build() does NOT make the list (it would add a third to every build): the
    // app makes it for the mesh being sculpted in short steps while nothing else happens. Until it is ready, and after
    // any dynamic edit (which drops it, half-made or whole), queries read the triangles as before, with the same
    // result. It is part of the tree's memory (6.5 bytes a triangle with the corners below): an undo step that keeps a tree keeps its list.
    //   advanceVertexOwners(mesh, ms): works on the list for about `ms` (0: until done). True when nothing is left to
    //     do: the list is ready, or this tree is not this mesh's. The mesh's triangles must be the tree's between
    //     calls (every change of them goes through the tree, which starts the list again).
    //   addVertexOwners(mesh): all of it at once (tests, benches): the same steps, so the same list byte for byte.
    // With it come each leaf's distinct corners: the vertices it owns, and those it borrows from other leaves. A leaf's box after a dab is
    // then the box of about 14 vertices read once each, not of 40 corners looked up through two tables: the same box. Dropped with the list.
    bool hasVertexOwners() const { return ownValid_; }
    bool vertexOwnersStarted() const { return ownStage_ != 0; }
    bool advanceVertexOwners(const Mesh& mesh, double budgetMs);
    void addVertexOwners(const Mesh& mesh) { advanceVertexOwners(mesh, 0.0); }
    void dropVertexOwners();
    // What the finished list and its making take, in bytes (asked before starting: no room, no list).
    size_t vertexOwnersBytes(const Mesh& mesh) const;
    // The time spent on the list so far, in ms: benches print it.
    double vertexOwnersBuildMs() const { return ownersBuildMs_; }
    // The longest single step so far, in ms (what one frame waited for at most).
    double vertexOwnersLongestMs() const { return ownersLongestMs_; }
    // The vertices owned by the leaves under `node`, when the list is ready and this tree's mesh is `mesh` (ownsFor). A vertex inside a shape lies inside
    // the box of every leaf holding it, its owner's too: the owned of the leaves a shape meets miss none of them.
    bool ownsFor(const Mesh& mesh) const { return ownersFit(mesh); }
    std::span<const uint32_t> ownedUnder(uint32_t node) const;
    // The list itself (tests compare one made in steps with one made at once).
    std::span<const uint32_t> vertexOwnerList() const { return ownerVerts_; }
    // Whether refits read the leaves' distinct corners (the list is ready, and its borrowed corners fitted the room set aside for them).
    bool hasLeafCorners() const { return ownValid_ && !leafCorners_.empty(); }
    // Every leaf's box is its triangles' own and every inner box holds its children's (tests; reads the whole mesh).
    bool tight(const Mesh& mesh) const;
    // Exchanges the trees (whole-mesh undo steps keep the other mesh's tree, so undo doesn't rebuild one). Both then
    // report a new structureSerial(), so caches keyed on it (Micro) never take a swapped tree for the old one.
    void swapTree(BVH& other);

private:
    struct Node {
        AABB box;
        uint32_t first = 0; // leaf: offset into triIndices_, inner: index of left child (right = first + 1)
        uint32_t count = 0; // > 0 for leaves
        uint32_t parent = 0;
    };

    AABB leafBox(const Mesh& mesh, const Node& n) const;
    AABB cornersBox(const Mesh& mesh, uint32_t leaf) const; // the same box from the leaf's distinct corners (hasLeafCorners)
    void recomputeLeaf(const Mesh& mesh, Node& n); // its box, and triLeaf_ for its triangles

    std::vector<Node> nodes_;
    uint64_t structure_ = 0;
    std::vector<uint32_t> triIndices_;
    std::vector<uint32_t> triLeaf_;

    // Dynamic edits: per node the room its leaf has in triIndices_ (empty until the first edit), the leaves
    // edited since refitChanged (each once, flagged in leafEdited_), and how many entries of triIndices_ are no
    // longer used (leaves that moved to make room) or were added since the build.
    std::vector<uint32_t> leafCap_, editedLeaves_;
    std::vector<uint8_t> leafEdited_;
    size_t unusedEntries_ = 0, editsSinceBuild_ = 0;
    static constexpr uint32_t kNoLeaf = ~0u;
    void editLeaf(uint32_t leaf);
    void refitAncestors(std::span<const uint32_t> leaves); // refitLeaves for many leaves, in parallel
    void splitLeaf(const Mesh& mesh, uint32_t leaf);

    template <class Shape>
    void queryVerticesIn(const Mesh& mesh, const Shape& shape, std::vector<uint32_t>& out) const;
    bool ownersFit(const Mesh& mesh) const { return ownValid_ && ownTriangles_ == mesh.triangleCount() && ownVertices_ == mesh.vertexCount(); }
    // Vertex owners: ownerVerts_ = the owned vertices, leaf by leaf in walk order (right child first); leafOrder_ = the
    // non-empty leaves in that order; per node leafPos_ = how many leaves come before its subtree, vertBegin_ = how many
    // owned vertices do.
    std::vector<uint32_t> ownerVerts_, leafOrder_, leafPos_, vertBegin_;
    // The leaves' distinct corners: per non-empty leaf in walk order (and one entry more, the end) where its owned ones begin in ownerVerts_ and
    // its borrowed ones in borrowedVerts_. Empty: more of them than the room set aside, or a leaf of very many triangles: the boxes read the triangles (never a copy in one step).
    struct LeafCorners {
        uint32_t owned = 0, borrowed = 0;
    };
    std::vector<uint32_t> borrowedVerts_;
    std::vector<LeafCorners> leafCorners_;
    bool cornersFit_ = false;
    void giveUpCorners(); // the boxes read the triangles from here on
    void addCorner(uint32_t v, uint32_t leaf); // to ownerVerts_ or borrowedVerts_ (advanceVertexOwners)
    size_t ownTriangles_ = 0, ownVertices_ = 0;
    bool ownValid_ = false;
    uint8_t ownStage_ = 0; // 0 no list, 1 its arrays grow, 2 the walk, 3 ready (ownValid_)
    std::vector<uint32_t> ownStack_; // the walk's nodes still to visit
    std::vector<uint64_t> ownSeen_;  // the vertices listed so far, a bit each
    double ownersBuildMs_ = 0.0, ownersLongestMs_ = 0.0;
    mutable IndexBits vertBits_;               // queryVertices: the vertices found so far
    mutable std::vector<uint32_t> queryLeaves_; // the leaves holding them, for refitQueried()
    mutable std::vector<uint32_t> queryTasks_, queryNext_;
    mutable std::vector<std::vector<uint32_t>> queryParts_;
    IndexBits leafBits_; // refit: the leaves to recompute
    std::vector<uint8_t> nodeDirty_; // refitAncestors: the inner nodes to recompute (all 0 between calls)
    std::vector<uint32_t> scratchLeaves_;
    mutable std::vector<uint32_t> stack_;
};

// The app's step for the mesh being sculpted, once a frame: works on the tree's owner list (BVH::advanceVertexOwners)
// for about `budgetMs` unless `busy` (a stroke, waiting dabs, the solver, a command or a background job). Returns
// whether frames are still wanted for it: false once the list is ready and false when it is not to be made at all
// (under kBrushListMinTriangles triangles, where the search is a fraction of a millisecond either way; `off`: Dynamic
// Topology is on, whose edits would drop it at once, or the tree is stale; without room for it in memory; a tree that is not this mesh's), so
// an idle app stops drawing.
inline constexpr size_t kBrushListMinTriangles = 1000000;
bool advanceBrushList(BVH& bvh, const Mesh& mesh, bool busy, bool off, double budgetMs = 4.0);
// ... and the same answer without doing any of the work (the frame loop's "is a frame wanted").
bool brushListWanted(const BVH& bvh, const Mesh& mesh, bool off);

} // namespace sf
