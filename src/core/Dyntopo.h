// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Dynamic topology (dynamic topology, Blender's Dyntopo): with it on, every brush dab first remeshes the
// surface under the brush towards one edge length, so a sphere can be pulled into horns or fingers without
// stretching its triangles, and a blockout needs no remeshing.
//
// Each dab, inside the brush radius only: edges longer than 4/3 of the target are split at their midpoint
// (longest first), edges shorter than 3/5 of it are collapsed (shortest first, where that keeps the surface
// manifold, turns no triangle over, makes no long edge and leaves no vertex with fewer than three neighbours),
// edges are flipped where that evens out the valences, and the vertices that changed are relaxed along the
// surface. Boundaries, face group borders and the symmetry plane are kept: their vertices only slide along them.
// Masked and hidden parts are left alone. With symmetry on, every operation is done on its mirror images at the
// same time, so mirrored dabs make mirrored topology.
//
// Quads under the brush become triangles. UVs (and so a painted texture) are kept by a transfer after the dab's
// operations: the topology runs exactly as on a Part without UVs, then every triangle a dab changed takes its
// corners' UVs from the closest points of the surface as it was before the dab (saveUv / transferUvs), one chart
// for the whole triangle, so a triangle never spans a seam. Where the surface grew past its charts the paint
// stretches (Auto UV again to give it room). Undo brings back the exact UVs.
// Meshes with subdivision levels can't be remeshed (as , delete the levels first).
//
// The mesh stays valid after every dab (no dead entries): elements a dab removed are filled from the end of
// the arrays. The BVH and the renderer follow incrementally (BVH::insertTriangle..., Mesh::changedTriangles), and
// the stroke's undo step keeps only the vertex and triangle slots it touched (TopologyUndo).
#pragma once

#include "core/BVH.h"
#include "core/Mesh.h"
#include "core/Symmetry.h"

#include <glm/glm.hpp>

#include <algorithm>
#include <cstdint>
#include <initializer_list>
#include <memory>
#include <span>
#include <string>
#include <unordered_set>
#include <utility>
#include <vector>

