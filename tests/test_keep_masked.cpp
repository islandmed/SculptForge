// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
// Keep masked (#43): Voxel Remesh, Decimate and QRemesh leave the masked area's triangles exactly as they were.
#include "TestHarness.h"

#include "core/Commands.h"
#include "core/Document.h"
#include "core/KeepMasked.h"
#include "core/QRemesh.h"
#include "core/SurfaceQuery.h"
#include "core/Voxel.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <functional>
#include <map>
#include <set>
#include <tuple>

using namespace sf;

namespace {

using Bits = std::tuple<uint32_t, uint32_t, uint32_t>;
Bits bitsOf(const glm::vec3& p) {
    uint32_t x, y, z;
    std::memcpy(&x, &p.x, 4);
    std::memcpy(&y, &p.y, 4);
    std::memcpy(&z, &p.z, 4);
    return {x, y, z};
}

// A sphere masked where `masked` says, and the positions of the kept triangles' corners.
Document maskedSphere(const std::function<bool(const glm::vec3&)>& masked, std::set<Bits>& keptCorners) {
    Document doc;
    CommandRegistry reg;
    reg.execute(doc, "new_sphere", {{"subdivisions", 4.0}});
    auto& mask = doc.mesh.ensureMask();
    for (size_t v = 0; v < mask.size(); ++v) mask[v] = masked(doc.mesh.positions[v]) ? 1.0f : 0.0f;
    const std::vector<uint8_t> keep = keepMaskedTriangles(doc.mesh);
    for (size_t t = 0; t < keep.size(); ++t)
        if (keep[t])
            for (int c = 0; c < 3; ++c) keptCorners.insert(bitsOf(doc.mesh.positions[doc.mesh.triangles[t][c]]));
    return doc;
}

// Every kept corner is still there, bit for bit, and the mesh is closed and manifold.
bool keptAndClosed(const Mesh& m, const std::set<Bits>& keptCorners) {
    std::set<Bits> now;
    for (const auto& p : m.positions) now.insert(bitsOf(p));
    for (const Bits& b : keptCorners)
        if (!now.count(b)) return false;
    const TopologyReport r = topologyReport(m);
    return r.manifold() && r.boundaryEdges == 0;
}

} // namespace

TEST(keep_masked_triangles_need_every_corner) {
    Document doc;
    CommandRegistry reg;
    CHECK(reg.execute(doc, "new_sphere", {{"subdivisions", 2.0}}).ok);
    CHECK(keepMaskedTriangles(doc.mesh).empty()); // no mask
    auto& mask = doc.mesh.ensureMask();
    mask[doc.mesh.triangles[0].x] = 1.0f;
    mask[doc.mesh.triangles[0].y] = 1.0f;
    const auto partly = keepMaskedTriangles(doc.mesh);
    CHECK(partly.size() == doc.mesh.triangleCount() && partly[0] == 0);
    mask[doc.mesh.triangles[0].z] = 0.6f;
    CHECK(keepMaskedTriangles(doc.mesh)[0] == 1);
}

TEST(keep_masked_voxel_remesh_cap) {
    std::set<Bits> kept;
    Document doc = maskedSphere([](const glm::vec3& p) { return p.y > 0.4f; }, kept);
    CHECK(kept.size() > 50);
    CommandRegistry reg;
    CommandResult r = reg.execute(doc, "remesh", {{"resolution", 48.0}, {"keep_masked", true}});
    CHECK(r.ok);
    if (!r.ok) std::printf("  %s\n", r.message.c_str());
    CHECK(keptAndClosed(doc.mesh, kept));
    // The rest was rebuilt: no original vertex below the cap's edge survives.
    CHECK(reg.execute(doc, "undo", {}).ok);
    std::set<Bits> rest;
    for (const auto& p : doc.mesh.positions)
        if (p.y < 0.0f) rest.insert(bitsOf(p));
    CHECK(reg.execute(doc, "redo", {}).ok);
    size_t survived = 0;
    for (const auto& p : doc.mesh.positions) survived += rest.count(bitsOf(p));
    CHECK(survived == 0);
}

