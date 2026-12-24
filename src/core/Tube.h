// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Tube: draw clay tubes freely in 3D space, like a 3D pen. A stroke becomes a smooth curve (centripetal
// Catmull-Rom through control points, each with its own radius) and a tube is swept along it: rings placed
// adaptively (closer where the curve bends), oriented by rotation-minimizing frames (double reflection), so the
// tube never twists. The cross-section is round, square (sharp or rounded corners), triangular, a star or a flat ribbon, turned and tapered as asked;
// the ends are round or flat. Rope and Braid are strands (three by default) round the curve (a rope of one strand is a spring; a braid's round strands twist over and under each other), Sleeve is hollow with open ends; Twist
// and Spin turn the cross-section along the length. A Curve Part is the same data swept as a thin wire (only the guide
// line): Resample sets its point count exactly, Fit makes a smooth curve of few points from it, Curve from edges makes
// one from selected edges of a model, and Tube from curve makes it a tube. A curve is smooth through its points,
// or `straight` (a polyline: straight spans, sharp corners); the toggle keeps the points, so a polyline drawn point by
// point becomes a smooth curve and back. A point can also be Sharp on its own (TubePoint::sharp, the tube_corner command): the
// curve is smooth up to it and leaves it in a new direction, and the tube is mitred there (no pinch, no twist). A Tube Part keeps its curve in Mesh::tube and its triangles are
// made from it, so the points can be moved and resized until Bake makes it a plain, sculptable mesh. Merged into
// the active Part instead, the tube is swept with even edge lengths (rings with as many sides as their size
// needs), which suits dynamic topology. Subtract carves the tube out of the active Part instead; Cut with tube keeps it a Tube Part
// that is a Boolean Subtract cutter of another Part, so editing its points edits the cut. Every change is one undo step.
#pragma once

#include "core/Json.h"
#include "core/Mesh.h"
#include "core/RepeatLink.h"

#include <string>
#include <vector>

