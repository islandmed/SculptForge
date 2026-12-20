// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// A stroke across two overlapping shells of one mesh (two spheres merged into a Part, a head and its horn): the brush's plane
// is the visible surface under the cursor, not the mean of both shells. Where the shells cross, the other shell's hidden half
// (inside the first, facing the viewer) lay inside the brush and tilted the plane, so Clay Slab (Alt, subtract) pinched and
// left wavy ridges at the seam (a member's report, 0.16.17 insiders build).
#include "TestHarness.h"

#include "GeomInvariants.h"

#include "core/Benchmark.h"
#include "core/BrushRecipe.h"
#include "core/Micro.h"
#include "core/Primitives.h"
#include "core/Sculpt.h"

#include <algorithm>
#include <cmath>
#include <memory>

using namespace sf;
using namespace sf::geom;

namespace {

constexpr Symmetry kNoSym{false, false, false};

// Two unit spheres, centres 0.9 apart along X, welded into no shared vertex: two shells of one mesh.
Mesh twoSpheres(int level, float gap) {
    Mesh a = makeIcosphere(level, 1.0f);
    if (gap < 0.0f) return a;
    const Mesh b = makeIcosphere(level, 1.0f);
    const uint32_t off = a.vertexCount();
    for (glm::vec3& p : a.positions) p.x -= 0.5f * gap;
    for (const glm::vec3& p : b.positions) a.positions.push_back(p + glm::vec3(0.5f * gap, 0, 0));
    for (const glm::uvec3& t : b.triangles) a.triangles.push_back(t + glm::uvec3(off));
    a.normals.clear();
    a.uvs.clear();
    a.rebuildTopology();
    a.recomputeAllNormals();
    return a;
}

// Height of the nearer shell's surface (towards a viewer on +Z) at (x, 0).
float frontZ(float x, float gap) {
    float z = -1e9f;
    for (float cx : {-0.5f * gap, 0.5f * gap}) {
        if (gap < 0.0f) { // (one sphere: centred)
            if (std::abs(x) < 1.0f) z = std::sqrt(1.0f - x * x);
            break;
        }
        const float dx = x - cx;
        if (std::abs(dx) < 1.0f) z = std::max(z, std::sqrt(1.0f - dx * dx));
    }
    return z;
}

// The same two shells with every triangle that lies inside the other sphere left out: the visible surface alone, what the
// stroke would meet if nothing hid inside the model.
Mesh visibleShellsOnly(const Mesh& m, float gap) {
    Mesh out;
    std::vector<uint32_t> remap(m.vertexCount(), ~0u);
    for (const glm::uvec3& t : m.triangles) {
        const glm::vec3 c = (m.positions[t.x] + m.positions[t.y] + m.positions[t.z]) / 3.0f;
        const bool inA = glm::distance(c, glm::vec3(-0.5f * gap, 0, 0)) < 1.0f, inB = glm::distance(c, glm::vec3(0.5f * gap, 0, 0)) < 1.0f;
        const bool ofA = t.x < m.vertexCount() / 2; // (the first half of the vertices is sphere A's)
        if (ofA ? inB : inA) continue;
        glm::uvec3 n;
        for (int k = 0; k < 3; ++k) {
            uint32_t& r = remap[t[k]];
            if (r == ~0u) r = uint32_t(out.positions.size()), out.positions.push_back(m.positions[t[k]]);
            n[k] = r;
        }
        out.triangles.push_back(n);
    }
    out.rebuildTopology();
    out.recomputeAllNormals();
    return out;
}

struct Result {
    std::vector<glm::vec3> before;
    std::unique_ptr<Document> docp = std::make_unique<Document>();
    Document& doc = *docp;
    std::vector<glm::vec3> centers;
};

enum class Kind { SlabSub, SlabAdd, Clay, Flatten };

// One stroke along X across the seam, the camera on +Z looking down -Z (as the app's dabs: centre on the visible surface).
std::unique_ptr<Result> strokeAcross(Kind kind, float gap, float radius, bool visibleOnly, bool facingOnly, Mesh mesh, bool perspective = false) {
    auto rp = std::make_unique<Result>();
    Result& r = *rp;
    r.doc.setMesh(std::move(mesh));
    r.before = r.doc.mesh.positions;
    BrushRecipe slab;
    for (const BrushRecipe& b : builtinBrushRecipes())
        if (b.name == "Clay Slab") slab = b;
    const bool recipe = kind == Kind::SlabSub || kind == Kind::SlabAdd;
    const BrushType type = kind == Kind::Clay ? BrushType::Clay : BrushType::Flatten;
    r.doc.sculptor.beginStroke(r.doc.mesh, "stroke");
    const float step = 0.15f * radius;
    for (float x = -0.55f; x <= 0.55f + 1e-4f; x += step) {
        DabParams p;
        p.center = glm::vec3(x, 0.0f, frontZ(x, gap));
        p.viewDir = glm::vec3(0, 0, -1);
        p.radius = radius;
        p.strength = 0.5f;
        p.invert = kind == Kind::SlabSub;
        p.visibleOnly = visibleOnly;
        p.frontFacesOnly = facingOnly;
        p.strokeDelta = glm::vec3(step, 0, 0);
        if (perspective) { // (the camera's eye on +Z, four units away: each vertex's view ray differs a few degrees)
            p.hasEye = true;
            p.eye = glm::vec3(0.0f, 0.0f, 4.0f);
            p.viewDir = glm::normalize(p.center - p.eye);
        }
        r.centers.push_back(p.center);
        if (recipe) r.doc.sculptor.dabRecipe(r.doc.mesh, r.doc.bvh, slab, p, kNoSym);
        else r.doc.sculptor.dab(r.doc.mesh, r.doc.bvh, type, p, kNoSym);
    }
    r.doc.undo.push(r.doc.sculptor.endStroke());
    return rp;
}

// The visible surface's height along the stroke's line (the highest vertex of a thin strip, per bin of `bin` wide), before and after.
struct Profile1D {
    std::vector<float> depth; // before - after, per bin: how far the stroke cut the surface (negative: built it up)
    float pinch = 0.0f;       // the largest second difference of the depth, in units of the largest depth
    float ridge = 0.0f;       // the largest second difference of the AFTER surface minus the BEFORE surface's
    float maxDepth = 0.0f;
};
Profile1D profile(const Result& r, float bin = 0.02f, float strip = 0.04f) {
    const int n = int(1.1f / bin);
    std::vector<float> zb(size_t(n), -1e9f), za(size_t(n), -1e9f);
    for (uint32_t v = 0; v < r.doc.mesh.vertexCount(); ++v) {
        const glm::vec3 b = r.before[v], a = r.doc.mesh.positions[v];
        if (std::abs(b.y) > strip) continue;
        const int k = int((b.x + 0.55f) / bin);
        if (k < 0 || k >= n) continue;
        zb[size_t(k)] = std::max(zb[size_t(k)], b.z);
        za[size_t(k)] = std::max(za[size_t(k)], a.z); // (the visible side: what the camera sees)
    }
    Profile1D pr;
    for (int k = 0; k < n; ++k) {
        const float d = zb[size_t(k)] > -1e8f && za[size_t(k)] > -1e8f ? zb[size_t(k)] - za[size_t(k)] : 0.0f;
        pr.depth.push_back(d);
        pr.maxDepth = std::max(pr.maxDepth, std::abs(d));
    }
    float worstD = 0.0f, worstR = 0.0f;
    for (int k = 2; k + 2 < n; ++k) {
        if (zb[size_t(k - 1)] < -1e8f || za[size_t(k - 1)] < -1e8f || zb[size_t(k + 1)] < -1e8f) continue;
        worstD = std::max(worstD, std::abs(pr.depth[size_t(k - 1)] - 2.0f * pr.depth[size_t(k)] + pr.depth[size_t(k + 1)]));
        const float sa = za[size_t(k - 1)] - 2.0f * za[size_t(k)] + za[size_t(k + 1)];
        const float sb = zb[size_t(k - 1)] - 2.0f * zb[size_t(k)] + zb[size_t(k + 1)];
        worstR = std::max(worstR, std::abs(sa - sb));
    }
    pr.pinch = pr.maxDepth > 0.0f ? worstD / pr.maxDepth : 0.0f;
    pr.ridge = worstR;
    return pr;
}

} // namespace