TEST(keep_masked_voxel_remesh_band) {
    // A band round the middle: two edge loops to join.
    std::set<Bits> kept;
    Document doc = maskedSphere([](const glm::vec3& p) { return std::abs(p.y) < 0.35f; }, kept);
    CommandRegistry reg;
    CommandResult r = reg.execute(doc, "remesh", {{"resolution", 48.0}, {"keep_masked", true}});
    CHECK(r.ok);
    if (!r.ok) std::printf("  %s\n", r.message.c_str());
    CHECK(keptAndClosed(doc.mesh, kept));
}

TEST(keep_masked_decimate) {
    std::set<Bits> kept;
    Document doc = maskedSphere([](const glm::vec3& p) { return p.x > 0.3f; }, kept);
    const size_t before = doc.mesh.triangleCount();
    size_t keptTris = 0;
    for (uint8_t k : keepMaskedTriangles(doc.mesh)) keptTris += k;
    CommandRegistry reg;
    CHECK(reg.execute(doc, "decimate", {{"ratio", 0.3}, {"keep_masked", true}}).ok);
    CHECK(doc.mesh.triangleCount() < before);
    CHECK(keptAndClosed(doc.mesh, kept));
    // Every kept triangle is still there.
    size_t keptAfter = 0;
    for (uint8_t k : keepMaskedTriangles(doc.mesh)) keptAfter += k;
    CHECK(keptAfter >= keptTris);
    // Without Keep masked the masked side is decimated too.
    CHECK(reg.execute(doc, "undo", {}).ok);
    CHECK(reg.execute(doc, "decimate", {{"ratio", 0.3}}).ok);
    std::set<Bits> now;
    for (const auto& p : doc.mesh.positions) now.insert(bitsOf(p));
    size_t missing = 0;
    for (const Bits& b : kept) missing += !now.count(b);
    CHECK(missing > 0);
}

TEST(keep_masked_qremesh) {
    std::set<Bits> kept;
    Document doc = maskedSphere([](const glm::vec3& p) { return p.z > 0.5f; }, kept);
    CommandRegistry reg;
    CommandResult r = reg.execute(doc, "qremesh", {{"target", 400.0}, {"keep_masked", true}, {"quality", false}});
    CHECK(r.ok);
    if (!r.ok) std::printf("  %s\n", r.message.c_str());
    CHECK(keptAndClosed(doc.mesh, kept));
    CHECK(topologyReport(doc.mesh).quads > 100); // the rest is quads
}

TEST(keep_masked_edge_cases) {
    CommandRegistry reg;
    // Nothing masked: an ordinary remesh.
    {
        std::set<Bits> kept;
        Document doc = maskedSphere([](const glm::vec3&) { return false; }, kept);
        CHECK(reg.execute(doc, "remesh", {{"resolution", 32.0}, {"keep_masked", true}}).ok);
        CHECK(topologyReport(doc.mesh).manifold());
    }
    // Everything masked: nothing to do, and the mesh is left as it was.
    {
        std::set<Bits> kept;
        Document doc = maskedSphere([](const glm::vec3&) { return true; }, kept);
        const size_t tris = doc.mesh.triangleCount();
        CHECK(!reg.execute(doc, "remesh", {{"resolution", 32.0}, {"keep_masked", true}}).ok);
        CHECK(!reg.execute(doc, "qremesh", {{"target", 200.0}, {"keep_masked", true}}).ok);
        CHECK(doc.mesh.triangleCount() == tris);
    }
}

