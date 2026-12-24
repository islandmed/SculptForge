// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// QRemesh (Tool > Remesh / Tool > Geometry > QRemesh QRemesh): automatic quad retopology. Two
// methods: QRemesh 2, the default (an integer-grid map, core/QRemesh2.cpp), and the legacy one described here,
// which shares the steps around it (symmetry, guides, pieces, attributes). The legacy method is a field-aligned method
// after Instant Field-Aligned Meshes (Jakob, Tarini, Panozzo, Sorkine-Hornung, SIGGRAPH Asia 2015; the
// reference code is BSD-3, this is a fresh implementation of the parts we need):
//
//  1. A multi-resolution hierarchy of the surface's vertex graph (greedy edge matching, ~halving per level).
//  2. A smooth 4-RoSy orientation field (where the quad edges point), solved coarse to fine.
//  3. A position field: per vertex the nearest corner of a local quad lattice with the wanted edge length,
//     made consistent across neighbours (also coarse to fine). Size Variation scales the lattice with the
//     curvature; vertex paint can ask for more (red) or fewer (blue) polygons.
//  4. Extraction: vertices whose lattice corners coincide merge, lattice-neighbours become edges, the graph's
//     faces are traced in each vertex's tangent plane, and every face (quad, or the odd triangle / pentagon
//     around a field singularity) is split into quads, so the result is all quads and closed (2-manifold)
//     where the sculpt is.
//  5. The quads are relaxed and snapped back onto the sculpt; the target count is met by adjusting the
//     lattice size and extracting again.
//
// QRemesh Guides (curves drawn on the surface) constrain the fields the same way: a lattice line along each
// curve, and the orientation turned towards it over a falloff (core/QRemeshGuides.h).
// Follow Face Groups constrains the fields to the face group borders, so edge loops run along them (and the result
// keeps the groups). Symmetry remeshes one half (cut at the plane) and mirrors it, welded on the seam; the plane
// is the model's own (found from it, so a model away from the origin works), and a model that isn't
// mirror-symmetric is remeshed whole instead. Separate pieces are kept: small ones (eyes, rivets) are remeshed
// on their own with a few dozen quads at least. Parts thinner than a quad keep both sides (clusters facing
// apart don't merge) and hard edges keep their loops and corners.
#pragma once

#include "core/Commands.h"
#include "core/Mesh.h"
#include "core/QRemeshGuides.h"

#include <atomic>
#include <functional>
#include <memory>
#include <string>