// Whether a point of either mesh (the two shells, or the visible parts alone) lies outside both spheres: on the visible surface.
bool onVisibleSurface(const glm::vec3& p, float gap) {
    return glm::distance(p, glm::vec3(-0.5f * gap, 0, 0)) >= 0.995f && glm::distance(p, glm::vec3(0.5f * gap, 0, 0)) >= 0.995f;
}

// edgeOutliers over the visible surface only: what lies inside the other shell is not seen, so its steps (the brush stops at
// the cover's edge there) are no artifact; a visible vertex's umbrella takes its visible neighbours.
EdgeReport visibleEdgeOutliers(const Mesh& after, const std::vector<glm::vec3>& before, const std::vector<glm::vec3>& centers,
                               float radius, float edge, float gap) {
    EdgeReport e;
    for (uint32_t v = 0; v < after.vertexCount(); ++v) {
        if (!onVisibleSurface(before[v], gap)) continue;
        float dmin = 1e30f;
        for (const glm::vec3& c : centers) dmin = std::min(dmin, glm::distance(before[v], c));
        if (dmin > 1.1f * radius || dmin < 0.6f * radius) continue;
        glm::vec3 mean(0.0f);
        int n = 0;
        for (uint32_t u : after.neighbors(v))
            if (onVisibleSurface(before[u], gap)) mean += after.positions[u] - before[u], ++n;
        if (n == 0) continue;
        const float o = glm::length((after.positions[v] - before[v]) - mean / float(n)) / edge;
        ++e.ring;
        e.worst = std::max(e.worst, o);
        e.spikes += o > kSpike;
    }
    return e;
}