namespace {

// gh#244 (@cheteron): Keep Masked on a sparse mesh. A sphere of `subdivisions` with a soft, blobby mask (three blobs
// on the front; `invert`: everything but the blobs), as a brush would leave it: values fall off over about one
// coarse polygon, so the kept triangles' edge is ragged.
Document blobbySphere(double subdivisions, bool invert) {
    Document doc;
    CommandRegistry reg;
    reg.execute(doc, "new_sphere", {{"subdivisions", subdivisions}});
    const glm::vec3 blobs[3] = {{0.35f, 0.3f, 0.88f}, {-0.4f, 0.15f, 0.9f}, {0.05f, -0.45f, 0.89f}};
    auto& mask = doc.mesh.ensureMask();
    for (size_t v = 0; v < mask.size(); ++v) {
        const glm::vec3 p = glm::normalize(doc.mesh.positions[v]);
        float f = 0.0f;
        for (const glm::vec3& b : blobs) f = std::max(f, std::exp(-glm::dot(p - glm::normalize(b), p - glm::normalize(b)) / 0.09f));
        const float m = std::clamp((f - 0.35f) * 4.0f, 0.0f, 1.0f);
        mask[v] = invert ? 1.0f - m : m;
    }
    return doc;
}

struct SeamReport {
    double covered = 0.0;     // share of the unmasked surface (2+ voxels from the kept area) on new polygons
    size_t maxValence = 0;    // at the seam's vertices
    size_t folds = 0;         // seam triangles against a neighbour (normals > 120 degrees apart)
    size_t remesherFolds = 0; // new triangles against each other, away from the seam (the remesher's own)
    size_t slivers = 0;       // seam triangles with an angle under 5 degrees
    double keptExact = 0.0;   // share of kept triangles more than 3 rings from the mask's edge still there bit for bit
    size_t offKept = 0;       // result vertices over the kept area (1+ voxel inside) that left the kept surface
    bool closed = false;
};

SeamReport seamReport(const Mesh& source, const std::vector<uint8_t>& keep, const Mesh& out, float voxel) {
    SeamReport r;
    const TopologyReport topo = topologyReport(out);
    r.closed = topo.manifold() && topo.boundaryEdges == 0;
    std::vector<glm::uvec3> keptTris, restTris;
    for (size_t t = 0; t < keep.size(); ++t) (keep[t] ? keptTris : restTris).push_back(source.triangles[t]);
    TriangleBVH keptBvh, restBvh, outBvh;
    keptBvh.build(source.positions, keptTris);
    restBvh.build(source.positions, restTris);
    outBvh.build(out);
    const float onSurface = 1e-5f;
    std::vector<uint8_t> onKept(out.vertexCount(), 0);
    for (uint32_t v = 0; v < out.vertexCount(); ++v) {
        SurfaceHit h;
        onKept[v] = keptBvh.closestPoint(out.positions[v], onSurface, h);
    }
    // Seam triangles: corners both on and off the kept surface.
    std::vector<uint8_t> seam(out.triangleCount(), 0);
    std::vector<std::set<uint32_t>> ring(out.vertexCount());
    for (size_t t = 0; t < out.triangleCount(); ++t) {
        const glm::uvec3 f = out.triangles[t];
        const int k = onKept[f.x] + onKept[f.y] + onKept[f.z];
        seam[t] = k > 0 && k < 3;
        for (int c = 0; c < 3; ++c) {
            ring[f[c]].insert(f[(c + 1) % 3]);
            ring[f[c]].insert(f[(c + 2) % 3]);
        }
    }
    std::map<std::pair<uint32_t, uint32_t>, std::vector<uint32_t>> edges;
    for (uint32_t t = 0; t < out.triangleCount(); ++t)
        for (int c = 0; c < 3; ++c) {
            const uint32_t a = out.triangles[t][c], b = out.triangles[t][(c + 1) % 3];
            edges[{std::min(a, b), std::max(a, b)}].push_back(t);
        }
    auto normal = [&](uint32_t t) {
        const glm::uvec3 f = out.triangles[t];
        const glm::vec3 n = glm::cross(out.positions[f.y] - out.positions[f.x], out.positions[f.z] - out.positions[f.x]);
        const float l = glm::length(n);
        return l > 0.0f ? n / l : glm::vec3(0.0f);
    };
    // Folds the remesher made itself (two new triangles against each other: Quad Remesh leaves a few by an open edge)
    // are counted apart; a seam fold that touches one of those isn't the join's doing.
    std::set<uint32_t> folded, newFolded;
    for (const auto& [e, ts] : edges)
        if (ts.size() == 2 && !seam[ts[0]] && !seam[ts[1]] && !onKept[e.first] && !onKept[e.second] &&
            glm::dot(normal(ts[0]), normal(ts[1])) < -0.5f) {
            newFolded.insert(ts[0]);
            newFolded.insert(ts[1]);
        }
    std::set<uint32_t> nearNewFold; // corners of those
    for (uint32_t t : newFolded)
        for (int c = 0; c < 3; ++c) nearNewFold.insert(out.triangles[t][c]);
    auto touchesNewFold = [&](uint32_t t) {
        const glm::uvec3 f = out.triangles[t];
        return nearNewFold.count(f.x) || nearNewFold.count(f.y) || nearNewFold.count(f.z);
    };
    for (const auto& [e, ts] : edges)
        if (ts.size() == 2 && (seam[ts[0]] || seam[ts[1]]) && !touchesNewFold(ts[0]) && !touchesNewFold(ts[1]) &&
            glm::dot(normal(ts[0]), normal(ts[1])) < -0.5f)
            folded.insert(ts[0]);
    r.folds = folded.size();
    r.remesherFolds = newFolded.size();
    for (uint32_t t = 0; t < out.triangleCount(); ++t) {
        if (!seam[t]) continue;
        const glm::uvec3 f = out.triangles[t];
        for (int c = 0; c < 3; ++c) {
            r.maxValence = std::max(r.maxValence, ring[f[c]].size());
            const glm::vec3 a = out.positions[f[(c + 1) % 3]] - out.positions[f[c]], b = out.positions[f[(c + 2) % 3]] - out.positions[f[c]];
            const float cosA = glm::dot(a, b) / std::max(glm::length(a) * glm::length(b), 1e-20f);
            r.slivers += cosA > std::cos(glm::radians(5.0f)) ? 1 : 0;
        }
    }
    // Coverage: points on the unmasked source surface 2+ voxels from the kept area land on new polygons.
    size_t samples = 0, onNew = 0;
    const glm::vec3 bary[4] = {{1.0f / 3, 1.0f / 3, 1.0f / 3}, {0.6f, 0.2f, 0.2f}, {0.2f, 0.6f, 0.2f}, {0.2f, 0.2f, 0.6f}};
    for (const glm::uvec3& f : restTris)
        for (const glm::vec3& w : bary) {
            const glm::vec3 p = w.x * source.positions[f.x] + w.y * source.positions[f.y] + w.z * source.positions[f.z];
            SurfaceHit h;
            if (keptBvh.closestPoint(p, 2.0f * voxel, h)) continue;
            ++samples;
            if (!outBvh.closestPoint(p, 1e9f, h)) continue;
            const glm::uvec3 g = out.triangles[h.prim];
            onNew += !onKept[g.x] && !onKept[g.y] && !onKept[g.z];
        }
    r.covered = samples ? double(onNew) / double(samples) : 1.0;
    // Kept area: vertices over it (1+ voxel inside its edge) stay on it; triangles away from its edge stay exactly.
    for (uint32_t v = 0; v < out.vertexCount(); ++v) {
        SurfaceHit hk, hr;
        if (!keptBvh.closestPoint(out.positions[v], 1e9f, hk)) continue;
        const bool inside = !restBvh.closestPoint(out.positions[v], hk.distance + voxel, hr);
        r.offKept += inside && !onKept[v];
    }
    std::vector<int> rings(source.vertexCount(), 1 << 20);
    {
        std::vector<uint32_t> front;
        for (const glm::uvec3& f : restTris)
            for (int c = 0; c < 3; ++c)
                if (rings[f[c]]) {
                    rings[f[c]] = 0;
                    front.push_back(f[c]);
                }
        Mesh topo2 = source;
        topo2.rebuildTopology();
        for (int d = 1; d <= 4 && !front.empty(); ++d) {
            std::vector<uint32_t> next;
            for (uint32_t v : front)
                for (uint32_t n : topo2.neighbors(v))
                    if (rings[n] > d) {
                        rings[n] = d;
                        next.push_back(n);
                    }
            front.swap(next);
        }
    }
    std::set<std::array<Bits, 3>> now;
    for (const glm::uvec3& f : out.triangles) {
        std::array<Bits, 3> k = {bitsOf(out.positions[f.x]), bitsOf(out.positions[f.y]), bitsOf(out.positions[f.z])};
        std::rotate(k.begin(), std::min_element(k.begin(), k.end()), k.end());
        now.insert(k);
    }
    size_t far = 0, exact = 0;
    for (const glm::uvec3& f : keptTris) {
        if (std::min({rings[f.x], rings[f.y], rings[f.z]}) <= 3) continue;
        ++far;
        std::array<Bits, 3> k = {bitsOf(source.positions[f.x]), bitsOf(source.positions[f.y]), bitsOf(source.positions[f.z])};
        std::rotate(k.begin(), std::min_element(k.begin(), k.end()), k.end());
        exact += now.count(k);
    }
    r.keptExact = far ? double(exact) / double(far) : 1.0;
    return r;
}

} // namespace

