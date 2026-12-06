// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Skeleton and Pose (requested by Hameron): a Part imported with a skeleton (a UsdSkel rig, io/UsdIO.h) keeps its joints
// and skin weights, and is posed by turning joints: each vertex follows its joints by linear blend skinning,
//     p = sum_j w_j * (posed_j * inverse(bind_j)) * p_bind
// where bind_j is joint j's place in the bind pose (the pose the mesh was modelled in) and posed_j its place now:
// posed_j = posed_parent * inverse(bind_parent) * bind_j * pose_j, pose_j being the joint's own turn (identity = bind).
//
// The skin lives on the Mesh (Mesh::skin), immutable and shared like the Selection Sets: copies of the mesh and undo
// steps share it, and every pose change makes a new one (its heavy parts, the joints, the weights and the rest
// shape, stay shared). The mesh is the truth: a pose writes the posed shape into the base (and every sculpt layer's
// offsets turn with it), so strokes, exports and everything else see the posed Part. Sculpting a posed Part is kept: the
// next pose change finds the mesh changed since the last pose (SkinRig::posedHash) and takes the sculpted shape back to
// the bind pose (the inverse of each vertex's blended matrix) before posing it again.
//
// Weights: up to kSkinInfluences joints per vertex (the heaviest), normalised to sum 1. A pose needs the skin's vertex
// count (a remesh or subdivision level with other vertices leaves the skeleton unused until it fits again).
// Import limits (cto): see kMaxJoints and the reader in io/UsdIO.cpp.
#pragma once

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <vector>

