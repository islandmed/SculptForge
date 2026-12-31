// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/IndexBits.h"
#include "core/PaintLayer.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <limits>
#include <memory>
#include <functional>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace sf {

struct PaintTexture;
struct MultiresStack;
struct FrozenLevels;
struct SubdivTopology;
struct ImplicitAdjacency;
struct MicroMesh;
struct SelectionSetList;
struct SkinRig;

// The vertices or triangles around a vertex (Mesh::neighbors, Mesh::vertexTriangles), in ascending order: a view
// of the mesh's adjacency lists or, where the mesh's adjacency is implicit, the list itself. Use it like a span
// (but don't keep a pointer into it past its lifetime).
class IndexRing {
public:
    static constexpr uint32_t kCapacity = 64;
    IndexRing() = default;
    IndexRing(const uint32_t* b, const uint32_t* e) : ptr_(b), size_(uint32_t(e - b)) {}
    const uint32_t* data() const { return ptr_ ? ptr_ : buf_; }
    const uint32_t* begin() const { return data(); }
    const uint32_t* end() const { return data() + size_; }
    size_t size() const { return size_; }
    bool empty() const { return size_ == 0; }
    uint32_t operator[](size_t i) const { return data()[i]; }
    uint32_t front() const { return data()[0]; }
    uint32_t back() const { return data()[size_ - 1]; }

private:
    friend class Mesh;
    const uint32_t* ptr_ = nullptr; // null: the indices are in buf_
    uint32_t size_ = 0;
    uint32_t buf_[kCapacity]; // (not initialised: only the first size_ are used)
};

struct AABB {
    glm::vec3 min{std::numeric_limits<float>::max()};
    glm::vec3 max{std::numeric_limits<float>::lowest()};

    void expand(const glm::vec3& p) {
        min = glm::min(min, p);
        max = glm::max(max, p);
    }
    void expand(const AABB& b) {
        min = glm::min(min, b.min);
        max = glm::max(max, b.max);
    }
    bool valid() const { return min.x <= max.x; }
    glm::vec3 center() const { return (min + max) * 0.5f; }
    glm::vec3 extent() const { return max - min; }
};

// A sculpt layer: per-vertex offsets blended in with a weight. Layers are
// exported as glTF morph targets (blend shapes) for facial/corrective animation.
struct SculptLayer {
    std::string name;
    std::vector<glm::vec3> delta;
    float weight = 1.0f;
};

// Triangle mesh with vertex adjacency, suitable for sculpting.
//
// Optional attributes (see docs/architecture-attributes.md) are empty until
// a feature needs them, so plain meshes pay nothing. When present their size
// always matches the vertex / triangle / corner count; rebuildTopology()
// drops any that don't.
// One sphere of a Forge Sphere armature (core/Forge Spheres.h): the root is index 0 with parent -1; every other sphere
// grows from `parent`.
struct ForgeSphere {
    glm::vec3 center{0.0f};
    float radius = 1.0f;
    int parent = -1;
    std::string name; // a joint name ("left_elbow"; core/Mannequins.h poses by it); empty for a plain sphere
};

