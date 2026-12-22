// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Smooth across the symmetry seam (member chet9999, reported on Discord, 0.16.14: the artifact "happens more often at the mirror
// location"; with the mirror off it differs only slightly, but the grid "still reacts wrongly"; the model: three Parts built from
// tubes, merged, remeshed). Two causes, both here as geometric invariants:
//  - a Smooth dab ON the mirror plane is its own mirror image: the copy smoothed the same vertices a second time, so the seam was
//    smoothed twice as hard as the rest (the result must equal the one without symmetry);
//  - Smooth that keeps volume (lambda | mu) worked a fold's walls with the mesh's own relaxation in one of its two steps and the
//    grid's in the other: a wall relaxed in the second only was pushed back by mu, and a V's floor came out SHARPER than it began.
#include "TestHarness.h"

#include "GeomInvariants.h"

#include "core/Primitives.h"
#include "core/Sculpt.h"
#include "core/Tube.h"
#include "core/Voxel.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>

using namespace sf;

namespace {

float gWidth = 0.017f, gDepth = 0.025f;
std::vector<float> gFolds{0.0f}; // (x of each fold, along z)

float surfaceY(float x, float z) {
    float y = 0.12f * (1.0f - 0.5f * (x * x + z * z));
    for (float f : gFolds) y -= gDepth * std::exp(-((x - f) * (x - f)) / (gWidth * gWidth));
    return y;
}

Mesh foldedSlab(int res) {
    Mesh m = makePlane(res, 2.0f);
    for (glm::vec3& p : m.positions) p.y = surfaceY(p.x, p.z);
    const uint32_t top = uint32_t(m.positions.size());
    std::map<std::pair<uint32_t, uint32_t>, int> used;
    for (const glm::uvec3& f : m.triangles)
        for (int k = 0; k < 3; ++k) ++used[{f[k], f[(k + 1) % 3]}];
    for (uint32_t v = 0; v < top; ++v) m.positions.push_back({m.positions[v].x, -0.4f, m.positions[v].z});
    const size_t tris = m.triangles.size();
    for (size_t t = 0; t < tris; ++t) {
        const glm::uvec3 f = m.triangles[t];
        m.triangles.push_back({f.x + top, f.z + top, f.y + top});
    }
    for (const auto& [e, n] : used)
        if (!used.count({e.second, e.first})) {
            const uint32_t a = e.first, b = e.second;
            m.triangles.push_back({b, a, a + top});
            m.triangles.push_back({b, a + top, b + top});
        }
    m.rebuildTopology();
    // a detached triangle far off: the model is 1400 edges across, as a body is
    const uint32_t b = uint32_t(m.positions.size());
    m.positions.push_back({3.5f, 0.0f, 3.5f});
    m.positions.push_back({3.51f, 0.0f, 3.5f});
    m.positions.push_back({3.5f, 0.0f, 3.51f});
    m.triangles.push_back({b, b + 1, b + 2});
    m.rebuildTopology();
    m.recomputeAllNormals();
    return m;
}

} // namespace

#include "core/Tube.h"
#include "core/Voxel.h"

namespace {

// Tubes drawn along z, merged, and remeshed (what the member made): pairs of touching tubes, each pair a groove between them.
Mesh tubesRemeshed(const std::vector<float>& pairCentres, float radius, int res) {
    Mesh all;
    for (float cx : pairCentres)
        for (float side : {-1.0f, 1.0f}) {
            TubeShape s;
            s.points = {{{cx + side * radius, 0.0f, -1.0f}, radius}, {{cx + side * radius, 0.0f, 1.0f}, radius}};
            s.flatCaps = true;
            Mesh t = tubeSweep(s, true, radius * 0.25f);
            const uint32_t base = uint32_t(all.positions.size());
            all.positions.insert(all.positions.end(), t.positions.begin(), t.positions.end());
            for (const glm::uvec3& f : t.triangles) all.triangles.push_back(f + glm::uvec3(base));
        }
    all.rebuildTopology();
    all.recomputeAllNormals();
    std::string err;
    Mesh m = voxelRemesh(all, res, &err);
    if (m.positions.empty()) std::printf("remesh failed: %s\n", err.c_str());
    return m;
}

struct Groove { float depth, sharp, rough; };

// the groove at x = gx: its floor below the two crowns (mean over z), the sharpest turn (99th pct) and the roughness in the zone
Groove grooveAt(const Mesh& m, float gx, float radius) {
    double depth = 0.0;
    int rows = 0;
    for (float z = -0.3f; z <= 0.3f; z += 0.05f) {
        float floor = -1e9f, crown = -1e9f;
        for (size_t v = 0; v < m.vertexCount(); ++v) {
            const glm::vec3 p = m.positions[v];
            if (std::abs(p.z - z) > 0.006f || p.y < 0.0f) continue;
            if (std::abs(p.x - gx) < 0.006f) floor = std::max(floor, p.y);
            if (std::abs(std::abs(p.x - gx) - radius) < 0.01f) crown = std::max(crown, p.y);
        }
        if (floor > -1e8f && crown > -1e8f) depth += double(crown - floor), ++rows;
    }
    Groove g{rows ? float(depth / rows) : 0.0f, 0.0f, 0.0f};
    std::vector<float> turns;
    double rough = 0.0;
    for (size_t v = 0; v < m.vertexCount(); ++v) {
        const glm::vec3 p = m.positions[v];
        if (std::abs(p.x - gx) > 0.12f || std::abs(p.z) > 0.3f || p.y < 0.0f) continue;
        const auto ring = m.neighbors(uint32_t(v));
        if (ring.empty()) continue;
        glm::vec3 avg(0.0f);
        float worst = 0.0f, len = 0.0f;
        for (uint32_t u : ring) {
            avg += m.positions[u];
            len += glm::distance(m.positions[u], p);
            worst = std::max(worst, std::acos(std::clamp(glm::dot(m.normals[v], m.normals[u]), -1.0f, 1.0f)));
        }
        avg /= float(ring.size()), len /= float(ring.size());
        turns.push_back(glm::degrees(worst));
        rough += std::abs(glm::dot(avg - p, m.normals[v])) / len;
    }
    if (!turns.empty()) {
        std::sort(turns.begin(), turns.end());
        g.sharp = turns[size_t(double(turns.size() - 1) * 0.99)];
        g.rough = float(rough / double(turns.size()));
    }
    return g;
}

} // namespace