// gh#244 invariant: Voxel Remesh + Keep Masked rebuilds ALL of the unmasked surface (up to the kept area's edge, not a
// coarse polygon short of it), joins it with a graded seam (no star fans: valence <= 10, no folds or slivers), and
// leaves the kept surface where it was, on sparse and dense meshes, either way round; Quad Remesh's Keep Masked (the
// same join) too.
TEST(keep_masked_invariant_sparse_seam_244) {
    CommandRegistry reg;
    for (bool quads : {false, true})
    for (double subdiv : {3.0, 5.0})
        for (bool invert : {false, true}) {
            Document doc = blobbySphere(subdiv, invert);
            const Mesh source = doc.mesh;
            const std::vector<uint8_t> keep = keepMaskedTriangles(source);
            std::set<Bits> kept;
            for (size_t t = 0; t < keep.size(); ++t)
                if (keep[t])
                    for (int c = 0; c < 3; ++c) kept.insert(bitsOf(source.positions[source.triangles[t][c]]));
            const CommandResult r = quads ? reg.execute(doc, "qremesh", {{"keep_masked", true}})
                                          : reg.execute(doc, "remesh", {{"resolution", 129.0}, {"keep_masked", true}});
            CHECK(r.ok);
            if (!r.ok) {
                std::printf("  %s\n", r.message.c_str());
                continue;
            }
            glm::vec3 lo(1e9f), hi(-1e9f);
            for (const glm::vec3& p : source.positions) {
                lo = glm::min(lo, p);
                hi = glm::max(hi, p);
            }
            float voxel = std::max({hi.x - lo.x, hi.y - lo.y, hi.z - lo.z}) / 129.0f; // (core/Voxel.cpp makeVoxelGrid)
            if (quads) { // Quad Remesh: its own polygon size (the mean edge of the result)
                double sum = 0.0;
                for (const glm::uvec3& f : doc.mesh.triangles) sum += glm::distance(doc.mesh.positions[f.x], doc.mesh.positions[f.y]);
                voxel = float(sum / double(std::max<size_t>(1, doc.mesh.triangleCount())));
            }
            const SeamReport s = seamReport(source, keep, doc.mesh, voxel);
            std::printf("  %s subdiv %.0f%s: %zu -> %zu tris, covered %.4f, seam valence %zu, folds %zu (remesher's own %zu), slivers %zu, kept exact %.4f, "
                        "off kept %zu, closed %d\n",
                        quads ? "qremesh" : "remesh", subdiv, invert ? " inverted" : "", source.triangleCount(), doc.mesh.triangleCount(), s.covered,
                        s.maxValence, s.folds, s.remesherFolds, s.slivers, s.keptExact, s.offKept, int(s.closed));
            CHECK(s.closed);
            CHECK(keptAndClosed(doc.mesh, kept));
            CHECK(s.covered >= 0.98);
            CHECK(s.maxValence <= 10);
            CHECK(s.folds == 0);
            CHECK(s.slivers == 0);
            CHECK(s.keptExact >= 0.999);
            CHECK(s.offKept == 0);
        }
}

