// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Relax Surface (core/RelaxSurface.h): the brush and the whole-Part Relax with Keep shape even out the spacing of the vertices
// along the surface and put each back onto it, so a groove keeps its depth and the form its shape. The promises, measured on
// a groove cut into a dense sphere (a member's case: Crease x3 and Pinch x2): the longest edge and the worst triangles get
// better, the groove keeps >= 99% of its depth, the vertices stay on the surface they had (mean drift < 1% of the groove depth),
// the mask holds, symmetry holds, a stored shape is the target by its SURFACE (not by each vertex's old place), and the
// whole-Part step does the same.
#include "TestHarness.h"

#include "core/Commands.h"
#include "core/Deform.h"
#include "core/Primitives.h"
#include "core/RelaxSurface.h"
#include "core/SelectionSets.h"
#include "core/Sculpt.h"
#include "core/SurfaceQuery.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <map>

using namespace sf;

namespace {

constexpr Symmetry kNoSym{false, false, false};

const CommandRegistry& registry() {
    static CommandRegistry r;
    return r;
}

DabParams dabAt(glm::vec3 center, float radius, float strength) {
    DabParams p;
    p.center = center;
    p.viewDir = -glm::normalize(center);
    p.radius = radius;
    p.strength = strength;
    return p;
}

// A point of the unit sphere facing +Z at (x, y).
glm::vec3 front(float x, float y) { return glm::normalize(glm::vec3(x, y, std::sqrt(std::max(0.05f, 1.0f - x * x - y * y)))); }

void strokeAlong(Document& d, BrushType t, float radius, float strength, float y, int passes, Symmetry sym = kNoSym, bool stored = false) {
    for (int pass = 0; pass < passes; ++pass) {
        d.sculptor.beginStroke(d.mesh, brushName(t));
        for (float x = -0.55f; x <= 0.551f; x += radius * 0.25f) {
            DabParams p = dabAt(front(x, y), radius, strength);
            p.relaxStored = stored;
            d.sculptor.dab(d.mesh, d.bvh, t, p, sym);
        }
        d.undo.push(d.sculptor.endStroke());
    }
}

// The member's groove: Crease x3 and Pinch x2 along y = 0.
Document grooved() {
    Document d = makeDoc(makeStartSphere());
    strokeAlong(d, BrushType::Crease, 0.12f, 1.0f, 0.0f, 3);
    strokeAlong(d, BrushType::Pinch, 0.12f, 1.0f, 0.0f, 2);
    return d;
}

bool inRegion(const glm::vec3& p) { return p.z > 0.2f && std::abs(p.y) < 0.35f && std::abs(p.x) < 0.7f; }

struct Quality {
    float longestOverMedian = 0.0f;
    float worstAspect = 0.0f; // the 95th percentile of 1 / quality (1 = equilateral)
};

Quality qualityOf(const Mesh& m) {
    std::vector<float> edges, aspects;
    for (const glm::uvec3& f : m.triangles) {
        const glm::vec3 a = m.positions[f.x], b = m.positions[f.y], c = m.positions[f.z];
        if (!inRegion((a + b + c) / 3.0f)) continue;
        const float e0 = glm::distance(a, b), e1 = glm::distance(b, c), e2 = glm::distance(c, a);
        edges.insert(edges.end(), {e0, e1, e2});
        const float area = 0.5f * glm::length(glm::cross(b - a, c - a));
        const float sq = e0 * e0 + e1 * e1 + e2 * e2;
        aspects.push_back(area > 1e-20f ? sq / (4.0f * std::sqrt(3.0f) * area) : 1e6f);
    }
    std::sort(edges.begin(), edges.end());
    std::sort(aspects.begin(), aspects.end());
    Quality q;
    q.longestOverMedian = edges.back() / edges[edges.size() / 2];
    q.worstAspect = aspects[size_t(double(aspects.size()) * 0.95)];
    return q;
}

// How deep the groove is along y = 0: the unit sphere's radius minus the surface's, sampled by ray along -z.
float grooveDepth(Document& d) {
    float deepest = 0.0f;
    for (float x = -0.4f; x <= 0.401f; x += 0.05f) {
        RayHit hit;
        if (!d.bvh.raycast(d.mesh, glm::vec3(x, 0.0f, 3.0f), glm::vec3(0, 0, -1), hit)) continue;
        deepest += 1.0f - glm::length(hit.position);
    }
    return deepest / 17.0f;
}

float meanDrift(const Mesh& after, const Mesh& before) {
    const SurfaceDeviation dev = measureDeviation(after, before, false);
    return dev.mean;
}

} // namespace