// A Tube's curve (core/Tube.h): control points the tube passes through, each with its own radius. Not empty =
// a Tube Part, whose triangles are swept along the curve until Bake.
struct TubePoint {
    glm::vec3 position{0.0f};
    float radius = 0.1f;
    bool sharp = false; // a corner: the curve ends at this point on each side and the tube is mitred there (else smooth through it)
    // Bezier handles dragged by hand (tube_handle), as offsets from `position` towards the point before (`hin`) and after
    // (`hout`). Without them (`handles` false) the smooth curve's own tangents are used (core/Tube.h: tubeHandles).
    bool handles = false;
    glm::vec3 hin{0.0f}, hout{0.0f};
    // This point's own Twist, Spin and Spread, used when the tube's Spiral goes along "each point" (spread below 0: the tube's).
    float twist = 0.0f, spin = 0.0f, spread = -1.0f;
};
constexpr int kTubeMaxSubdiv = 3;
struct TubeShape {
    std::vector<TubePoint> points;
    bool flatCaps = false; // flat ends instead of round
    bool mirrorX = false;  // a mirror copy across x = 0 (symmetry X)
    float edge = 0.0f;     // target edge length; 0 = from the radius (16 sides around the average)
    // Rope, Braid (three strands) and Sleeve (a hollow tube, open ends) are built from the round sweep, not one outline.
    enum class Profile : uint8_t { Round, Square, Triangle, Ribbon, Rope, Braid, Sleeve, Star };
    Profile profile = Profile::Round; // the cross-section (its "radius" is half its width)
    float thickness = 0.25f;          // Ribbon: its thickness as a fraction of its width
    float corner = 0.0f;              // Square: the corners' radius as a fraction of the half width (0 sharp, 1 round)
    int starPoints = 5;               // Star: how many points (3..12)
    float roll = 0.0f;                // degrees the cross-section is turned about the curve (the Turn slider)
    glm::vec3 up{0.0f};               // the first ring's orientation (0: automatic)
    float taperStart = 0.0f, taperEnd = 0.0f; // fraction of the length narrowing to a point at each end
    float twist = 0.0f;  // degrees the cross-section turns from the start to the end (on top of roll)
    float spin = 0.0f;   // degrees it turns per average radius of length (on top of roll and twist)
    int strands = 3;     // Rope/Braid: how many strands (1..8; a rope of one strand is a spring)
    float spread = 0.5f; // Rope/Braid: strand spacing (0.5: touching); Sleeve: wall thickness (half of it, as a fraction of the radius)
    // Where Twist, Spin and Spread take their values: one for the whole tube (Twist is then the total turn at the far
    // end), one at the start and one at the end, or each point's own; in between they blend along the length.
    enum class Along : uint8_t { Whole, Ends, Points };
    Along along = Along::Whole;
    float twistEnd = 0.0f, spinEnd = 0.0f, spreadEnd = 0.5f; // Ends: the far end's (twist, spin, spread are the start's)
    int subdiv = 0;      // the sweep's edges halved this many times (0..kTubeMaxSubdiv): a denser tube before Bake
    bool curve = false;  // a Curve Part: only the guide line (a thin wire) is swept until Tube from curve clears this
    // A kept curve only (core/TubeSource.h): where its tube Part was (PartFrame::linear and origin) when the points were
    // last there; a tube moved, turned or scaled since takes the points and radii along.
    glm::mat3 placedLinear{1.0f};
    glm::vec3 placedOrigin{0.0f};
    bool straight = false; // a polyline: straight spans between the points, sharp corners (else a smooth curve through them)
    bool empty() const { return points.empty(); }
};

// Curve bridge (core/CurveBridge.h): what a bridge Part is made from. `a` and `b` are the ids of the two curve
// Parts (Part::id; saved as list positions). `fingerprint` (the setup and the two curves' points) and `meshHash` (the
// strip as built) tell the refresh when the strip is out of date, or was sculpted by hand (it then stops following).
constexpr int kBridgeMaxRows = 64;
constexpr int kBridgeMaxSegments = 1000;
constexpr size_t kBridgeMaxQuads = 200000; // one strip's quads (rows x segments); fewer segments are used above it
constexpr float kBridgeMaxThickness = 1.0f;
struct BridgeSpec {
    uint32_t a = 0, b = 0;   // 0: not a bridge
    int rows = 6;            // quads across the strip, from curve a to curve b (1..kBridgeMaxRows)
    int segments = 0;        // quads along it (0: automatic, 1..kBridgeMaxSegments)
    float thickness = 0.0f;  // a fraction of the strip's average width (0: an open sheet; above 0 a closed solid)
    bool reverse = false;    // curve b is walked from its end (set when the curves are drawn in opposite directions)
    bool flip = false;       // the other face is the front
    bool surface = false;    // the rows between the curves are put on the nearest surface of the other Parts (curves drawn on a model)
    uint64_t fingerprint = 0;
    uint64_t meshHash = 0;
    bool active() const { return a != 0 && b != 0; }
};

// Tube source (core/TubeSource.h): the kept curve a tube (live or baked) was made from. `curve` is the id of a hidden Curve Part in
// the "Curves" folder; while `follow` holds, the tube is swept again whenever that curve changes (its points, its radii, its shape
// settings), until the tube itself is sculpted. `fingerprint` (the curve as last swept) and `meshHash` (the tube as built) tell
// the refresh when it is out of date or was changed by hand. `baked`: the tube is a plain mesh (no Mesh::tube).
struct TubeSourceLink {
    uint32_t curve = 0; // 0: none
    bool baked = false;
    bool uniform = false; // baked with Even edges (swept again in triangles of one size)
    bool follow = false;
    uint64_t fingerprint = 0;
    uint64_t meshHash = 0;
    uint64_t seen = 0; // where the Part's history stood when the refresh last looked for hand edits (not saved)
    bool active() const { return curve != 0; }
};