namespace sf {

struct DyntopoSettings {
    bool enabled = false;
    // false: the detail follows the brush size (dynamic topology: zoom in or shrink the brush for finer triangles);
    // true: one detail size for the whole mesh, relative to its size.
    bool constantDetail = false;
    float detail = 0.5f; // 0 (coarse) .. 1 (fine)
    // How much Smooth (Shift) remeshes while dynamic topology is on (from the discussions): 0 = smooth only, the
    // topology stays; 1 (the default, as before) = it remeshes toward twice the edge length, so smoothing also
    // simplifies. In between it remeshes toward 1 + smoothRemesh times the edge length.
    float smoothRemesh = 1.0f;
};

// The edge-length scale Smooth remeshes with (0 = it doesn't remesh): 1 + smoothRemesh, as above.
inline float dyntopoSmoothScale(const DyntopoSettings& s) {
    return s.smoothRemesh <= 0.005f ? 0.0f : 1.0f + std::min(s.smoothRemesh, 1.0f);
}

// The edge length dabs of world radius `radius` remesh towards, on a mesh whose bounding box diagonal is `diagonal`.
float dyntopoEdgeLength(const DyntopoSettings& s, float radius, float diagonal);

// Why `mesh` can't be remeshed by dynamic topology ("" when it can).
std::string dyntopoBlocker(const Mesh& mesh);
// "Dynamic topology on: Detail 50 (follows the brush size)".
std::string dyntopoSummary(const DyntopoSettings& s);

class CommandRegistry;
// dyntopo: on / off, Detail, constant detail (core/DyntopoCommands.cpp).
void registerDyntopoCommands(CommandRegistry& registry);

// Per-vertex and per-triangle values of a mesh at some slots (arrays the mesh doesn't have stay empty).
struct TopologyVertexValues {
    std::vector<glm::vec3> positions, colors, base, paintBase;
    std::vector<float> mask;
    std::vector<std::vector<glm::vec3>> deltas, paintColors; // per sculpt layer / paint layer
    std::vector<std::vector<float>> paintAlphas;
    size_t bytes() const;
};
struct TopologyTriangleValues {
    std::vector<glm::uvec3> triangles;
    std::vector<uint32_t> facegroups, quadPartners;
    std::vector<uint8_t> hidden;
    std::vector<glm::vec2> uvs; // 3 per slot (the corners' texture coordinates)
    size_t bytes() const;
};

// The undo of a dynamic-topology stroke: the vertex and triangle slots it touched (in either state), the
// element counts of the other state and its values at those slots (those below its counts). Applying swaps
// them with the mesh's, so the record then holds the inverse; the caller rebuilds topology, normals and BVH.
struct TopologyUndo {
    uint32_t vertexCount = 0, triangleCount = 0;
    std::vector<uint32_t> vertexSlots, triangleSlots;
    TopologyVertexValues vertices;
    TopologyTriangleValues triangles;
    // Slots whose positions / colours must be worked out again from layers after applying (only when brush undo
    // entries from before the stroke's first remesh were merged in; normally every value is exact).
    std::vector<uint32_t> reevaluate;
    void swapWith(Mesh& mesh);
    size_t bytes() const;
};

struct DyntopoStats {
    size_t splits = 0, collapses = 0, flips = 0;
    size_t necksCut = 0;  // tiny rings (a neck thinned to nothing) cut out and capped by cutNecks
    size_t dissolved = 0; // vertices merged away by dissolvePass (hair-thin strands; 0 on any mesh without needles)
    size_t collapseTries = 0; // collapse candidates looked at (most can fail: features, link condition)
    size_t maxRegion = 0, maxOps = 0; // the most triangles one remesh looked at, and the most operations it did
    size_t limited = 0;  // remeshes whose region was cut to maxRegionTriangles
    size_t unpaired = 0; // operations whose mirror image wasn't found (an asymmetric mesh, or one edited without symmetry)
    // Where remesh()'s milliseconds went, summed over remeshes: finding the region, each pass, rings + normals + BVH.
    double gatherMs = 0.0, splitMs = 0.0, collapseMs = 0.0, flipMs = 0.0, relaxMs = 0.0, finishMs = 0.0;
};

// Remeshes the surface under brush dabs (see the top of this file). One per Sculptor; a stroke's first remesh
// starts recording, finish() ends the stroke.
class DynamicTopology {
public:
    // The most triangles one dab looks at (see limitRegion): about 40 ms of a dab on a dense Part; a brush covering
    // more is remeshed over the nearest ones. (A member so a test can set it low on a small mesh.)
    size_t maxRegionTriangles = 100000;
    // Candidates a pass looks at per operation it may do: most fail where face groups, borders or masks are
    // everywhere (a collapse needs a free end or a feature edge), and a pass that only stopped at its operations
    // scanned every edge of the brush's disc, seconds a dab on a dense Part.
    static constexpr size_t kTriesPerOp = 4;
    // Refine only (the topology refresh gesture, Sculptor::refreshTopologyDab): edges longer than 1.5 times the target
    // (4/3 for a brush) are split, valences evened and the changed vertices relaxed as always, but no edge is collapsed for being short (a
    // squashed sliver is still repaired), and only the vertices the stroke added are relaxed (the ones that were there
    // stay bit for bit), so detail finer than the target is never coarsened and nothing is moved: only the stretched part of
    // the surface under the brush changes.
    bool refineOnly = false;
    // Refine only: edges shorter than this are collapsed as well (0: none but a squashed sliver's). Tendril's refine pass sets it
    // (Sculptor::refineTendril), so the material its tip squeezes is coarsened back where the pull bunched it, and nowhere else.
    float refineCollapse = 0.0f;
    // Remeshes within `radius` of `center` and of its symmetric copies (`mirrors` as Sculptor::copies makes them:
    // mirror images and radial turns, the identity first) towards edges of `edgeLength`. Returns false when
    // nothing changed.
    bool remesh(Mesh& mesh, BVH& bvh, const glm::vec3& center, float radius, float edgeLength,
                std::span<const SymCopy> mirrors);
    // The vertices the last remesh renumbered (old slot, new slot), for per-vertex stroke state.
    std::span<const std::pair<uint32_t, uint32_t>> movedVertices() const { return moved_; }
    // The vertex slots the last remesh added to the stroke's undo record (their stroke-start state is there).
    std::span<const uint32_t> recordedVertices() const { return recordedNow_; }
    // The stroke changed the mesh's topology (or recorded it).
    bool active() const { return mesh_ != nullptr; }
    // The ends that cuts made on this surface are kept from stroke to stroke; another surface (a Part, a file) starts with none.
    void forgetCutEnds() { cutEnds_.clear(); }
    size_t cutEnds() const { return cutEnds_.size(); }
    // Keeps vertex slot v's stroke-start state in the stroke's undo record (the brush calls it before moving or
    // painting a vertex while the stroke remeshes; no-op when it is recorded already or nothing is remeshed).
    void recordStrokeStart(uint32_t v) {
        if (mesh_ && v < mesh_->vertexCount()) recordVertex(v);
    }
    // Vertex slot v is in the stroke's undo record (its stroke-start state is kept there).
    bool recordedVertex(uint32_t v) const { return v < vertRec_.size() * 64 && ((vertRec_[v >> 6] >> (v & 63)) & 1); }
    // Ends the stroke: packs the mesh's adjacency, rebuilds the BVH if the edits wore it down, and returns the
    // undo record (null when the stroke didn't remesh).
    std::unique_ptr<TopologyUndo> finish(Mesh& mesh, BVH& bvh);
    // finish() for the mesh the stroke remeshed (null when none).
    Mesh* strokeMesh() const { return mesh_; }
    BVH* strokeBvh() const { return bvh_; }

