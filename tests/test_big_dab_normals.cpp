// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// A dab of Sculptor::kAdaptiveMinVertices vertices or more carries its normals (Sculptor::analyticNormals) and leaves the exact ones for later. The
// stroke must come out as the exact path's all the same: its planes are taken from every vertex, not from a sample.
#include "GeomInvariants.h"
#include "TestHarness.h"

#include "core/Benchmark.h"
#include "core/Sculpt.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

using namespace sf;

namespace {

// Rough down to its single vertices, as a scan is, and thin beside the brush, as a limb is: the normals under it point far apart, what is left of their sum
// is short, and the plane needs every one of them.
const Mesh& roughLimb() {
    static const Mesh model = [] {
        constexpr float kThin = 0.3f, kRough = 1.5f; // (of the head's width and depth; of an edge)
        Mesh m = makeBenchHead(1'000'000);
        const float edge = 2.0f / std::sqrt(float(m.vertexCount()) / 3.14159265f) * std::sqrt(kThin);
        for (glm::vec3& p : m.positions) p.x *= kThin, p.z *= kThin;
        m.recomputeAllNormals();
        const std::vector<glm::vec3> normals = m.normals;
        for (size_t v = 0; v < m.vertexCount(); ++v) {
            uint32_t h = uint32_t(v) * 0x9E3779B1u;
            h = (h ^ (h >> 15)) * 0x85EBCA77u, h ^= h >> 13;
            m.positions[v] += normals[v] * (kRough * edge * (float(h & 0xffff) / 65535.0f - 0.5f));
        }
        m.recomputeAllNormals();
        return m;
    }();
    return model;
}

constexpr float kBig = 1.5f; // (a limb about 2 long and 0.6 wide: 250,000 vertices and more)

DabParams dabAt(const Document& d, float x, float radius) {
    RayHit hit;
    CHECK(d.bvh.raycast(d.mesh, glm::vec3(x, 0.1f, 5.0f), glm::vec3(0, 0, -1), hit));
    DabParams p;
    p.center = hit.position, p.viewDir = p.pickDir = glm::vec3(0, 0, -1);
    p.radius = radius, p.strength = 0.5f;
    p.strokeDelta = glm::vec3(0.05f, 0, 0);
    return p;
}

size_t reached(const Mesh& m, const DabParams& p) {
    return size_t(std::count_if(m.positions.begin(), m.positions.end(), [&](const glm::vec3& x) { return glm::distance(x, p.center) <= p.radius; }));
}

double degrees(const glm::vec3& a, const glm::vec3& b) { return glm::degrees(std::atan2(double(glm::length(glm::cross(a, b))), double(glm::dot(a, b)))); }

const Document& startDoc() {
    static const Document d = [] {
        Document made = makeDoc(roughLimb());
        made.syncBvh();
        return made;
    }();
    return d;
}

// The last x at which a ray down the view still meets the model, going out from its middle.
float outlineOf(const Document& d) {
    float x = 0.0f;
    for (RayHit hit; x < 3.0f && d.bvh.raycast(d.mesh, glm::vec3(x, 0.1f, 5.0f), glm::vec3(0, 0, -1), hit);) x += 0.002f;
    return x - 0.002f;
}

Document start(BrushType type, bool carried) {
    Document d = makeDoc(roughLimb());
    d.syncBvh();
    d.sculptor.adaptiveDabs = false;
    d.sculptor.analyticNormals = carried;
    d.sculptor.beginStroke(d.mesh, brushName(type));
    return d;
}

} // namespace

// The first dab of a stroke finds true normals everywhere: carried or not, it takes the same plane, to the bit. On the front, and at
// the outline, where half the ball holds nothing.
TEST(big_dab_takes_its_plane_from_every_vertex) {
    for (BrushType type : {BrushType::Standard, BrushType::Clay})
        for (const float x : {0.1f, outlineOf(startDoc()) - 0.01f}) {
            glm::vec3 normal[2], center[2];
            for (int carried = 0; carried < 2; ++carried) {
                Document d = start(type, carried == 1);
                const DabParams p = dabAt(d, x, kBig);
                CHECK(reached(d.mesh, p) >= 2 * Sculptor::kAdaptiveMinVertices * 9 / 10); // (well inside the size that carries)
                d.sculptor.dab(d.mesh, d.bvh, type, p, Symmetry{});
                CHECK(d.sculptor.lastFrame.valid);
                CHECK(d.sculptor.normalsPending() == (carried == 1)); // (the dab did carry its normals)
                normal[carried] = d.sculptor.lastFrame.normal, center[carried] = d.sculptor.lastFrame.areaCenter;
                d.sculptor.endStroke();
            }
            std::printf("  %s at x %.2f: the plane leans %.4f degrees off, its centre %.6f of the radius\n", brushName(type), double(x), degrees(normal[0], normal[1]),
                        double(glm::distance(center[0], center[1]) / kBig));
            CHECK(normal[0] == normal[1]);
            CHECK(center[0] == center[1]);
        }
}

