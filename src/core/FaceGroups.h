// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Face groups and visibility, classic. Grouping operations work on the
// visible triangles only (hidden ones keep their groups), so "isolate, then
// group" refines one part at a time. All functions here change the mesh
// directly; the commands registered by registerFace groupCommands() wrap them
// with undo records.
#pragma once

#include "core/BVH.h"
#include "core/Mesh.h"
#include "core/Sculpt.h"
#include "core/Symmetry.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <string>
#include <vector>

namespace sf {

class CommandRegistry;
struct EdgeTopology; // core/EdgeSelect.h

// Id above every group in use (1 on a mesh without face groups, 0 on an empty mesh).
uint32_t nextFaceGroupId(const Mesh& mesh);
// Number of distinct group ids among the visible triangles.
size_t visibleFaceGroupCount(const Mesh& mesh);

// The functions below return proposed full-size face group / hidden arrays and
// leave the mesh alone; the commands write them with sparse undo records.

// Regions of visible triangles joined across every edge where the two neighbours' normals differ by at most
// `maxAngleDegrees` (cube -> 6 groups, a smooth sphere -> 1; only creases sharper than the angle split).
std::vector<uint32_t> groupsByNormals(const Mesh& mesh, float maxAngleDegrees);
// One group per edge-connected piece of visible triangles.
std::vector<uint32_t> groupsByConnectivity(const Mesh& mesh);
// One group per UV island: visible triangles joined across edges whose UVs match at both ends (UV Groups).
// Empty when the mesh has no UVs.
std::vector<uint32_t> groupsByUvs(const Mesh& mesh);
// The triangles groupsFromMask takes (the rule lives here, the From Mask preview draws the same list), the two of a
// quad together, in ascending quad order. Empty when nothing is masked.
std::vector<uint32_t> trianglesFromMask(const Mesh& mesh);
// Visible triangles whose average vertex mask is >= 0.5 move to a new group (on a micro level with its own mask: more
// than half of the triangle's grid points masked >= 0.5). The two triangles of a quad go together (the average of the
// quad's four corners), so a group border never cuts a quad along its diagonal; a triangle mesh decides per triangle.
// Never changes the topology.
// `changed` (optional) receives how many did.
std::vector<uint32_t> groupsFromMask(const Mesh& mesh, size_t* changed = nullptr);
// Every visible triangle joins the lowest group id among them.
std::vector<uint32_t> groupsMergeVisible(const Mesh& mesh);
// Why `duplicateUnmasked` can't work on this mesh (levels, a Tube, a rig...), or empty when it can.
std::string duplicateUnmaskedBlocked(const Mesh& mesh);
// The Gizmo's Ctrl+drag copy: the visible unmasked triangles (all of them when nothing is masked) are copied into the
// same mesh as a loose shell of its own, in a new face group (`group`, `count` triangles). The copy is unmasked and
// the originals are fully masked, so the drag that follows moves the copy and leaves them where they were. False
// (`error` says why) when there is nothing to copy or the mesh can't take it.
bool duplicateUnmasked(const Mesh& mesh, Mesh& out, uint32_t& group, size_t& count, std::string& error);
// The same triangles under a fresh id: a face group's colour comes from its id, so this is the "another colour" of a
// repeated Ctrl+W. Empty when `group` has no triangles.
std::vector<uint32_t> groupsRerolled(const Mesh& mesh, uint32_t group);

// Visibility proposals. They never hide triangles that are already hidden
// unless stated (invert), and return an empty vector when nothing would be
// visible afterwards (callers refuse that).
std::vector<uint8_t> hiddenHideGroup(const Mesh& mesh, uint32_t group);
std::vector<uint8_t> hiddenIsolateGroup(const Mesh& mesh, uint32_t group);
std::vector<uint8_t> hiddenInverted(const Mesh& mesh);
// Grow / shrink what is shown by whole neighbouring face groups, one ring a press: grow shows every group that touches
// (shares a point with) the shown part; shrink hides every shown group that touches a hidden triangle (so it takes back
// what grow added). Both return an empty vector when nothing would change, and shrink when it would hide everything.
std::vector<uint8_t> hiddenGrownByGroups(const Mesh& mesh);
std::vector<uint8_t> hiddenShrunkByGroups(const Mesh& mesh);
// The same by one ring of faces: grow shows every hidden triangle that shares a point with the shown part, shrink hides
// every shown triangle that shares a point with the hidden part (the outermost ring of what is shown). A quad's two
// halves always go together. `mirrors` (Sculptor::copies of the symmetry, identity or not): the mirror images and radial
// copies of the shown (grow) or hidden (shrink) points count too, so the ring is the same on every side; empty = none.
// Empty vector when nothing would change, and for shrink when it would hide everything. Linear in the mesh (2M
// triangles: a few tens of ms), plus a point lookup per point per copy with symmetry.
std::vector<uint8_t> hiddenGrownByRing(const Mesh& mesh, const std::vector<SymCopy>& mirrors = {});
std::vector<uint8_t> hiddenShrunkByRing(const Mesh& mesh, const std::vector<SymCopy>& mirrors = {});

// One loop of faces (Tool > Visibility > Hide edge loop / Show edge loop). `edge` is an edge of `topo` (core/EdgeSelect.h).
// Hide: the strip of quads that runs through the edge, crossing it (core/EdgeLoopInsert.h edgeRing). Show: the edge
// borders the hidden part, and the strip is the hidden one lying along it, just beyond. Returns the strip's triangles
// (both halves of each quad), the mirror images' strips too; empty when there is none (triangles there, or for show
// an edge that does not border the hidden part).
std::vector<uint32_t> edgeLoopStrip(const Mesh& mesh, const EdgeTopology& topo, uint32_t edge, bool show,
                                    const std::vector<SymCopy>& mirrors = {});
// Edge `edge` has a shown polygon on one side and a hidden one on the other.
bool edgeBordersHidden(const Mesh& mesh, const EdgeTopology& topo, uint32_t edge);
// Rectangle selection in normalised device coordinates (-1..1, y up) under
// `viewProj`: triangles the rectangle touches (`touching`, the default: any part of the projected face is inside, so
// a small rectangle on a big low-poly face still takes it; false: only a face whose centre projects inside) stay
// visible and the rest are hidden, or with `hideInside` the inside is hidden instead. Triangles
// behind the camera count as outside. `mirrors` (Sculptor::copies of the symmetry): a triangle whose mirror
// image's or radial copy's centre projects inside counts as inside too (#51, #63); empty = none.
std::vector<uint8_t> hiddenByRect(const Mesh& mesh, const glm::mat4& viewProj, glm::vec2 rectMin, glm::vec2 rectMax,
                                  bool hideInside, const std::vector<SymCopy>& mirrors = {}, bool touching = true);
// The same with a lasso: a closed polygon of NDC points (even-odd inside test).
std::vector<uint8_t> hiddenByLasso(const Mesh& mesh, const glm::mat4& viewProj, const std::vector<glm::vec2>& lasso,
                                   bool hideInside, const std::vector<SymCopy>& mirrors = {}, bool touching = true);

// One Face group brush dab inside a Sculptor stroke: every visible, unmasked triangle the brush sphere reaches (its
// nearest point to the dab's centre within p.radius; a triangle is masked when its corners' mask averages 0.5 or more,
// on a micro level with its own mask when most of its grid points are) joins `group`; a quad's other half goes with it.
// With symmetry the mirrored dabs join the same group. `erase` (Alt) instead gives the triangles under the brush that
// are in `group` the group of the nearest triangle (along the surface) that is not: a drag along a border moves it back.
// Honours p.frontFacesOnly. Records the old groups for the stroke's undo step and marks the faces dirty. Returns the
// number of triangles changed.
size_t faceGroupDab(Sculptor& sculptor, Mesh& mesh, const BVH& bvh, const DabParams& p, uint32_t group, bool erase,
                    Symmetry sym);
// True when every triangle of `group` is visible and no other is.
bool facegroupIsolated(const Mesh& mesh, uint32_t group);

// Copy of `mesh` without its hidden triangles: unused vertices are removed and
// every attribute (mask, colours, face groups, UVs, sculpt layers) compacted.
Mesh deleteHiddenTriangles(const Mesh& mesh);
// Copy of the triangles with keep[t] != 0, compacted the same way (hidden flags are kept).
Mesh extractTriangles(const Mesh& mesh, const std::vector<uint8_t>& keep);
// The general form, for welds and repairs (core/MeshCheck.h): kept triangle t gets the corner ids corners[t]
// (null: mesh.triangles[t]), each id i standing for vertex source[i] of `mesh` (null: vertex i), whose position and
// attributes it copies; ids are compacted in order of first use, so one vertex can become several (source repeats)
// and several one (corners share an id). flip[t] != 0 (null: none) reverses t's winding, its UVs with it.
struct TriangleRebuild {
    const std::vector<glm::uvec3>* corners = nullptr;
    const std::vector<uint32_t>* source = nullptr;
    const std::vector<uint8_t>* flip = nullptr;
};
Mesh rebuildTriangles(const Mesh& mesh, const std::vector<uint8_t>& keep, const TriangleRebuild& how);

// The triangles Split / Delete by selection take (part_split_hidden / _masked / _unmasked, delete_masked).
// A triangle is masked when the average mask of its three corners is above kMaskedThreshold (so a corner-only
// or soft-edge mask doesn't take its neighbours); unmasked is every other triangle. Hidden and visible alike.
enum class TriangleSet : uint8_t { Hidden, Masked, Unmasked };
inline constexpr float kMaskedThreshold = 0.5f;
// in[t] = 1 for the triangles in `set`; `count` (optional) receives how many.
std::vector<uint8_t> trianglesIn(const Mesh& mesh, TriangleSet set, size_t* count = nullptr);
// A hidden triangle is masked: why From mask (visible ones only) found nothing. Reads the mesh only (a stroke may be running).
bool maskedOnHidden(const Mesh& mesh);

// Adds the face group and visibility commands (face group_*, hide_face group,
// isolate_face group, show_all, invert_visibility, hide_rect, hide_lasso, delete_hidden, delete_masked).
void registerFaceGroupCommands(CommandRegistry& registry);

} // namespace sf