namespace sf {

class CommandRegistry;
struct Document;
struct CommandResult;

constexpr size_t kTubeMaxPoints = 2000;      // control points per tube
constexpr size_t kTubeStrokePoints = 500;    // a drawn stroke is simplified to at most this many
constexpr size_t kTubeMaxTriangles = 2000000; // one tube's sweep: longer edges are used when it would make more
constexpr int kTubeMaxStrands = 8;           // rope / braid strands
constexpr int kTubeMaxStarPoints = 12;       // a star profile's points
constexpr uint32_t kTubeBodyGroup = 1;       // face groups: the body, the start cap, the end cap
constexpr uint32_t kTubeStartCapGroup = 2;   // (the mirror copy adds 3)
constexpr uint32_t kTubeEndCapGroup = 3;

// Empty when `shape` can be swept: 1 to kTubeMaxPoints points, finite, radii above 0, edge >= 0.
std::string tubeValidate(const TubeShape& shape);

// The edge length a tube is swept with: shape.edge, or 2*pi times the average radius over 16.
float tubeEdgeLength(const TubeShape& shape);

// A drawn stroke (dense pen samples with pressure-scaled radii) as control points: samples closer than a fraction
// of their radius are dropped, `smoothing` (0..1) relaxes positions and radii (the ends stay), and the result is
// resampled along its length to at most `maxPoints`. A stroke shorter than its radius becomes one point (a ball).
// `spacing`: how far apart the control points are, in radii (kTubeSpacingMin..Max).
constexpr float kTubeSpacingMin = 0.5f, kTubeSpacingMax = 8.0f;
std::vector<TubePoint> tubeFromStroke(const std::vector<TubePoint>& samples, float smoothing,
                                      size_t maxPoints = kTubeStrokePoints, float spacing = 1.25f);
// Fewer control points: takes out, one at a time, the interior point whose removal changes the curve least (its
// distance from its neighbours' chord plus its radius change, in its radius) until `keep` (0..1) of them are left
// (at least 2), or earlier when the next would change it by more than `tolerance` radii (0 = no limit).
std::vector<TubePoint> tubeSimplify(const std::vector<TubePoint>& points, float keep, float tolerance = 0.0f);

// The Bezier handles point `i` of the smooth curve through `points` has, as offsets from it: the dragged ones, else the
// curve's own (the span to the next point is the cubic with control points p + out and q + q's in). Zero past an open
// curve's ends. False when `i` is no point.
bool tubeHandles(const std::vector<TubePoint>& points, int i, glm::vec3& in, glm::vec3& out);
// Drags one handle of point `i` to the offset `to` (`outSide`: the handle towards the next point). The point's handles
// become its own; the opposite one turns to stay in line (keeping its length) unless the point is Sharp. A closed
// curve's join is one point in two places (the first and the last): both follow. False when `i` has no such handle.
bool tubeSetHandle(std::vector<TubePoint>& points, int i, bool outSide, const glm::vec3& to);
// Gives the points `indices` the curve's own tangents again (both places of a closed curve's join).
void tubeAutoHandles(std::vector<TubePoint>& points, const std::vector<int>& indices);

// Exactly `count` (2..kTubeMaxPoints) points evenly spaced along the curve through `points` (smooth, or `straight`
// spans), radii blended between them; the first and last stay as they were. Empty for fewer than two distinct points.
// A smooth curve keeps its shape: when the points' own tangents would stray from it by more than kTubeResampleDrift of its
// length (or it had dragged handles), the new points get handles along the old curve.
constexpr float kTubeResampleDrift = 0.002f;
std::vector<TubePoint> tubeResample(const std::vector<TubePoint>& points, size_t count, bool straight = false);

// Fit: the fewest of `points` whose smooth curve stays within `tolerance` (scene units) of the line through all of
// them now (straight spans when `straight`, else the smooth curve): the ends are kept (and a closed curve's point
// halfway round), then the point farthest from the fitted curve is added back until none is farther than that.
// A polyline of many points (from edges, or drawn point by point) becomes a smooth curve that is easy to edit.
std::vector<TubePoint> tubeFit(const std::vector<TubePoint>& points, bool straight, float tolerance);
// A curve made from the selected edges of the active Part (Tool > Geometry > Edges): one Curve Part per line of
// edges (edgeChains: a closed loop ends where it starts and its curve is smooth through the join), its points the
// edges' vertices, `radius` each (<= 0: half their average length). One line: its curve is made active (undo removes
// it, as a drawn curve). Several: all one undo step in the active Part's history, which stays active. At most
// kCurveFromEdgesMax lines.
constexpr size_t kCurveFromEdgesMax = 64;
CommandResult curveFromEdges(Document& doc, float radius, bool straight, const std::string& name = "Curve");
// How a braid's round strands lie for a tube of `radius` (its outer reach) with `count` (2..kTubeMaxStrands) strands and Spread
// `spread` (0..1): each strand has radius `radius`, its centre line winds round the tube's centre line at distance `orbit`,
// one full turn per `pitch` of length. Spread 0: neighbours touch (a tight rope); 1: they are well apart, the turns long.
struct BraidLayout {
    float radius = 0.0f, orbit = 0.0f, pitch = 0.0f;
};
BraidLayout braidLayout(int count, float spread, float radius); // braids saved before the plait (TubeShape::plait off)

// A Braid tube's plait: a flat band in which every strand zigzags from edge to edge and passes over and under the others in
// turn. `orbit` is half the band's width between the outer strands' centres, a strand rises `plaitLift` radii over or under
// the middle, and one `pitch` of length takes it across and back. Spread moves the strands apart; their radius stays.
constexpr int kTubeMaxPlaitStrands = 3; // a woven braid: two or three (more showed gaps between the strands)
float plaitLift(int count);
float plaitWide(int count); // how much wider than thick a strand is (flat strands close a three-strand plait)
BraidLayout plaitLayout(int count, float spread, float radius);
// Where a strand is at phase `phase` (radians, 2 pi a pitch; strand k of n is 2 pi k / n ahead): x across the band, y over
// (+) or under (-) it, both -1..1.
glm::vec2 plaitPoint(int count, float phase);

// "round", "square", "triangle", "ribbon", "rope", "braid", "sleeve", "star".
const char* tubeProfileName(TubeShape::Profile p);
bool parseTubeProfile(const std::string& name, TubeShape::Profile& out);

// A point of the swept centre line: position, radius and unit tangent.
struct TubeSample {
    glm::vec3 position{0.0f};
    float radius = 0.0f;
    glm::vec3 tangent{0.0f, 0.0f, 1.0f};
    // A sharp point's ring is the mitre of the two spans: its tangent is the bisector and the ring is stretched by `miter`
    // (1 / cos of half the turn) along `miterDir` (the unit direction in its plane that the turn bends towards); 1: none.
    float miter = 1.0f;
    glm::vec3 miterDir{0.0f};
};
// The centre line rings are placed on: at most `edge` apart along it and closer where it turns (about 10 degrees
// between rings), from the first point to the last. A `straight` shape's spans are straight lines (a ring sits on
// each corner).
std::vector<TubeSample> tubeCenterline(const TubeShape& shape, float edge);

// The ring orientation along `line`: a unit normal per sample, at right angles to its tangent, carried along without
// twisting (rotation-minimizing frames). The first normal is `up` at right angles to the tangent (0: any).
std::vector<glm::vec3> tubeFrames(const std::vector<TubeSample>& line, const glm::vec3& up = glm::vec3(0.0f));

// Twist, Spin and Spread for the whole tube, its two ends or each point: the values move over so the tube keeps its look.
void tubeSetAlong(TubeShape& shape, TubeShape::Along along);

// The tube as a plain mesh (no Mesh::tube): watertight, face groups as above. `uniform`: every edge near the edge
// length (triangles; rings get as many sides as their radius needs) for dynamic topology; else rings with the
// same number of sides, in quads. `edge` <= 0: tubeEdgeLength(shape). Empty when the shape is invalid.
Mesh tubeSweep(const TubeShape& shape, bool uniform = false, float edge = 0.0f, size_t budget = kTubeMaxTriangles);
// Low-poly quads: the tube as `rings` bands of `segments` quads (rings x segments quads in all, every face a quad), the rings
// evenly spaced by length with the cross-section, Turn, Twist and taper of the shape, one Face group per band (1..rings; a
// mirror copy continues after them). Ends open (a closed loop wraps round: a torus), so it is manifold apart from the two end
// loops, and it moves and sculpts with the gizmo like any mesh. Empty for an invalid shape or a curve.
constexpr int kTubeQuadRingsMin = 1, kTubeQuadRingsMax = 256, kTubeQuadSegmentsMin = 3, kTubeQuadSegmentsMax = 64;
Mesh tubeBakeQuads(const TubeShape& shape, int rings, int segments);
// The mesh a Tube Part shows: tubeSweep in quads, carrying `shape` in Mesh::tube. `maxTriangles` > 0: a coarser
// sweep when the full one would have more (the live preview while a point is dragged: 60 fps on the floor tier).
Mesh tubeMesh(const TubeShape& shape, size_t maxTriangles = 0);
constexpr size_t kTubePreviewTriangles = 60000;
// The shape mirrored across x = 0 (the mirror copy symmetry X sweeps; `up` mirrored and `roll` negated, so the
// copy's cross-section is the exact mirror image).
TubeShape tubeMirrored(const TubeShape& shape);

// Adds a tube to the scene as one undo step: a new Tube Part (not made active; undo removes it), or with `merge`
// swept with even edges (near the active Part's own edge length) into the active Part. `edited` is the Part that
// holds it now. `select`: the new Part is made active and the step goes in its own history (undo takes it away and
// goes back to the Part before it), for a curve built point by point.
CommandResult tubeAdd(Document& doc, const TubeShape& shape, bool merge, const std::string& name = "Tube",
                      int* edited = nullptr, bool select = false);
// Subtract: the tube is carved out of the active Part (the boolean of core/MeshBoolean.h: the Part minus the swept tube), so
// a stroke over a surface cuts a groove as deep as the tube's radius, and one that runs through cuts a channel. The tube is
// swept with even edges near the Part's own, in the Part's space (its place in the scene is allowed for), and the faces the
// cut leaves get a face group of their own. One undo step; the result is a plain mesh (a Tube Part's own tube is baked).
// Exact only (no voxel remesh): `error` / the message say when it can't (a curve, subdivision levels, a micro level or sculpt
// layers on the Part, a Part that isn't closed, a stroke that crosses itself, or an empty result), and the Part is left as it was. The Part's mask, hidden faces and creases don't carry over (a boolean makes a plain mesh).
// Subtract runs the exact boolean over every triangle of the Part, on the main thread at release (a quad sphere on the PC:
// 100k triangles 27 ms, 250k 160 ms, 480k 360 ms, 1M 0.8 s, 5M 7 s and 2.2 GB), so a Part above kTubeSubtractMaxTriangles is
// refused (with the reason: a floor laptop is slower than the PC, and a release stays well under a second). The live preview
// runs on another thread, one cut at a time (18 ms at 100k, 160 ms at 250k), so above kTubeCarvePreviewTriangles the pen's
// trail shows and the cut lands on release (the nightly tube bench in tests/test_tube.cpp has the numbers).
constexpr size_t kTubeSubtractMaxTriangles = 600000;
constexpr size_t kTubeCarvePreviewTriangles = 100000;
bool tubeCarveMesh(const Mesh& target, const glm::mat4& placement, const TubeShape& shape, Mesh& out, std::string& error);
CommandResult tubeSubtract(Document& doc, const TubeShape& shape, int* edited = nullptr);
// Cut with tube: the active Tube Part becomes a Boolean Subtract cutter (core/PartBoolean.h) of the Part `target` (-1: the shown Part the tube reaches most). The target takes part as the base (Add) unless it already has a Boolean, the
// tube goes right below it in the list, and from then on the view shows the target with the tube carved out, following every edit of
// the tube's points, radii, profile or place (the tube stays a Tube Part; Make Boolean Mesh keeps the result). Not an undo step
// (a Part's Boolean isn't one). Refused for a curve and a tube that isn't closed.
CommandResult tubeCut(Document& doc, int target = -1);
// True when `mesh` is still the tube its Mesh::tube sweeps (not moved, sculpted or otherwise changed since): a
// tube is only re-swept from its points then, so nothing done to it afterwards is lost silently.
bool tubeMatchesMesh(const Mesh& mesh);
// Replaces the active Tube Part's curve (one undo step labelled `label`).
CommandResult tubeEdit(Document& doc, TubeShape shape, const std::string& label);

// The closest point to `p` (in the active Part's space) on the visible surface of the other Parts, with the surface
// normal there; false when there is none within `maxDistance` (<= 0: any distance).
bool tubeClosestSurface(Document& doc, const glm::vec3& p, float maxDistance, glm::vec3& out, glm::vec3& normal);
// Puts the points `indices` (empty: all) of the active Tube or Curve Part on the nearest other surface, `sink` radii
// below it (0: on it, as a curve lies; 0.5: half sunk, as a drawn tube lies). One undo step. `moved`: how many moved.
CommandResult tubeSnapPoints(Document& doc, const std::vector<int>& indices, float sink, int* moved = nullptr);

// The closest point to `world` on the visible surface of the Parts but those in `skip` (indices), in the scene, with the
// surface normal there; false when there is none within `maxDistance` (<= 0: any distance). tubeClosestSurface is this for
// the active Part's point, skipping the active Part. `boxes`: every Part's bounds (by index), when many points are looked up
// on a big Part (its bounds take a pass over every vertex).
bool surfaceClosestWorld(const Document& doc, const glm::vec3& world, float maxDistance, const std::vector<int>& skip, glm::vec3& atWorld, glm::vec3& normalWorld,
                         const std::vector<AABB>* boxes = nullptr);

// Repeats the Part `source` along the active Tube or Curve Part's curve as a new Part (one undo step): its longest side
// lies along the curve, each copy turned `spec.turn` degrees more than the one before about the curve (90: chain links).
// `spacing`: how far apart the copies' centres are, in lengths of the piece (1: end to end, 0.8: overlapping like
// chain links); adjusted a little so the copies fill the whole curve. `scale`: the size of the copies, `endScale` the size
// at the end of the curve (a taper), `followRadius` sizes them with the curve's point radii too; `twist` turns them in over
// the whole curve; `surface` (0..1) leans the piece's thinnest side towards the surface normal under each copy, so stitches
// lie flat and rivets stand up (the Part's own place and curve tangent keep the rest). `live`: the new Part keeps a link
// (Part::repeat) and tubeRepeatRefresh lays it again whenever the curve, the piece or the surface changes.
constexpr float kRepeatSpacingMin = 0.1f, kRepeatSpacingMax = 4.0f;
constexpr size_t kRepeatMaxCopies = 5000, kRepeatMaxTriangles = 4000000;
CommandResult tubeRepeat(Document& doc, int source, const RepeatSpec& spec, bool live, int* made = nullptr);
CommandResult tubeRepeat(Document& doc, int source, float spacing, float turn, float scale, int* made = nullptr);
// Lays again every Part whose link's inputs changed since it was laid (cheap when none did: a hash of the curve, the piece and
// the settings). A Part sculpted or edited since loses its link (`message` says so). Not an undo step: the copies are
// derived from the curve (undo the curve and they follow). Returns how many were laid.
int tubeRepeatRefresh(Document& doc, std::string* message = nullptr);
// New settings for the Repeat Part `part` (an index), laid again at once; Stop ends the link and keeps the copies.
CommandResult tubeRepeatSet(Document& doc, int part, const RepeatSpec& spec);
CommandResult tubeRepeatStop(Document& doc, int part);

// "x,y,z,radius" per point, a flat array, plus the options; FromJson gives an empty shape for a bad one.
Json tubeToJson(const TubeShape& shape);
TubeShape tubeFromJson(const Json& json);
// Parses "x,y,z[,radius] x,y,z[,radius] ..." (points separated by spaces, ';' or '|'); points without a radius get
// `radius`.
bool parseTubePoints(const std::string& text, float radius, std::vector<TubePoint>& out, std::string& error);

// tube_new (curve=true: a Curve Part), tube_list, tube_set_point, tube_insert_point, tube_add_point, tube_delete_point,
// tube_set (straight=true: a polyline), tube_corner (points sharp or smooth), tube_snap_points, tube_simplify, tube_resample, tube_fit, tube_from_curve, tube_bake (low_poly: quads), tube_cut,
// tube_repeat, tube_repeat_set, tube_repeat_stop, curve_from_edges.
void registerTubeCommands(CommandRegistry& registry);

} // namespace sf