// A Part's frame: `axes` (columns, orthonormal, right-handed; turned by whole-Part rotations), `origin` (where the Part's own
// origin has gone: the point a whole-Part transform moves like any other) and `scale` (the uniform size the Part was given;
// for a non-uniform scale the cube root of the volume change, so approximate there). local = axes^T (world - origin) / scale.
// Identity for a Part nobody moved. Local symmetry reads the axes; its planes go through the Part's centre (symmetryPivot).
struct PartFrame {
    glm::mat3 axes{1.0f};
    glm::vec3 origin{0.0f};
    float scale = 1.0f;
    // The exact linear part of every whole-Part move so far (world = linear * local + origin), per-axis scales and mirrors
    // included: what a kept tube curve follows the Part by (core/TubeSource.h). Resetting the local axes leaves it.
    glm::mat3 linear{1.0f};
    bool identity() const { return axes == glm::mat3(1.0f) && origin == glm::vec3(0.0f) && scale == 1.0f && linear == glm::mat3(1.0f); }
    bool operator==(const PartFrame& o) const { return axes == o.axes && origin == o.origin && scale == o.scale && linear == o.linear; }
    bool operator!=(const PartFrame& o) const { return !(*this == o); }
};

class Mesh {
public:
    std::vector<glm::vec3> positions;
    std::vector<glm::vec3> normals;
    std::vector<glm::uvec3> triangles;

    // Per vertex: mask (0 = free, 1 = fully masked) and vertex paint (linear RGB, 0..1).
    std::vector<float> mask;
    std::vector<glm::vec3> colors;
    // Per triangle: face group id (empty = everything in group 0) and hidden flag (empty = all visible).
    std::vector<uint32_t> facegroups;
    std::vector<uint8_t> hidden;
    // Per triangle corner (3 per triangle, in triangle order): texture coordinates.
    std::vector<glm::vec2> uvs;
    // Per triangle corner (empty = none): UV editing flags (core/Uv.h), kUvSeam on the edge from this corner to
    // the next (a marked seam, kept on both sides of the edge) and kUvPin (the corner's UV stays put on Unwrap).
    std::vector<uint8_t> uvFlags;
    // Per triangle corner (empty = none): the crease of the edge from this corner to the next, 0..1 (#108, core/
    // EdgeSelect.h; 1 = fully sharp), kept on both sides of the edge. Set on a base level: subdivision keeps creased
    // edges sharp. A quad's diagonal is no edge and has none.
    std::vector<float> creases;
    // Per triangle: the triangle it forms a quad with (kNoQuad = a plain triangle; empty = no quads). Imported
    // quads are split into two triangles that keep each other here, so the wireframe and the exporters can
    // show and write them as quads again. Pairs are symmetric and share one edge, wound oppositely;
    // sanitizeAttributes() unpairs anything else, so topology changes can never leave a stale pair.
    std::vector<uint32_t> quadPartners;
    static constexpr uint32_t kNoQuad = ~0u;

    bool hasMask() const { return !mask.empty(); }
    bool hasColors() const { return !colors.empty(); }
    bool hasFaceGroups() const { return !facegroups.empty(); }
    bool hasHidden() const { return !hidden.empty(); }
    bool hasUvs() const { return !uvs.empty(); }
    bool hasUvFlags() const { return !uvFlags.empty(); }
    bool hasCreases() const { return !creases.empty(); }
    bool hasQuads() const { return !quadPartners.empty(); }