// gh#244 follow-up (@cheteron): a finely detailed mask at a low Resolution. The masked area's edge is several times
// denser than the new polygons, so the strip fanned each new corner out to a dozen or more thin triangles. The cut's
// edge is graded down to the mask's spacing too, so the seam stays even: bounded valence, few folds and thin triangles.
TEST(keep_masked_invariant_fine_mask_seam_244) {
    CommandRegistry reg;
    for (bool invert : {false, true})
        for (double res : {32.0, 64.0}) {
            Document doc;
            reg.execute(doc, "new_sphere", {{"subdivisions", 6.0}});
            auto& mask = doc.mesh.ensureMask();
            for (size_t v = 0; v < mask.size(); ++v) { // a wavy-edged cap and (not inverted) a ring of islands, on a mesh several times denser than a voxel
                const glm::vec3 p = glm::normalize(doc.mesh.positions[v]);
                const float phi = std::atan2(p.y, p.x), cap = p.z - (0.35f + 0.07f * std::sin(7.0f * phi) + 0.03f * std::sin(19.0f * phi));
                const bool island = !invert && std::abs(p.z + 0.4f) < 0.2f && std::sin(9.0f * phi) > 0.93f;
                const bool on = cap > 0.0f || island;
                mask[v] = invert ? (on ? 0.0f : 1.0f) : (on ? 1.0f : 0.0f);
            }
            const Mesh source = doc.mesh;
            const std::vector<uint8_t> keep = keepMaskedTriangles(source);
            std::set<Bits> kept;
            for (size_t t = 0; t < keep.size(); ++t)
                if (keep[t])
                    for (int c = 0; c < 3; ++c) kept.insert(bitsOf(source.positions[source.triangles[t][c]]));
            const CommandResult r = reg.execute(doc, "remesh", {{"resolution", res}, {"keep_masked", true}});
            CHECK(r.ok);
            if (!r.ok) {
                std::printf("  %s\n", r.message.c_str());
                continue;
            }
            const SeamReport s = seamReport(source, keep, doc.mesh, 2.0f / float(res));
            std::printf("  fine mask res %.0f%s: %zu -> %zu tris, covered %.4f, seam valence %zu, folds %zu, slivers %zu, kept exact %.4f, off kept %zu, closed %d\n",
                        res, invert ? " inverted" : "", source.triangleCount(), doc.mesh.triangleCount(), s.covered, s.maxValence, s.folds,
                        s.slivers, s.keptExact, s.offKept, int(s.closed));
            CHECK(s.closed);
            CHECK(keptAndClosed(doc.mesh, kept));
            CHECK(s.covered >= 0.98);
            // (before: valence 30-39, folds 55-258, slivers 108-279 at Resolution 32; the mask's edge is ragged at the
            // voxel's scale, so a few thin triangles stay where the strip turns a corner)
            CHECK(s.maxValence <= 18);
            CHECK(s.folds <= 30);
            CHECK(s.slivers <= 25);
            CHECK(s.keptExact >= 0.999);
            CHECK(s.offKept == 0);
        }
}