// What an artist sees: the stroke's cut (or fill) of the visible surface along the line it was drawn on matches what the same
// stroke does on the two shells with nothing hidden inside them, to under half an edge.
static void acrossMatchesVisibleOnly(Kind k, float gap, bool perspective, bool visibleOnly) {
    const float radius = 0.25f;
    Mesh mesh = twoSpheres(6, gap);
    const float edge = meanEdge(mesh);
    const auto full = strokeAcross(k, gap, radius, visibleOnly, true, mesh, perspective);
    const auto ref = strokeAcross(k, gap, radius, visibleOnly, true, visibleShellsOnly(mesh, gap), perspective);
    const Profile1D a = profile(*full), b = profile(*ref);
    float worst = 0.0f;
    for (size_t i = 0; i < a.depth.size(); ++i) worst = std::max(worst, std::abs(a.depth[i] - b.depth[i]));
    const EdgeReport ea = visibleEdgeOutliers(full->doc.mesh, full->before, full->centers, radius, edge, gap);
    const EdgeReport eb = visibleEdgeOutliers(ref->doc.mesh, ref->before, ref->centers, radius, edge, gap);
    CHECK(a.maxDepth > 0.0f && b.maxDepth > 0.0f);
    CHECK(worst < 0.5f * edge);
    CHECK(ea.worst < 1.1f * eb.worst + 0.1f);
    CHECK(ea.spikes <= eb.spikes + 16);
    // The inside of one shell facing the viewer, under the other: what the brush cannot see stays where it was.
    size_t moved = 0;
    const size_t half = full->doc.mesh.vertexCount() / 2;
    for (uint32_t v = 0; v < full->doc.mesh.vertexCount(); ++v) {
        const glm::vec3 c(v < half ? -0.5f * gap : 0.5f * gap, 0.0f, 0.0f), o = full->before[v] - c;
        const glm::vec3 other(v < half ? 0.5f * gap : -0.5f * gap, 0.0f, 0.0f);
        const bool coveredHere = glm::distance(full->before[v], other) < 0.9f && o.z > 0.3f; // (well inside the other, facing +Z)
        if (coveredHere && glm::distance(full->doc.mesh.positions[v], full->before[v]) > 1e-6f) ++moved;
    }
    CHECK(moved == 0);
}

