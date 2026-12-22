// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Forge Spheres, classic: block out an organic base mesh as a tree of connected spheres (a root, then limbs,
// fingers, tails grown from it), see the skin over them, and turn it into a sculptable Part. A Forge Sphere Part
// keeps its armature in Mesh::Forge Spheres; its triangles are generated from it (the spheres and their links, or the
// skin preview), so undo, Part switching and projects carry the armature with the mesh. Edits replace the mesh
// as one undo step each. The skin is a smooth union of rounded cones (one per link) meshed with surface nets
// (core/Voxel.h), so it comes out watertight and in quads, one face group per link.
#pragma once

#include "core/Json.h"
#include "core/Mesh.h"
#include "core/Sculpt.h"

#include <string>
#include <vector>

namespace sf {

class CommandRegistry;

// Face groups of the armature's display mesh: sphere i is group kForge SphereGroup + i, the link from child c to its
// parent is kForge SphereLinkGroup + c.
constexpr uint32_t kForgeSphereGroup = 1;
constexpr uint32_t kForgeSphereLinkGroup = 1u << 20;
// The sphere (or, for a link, the child sphere) a display-mesh face group belongs to; -1 for neither.
int forgesphereOfGroup(uint32_t group, bool* link = nullptr);

// The armature's display mesh: a sphere per Forge Sphere and a tapered link to each parent, with face groups as above
// and the spheres coloured (the root a little warmer). Carries `spheres` in Mesh::Forge Spheres.
Mesh forgesphereDisplayMesh(const std::vector<ForgeSphere>& spheres);

// A drag's redraw (once a frame, so moving a sphere stays smooth on long chains): moves the vertices of the spheres
// whose centre or size differs between m.forgespheres and `s`, and of the links touching them, in place, updates their
// normals and marks them for the GPU, and sets m.forgespheres = s; `moved` gets those vertices (for BVH::refit). The
// cost follows what moved, not the armature's size. False, leaving `m` alone, when `m` isn't the display mesh of an
// armature with the same tree and links: build it again with forgesphereMesh.
bool forgesphereDisplayUpdate(Mesh& m, const std::vector<ForgeSphere>& s, std::vector<uint32_t>* moved = nullptr);

// How a moved sphere keeps its depth.
enum class ForgeSphereDepth {
    View,       // on the plane through where it started, facing the view: the same depth, 1:1 under the pointer
    KeepLength, // on the sphere around its parent through where it started, on the half (towards the view or away) it
                // started in: its link keeps its length (the root: View)
    Surface,    // its centre on the surface of the sphere under the pointer (not itself, its twins or what grows from
                // them), half sunk in as a new sphere is; off every other sphere, as View
};
// Where a Move drag puts sphere `i`'s centre (before symmetry) for the pointer's ray o + t*d (d unit length): the
// grabbed point, `grab` from the centre the drag started at (start[i]), follows the ray. `forward` is the view's
// direction (unit length); `sym` names the twins Surface skips. start[i]'s centre for a ray through the grabbed point.
glm::vec3 forgesphereMoveTarget(const std::vector<ForgeSphere>& start, int i, const glm::vec3& grab, const glm::vec3& o,
                                const glm::vec3& d, const glm::vec3& forward, ForgeSphereDepth depth, Symmetry sym);

// The skin over the armature: watertight quads, `resolution` cells across its longest side, `smooth` Taubin passes,
// one face group per link (the root sphere's own group when there are no links). A plain mesh (no Forge Spheres).
Mesh forgesphereSkin(const std::vector<ForgeSphere>& spheres, int resolution = 128, int smooth = 2);
constexpr int kForgeSpherePreviewResolution = 72;

// The mesh a Forge Sphere Part shows: the display mesh, or with `preview` the skin at kForge SpherePreviewResolution;
// both carry `spheres` and the preview flag.
Mesh forgesphereMesh(const std::vector<ForgeSphere>& spheres, bool preview);

// The sphere that mirrors `i` across `m` (one of Sculptor::mirrors): `i` itself when it sits on the mirror plane,
// -1 when there is none.
int forgesphereMirror(const std::vector<ForgeSphere>& spheres, int i, const glm::vec3& m);

// Symmetric edits (`sym`: the planes to mirror across, as the sculpt symmetry). Each returns false and leaves
// `spheres` alone when the arguments are out of range.
// Adds a sphere growing from `parent`; `added` gets the new sphere's index (its mirror copies follow it). With
// symmetry, a sphere within its radius of a mirror plane snaps onto it as one sphere (unless the parent has a twin).
bool forgesphereAdd(std::vector<ForgeSphere>& spheres, int parent, const glm::vec3& center, float radius, Symmetry sym,
                int* added = nullptr);
// Moves and resizes sphere `i`; a sphere on a mirror plane stays on it.
bool forgesphereSet(std::vector<ForgeSphere>& spheres, int i, const glm::vec3& center, float radius, Symmetry sym);
// Moves sphere `i` as forgesphereSet does (its size kept) and everything that grows from it along with it: each
// moved sphere's branch shifts by as much as it did, so the branch keeps its shape (a leg with its foot).
bool forgesphereMoveBranch(std::vector<ForgeSphere>& s, int i, const glm::vec3& center, Symmetry sym);
// Scales sphere `i` and everything that grows from it (centres and sizes) by `factor` about the joint it grows from (the
// root: about its own centre), so that joint stays put; the twin's branch about its own joint. A sphere on a mirror plane
// stays on it. False for a bad index or a factor that isn't finite and above 0.
bool forgesphereScaleBranch(std::vector<ForgeSphere>& s, int i, float factor, Symmetry sym);
// Deletes sphere `i` and everything that grows from it (never the root).
bool forgesphereDelete(std::vector<ForgeSphere>& spheres, int i, Symmetry sym);
// Inserts a sphere halfway along the link from `child` to its parent; `added` gets its index.
bool forgesphereInsert(std::vector<ForgeSphere>& spheres, int child, Symmetry sym, int* added = nullptr);
// Makes sphere `i` the root: the links on its way to the old root turn around, and it moves to index 0 (the old
// root takes its index). The spheres and links stay where they are, so the skin is the same. False for the root.
bool forgesphereSetRoot(std::vector<ForgeSphere>& spheres, int i);

// Draw's hit-test zone (#167): a press `distPx` (UI pixels) from the centre of a sphere drawn `radiusPx` wide is on its
// rim (a drag resizes) when it is within the outer band: 15% of the radius, at most 8 px * `uiScale`; a sphere drawn
// under 16 px * `uiScale` has no rim, so a resize never takes a move. Anywhere else on the sphere a drag moves it.
bool forgesphereOnRim(float distPx, float radiusPx, float uiScale);
// The radius of a sphere added as a child (Draw: a click, Drag places child): `size` (the panel's Child size, a
// fraction of the parent's radius) clamped to kForgeSphereChildSizeMin..Max.
constexpr float kForgeSphereChildSizeMin = 0.1f, kForgeSphereChildSizeMax = 1.5f, kForgeSphereChildSizeDefault = 0.5f;
float forgesphereChildRadius(float parentRadius, float size);
// `n` spheres evenly spaced on the link between `parent` and `child`, their sizes blending from one to the other
// (the preview Draw shows along a link being placed; not part of the armature, `parent` -1).
constexpr int kForgeSphereInBetween = 3;
std::vector<ForgeSphere> forgesphereInBetween(const ForgeSphere& parent, const ForgeSphere& child, int n);

// "x,y,z,radius,parent" per sphere, as a flat array; FromJson drops an armature that doesn't form a tree.
Json forgespheresToJson(const std::vector<ForgeSphere>& spheres);
std::vector<ForgeSphere> forgespheresFromJson(const Json& json);
// The joint names, one string per sphere ("" for unnamed); null when no sphere has a name. NamesFromJson fills
// them in (a list of another length is ignored).
Json forgesphereNamesToJson(const std::vector<ForgeSphere>& spheres);
void forgesphereNamesFromJson(std::vector<ForgeSphere>& spheres, const Json& json);
// The sphere named `name` (case-insensitive), or -1.
int forgesphereNamed(const std::vector<ForgeSphere>& spheres, const std::string& name);
// Empty when `spheres` is a valid armature: a root at 0, parents in range, no loops, finite positive sizes.
std::string forgespheresValidate(const std::vector<ForgeSphere>& spheres);

// Forge Sphere_new, Forge Sphere_list, Forge Sphere_add, Forge Sphere_set, Forge Sphere_delete, Forge Sphere_insert, Forge Sphere_preview,
// Forge Sphere_make_mesh.
void registerForgeSphereCommands(CommandRegistry& registry);

} // namespace sf
