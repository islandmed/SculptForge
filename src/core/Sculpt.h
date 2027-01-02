// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/AutoMask.h"
#include "core/BVH.h"
#include "core/BrushRecipe.h"
#include "core/Cloth.h"
#include "core/Dyntopo.h"
#include "core/GrabField.h"
#include "core/IndexBits.h"
#include "core/Kelvinlet.h"
#include "core/MicroHistory.h"
#include "core/Mesh.h"
#include "core/PaintLayer.h"
#include "core/Stencil.h"
#include "core/Symmetry.h"
#include "core/Undo.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <limits>
#include <functional>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

namespace sf {

struct CardRun;
struct BrushAlpha;
struct VectorDisplacement;

enum class BrushType {
    Standard, Clay, Smooth, Move, Inflate, Crease, Flatten, Pinch,
    SharpCrease, // sharp V-crease with the sides pinched toward the stroke
    ClayBlock, // square-ish, flat-topped clay
    Tendril,     // pulls the region along the stroke (strokeDelta), tapering
    Trim,        // Plane Trim: a plane cuts away everything above it
    Layer,       // raises to one fixed height per stroke (overlaps never stack)
    Nudge,       // slides the surface sideways along the stroke
    Vdm,         // vector displacement: stamps DabParams::vdm (a horn, an ear...) with overhangs (core/Vdm.h)
    // Kelvinlet brushes (core/Kelvinlet.h): physically based elastic deformation.
    KelvinGrab,  // elastic move: drags the surface like clay, bulging with Squash (Poisson's ratio)
    KelvinTwist, // turns the surface around the view axis, fading smoothly
    KelvinScale, // pinches (or swells) the surface toward the centre
    KelvinSnake, // multi-scale elastic Tendril: pulls tapering horns out along the stroke
    DetailClone, // stamps the VDM brush's map along the stroke, each stamp turned to follow it (Kelvinlet.cpp)
    Morph,       // pulls the surface toward the Part's morph target, a selection set's shape (core/SelectionSets.h)
    Cloth,       // simulates the surface under the stroke as fabric: drags fold, gravity drapes (core/Cloth.h)
    SmoothPeaks, // Smooth that only lowers the points above the local average along their normal; hollows stay
    Count
};

// The brushes Kelvinlet.cpp implements (Sculptor::dab hands them over).
inline bool isKelvinletBrush(BrushType t) {
    return t == BrushType::KelvinGrab || t == BrushType::KelvinTwist || t == BrushType::KelvinScale ||
           t == BrushType::KelvinSnake || t == BrushType::DetailClone;
}

// The brushes that pile up under repeated dabs, so Accumulate means something: they add, cut or pull to a plane. (The grabs, Smooth, Nudge,
// Tendril and Morph follow the stroke or settle by themselves, Layer already stops at one height: the switch is hidden there.)
// (Clay Block's flat slab is not one: capping its pull vertex by vertex crumples the slab, 40 faces turned over in the invariant test.)
inline bool brushAccumulates(BrushType t) {
    return t == BrushType::Standard || t == BrushType::Clay || t == BrushType::Inflate ||
           t == BrushType::Crease || t == BrushType::Pinch || t == BrushType::SharpCrease;
}

// The brush's stored name: the key projects, brush files, hotkeys ("brush.sharpcrease") and scripts (stroke
// brush=SharpCrease) use. brushFromName also reads the names older versions wrote (core/LegacyNames.h).
const char* brushName(BrushType type);
// The name the interface shows ("Sharp Crease" for SharpCrease).
const char* brushLabel(BrushType type);
// The brush a name means: its stored name or its label (any case, spaces ignored). False when none.
bool brushFromName(std::string_view name, BrushType& out);

struct DabParams {
    glm::vec3 center{0.0f};             // surface point under the cursor
    glm::vec3 viewDir{0.0f, 0.0f, -1.0f}; // camera ray direction (into the scene)
    float radius = 0.1f;                // world units
    float strength = 0.5f;              // 0..1
    float pressure = 1.0f;              // tablet pressure, 0..1
    bool invert = false;
    bool frontFacesOnly = false;
    glm::vec3 strokeDelta{0.0f}; // world-space movement since the previous dab (recipe, Tendril, Nudge, Sharp Crease)
    bool tendrilRefine = true;   // Tendril: look to the stretched triangles after this dab (Sculptor::refineTendril; the app's sub-steps of one
                                 // mouse event leave it to the last, so a flick costs one pass, not up to 64)
    const BrushAlpha* alpha = nullptr;   // stamp shaping the falloff (null/empty = round)
    glm::vec3 alphaUp{0.0f, 1.0f, 0.0f}; // world direction of the alpha's top edge (screen up, or rotated)
    float focal = 0.0f;                  // classic Falloff, -1..1 (brushFalloff; alphaFalloff with an alpha)
    float alphaWidth = 1.0f;             // 0.1..1: the alpha's width across (Roll > Width: a pressed pen's narrower strip); its length stays whole
    const VectorDisplacement* vdm = nullptr; // the Vdm brush's map (null = the built-in Horn); top edge = alphaUp
    // Accumulate (the brush's own switch, on = how every brush worked): off, a stroke that crosses itself or turns back does not pile
    // up where it passes twice: within one stroke a vertex moves at most as far from where the stroke found it as the strongest
    // single dab moved it (Sculptor::capToSingleDab). Only the brushes that build on the surface (brushAccumulates).
    bool accumulate = true;
    // Smooth: keep the volume (#40). A Taubin step, one shrink then one inflate, removes bumps as the plain
    // (Laplacian) smooth does without shrinking the form. Not on micro levels (they smooth plainly).
    bool keepVolume = false;
    // Smooth: face group borders only (#81, clothing edges). Only vertices on a border between face groups move,
    // each toward its two neighbours along the border and kept on the surface's tangent plane, so a jagged border
    // straightens into a clean line while the rest stays put. Junctions of three or more groups hold still.
    bool groupBorders = false;
    // Falloff options (#55, Blender's proportional editing): `connectedOnly` keeps the dab to the surface joined
    // to the point under the cursor (the other leg, the next finger stay put); `viewFalloff` measures the falloff
    // on screen, so the brush reaches through the model along the view as a cylinder.
    bool connectedOnly = false;
    bool viewFalloff = false;
    // Surface distance (Move and Elastic Grab): the falloff is measured along the surface from the point grabbed, not
    // through space, so a lip under the click does not carry the other lip that lies inside the radius (a member's ask;
    // Contact facing leaves shallow folds such as the lips alone, by its design).
    bool surfaceDistance = false;
    // Visible surface only: a vertex moves only if nothing in the model lies between it and the viewer along the view (a ray
    // from the vertex towards the camera, keepVisibleSurface), so a stroke across an eye or the mouth does not reach the
    // hidden surface inside the opening. Front faces only cannot: the inside of an eye socket faces the viewer too.
    bool visibleOnly = false;
    const std::atomic<bool>* stop = nullptr; // (a press whose set is worked out off the main thread: true, nobody wants it any more; what is kept is then anything)
    // The camera's eye (perspective: `hasEye`): Visible surface only casts each vertex's ray to it, not along the one `viewDir` (a vertex
    // at the side of a big brush looks along a ray several degrees off it, enough to see into an eye socket that the parallel ray misses).
    glm::vec3 eye{0.0f};
    bool hasEye = false;
    // Contact facing: the surface under the cursor decides what moves. The falloff is measured along the surface (the
    // Connected only flood's edge paths, Sculptor::keepFacing), so what the brush reaches only round a fold (the far wall
    // of a narrow slot) stays put while the rim under the cursor follows smoothly; and each vertex's weight fades with the
    // angle between its normal and the contact normal (the averaged normal right under the cursor): full up to half of
    // `facingAngle` (degrees), none from `facingAngle` on (the back of a thin part). Not on Move (it grabs what it reaches).
    bool contactFacing = false;
    float facingAngle = 180.0f;
    // A stamp (Drag Stamp, Slide Stamp: one big dab per drag step) with an alpha also takes the visible surface under
    // its footprint on the view plane, which a surface curving away puts outside the dab's sphere (#174). Not on the
    // many-dab alpha brushes (Dots, Spray), which keep the sphere: a dab there is per-frame hot.
    bool stampFootprint = false;
    // The Paint brush's blend mode (paintDab, TexturePainter::dab): how the colour mixes with what is already there, by the
    // layers' maths (core/PaintLayer.h). Erase is not here: it is `invert`.
    BlendMode paintBlend = BlendMode::Normal;
    // The direction of the ray that picked `center` (zero: viewDir), so a fused batch (Sculptor::beginBatch) can
    // find where that ray meets the surface the batch's earlier dabs left.
    glm::vec3 pickDir{0.0f};
    glm::vec3 pickNormal{0.0f}; // the surface's normal there (zero: unknown)
    // The Stencil (#155, core/Stencil.h): each vertex also takes the image at the place it shows on screen.
    StencilView stencil;
    // Screen pixels per world unit at the centre as the dab was placed (0: unknown, scripts). Adaptive Detail tiles
    // (core/MicroTiles.h) cap how fine a dab may store with it; a Forge Ink dab record keeps it (MicroDab::pxPerUnit)
    // so that choice replays the same.
    float pxPerUnit = 0.0f;
    // The brush's auto-masking (core/AutoMask.h; null: none). Each vertex's weight multiplies its falloff, as Contact
    // facing's does; the sculpt and recipe brushes and Move take it (not micro levels). The caller keeps it alive.
    const AutoMask* autoMask = nullptr;
};

// Local symmetry's centre for a Part: the middle of its bounding box (in parallel).
glm::vec3 symmetryPivot(const Mesh& mesh);
// A dab's parameters for one copy: its centre, view direction, stroke delta and alpha orientation moved by it.
inline DabParams transformed(const DabParams& p, const SymCopy& c) {
    DabParams o = p;
    o.center = c.point(p.center);
    o.viewDir = c.dir(p.viewDir);
    o.eye = c.point(p.eye);
    o.strokeDelta = c.dir(p.strokeDelta);
    o.alphaUp = c.dir(p.alphaUp);
    o.pickDir = c.dir(p.pickDir);
    o.pickNormal = c.dir(p.pickNormal);
    o.stencil.copy = c; // (the mirror takes the stencil at its mirror image's place: the pattern mirrors)
    return o;
}

// --- Shared brush helpers (every brush, including future paint/mask brushes, goes through these) ---

// Strength multiplier for vertex `v`: 0 if every triangle around it is
// hidden, otherwise 1 - mask. Applied centrally by Sculptor::displace, so
// all displacement brushes respect mask and visibility. Paint brushes should
// scale by it too; brushes that edit the mask itself must not.
inline float vertexInfluence(const Mesh& mesh, uint32_t v) {
    if (mesh.hasHidden() && mesh.vertexHidden(v)) return 0.0f;
    return 1.0f - mesh.maskAt(v);
}
// Vertices within `radius` of `center` that a brush may touch (fully hidden ones excluded).
void brushVertices(const Mesh& mesh, const BVH& bvh, const glm::vec3& center, float radius, std::vector<uint32_t>& out);
// Distance from the dab centre for the falloff: in space, or (viewFalloff) across the view only.
inline float brushDistance(const glm::vec3& x, const glm::vec3& center, const glm::vec3& viewDir, bool viewFalloff) {
    const glm::vec3 o = x - center;
    if (!viewFalloff) return glm::length(o);
    const float l2 = glm::dot(viewDir, viewDir);
    return l2 > 1e-24f ? glm::length(o - viewDir * (glm::dot(o, viewDir) / l2)) : glm::length(o);
}
inline float brushDistance(const struct DabParams& p, const glm::vec3& x) {
    return brushDistance(x, p.center, p.viewDir, p.viewFalloff);
}
// Scratch for keepConnected (a stamp per vertex, so nothing is cleared between dabs).
struct ConnectedScratch {
    std::vector<uint32_t> stamp, queue;
    std::vector<float> dist; // (`surface`: per vertex, valid where stamped reached)
    std::vector<float> turn; // (keepWithinSurface with a bend: each reached vertex's turn)
    uint32_t epoch = 0;
};
// Connected only: keeps the vertices of `verts` (in increasing order) that the vertex of `verts` nearest `seed`
// reaches through edges between vertices of `verts`; the order stays. `surface` (Contact facing): also each kept
// vertex's distance from `seed` along the surface (the flood's edge paths, each vertex relaxed from the neighbours
// reached before it: an upper bound within a few percent of the geodesic on an even mesh), in the kept order.
// `facingHint` (Contact facing): the flood starts from the nearest vertex whose normal is within 60 degrees of it (else
// the nearest), so a cursor that is nearer a vertex of the far wall of a narrow gap (the surface lowered under it by the
// stroke's own cut) still floods from the wall it is on.
void keepConnected(const Mesh& mesh, const glm::vec3& seed, std::vector<uint32_t>& verts, ConnectedScratch& scratch,
                   std::vector<float>* surface = nullptr, const glm::vec3* facingHint = nullptr);
// Surface distance: keeps the vertices of `verts` whose distance from `seed` along the surface (edge paths between vertices
// of `verts`, Dijkstra, from the corners of the triangle `seed` lies on, each at its own distance from it) is within `limit`,
// and returns each one's `dist` (in the kept order: the larger of the path length over kSurfaceEdgeBias, which an edge-only
// path overshoots by at most that on an even mesh, and the straight distance). A sphere of radius `limit` holds every such
// path. `bend` > 0: the turn counts too. A vertex's turn is how far its facing has turned from the facing at `seed`
// beyond what a sphere of radius `bend` turns at that straight distance, less kSurfaceFold radians of slack; each edge of a
// path costs its length times 1 + kSurfaceTurnSlope times how far the turn at its ends has come (smoothly, over kSurfaceTurnSpan
// radians). Round a lip's rim onto the wall behind it the facing turns 90 to 180 degrees and the way along the wall counts
// several times its length: the wall falls out of reach over the length of the wall, not within the few edges of the rim (a
// charge for the rise of the turn, as it was, made a step in the weights as steep as the rim is short: a drag of 0.5 of the
// radius stretched the edges there 6 times at a radius of 0.3 and 18 times at 1.0, now about 4 at any radius). A sphere (or any
// curve no tighter than `bend`) costs nothing more. Each vertex's turn is its own (not the path's), so the cost is a sum and
// the distance stays as smooth as the surface, its slope at most 1 + kSurfaceTurnSlope.
// `seedNormal`: the surface's facing at `seed` (its triangle's corner normals, blended at the point), zero when there is none.
constexpr float kSurfaceEdgeBias = 1.155f;
constexpr float kSurfaceFold = 0.3f, kSurfaceTurnSlope = 4.0f, kSurfaceTurnSpan = 0.15f;
void keepWithinSurface(const Mesh& mesh, const glm::vec3& seed, float limit, std::vector<uint32_t>& verts, ConnectedScratch& scratch,
                       std::vector<float>& dist, float bend = 0.0f, glm::vec3* seedNormal = nullptr);
// Contact facing, right after keepConnected over `all` (its list before the call): stamps the vertices of `all` the
// flood didn't reach that lie on a piece closed within `all` (none of its vertices has an edge leaving it: an eyeball
// modelled on its own, inside the flood's sphere) with the returned value, which differs from `reached` (the flood's
// stamp, returned too). The others it left (a piece running out of the sphere, maybe joined round a deep fold) keep
// neither.
struct PieceStamps {
    uint32_t reached = 0, closed = 0;
};
PieceStamps markClosedPieces(const Mesh& mesh, std::span<const uint32_t> all, ConnectedScratch& scratch);
// The vertices a dab may touch with the falloff options: brushVertices, or the cylinder along `viewDir`
// (viewFalloff), then keepConnected from `center` (connectedOnly). `footprint` (an alpha stamp, #174): also the
// surface facing the viewer under the stamp's footprint on the view plane, which a surface curving away reaches
// further than `radius` in space (the sphere alone left gaps in a big stamp on a head).
void brushRegion(const Mesh& mesh, const BVH& bvh, const glm::vec3& center, const glm::vec3& viewDir, float radius,
                 bool connectedOnly, bool viewFalloff, std::vector<uint32_t>& out, ConnectedScratch& scratch,
                 bool footprint = false);
// Visible surface only (DabParams::visibleOnly): drops from `verts` every vertex another part of the mesh covers along the view: a
// ray from the vertex a hair (a few percent of `radius`) towards the camera (`p.eye`, else against `p.viewDir`) meets a triangle. What faces well away from the view
// goes without a ray. (The BVH is the one the last dab refit; hidden triangles don't cover.) One ray per candidate, in parallel:
// only with the option on.
void keepVisibleSurface(const Mesh& mesh, const BVH& bvh, const DabParams& p, float radius, std::vector<uint32_t>& verts);
extern std::atomic<size_t> visibleRaysCast, visibleRaysMet; // by the last call, and those of them that met a face (tests: the others were answered by the map or by the face that covered the point before)
struct VisibleCost { // the last call's two steps
    double mapMs = 0.0, raysMs = 0.0;
};
extern VisibleCost visibleCost;
extern size_t visibleMapFrom; // points from which it looks at a depth map first (the same set; tests compare the two)
// Whether a dab takes keepVisibleSurface's test: Visible surface only, or View falloff (a cylinder along the view) with Back faces
// ticked: there the cylinder would take the hidden surface behind the model (the chest under the chin from the top view). View
// falloff alone still reaches through on purpose.
bool dabKeepsVisibleOnly(const DabParams& p);
// keepVisibleSurface's test for one vertex `v` (unit `toward` = from it to the camera): false when it faces well away or a
// triangle covers it. `radius` sets the hair it lifts the ray by. Mesh normals must be current. Also the Mask shapes' (core/Masking.h).
bool visibleAlong(const Mesh& mesh, const BVH& bvh, uint32_t v, const glm::vec3& toward, float radius);
// The mesh's connected pieces: `id` gets each vertex's, numbered from 0 by their first vertex (~0u: no triangle uses it). Returns how many.
uint32_t connectedShells(const Mesh& mesh, std::vector<uint32_t>& id);
// The same, never changed once made: whoever holds it goes on reading it while the sculptor makes the next one, and nobody copies a list as long as the model.
struct Shells {
    std::vector<uint32_t> id;
    uint32_t count = 0;
};
std::shared_ptr<const Shells> shellsIn(const Mesh& mesh);
// Finding them a part at a time, between frames; in how many parts makes no difference to what is found. The mesh's triangles must stay what they were at the
// start: whoever goes on sees to that (Sculptor::shellsAhead).
class ShellSearch {
public:
    explicit ShellSearch(const Mesh& mesh);
    bool step(const Mesh& mesh, size_t items); // so many points or triangles more, on all threads. True: that was all
    Shells found; // once step() said so
private:
    enum class At { Start, Join, Roots, Room, Number, Done };
    uint32_t up(uint32_t v) const;
    uint32_t find(uint32_t v);
    void join(uint32_t a, uint32_t b);
    At at_ = At::Start;
    size_t next_ = 0; // of this stage
    std::unique_ptr<uint32_t[]> parent_;
    std::unique_ptr<uint8_t[]> used_;
    std::vector<std::vector<uint32_t>> roots_;
};
// Covered front (Sculpt.cpp dropCoveredFront; `shell`: each vertex's shell, Sculptor::shellsOf, when the mesh has several: then a covered
// vertex is dropped when the triangle in its way is of another shell, whatever the region's size; none: the region's pieces answer): drops from `verts` every vertex that faces the camera but lies under ANOTHER shell of the
// model (the inside of one sphere under the sphere crossing it), found by a ray towards the camera and the region's own pieces (a fold of
// the same surface stays). A sample of rays first: a one-shell model pays a few rays. Past kCoverMaxRegion vertices it does nothing. Returns
// how many it dropped. Sculptor::dab's plane and moves, the micro levels' triangles (dropCoveredTriangles) and the fused batches take it.
size_t dropCoveredFront(const Mesh& mesh, const BVH& bvh, const DabParams& p, float radius, std::vector<uint32_t>& verts,
                        const std::vector<uint32_t>* shell = nullptr);
// The same for base triangles (a micro level's dab): a triangle with two or more corners covered leaves `tris`.
size_t dropCoveredTriangles(const Mesh& mesh, const BVH& bvh, const glm::vec3& viewDir, float radius, std::vector<uint32_t>& tris);
// Along the normal (from the discussions: Move, Tendril, Elastic Tendril and Elastic Grab with Alt): the
// falloff-weighted average normal of the visible surface within `radius` of `center`, unit length (zero when
// there is no surface there).
glm::vec3 brushAreaNormal(const Mesh& mesh, const BVH& bvh, const glm::vec3& center, float radius, float focal = 0.0f);
// A Part's mean wall thickness (2 x volume / area) over its bounding-box diagonal: a few percent for a shell, a wing, an
// Extract; about a third for a head. Trim protects the wall behind its skin on a Part under kTrimThinPart (infinity: no triangles).
constexpr float kTrimThinPart = 0.08f;
float partThinness(const Mesh& mesh);
// Contact facing (DabParams::contactFacing): the contact normal, the falloff-weighted average normal of the region's
// vertices within a quarter of `radius` of `center` that face within kContactCone of `hint` (the picked triangle's normal,
// else against the view): it smooths the picked normal's noise, and neither the far wall of a narrow gap nor the rim a
// cursor near it reaches tilts it. `hint` when none does.
constexpr float kContactCone = 0.9f; // (cosine: 26 degrees)
glm::vec3 contactNormal(const Mesh& mesh, std::span<const uint32_t> verts, const glm::vec3& center, float radius,
                        const glm::vec3& hint);
// The hint contactNormal starts from: the picked normal, else against the view.
inline glm::vec3 contactHint(const DabParams& p) {
    return glm::dot(p.pickNormal, p.pickNormal) > 1e-12f ? p.pickNormal : -p.viewDir;
}
// The weight of a vertex with normal `n` against the contact normal: 1 up to half of `angleDeg`, 0 from it on, a
// smoothstep in the cosine between.
// Contact facing's cut by the depth of the fold (the far wall of a slot, down one wall, across the floor and up the other):
// the share of the falloff in space a vertex keeps from its `detour`, how much longer the way along the surface (the
// flood's edge paths, less an edge or two of their zigzag near the centre: `edge`) is than the straight line, in brush
// radii. Up to kDetourKeep radii all of it, none from kDetourCut on, a smoothstep between: a slot deeper than the brush
// (detours from about 3.2 radii) keeps its far wall, while an eyeball under its lids (joined to them round the lid's
// margin, detours up to about 2 radii on the starter head) moves with them, as without the option. One rule for every
// vertex, so the cut has no border of its own.
constexpr float kDetourKeep = 2.3f, kDetourCut = 3.1f;
// (the flood that measures it, past the brush: what it doesn't reach lies more than 2 (kDetourFlood - 1) radii round)
constexpr float kDetourFlood = 2.6f;
// The detour in brush radii (the way along the surface less the straight line and an edge or two of the flood's zigzag).
inline float detourRadii(float inSpace, float along, float edge, float radius) {
    return std::max(0.0f, along - inSpace - 2.0f * edge) / radius;
}
inline float detourShare(float detour) {
    const float t = std::clamp((detour - kDetourKeep) / (kDetourCut - kDetourKeep), 0.0f, 1.0f);
    return 1.0f - t * t * (3.0f - 2.0f * t);
}
// How much of the Facing angle's fade (facingWeight) a vertex takes, by its detour: none up to kGateKeep radii round (a
// lid's inner skin, just round its margin from the outer one: faded, the margin stretches into a bright sliver), all
// from kGateFull on (the back of a thin part, round its edge). With no detour known (a region past the flood's cap), all.
constexpr float kGateKeep = 0.75f, kGateFull = 1.5f;
inline float facingGate(float detour) {
    const float t = std::clamp((detour - kGateKeep) / (kGateFull - kGateKeep), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}
// A vertex's Contact facing weight from its facingWeight, its detour and the cosine of its normal against the contact
// normal. Past kGateKeep radii round, surface turned away from the contact (across or against it: the far wall of a slot
// less deep than kDetourKeep) is cut as well, all of it from 60 degrees on, none within 30: an eyeball under its lids
// faces as they do and moves with them.
inline float contactWeight(float facing, float detour, float cosine) {
    const float t = std::clamp((cosine - 0.5f) / 0.366f, 0.0f, 1.0f);
    const float turned = 1.0f - t * t * (3.0f - 2.0f * t);
    return (1.0f - (1.0f - facing) * facingGate(detour)) * (1.0f - turned * facingGate(detour)) * detourShare(detour);
}
inline float facingWeight(const glm::vec3& n, const glm::vec3& contact, float angleDeg) {
    const float a = glm::radians(std::clamp(angleDeg, 10.0f, 180.0f));
    const float lo = std::cos(a), hi = std::cos(0.5f * a);
    const float t = std::clamp((glm::dot(n, contact) - lo) / (hi - lo), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}
// The parameter s of the point point + s * dir (dir unit length) nearest the ray origin + t * rayDir: where a
// cursor ray says a grab sliding along the line should be. False when the line is within `minSine` (the sine of
// the angle between them) of parallel to the ray, so the cursor can't say where along it.
bool lineRayClosest(const glm::vec3& point, const glm::vec3& dir, const glm::vec3& origin, const glm::vec3& rayDir,
                    float& s, float minSine = 0.25f);
// How far one Clay / Clay Block dab pulls the surface up to its plane (#83), from the dab's strength (Intensity x
// pressure, 0..1): all the way from the default Intensity (50) up, less below it, so a light touch or a low
// Intensity builds gently instead of planing the surface flat as a full-strength dab would.
// Face group borders (#81): the neighbours of `v` across whose shared edge the face group changes, up to 3
// (`out`); the return value is how many there are (a count of 3 means a junction).
int groupBorderNeighbours(const Mesh& mesh, uint32_t v, uint32_t out[3]);
inline float clayPull(float s) { return s >= 0.5f ? 1.0f : 2.0f * std::max(s, 0.0f); }
// Smoothstep brush falloff: 1 at the centre, 0 at `radius`. `focal` is the classic Falloff (-1..1): below 0
// the full-strength centre widens (a harder, broader tip), above 0 it narrows to a softer point; 0 is the plain
// smoothstep, unchanged.
float brushFalloff(float dist, float radius, float focal = 0.0f);
// Where brushFalloff drops to one half, as a fraction of the radius (the brush cursor's inner ring).
float focalRingFraction(float focal);
// An alpha's stamp covers the square around the brush circle: its corners are radius x sqrt 2 out.
constexpr float kAlphaReach = 1.4143f;
// A recipe's surface pattern on a micro level (BrushRecipe::Pattern `pattern`, 0..1 times the tip) for copy `m` of a dab of
// `radius`: each copy reads it at its source dab's point. The live stroke and Forge Ink's replay (core/MicroHistory.h) both
// build it here, so a replay can't drift.
std::function<float(const glm::vec3&)> microPatternTexture(int pattern, float scale, float amount, float radius, const SymCopy& m);
// Falloff on an alpha brush (#60): the alpha is multiplied by this round falloff, which reaches
// the stamp's corners (radius x kAlphaReach). -1 is 1 everywhere (the alpha shows hard to its edges), 0 the
// smoothstep (soft, rounding a square alpha's corners), +1 a narrow soft point (the alpha mostly gone).
float alphaFalloff(float dist, float radius, float focal);

// Where brush time goes (core/Benchmark.h, Help > Performance): milliseconds summed over dabs since the
// counters were last zeroed. kernel = finding the vertices and moving / masking / painting them.
// A stroke curvature entry meaning "send the cavity term the GPU already has" (Renderer::prepareStrokeUpload): a
// scale-adaptive dab moves a vertex without walking its ring, and the exact term follows with the exact normals.
inline constexpr float kKeepCurvature = std::numeric_limits<float>::quiet_NaN();

struct SculptTimings {
    double kernelMs = 0.0, normalsMs = 0.0, bvhMs = 0.0;
    // Parts of kernelMs for a dab of the round brushes (Sculptor::dabSingle): finding the vertices, the filters on them (front faces,
    // covered, facing), the area plane (and the mask scan), each vertex's offset (and carried normal), moving them (undo entries).
    double queryMs = 0.0, filterMs = 0.0, planeMs = 0.0, offsetMs = 0.0, applyMs = 0.0;
    double remeshMs = 0.0; // dynamic topology (core/Dyntopo.h)
    double clothBuildMs = 0.0, clothSolveMs = 0.0; // Cloth brush: region (re)builds, the simulation (part of kernelMs)
    uint64_t dabs = 0, vertices = 0;
};
// The vertices a dab of this radius would reach on unbroken surface of a mesh with `vertices` vertices over `area`: what a brush is taken for
// before its first dab, wherever the stroke starts (at an edge the first dab itself reaches few). With pen pressure on the size: the full radius.
inline double dabCoverage(size_t vertices, double area, float radius) {
    return area > 0.0 ? double(vertices) / area * 3.14159265358979323846 * double(radius) * double(radius) : 0.0;
}
// Milliseconds since `t`, which moves on to now (for SculptTimings).
inline double lapMs(std::chrono::steady_clock::time_point& t) {
    const auto now = std::chrono::steady_clock::now();
    const double ms = std::chrono::duration<double, std::milli>(now - t).count();
    t = now;
    return ms;
}

// Applies brush dabs to a mesh, keeping normals and the BVH in sync and
// recording the original positions of every touched vertex for undo.
class Sculptor {
public:
    // Strokes write into sculpt layer `layer` (-1 = base). Returns false if the
    // layer's weight is ~0, since its offsets would be invisible.
    bool beginStroke(const Mesh& mesh, std::string label, int layer = -1);
    void dab(Mesh& mesh, BVH& bvh, BrushType type, const DabParams& p, Symmetry sym);
    // Custom brush defined by a recipe (see BrushRecipe.h).
    void dabRecipe(Mesh& mesh, BVH& bvh, const BrushRecipe& recipe, const DabParams& p, Symmetry sym);

    // Move brush: capture the region once, then drag it by world deltas.
    void beginGrab(Mesh& mesh, BVH& bvh, const DabParams& p, Symmetry sym);
    // The share of its weight the surface at the grabbed point kept, of the last beginGrab: below 1 only with Front faces only,
    // where what faces away (a slit's wall) holds the surface round it still.
    float grabFrontKeep() const { return grabFrontKeep_; }
    // Whether Front faces only holds any of the surface the last beginGrab reached still (some vertex keeps under 0.9 of its
    // weight), how far the drag has pulled (the whole move so far) and the brush radius it began with: past about a radius the
    // held band stretches into a lip, so the app says so then too, not only at the press.
    bool grabFrontHeld() const { return grabFrontHeld_; }
    float grabPulled() const { return glm::length(grabTotal_); }
    float grabRadius() const { return grabRadius_; }
    void grab(Mesh& mesh, BVH& bvh, const glm::vec3& delta); // grabMove, then grabFinish
    // The two halves: the positions (each pointer sample: each vertex from its start by the whole move so far), then
    // the normals and the BVH of what moved (once a frame: they depend only on where the vertices ended up, so the
    // mesh is the same, bit for bit).
    void grabMove(Mesh& mesh, const glm::vec3& delta);
    // grabMove with each delta in turn, the region moved once: the same bits as one call per delta (a frame's
    // pointer samples, App::flushGrab).
    void grabMoves(Mesh& mesh, std::span<const glm::vec3> deltas);
    size_t grabVertices() const { return grabAll_.size(); } // the Move grab's region (every vertex once)
    void grabFinish(Mesh& mesh, BVH& bvh);
    // The grab begun, for the graphics card (GrabField.h): each vertex's weights with the mask in them, and their slopes. False: a grab it
    // can't hold (nothing in reach, dynamic topology, a micro level, a layer that takes no offsets). Call before the grab moves.
    bool grabField(const Mesh& mesh, GrabField& out);
    // The formula beginGrab(p, sym) and grabField would come to on a big brush, from the press alone, no point looked at. False: something shapes the grab
    // that the formula doesn't have (an option of the brush, a mask, hidden faces, a falloff under 0, a mirror that follows the pose).
    bool grabFormulaAhead(const Mesh& mesh, const DabParams& p, const Symmetry& sym, GrabField& out) const;

    // Brushes that change mask or vertex paint call these before writing
    // mesh.mask[v] / mesh.colors[v] (after ensureMask()/ensureColors()), so
    // the stroke's undo step restores them. Each vertex is recorded once per stroke.
    void recordMask(const Mesh& mesh, uint32_t v);
    void recordColor(const Mesh& mesh, uint32_t v);
    // The Face group brush (core/FaceGroups.h faceGroupDab) calls this before writing mesh.facegroups[t] (after
    // ensureFaceGroups()). Each triangle is recorded once per stroke.
    void recordFaceGroup(const Mesh& mesh, uint32_t t);

    UndoRecord endStroke();
    // Set by endStroke when a Dynamic stroke outgrew the Part's Selection Sets and they were cleared (else empty).
    std::string droppedSetsNote;
    bool strokeActive() const { return active_; }
    uint64_t strokeId() const { return strokeId_; } // this stroke's number (after endStroke: the last one's)
    // The points the stroke has moved so far, each once: the list endStroke() hands out in the record (moved, never copied).
    const std::vector<uint32_t>& strokePositions() const { return record_.positions.indices; }
    // What moveVertices did in this stroke, undone from its own record: every point where it was, to the bit, the normals and the tree worked out as an undo
    // step does. The stroke goes on, with nothing in its record. With sculpt layers only what layMoves moved after keepPlaces (else false, nothing done).
    bool takeBack(Mesh& mesh, BVH& bvh);
    // With sculpt layers the record holds the layer's offsets, and the places worked out from them again may differ in the last bit. So for takeBack the next
    // layMoves of up to `points` points keeps where it found them, until the stroke ends or is taken back; 0: no longer. False: no memory for them.
    bool keepPlaces(size_t points);
    // Each point's shell when the mesh has several, else null (also under Dynamic): for the covered-faces test.
    const std::vector<uint32_t>* coverShells(const Mesh& mesh);
    // As coverShells(), for a press on the picture: between strokes, where draft_ still says what the last stroke was.
    std::shared_ptr<const Shells> pressShells(const Mesh& mesh);
    // Finds them ahead, so the first press on a model doesn't have to (71 ms at 28 M triangles): so many points or triangles more, between strokes only. True:
    // they are known, or it isn't the time. Other triangles than those it began with: begun anew. A press before it is through finds the rest.
    bool shellsAhead(const Mesh& mesh, size_t items);
    bool shellsKnown(const Mesh& mesh) const;
    // Whole-mesh operations (core/Deform.h) inside a stroke: moves `verts` (each once, increasing) by `d` as given
    // (the caller weighed in the mask), recorded for undo and written to the stroke's layer; then their normals
    // and the BVH.
    void moveVertices(Mesh& mesh, BVH& bvh, std::span<const uint32_t> verts, std::span<const glm::vec3> d);
    // A whole stroke's moves at once (core/ScreenSculpt.h). On a Micro level they are its base's, and the stroke counts as a big brush's does.
    void layMoves(Mesh& mesh, BVH& bvh, std::span<const uint32_t> verts, std::span<const glm::vec3> d);

    SculptTimings timings;
    // Clay and Clay Block weigh a vertex by where the stroke first found it (Sculpt.cpp, dabSingle); off = by where it is now (the test compares).
    bool clayStartWeights = true;
    // Smooth on a dense mesh takes the ring's mean where its grid has too little to go on (Sculpt.cpp, smoothWorld); off = the
    // grid's step alone (the test compares: on ordinary ground the two must move the same).
    bool smoothRing = true;
    // Smooth on a dense mesh relaxes a solid Part's fold walls on the mesh (Sculpt.cpp, smoothWorld); off = they stay (the test compares speed).
    bool smoothFold = true;
    uint32_t clayKeptDeep() const { return clayKeptDeep_; } // how many the last stroke kept (tests)
    uint32_t clayStartBudget = 1u << 18; // (test hook: the vertices a stroke keeps start positions for, at most; 262144 = 8 MB with their hash)
    // The brush's frame on the surface at the last dab's first (unmirrored) pass: the dab centre, the area normal
    // and the area centre its kernel used (the predictive stroke preview estimates the next dabs from it).
    struct DabFrame {
        glm::vec3 center{0.0f}, normal{0.0f, 0.0f, 1.0f}, areaCenter{0.0f};
        bool valid = false;
    };
    DabFrame lastFrame;

    // Dynamic topology (core/Dyntopo.h): while enabled, dab() and dabRecipe() remesh the surface under the
    // brush first (Smooth towards twice the edge length, so it simplifies). Not the Move brush.
    DyntopoSettings dyntopo;
    DynamicTopology& dynamicTopology() { return dynTopo_; }
    // No remeshing for the rest of this stroke: strokes that undo and re-stamp while dragging (DragRect,
    // DragDot; restoreStroke) put positions back, not topology. restoreStroke holds it too.
    void holdTopology() { topologyHeld_ = true; }
    // The topology refresh gesture (Tool > Remesh: the Quick Remesh drag key held while dragging on the model): remeshes
    // the stretched triangles within `radius` of `center` towards `edgeLength` without moving the surface (dynamic
    // topology's remesher, refine only: no collapses, see DynamicTopology::refineOnly), whether or not dynamic topology
    // is on. Inside a stroke (beginStroke ... endStroke, which returns the one undo step); the mask, hidden faces, face
    // group borders and symmetry are respected as in dynamic topology. Returns false when nothing changed.
    bool refreshTopologyDab(Mesh& mesh, BVH& bvh, const glm::vec3& center, float radius, float edgeLength, Symmetry sym);
    // The edge length refreshTopologyDab aims for: dynamic topology's when it is on (as the brush would make), else the
    // smaller of the typical edge around the brush (within three radii of `center`) and the Part's (core/QuickRemesh.h
    // typicalEdgeLength): a dense face on a coarse body refreshes to the face's detail, a long tendril (everything near
    // it stretched) to the Part's.
    float refreshEdgeLength(const Mesh& mesh, const BVH& bvh, const glm::vec3& center, float radius) const;

    // Kelvinlet brushes (core/Kelvinlet.h, defined in Kelvinlet.cpp): one step of KelvinGrab / KelvinSnake
    // (step.delta), KelvinTwist (step.angle) or KelvinScale (step.logScale), mirrored by `sym`. dab() turns a plain
    // dab into steps. The settings are Brush > Kelvinlet's.
    KelvinletSettings kelvinlet;
    void kelvinletStep(Mesh& mesh, BVH& bvh, BrushType type, const KelvinletStep& step, Symmetry sym);
    // A whole drag of steps (core/CardSteps.h) in one pass, when the pen lifts: the graphics card drew it. False: not here (a Micro level, dynamic
    // topology, a locked layer), nothing is changed.
    bool laysCard(const Mesh& mesh) const; // (whether it is here)
    std::vector<SymCopy> cardCopies(const Mesh& mesh, const BVH& bvh, Symmetry sym, const glm::vec3& center, float radius); // (its copies)
    bool layCard(Mesh& mesh, BVH& bvh, const CardRun& run, std::span<const SymCopy> copies, const GrabField* shares = nullptr);
    // Detail Clone: a stroke that never moved has its one stamp waiting (for a direction): this presses it.
    // Call before endStroke() (harmless for every other brush).
    void flushDetailClone(Mesh& mesh, BVH& bvh, Symmetry sym);
    // A dense Kelvinlet stroke defers part of its far field (Kelvinlet.cpp, KelvinFarField): whether some is still
    // waiting, and applying it (one group of vertices, or all; flushDetailClone applies all at a stroke's end).
    bool kelvinletFarPending() const;
    void flushKelvinletFar(Mesh& mesh, BVH& bvh, bool all);
    // The last kelvinletStep found more vertices than kelvinlet.vertexBudget (the app then moves less per frame).
    bool kelvinletOverBudget() const { return kelvinOverBudget_; }
    // A Kelvin brush skipped a step this stroke because a mask is near on a micro level (see Sculptor::kelvinNearMask); the
    // app tells the artist once. Set from the solver thread too.
    bool kelvinMaskBlocked() const { return kelvinMaskBlocked_.v.load(std::memory_order_relaxed); }

    // Cloth brush (core/Cloth.h, ClothBrush.cpp): the settings (Brush > Cloth) and the surfaces it collides with,
    // which the app sets for the stroke (the other visible Parts; null = none).
    ClothBrushSettings cloth;
    const ClothColliders* clothColliders = nullptr;
    ClothFolds clothFolds; // the Part's Fold guides for a Cloth stroke (positions in the Part's space; the app sets it per stroke)
    // The last Cloth dab's simulated region (vertices) and its widest edge stretch (the brush's stats).
    size_t clothRegion() const;

    // Blend across Parts with Dynamic off (core/PartBlend.h): while set, Smooth dabs also fillet the mesh onto these
    // surfaces (the other shown Parts, in this mesh's space). The app sets it per stroke; null = off.
    std::shared_ptr<const struct PartBlendField> partBlend;

    // The cavity term (Mesh::curvatureAt) of every vertex whose normal this stroke's dabs updated, by vertex,
    // worked out with the normals (the renderer packs it instead of walking the rings again); null outside a
    // stroke. Entries of other vertices are stale.
    const float* strokeCurvature() const { return active_ && !curvature_.empty() ? curvature_.data() : nullptr; }

    // Draft strokes (Preferences > Performance > Draft Strokes): when set before beginStroke (it asks once), dabs move the vertices
    // and refit the BVH but leave the normals and the cavity term as they were (the brushes that read normals see
    // the stroke-start ones, so the result differs slightly from a full stroke); the vertices are only marked
    // for the GPU. flushDraft works out every normal and cavity term the stroke touched, once (the app calls
    // it before endStroke). Not with dynamic topology.
    bool draftStrokes = false;
    // Scale-adaptive dabs (Preferences > Performance > Fast Big Brushes (Experimental), off by default): a dab whose region holds
    // more than kAdaptiveMinVertices vertices updates the normals of
    // what it moved from the derivative of its own displacement (the brush's offset at two points a hair away
    // along the surface: no neighbour rings are read), so the cost per vertex is the brush itself, the move and
    // its undo entry. Every vertex still moves by the exact brush. The exact normals and cavity terms follow
    // lazily: behind the brush as the stroke goes on (catchUpNormals) and the rest when it ends (flushDraft, or
    // endStroke). Brushes whose offset depends on more than the vertex's place (Smooth, Layer, Morph) and the
    // remesher always take the exact path, and so do regions below the threshold (small brushes are unchanged).
    bool adaptiveDabs = false;
    // With adaptiveDabs, for one stroke (set after beginStroke; endStroke puts it back to -1): the caller has decided once, from the Part and the
    // brush (dabCoverage), whether this stroke is a big brush's, and the answer holds to the stroke's end. 1: its batches are fused whatever the
    // last dab placed alone reached, so a stroke that starts at an edge, with few vertices under its first dab, is worked through as one that
    // starts on the body. 0: never fused, also where a dab reaches more than the estimate (a thin part with both sides in reach, a denser
    // area). Either way nothing changes over in the middle of a stroke. -1: the last dab placed alone decides (its region, scaled to the radius).
    int fuseStroke = -1;
    // This stroke's dabs dropped because a brush computed a non-finite offset (displaceAll; gh#229), or because the active layer's weight had gone
    // to about 0 since the stroke began (layerTakesOffsets); the app logs it.
    size_t nonFiniteDabs = 0;
    // (Tests) Off: Layer's two mirrored copies one after the other, as before (finishLayer).
    bool layerTogether = true;
    // (Tests: false lays them together in every dab, also where they cannot meet. The result is the same; it only costs more.)
    bool layerAsksOverlap = true;
    // The same adaptive path (normals from the brush's own derivative, exact ones behind the brush and
    // at the end) without fused batches: on by default (perf plan item 2: the normals were half of a big brush's
    // time). Fused batches stay with adaptiveDabs (Fast Big Brushes, Experimental).
    bool analyticNormals = true;
    // The plane brushes' big dabs take four vertices at once (PlaneKernel::offsetAndNormal4), each with the bits of the loop that
    // takes them one by one. Off: one by one (tests compare the two; on by default where kWideByDefault says).
#if (defined(__GNUC__) || defined(__clang__)) && (defined(__SSE2__) || defined(__aarch64__))
    // ARM too: the test that compares the two loops' bits is green on the ARM builds (the core's float rules stop the
    // compilers fusing multiply-adds there, for everything that compiles these headers).
    static constexpr bool kWideByDefault = true;
#else // other machines have no four-at-once loop
    static constexpr bool kWideByDefault = false;
#endif
    bool wideKernel = kWideByDefault;
    size_t wideVertices = 0; // (how many vertices this sculptor's dabs took four at once: tests see that the loop ran)
    // (Tests) Each dab's centre as its fused group took it: {as picked, after the group's earlier dabs moved it}, in dab order.
    std::vector<std::pair<glm::vec3, glm::vec3>>* groupCentres = nullptr;
    // A recipe's Drag (Palette Knife) carries the shape and leaves the vertices spread as they were (slideBack, #198). Off: the
    // vertices themselves travel with the stroke (0.13.x and before; the invariant tests compare the two shapes).
    // SF_DRAG_SLIDE=0: off (A/B).
    bool dragSlide = dragSlideDefault();
    // Dabs whose drag moved the vertices with the clay after all (slideBack could not put them all back; the tests count them).
    size_t dragSlideFallbacks = 0;
    static constexpr size_t kAdaptiveMinVertices = 150'000;
    static constexpr size_t kAreaSamples = 65'536; // (a fused batch's plane: SculptBatch.cpp; a single dab's takes every vertex)
    // Whether adaptive dabs moved leaves whose exact normals are still to come, and catching up with up to
    // `maxLeaves` of them (in leaf order). The app calls it when no dabs are waiting (the pen rests or slows).
    bool normalsPending() const { return lazyCount_ > 0; }
    void catchUpNormals(Mesh& mesh, const BVH& bvh, size_t maxLeaves);
    // After each batch: the exact normals of up to `share` x as many leaves as the batch moved, of those the brush
    // has left (the oldest first), so lifting the pen only waits for the last stretch of the stroke.
    void catchUpBehind(Mesh& mesh, const BVH& bvh, double share);
    // The last dab was big enough for a fused batch (the app then hands the solver every dab waiting at once).
    bool fusesBatches() const { return adaptiveDabs && lastFusable_ && (fuseStroke >= 0 ? fuseStroke == 1 : lastRegion_ >= kAdaptiveMinVertices); }
    // Fused batches (SculptBatch.cpp): between beginBatch and endBatch, the dabs of a big brush (adaptive, one of
    // the plane brushes core/SculptKernel.h lists, no alpha, mask or falloff options) wait and are then placed
    // in one pass over the vertices they reach: each vertex goes through the dabs in order, moved by exactly
    // the offset each gives where it is by then, so it ends where the dab-by-dab stroke leaves it. Each dab's
    // area plane comes from an even sample of the region, moved along dab by dab; each dab's centre, picked on
    // the surface as the batch began, is moved along by the dabs before it. The normals, the BVH and the GPU's
    // copy follow once a batch instead of once a dab. Any other dab places the waiting ones first.
    void beginBatch() {
        batching_ = true;
        lastLazyLeaves_.clear();
    }
    void endBatch(Mesh& mesh, BVH& bvh);
    size_t batchWaiting() const { return pending_.size(); }
    bool draftActive() const { return draft_; }
    bool draftPending() const { return draft_ && !draftLeaves_.empty(); }
    void flushDraft(Mesh& mesh, const BVH& bvh);

    // Forge Ink (core/MicroHistory.h; Preferences > Performance > Keep Strokes Editable): when set before beginStroke,
    // a stroke on a micro level records each dab as it is placed and stays editable after it ends (its undo tiles
    // are the undo step endStroke returns, shared). Strokes the history can't replay (base moves, Stencil) bake
    // what they reach. Off: a stroke is exactly as before, and bakes what it meets of an earlier kept one.
    bool keepEditable = false;
    // The kept stroke the last endStroke recorded (its id in the Part's microHistory), or 0.
    uint32_t lastKeptStroke() const { return inkLast_; }
    // How many kept strokes the last endStroke fixed in place (it moved the base under them, or wrote over them unkept).
    size_t lastFixedStrokes() const { return inkFixed_; }

    // Micro level timings (findMs, kernelMs, stitchMs, points) of the current stroke (core/Micro.h).
    const MicroStroke& microStroke() const { return micro_; }
    // Move on a micro level: false (default) deforms the base cage and the detail rides along; true moves the
    // micro displacement along its normals instead.
    bool microMoveAlongNormals = false;
    // Standard, Clay and Inflate dabs whose radius spans at least this many base edges move the base vertices of a
    // micro level (the detail rides along, as with Move), not its millions of grid points: a scan's micro level
    // has tiny base triangles (Lucy: 28M), where the per-patch work of the grid cost seconds a dab. Not with a mask
    // or hidden faces (the grid masks per point and keeps hidden patches whole) or an alpha.
    // SF_MICRO_BASE=0: always the grid (A/B).
    static constexpr float kMicroBaseSpan = 16.0f;
    static bool microBaseBig(const MicroMesh& mm, float radius) { return mm.baseEdge > 0.0f && radius >= kMicroBaseSpan * mm.baseEdge; }
    bool microBaseDabs = microBaseDefault();
    // Set by the app while it places the dabs still waiting when the pen lifts: those big micro dabs go through the
    // plain mesh's path, fused (SculptBatch.cpp), not one base pass each (a 240 px stroke's release on Lucy 112M:
    // 2.2 -> 1.4 s on a 3060). In the stroke the base kernel stays (fused there, 120 px fell behind: p99 344 -> 590 ms).
    bool microBaseFuse = false;
    static bool microBaseDefault();
    MicroStroke& microStroke() { return micro_; }
    // Mirror sign vectors for the enabled symmetry axes (always starts with (1,1,1)); ignores radial and local.
    static std::vector<glm::vec3> mirrors(Symmetry sym);
    // Every copy of a stroke (core/Symmetry.h, symmetryCopies), the identity first.
    static std::vector<SymCopy> copies(Symmetry sym) { return symmetryCopies(sym); }
    // A posed rigged Part (sym.bind, core/Skeleton.h): sets sym.resolved to this dab's copies, mapped through the bind pose
    // (kept in the Sculptor's own buffers: nothing allocated per dab once they are sized). No-op otherwise, or when resolved.
    // The mirror resolveBind uses (null = none): set between strokes, from makeBindMirror, with Symmetry::bind.
    void setBindMirror(std::shared_ptr<const BindMirror> m) { bindMirror_ = std::move(m); }
    void resolveBind(const Mesh& mesh, const BVH& bvh, Symmetry& sym, const glm::vec3& center, float radius);

    // Puts every vertex the current stroke moved (or painted) back the way it
    // started (the stroke stays open). DragRect re-stamps from scratch while dragging.
    void restoreStroke(Mesh& mesh, BVH& bvh);

    // Morph brush (core/SelectionSets.h): the shape it pulls toward at the mesh's current level, from the selection
    // set the Part names as its morph target. Null when there is none or it doesn't fit the mesh. Worked out on
    // first use and kept while the set, level and vertex count stay the same (defined in SelectionSets.cpp).
    const std::vector<glm::vec3>* morphTarget(const Mesh& mesh);

private:
    std::shared_ptr<const struct SelectionSet> morphSet_;
    int morphLevel_ = -1;
    size_t morphVertices_ = 0;
    std::vector<glm::vec3> morphMapped_;
    bool morphFits_ = false;
    void dabSingle(Mesh& mesh, BVH& bvh, BrushType type, const DabParams& p);
    // `copy`: the symmetry copy's index (Lock plane keeps one plane per copy).
    void dabRecipeSingle(Mesh& mesh, BVH& bvh, const BrushRecipe& r, const DabParams& p, size_t copy, const SymCopy& m);
    // Lock plane (BrushRecipe::planeLock): each symmetry copy's plane (normal, point) from the stroke's first dab.
    std::vector<std::pair<glm::vec3, glm::vec3>> lockedPlanes_;
    // Crisp edge on a locked plane: how far toward it each vertex has gone this stroke (0..1; crispStamp_ = the
    // stroke that wrote it), so overlapping dabs take the strongest pull instead of compounding theirs (which would
    // wear the edge's band down to a cliff), as the Layer brush does with its height.
    std::vector<uint32_t> crispStamp_; // (the stroke id's low 32 bits, as layerStamp_: 12 bytes a vertex in all)
    std::vector<float> crispDone_;
    std::vector<float> crispFacing_; // (the vertex normal's dot with the plane's, when the stroke found it)
    // A pinching recipe: where each vertex stood when this stroke first reached it (pinchStamp_ = the stroke that wrote it), so the
    // stroke's laps over one line don't keep squeezing the walls: the sideways pull is bounded against that start (Sculpt.cpp, kPinchReach).
    std::vector<uint32_t> pinchStamp_;
    std::vector<glm::vec3> pinchStart_;
    // A Clay stroke's start positions (see PlaneKernel::byStart): kept only for the vertices a dab found far below its plane, in a hash
    // (16 bytes a slot, at most half of kMaxSlots: 8 MB) with a bit a vertex in front of it, so a stroke on a rough mesh holds a few MB, never
    // 16 bytes for the whole mesh. A vertex is in it from the dab that first found it deep; the others weigh by where they are.
    struct StartStore {
        static constexpr uint32_t kMaxSlots = 1u << 19;
        std::vector<uint64_t> bits;      // (one per vertex: is it in the hash)
        std::vector<uint32_t> keys;      // (vertex + 1; 0 = empty slot)
        std::vector<glm::vec3> starts;
        uint32_t count = 0;
        bool find(uint32_t v, glm::vec3& out) const {
            if (!(bits[v >> 6] >> (v & 63) & 1u)) return false;
            const uint32_t mask = uint32_t(keys.size()) - 1;
            for (uint32_t i = (v * 2654435761u) & mask;; i = (i + 1) & mask)
                if (keys[i] == v + 1) return out = starts[i], true;
        }
        void insert(uint32_t v, const glm::vec3& at) {
            if (keys.empty()) keys.assign(1u << 12, 0), starts.resize(1u << 12);
            if (count * 2 >= keys.size()) { // (grow: half full)
                std::vector<uint32_t> oldKeys;
                std::vector<glm::vec3> oldStarts;
                oldKeys.swap(keys), oldStarts.swap(starts);
                keys.assign(oldKeys.size() * 2, 0), starts.resize(oldKeys.size() * 2);
                for (size_t j = 0; j < oldKeys.size(); ++j)
                    if (oldKeys[j]) place(oldKeys[j] - 1, oldStarts[j]);
            }
            place(v, at);
            ++count;
        }
        void place(uint32_t v, const glm::vec3& at) {
            const uint32_t mask = uint32_t(keys.size()) - 1;
            uint32_t i = (v * 2654435761u) & mask;
            while (keys[i]) i = (i + 1) & mask;
            keys[i] = v + 1, starts[i] = at;
            bits[v >> 6] |= uint64_t(1) << (v & 63);
        }
        size_t bytes() const { return bits.capacity() * 8 + keys.capacity() * 4 + starts.capacity() * sizeof(glm::vec3); }
    };
    StartStore clayStart_;
    uint32_t clayKeptDeep_ = 0;
    std::vector<uint32_t> pinchDabStamp_; // (the dab that worked out pinchTaper_: every copy of a symmetry's dab shares it)
    std::vector<float> pinchTaper_;
    uint32_t pinchDab_ = 0;
    float dupWeight_ = 1.0f; // (copies of a pinching recipe's dab on one spot: the first does them all, this many times over)
public:
    // The bytes a pinching recipe's (or an Accumulate-off) stroke holds (0 between strokes: endStroke frees them).
    size_t pinchStateBytes() const {
        return pinchStamp_.capacity() * sizeof(uint32_t) + pinchStart_.capacity() * sizeof(glm::vec3) + pinchDabStamp_.capacity() * sizeof(uint32_t) +
               pinchTaper_.capacity() * sizeof(float) + clayStart_.bytes() +
               capStamp_.capacity() * sizeof(uint32_t) + capStart_.capacity() * sizeof(glm::vec3) + capMax_.capacity() * sizeof(float);
    }

private:
    std::vector<uint32_t> crispMovedVerts_; // (a crisp dab's moves, compacted)
    std::vector<glm::vec3> crispMoved_;
    std::vector<uint32_t> crispSlideVerts_; // (its relax's)
    std::vector<glm::vec3> crispSlide_;
    std::vector<uint8_t> crispKeep_; // (a locked cut's region: the points not under its plane)
    std::vector<uint32_t> crispRefit_; // (both: the BVH leaves to refit are theirs)
    std::vector<SymCopy> crispCopies_; // (this dab's symmetry copies and their centres: a vertex is cut by the nearest one's)
    std::vector<glm::vec3> crispCopyCenters_;
    // The Vdm brush (defined in Vdm.cpp); `handedness` -1 for a mirrored pass, so the stamp mirrors exactly.
    void dabVdmSingle(Mesh& mesh, BVH& bvh, const DabParams& p, float handedness);
    // Kelvinlet.cpp: the Kelvinlet brushes and Detail Clone.
    void dabKelvinlet(Mesh& mesh, BVH& bvh, BrushType type, const DabParams& p, Symmetry sym);
    void kelvinletSingle(Mesh& mesh, BVH& bvh, const KelvinletKernel& k, const KelvinletStep& s);
    void dabDetailClone(Mesh& mesh, BVH& bvh, const DabParams& p, Symmetry sym);
    // PartBlend.cpp: Blend across Parts' fillet after a Smooth dab. Per vertex, from where this stroke first found it: that
    // place and the move the fillet asks of it alone (blendMoves_), and the place it aims at, its move averaged with its
    // neighbours' (blendTargets_; w 0 = it stays).
    void blendDab(Mesh& mesh, BVH& bvh, const DabParams& p, Symmetry sym);
    std::unordered_map<uint32_t, std::pair<glm::vec3, glm::vec3>> blendMoves_;
    std::unordered_map<uint32_t, glm::vec4> blendTargets_;
    // ClothBrush.cpp
    void dabCloth(Mesh& mesh, BVH& bvh, const DabParams& p, Symmetry sym);
    std::shared_ptr<struct ClothStroke> cloth_;
    void cloneStamp(Mesh& mesh, BVH& bvh, const DabParams& p, Symmetry sym);
    struct CloneState {
        uint64_t stroke = 0;
        bool pending = false, stamped = false;
        DabParams first;
        glm::vec3 last{0.0f};
    } clone_;
    bool kelvinRingNormals_ = false; // a Kelvinlet pass moved only part of what it queried
    std::shared_ptr<struct KelvinFarField> kelvinFar_;
    void gatherKelvinletFar(const std::function<glm::vec3(const glm::vec3&)>& displacement, const glm::vec3& a,
                            const glm::vec3& ab, float radius, const glm::vec3& mid, float reach);
    void applyKelvinletFarGroup(Mesh& mesh, BVH& bvh, int group);
    struct Flag { // (an atomic that copies: the Sculptor moves with its Document)
        std::atomic<bool> v{false};
        Flag() = default;
        Flag(const Flag& o) : v(o.v.load()) {}
        Flag& operator=(const Flag& o) { return v.store(o.v.load()), *this; }
    };
    Flag kelvinMaskBlocked_;
    // The Kelvin brushes move the base cage, which can't hold a mask finer than its triangles: on a micro level with a mask
    // near `center` they skip the step (sets kelvinMaskBlocked_).
    bool kelvinNearMask(const Mesh& mesh, const BVH& bvh, const glm::vec3& center, float radius);
    bool kelvinOverBudget_ = false;  // the last kelvinletStep's region held more than kelvinlet.vertexBudget vertices
    uint64_t kelvinStroke_ = 0;
    // Connected only: the vertex each mirror's grab first took hold of (the piece is the one it is joined to, however the pull then moves the point)
    std::vector<uint32_t> kelvinSeed_;
    uint64_t kelvinSeedStroke_ = ~uint64_t(0);
    // Surface distance: per mirror, each vertex the grab reaches along the surface -> the share of the field it keeps (taken at the press)
    std::vector<std::unordered_map<uint32_t, float>> kelvinGate_;
    uint64_t kelvinGateStroke_ = ~uint64_t(0);
    size_t kelvinCopy_ = 0; // (the mirror copy kelvinletSingle is on)
    size_t kelvinLastVerts_ = 0;     // the last move's region: its vertex count and reach (the next one's prediction)
    float kelvinLastCut_ = 0.0f;
    uint64_t snakeStroke_ = 0;
    float snakeTravel_ = 0.0f;
    // `moved`: only those vertices moved (their rings' normals are updated, not the whole region's leaves).
    // `refitOnly`: only those vertices moved at all (the BVH refits their leaves, not every leaf the query found).
    void finishDab(Mesh& mesh, BVH& bvh, std::chrono::steady_clock::time_point clock,
                   const std::vector<uint32_t>* moved = nullptr, const std::vector<uint32_t>* refitOnly = nullptr);
    void updateDabNormals(Mesh& mesh, const BVH& bvh);
    void touch(Mesh& mesh, uint32_t v);
    // The one place brushes move vertices: scales `d` by vertexInfluence().
    void displace(Mesh& mesh, uint32_t v, const glm::vec3& d);
    void displaceAll(Mesh& mesh, std::span<const uint32_t> verts, std::span<const glm::vec3> d, bool influence = true,
                     const float* given = nullptr); // given: each vertex's influence (0 = not moved)
    // A micro level's mask as the base cage sees it. Moving a base vertex shifts the grid points of the triangles
    // around it (their corners) and, through the corners' normals, those of the ring beyond; so a base vertex is as
    // free as the freest grid point within two rings leaves it: 1 - the largest mask in the triangles touching it or
    // its neighbours. Every brush that moves the cage (Move, the Kelvinlets, Tendril, Vdm...) goes through
    // displaceAll, which scales by it: a fully masked grid point holds still, bit for bit. Computed on demand, kept
    // for the stroke (no stroke that moves vertices edits the mask).
    void cageFreeFor(const Mesh& mesh, std::span<const uint32_t> verts);
    std::vector<float> cageFree_;     // per base vertex: -1 = not computed yet
    std::vector<int16_t> cageTriMax_; // per base triangle: the largest grid mask, -1 = not computed yet

    // The drag brushes (Sculpt.cpp, limitFolds / relaxDrag): `d`, the offsets of verts_, scaled down where they would turn a
    // triangle over or squash it to a sliver; and the vertices slid back toward the middle of their neighbours after the dab.
    void limitFolds(const Mesh& mesh, std::vector<glm::vec3>& d);
    void relaxDrag(Mesh& mesh, const std::vector<float>& weight, float lambda, int rounds);
    // A recipe's Drag (dragSlide): every copy's drag of the dab (slideVerts_ / slideTo_, dragPart_ per region vertex), made after
    // their planes by slideBack, which puts each vertex back on the dragged surface over where the drag found it (slideOld_).
    void slideBack(Mesh& mesh, BVH& bvh);
    static bool dragSlideDefault();
    std::vector<uint32_t> slideVerts_, slideSlot_;
    std::vector<glm::vec3> slideOld_, slideTo_, dragPart_;
    std::vector<uint32_t> foldSlot_;
    std::vector<float> foldScale_;
    std::vector<glm::vec3> foldD_;

    // Dynamic topology: remeshes before a dab, and keeps the stroke's per-vertex state in step with it.
    void remeshDab(Mesh& mesh, BVH& bvh, const DabParams& p, Symmetry sym, float scale, float reach);
    void repairDab(Mesh& mesh, BVH& bvh);
    void followRemesh(Mesh& mesh);
    void mergeTopologyUndo(TopologyUndo& topo, const Mesh& mesh);
    DynamicTopology dynTopo_;
    // Micro-displacement levels (core/Micro.h): strokes on a mesh with one go to its grid instead.
    MicroStroke micro_;
    Mesh* microMesh_ = nullptr;
    // Forge Ink: this stroke's dab records and header (keepEditable), and whether it can still be kept.
    bool inkKeep_ = false, inkOk_ = true, inkHead_ = false;
    float inkStep_ = 0.0f; // the grid's step as the stroke began
    MicroInk ink_;
    const BrushAlpha* inkAlphaFrom_ = nullptr;
    std::vector<MicroDab> inkDabs_;
    uint32_t inkLast_ = 0;
    size_t inkFixed_ = 0;
    Mesh* inkMesh_ = nullptr; // the micro mesh this stroke touched (whatever path it took)
    std::shared_ptr<const BrushAlpha> inkAlpha_; // the last alpha snapshot (strokes with the same alpha share it)
    void inkHeader(bool maskBrush, const BrushAlpha* alpha, int pattern, float patternScale, float patternAmount);
    void inkDab(MicroDab d);
    void inkFinish(Mesh& mesh);
    // This stroke's dabs on a micro level go to the base vertices (-1: not decided yet; microBaseDab).
    int microBase_ = -1;
    bool microBaseDab(const Mesh& mesh, BrushType type, const DabParams& p);
    // The plain mesh's brush (Standard, Clay, Inflate) at the base vertices, evaluated at the micro surface's corners
    // (base point + normal * corner height): the base moves as a plain mesh would and the patches' points follow
    // (Phong over the corners, as N2's coarse lattice), their heights untouched.
    void microBaseKernel(Mesh& mesh, BVH& bvh, BrushType type, const DabParams& p, Symmetry sym);
    std::vector<uint32_t> baseVerts_;
    std::vector<glm::vec3> baseMoves_;
    std::vector<float> baseFall_;
    std::vector<glm::vec3> baseCorner_, baseNormal_;
    bool microReady(Mesh& mesh); // the mesh has a micro level: starts the micro stroke on first use
    float strokeDiagonal_ = 0.0f;
    float tendrilEdge_ = 0.0f;   // the edge length a Tendril pull keeps its stretched triangles to (0: not taken yet this stroke)
    float tendrilTravel_ = 0.0f; // how far the pull moved since the last refine pass (refineTendril), in world units
    void refineTendril(Mesh& mesh, BVH& bvh, const DabParams& p, Symmetry sym);
    // The last remesh (repairDab remeshes it again when the brush squashed a triangle).
    bool lastRemesh_ = false;
    bool topologyHeld_ = false;
    glm::vec3 lastCenter_{0.0f};
    float lastRadius_ = 0.0f, lastEdge_ = 0.0f;
    std::vector<SymCopy> lastMirrors_;
    std::shared_ptr<const BindMirror> bindMirror_;
    std::vector<SymCopy> bindCopies_, bindPlain_; // resolveBind's: this dab's copies, and the plain list they come from
    Symmetry bindPlainFor_;                       // (the settings bindPlain_ was made for)

    bool active_ = false;
    bool frameWanted_ = false; // the next dabSingle records lastFrame
    int layer_ = -1;
    UndoRecord record_;
    struct Places { // keepPlaces: where record_.positions' points were, in its order; in the pictures' account as long as they are here
        struct Back { // the core's own function, carried along: the Python module has this header but not the core, and an account of its own would be the wrong one
            using Give = void (*)(glm::vec3*, size_t);
            Give give;
            size_t room;
            Back() : give(nullptr), room(0) {} // (written out: defaults at the members don't count yet inside Sculptor)
            Back(Give g, size_t r) : give(g), room(r) {}
            void operator()(glm::vec3* p) const { give(p, room); }
        };
        std::unique_ptr<glm::vec3[], Back> at;
        size_t count = 0;
        size_t room() const { return at ? at.get_deleter().room : 0; }
        bool make(size_t points);
        void drop() { at.reset(), count = 0; }
    } places_;
    // A bit per vertex: recorded in record_'s positions / mask / colours (cleared from those lists).
    std::vector<uint64_t> touched_, masked_, colored_;
    std::vector<uint64_t> grouped_; // a bit per triangle: recorded in record_.facegroups
    uint64_t strokeId_ = 0;
    // partThinness, for Trim and Smooth on a thin Part (shell, wing, Extract sheet): read once per Part (this mesh, this many
    // triangles), not per stroke: a solid form folded by rough strokes (a huge brush with Front faces only) reads thin by volume.
    size_t thinTris_ = 0;
    const Mesh* thinMesh_ = nullptr;
    float thinness_ = 0.0f;
    float thinness(const Mesh& mesh);
    void clearRecorded();

    std::vector<uint32_t> verts_, dabVerts_; // one mirror's vertices; every mirror's (for the normals)
    ConnectedScratch connected_;             // Connected only (DabParams::connectedOnly)
    std::vector<uint32_t> dabLeaves_;        // the BVH leaves every mirror's query listed (the normals' set)
    void updateStrokeNormals(Mesh& mesh, std::span<const uint32_t> verts); // ... with strokeCurvature's terms
    std::vector<float> curvature_;           // strokeCurvature
    bool curvatureFilled_ = false;           // every entry current (a draft stroke packs them as they are)
    const Mesh* curvatureMesh_ = nullptr;    // the mesh curvature_ is for
    bool draft_ = false;                     // this stroke is a draft
    std::vector<uint32_t> draftLeaves_;      // the BVH leaves its dabs touched (flushDraft)
    // Adaptive dabs: the leaves they moved (exact normals to come), the mesh and BVH they are of (endStroke
    // flushes them when the app didn't), the leaves of the last dab,
    // and per vertex the stroke whose cavity term curvature_ holds (taken once, before the stroke moved it).
    std::vector<uint32_t> lazyLeaves_;  // pending, oldest first (each once: lazyFlag_)
    size_t lazyHead_ = 0;               // lazyLeaves_[lazyHead_..] are the pending ones
    std::vector<uint8_t> lazyFlag_;     // per BVH node: 1 pending, 2 pending and moved by the last batch
    size_t lazyCount_ = 0;              // pending leaves
    std::vector<uint32_t> lastLazyLeaves_;
    void addLazyLeaves(const BVH& bvh, std::span<const uint32_t> leaves);
    void dropLazy(); // (empties the set without the normals)
    Mesh* maskMesh_ = nullptr; // (this stroke's mask dabs: endStroke leaves no mask that holds nothing)
    bool maskAdds_ = false;    // (one of them wasn't the eraser's)
    Mesh* lazyMesh_ = nullptr;
    const BVH* lazyBvh_ = nullptr;
    std::vector<uint32_t> curvatureStamp_;
    bool adaptiveDab_ = false; // the dab dabSingle is placing takes the adaptive path
    bool earlyNormals_ = false; // dab(): this copy's normals go ahead (analytically) for the next mirror copy that meets it
    // Fused batches: the dabs waiting, and the last unmirrored region's size and radius (whether the next dab
    // is big enough to wait), and the place a batch's vertices are kept while it is applied.
    struct PendingDab {
        BrushType type;
        DabParams p;
        Symmetry sym;
    };
    bool batching_ = false;
    std::vector<PendingDab> pending_;
    Mesh* pendingMesh_ = nullptr;
    BVH* pendingBvh_ = nullptr;
    size_t lastRegion_ = 0;
    bool lastFusable_ = false; // the last dab's brush and options are a fused batch's (batchable, but for its size)
    float lastRegionRadius_ = 0.0f;
    // The shells of the mesh the last batch looked at (connected pieces, by triangle edges): a fused batch's covered test is "another
    // shell covers it" (a ray per vertex of a region of millions, so no region pieces, SculptBatch.cpp). Rebuilt when the mesh's arrays or
    // counts differ from the ones it was made for; one shell (a scan, a head) = no test at all.
    struct ShellMap {
        struct Of {
            const void* positions = nullptr;
            const void* triangles = nullptr;
            size_t vertices = 0, triangleCount = 0;
            uint64_t sig = 0;
            bool operator==(const Of&) const = default;
        };
        Of of, aheadOf;
        std::shared_ptr<const Shells> is;
        std::shared_ptr<ShellSearch> ahead; // shellsAhead(), not through yet, on the triangles of aheadOf and aheadStamp (Mesh::triangleStamp)
        uint64_t aheadStamp = 0;
        static Of from(const Mesh& mesh);
        bool goesOn(const Mesh& mesh, const Of& now) const;
    } shells_;
    const std::shared_ptr<const Shells>& shellsOf(const Mesh& mesh);
    bool batchable(const Mesh& mesh, BrushType type, const DabParams& p, const Symmetry& sym) const;
    void flushBatch(Mesh& mesh, BVH& bvh);
    std::vector<float> givenInfluence_;
    void flushLazy(Mesh& mesh, const BVH& bvh, std::span<const uint32_t> leaves);
    std::vector<glm::vec3> scratch_;
    // Smooth with keepVolume: each brush vertex's shrunk position, and (vertex, index) sorted to look it up.
    void taubinShrink(const Mesh& mesh);
    std::vector<glm::vec3> shrunk_;
    std::vector<std::pair<uint32_t, uint32_t>> shrunkIndex_;
    // Smooth on a dense mesh (smoothCellFor): one world-space step over verts_, from each vertex's weight in smoothW_ (the falloff
    // times the strength); the dab's points in a grid of sums (position, normal, count: 8 floats a cell), built from runs per block.
    void smoothWorld(const Mesh& mesh, float cell, float edge, bool keepVolume);
    struct SmoothRun {
        uint32_t cell;
        float v[7];
    };
    std::vector<float> smoothW_, smoothOnes_, smoothGrid_, smoothGridTmp_;
    std::vector<glm::vec3> smoothP_, smoothN_, smoothQ_, smoothD_;
    std::vector<std::vector<SmoothRun>> smoothRuns_;
    bool smoothBand_ = false;          // smoothWorld met a groove in a band of much finer triangles in this dab (the fold limit runs only then)
    std::vector<uint8_t> smoothFold_;  // per dab point: no cell of the grid faces it (a fold's wall on a solid Part): relaxed on the mesh (smoothWorld)
    std::vector<float> weights_, influence_;
    // Contact facing (DabParams::contactFacing): each of verts_'s weight (the angle gate times the falloff along the surface
    // over the one in space, `reach` radii); keepFacing fills it and drops the vertices at 0.
    std::vector<float> facing_, surface_;
    std::vector<uint32_t> facingVerts_, wideVerts_; // (the floods' vertices; the wide one's, before it)
    static constexpr size_t kSurfaceMax = size_t(1) << 21; // (the surface distance's flood: about 15 ms a dab there)
    bool keepFacing(const Mesh& mesh, const BVH& bvh, const DabParams& p, float reach);
    // Auto-masking (DabParams::autoMask): multiplies its weights into facing_ (all 1 when `facing` is false), drops the
    // vertices at 0 and returns true; false (nothing changed) when the dab has none.
    bool autoMaskDab(const Mesh& mesh, const DabParams& p, bool facing);
    // The Face group auto-mask's group for each symmetry copy of this stroke (-1: not taken yet; beginStroke clears it),
    // and the copy dabSingle / dabRecipeSingle is placing.
    std::vector<int64_t> autoMaskGroups_;
    AutoMaskStroke autoMaskStroke_;
    size_t dabCopy_ = 0;
    // ... on a micro level: copy `m`'s contact hint (contactHint) into `d` (kept for Forge Ink's replays) and the grid's stroke.
    void microFacing(const DabParams& p, const SymCopy& m, MicroDab& d);
    std::vector<uint8_t> firstTouch_;
    std::vector<uint32_t> blockFirst_;
    // Move brush: each mirror's vertices and weights (grabMirrors_: where each mirror's run ends, and its
    // matrix), every vertex once (sorted), and the BVH leaves holding them.
    std::vector<uint32_t> grabVerts_;
    std::vector<float> grabWeights_;
    std::vector<std::pair<size_t, glm::mat3>> grabMirrors_;
    std::vector<uint32_t> grabAll_, grabLeaves_;
    std::vector<float> grabWeightAt_; // (grabField's: one copy's weight at each mesh vertex, all 0 between calls)
    IndexBits grabNearBits_;
    // ... where each was at the first move (and its layer target), its influence then, whether this is its first
    // run (a vertex near a mirror plane is in two), and the whole move so far (grabMove).
    std::vector<glm::vec3> grabStart_, grabStartTarget_;
    std::vector<float> grabInfluence_;
    std::vector<uint8_t> grabFirst_;
    std::vector<float> grabSurface_; // beginGrab, Surface distance: each region vertex's distance along the surface from the grab point
    float grabFrontKeep_ = 1.0f; // what Front faces only left of the weight of the surface at the grab point (beginGrab)
    bool grabFrontHeld_ = false; // Front faces only holds some of the grab's surface (beginGrab)
    float grabRadius_ = 0.0f;
    // The falloff each mirror's weights come from, for their slopes (grabField); `grabSmooth_`: nothing else shapes them (no option that
    // cuts or eases the region), so where a weight is the falloff's own its slope is too.
    std::vector<glm::vec3> grabCenters_;
    float grabScale_ = 1.0f, grabFocal_ = 0.0f;
    bool grabSmooth_ = false;
    bool grabPlain_ = false; // ... and everything inside the reach moves (Connected only leaves other shells)
    glm::vec3 grabTotal_{0.0f};
    bool grabCaptured_ = false;
    void captureGrab(Mesh& mesh);

    // Accumulate off (DabParams::accumulate): where each vertex stood when this stroke first reached it (capStamp_ = the stroke that
    // wrote it) and the largest single-dab move it has had since; the stroke keeps it within that of its start. Freed by endStroke.
    void capToSingleDab(const Mesh& mesh, std::vector<glm::vec3>& d);
    std::vector<uint32_t> capStamp_;
    std::vector<glm::vec3> capStart_;
    std::vector<float> capMax_;

    // Layer brush: per-stroke height already applied to each vertex.
    void prepareLayer(const Mesh& mesh, float height);
    std::vector<uint32_t> layerStamp_;
    std::vector<float> layerDone_;
    std::vector<glm::vec3> layerDir_;
    // Layer with one mirror plane: both copies of a dab ask for their heights first, then each vertex moves once, to the greater one, along each copy's
    // own first direction there (layerDir_ the first copy's, layerDir2_ the second's; 0: not reached yet), mixed by their heights (finishLayer).
    // One after the other, the side of the copy that came first kept that copy's direction right across the middle, and where its reach ended the
    // other's began: teeth and a stepped line on one half of the stroke only.
    std::vector<glm::vec3> layerDir2_;
    struct LayerCopy {
        int copy = 0; // (0: the pen's own, 1: its mirror image. One that reaches nothing has no entry)
        std::vector<uint32_t> verts;
        std::vector<float> height;   // (where the copies may meet; signed: what this dab asks for)
        std::vector<glm::vec3> move; // (where they cannot: worked out already)
        glm::vec3 dir{0.0f};
    };
    LayerCopy layerCopies_[2]; // (this dab's, layerUsed_ of them; the lists keep their memory from dab to dab)
    size_t layerUsed_ = 0;
    bool layerWaits_ = false;
    bool layerInTurn_ = false; // (the stroke began with Dynamic on: the copies stay one after the other, as they were; decided once a stroke)
    bool layerPair_ = false; // (one mirror plane: each copy keeps its own direction, whether they meet or not)
    std::vector<uint32_t> layerLeaves_, layerSlot_; // (layerSlot_: by mesh vertex, its place in the second copy's list; ~0u between dabs)
    void finishLayer(Mesh& mesh, BVH& bvh);
    uint32_t layerEpoch_ = 0;
    uint64_t layerSeenStroke_ = 0;
    float layerHeight_ = 0.0f;

public:
    // Mask brush (Ctrl in the app; defined in Masking.cpp): raises the mask
    // under the brush towards 1, or lowers it towards 0 when p.invert is set.
    // Ignores the existing mask (it edits it) but skips hidden vertices.
    void dabMask(Mesh& mesh, const BVH& bvh, const DabParams& p, Symmetry sym);
};

} // namespace sf
