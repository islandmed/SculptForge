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
struct Symmetry;
struct SymCopy;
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

// A hidden helper of a rig that spreads a twist along a limb, so a turned forearm or thigh doesn't collapse: not a
// joint (nothing shows or turns it). It follows `joint`, turned on about `axis` (that joint's local bind frame) by
// `scale` times the twist `driver`'s own turn has about that axis. Skin weights name it as joints.size() + its index.
struct SkelTwist {
    uint16_t joint = 0, driver = 0;
    float scale = 0.0f;
    glm::vec3 axis{0.0f, 1.0f, 0.0f};
};

struct Skeleton {
    std::string name; // the skeleton prim's name
    // Which figure it poses: the Parts bound to one skeleton prim of one import share it (saved in projects), so an unrelated
    // rig with the same name, or a second import of the same character, poses on its own. 0 = unknown (match by name).
    uint64_t figure = 0;
    std::vector<SkelJoint> joints;
    std::vector<SkelTwist> twists; // hidden helpers (the Parametric Body's)
    size_t influenceCount() const { return joints.size() + twists.size(); }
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
// The skinning matrices posed_j * inverse(bind_j), then one for each twist helper (influenceCount() in all).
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

// The skin of a mesh whose vertices are copies or means of another mesh's vertices (Subdivide, a subdivision level): each
// vertex's influences are the blend of its parents' (SkinMix keeps the heaviest kMixInfluences while blending). A vertex is
// built as skinMixOf(parent), or the mean of several (operator+, operator/); mixesToWeights then keeps the heaviest
// kSkinInfluences and renormalises, as packInfluences does.
constexpr int kMixInfluences = 8;
struct SkinMix {
    uint16_t joint[kMixInfluences] = {};
    float weight[kMixInfluences] = {};
    int count = 0;
    SkinMix() = default;
    explicit SkinMix(int) {} // (the empty mix: `T(0)` of the level maps)
    SkinMix& operator+=(const SkinMix& o);
    SkinMix& operator*=(float s);
    friend SkinMix operator+(SkinMix a, const SkinMix& b) { return a += b; }
    friend SkinMix operator*(SkinMix a, float s) { return a *= s; }
    friend SkinMix operator/(SkinMix a, float s) { return a *= 1.0f / s; }
    friend SkinMix operator-(SkinMix a, const SkinMix& b) { return a += b * -1.0f; } // (only so the level maps instantiate; the smooth path isn't used for skins)
};
SkinMix skinMixOf(const SkinWeights& w, uint32_t vertex);
// Vertex `i` of the result is mixes[i]; a mix with nothing is rigid to joint `fallback`.
void mixesToWeights(std::span<const SkinMix> mixes, int fallback, SkinWeights& out);
// `rig` with other weights, for `mesh` (a mesh they fit, as it is now): a posed rig's rest shape is taken back from the mesh
// through the new weights, so the next pose starts from exactly this shape. Null when the weights don't fit `mesh`.
std::shared_ptr<const SkinRig> reskinned(const Mesh& mesh, const SkinRig& rig, std::shared_ptr<const SkinWeights> weights);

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


// Symmetry that follows the bind pose (requested by Hameron): on a posed rigged Part a stroke's mirror copies land where the
// bind pose's mirror image is, not across the world plane, so the other arm of a character with a raised arm is sculpted
// as if both stood in the bind pose, and the chest of a leaning figure mirrors to the matching place. Per dab: the dab
// centre c goes back to the bind pose through its nearest vertex's blended skinning matrix (b = inverse(A_v) c), is
// mirrored there by the ordinary symmetry copy (so the Part's own Symmetry setting, Local pivot and Radial still apply, in
// the bind pose), finds the vertex nearest to it by bind-space distance, and goes forward through that vertex's matrix
// (c' = A_v' b'). The copy's turn is the polar factor of A_v' S A_v^-1, so brush directions and stamps follow the bones;
// its offset puts c exactly on c'. One rigid map per dab: it holds while the dab is small against the bend.
// Immutable; built before a stroke starts (makeBindMirror), shared with the stroke thread.
struct BindGrid; // uniform grid over SkinRest::base (core/Skeleton.cpp)
struct BindMirror {
    std::shared_ptr<const SkinRig> rig;   // the skin it was made for (weights, rest shape, pose)
    std::shared_ptr<const BindGrid> grid; // nearest vertex by bind-space distance
    std::vector<glm::mat4> skin;          // skinMatrices(rig->pose)
    glm::vec3 bindPivot{0.0f};            // the middle of the bind pose's box (Local symmetry's pivot there)
    ~BindMirror();
};
// The mirror for `mesh`'s skin, or null (no skin, a skin that doesn't fit, at the bind pose, no rest shape: the plain copies
// are exactly right). `previous` (the last one made) is reused while the skin is unchanged, and its grid while the rest shape is.
std::shared_ptr<const BindMirror> makeBindMirror(const Mesh& mesh, const std::shared_ptr<const BindMirror>& previous = nullptr);
// Fills `out` (cleared first) with the copies of the dab at `center`, `plain` being symmetryCopies(sym) without a bind: the
// identity stays, each other copy is mapped through the bind pose. A copy that can't be (a singular skin matrix, no vertex
// near (`local`: the plain copies pivot about the Part's centre, the bind pose's here), the mirror image farther than `reach` from any bind-pose vertex: fingers or legs touching in the bind pose) stays
// its plain world copy. `reach` = about two dab radii. False when `mirror` doesn't fit `mesh` (out = plain).
bool bindMirrorCopies(const BindMirror& mirror, const Mesh& mesh, const BVH& bvh, const glm::vec3& center, float reach,
                      std::span<const SymCopy> plain, bool local, std::vector<SymCopy>& out);

// skeleton_info, skeleton_pose, skeleton_reset, skeleton_rest, skeleton_apply, skeleton_remove, skeleton_pose_save,
// skeleton_pose_load.
void registerSkeletonCommands(CommandRegistry& registry);

} // namespace sf