namespace {

// A sphere with a soft-edged wavy cap masked (as a brush leaves it), then Dynamic topology strokes along the cap's edge
// (as a member sculpting next to the mask would): the strokes split, collapse and relax the triangles there, so the
// mask's values no longer follow the surface and its edge is a ragged line of triangles far finer than a voxel.
Document dynamicSphereWithCap(float strength) {
    Document doc;
    CommandRegistry reg;
    reg.execute(doc, "new_sphere", {{"subdivisions", 5.0}});
    auto& mask = doc.mesh.ensureMask();
    for (size_t v = 0; v < mask.size(); ++v) {
        const glm::vec3 p = glm::normalize(doc.mesh.positions[v]);
        const float phi = std::atan2(p.y, p.x);
        mask[v] = std::clamp((p.z - 0.3f - 0.05f * std::sin(5.0f * phi)) / 0.12f + 0.5f, 0.0f, 1.0f);
    }
    doc.sculptor.dyntopo.enabled = true;
    doc.sculptor.dyntopo.detail = 0.9f;
    Mesh& m = doc.mesh;
    CHECK(doc.sculptor.beginStroke(m, "Standard"));
    const int strokes = 48;
    const float radius = 0.12f;
    for (int i = 0; i < strokes; ++i) {
        const float phi = 6.2831853f * float(i) / float(strokes);
        const float z = 0.3f + 0.05f * std::sin(5.0f * phi) - 0.4f * radius; // on the unmasked side, the brush reaching the edge
        const float r = std::sqrt(std::max(0.0f, 1.0f - z * z));
        const glm::vec3 from = glm::vec3(r * std::cos(phi), r * std::sin(phi), z) * 3.0f;
        RayHit hit;
        if (!doc.bvh.raycast(m, from, -glm::normalize(from), hit)) continue;
        DabParams p;
        p.center = hit.position;
        p.viewDir = -glm::normalize(from);
        p.radius = radius;
        p.strength = strength;
        doc.sculptor.dab(m, doc.bvh, BrushType::Standard, p, Symmetry{false, false, false});
    }
    doc.undo.push(doc.sculptor.endStroke());
    return doc;
}

} // namespace