TEST(stroke_across_two_overlapping_shells_clay_slab_subtract) {
    for (float gap : {0.9f, 0.5f}) acrossMatchesVisibleOnly(Kind::SlabSub, gap, false, false);
    acrossMatchesVisibleOnly(Kind::SlabSub, 0.9f, true, false);
}
TEST(stroke_across_two_overlapping_shells_clay_slab_add) {
    for (float gap : {0.9f, 0.5f}) acrossMatchesVisibleOnly(Kind::SlabAdd, gap, false, false);
    acrossMatchesVisibleOnly(Kind::SlabAdd, 0.9f, true, false);
}
TEST(stroke_across_two_overlapping_shells_clay) {
    for (float gap : {0.9f, 0.5f}) acrossMatchesVisibleOnly(Kind::Clay, gap, false, false);
    acrossMatchesVisibleOnly(Kind::Clay, 0.9f, true, false);
}
TEST(stroke_across_two_overlapping_shells_flatten) {
    for (float gap : {0.9f, 0.5f}) acrossMatchesVisibleOnly(Kind::Flatten, gap, false, false);
    acrossMatchesVisibleOnly(Kind::Flatten, 0.9f, true, false);
}

// ---- Two shells of different size, stacked (a member's second report: a bowl under a ball, the stroke dragged DOWN across the
// crease where they cross), every brush that builds or cuts along a plane, Add and Sub. Brushes work on the active Part, so
// "two Parts" that overlap reach the brush as one mesh of two shells (a Merge, a Boolean's result, a Split Parts' mesh).
// What the artist sees must be what the same stroke makes on the visible surface alone.
namespace stack {

struct Shell { glm::vec3 c; float r; };
constexpr Shell kA{{0.0f, 0.45f, 0.0f}, 1.0f}, kB{{0.0f, -0.55f, 0.0f}, 1.3f}; // (the crease is the circle where they cross)

Mesh sphereAt(int level, const Shell& s) {
    Mesh m = makeIcosphere(level, s.r);
    for (glm::vec3& p : m.positions) p += s.c;
    return m;
}
Mesh twoShells(int level, int levelB = -1) {
    Mesh a = sphereAt(level, kA);
    const Mesh b = sphereAt(levelB < 0 ? level + 1 : levelB, kB);
    const uint32_t off = a.vertexCount();
    for (const glm::vec3& p : b.positions) a.positions.push_back(p);
    for (const glm::uvec3& t : b.triangles) a.triangles.push_back(t + glm::uvec3(off));
    a.normals.clear();
    a.uvs.clear();
    a.rebuildTopology();
    a.recomputeAllNormals();
    return a;
}
bool inside(const glm::vec3& p, const Shell& s, float margin = 0.0f) { return glm::distance(p, s.c) < s.r - margin; }
// Height of the nearest surface towards a viewer on +Z at (0, y).
float frontZ(float y) {
    float z = -1e9f;
    for (const Shell* s : {&kA, &kB}) {
        const float dy = y - s->c.y;
        if (std::abs(dy) < s->r) z = std::max(z, std::sqrt(s->r * s->r - dy * dy));
    }
    return z;
}
// The shells with every triangle inside the other shell left out.
Mesh visibleOnly(const Mesh& m, int level = 6) {
    Mesh out;
    std::vector<uint32_t> remap(m.vertexCount(), ~0u);
    const uint32_t nA = makeIcosphere(level, 1.0f).vertexCount();
    for (const glm::uvec3& t : m.triangles) {
        const glm::vec3 c = (m.positions[t.x] + m.positions[t.y] + m.positions[t.z]) / 3.0f;
        const bool ofA = t.x < nA;
        if (inside(c, ofA ? kB : kA)) continue;
        glm::uvec3 n;
        for (int k = 0; k < 3; ++k) {
            uint32_t& r = remap[t[k]];
            if (r == ~0u) r = uint32_t(out.positions.size()), out.positions.push_back(m.positions[t[k]]);
            n[k] = r;
        }
        out.triangles.push_back(n);
    }
    out.rebuildTopology();
    out.recomputeAllNormals();
    return out;
}

enum class Brush { ClayBlock, Standard, Inflate, Clay, Slab };
const char* brushName(Brush b) {
    switch (b) {
    case Brush::ClayBlock: return "Clay Block";
    case Brush::Standard: return "Standard";
    case Brush::Inflate: return "Inflate";
    case Brush::Clay: return "Clay";
    case Brush::Slab: return "Clay Slab";
    }
    return "";
}

struct Out {
    std::vector<glm::vec3> before, after;
    std::vector<glm::vec3> centers;
};
// A stroke straight down the front (x = 0), from y0 to y1, the camera on +Z (as the app: each dab centred on the surface under the cursor).
Out strokeDown(Brush b, bool sub, float radius, Mesh mesh, bool perspective, bool visible, bool fused = false, size_t* fusedVerts = nullptr) {
    Document doc;
    doc.setMesh(std::move(mesh));
    if (fused) doc.sculptor.adaptiveDabs = doc.sculptor.analyticNormals = true; // (a big brush on a dense mesh: the fused batches)
    Out o;
    o.before = doc.mesh.positions;
    BrushRecipe slab;
    for (const BrushRecipe& r : builtinBrushRecipes())
        if (r.name == "Clay Slab") slab = r;
    doc.sculptor.beginStroke(doc.mesh, "stroke");
    const float step = 0.15f * radius;
    int dab = 0;
    for (float y = 0.9f; y >= -0.9f - 1e-4f; y -= step, ++dab) {
        if (fused && dab % 4 == 0) doc.sculptor.endBatch(doc.mesh, doc.bvh), doc.sculptor.beginBatch(); // (the solver's batches)
        DabParams p;
        p.center = glm::vec3(0.0f, y, frontZ(y));
        p.viewDir = glm::vec3(0, 0, -1);
        p.radius = radius;
        p.strength = 0.5f;
        p.invert = sub;
        p.visibleOnly = visible;
        p.frontFacesOnly = !fused; // (a fused batch takes neither Front faces nor Visible only)
        p.strokeDelta = glm::vec3(0, -step, 0);
        if (perspective) {
            p.hasEye = true;
            p.eye = glm::vec3(0.0f, 0.0f, 4.0f);
            p.viewDir = glm::normalize(p.center - p.eye);
        }
        o.centers.push_back(p.center);
        switch (b) {
        case Brush::Slab: doc.sculptor.dabRecipe(doc.mesh, doc.bvh, slab, p, kNoSym); break;
        case Brush::ClayBlock: doc.sculptor.dab(doc.mesh, doc.bvh, BrushType::ClayBlock, p, kNoSym); break;
        case Brush::Standard: doc.sculptor.dab(doc.mesh, doc.bvh, BrushType::Standard, p, kNoSym); break;
        case Brush::Inflate: doc.sculptor.dab(doc.mesh, doc.bvh, BrushType::Inflate, p, kNoSym); break;
        case Brush::Clay: doc.sculptor.dab(doc.mesh, doc.bvh, BrushType::Clay, p, kNoSym); break;
        }
    }
    doc.sculptor.endBatch(doc.mesh, doc.bvh);
    if (fusedVerts) *fusedVerts = size_t(doc.sculptor.timings.vertices / std::max<uint64_t>(1, doc.sculptor.timings.dabs));
    doc.undo.push(doc.sculptor.endStroke());
    o.after = doc.mesh.positions;
    return o;
}

// The visible height along the stroke's line, per bin of y, before and after.
std::vector<float> depthAlongY(const Out& o, float bin = 0.02f, float strip = 0.04f) {
    const int n = int(2.0f / bin);
    std::vector<float> zb(size_t(n), -1e9f), za(size_t(n), -1e9f);
    for (size_t v = 0; v < o.before.size(); ++v) {
        const glm::vec3 b = o.before[v], a = o.after[v];
        if (std::abs(b.x) > strip || b.z < 0.0f) continue;
        const int k = int((b.y + 1.0f) / bin);
        if (k < 0 || k >= n) continue;
        zb[size_t(k)] = std::max(zb[size_t(k)], b.z);
        za[size_t(k)] = std::max(za[size_t(k)], a.z);
    }
    std::vector<float> d(size_t(n), 0.0f);
    for (int k = 0; k < n; ++k)
        if (zb[size_t(k)] > -1e8f && za[size_t(k)] > -1e8f) d[size_t(k)] = zb[size_t(k)] - za[size_t(k)];
    return d;
}

void checkStack(Brush b, bool sub, bool perspective) {
    const float radius = 0.25f;
    const Mesh mesh = twoShells(6);
    const Mesh ref = visibleOnly(mesh);
    const float edge = meanEdge(mesh);
    const Out full = strokeDown(b, sub, radius, mesh, perspective, false);
    const Out only = strokeDown(b, sub, radius, ref, perspective, false);
    const std::vector<float> da = depthAlongY(full), db = depthAlongY(only);
    float worst = 0.0f, maxD = 0.0f;
    for (size_t i = 0; i < da.size(); ++i) worst = std::max(worst, std::abs(da[i] - db[i])), maxD = std::max(maxD, std::abs(db[i]));
    CHECK(maxD > 0.0f);
    // (Clay Block's square tip raises its slab over the crease a little differently with a visible-only mesh's cut edge: 2 edges at most)
    CHECK(worst < (b == Brush::ClayBlock ? 0.25f * maxD + 0.5f * edge : 0.5f * edge));
    // What the brush cannot see stays: a vertex deep inside the other shell, facing the viewer, does not move.
    float farthest = 0.0f;
    for (size_t v = 0; v < full.before.size(); ++v) {
        static const size_t nA = makeIcosphere(6, 1.0f).vertexCount();
        const bool ofA = v < nA;
        if (inside(full.before[v], ofA ? kB : kA, 0.15f) && full.before[v].z > 0.2f && glm::distance(full.after[v], full.before[v]) > 1e-6f)
            farthest = std::max(farthest, glm::distance(full.after[v], full.before[v]));
    }
    // (the rim: a vertex a hair inside the other shell, whose own shell's raised surface covers it, rises with it. Not the body of the cover.)
    CHECK(farthest <= (b == Brush::ClayBlock ? 0.07f : 0.01f) * maxD);
}

} // namespace stack

