// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Merge by distance and Find Problems (Tool > Geometry, foirgairwolf on Discord). Weld merges the points closer than a
// distance; Find Problems counts what makes a mesh hard to sculpt, remesh, print or export, and each Fix changes
// only what its issue names (nothing is fixed while checking). Everything here works on a copy: the commands
// (weld_points, mesh_check, mesh_fix) replace the active Part's mesh as one undo step.
#pragma once

#include "core/Mesh.h"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace sf {

class CommandRegistry;

// --- Merge by distance ---
// For each vertex, the vertex it merges into (itself when it stays): vertices are taken in order and each one
// within `distance` of a vertex kept before it merges into the nearest such vertex, so the kept points end up at
// least `distance` apart and keep their positions. distance 0 merges exactly coincident points. `merged`
// (optional) receives how many vertices go. maskedOnly (foirgairwolf on Discord): only masked points (mask 0.5 or
// more) take part, merging only with each other; the rest stay as they are.
std::vector<uint32_t> weldTargets(const Mesh& mesh, float distance, size_t* merged = nullptr, bool maskedOnly = false);
// The mesh with those points merged: triangles that collapse (two corners on one point) are dropped and the
// rest keep their attributes (a merged point takes its target's mask, paint and layers).
Mesh weldByDistance(const Mesh& mesh, float distance, size_t* merged = nullptr, bool maskedOnly = false);

// --- Find Problems ---
enum class MeshIssue : uint8_t {
    NonManifold, // edges shared by three or more triangles
    Holes,       // open boundaries: connected sets of edges with a triangle on one side only
    Duplicate,   // triangles on the same three points as an earlier one (either winding)
    Degenerate,  // triangles using one point twice
    ZeroArea,    // triangles on three points that are (all but) in one line
    Flipped,     // triangles wound against their neighbours, or closed pieces that are inside out
    Isolated,    // points no triangle uses
    Count
};
inline constexpr int kMeshIssueCount = int(MeshIssue::Count);
// "non_manifold", "holes", "duplicate", "degenerate", "zero_area", "flipped", "isolated" (commands, tests).
const char* meshIssueName(MeshIssue issue);
bool parseMeshIssue(const std::string& name, MeshIssue& out);

struct MeshReport {
    size_t count[kMeshIssueCount] = {}; // per MeshIssue: edges, loops, triangles or points
    size_t total() const;
    // "2 holes, 14 flipped triangles" (or "No problems found").
    std::string summary() const;
};
// Needs the mesh's topology (as every Part has).
MeshReport checkMesh(const Mesh& mesh);

// The mesh with one issue fixed, and how many elements changed in `fixed`:
//  - NonManifold: the edge's triangles stay joined in pairs (the two sides of one sheet, so solids touching along
//    the edge come apart closed) and the rest get their own copies of its points (a fin comes loose, its edge
//    open); nothing is deleted
//  - Holes: capped as Fill Holes does (a patch per loop, in a face group of its own), except where a cap would land
//    on other triangles or against their winding (the edge of a loose fin or sheet): those stay open
//  - Duplicate / Degenerate: those triangles are deleted
//  - ZeroArea: the shortest edge of each is collapsed (its points merged), which removes it and its neighbour
//  - Flipped: the minority winding of each piece is turned to match the rest; a closed piece wound inside out
//    is turned the right way out (unless it is inside another: a hollow's wall faces in, an eye out)
//  - Isolated: the unused points are removed
// Returns false (and leaves `out` alone) when there was nothing to fix.
bool fixMesh(const Mesh& mesh, MeshIssue issue, Mesh& out, size_t& fixed);