    float maskAt(uint32_t v) const { return mask.empty() ? 0.0f : mask[v]; }
    glm::vec3 colorAt(uint32_t v, const glm::vec3& fallback = glm::vec3(1.0f)) const {
        return colors.empty() ? fallback : colors[v];
    }
    uint32_t facegroupAt(uint32_t t) const { return facegroups.empty() ? 0u : facegroups[t]; }
    bool triangleHidden(uint32_t t) const { return !hidden.empty() && hidden[t] != 0; }
    // The triangle `t` is shown and exported as one quad with, or kNoQuad: a stored pair whose halves share a
    // face group (a pair split between groups shows and exports as two triangles).
    uint32_t quadPartnerAt(uint32_t t) const {
        if (quadPartners.empty()) return kNoQuad;
        const uint32_t u = quadPartners[t];
        return u < quadPartners.size() && facegroupAt(t) == facegroupAt(u) ? u : kNoQuad;
    }
    // Which edge of `t` (t[e] -> t[(e + 1) % 3]) is the diagonal it shares with triangle `u` (wound the other
    // way in `u`, whose third corner is not on `t`), or -1 when they don't form a quad.
    int quadDiagonal(uint32_t t, uint32_t u) const;
    // Face for exporting `t`: returns 4 with the quad's corners in winding order (t[e+1], t[e+2], t[e], then the
    // partner's far corner, so an (a,b,c) + (a,c,d) split gives (a,b,c,d) back), 3 with the triangle, or 0 when
    // `t` is the second half of a quad written with its partner.
    int exportFace(uint32_t t, glm::uvec4& face) const;
    // Number of quads (pairs counted once by quadPartnerAt).
    size_t quadCount() const;
    // True when every triangle around `v` is hidden (such vertices must not be edited).
    bool vertexHidden(uint32_t v) const;

    // Allocate an attribute (no-op if present); returns it for convenience.
    std::vector<float>& ensureMask(float fill = 0.0f);
    std::vector<glm::vec3>& ensureColors(const glm::vec3& fill = glm::vec3(1.0f));
    std::vector<uint32_t>& ensureFaceGroups(uint32_t fill = 0);
    std::vector<uint8_t>& ensureHidden();
    std::vector<uint32_t>& ensureQuadPartners();
    std::vector<float>& ensureCreases();
    // Records triangles `t` and `u` as one quad (growing quadPartners to the triangle count, so it can be called
    // while triangles are being added).
    void pairQuad(uint32_t t, uint32_t u);
    // Free an attribute again once it holds only its default (e.g. after "clear mask" / "show all").
    void clearMask() { std::vector<float>().swap(mask); }
    void clearColors() { std::vector<glm::vec3>().swap(colors); }
    void clearFaceGroups() { std::vector<uint32_t>().swap(facegroups); }
    void clearHidden() { std::vector<uint8_t>().swap(hidden); }
    void clearQuads() { std::vector<uint32_t>().swap(quadPartners); }
    void clearCreases() { std::vector<float>().swap(creases); }
    // Drops attributes whose size no longer matches the mesh and unpairs invalid quad pairs (called by
    // rebuildTopology).
    void sanitizeAttributes();

    // Sculpt layers. While any exist, `base` holds the positions with every
    // layer at zero and positions == base + sum(layer.weight * layer.delta).
    std::vector<glm::vec3> base;
    std::vector<SculptLayer> layers;

    int addLayer(std::string name);
    void removeLayer(int index);
    // Re-evaluates every vertex and recomputes normals (BVH must be rebuilt by the caller).
    void setLayerWeight(int index, float weight);
    // The array a stroke on `layer` writes to (-1 = base), and the weight its offsets are scaled by.
    std::vector<glm::vec3>& layerTarget(int layer);
    float layerTargetWeight(int layer) const;
    // Whether an offset can be written into that layer: it is divided by the weight, so at about 0 it would be endless.
    bool layerTakesOffsets(int layer) const;
    // Recomputes positions of `verts` from base + layers.
    void evaluate(std::span<const uint32_t> verts);
    void evaluateAll();
    const std::vector<glm::vec3>& basePositions() const { return layers.empty() ? positions : base; }

    // Paint layers (core/PaintLayer.h). While any exist, `paintBase` holds the
    // Base layer and `colors` the composited stack; `activePaintLayer` is the
    // layer painting writes into (-1 = Base). Empty = plain vertex paint in `colors`.
    std::vector<glm::vec3> paintBase;
    std::vector<PaintLayer> paintLayers;
    int activePaintLayer = -1;
    // The colour vertex paint last laid on `colors` / `paintBase` (paintVertex fills it): one target colour (a brush
    // colour, or white for an erase) lets a stroke at a low subdivision level reach the detail above as
    // lerp(old, target, amount) instead of a difference (and an undo of it take that back exactly). state 2 = several
    // colours since subdivCommit took the paint up; `settled` = it did, so the next paintVertex starts afresh.
    struct PaintTarget {
        glm::vec3 color{1.0f};
        uint8_t state = 0; // 0 none, 1 one colour, 2 mixed
        bool settled = false;
    } paintTarget;