namespace sf {

class CommandRegistry;
struct Document;

// QRemesh's methods. V2 (the default): a curvature-aligned cross field and an integer-grid map, poles only where
// the field needs them, guides as exact edge loops, the result at the target density (core/QRemesh2.cpp).
// Legacy: the 0.9 method (Instant Meshes style position field, extracted at twice the spacing and split).
enum class QRemeshMethod { V2 = 0, Legacy = 1 };

// Target Quads: the lowest the slider, the 50% button, the script and MCP `qremesh` target accept, and the count from which a result is
// taken as it comes. Below kQRemeshCheckedTarget (a very simple blockout) the result is checked (closed, manifold, no zero-area faces,
// the source's area) and the target raised in small steps until the layout holds, so a head blockout asked for 40 gets the fewest quads
// that make a clean shell (a box 16, a sphere 18).
// Quads asked of one piece from which its result is counted against the sculpt before it is kept (qr::PieceCheck): the tears
// start above this (the 2M head: whole at 50k, 9,652 poles at 100k, 70 loose pieces at 200k); below it nothing changes.
constexpr int kQRemeshCountedFrom = 50000;
constexpr int kQRemeshOneTryFrom = 100000; // quads asked of one piece above which Quad Remesh 2 is tried once, not three times
constexpr int kQRemeshMinTarget = 16;
constexpr int kQRemeshCheckedTarget = 100;
constexpr float kQRemeshLowMaxDistance = 9.0f; // the largest distance to the sculpt a low-target result may have, % of its bounding-box diagonal
constexpr int kQRemeshRaiseCap = 140; // a raised target stops here at the latest (a head blockout needs 60-130 on the way)

struct QRemeshOptions {
    QRemeshMethod method = QRemeshMethod::V2;
    int targetQuads = 5000;  // the classic Target Quads Count (here in polygons, not thousands)
    float adaptive = 0.5f;   // Size Variation: 0 = even quads, 1 = sizes follow the curvature strongly
    bool keepGroups = false; // edge loops along face group borders; the result keeps the groups
    bool detectEdges = true; // hard edges (faces meeting at more than 50 degrees) get an edge loop
    bool useVertexPaint = false; // red vertex paint: up to 4x the density, blue: down to 1/4
    std::shared_ptr<std::atomic<int>> passes; // optional: +1 each time a piece starts over (a retry), for the status line
    int symmetryAxis = -1;   // -1 none, 0 X, 1 Y, 2 Z
    // The mirror plane's position along the axis. symmetryAuto: the plane is found from the model (the world
    // origin's plane when the model is symmetric about it, else the model's own middle, as for an off-centre
    // model), otherwise symmetryCenter is used as given.
    bool symmetryAuto = true;
    float symmetryCenter = 0.0f;
    int smoothIterations = 6;
    uint32_t seed = 1;       // the field's random start (the result is deterministic for a seed)
    // QRemesh Guides (core/QRemeshGuides.h), in the source's space: an edge loop runs along each curve and the
    // edge flow turns to follow it. guideStrength (Guide Strength, 0..1): how far around a curve the
    // flow follows it (0 = only the loop on the curve itself, 1 = about six quads to each side).
    std::vector<QRemeshGuide> guides;
    float guideStrength = 0.5f;
    // Measure the result against the source after remeshing (QRemeshStats::quality): poles, valences, angles and the
    // distance to the sculpt. Costs a closest-point query per vertex of both.
    bool measureQuality = true;
    // Fuse Overlapping Pieces: pieces that cross or sit inside one another (a kitbash) first become one closed surface
    // (their exact boolean union, so the seams stay crisp; voxels for a piece that isn't closed), so the result has no
    // faces inside it. Pieces that overlap nothing are remeshed as they are.
    bool fuseOverlapping = false;
};

// How good a quad mesh is (the quality report shown after QRemesh).
struct QuadQuality {
    size_t vertices = 0, quads = 0, triangles = 0;
    size_t poles = 0;               // inside vertices with other than four edges
    size_t valence[8] = {};         // inside vertices by edge count: [2] .. [6], [7] = 7 or more
    size_t boundaryPoles = 0;       // vertices on open edges with other than three edges
    float angleDeviation = 0.0f;    // mean |corner angle - 90| over the quads, degrees
    float angleDeviationMax = 0.0f; // 99th percentile, degrees
    float edgeLengthCv = 0.0f;      // spread of the edge lengths (standard deviation / mean)
    float hausdorff = 0.0f;         // symmetric Hausdorff distance to the source, in % of the bounding-box diagonal
    float meanDistance = 0.0f;      // mean distance to the source, same units
    bool measured = false;          // distances filled in
};
// Valences and angles of `mesh` (faces as exported); with `source`, also the distances to it.
QuadQuality quadQuality(const Mesh& mesh, const Mesh* source = nullptr);

struct QRemeshStats {
    size_t quads = 0, triangles = 0; // faces of the result (triangles only for degenerate leftovers)
    size_t boundaryEdges = 0, nonManifoldEdges = 0;
    int attempts = 0;      // extractions run to approach the target count
    float edgeLength = 0;  // mean quad edge length
    int symmetryAxis = -1;       // the axis asked for (-1: none)
    bool symmetryUsed = false;   // false when symmetry was asked for but the model isn't mirror-symmetric
    float symmetryCenter = 0.0f; // the plane used (with symmetryUsed)
    float asymmetry = 0.0f;      // the model's mirror mismatch about that plane, in mean quad edges
    size_t pieces = 0;           // separate pieces of the source (small ones are remeshed on their own)
    size_t guides = 0;           // QRemesh Guides used
    size_t guidesSkipped = 0;    // guides left out: mostly off the surface (the Part moved since)
    double seconds = 0;
    bool targetNotClean = false; // a raised target hit kQRemeshRaiseCap without a layout that passed the check (the best of the tries is the last)
    int targetAsked = 0, targetUsed = 0; // Target Quads as asked and as used (higher when a very low target did not make a clean layout)
    QRemeshMethod method = QRemeshMethod::V2;
    size_t fallbackPieces = 0;   // V2: pieces it couldn't do well, remeshed with the legacy method
    size_t tornKept = 0; // pieces handed over with a flaw the status line names: loose pieces (a small Target, or a few specks in
                         // a whole result) or a new hole that could not be capped at a small Target
    size_t keptFar = 0; // ... pieces where one spot of the sculpt lies far from the result while the rest is close: a thin tip or strand was lost
    size_t keptNick = 0; // open edges of a notch the result has in the model's own open rim (handed over, named)
    size_t keptLoose = 0, keptOpen = 0; // ... their loose pieces and open edges the model does not have
    size_t countedPieces = 0; // pieces of kQRemeshCountedFrom quads and more: their result gets the full count and may be refused
    size_t badPieces = 0, badLoose = 0, badOpen = 0; // pieces both methods tore (the remesh is refused), their loose pieces and stray open edges
    size_t tornPieces = 0;       // V2: pieces whose result was torn (loose pieces, holes, mostly poles), so the legacy method ran
    size_t singularities = 0;    // V2: cross-field singularities (poles the layout needs)
    size_t fusedPieces = 0;      // Fuse Overlapping Pieces: pieces fused into one surface first (0: none overlapped)
    size_t holesClosed = 0;      // a closed model came out with this many open edges: they were capped (the result is closed again)
    bool legacyForHoles = false; // ... or Quad Remesh 2 left holes it could not cap and the Legacy method's closed result was used
    size_t newHolesClosed = 0;   // an open model: open edges of holes the remesh made (not the model's own openings), capped
    QuadQuality quality;         // with measureQuality
    bool lowMemory = false; // the Legacy method's graph was cut short because little memory was free
};

// Fraction 0..1 of the whole job; return false to cancel. Called from the thread running qremesh.
using QRemeshProgress = std::function<bool(float fraction)>;

// Retopologises `source` (its evaluated positions: sculpt layers are baked; hidden parts are remeshed too)
// into `out`: all quads (as triangle pairs, Mesh::quadPartners), mask and vertex paint interpolated from the
// sculpt, face groups with Follow Face Groups. False with `error` set on failure or cancel.
bool qremesh(const Mesh& source, const QRemeshOptions& options, Mesh& out, std::string& error,
             const QRemeshProgress& progress = {}, QRemeshStats* stats = nullptr);

// The promise that a closed model comes out closed: caps the holes a remesh left in `out` (fixHoles, plain caps: the quads' own
// layout is kept) and returns how many open edges it had. 0: it was closed already, nothing was done. qremesh calls it on a result
// whose source had none; the Legacy method is tried when Quad Remesh 2's result cannot be closed, and a result that stays open is
// an error ("never ship a hole").
size_t closeRemeshHoles(Mesh& out);
// The same promise for a model with openings of its own (a head open at the neck, a shell, a kitbash with one open piece): the result
// keeps those and nothing else. A hole of `out` whose rim runs along none of `source`'s open edges (most of its points more than a
// few of its own edges from them) is one the remesh made: newRemeshHoleEdges counts their open edges, closeNewRemeshHoles caps them
// (plain caps, as above) and returns that count (0: none, nothing done). rand_gogh, 0.16.19: a 2.8M-triangle sculpt with one open
// piece came out of Quad Remesh with a big hole down the front, which the closed-model check above never looked at.
size_t newRemeshHoleEdges(const Mesh& source, const Mesh& out);
// Open edges of the result that lie on the model's own opening but stray from it by more than three of the rim's edges: a
// notch the remesh cut into that rim (no hole of its own, so nothing to cap). All edges of a second rim along the same
// opening count too: a thin gap in the outer row of quads.
size_t nickedRimEdges(const Mesh& source, const Mesh& out);
size_t closeNewRemeshHoles(const Mesh& source, Mesh& out);
// qremesh's refusal to hand back a hole in a closed model: its error text starts so. The plain message names no panel; each caller
// adds its own advice (Tool > Remesh: Fill Holes First / Target Quads; Generate: Resolution; Make sculptable: Detail).
inline bool qremeshLeftHoles(const std::string& error) { return error.rfind("Quad Remesh left ", 0) == 0; }

// Edge-manifold check used by the tests and the status line: faces as exported (quads counted once).
struct TopologyReport {
    size_t faces = 0, quads = 0, triangles = 0;
    size_t boundaryEdges = 0;     // edges with one face
    size_t nonManifoldEdges = 0;  // edges with more than two faces, or two faces wound the same way
    size_t nonManifoldVertices = 0; // vertices whose faces form more than one fan
    bool manifold() const { return nonManifoldEdges == 0 && nonManifoldVertices == 0; }
    float quadFraction() const { return faces ? float(quads) / float(faces) : 0.0f; }
};
TopologyReport topologyReport(const Mesh& mesh);

// Puts a qremesh result into the active Part as one undo step. keepOriginal: first a hidden copy of the
// Part as it was goes right below it ("<name> Original"), ready to ProjectAll the detail back from.
// Returns the status message.
std::string applyQRemesh(Document& doc, Mesh result, bool keepOriginal, const QRemeshStats& stats);
// The quality report as text for the status line ("" when empty).
std::string qualitySummary(const QuadQuality& quality);


// The qremesh command in three steps, so a host can run the middle one on a worker (the app does, for the console, scripts
// and AI tools: a 600k-triangle Part takes minutes and the window must stay alive, with progress and Cancel).
// plan: reads the arguments and copies the Part (call it on the thread that owns the Document); run: the heavy work on the
// copy, touching no Document and never throwing (a failure is `error`, the Part untouched); finish: applies the result as
// one undo step and returns the status message.
// Deletes the triangles that repeat another's three points (either winding) from the working copy `mesh`; the note for the status
// line ("" when there were none). Quad Remesh does it first (never with Keep Masked: the kept triangles are numbered).
std::string dropDuplicateTrianglesFirst(Mesh& mesh);
// Closes the cracks of a Part that looks closed (an unwelded seam, T-junctions, a hairline gap; core/MeshCheck.h closeSeamsFirst) on
// the working copy, always, with or without Fill Holes First: left apart, the two sides are remeshed as open pieces and the result
// has a gap along the crack. Same rules as the above (never with Keep Masked); the note for the status line.
std::string weldSeamsFirst(Mesh& mesh);

struct QRemeshCommandPlan {
    Mesh source;                 // the Part as it was asked (Fill Holes First closes it in place during run)
    QRemeshOptions options;
    std::vector<uint8_t> keep;   // Keep Masked: triangles that stay as they are
    bool keeping = false, fillHoles = false, keepOriginal = false, keepTexture = true;
};
struct QRemeshCommandResult {
    Mesh out;
    QRemeshStats stats;
    std::string notes; // holes, texture, UVs and Keep Masked, for the status line
};
bool planQRemeshCommand(const Document& doc, const Args& args, QRemeshCommandPlan& plan, std::string& error);
bool runQRemeshCommand(QRemeshCommandPlan& plan, QRemeshCommandResult& result, std::string& error, const QRemeshProgress& progress = {});
CommandResult finishQRemeshCommand(Document& doc, const QRemeshCommandPlan& plan, QRemeshCommandResult&& result);

// qremesh (core/RetopoCommands.cpp) and project_all (core/Projection.h).
void registerRetopoCommands(CommandRegistry& registry);

} // namespace sf
