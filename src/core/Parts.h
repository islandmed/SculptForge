// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Parts, classic: a scene is a list of separate meshes (body, eyes,
// teeth, armour) that are sculpted one at a time, shown or hidden, merged and
// split. The data model lives in Document (see Part); this file holds the
// mesh operations and the part_* commands.
#pragma once

#include "core/Commands.h"
#include "core/Document.h"
#include "io/MeshObject.h"

#include <functional>
#include <string>
#include <vector>

namespace sf {

class CommandRegistry;

// Concatenates meshes into one. Every attribute any input has is kept (inputs
// without it get the default), face group ids are offset so each input keeps
// its own groups (inputs without face groups become one group each), and sculpt
// layers are matched by name.
Mesh mergeMeshes(const std::vector<const Mesh*>& meshes);

// A copy of `mesh` placed by `transform` (Part::transform): positions, the layers' base and offsets, normals.
// Subdivision levels are left out (they'd be in the old place).
Mesh placedMesh(const Mesh& mesh, const glm::mat4& transform);
// Part `i`'s mesh where it is in the scene: the mesh itself when it isn't moved, else a placed copy in `scratch`.
const Mesh& partPlacedMesh(const Document& doc, int i, Mesh& scratch);

// The cutters of the scene's Boolean: the Parts after the base whose mode is Subtract or Intersect (the result lies inside the
// base, so they never add to what the view shows: it leaves them out of the orbit and Frame bounds, and draws them only
// while a cutter is the active Part). Empty with fewer than two Parts taking part (booleanPartIndices, core/PartBoolean.h).
std::vector<int> booleanCutterParts(const Document& doc);

// Pointer travel (window points: a Retina screen needs no scaling) that turns an Alt+click on a Part into a drag. A
// trackpad click wobbles a few points, which made a click look like a drag (and start a stroke) on macOS.
constexpr float kPartClickSlop = 6.0f;
// How far from the pointer a Part still counts for a Part click.
constexpr float kPartPickTolerance = 8.0f;
inline bool partClickIsDrag(float dx, float dy) { return dx * dx + dy * dy >= kPartClickSlop * kPartClickSlop; }

// The visible Part a click at a screen point lands on (the nearest hit of `rayAt(x, y, origin, dir)`), or -1. With
// `tolerance` > 0 (screen units) a thin or far Part just beside the pointer counts too, when it is in front of what the
// pointer is exactly on and that is the Part `active` or nothing (Alt+click to select a Part: a click a few pixels off
// a wire or an edge still finds it). `hit` gets the exact hit, or the nearby one.
using PartRayFn = std::function<void(float x, float y, glm::vec3& origin, glm::vec3& dir)>;
int pickPartAt(Document& doc, const PartRayFn& rayAt, float x, float y, float tolerance = 0.0f, int active = -1,
               RayHit* hit = nullptr);

// The nearest visible Part along one scene-space ray, the Parts listed in `skip` left out (index, -1 for none); `hit` in
// scene space. The camera's picks: what the view draws (App::pickShown).
int nearestPartOnRayExcept(Document& doc, const glm::vec3& origin, const glm::vec3& dir, const std::vector<int>& skip, RayHit& hit);

// The visible Part (not `skip`) whose closed surface has the scene point inside it, or -1: the camera sitting inside
// a head, the eye's view from within. The innermost when several enclose it.
int partEnclosing(Document& doc, const glm::vec3& point, int skip = -1);

// What the colour pick (C) finds under a screen point: the nearest hit across every visible Part, never only the active
// one. The colour is that Part's texture or vertex paint under the point; a Part with neither gives `base` (the colour
// the view shows it in). `hit` is in the Part's own space (what sampleColor and sampleTextureAt want). When nothing can
// be picked `part` is -1 and `message` says why (shown to the user).
struct PartColorPick {
    int part = -1;
    RayHit hit;
    glm::vec3 colour{1.0f}; // linear
    enum class From { None, Texture, VertexPaint, Base } from = From::None;
    std::string message;
};
PartColorPick pickPartColor(Document& doc, const PartRayFn& rayAt, float x, float y, const glm::vec3& base);

// The visible Parts merged into one mesh (for exporters that write a single
// mesh), where they are in the scene. With one Part this is a copy of it, whether shown or not.
// `activeOnly` ("Active Part only" in File, `only_active` in scripts): just the active Part (and its array), shown or not.
Mesh mergedVisibleMesh(const Document& doc, bool activeOnly = false);

// The visible Parts that have triangles, in list order and named after
// them, for exporters that write one object per Part. With a single Part
// it is that one (shown or not) named doc.assetName(), so one-object exports
// stay as they were. Moved Parts (linked copies, #94) come as placed copies, unless `instances`: then each
// object refers to its Part's mesh as is, with the Part's transform, and linked copies name the first object
// with their mesh (MeshObjectRef::instanceOf). `activeOnly`: only the active Part (and its array copies), shown or
// not: the exports' "Active Part only".
std::vector<MeshObjectRef> visiblePartObjects(const Document& doc, bool instances = false, bool activeOnly = false);

// Replaces the scene with one Part per object (the first one active), named
// after the objects. A single object, or an unnamed one, is named
// `fallbackName` (e.g. the file name). Clears the edit history like setMesh.
void setSceneObjects(Document& doc, std::vector<MeshObject> objects, const std::string& fallbackName);

// Mirror twins: the same shape on the other side of the X, Y or Z plane through the mesh's origin (an Insert or a Library
// append made with Symmetry on). Split keeps a piece and its twin together (the "Keep mirrored pieces together" option).
// The plane (0 X, 1 Y, 2 Z) across which the most triangles of `in` have a mirror-image triangle outside it, in another piece, -1 when
// none does. `in` is one flag per triangle.
int mirrorTwinPlane(const Mesh& mesh, const std::vector<uint8_t>& in);
// `in` plus the triangles that are the mirror images (across `plane`) of triangles in it; how many were added.
size_t addMirrorTwins(const Mesh& mesh, std::vector<uint8_t>& in, int plane);
// Pieces (separate meshes) where a piece and its mirror-image twin are joined into one mesh each; `pairs` (optional) counts
// the joins. The order of the rest stays.
std::vector<Mesh> joinMirroredPieces(std::vector<Mesh> pieces, size_t* pairs = nullptr);

// How much of mesh `a`'s surface lies within `tolerance` of mesh `b`'s surface, 0..1 (about `samples` area-weighted points).
// Merge uses it to notice Parts that nearly coincide (their merged surfaces z-fight: black dots).
float surfaceOverlapFraction(const Mesh& a, const Mesh& b, float tolerance, int samples = 3000);
// Parts `a` and `b` as the scene shows them: the share of the smaller Part's surface that lies within 0.1% of the pair's
// size of the other, 0 when either is empty or the pair is too big to check quickly.
float partsOverlapFraction(const Document& doc, int a, int b);
// Moves the vertices of `mover` that lie within `tolerance` of `other`'s surface off it by `distance` along their own normals
// (Merge's "Nudge apart": the merged surfaces no longer z-fight); how many moved.
size_t nudgeApart(Mesh& mover, const Mesh& other, float tolerance, float distance);

// One mesh per face group, in increasing group id order (empty if there's only one group).
std::vector<Mesh> splitByFaceGroups(const Mesh& mesh);
// One mesh per connected piece, largest first (empty if the mesh is one piece).
std::vector<Mesh> splitIntoParts(const Mesh& mesh);

// Insert sets (kitbash sets): a folder of model files, or one model file with several objects, to insert
// from one mesh at a time (insert_mesh set=<path> index=<n>). Each item is a file in the folder (.obj, .ply,
// .glb, .gltf; not its subfolders; by name, at most kInsertSetMaxItems) or an object in the file.
struct InsertSetItem {
    std::string name; // the file's stem, or the object's name ("<stem> <n>" when it has none)
    std::string file; // the file it is in (the set itself for a multi-object file)
    int object = -1;  // its object in that file; -1 = the whole file
};
constexpr int kInsertSetMaxItems = 512;
// The set's items, without loading folder items (a multi-object file is read once to count its objects).
bool listInsertSet(const std::string& path, std::vector<InsertSetItem>& items, std::string& error);
// One item's mesh, and its name.
bool loadInsertSetItem(const std::string& path, int index, Mesh& out, std::string& name, std::string& error);
// The pieces behind insert_primitive / insert_mesh, shared with the live preview (app/InsertPreview.cpp), which draws them without
// touching the Part. makeInsertPrimitive: `type` at `size` (false + error for an unknown type). loadInsertSource: the mesh
// insert_mesh takes from part= / file= / set= (+ index=). normalizedInsertPiece: it centred and scaled to largest side `size`.
// placeInsertPieces: `piece` (around the origin, +Y up) put on the surface point x/y/z / nx,ny,nz / twist / size, with a copy
// for each symmetry image (symmetry, radial...): pieces[0] is the piece, the rest its copies; `radial` says a copy is turned.
bool makeInsertPrimitive(const std::string& type, float size, Mesh& out, std::string& error);
bool loadInsertSource(const Document& doc, const Args& a, Mesh& source, std::string& label, std::string& error);
bool normalizedInsertPiece(const Mesh& source, float size, Mesh& out);
bool placeInsertPieces(const Document& doc, Mesh piece, const Args& a, std::vector<Mesh>& pieces, bool& radial, std::string& error,
                       bool normals = true); // normals false: the preview works out its own per face and skips the vertex normals
// The built-in insert sets, inside the app (no file to pick): "builtin:<id>" works wherever a set path does.
// Creature bones (#154), Eyes, Ears and fins, Hard-surface bits: original pieces from tools/creature-bones (assets/insert-sets).
struct BuiltinInsertSet {
    const char* id;    // "creature-bones"
    const char* name;  // "Creature bones" (English; the UI translates it)
    const char* about; // one line for the tooltip (English; translated)
};
const std::vector<BuiltinInsertSet>& builtinInsertSets();
inline constexpr const char* kBuiltinInsertSetPrefix = "builtin:";
// The file a set path names: a built-in set is written from the app to <app data>/insert-sets/<id>.obj when that
// file is missing or differs (else the system temp folder); any other path is itself.
bool resolveInsertSetPath(const std::string& path, std::string& file, std::string& error);

// part_list, part_select, part_append, part_duplicate, part_duplicate_linked, part_make_unique, part_delete,
// part_rename, part_visibility, part_solo, part_show_all, part_move,
// part_merge_down, part_merge_visible, part_split_groups, part_split_parts, part_split_hidden,
// part_split_masked, part_split_unmasked.
void registerPartCommands(CommandRegistry& registry);

} // namespace sf