    // Texture painting (core/Texture.h): an RGBA texture on the UVs, shared by copies of the mesh until
    // one of them changes it (mutableTexture copies first). `paintToTexture`: the Paint brush, fills and
    // the paint layers work on the texture instead of the vertices.
    std::shared_ptr<PaintTexture> texture;
    bool paintToTexture = false;

    // Subdivision levels (core/Multires.h): the stack this mesh is one level of, shared copy-on-write by
    // copies of the mesh. Null = a plain mesh. sanitizeAttributes() drops it if the topology no longer fits.
    std::shared_ptr<MultiresStack> multires;
    // Frozen subdivision levels (core/Multires.h, Freeze Levels): the top level's surface, kept while the Part is its
    // plain base so the base's topology can be edited; Unfreeze Levels puts the detail back. Belongs to the Part (tools
    // that rebuild the mesh keep it). Null = not frozen.
    std::shared_ptr<const FrozenLevels> frozen;

    // Micro-displacement level (core/Micro.h): above this mesh (the base, its highest subdivision level), a grid of
    // scalar displacements per triangle that the brushes and the renderer use instead of the mesh. Shared
    // copy-on-write by copies of the mesh (mutableMicro). Null = none. sanitizeAttributes() drops it if the
    // triangle or vertex count changes.
    std::shared_ptr<MicroMesh> micro;

    // Forge Spheres (core/Forge Spheres.h): not empty = a Forge Sphere Part, whose triangles are made from this armature (the
    // spheres and their links, or the skin while `Forge SpherePreview`). Copies, undo steps and projects carry it.
    std::vector<ForgeSphere> forgespheres;
    bool forgespherePreview = false;

    // Tube (core/Tube.h): not empty = a Tube Part, whose triangles are swept from this curve; Bake clears it.
    TubeShape tube;

    // Curve bridge (core/CurveBridge.h): `bridge.active()` = a strip between two curve Parts, built again while they
    // change. Undo steps and projects carry it; sculpting the strip, or Bake, clears it.
    BridgeSpec bridge;

    // Tube source (core/TubeSource.h): the kept curve this tube was made from (Edit curve goes back to it). Undo steps and
    // projects carry it.
    TubeSourceLink tubeSource;

    // Selection Sets (core/SelectionSets.h): named snapshots of the mask, face groups, vertex paint, hidden faces, UVs
    // and shape, immutable and shared by copies of the mesh (undo steps swap the whole list). They belong to the
    // Part, not to one subdivision level: stepping levels keeps them. Null = none.
    std::shared_ptr<const SelectionSetList> selectionSets;

    // Skeleton and skin weights (core/Skeleton.h): a Part imported with a rig, posed by turning its joints. Immutable and
    // shared like the sets (a pose makes a new one; undo steps swap it, UndoRecord::skin). Null = none.
    std::shared_ptr<const SkinRig> skin;

    // Where the Part is, in its own terms: a frame that whole-Part transforms (the Gizmo, `transform`, unmasked) and Mirror
    // keep up to date, so what follows the Part (Local symmetry's planes, a triplanar projection) follows it. Undo steps swap
    // it (UndoRecord::frame); projects save it (the optional Part field "frame").
    PartFrame frame;

    size_t vertexCount() const { return positions.size(); }
    size_t triangleCount() const { return triangles.size(); }