// A dab on the plane is its own mirror image: with symmetry on the surface must come out as it does with symmetry off, for the
// dense grid path and the coarse ring path, plain and keeping volume.
TEST(smooth_invariant_seam_dab_on_the_plane_is_one_dab) {
    gWidth = 0.017f, gDepth = 0.025f;
    for (int res : {360, 60})
        for (bool keep : {false, true})
            for (float x : {0.0f, 0.0005f}) {
                gFolds = {0.0f};
                Document plain = makeDoc(foldedSlab(res)), mirrored = makeDoc(foldedSlab(res));
                for (Document* d : {&plain, &mirrored}) {
                    const Symmetry sym{d == &mirrored, false, false};
                    for (int pass = 0; pass < 2; ++pass) {
                        CHECK(d->sculptor.beginStroke(d->mesh, "Smooth"));
                        for (float z = -0.35f; z <= 0.35f; z += 0.04f) {
                            DabParams p;
                            p.center = {x, surfaceY(x, z), z};
                            p.viewDir = {0, -1, 0};
                            p.radius = 0.12f;
                            p.strength = 0.8f;
                            p.keepVolume = keep;
                            p.strokeDelta = {0, 0, 0.04f};
                            d->sculptor.dab(d->mesh, d->bvh, BrushType::Smooth, p, sym);
                        }
                        d->undo.push(d->sculptor.endStroke());
                    }
                }
                float worst = 0.0f;
                for (size_t v = 0; v < plain.mesh.vertexCount(); ++v) worst = std::max(worst, glm::distance(plain.mesh.positions[v], mirrored.mesh.positions[v]));
                std::printf("res %d keep %d x %.4f: plain vs mirrored, worst %.6f\n", res, keep, x, worst);
                if (x == 0.0f) CHECK(worst < 1e-6f); // (the mirror copy is skipped: the same dab)
            }
}

// Smooth that keeps volume must not sharpen the V between two touching tubes (merged and remeshed: the member's model), with the
// stroke on the seam, with the mirror on and off, and on a groove away from the seam whose twin the mirror smooths alike.
TEST(smooth_invariant_seam_keep_volume_does_not_sharpen_a_v) {
    const float radius = 0.12f;
    const Mesh base = tubesRemeshed({0.0f, 0.7f, -0.7f}, radius, 400);
    CHECK(base.triangleCount() > 600000); // (the grid path: edges 0.005 on a model 4 across)
    const Groove start = grooveAt(base, 0.0f, radius), startAway = grooveAt(base, 0.7f, radius);
    std::printf("start: sharp %.1f / away %.1f\n", start.sharp, startAway.sharp);
    for (float gx : {0.0f, 0.7f})
        for (bool sym : {false, true})
            for (bool keep : {false, true}) {
                Document d = makeDoc(Mesh(base));
                const Symmetry s{sym, false, false};
                for (int pass = 0; pass < 2; ++pass) {
                    CHECK(d.sculptor.beginStroke(d.mesh, "Smooth"));
                    for (float z = -0.4f; z <= 0.4f; z += 0.03f) {
                        DabParams p;
                        p.center = {gx, 0.06f, z};
                        p.viewDir = {0, -1, 0};
                        p.radius = 0.1f;
                        p.strength = 0.99f;
                        p.keepVolume = keep;
                        p.strokeDelta = {0, 0, 0.03f};
                        d.sculptor.dab(d.mesh, d.bvh, BrushType::Smooth, p, s);
                    }
                    d.undo.push(d.sculptor.endStroke());
                }
                d.mesh.recomputeAllNormals();
                const Groove g = grooveAt(d.mesh, gx, radius);
                const Groove twin = grooveAt(d.mesh, -gx, radius);
                std::printf("groove at %.1f mirror %d keep %d: sharp %.1f (twin %.1f) depth %.4f\n", gx, sym, keep, g.sharp, twin.sharp, g.depth);
                CHECK(g.sharp < 0.75f * (gx == 0.0f ? start : startAway).sharp); // (the V comes down, it does not sharpen: 96 against 72 before)
                CHECK(g.depth < 0.97f * (gx == 0.0f ? start : startAway).depth);
                if (sym && gx != 0.0f) CHECK(std::abs(twin.sharp - g.sharp) < 10.0f); // (the mirror's side alike)
            }
}