// gh#244 follow-up (@cheteron): "I slightly changed the mesh without changing the mask, and it produced the old artifacts again."
// A mask next to Dynamic topology strokes has its edge in triangles several times finer than the new polygons (here 4.6 times at
// Resolution 96) with in-between mask values that no longer follow the surface. The strip joining it to the new surface was a row
// of long thin triangles fanned over ragged corners: the in-between values are now smoothed over a new polygon before the kept
// triangles are chosen, the new surface is refined towards a finer kept edge, and the cut is made close to it.
// (before: seam valence 18, folds 192, slivers 315; a clean mesh of the same edge length: valence 15, folds 10, slivers 56)
TEST(keep_masked_invariant_dynamic_mask_seam_244) {
    for (float strength : {0.3f, 0.01f}) {
        Document doc = dynamicSphereWithCap(strength);
        const Mesh source = doc.mesh;
        const int res = 96;
        std::string err, note;
        const Mesh remeshed = voxelRemesh(source, res, &err);
        Mesh out;
        std::vector<uint8_t> used;
        const bool ok = stitchKeptTriangles(source, keepMaskedTriangles(source), remeshed, out, err, &note, &used);
        CHECK(ok);
        if (!ok) {
            std::printf("  %s\n", err.c_str());
            continue;
        }
        std::set<Bits> kept;
        for (size_t t = 0; t < used.size(); ++t)
            if (used[t])
                for (int c = 0; c < 3; ++c) kept.insert(bitsOf(source.positions[source.triangles[t][c]]));
        const SeamReport s = seamReport(source, used, out, 2.0f / float(res));
        std::printf("  Dynamic strokes (strength %.2f) at the mask's edge, Res %d: %zu -> %zu tris, covered %.4f, seam valence %zu, folds %zu, slivers %zu, kept exact %.4f, off kept %zu, closed %d\n",
                    strength, res, source.triangleCount(), out.triangleCount(), s.covered, s.maxValence, s.folds, s.slivers, s.keptExact,
                    s.offKept, int(s.closed));
        CHECK(s.closed);
        CHECK(keptAndClosed(out, kept));
        CHECK(s.covered >= 0.98);
        CHECK(s.maxValence <= 14);
        CHECK(s.folds <= 90);
        CHECK(s.slivers <= 20);
        CHECK(s.keptExact >= 0.999);
        CHECK(s.offKept == 0);
    }
}