    // Must be called after the triangle list or vertex count changes. A mesh that is the current level of its
    // subdivision stack, made by Divide, gets implicit adjacency (implicitAdjacency).
    void rebuildTopology();
    // Frees the vertex adjacency (and the normal-update scratch) of a mesh put away for a while (Figure Pose's
    // Pose Mesh in an undo step): rebuildTopology() must run before the mesh is used again.
    void releaseTopology();
    void recomputeAllNormals();
    // Recompute normals of the faces around `verts` and of every vertex they touch. With `curvature` (indexed
    // by vertex), also each of those vertices' curvatureAt, from the same triangles (a brush stroke hands it to
    // the renderer, which then needn't walk the rings again).
    void updateNormals(std::span<const uint32_t> verts, float* curvature = nullptr);
    // The same for a step that moves many points at once with nothing else waiting to go up (an undo): the pass also keeps
    // each updated vertex's curvatureAt for the next upload, which then needn't walk the rings once per copy.
    void updateNormalsForUpload(std::span<const uint32_t> verts);
    static constexpr size_t kReadyCurvatureMin = 1 << 14; // moved points from which it is kept (an array of all vertices)
    // Those values, by vertex, valid at every dirty vertex and only there; null when there are none. Any later mark drops them.
    const float* dirtyCurvature() const { return readyCurvatureCount_ == positions.size() ? readyCurvature_.get() : nullptr; }
    void dropDirtyCurvature() {
        if (readyCurvature_) readyCurvature_.reset();
    }
    // The same, given the vertices whose normals may have changed (any superset: the others come out the
    // same): fill(begin, end, set) adds those of jobs [begin, end) of `count` with set.insertLocal(). A brush
    // gives the corners of the BVH leaves its query listed, which is cheaper than every moved vertex's ring.
    void updateNormalsAround(size_t count, size_t grain, const std::function<void(size_t, size_t, IndexBits&)>& fill,
                             float* curvature = nullptr);
    // Marks the vertices fill() lists dirty for the GPU without recomputing their normals (a draft stroke, whose
    // normals wait for its end: Sculptor::draftStrokes).
    void markDirtyAround(size_t count, size_t grain, const std::function<void(size_t, size_t, IndexBits&)>& fill);
    // The renderer's cavity term at `v` (render/Clusters.h): how far the average of the other corners of its
    // triangles sits above the vertex along its normal (> 0 in a crease), over their mean distance. Each
    // neighbour of an inner vertex of a manifold is the corner of two of its triangles, so this is the average
    // over its ring.
    float curvatureAt(uint32_t v) const;

    // The vertices sharing an edge with `v`, and the triangles around it, in ascending order.
    IndexRing neighbors(uint32_t v) const {
        if (implicit_) return implicitNeighbors(v);
        return {adjList_.data() + adjOffsets_[v], adjList_.data() + (adjEnds_.empty() ? adjOffsets_[v + 1] : adjEnds_[v])};
    }
    IndexRing vertexTriangles(uint32_t v) const {
        if (implicit_) return implicitTriangles(v);
        return {vtList_.data() + vtOffsets_[v], vtList_.data() + (vtEnds_.empty() ? vtOffsets_[v + 1] : vtEnds_[v])};
    }
    bool hasAdjacency() const { return implicit_ || (!positions.empty() && vtOffsets_.size() >= positions.size()); }
    // The vertices sharing a polygon edge with `v`: neighbors() less the far ends of the quad diagonals at `v`
    // (each quad is stored as two triangles; its diagonal is no edge of the polygon). Smoothing averages this ring:
    // with the diagonals, a vertex on one end of a quad's diagonal and not the other is pulled along it, which
    // shears a quad mesh into zigzags (#69). Without quads, neighbors() itself.
    IndexRing polygonNeighbors(uint32_t v) const {
        if (quadPartners.empty()) return neighbors(v);
        return quadNeighbors(v);
    }
    // neighbors() and vertexTriangles() may be asked: rebuildTopology() has run for these vertices.
    bool hasRings() const { return implicit_ || vtOffsets_.size() == positions.size() + 1; }
    // True when the adjacency follows from the subdivision level this mesh is (see rebuildTopology).
    bool implicitAdjacency() const { return bool(implicit_); }

    // Dynamic topology (core/Dyntopo.h): adjacency lists that can be rewritten one vertex at a time, so local
    // remeshing under the brush doesn't rebuild the whole mesh's. Between begin and end each vertex's lists
    // have their own capacity (a list that outgrows it moves to the end of the arrays); end packs them back
    // into the usual form. rebuildTopology() also ends it. Not for meshes with implicit adjacency.
    bool beginDynamicAdjacency();
    void endDynamicAdjacency();
    bool dynamicAdjacency() const { return !adjEnds_.empty(); }
    // Replace vertex v's triangles / ring (ascending). v may be vertexCount() - 1 after addVertexSlot().
    void setVertexTriangles(uint32_t v, std::span<const uint32_t> tris);
    void setNeighbors(uint32_t v, std::span<const uint32_t> ring);
    // Appends empty lists for a new last vertex, or drops the last vertex's (the caller sizes the vertex arrays).
    void addVertexSlot();
    void removeLastVertexSlot();