    // Smooth dabs set it: remesh() also dissolves hair-thin strands (see dissolvePass). Other brushes leave strands alone.
    bool dissolveNeedles = false;
    // A triangle is a needle when its height over its longest edge is under this fraction of the target edge length. (A fifth
    // was tried for #244: it took a 4%-thick shell's rim apart, whose equator vertices have only thin triangles.)
    static constexpr float kNeedleWidth = 0.05f;

    DyntopoStats stats;   // since the last reset
    double lastMs = 0.0;  // the last remesh's time

    // Triangles around these vertices that lie against a neighbour across an edge (their normals more than 90 degrees
    // apart): what SF_DYN_TRACE=1 counts before and after every operation, printing the ones that made a fold (#244).
    size_t foldsAround(std::initializer_list<uint32_t> verts) const;
    static bool trace();
    // A triangle against its edge neighbours: its unit normal's dot with the mean of theirs under this (the split's bend
    // check; #244: a bent midpoint where the end normals are off turned a new triangle against the surface, and the fan
    // of slivers that grew from it knotted a fine stroke).
    static constexpr float kFoldDot = 0.2f;
    // Most triangles around one vertex that a split or a collapse may make (a regular surface has 6): past it, the operation waits.
    static constexpr size_t kMaxValence = 16;
    // Most triangles a collapse may join at one vertex: twice that, so two mid-valence neighbours (11 or 12 each) can merge into 18-20
    // where a knot of them comes apart. Still a few dozen, not the thousands #244's hub walked every dab (head trajectories: max fan 15).
    static constexpr size_t kMaxCollapseValence = 2 * kMaxValence;
    // Sharp edges are kept: no curved midpoint at or beside one. A sharp edge is where a face is more than 40
    // degrees off the vertex normal (a box edge is 45, an icosahedron's vertex 37). Off for Tendril: it pulls a thin round horn,
    // whose few sides look like sharp edges and must be curved round.
    bool keepSharp = true;
    static constexpr float kSharpCos = 0.766f;
    // Test-only hook: the names of guards to run without (split, needle, edge, valence, crease), so a test
    // can measure each one's effect on its own (tests/test_dyn_fold_needle.cpp reads SF_DYN_GUARDS_OFF into it). Empty in the app.
    static void disableGuardsForTests(std::string names);
    static bool guardOff(const char* name);

private:
    struct Edge {
        float len2;
        uint32_t a, b;
    };