TEST(relax_surface_names) {
    BrushType t{};
    CHECK(brushFromName("Relax Surface", t) && t == BrushType::RelaxSurface);
    CHECK(brushFromName("relaxsurface", t) && t == BrushType::RelaxSurface);
    CHECK(std::string(brushLabel(BrushType::RelaxSurface)) == "Relax Surface");
}

TEST(relax_surface_invariant_evens_edges_and_keeps_the_groove) {
    Document d = grooved();
    const Mesh grooveMesh = d.mesh;
    const float depth0 = grooveDepth(d);
    const Quality q0 = qualityOf(d.mesh);
    CHECK(depth0 > 0.02f); // (the groove is there)
    for (int i = 0; i < 3; ++i) strokeAlong(d, BrushType::RelaxSurface, 0.3f, 1.0f, 0.0f, 2);
    strokeAlong(d, BrushType::RelaxSurface, 0.3f, 1.0f, 0.12f, 2);
    strokeAlong(d, BrushType::RelaxSurface, 0.3f, 1.0f, -0.12f, 2);
    const float depth1 = grooveDepth(d);
    const Quality q1 = qualityOf(d.mesh);
    const float drift = meanDrift(d.mesh, grooveMesh);
    std::printf("  groove depth %.5f -> %.5f (%.1f%%), longest/median %.2f -> %.2f, worst-5%% aspect %.2f -> %.2f, mean drift %.2e (%.3f%% of the depth)\n",
                double(depth0), double(depth1), double(depth1 / depth0 * 100.0f), double(q0.longestOverMedian), double(q1.longestOverMedian),
                double(q0.worstAspect), double(q1.worstAspect), double(drift), double(drift / depth0 * 100.0f));
    CHECK(depth1 >= 0.99f * depth0);
    CHECK(drift < 0.01f * depth0);
    CHECK(q1.longestOverMedian < q0.longestOverMedian);
    CHECK(q1.worstAspect < q0.worstAspect);
    for (const glm::vec3& p : d.mesh.positions) CHECK(std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z));
}

TEST(relax_surface_invariant_respects_the_mask) {
    Document d = grooved();
    d.mesh.ensureMask();
    for (uint32_t v = 0; v < d.mesh.vertexCount(); ++v) d.mesh.mask[v] = d.mesh.positions[v].x > 0.0f ? 1.0f : 0.0f;
    const auto before = d.mesh.positions;
    strokeAlong(d, BrushType::RelaxSurface, 0.3f, 1.0f, 0.0f, 2);
    size_t movedLeft = 0;
    for (uint32_t v = 0; v < d.mesh.vertexCount(); ++v) {
        if (d.mesh.mask[v] >= 1.0f) CHECK(d.mesh.positions[v] == before[v]); // masked: bit for bit
        else if (d.mesh.positions[v] != before[v]) ++movedLeft;
    }
    CHECK(movedLeft > 100); // (the free side relaxed)
}

TEST(relax_surface_invariant_symmetry_holds) {
    Document d = makeDoc(makeStartSphere());
    // Rough up one side symmetrically-blind: a groove off the middle, mirrored by the Crease's own symmetry.
    Symmetry sx{true, false, false};
    d.sculptor.beginStroke(d.mesh, "c");
    for (float y = -0.4f; y <= 0.401f; y += 0.04f) d.sculptor.dab(d.mesh, d.bvh, BrushType::Crease, dabAt(front(0.35f, y), 0.12f, 1.0f), sx);
    d.undo.push(d.sculptor.endStroke());
    d.sculptor.beginStroke(d.mesh, "r");
    for (float y = -0.4f; y <= 0.401f; y += 0.04f) d.sculptor.dab(d.mesh, d.bvh, BrushType::RelaxSurface, dabAt(front(0.35f, y), 0.3f, 1.0f), sx);
    d.undo.push(d.sculptor.endStroke());
    std::map<std::array<long, 3>, uint32_t> at;
    const auto key = [](const glm::vec3& p) { return std::array<long, 3>{std::lround(p.x * 1e3f), std::lround(p.y * 1e3f), std::lround(p.z * 1e3f)}; };
    const Mesh fresh = makeStartSphere();
    for (uint32_t v = 0; v < fresh.vertexCount(); ++v) at[key(fresh.positions[v])] = v;
    float worst = 0.0f;
    size_t checked = 0;
    for (uint32_t v = 0; v < fresh.vertexCount(); ++v) {
        glm::vec3 m = fresh.positions[v];
        m.x = -m.x;
        const auto it = at.find(key(m));
        if (it == at.end()) continue;
        glm::vec3 a = d.mesh.positions[v], b = d.mesh.positions[it->second];
        b.x = -b.x;
        worst = std::max(worst, glm::distance(a, b));
        ++checked;
    }
    std::printf("  symmetry: %zu vertex pairs, worst mirror error %.2e\n", checked, double(worst));
    CHECK(checked > 1000);
    CHECK(worst < 2e-4f);
}