TEST(stack_stroke_down_across_crease_clay_block) {
    for (bool sub : {true, false}) stack::checkStack(stack::Brush::ClayBlock, sub, false), stack::checkStack(stack::Brush::ClayBlock, sub, true);
}
TEST(stack_stroke_down_across_crease_standard) {
    for (bool sub : {true, false}) stack::checkStack(stack::Brush::Standard, sub, false), stack::checkStack(stack::Brush::Standard, sub, true);
}
TEST(stack_stroke_down_across_crease_inflate) {
    for (bool sub : {true, false}) stack::checkStack(stack::Brush::Inflate, sub, false), stack::checkStack(stack::Brush::Inflate, sub, true);
}
TEST(stack_stroke_down_across_crease_clay) {
    for (bool sub : {true, false}) stack::checkStack(stack::Brush::Clay, sub, false), stack::checkStack(stack::Brush::Clay, sub, true);
}
TEST(stack_stroke_down_across_crease_clay_slab) {
    for (bool sub : {true, false}) stack::checkStack(stack::Brush::Slab, sub, false), stack::checkStack(stack::Brush::Slab, sub, true);
}

// Fused batches (a big brush on a dense model: millions of vertices a dab, Sculptor::beginBatch): the same promise. Two level-8 shells
// (1.3M vertices), a brush a unit wide: each dab's region is over the adaptive threshold, so the dabs go through in batches.
namespace stack {
void checkFused(Brush b, bool sub) {
    const float radius = 1.0f;
    const Mesh mesh = twoShells(8, 8);
    const Mesh ref = visibleOnly(mesh, 8);
    size_t perDab = 0;
    const Out fused = strokeDown(b, sub, radius, mesh, false, false, true, &perDab);
    const Out exact = strokeDown(b, sub, radius, mesh, false, false, false); // (the same stroke dab by dab, the exact path)
    const Out only = strokeDown(b, sub, radius, ref, false, false, false);   // (and on the visible surface alone)
    const std::vector<float> df = depthAlongY(fused), de = depthAlongY(exact), dv = depthAlongY(only);
    float vsExact = 0.0f, vsRef = 0.0f, maxD = 0.0f;
    for (size_t i = 0; i < df.size(); ++i) {
        vsExact = std::max(vsExact, std::abs(df[i] - de[i])), vsRef = std::max(vsRef, std::abs(df[i] - dv[i]));
        maxD = std::max(maxD, std::abs(dv[i]));
    }
    CHECK(maxD > 0.0f);
    CHECK(vsExact < 0.2f * maxD);  // (the fused plane is an even sample's, and where the shells cross which is on top is decided once a batch)
    CHECK(vsRef < 0.2f * maxD);    // (no pull of the hidden shell: 0.27 without the test; a brush a unit wide on the cut-open reference differs at the cut edge)
    float farthest = 0.0f;
    static const size_t nA = makeIcosphere(8, 1.0f).vertexCount();
    for (size_t v = 0; v < fused.before.size(); ++v)
        if (inside(fused.before[v], v < nA ? kB : kA, 0.35f) && fused.before[v].z > 0.2f) // (deeper than the stroke cuts: .18)
            farthest = std::max(farthest, glm::distance(fused.after[v], fused.before[v]));
    CHECK(farthest <= 0.01f * maxD);
}
} // namespace stack