    // Recording (the stroke's undo), and what changed this remesh (for rings, normals, BVH and renderer).
    void recordVertex(uint32_t v);
    void recordTriangle(uint32_t t);
    void markVertex(uint32_t v);
    void markTriangle(uint32_t t);
    // Elements.
    uint32_t newVertex();
    void interpolateVertex(uint32_t v, uint32_t a, uint32_t b, float t, const glm::vec3& position);
    void killVertex(uint32_t v);
    uint32_t newTriangle(const glm::uvec3& tri, uint32_t like);
    void setTriangle(uint32_t t, const glm::uvec3& tri);
    void killTriangle(uint32_t t);
    void unpairQuad(uint32_t t);
    void vtInsert(uint32_t v, uint32_t t);
    void vtErase(uint32_t v, uint32_t t);
    void vtReplace(uint32_t v, uint32_t from, uint32_t to);
    void moveVertex(uint32_t from, uint32_t to);
    void moveTriangle(uint32_t from, uint32_t to);
    void compact();
    // UV transfer (a no-op on a mesh without UVs): beginUvDab at a dab's start, saveUv before anything changes a triangle, transferUvs after the operations.
    void labelCharts();
    void beginUvDab();
    void saveUv(uint32_t t);
    void saveVertexUvs(uint32_t v);
    void buildUvGrid();
    void buildUvMask();
    static uint64_t hashUvs(const Mesh& m);
    bool uvFits(const glm::vec2* u) const; // a triangle with these UVs samples only texels the charts cover
    void transferUvs();
    struct UvHit {
        uint32_t tri = 0, chart = 0;
        glm::vec3 bary{0.0f};
        bool tied = false; // another chart is about as close
        float dist2 = 0.0f;
    };
    bool nearestUv(const glm::vec3& p, uint32_t chart, bool anyChart, float tie, UvHit& out) const;
    // Queries (from the triangle lists, which are always current).
    int edgeTriangles(uint32_t a, uint32_t b, uint32_t* out) const; // up to 4
    void ring(uint32_t v, std::vector<uint32_t>& out) const;
    bool locked(uint32_t v) const;
    bool planeVertex(uint32_t v) const;
    // Every face around v (slivers aside) is within acos(cosine) of `normal`.
    bool facesWithin(uint32_t v, const glm::vec3& normal, float cosine) const;
    bool featureEdge(uint32_t a, uint32_t b) const;
    int featureEdges(uint32_t v, uint32_t* other) const;
    bool boundaryVertex(uint32_t v) const;
    int fanValence(uint32_t v, bool* boundary) const; // ring(v)'s size without building it (-1: a fan past 32 triangles)
    float len2(uint32_t a, uint32_t b) const;
    bool inside(uint32_t a, uint32_t b, bool mirrored = false) const;
    // An edge to remesh: under the brush, or under a mirror image of it with no image on the brush's side (an
    // asymmetric mesh: that side is remeshed on its own).
    bool candidate(uint32_t a, uint32_t b) const;
    glm::vec3 faceNormalAt(uint32_t v) const;
    // Symmetry: the mirror images of vertex v (kNone where unknown).
    uint32_t mirrorOf(size_t mirror, uint32_t v) const;
    void setMirror(size_t mirror, uint32_t v, uint32_t w);
    void matchMirrors(const std::vector<uint32_t>& verts);
    static uint64_t gridKey(const glm::ivec3& cell);
    size_t gridSlot(uint64_t key) const;
    uint32_t nearestListed(const glm::vec3& p) const;
    uint32_t resolveMirror(size_t mirror, uint32_t v) const;
    void forgetMirror(size_t mirror, uint32_t v);
    void orbit(uint32_t a, uint32_t b, std::vector<std::pair<uint32_t, uint32_t>>& out) const;
    bool orbitSharesTriangle(const std::vector<std::pair<uint32_t, uint32_t>>& edges) const;
    // Operations.
    void splitPass();
    void splitOrbit(uint32_t a, uint32_t b, int depth);
    uint32_t split(uint32_t a, uint32_t b);
    void collapsePass();
    bool collapseTarget(uint32_t a, uint32_t b, uint32_t& keep, uint32_t& drop, glm::vec3& p) const;
    bool collapseKeepsTopology(uint32_t keep, uint32_t drop) const;
    bool canCollapse(uint32_t keep, uint32_t drop, const glm::vec3& p) const;
    // Smooth only (dissolveNeedles): a vertex all of whose triangles are needles (a hair-thin strand) is merged onto a
    // neighbour, a strand at a time from its end, until nothing of it is left.
    void dissolvePass();
    void cutNecks(); // (dissolvePass's first step: a neck thinned to nothing is cut and both ends are capped)
    struct NeckPlan {
        std::vector<uint32_t> verts, star; // what goes: the thin ring or strand (sorted) and every triangle touching it
        std::vector<uint32_t> loops[2];    // the open ends it leaves, and for each a triangle outside it (the cap takes its face group)
        uint32_t like[2] = {0, 0};
        size_t sides = 2; // 1: a hair with a free end (one opening, at its base)
    };
    bool planNeck(std::vector<uint32_t> verts, NeckPlan& out, size_t sides = 2) const;
    bool findHair(uint32_t from, const std::unordered_set<uint32_t>& ends, std::unordered_set<uint32_t>& seen, NeckPlan& out) const;
    std::unordered_set<uint32_t> followCutEnds();
    void growNeck(NeckPlan& neck) const;
    void trimStumps(NeckPlan& neck) const;
    bool neckBodies(const std::vector<NeckPlan>& necks, std::vector<uint32_t>& crumbTris, std::vector<uint32_t>& crumbVerts,
                    std::vector<uint8_t>& dropped) const;
    void settleCaps(const std::vector<uint32_t>& caps);
    bool neckCapFan(const std::vector<uint32_t>& loop, std::vector<glm::uvec3>& tris) const;
    bool needleTriangle(uint32_t t) const;
    void collapse(uint32_t keep, uint32_t drop, const glm::vec3& p);
    void flipPass();
    bool flipGain(uint32_t a, uint32_t b, uint32_t& c, uint32_t& d) const;
    void flip(uint32_t a, uint32_t b, uint32_t c, uint32_t d);
    void relaxPass();
    void pushEdgesAround(uint32_t v, bool longer);
    void limitRegion();
    void gatherRegion();
    void queryRegion();