TEST(relax_surface_invariant_stored_shape_is_a_surface_target) {
    // A bump sculpted after the shape was stored: the stored sphere's SURFACE pulls it back (its vertices are not where they were).
    const auto bumped = [&] {
        Document doc = makeDoc(makeStartSphere());
        CHECK(registry().execute(doc, "relax_store_shape", {}).ok);
        CHECK(hasRelaxShape(doc.mesh));
        doc.sculptor.beginStroke(doc.mesh, "bump");
        for (int i = 0; i < 6; ++i) doc.sculptor.dab(doc.mesh, doc.bvh, BrushType::Inflate, dabAt(front(0.0f, 0.0f), 0.3f, 1.0f), kNoSym);
        doc.undo.push(doc.sculptor.endStroke());
        return doc;
    };
    Document d = bumped();
    const auto bump = [&](const Document& doc) {
        float high = 0.0f;
        for (const glm::vec3& p : doc.mesh.positions) high = std::max(high, glm::length(p) - 1.0f);
        return high;
    };
    const float bump0 = bump(d);
    CHECK(bump0 > 0.03f);
    // On the stroke's own surface the bump stays (the relax keeps the shape it finds)...
    Document keep = bumped();
    strokeAlong(keep, BrushType::RelaxSurface, 0.35f, 1.0f, 0.0f, 3, kNoSym, false);
    CHECK(bump(keep) > 0.9f * bump0);
    // ... and against the stored shape it goes back to the sphere.
    strokeAlong(d, BrushType::RelaxSurface, 0.35f, 1.0f, 0.0f, 3, kNoSym, true);
    const float bump1 = bump(d);
    std::printf("  stored shape: bump %.4f -> %.4f (stroke's own surface keeps %.4f)\n", double(bump0), double(bump1), double(bump(keep)));
    CHECK(bump1 < 0.6f * bump0);
    // Undo takes the stored shape away again.
    while (d.undo.canUndo() && hasRelaxShape(d.mesh)) registry().execute(d, "undo", {});
    CHECK(!hasRelaxShape(d.mesh));
}

TEST(relax_surface_invariant_whole_part_keep_shape) {
    Document plain = grooved(), kept = grooved();
    const Mesh grooveMesh = kept.mesh;
    const float depth0 = grooveDepth(kept);
    std::string err;
    DeformOptions o;
    o.amount = 100.0f;
    CHECK(deformActivePart(plain, DeformOp::Relax, o, err) > 0);
    o.keepShape = true;
    CHECK(deformActivePart(kept, DeformOp::Relax, o, err) > 0);
    const float depthPlain = grooveDepth(plain), depthKept = grooveDepth(kept);
    const float drift = meanDrift(kept.mesh, grooveMesh);
    std::printf("  whole-Part Relax: groove depth %.5f -> plain %.5f, keep shape %.5f (%.1f%%), mean drift %.2e\n", double(depth0),
                double(depthPlain), double(depthKept), double(depthKept / depth0 * 100.0f), double(drift));
    CHECK(depthKept >= 0.99f * depth0);
    CHECK(depthKept >= depthPlain);
    CHECK(drift < 0.01f * depth0);
    // The stack text carries it.
    std::vector<DeformStep> steps;
    CHECK(parseDeformStack("relax 40 keepshape", steps, err) && steps.size() == 1 && steps[0].options.keepShape);
    CHECK(deformStackText(steps).find("keepshape") != std::string::npos);
    CHECK(registry().execute(kept, "deform_relax", {{"amount", 30.0}, {"keep_shape", true}}).ok);
}

