// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Moving, rotating and scaling a Part, or only its unmasked part (Transform gizmo): the core
// of the app's Gizmo mode (W Move, E Scale, R Rotate) and of the `transform` command.
//
// A transform is a translation, a rotation and a per-axis scale about a pivot, with the rotation and scale
// expressed in the gizmo's axes (`frame`: world axes, or the surface the pivot was snapped to). Every vertex
// takes it with a weight from the mask: 1 - mask, eased in over a distance from the masked part (`falloff`) so
// a hard mask still bends softly at a joint (posing: mask the body, rotate the arm at the shoulder). A vertex with
// weight w moves by w * translate, turns by the rotation slerped to w and scales by mix(1, scale, w).
// Hidden vertices never move.
//
// With Base mesh active, sculpt layers move with the surface: the base takes the whole transform and every
// layer's offsets the linear part, so positions == base + sum(weight * offset) still holds and the layers keep
// working. With a sculpt layer active, the transform is recorded into that layer like a stroke: its offsets take
// (moved - current) / weight, the base and the other layers stay, and the layer's weight dials the move in and out.
// Topology, UVs, quads, face groups, vertex paint and textures are left as they are.
#pragma once

#include "core/BVH.h"
#include "core/Mesh.h"
#include "core/Sculpt.h"
#include "core/Undo.h"