namespace sf {

class BVH;
class CommandRegistry;
class Mesh;
class Json;
struct Document;
struct UndoRecord;

constexpr size_t kMaxJoints = 4096;     // per skeleton
constexpr size_t kSkinInfluences = 4;   // joints kept per vertex (the heaviest, renormalised)
constexpr size_t kMaxJointNameBytes = 256;

struct SkelJoint {
    std::string name;      // the last element of its path ("LeftForeArm")
    std::string path;      // its joint path in the skeleton ("Hips/Spine/LeftArm/LeftForeArm")
    int parent = -1;       // index of its parent (always lower), -1 = a root
    glm::mat4 bind{1.0f};  // where it is in the bind pose, in the Part's space (metres, Y up)
    glm::mat4 rest{1.0f};  // its rest transform relative to its parent (the file's restTransforms, else from the binds)
};

struct Skeleton {
    std::string name; // the skeleton prim's name
    // Which figure it poses: the Parts bound to one skeleton prim of one import share it (saved in projects), so an unrelated
    // rig with the same name, or a second import of the same character, poses on its own. 0 = unknown (match by name).
    uint64_t figure = 0;
    std::vector<SkelJoint> joints;
    // Derived by finalize(): inverse binds, each joint's bind relative to its parent, its mirror (-1 = none) and the
    // joints below it (descendants, in index order).
    std::vector<glm::mat4> inverseBind, localBind;
    std::vector<int> mirror;
    void finalize();
    int find(const std::string& nameOrPath) const; // by path, else by name; -1
    // Joint `j` and every joint below it.
    std::vector<uint8_t> branch(std::span<const int> joints) const;
};

struct SkinWeights {
    std::vector<glm::u16vec4> joints; // per vertex
    std::vector<glm::vec4> weights;   // per vertex, sums to 1 (unused slots 0)
};

// The mesh at the bind pose: the base and each sculpt layer's offsets.
struct SkinRest {
    std::vector<glm::vec3> base;
    std::vector<std::vector<glm::vec3>> deltas;
};

struct SkinRig {
    std::shared_ptr<const Skeleton> skeleton;
    std::shared_ptr<const SkinWeights> weights;
    std::shared_ptr<const SkinRest> rest; // null while never posed (the mesh is its own rest shape)
    std::vector<glm::quat> pose;          // per joint, its own turn (identity = bind)
    uint64_t posedHash = 0;               // meshShapeHash after the last pose (0 = not posed yet)
    size_t vertexCount() const { return weights ? weights->joints.size() : 0; }
    bool atBind() const;
};

// The pose that turns every joint to its rest transform (the file's restTransforms; identity where they match the bind).
std::vector<glm::quat> restPose(const Skeleton& s);
// Poses `mesh` (a fitting skin at the bind pose) to `pose` outside undo: an import opens at the file's rest pose, as
// UsdSkel shows a skeleton without an animation.
void poseImported(Mesh& mesh, const std::vector<glm::quat>& pose);

// Whether `mesh` has a skin that fits its vertices (a pose can run).
bool skinFits(const Mesh& mesh);

// Posed world (Part space) transforms of every joint for `pose` (per joint; missing = identity).
std::vector<glm::mat4> jointTransforms(const Skeleton& s, std::span<const glm::quat> pose);
// The skinning matrices posed_j * inverse(bind_j).
std::vector<glm::mat4> skinMatrices(const Skeleton& s, std::span<const glm::quat> pose);

// The rotation of joint `j`'s frame before its own turn (its posed parent * its bind relative to that parent), from
// `world` = jointTransforms(s, pose). A turn `q` about the joint (Part space) makes its own turn
// inverse(frame) * q * frame * pose[j].
glm::quat jointFrame(const Skeleton& s, std::span<const glm::mat4> world, int j);

// The other side's name of a joint ("LeftArm" <-> "RightArm", "arm_l" <-> "arm_r", "L_arm" <-> "R_arm", "arm.L" <-> "arm.R",
// "l_hand" <-> "r_hand", "Arm_Left" <-> "Arm_Right"); empty when the name has no side.
std::string mirroredJointName(const std::string& name);
// A turn seen in the mirror through the X = 0 plane (Part space): X symmetry poses the other side with it.
glm::quat mirrorRotationX(const glm::quat& q);

// Normalises raw influences (any count per vertex, as read from a file): negatives and non-finite weights are 0, the
// heaviest kSkinInfluences are kept and renormalised; a vertex with nothing left is rigid to joint `fallback`.
void packInfluences(std::span<const int> joints, std::span<const float> weights, size_t perVertex, size_t vertices,
                    int fallback, SkinWeights& out);

// A hash of the mesh's shape as a pose leaves it (the base and each layer's offsets).
uint64_t meshShapeHash(const Mesh& mesh);

// One pose change (a joint turned by the gizmo, a command, a preset): begin() takes the mesh back to the bind pose if it
// was sculpted since the last pose, apply() poses the vertices the changing joints move (from those originals: a drag
// never accumulates error), finish() refits the BVH and returns one undo step (positions, layer offsets, the skin).
class PoseSession {
public:
    // `changing`: the joints whose pose may change (with every joint below them); empty = any joint. apply() takes only
    // those joints' turns from `pose` (the Part's own turns for the rest), so a figure's Parts never drift apart.
    bool begin(const Mesh& mesh, std::span<const int> changing = {});
    void apply(Mesh& mesh, std::span<const glm::quat> pose);
    UndoRecord finish(Mesh& mesh, BVH& bvh, std::string label);
    void cancel(Mesh& mesh, BVH& bvh);
    bool active() const { return active_; }
    size_t movingVertices() const { return verts_.size(); }
    const std::vector<glm::quat>& startPose() const { return start_->pose; }

private:
    bool active_ = false, moved_ = false;
    std::shared_ptr<const SkinRig> start_;  // the skin at begin
    std::shared_ptr<const SkinRest> rest_;  // the bind shape the pose is applied to
    std::vector<glm::quat> pose_;           // the last applied
    std::vector<int> roots_;                // `changing` (empty: every joint)
    std::vector<uint32_t> verts_;           // vertices that can move
    std::vector<glm::vec3> base_;           // their originals (base) ...
    std::vector<std::vector<glm::vec3>> deltas_; // ... and each layer's offsets
};

// Sets the pose of the active Part and of every other Part bound to the same skeleton (by name and joint count) as one
// undo step on each (one UndoBatchScope: the undo command takes them together). False with `message` when no Part can.
bool setSkeletonPose(Document& doc, const std::vector<glm::quat>& pose, const std::string& label, std::string& message);
// The Parts bound to the active Part's skeleton (the active one first), with fitting skins.
std::vector<int> skeletonParts(const Document& doc);

// Pose presets: {"skeleton": name, "joints": {name: [w, x, y, z], ...}} (joints at bind are left out).
Json poseToJson(const Skeleton& s, std::span<const glm::quat> pose);
// The pose a preset gives `s` (joints it doesn't name stay at bind); false with `error` when it fits none of them.
bool poseFromJson(const Skeleton& s, const Json& j, std::vector<glm::quat>& pose, std::string& error, size_t* matched = nullptr);

// skeleton_info, skeleton_pose, skeleton_reset, skeleton_rest, skeleton_apply, skeleton_remove, skeleton_pose_save,
// skeleton_pose_load.
void registerSkeletonCommands(CommandRegistry& registry);

} // namespace sf