    static constexpr size_t kBoundsPoolVertices = 200000; // bounds() walks more than these on every core
    AABB bounds() const;
    // Bytes this mesh holds (every array, topology included; not the shared texture or subdivision stack).
    size_t memoryBytes() const;

    // GPU synchronisation state: [dirtyBegin, dirtyEnd) bounds what needs re-uploading,
    // topologyDirty means everything (including indices) does.
    // Vertex attributes (mask, colours) share the vertex range; facesDirty
    // means per-triangle state (hidden, face groups) needs re-uploading.
    // Within the range each changed vertex has a bit in dirtyBits, and each block of kDirtyBlock vertices with
    // any a mark in dirtyBlocks, so uploads find a dab's vertices without scanning the mesh (core/UploadOrder.h).
    // Whoever sets these by hand calls growDirtyBlocks() first (it drops dirtyCurvature()).
    uint32_t dirtyBegin = std::numeric_limits<uint32_t>::max();
    uint32_t dirtyEnd = 0;
    bool topologyDirty = true;
    bool facesDirty = true;
    static constexpr uint32_t kDirtyBlockShift = 11, kDirtyBlock = 1u << kDirtyBlockShift; // 2048 vertices
    std::vector<uint8_t> dirtyBlocks;
    std::vector<uint64_t> dirtyBits;
    // Every mark since the last clearDirty() came from a mask (markMaskDirty): no point or normal changed, so a renderer sends the
    // mask and packs no vertex. Whoever sets the marks above by hand must take it back.
    bool maskOnlyDirty = false;
    // Dynamic topology (core/Dyntopo.h): triangle slots whose corners changed (in place, added, removed or
    // renumbered, so possibly >= triangleCount()) since the last upload. A renderer can patch those instead of
    // a full upload; topologyDirty still means everything. Cleared by clearDirty().
    std::vector<uint32_t> changedTriangles;
    // The Face group brush (core/FaceGroups.h faceGroupDab): triangles whose face group changed since the last upload.
    // A renderer re-sends just those groups; facesDirty still means every per-triangle state. Cleared by clearDirty().
    std::vector<uint32_t> groupChanged;

    void markDirty(uint32_t v) {
        dirtyBegin = std::min(dirtyBegin, v);
        dirtyEnd = std::max(dirtyEnd, v + 1);
        const size_t b = v >> kDirtyBlockShift;
        if (b >= dirtyBlocks.size()) growDirtyBlocks(b + 1);
        dirtyBlocks[b] = 1;
        dirtyBits[v >> 6] |= uint64_t(1) << (v & 63);
        maskOnlyDirty = false;
        dropDirtyCurvature();
    }
    // Vertex v's mask changed, nothing else of it.
    void markMaskDirty(uint32_t v) {
        const bool only = maskOnlyDirty || dirtyBegin >= dirtyEnd;
        markDirty(v);
        maskOnlyDirty = only;
    }
    void markAllMaskDirty() {
        const bool only = maskOnlyDirty || dirtyBegin >= dirtyEnd;
        markAllDirty();
        maskOnlyDirty = only && dirtyBegin < dirtyEnd;
    }
    void growDirtyBlocks(size_t blocks); // (out of line: rarely needed)
    // Marks the vertices [begin, end).
    void markDirtyRange(uint32_t begin, uint32_t end);
    void clearDirty();
    // Marks are waiting: something has changed since clearDirty().
    bool dirty() const { return topologyDirty || dirtyBegin < dirtyEnd || !changedTriangles.empty(); }
    // Changes with every clearDirty() that had marks to clear, and no two meshes ever get the same one: a mesh that isn't dirty() and has the stamp another
    // one had is that one unchanged, or a copy. (Undo's revision counts for each Part from nothing, and not what a preview moved and put back.) 0: none yet.
    uint64_t changeStamp = 0;
    // While set, what updateNormals changes is summed here, old value out, new one in: a change taken back comes to 0 again exactly when every normal is the old
    // one to the bit (App::screenFirstBack).
    uint64_t* normalsChange = nullptr;
    // Marked and moved, and now as it was at `stamp`, with nothing marked then: nobody has to look at it again.
    void backTo(uint64_t stamp) { clearDirty(), changeStamp = stamp; }
    // The same for the triangles alone: from the same count, and new only when marks for them were among those cleared.
    uint64_t triangleStamp = 0;
    // The same for what a triangle has beside its corners (hidden, face group): new with every clearDirty() that found facesDirty. dirty() and changeStamp say
    // nothing of those: whoever keeps what it read of hidden faces goes by this one too.
    uint64_t facesStamp = 0;
    bool trianglesDirty() const { return topologyDirty || !changedTriangles.empty(); }
    void markAllDirty() {
        if (positions.empty()) return;
        markDirtyRange(0, static_cast<uint32_t>(positions.size()));
    }
    bool vertexDirty(uint32_t v) const { return (v >> 6) < dirtyBits.size() && (dirtyBits[v >> 6] >> (v & 63)) & 1; }

private:
    void finishTopology();
    bool beginNormalSet(); // updateNormals: room for the set (false: no topology)
    void finishNormals(float* curvature, bool computeNormals = true); // ... then each member's normal (and curvatureAt)
    IndexRing implicitTriangles(uint32_t v) const;
    IndexRing implicitNeighbors(uint32_t v) const;
    IndexRing quadNeighbors(uint32_t v) const;