#include <glm/gtc/quaternion.hpp>

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace sf {

class CommandRegistry;
struct Document;

struct MeshTransform {
    glm::vec3 pivot{0.0f};
    glm::mat3 frame{1.0f};        // orthonormal gizmo axes (columns); rotate and scale act along them
    glm::vec3 translate{0.0f};    // world units
    glm::quat rotate{1, 0, 0, 0}; // world-space rotation about the pivot
    glm::vec3 scale{1.0f};        // along frame[0], frame[1], frame[2]; must be > 0

    bool identity() const;
    // The transform at weight `w` (0 = nothing, 1 = all of it) as p' = linear * p + offset.
    void at(float w, glm::mat3& linear, glm::vec3& offset) const;
    glm::vec3 apply(const glm::vec3& p) const; // full weight
    glm::mat4 matrix() const;                  // full weight
    // The same transform as seen in the space of a Part placed by `place` (Part::transform, a similarity): what it
    // does to that Part's own mesh coordinates.
    MeshTransform inSpaceOf(const glm::mat4& place) const;
    // With one scale along every axis (the mean): a linked copy's transform stays a similarity.
    MeshTransform evenScale() const;
};

// The smallest (x) and largest (y) of dot(dir, place * p) over the vertices with weight > 0 (every vertex for empty
// weights): how far what moves reaches along a gizmo axis (Alt+drag Scale keeps the far side, Ctrl+drag Scale clips).
// (0, 0) when nothing moves.
glm::vec2 extentAlong(const Mesh& mesh, const std::vector<float>& weights, const glm::mat4& place, const glm::vec3& dir);

// Rotation by Euler angles in degrees about axes[0], then axes[1], then axes[2] (the splat_rotate order).
glm::quat eulerRotation(const glm::vec3& degrees, const glm::mat3& axes = glm::mat3(1.0f));
// Euler angles in degrees (the inverse of eulerRotation with world axes), for showing a rotation as numbers.
glm::vec3 eulerDegrees(const glm::quat& q);

// Per-vertex weights of a transform: 1 - mask (when `useMask`), 0 on hidden vertices. With a `falloff` (a
// fraction of the mesh's bounding box diagonal) the weight eases in (smoothstep) over that distance along the
// surface from the masked part (mask >= 0.5), which itself stays still: a soft joint whatever the resolution.
// The ease is at most half of each free (unmasked, connected) area's depth, so a small area still moves fully
// in its middle.
// Empty means "every vertex, fully" (no mask, nothing hidden).
std::vector<float> transformWeights(const Mesh& mesh, bool useMask, float falloff);
// Centre of the bounds of the vertices that move (weight >= 0.5, or the heaviest ones when none reach it);
// the bounds centre of the visible mesh for empty weights. Falls back to the whole mesh's centre.
glm::vec3 transformCenter(const Mesh& mesh, const std::vector<float>& weights);
// Bounds of the same vertices.
AABB transformBounds(const Mesh& mesh, const std::vector<float>& weights);

// Where the Transform gizmo's pivot sits (the pivot menu): the centre of what moves (the default), the centre of mass
// (the surface's area-weighted centroid, the mask ignored), the centre of the masked zone (bounds of the vertices with mask
// >= 0.5), or the centre of the mask border (bounds of the masked vertices that have an unmasked neighbour).
enum class PivotKind : uint8_t { Unmasked, Mass, Masked, MaskBorder };
// The box whose centre is the pivot, in the mesh's space: the Unmasked kind's is transformBounds(weights); an invalid
// box means "nothing to place it on" (no mask, nothing masked, or no border), and the caller falls back to Unmasked.
AABB pivotBounds(const Mesh& mesh, PivotKind kind, const std::vector<float>& weights);

// What a transform step did, enough to do it again on another mesh (Figure Pose, core/FigurePose.h): the final
// transform, the symmetry asked for, and the weight of every vertex that moved (verts[i] at levels[i] /
// TransformSession::kLevels; every other vertex 0).
struct TransformOp {
    MeshTransform transform;
    Symmetry mirror{false, false, false};
    glm::vec3 towards{0.0f}; // the reference sides the step's planes took (TransformSession::towards), as a direction
    std::vector<uint32_t> verts;
    std::vector<uint16_t> levels;
    // Per-vertex weights of a mesh with `vertexCount` vertices.
    std::vector<float> weights(size_t vertexCount) const;
    size_t bytes() const { return verts.size() * (sizeof(uint32_t) + sizeof(uint16_t)); }
};

// One interactive transform (a gizmo drag) or one command: remembers the vertices that move, then applies
// any transform to those originals (so a drag never accumulates error), and finishes with one undo step.
// Only moved vertices are touched: their normals, the GPU dirty range (Mesh::markDirty) and the BVH.
class TransformSession {
public:
    // `weights` as from transformWeights (empty = all). `mirror`: with a mask, each enabled symmetry plane (through
    // the origin, as for brushes; with Local through the Part's centre, turned with the Part's axes: Symmetry::pivot,
    // frame) splits the moving vertices: on the reference side they take the transform, on the other side its mirror
    // image, so both arms (or both halves of a jaw) pose together, and on the plane its motion along the plane only.
    // The reference side is the pivot's; for a pivot on the plane, see towards() and apply(). Ignored for unmasked
    // transforms.
    // `layer`: the sculpt layer the transform records into (-1 = Base mesh: move the base and every layer).
    // False (and nothing to do) when no vertex can move or `layer`'s weight is 0 (see layerWeightZero).
    bool begin(const Mesh& mesh, std::vector<float> weights, Symmetry mirror, const glm::vec3& pivot, int layer = -1);
    // With a symmetry plane through the pivot: the side of it the drag starts toward (`dir` from the pivot, the
    // mesh's space; e.g. a rotation ring's grabbed point). Without it, the first apply() that moves across the plane
    // decides (a move along it needs no mirror), and a turn or scale takes the + side. Call after begin().
    void towards(const glm::vec3& dir);
    // With symmetry planes: no vertex crosses one; it stops on it (Polygon mode: points stop at the middle, so the two
    // sides never pass through each other). Call after begin().
    void stopAtPlanes();
    void apply(Mesh& mesh, const MeshTransform& t);
    // A per-vertex edit instead of a transform (the gizmo's Ctrl+drag Scale clips flat, Ctrl+Shift+drag inflates): every
    // moving vertex goes from where it was at begin (p, normal n) toward to(p, n) by its weight, in the mesh's space. The
    // symmetry sides are used only after stopAtPlanes (else the edit is the same everywhere); finish() makes the same undo step. Don't mix it with
    // apply() in one session. `to` runs on several threads at once: no side effects.
    void applyDisplace(Mesh& mesh, const std::function<glm::vec3(const glm::vec3& p, const glm::vec3& n)>& to);
    void restore(Mesh& mesh); // back to the originals (the session stays open)
    // Refits the BVH and returns the undo step (empty when nothing moved). Ends the session.
    UndoRecord finish(Mesh& mesh, BVH& bvh, std::string label);
    void cancel(Mesh& mesh, BVH& bvh); // restore + end without an undo step
    // After begin: finish() also keeps the step's TransformOp in the undo record (UndoRecord::transformOp).
    void keepOp() { keepOp_ = true; }

    bool active() const { return active_; }
    size_t movingVertices() const { return verts_.size(); }
    bool mirrored() const { return codes_.size() > 1; }
    // True when every vertex of `mesh` takes the whole transform (no mask, nothing hidden, no mirror): the mesh
    // moves rigidly, as one matrix would draw it.
    bool wholeRigid(const Mesh& mesh) const { return active_ && whole_ && verts_.size() == mesh.vertexCount(); }
    // True when begin failed because the layer to record into has weight 0 (its offsets would not show).
    static bool layerWeightZero(const Mesh& mesh, int layer);

private:
    struct Level {
        glm::mat3 linear{1.0f}, normal{1.0f};
        glm::vec3 offset{0.0f};
        bool translateOnly = true;
    };
    void writeBack(Mesh& mesh);

    bool active_ = false;
    bool layered_ = false;
    int layer_ = -1;                 // the sculpt layer recorded into (-1: base and every layer move)
    float invWeight_ = 1.0f;         // 1 / that layer's weight
    std::vector<uint32_t> verts_;    // vertices with weight > 0
    std::vector<uint16_t> level_;    // their weight, quantized to kLevels
    std::vector<uint8_t> side_;      // index into codes_
    std::vector<uint32_t> boundary_; // vertices whose normals are recomputed (partial weight or a still neighbour)
    std::vector<glm::vec3> base_, normals_;           // originals: Mesh::layerTarget(-1) (positions when
                                                      // recording into a layer) and normals
    std::vector<std::vector<glm::vec3>> deltas_;      // originals of each sculpt layer's offsets (only layer_'s)
    std::vector<uint8_t> codes_;                      // the vertices' sides, base 3 per plane (0 +, 1 -, 2 on it); [0] = 0
    bool mirrorAxis_[3] = {false, false, false};      // the planes that split the moving vertices
    float refSign_[3] = {0.0f, 0.0f, 0.0f};           // each one's reference side (0: not decided yet, + for now)
    std::vector<uint8_t> usedLevels_;                 // which quantized weights occur
    std::vector<Level> table_;                        // codes_.size() * (kLevels + 1)
    bool moved_ = false;
    bool keepOp_ = false;
    bool displace_ = false;          // applyDisplace was used (finish keeps no TransformOp)
    std::vector<uint8_t> displaced_; // per moving vertex: off its original after the last applyDisplace
    bool whole_ = false; // every vertex at full weight, one mirror (begin)
    // A whole, unmasked transform of the base mesh also moves Mesh::frame (the Part follows what moves it: Local symmetry's
    // planes, a triplanar projection): `frame0_` is what it was at begin; the step keeps it for undo.
    bool turnsFrame_ = false;
    bool stop_ = false; // stopAtPlanes
    PartFrame frame0_;
    glm::vec3 centre_{0.0f};     // the mirror planes' point and axes (Local symmetry: the Part's centre and turn)
    glm::mat3 frame_{1.0f};
    bool turnedMirror_ = false;  // them not the world's (begin)
    Symmetry mirror_{false, false, false}; // as asked for in begin
    MeshTransform last_;                   // the last transform applied
    glm::vec3 held(const glm::vec3& from, const glm::vec3& p, size_t i) const; // stopAtPlanes
    glm::vec3 sided(size_t i, const std::function<glm::vec3(const glm::vec3&, const glm::vec3&)>& to) const;

public:
    static constexpr int kLevels = 4096;
    static constexpr float kPlaneEps = 1e-5f; // "on a symmetry plane": within this fraction of the Part's size
};

// True when a transform moves Part `index` as a whole, by its Part::transform: a linked copy (#94) or a Part
// moved that way before, unless `useMask` and it has a mask (then the mask's part of its mesh moves).
bool partMovesWhole(const Document& doc, int index, bool useMask);
// "2,562 vertices" (the count grouped by thousands) for transform status lines.
std::string vertexCountText(size_t n);
// Transforms Part `index` of `doc` (active or not) as one undoable step on that Part (a linked copy as a whole
// unless masked: partMovesWhole); on the active Part's mesh it records into the active sculpt layer
// (doc.activeLayer). Returns the number of vertices that moved.
// `weights` (optional): per-vertex weights to use instead of the mask's (Polygon mode's selection,
// PolySelection::weights): the mesh's vertices move by them, whatever the mask or the Part's links.
// `stopAtPlanes`: TransformSession::stopAtPlanes.
size_t transformPart(Document& doc, int index, const MeshTransform& t, bool useMask, float falloff, Symmetry mirror,
                        const std::string& label, const std::vector<float>* weights = nullptr, bool stopAtPlanes = false);

// transform (translate, rotate, scale, pivot, orient, masked, falloff, symmetry, all).
void registerTransformCommands(CommandRegistry& registry);

} // namespace sf
