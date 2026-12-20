// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// A stroke across two overlapping shells of one mesh (two spheres merged into a Part, a head and its horn): the brush's plane
// is the visible surface under the cursor, not the mean of both shells. Where the shells cross, the other shell's hidden half
// (inside the first, facing the viewer) lay inside the brush and tilted the plane, so Clay Slab (Alt, subtract) pinched and
// left wavy ridges at the seam (a member's report, 0.16.17 insiders build).
#include "TestHarness.h"

#include "GeomInvariants.h"

#include "core/BrushRecipe.h"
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