// The Holes fix on its own, for the Holes row, Fill Holes' siblings and "Fill Holes First" before a remesh. An imported
// mesh's open boundaries are mostly not clean holes, so before capping it sews what only looks like one: doubled points on
// the open edges are merged (a seam that came unwelded) and a point lying on the open edge of a neighbour (a T-junction
// crack) splits that neighbour's triangle there. Then every simple loop is capped (loops pinched together at a point are
// cut apart first); a cap that would land on other triangles or run against their winding is dropped (the edge of a loose
// sheet or fin), and a piece the caps closed that turns out wound inside out is turned outward (it could not be told
// while it was open). Returns false (`out` untouched) when nothing changed.
struct HoleFixStats {
    size_t found = 0;    // holes before (as checkMesh counts them)
    size_t closed = 0;   // loops capped
    size_t split = 0;    // non-manifold edges loosened first (HoleFixOptions::splitNonManifold)
    size_t rejoined = 0; // points of loosened fins that no cap could close, joined back onto their edge (no open rim left on the surface)
    size_t rewound = 0;  // triangles turned to match their neighbours after that
    size_t sewn = 0;     // T-junction cracks sewn
    size_t welded = 0;   // doubled points merged
    size_t turned = 0;   // triangles turned outward (pieces the caps closed that were inside out)
    size_t stray = 0;    // loose single triangles removed (HoleFixOptions::dropStray)
    size_t loose = 0;    // loops left open: a cap would lie on other triangles (a loose sheet, a fin, a doubled surface)
    size_t other = 0;    // holes left whose rim is not a closed loop (it runs along non-manifold edges)
    size_t left = 0;     // holes after
    size_t nonManifoldLeft = 0; // non-manifold edges after (what the status can still point at)
};
struct HoleFixOptions {
    bool refine = true;   // the caps are split and curved to the surface around them (false: plain triangulation)
    bool newGroup = true; // the caps get a face group of their own
    bool dropStray = false; // delete loose single triangles (all three edges open: a cap could only repeat them) first
    std::function<bool(const Mesh& mesh, const std::vector<uint32_t>& loop)> only; // cap only these rims (CloseHolesOptions::only; empty: every one)
    bool splitNonManifold = false; // (Find Problems > Holes > Fix: true) loosen the extra triangles of non-manifold edges first (a hole along one can't be capped otherwise)
};
bool fixHoles(const Mesh& mesh, Mesh& out, HoleFixStats& stats, const HoleFixOptions& options = {});
// "Closed 20 holes (sewed 3 cracks); 2 couldn't be closed: ..." ("" when there were none).
std::string holeFixSummary(const HoleFixStats& stats);
// Does the mesh have an open edge (one triangle on it)? For the remesh notes and "Fill Holes First".
bool hasOpenBoundary(const Mesh& mesh);
// Cracks that are closed to the eye but open to the topology: an unwelded seam (the same spot doubled along an edge, as a Part split
// along a seam or an import leaves it), a T-junction (a point on a neighbour's edge) and a hairline gap along a seam (within a quarter
// of an open edge). The doubled points on open edges are merged and the T-junctions split in, nothing else moves and nothing is capped;
// a step that would make another kind of problem is left out. Returns the points merged, and in `sewn` (optional) the T-junctions sewn.
// Quad Remesh does it first: the two sides of a crack are otherwise remeshed as separate open pieces that leave a gap between them.
size_t closeSeamsFirst(Mesh& mesh, size_t* sewn = nullptr);

// Budgets (see orientWinding): meshes over kOrientFullPassLimit triangles, containment work kOrientNestWork.
inline constexpr size_t kOrientFullPassLimit = 8000000;
inline constexpr size_t kOrientNestWork = 80000000;
// How many triangles Find Problems > Flipped triangles > Fix would turn (the Flipped count of checkMesh, alone, with the
// containment step bounded as below: closed pieces wound inward in a huge scene may not be counted).
size_t countFlipped(const Mesh& mesh);
// "N flipped triangles show as pits, not holes: Find Problems > Flipped triangles > Fix turns the ones it can" ("" for 0): what Fill
// Holes and Find Problems add when the pits someone sees are triangles wound the wrong way (Fill Holes can't close those).
std::string flippedHint(size_t flipped);

// Import (OBJ, glTF, ...): the Flipped fix as a one-way change of `mesh` itself. Each piece is wound one way and a
// closed piece faces outward, as Find Problems > Flipped > Fix does; nothing is welded or deleted. Returns how many
// triangles were turned (0: the mesh is untouched). `left` (optional) gets how many still disagree with their neighbours
// afterwards: pieces that can't be wound one way (a twisted band, non-manifold edges), which Find Problems lists too.
// Import costs (about 0.2 us per triangle on the floor tier): a mesh over kOrientFullPassLimit triangles is only checked
// by one parallel pass (hasSameWayNeighbours) and left alone when nothing disagrees; the closed-piece containment test
// stops at kOrientNestWork box checks and ray tests (`nestSkipped`: pieces still keep their majority winding, but one
// wound inward inside a hull may not be turned outward); the `left` recount is skipped on a mesh that big.
struct OrientInfo {
    bool quick = false;       // a huge consistent mesh: nothing was done
    bool nestSkipped = false; // the containment budget ran out
};
size_t orientWinding(Mesh& mesh, size_t* left = nullptr, OrientInfo* info = nullptr);

// Fix all: every issue but holes, in passes until a re-check finds none (a fix can make another issue: a collapse
// can leave a duplicate or a fin, loosening a fin opens holes), at most kMaxFixPasses; a pass that leaves no fewer
// problems is dropped. `fixed` gets the elements changed per issue and `left` (optional) the re-check of `out`
// (of `mesh` when nothing changed). Returns false (and leaves `out` alone) when nothing changed.
inline constexpr int kMaxFixPasses = 6;
bool fixMeshAll(const Mesh& mesh, Mesh& out, MeshReport& fixed, MeshReport* left = nullptr);
// What a fix left and why, for the status and the panel ("" when nothing): "2 holes left open (Fix all doesn't cap
// holes: ...)". `holesSkipped`: Fix all (holes left on purpose) rather than the Holes row's own Fix.
std::string unfixedSummary(const MeshReport& left, bool holesSkipped);

// weld_points, mesh_check, mesh_fix.
void registerMeshCheckCommands(CommandRegistry& registry);

} // namespace sf