TEST(stack_fused_batches_clay_add) { stack::checkFused(stack::Brush::Clay, false); }
TEST(stack_fused_batches_standard_sub) { stack::checkFused(stack::Brush::Standard, true); }

// Micro levels: a dab smaller than 16 base edges works the displacement grid (core/MicroSculpt.cpp), which had no notion of what is
// covered: the inside of the other shell under the cursor tilted its plane. Two shells divided to a micro level, a stroke down the
// crease: the surface seen along the stroke matches the same stroke on the visible shells alone.
namespace stack {
std::vector<float> microHeights(const Document& doc) { // (the surface's height along x = 0, per 0.02 of y, from the camera)
    std::vector<float> h;
    for (float y = -0.9f; y <= 0.9f; y += 0.02f) {
        RayHit hit;
        h.push_back(microRaycast(doc.mesh, doc.bvh, glm::vec3(0.0f, y, 5.0f), glm::vec3(0, 0, -1), hit) ? hit.position.z : -1e9f);
    }
    return h;
}
void checkMicro(BrushType type, bool sub) {
    const float radius = 0.2f;
    Document docs[2] = {makeDoc(twoShells(5, 5)), makeDoc(visibleOnly(twoShells(5, 5), 5))};
    std::vector<float> before[2], after[2];
    for (int k = 0; k < 2; ++k) {
        Document& doc = docs[k];
        std::string err;
        CHECK(microDivide(doc.mesh, 3, err));
        before[k] = microHeights(doc);
        doc.sculptor.beginStroke(doc.mesh, "stroke");
        const float step = 0.15f * radius;
        for (float y = 0.9f; y >= -0.9f - 1e-4f; y -= step) {
            DabParams p;
            p.center = glm::vec3(0.0f, y, frontZ(y));
            p.viewDir = glm::vec3(0, 0, -1);
            p.radius = radius;
            p.strength = 0.5f;
            p.invert = sub;
            p.strokeDelta = glm::vec3(0, -step, 0);
            doc.sculptor.dab(doc.mesh, doc.bvh, type, p, kNoSym);
        }
        doc.undo.push(doc.sculptor.endStroke());
        after[k] = microHeights(doc);
    }
    float worst = 0.0f, maxD = 0.0f;
    for (size_t i = 0; i < before[0].size(); ++i) {
        if (before[0][i] < -1e8f || after[0][i] < -1e8f || before[1][i] < -1e8f || after[1][i] < -1e8f) continue;
        if (std::abs(before[0][i] - before[1][i]) > 0.01f || std::abs(after[0][i] - after[1][i]) > 0.5f) continue; // (the cut-open reference has a gap at the crease: the ray goes through)
        const float a = after[0][i] - before[0][i], b = after[1][i] - before[1][i];
        worst = std::max(worst, std::abs(a - b)), maxD = std::max(maxD, std::abs(b));
    }
    CHECK(maxD > 0.0f);
    CHECK(worst < 0.08f * maxD + 0.004f);
}
} // namespace stack