// To and fro over the last stretch before the outline, two strokes, every dab carrying its normals: the shape against the exact path's from the same start, each
// picking its places on its own surface as the app does.
void strokesAgainstExact(const char* name, int places, float beyond, int dabs, size_t atLeast, glm::vec2 aside = {0.0f, 0.0f}) { // (the last place lies `beyond` radii past the outline: a ray that meets nothing lays no dab)
    Mesh ground = roughLimb();
    for (int stroke = 1; stroke <= 2; ++stroke) {
        Mesh laid[2];
        size_t fewest = SIZE_MAX, met[2] = {0, 0};
        float edge = 0.0f;
        for (int carried = 0; carried < 2; ++carried) {
            Document d = makeDoc(ground);
            d.syncBvh();
            if (carried == 0) edge = outlineOf(d);
            d.sculptor.adaptiveDabs = false, d.sculptor.analyticNormals = carried == 1;
            d.sculptor.beginStroke(d.mesh, "Standard");
            glm::vec3 last(0.0f);
            for (int i = 0; i < dabs; ++i) {
                const int k = i % (2 * places), place = k < places ? k : 2 * places - 1 - k;
                RayHit hit;
                if (!d.bvh.raycast(d.mesh, glm::vec3(edge - 0.01f * kBig + aside.x + beyond * kBig - 0.15f * kBig * float(places - 1 - place), 0.1f + aside.y, 5.0f), glm::vec3(0, 0, -1), hit)) continue;
                DabParams p;
                p.center = hit.position, p.viewDir = p.pickDir = glm::vec3(0, 0, -1), p.radius = kBig, p.strength = 0.5f;
                p.strokeDelta = met[carried] ? hit.position - last : glm::vec3(0.0f);
                last = hit.position, ++met[carried];
                if (carried == 1) fewest = std::min(fewest, reached(d.mesh, p));
                d.sculptor.beginBatch();
                d.sculptor.dab(d.mesh, d.bvh, BrushType::Standard, p, Symmetry{});
                d.sculptor.endBatch(d.mesh, d.bvh);
                d.sculptor.catchUpBehind(d.mesh, d.bvh, 0.35); // (as the app's solver, after each batch)
            }
            d.sculptor.flushDraft(d.mesh, d.bvh);
            d.sculptor.endStroke();
            laid[carried] = std::move(d.mesh);
        }
        CHECK(met[0] >= atLeast);
        CHECK(met[0] == met[1]);
        float off = 0.0f, moved = 0.0f;
        for (size_t v = 0; v < ground.vertexCount(); ++v) {
            off = std::max(off, glm::distance(laid[0].positions[v], laid[1].positions[v]));
            moved = std::max(moved, glm::distance(laid[0].positions[v], ground.positions[v]));
        }
        std::printf("  %s, stroke %d: %.3f %% of the largest move off (%zu of %d dabs, the smallest looked at %zu vertices)\n", name, stroke, 100.0 * double(off / moved), met[1], dabs, fewest);
        CHECK(fewest >= Sculptor::kAdaptiveMinVertices); // (every dab carries: else this shows the exact path against itself)
        CHECK(off <= 0.0005f * moved);
        ground = std::move(laid[0]);
    }
}

TEST(outline_stroke_of_big_dabs_ends_in_the_exact_shape) { strokesAgainstExact("up to the outline", 7, 0.0f, 14, 5); }

// One pass, and one more over it: no scrubbing, the nearest to ordinary use. Three pens a hair apart.
TEST(stroke_of_big_dabs_across_the_edge_ends_in_the_exact_shape) {
    constexpr float kPixel = kBig / 240.0f; // (of a brush 240 pixels wide each way)
    for (const glm::vec2 pen : {glm::vec2(0.3f, 0.2f), glm::vec2(-0.3f, 0.2f), glm::vec2(0.2f, -0.3f)}) strokesAgainstExact("across the edge", 13, 0.45f, 13, 3, pen * kPixel);
}

// What the brush promises, on a ball that is the same left and right: a big dab in the middle comes out the same on both sides with no symmetry switched on,
// moves nothing beyond its reach, sinks nothing, and leaves no spike in its falloff ring.
TEST(big_dab_invariant_even_on_an_even_ball) {
    const float radius = 1.2f;
    const std::vector<uint32_t> map = geom::mirrorMapX(geom::denseSphereFixture().mesh);
    for (int carried = 0; carried < 2; ++carried) {
        Document d = geom::denseSphere();
        const std::vector<glm::vec3> before = d.mesh.positions, normals = d.mesh.normals;
        d.sculptor.adaptiveDabs = false, d.sculptor.analyticNormals = carried == 1;
        DabParams p;
        p.center = glm::vec3(0, 0, 1), p.viewDir = p.pickDir = glm::vec3(0, 0, -1), p.radius = radius, p.strength = 0.5f;
        CHECK(reached(d.mesh, p) >= Sculptor::kAdaptiveMinVertices);
        d.sculptor.beginStroke(d.mesh, "Standard");
        d.sculptor.dab(d.mesh, d.bvh, BrushType::Standard, p, Symmetry{});
        CHECK(d.sculptor.normalsPending() == (carried == 1));
        d.sculptor.endStroke();
        const float moved = geom::maxMove(before, d.mesh), uneven = geom::symmetryError(d.mesh, map);
        const geom::EdgeReport ring = geom::edgeOutliers(d.mesh, before, {p.center}, radius, geom::meanEdge(d.mesh));
        std::printf("  %s: moved %.4f, uneven %.2g, sunk %.2g, beyond its reach %.2g, spikes %d (worst %.3f edges)\n", carried ? "carried" : "exact", double(moved), double(uneven),
                    double(geom::maxSink(before, d.mesh, normals)), double(geom::maxMoveOutside(before, d.mesh, {p.center}, radius)), ring.spikes, double(ring.worst));
        CHECK(moved > 0.0f);
        CHECK(uneven <= 1e-5f + 1e-4f * moved);
        CHECK(geom::maxSink(before, d.mesh, normals) <= 1e-6f);
        CHECK(geom::maxMoveOutside(before, d.mesh, {p.center}, radius) <= 1e-6f);
        CHECK(ring.spikes == 0);
        CHECK(geom::nonFinite(d.mesh) == 0 && geom::invertedFaces(before, d.mesh) == 0);
    }
}