    Mesh* mesh_ = nullptr;
    BVH* bvh_ = nullptr;
    uint32_t startVertices_ = 0, startTriangles_ = 0;
    std::unique_ptr<TopologyUndo> undo_; // stroke-start values of the recorded slots (in the undo's layout)
    std::vector<uint64_t> vertRec_, triRec_;

    // The current remesh.
    glm::vec3 center_{0.0f};
    float radius_ = 0.0f, target_ = 0.0f, splitLen2_ = 0.0f, collapseLen2_ = 0.0f, eps_ = 0.0f;
    std::vector<SymCopy> mirrorSigns_; // the symmetric copies, without the identity
    std::vector<size_t> mirrorInverse_; // per copy, the index (in mirrorSigns_) of its inverse
    // Per mirror: each vertex's image (valid where stamp == mirrorStamp_, so a new remesh forgets them all).
    struct MirrorMap {
        std::vector<uint32_t> to, stamp;
    };
    std::vector<MirrorMap> mirrorMaps_;
    uint32_t mirrorStamp_ = 0;
    std::vector<uint64_t> gridKeys_; // matchMirrors' search grid
    std::vector<uint32_t> lockStamp_; // flipPass: locked() per vertex, (epoch << 1) | locked
    uint32_t lockEpoch_ = 0;
    std::vector<uint32_t> matchSlot_; // matchMirrors: each listed vertex's place in its list (valid for the listed ones only)
    std::vector<uint32_t> gridHead_, gridNext_;
    std::vector<glm::vec3> gridPos_; // matchMirrors: the listed vertices' positions, in list order
    float gridCell_ = 1.0f;
    size_t listed_ = 0;                  // matchMirrors: how many vertices it listed
    std::vector<uint8_t> lazyMirror_;    // per mirror: pairs worked out on first use (resolveMirror)
    std::vector<uint32_t> seen_, regionVerts_; // gatherRegion: vertices listed this remesh (seen_ == mirrorStamp_)
    std::vector<float> capDist_;
    bool cut_ = false; // the current remesh's region was cut (limitRegion)
    float meshEdge_ = 0.0f; // the mesh's edge length under the brush (limitRegion)
    std::vector<uint8_t> deadV_, deadT_;
    // The surface before this dab, for transferUvs: the triangles near the brush (3 corners each: position, UV,
    // vertex), their chart (triangles joined along edges whose two ends have one UV on both sides), and a grid.
    struct UvSnap {
        std::vector<uint32_t> slot;                 // the triangle's slot
        std::vector<glm::vec3> pos;                 // 3 per triangle
        std::vector<glm::vec2> uv;                  // 3 per triangle
        std::vector<glm::uvec3> ids;                // vertex ids
        std::vector<uint32_t> chart;                // chart label (a representative triangle)
        std::vector<uint8_t> usable;                // not degenerate
        glm::vec3 lo{0.0f}, cell{1.0f};
        glm::ivec3 dims{1};
        std::vector<uint32_t> head, items;          // CSR grid: cell -> triangles
        size_t count() const { return slot.size(); }
    };
    UvSnap snap_;
    std::vector<uint32_t> uvCandidates_;
    std::vector<int8_t> chartSign_; // per chart label: which way its UVs turn (+1 / -1)
    std::vector<uint32_t> chartOf_; // per triangle slot: its chart (a representative triangle), while the Part has UVs
    std::vector<uint32_t> triStamp_, triSaved_; // per slot: saved this dab (stamp) and where in snap_
    uint32_t dabTriangles_ = 0;
    static constexpr int kUvMask = 1024;
    std::vector<uint8_t> uvMask_; // the texels the charts covered when the stroke began, and one round them
    bool uvOn_ = false;
    uint64_t uvHash_ = 0; // of the UVs and triangles the last stroke left (chartOf_ and uvMask_ describe them)
    std::vector<uint32_t> snapStamp_, snapHead_, snapNext_; // per vertex: its corners in the snapshot (a list), valid when the stamp is this dab's
    uint32_t dabStamp_ = 0, hitGen_ = 0;
    struct VertexHit {
        UvHit hit;
        bool ok = false;
    };
    std::vector<uint32_t> hitStamp_; // transferUvs: a moved vertex's closest point, found once per dab
    std::vector<VertexHit> hits_;
    std::vector<uint32_t> freeV_, freeT_;
    std::vector<uint32_t> changedV_, changedT_, regionTris_, slivers_;
    struct CutEnd {
        glm::vec3 at;
        uint32_t vertex;
    };
    std::vector<uint32_t> endLooked_; // followCutEnds: the search that last looked at each vertex
    uint32_t endLook_ = 0;
    std::vector<CutEnd> cutEnds_; // where the ends lie that cutNecks made, kept from stroke to stroke (followCutEnds)
    std::vector<uint32_t> mirrorTris_; // the triangles under the brush's mirror images (queryRegion)
    std::vector<uint8_t> changedVFlag_;
    std::vector<Edge> heap_;
    std::vector<std::pair<uint32_t, uint32_t>> moved_;
    std::vector<uint32_t> recordedNow_;
    mutable bool orbitIncomplete_ = false; // the last orbit() missed a mirror image
    mutable std::vector<std::pair<uint32_t, uint32_t>> orbitScratch_; // candidate()
    size_t ops_ = 0, maxOps_ = 0;
    mutable std::vector<uint32_t> scratch_, scratch2_, ringA_, ringB_, ringC_, lockScratch_;
};

} // namespace sf