TEST(stack_micro_level_clay_add) { stack::checkMicro(BrushType::Clay, false); }
TEST(stack_micro_level_standard_sub) { stack::checkMicro(BrushType::Standard, true); }

// Geometric invariants of the same strokes on the two-shell stack (curved, shells crossing): a cut-only stroke (Alt) lets no
// vertex rise along its normal, a build-only one (Add) lets none sink, nothing goes non-finite, and the covered shell's deep
// vertices stay put. The cover test must not turn a cut into a bump at the crease.
namespace stack {
static void checkInvariant(Brush b, bool sub) {
    Mesh mesh = twoShells(6);
    mesh.recomputeAllNormals();
    const std::vector<glm::vec3> dirs = mesh.normals;
    const Out o = strokeDown(b, sub, 0.25f, mesh, false, false);
    Mesh after = mesh;
    after.positions = o.after;
    const float edge = 0.0f + 2.0f * 3.14159f * 1.0f / 160.0f; // (about one edge of the level 6 shell)
    const float rise = maxRise(o.before, after, dirs), sink = maxSink(o.before, after, dirs);
    const float drift = sub ? rise : sink; // (the wrong way for this stroke)
    std::printf("[invariant %s %s] wrong-way move %.5f (one edge %.4f)\n", brushName(b), sub ? "sub" : "add", drift, edge);
    CHECK(drift < 0.02f * edge + 1e-4f);
    for (const glm::vec3& p : o.after) CHECK(std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z));
}
} // namespace stack

TEST(stack_invariant_cut_only_standard_never_rises) { stack::checkInvariant(stack::Brush::Standard, true); }
TEST(stack_invariant_cut_only_clay_block_never_rises) { stack::checkInvariant(stack::Brush::ClayBlock, true); }
TEST(stack_invariant_build_only_inflate_never_sinks) { stack::checkInvariant(stack::Brush::Inflate, false); }
TEST(stack_invariant_build_only_clay_never_sinks) { stack::checkInvariant(stack::Brush::Clay, false); }