    // Vertex adjacency (CSR), or, on a mesh that is a level made by Divide (whose triangles are the ones its
    // subdivision topology generates), that topology and two small indexes into it: the triangles and rings
    // around a vertex are worked out from the coarse polygons around it instead of stored, which saves about 24
    // bytes per triangle.
    std::vector<uint32_t> adjOffsets_, adjList_;
    std::vector<uint32_t> vtOffsets_, vtList_;
    std::shared_ptr<const ImplicitAdjacency> implicit_; // (core/Mesh.cpp)
    // Dynamic adjacency (beginDynamicAdjacency): each list starts at its offset and ends at its end, with
    // room up to offset + cap. Empty otherwise.
    std::vector<uint32_t> adjEnds_, adjCaps_, vtEnds_, vtCaps_;
    static void setList(std::vector<uint32_t>& offsets, std::vector<uint32_t>& ends, std::vector<uint32_t>& caps,
                        std::vector<uint32_t>& list, uint32_t v, std::span<const uint32_t> values);

    std::shared_ptr<float[]> readyCurvature_; // updateNormalsForUpload (never written once set: copies may share it)
    size_t readyCurvatureCount_ = 0;

    // updateNormals: the vertices to update, as a set and as a list.
    IndexBits normalBits_;
    std::vector<uint32_t> scratchVerts_;
};

// Shape-preserving Taubin (lambda/mu) smoothing of positions; needs topology.
// Ignores sculpt layers, so use it on freshly built meshes.
void taubinSmooth(Mesh& m, int iterations);

// Merges coincident vertices (UV/normal seams from importers), drops
// degenerate triangles and builds topology and normals. `layers` (optional)
// hold per-vertex deltas indexed like m.positions and become sculpt layers.
// Optional attributes of `m` are carried over (vertex ones from the first
// vertex of each welded group, triangle/corner ones per kept triangle).
// `kept` (optional) gets, per welded vertex, the input vertex it was made from (the first of those merged into it).
Mesh weldImported(const Mesh& m, const std::vector<SculptLayer>& layers = {}, std::vector<uint32_t>* kept = nullptr);

// Carries the quad pairs of `src` over to `dst`, built from some of its triangles: `newIndex[t]` is the index of
// src triangle t in dst (Mesh::kNoQuad = dropped). Pairs that lost a half are dropped; call before
// dst.rebuildTopology(), which checks the rest.
void remapQuads(const Mesh& src, const std::vector<uint32_t>& newIndex, Mesh& dst);
// Appends the quad pairs of `src` (whose triangles were appended to `dst` after `firstTriangle` others).
void appendQuads(Mesh& dst, size_t firstTriangle, const Mesh& src);

// Mesh::colors are linear RGB; files that store display colours (OBJ, PLY) convert.
glm::vec3 srgbToLinear(const glm::vec3& c);
glm::vec3 linearToSrgb(const glm::vec3& c);

// Gives every vertex of `dst` the mask and colour of the nearest vertex of
// `src` (only the attributes `src` has). For rebuilt surfaces such as voxel
// remesh or re-imported scans; needs no topology. `withColors` false leaves the
// colour to the caller (Voxel Remesh interpolates it, transferSmoothColors).
void transferVertexAttributes(const Mesh& src, Mesh& dst, bool withColors = true);

} // namespace sf