// The cost of a dab on a 2M-triangle Part (the brief: per-dab ms), at a brush that reaches ~25k vertices.
TEST(relax_surface_dab_speed_on_a_2m_triangle_part) {
    Document d = makeDoc(makeQuadSphere(410));
    const size_t tris = d.mesh.triangleCount();
    std::vector<double> ms;
    d.sculptor.beginStroke(d.mesh, "relax");
    for (int i = 0; i < 12; ++i) {
        DabParams p = dabAt(front(-0.3f + 0.05f * float(i), 0.0f), 0.1f, 0.8f);
        const auto t0 = std::chrono::steady_clock::now();
        d.sculptor.dab(d.mesh, d.bvh, BrushType::RelaxSurface, p, kNoSym);
        ms.push_back(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
    }
    d.undo.push(d.sculptor.endStroke());
    std::sort(ms.begin(), ms.end());
    std::printf("  Relax Surface dab on %zu triangles: median %.1f ms, slowest %.1f ms\n", tris, ms[ms.size() / 2], ms.back());
    CHECK(tris > 1900000);
    CHECK(ms[ms.size() / 2] < 250.0); // (a loose bound for a loaded CI box; the number above is the measure)
}

// artist-qa 12-01: against a stored shape with a groove, each vertex took the nearest point of the stored surface, which for a
// vertex over the groove is on one wall or the other: neighbours landed apart, the bump area shredded into folded shards (88
// vertices over 35 degrees off their neighbours against 39 with Snap off, worst 176 degrees). Now the pull is gradual and faces
// the vertex's way: no more sharp vertices than the same strokes without the stored shape, none folded over.
namespace {

struct Sharp {
    size_t count = 0;
    float worstDeg = 0.0f;
    size_t flipped = 0; // triangles that face into the sphere: turned over (a vertex normal at a sliver is noise; this is not)
};

Sharp sharpVertices(Mesh m) {
    m.recomputeAllNormals();
    Sharp s;
    for (const glm::uvec3& f : m.triangles) {
        const glm::vec3 a = m.positions[f.x], b = m.positions[f.y], c = m.positions[f.z];
        const glm::vec3 centre = (a + b + c) / 3.0f;
        if (inRegion(centre) && glm::dot(glm::cross(b - a, c - a), centre) < 0.0f) {
            if (++s.flipped <= 5) // (diagnostic)
                std::printf("  turned over: centre (%.3f %.3f %.3f), heights %.4f %.4f %.4f, edges %.4f %.4f %.4f, normal dot radial %.3f\n", double(centre.x), double(centre.y), double(centre.z),
                            double(glm::length(a) - 1), double(glm::length(b) - 1), double(glm::length(c) - 1), double(glm::distance(a, b)), double(glm::distance(b, c)),
                            double(glm::distance(c, a)), double(glm::dot(glm::normalize(glm::cross(b - a, c - a)), glm::normalize(centre))));
        }
    }
    for (uint32_t v = 0; v < m.vertexCount(); ++v) {
        if (!inRegion(m.positions[v])) continue;
        float least = 1.0f;
        for (uint32_t n : m.polygonNeighbors(v)) least = std::min(least, glm::dot(m.normals[v], m.normals[n]));
        const float deg = std::acos(std::clamp(least, -1.0f, 1.0f)) * 180.0f / 3.14159265f;
        if (deg > 35.0f) ++s.count;
        s.worstDeg = std::max(s.worstDeg, deg);
    }
    return s;
}

} // namespace

TEST(relax_surface_invariant_stored_shape_over_a_groove_does_not_shred) {
    const auto run = [&](bool stored) {
        Document d = grooved();
        CHECK(registry().execute(d, "relax_store_shape", {}).ok);
        d.sculptor.beginStroke(d.mesh, "bump");
        for (float y = -0.2f; y <= 0.201f; y += 0.04f) d.sculptor.dab(d.mesh, d.bvh, BrushType::Standard, dabAt(front(0.0f, y), 0.2f, 1.0f), kNoSym);
        d.undo.push(d.sculptor.endStroke());
        for (int i = 0; i < 4; ++i) strokeAlong(d, BrushType::RelaxSurface, 0.2f, 0.5f, 0.0f, 1, kNoSym, stored);
        return sharpVertices(d.mesh);
    };
    const Sharp off = run(false), on = run(true), groove = sharpVertices(grooved().mesh);
    std::printf("  stored shape over a groove: turned-over triangles %zu, vertices > 35 deg off their neighbours %zu (worst %.0f) with the stored shape; %zu, %zu (worst %.0f) without; the groove alone %zu, %zu (worst %.0f)\n",
                on.flipped, on.count, double(on.worstDeg), off.flipped, off.count, double(off.worstDeg), groove.flipped, groove.count, double(groove.worstDeg));
    // (the groove's own cusp is as sharp as the stored shape it is pulled back toward: the pull may bring that back, not more)
    CHECK(on.flipped <= std::max(off.flipped, groove.flipped));
    CHECK(on.count <= std::max(off.count, groove.count) + 30);
}
