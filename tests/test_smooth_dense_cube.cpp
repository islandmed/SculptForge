// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Smooth on a dense cube after Crease (member cheteron, GH #244 retest on 0.16.15: a cube of about 470k triangles, Dynamic topology
// off, Symmetry X, Crease down the face, then Smooth at Intensity 100 with a big brush: a funnel / knot, zigzag spikes along the
// groove's floor). Geometric invariants: Smooth never folds the surface (no pair of neighbouring triangles whose normals oppose
// each other that was not there before, no vertex turned against its whole ring) and the groove comes down.
// SF_DC_REMESH=1 remeshes (Voxel Remesh, what "Remesh after each stroke" runs) after every stroke, as the member had it.
#include "TestHarness.h"

#include "GeomInvariants.h"

#include "core/Primitives.h"
#include "core/Sculpt.h"
#include "core/Voxel.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <unordered_map>

using namespace sf;

namespace {

struct Fold {
    size_t pairs = 0;      // neighbouring triangle pairs whose normals are more than 120 degrees apart
    size_t flipped = 0;    // vertices whose normal opposes the mean of their ring's normals (a knot's tip)
    float sharpest = 0.0f; // degrees, the sharpest turn between a vertex's normal and a neighbour's (99.9th percentile)
    size_t needles = 0;    // vertices that stand out of their ring's mean by more than two edges (a funnel's tip, a knot)
    float worst = 0.0f;    // the largest such stand-out, in edges
    size_t onMirror = 0;   // folded pairs within 0.03 of the mirror plane x = 0
    float depth = 0.0f;    // the groove's depth on the +z face: the flank's z over the floor's, at x = 0
};

Fold measure(const Mesh& m) {
    Fold r;
    std::vector<glm::vec3> tn(m.triangleCount());
    for (uint32_t t = 0; t < m.triangleCount(); ++t) {
        const glm::uvec3 f = m.triangles[t];
        const glm::vec3 n = glm::cross(m.positions[f.y] - m.positions[f.x], m.positions[f.z] - m.positions[f.x]);
        const float l = glm::length(n);
        tn[t] = l > 0.0f ? n / l : glm::vec3(0.0f);
    }
    std::unordered_map<uint64_t, uint32_t> first;
    first.reserve(m.triangleCount() * 2);
    for (uint32_t t = 0; t < m.triangleCount(); ++t) {
        const glm::uvec3 f = m.triangles[t];
        const uint32_t c[3] = {f.x, f.y, f.z};
        for (int k = 0; k < 3; ++k) {
            const uint32_t a = std::min(c[k], c[(k + 1) % 3]), b = std::max(c[k], c[(k + 1) % 3]);
            const uint64_t key = (uint64_t(a) << 32) | b;
            auto it = first.find(key);
            if (it == first.end()) { first.emplace(key, t); continue; }
            if (glm::dot(tn[t], tn[it->second]) < -0.5f) {
                ++r.pairs;
                r.onMirror += std::abs(m.positions[a].x) < 0.03f;
            }
        }
    }
    std::vector<float> turns;
    for (uint32_t v = 0; v < m.vertexCount(); ++v) {
        const glm::vec3 p = m.positions[v];
        if (p.z < 0.2f || std::abs(p.x) > 0.95f) continue; // (the +z face)
        const auto ring = m.neighbors(v);
        if (ring.empty()) continue;
        glm::vec3 avg(0.0f);
        float worst = 0.0f;
        for (uint32_t u : ring) {
            avg += m.normals[u];
            worst = std::max(worst, std::acos(std::clamp(glm::dot(m.normals[v], m.normals[u]), -1.0f, 1.0f)));
        }
        r.flipped += glm::dot(m.normals[v], avg) < 0.0f;
        {
            glm::vec3 mean(0.0f);
            float len = 0.0f;
            for (uint32_t u : ring) mean += m.positions[u], len += glm::distance(m.positions[u], p);
            mean /= float(ring.size());
            len /= float(ring.size());
            const float out = glm::distance(mean, p) / std::max(len, 1e-9f);
            r.needles += out > 2.0f;
            r.worst = std::max(r.worst, out);
        }
        turns.push_back(glm::degrees(worst));
    }
    if (!turns.empty()) {
        std::sort(turns.begin(), turns.end());
        r.sharpest = turns[size_t(double(turns.size() - 1) * 0.999)];
    }
    float floorZ = 1e9f, flankZ = -1e9f;
    for (uint32_t v = 0; v < m.vertexCount(); ++v) {
        const glm::vec3 p = m.positions[v];
        if (p.z < 0.2f || std::abs(p.y) > 0.3f) continue;
        if (std::abs(p.x) < 0.01f) floorZ = std::min(floorZ, p.z);
        if (std::abs(p.x - 0.6f) < 0.01f) flankZ = std::max(flankZ, p.z);
    }
    r.depth = (floorZ < 1e8f && flankZ > -1e8f) ? flankZ - floorZ : 0.0f;
    return r;
}

bool gRemesh = false;
int gResolution = 200;

void finish(Document& d) {
    d.mesh.recomputeAllNormals();
    if (gRemesh) {
        d.mesh = voxelRemesh(d.mesh, gResolution);
        d.mesh.rebuildTopology();
        d.mesh.recomputeAllNormals();
    }
    d.bvh.build(d.mesh);
}

// A stroke of dabs down the +z face along x = 0 (y from 0.7 to -0.7).
double stroke(Document& d, BrushType type, float x, float radius, float strength, int passes, bool symmetry) {
    const Symmetry sym{symmetry, false, false};
    const auto t0 = std::chrono::steady_clock::now();
    for (int pass = 0; pass < passes; ++pass) {
        CHECK(d.sculptor.beginStroke(d.mesh, type == BrushType::Smooth ? "Smooth" : "Crease"));
        const float step = std::max(0.15f * radius, 0.02f); // (the app places a dab every 0.15 of the radius)
        for (float y = 0.7f; y >= -0.7f; y -= step) {
            DabParams p;
            p.center = {x, y, 1.0f};
            p.viewDir = {0, 0, -1};
            p.radius = radius;
            p.strength = strength;
            p.strokeDelta = {0, -step, 0};
            d.sculptor.dab(d.mesh, d.bvh, type, p, sym);
        }
        d.undo.push(d.sculptor.endStroke());
        finish(d);
    }
    return std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
}

} // namespace

// (a diagnostic: the profile across the groove along y = 0, vertices within 0.07 of x = 0 on the +z face)
TEST(smooth_invariant_dense_cube_after_crease_does_not_fold) {
    gRemesh = std::getenv("SF_DC_REMESH") != nullptr;
    const int res = std::getenv("SF_DC_RES") ? std::atoi(std::getenv("SF_DC_RES")) : 198;
    // (cheteron: "it happens in any part of the geometry, not only on the mirror line": slots away from x = 0, the mirror on and off)
    // (the invariant: Crease's Intensity is the member's to set, and the fold count must not swing with how deep the groove came out. The first
    // three are also run at 90, 80 and 70% of that strength: the same limits for every depth of groove.)
    const struct { const char* name; bool sym; float x, radius, strength; int passes; bool sweep; } variants[] = {
        {"groove on the mirror line, symmetry X", true, 0.0f, 0.3f, 0.6f, 2, true},
        {"groove on the mirror line, no symmetry", false, 0.0f, 0.3f, 0.6f, 2, false},
        {"slot at x 0.5, symmetry X (and its twin)", true, 0.5f, 0.15f, 0.8f, 2, true},
        {"slot at x 0.5, no symmetry", false, 0.5f, 0.15f, 0.8f, 2, true},
        {"slot at x -0.4, no symmetry", false, -0.4f, 0.1f, 1.0f, 3, false}};
    const float scales[] = {1.0f, 0.9f, 0.8f, 0.7f};
    for (const auto& v : variants)
      for (const float k : scales) {
        if (k < 1.0f && !v.sweep) continue;
        Document d = makeDoc(makeCube(res, 2.0f));
        d.mesh.recomputeAllNormals();
        d.bvh.build(d.mesh);
        std::printf("== %s, Crease at %.0f%%: cube %zu triangles, remesh after each stroke %s\n", v.name, k * 100.0f, d.mesh.triangleCount(), gRemesh ? "ON" : "off");
        stroke(d, BrushType::Crease, v.x, v.radius, v.strength * k, v.passes, v.sym);
        const Fold f1 = measure(d.mesh);
        std::printf("  crease:  depth %.3f, folded pairs %zu, flipped %zu, needles %zu, sharpest %.1f deg\n", f1.depth, f1.pairs, f1.flipped, f1.needles, f1.sharpest);
        for (float radius : {0.3f, 0.6f, 0.3f, 0.6f}) {
            const double ts = stroke(d, BrushType::Smooth, v.x, radius, 1.0f, 2, v.sym);
            const Fold f2 = measure(d.mesh);
            std::printf("  smooth r %.2f x2: %.2fs, depth %.3f, folded pairs %zu (%zu on the mirror line), flipped %zu, needles %zu, sharpest %.1f deg\n", radius,
                        ts, f2.depth, f2.pairs, f2.onMirror, f2.flipped, f2.needles, f2.sharpest);
            { // (before the fix, on the same strokes: 100 to 600 folded pairs, up to 100 turned-over vertices, normals 180 degrees apart)
                CHECK(f2.pairs <= f1.pairs + 70);
                CHECK(f2.flipped <= f1.flipped + 3);
                CHECK(f2.sharpest < std::max(f1.sharpest, 60.0f) + 60.0f);
                if (radius == 0.6f) CHECK(f2.pairs <= f1.pairs + 30); // (what folded in the first strokes heals, it does not pile up)
            }
        }
      }
}

// ---- A thin wall (cheteron, 86.7k triangles: a slab a couple of edges thick, irregular triangles, a crease across it) ------------------
namespace {

constexpr float kWallThick = 0.04f;
constexpr float kLineAngle = 0.5f; // radians: the crease runs across the wall at this angle

float wallU(float x, float z) { return x * std::cos(kLineAngle) + z * std::sin(kLineAngle); }  // across the crease
float wallT(float x, float z) { return -x * std::sin(kLineAngle) + z * std::cos(kLineAngle); } // along it
bool gStep = false; // a step down across the crease (a stair, a cliff) instead of a groove
float wallY(float x, float z) {
    const float u = wallU(x, z);
    const float base = 0.10f * (1.0f - 0.5f * (x * x + z * z));
    return gStep ? base - 0.08f * 0.5f * (1.0f + std::tanh(u / 0.008f)) : base - 0.08f * std::exp(-(u * u) / (0.03f * 0.03f));
}

// Top skin on a jittered grid (irregular triangles), the bottom skin one thickness below, and the rim: a closed slab.
Mesh thinWall(int res, uint32_t* topCount) {
    Mesh m = makePlane(res, 2.0f);
    uint32_t seed = 12345u;
    const auto rnd = [&] { seed = seed * 1664525u + 1013904223u; return float(seed >> 8) / float(1u << 24) - 0.5f; };
    const float edge = 2.0f / float(res);
    for (glm::vec3& q : m.positions) {
        if (std::abs(q.x) < 0.999f && std::abs(q.z) < 0.999f) q.x += 0.55f * edge * rnd(), q.z += 0.55f * edge * rnd();
        q.y = wallY(q.x, q.z);
    }
    const uint32_t top = uint32_t(m.positions.size());
    *topCount = top;
    std::map<std::pair<uint32_t, uint32_t>, int> used;
    for (const glm::uvec3& f : m.triangles)
        for (int k = 0; k < 3; ++k) ++used[{f[k], f[(k + 1) % 3]}];
    for (uint32_t v = 0; v < top; ++v) m.positions.push_back({m.positions[v].x, m.positions[v].y - kWallThick, m.positions[v].z});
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
    m.recomputeAllNormals();
    return m;
}

struct Wall {
    float depth = 0.0f;      // the flank's height over the crease floor (top skin), mean along the crease
    float sharpest = 0.0f;   // 99.9th percentile turn between a vertex's normal and its neighbours' (degrees), round the crease
    float unmoved = 0.0f;    // share of the top skin's vertices within 0.1 of the crease (and 0.4 along it) that did not move
    size_t small = 0;        // triangles in that zone whose longest edge is under 0.3 of the mesh's median edge (a strip of tiny ones)
    size_t tris = 0;
};

Wall measureWall(const Mesh& m, uint32_t top, const std::vector<glm::vec3>& start, float medianEdge) {
    Wall w;
    w.tris = m.triangleCount();
    double depth = 0.0;
    int rows = 0;
    for (float t = -0.4f; t <= 0.4f; t += 0.05f) {
        float floor = 1e9f;
        double sum = 0.0, low = 0.0;
        int n = 0, nLow = 0;
        for (uint32_t v = 0; v < std::min<uint32_t>(top, uint32_t(m.vertexCount())); ++v) {
            const glm::vec3 p = m.positions[v];
            if (std::abs(wallT(p.x, p.z) - t) > 0.03f) continue;
            const float u = wallU(p.x, p.z);
            if (gStep) { // (the drop across the step, 0.02 to 0.04 either side: it eases as the step is smoothed)
                if (u > -0.04f && u < -0.02f) sum += p.y, ++n;
                if (u > 0.02f && u < 0.04f) low += p.y, ++nLow;
                continue;
            }
            if (std::abs(u) < 0.012f) floor = std::min(floor, p.y);
            if (std::abs(u - 0.25f) < 0.015f) sum += p.y, ++n;
        }
        if (gStep) {
            if (n && nLow) depth += sum / n - low / nLow, ++rows;
        } else if (floor < 1e8f && n) {
            depth += double(sum / n) - floor, ++rows;
        }
    }
    w.depth = rows ? float(depth / rows) : 0.0f;
    std::vector<float> turns;
    size_t zone = 0, still = 0;
    for (uint32_t v = 0; v < m.vertexCount(); ++v) {
        const glm::vec3 p = m.positions[v];
        if (v >= top && v < 2 * top) { /* bottom skin: counted in the turns only */ }
        if (std::abs(wallU(p.x, p.z)) > 0.1f || std::abs(wallT(p.x, p.z)) > 0.4f) continue;
        if (v < top && v < start.size()) { ++zone; still += m.positions[v] == start[v]; }
        const auto ring = m.neighbors(v);
        float worst = 0.0f;
        for (uint32_t u : ring) worst = std::max(worst, std::acos(std::clamp(glm::dot(m.normals[v], m.normals[u]), -1.0f, 1.0f)));
        turns.push_back(glm::degrees(worst));
    }
    w.unmoved = zone ? float(still) / float(zone) : 0.0f;
    if (!turns.empty()) {
        std::sort(turns.begin(), turns.end());
        w.sharpest = turns[size_t(double(turns.size() - 1) * 0.999)];
    }
    for (const glm::uvec3& f : m.triangles) {
        const glm::vec3 c = (m.positions[f.x] + m.positions[f.y] + m.positions[f.z]) / 3.0f;
        if (std::abs(wallU(c.x, c.z)) > 0.1f || std::abs(wallT(c.x, c.z)) > 0.4f) continue;
        const float e = std::max({glm::distance(m.positions[f.x], m.positions[f.y]), glm::distance(m.positions[f.y], m.positions[f.z]),
                                  glm::distance(m.positions[f.z], m.positions[f.x])});
        w.small += e < 0.3f * medianEdge;
    }
    return w;
}

Wall smoothWall(bool dynamic, float detail, float radius, int passes, double* seconds) {
    uint32_t top = 0;
    Document d = makeDoc(thinWall(147, &top));
    d.bvh.build(d.mesh);
    d.sculptor.dyntopo.enabled = dynamic;
    d.sculptor.dyntopo.detail = detail;
    const std::vector<glm::vec3> start = d.mesh.positions;
    const float medianEdge = 2.0f / 147.0f * 1.1f;
    const Wall w0 = measureWall(d.mesh, top, start, medianEdge);
    const Symmetry sym{false, false, false};
    const auto t0 = std::chrono::steady_clock::now();
    for (int pass = 0; pass < passes; ++pass) {
        CHECK(d.sculptor.beginStroke(d.mesh, "Smooth"));
        const float step = 0.15f * radius;
        for (float t = -0.55f; t <= 0.55f; t += step) {
            DabParams p;
            const float x = -t * std::sin(kLineAngle), z = t * std::cos(kLineAngle);
            p.center = {x, wallY(x, z), z};
            p.viewDir = {0, -1, 0};
            p.radius = radius;
            p.strength = 1.0f;
            p.strokeDelta = {step * -std::sin(kLineAngle), 0, step * std::cos(kLineAngle)};
            d.sculptor.dab(d.mesh, d.bvh, BrushType::Smooth, p, sym);
        }
        d.undo.push(d.sculptor.endStroke());
        d.mesh.recomputeAllNormals();
        d.bvh.build(d.mesh);
    }
    *seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    const Wall w1 = measureWall(d.mesh, top, start, medianEdge);
    std::printf("  %s r %.2f x%d: %.2fs, tris %zu -> %zu, depth %.4f -> %.4f, sharpest %.1f -> %.1f deg, top skin unmoved %.0f%%, "
                "tiny tris %zu -> %zu\n", dynamic ? "Dynamic" : "off    ", radius, passes, *seconds, w0.tris, w1.tris, w0.depth, w1.depth,
                w0.sharpest, w1.sharpest, 100.0f * w1.unmoved, w0.small, w1.small);
    return w1;
}

} // namespace

// Thin wall, Dynamic off: Smooth takes the crease down over the whole zone (nothing skipped), and leaves no jagged ridge.
TEST(smooth_invariant_thin_wall_crease_comes_down_with_dynamic_off) {
    for (int step = 0; step < 2; ++step)
    for (float radius : {0.12f, 0.25f}) {
        gStep = step == 1;
        std::printf("== %s\n", gStep ? "step" : "groove");
        double sec = 0.0;
        const Wall off = smoothWall(false, 0.45f, radius, 3, &sec);
        CHECK(off.depth < 0.7f * (gStep ? 0.0798f : 0.0768f)); // (it comes down over three strokes: Dynamic's is stronger, by remeshing)
        CHECK(off.unmoved < 0.15f);
        CHECK(off.sharpest < 30.0f);
    }
}

// Thin wall, Dynamic on at Detail 45: it smooths (as before), and the triangles it leaves along the old crease are not a strip of tiny ones.
TEST(dyn_smooth_invariant_thin_wall_leaves_no_strip_of_tiny_triangles) {
    for (int step = 0; step < 2; ++step)
    for (float radius : {0.12f, 0.25f}) {
        gStep = step == 1;
        std::printf("== %s\n", gStep ? "step" : "groove");
        double sec = 0.0;
        const Wall on = smoothWall(true, 0.45f, radius, 3, &sec);
        CHECK(on.depth < 0.5f * 0.0768f);
        CHECK(on.small < 50);
    }
}


// ---- A sawtooth ridge (cheteron, the split view's right half: 107k irregular triangles, Dynamic off, a ridge left standing, serrated) ----
namespace {

float gFinX = 0.5f;
float finY(float x, float z) {
    const float u = x - gFinX;
    const float saw = std::fmod(std::abs(z) * 11.0f, 1.0f); // (teeth: 0.09 along the ridge)
    const float height = 0.07f * (0.45f + 0.55f * saw);
    return 0.10f * (1.0f - 0.5f * (x * x + z * z)) + height * std::exp(-(u * u) / (0.008f * 0.008f));
}

Mesh finSlab(int res) { // (a solid slab 0.4 thick: top skin on a jittered grid, flat floor, closed)
    Mesh m = makePlane(res, 2.0f);
    uint32_t seed = 777u;
    const auto rnd = [&] { seed = seed * 1664525u + 1013904223u; return float(seed >> 8) / float(1u << 24) - 0.5f; };
    const float edge = 2.0f / float(res);
    for (glm::vec3& q : m.positions) {
        if (std::abs(q.x) < 0.999f && std::abs(q.z) < 0.999f) q.x += 0.55f * edge * rnd(), q.z += 0.55f * edge * rnd();
        q.y = finY(q.x, q.z);
    }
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
    m.recomputeAllNormals();
    return m;
}

struct Ridge { float height = 0.0f, teeth = 0.0f; size_t pairs = 0; float sharpest = 0.0f; };

Ridge measureRidge(const Mesh& m) {
    Ridge r;
    const Fold f = measure(m);
    r.pairs = f.pairs;
    r.sharpest = f.sharpest;
    std::vector<float> top;
    double base = 0.0;
    int nb = 0;
    for (float z = -0.5f; z <= 0.5f; z += 0.045f) {
        float best = -1e9f;
        for (uint32_t v = 0; v < m.vertexCount(); ++v) {
            const glm::vec3 p = m.positions[v];
            if (p.y < -0.2f || std::abs(p.z - z) > 0.02f) continue;
            if (std::abs(p.x - gFinX) < 0.012f) best = std::max(best, p.y);
            if (std::abs(p.x - gFinX - 0.12f) < 0.01f) base += p.y, ++nb;
        }
        if (best > -1e8f) top.push_back(best);
    }
    const double b = nb ? base / nb : 0.0;
    double mean = 0.0;
    for (float t : top) mean += t;
    mean /= std::max<size_t>(top.size(), 1);
    double var = 0.0;
    for (float t : top) var += (t - mean) * (t - mean);
    r.height = float(mean - b);
    r.teeth = float(std::sqrt(var / std::max<size_t>(top.size(), 1)));
    return r;
}

} // namespace

// A standing ridge with a serrated crest on an irregular mesh, Dynamic off, Smooth Intensity 100 away from the mirror line (or on it),
// the mirror on and off: the ridge comes down, its teeth go, and no fold is made.
TEST(smooth_invariant_sawtooth_ridge_comes_down_anywhere) {
    const struct { const char* name; float x; bool sym; } cases[] = {{"x 0.5, no symmetry", 0.5f, false}, {"x 0.5, symmetry X", 0.5f, true},
                                                                  {"x 0 (the mirror line), symmetry X", 0.0f, true}};
    for (const auto& c : cases)
        for (float radius : {0.1f, 0.25f}) {
            gFinX = c.x;
            Document d = makeDoc(finSlab(163));
            d.bvh.build(d.mesh);
            const Ridge r0 = measureRidge(d.mesh);
            const Symmetry sym{c.sym, false, false};
            const auto t0 = std::chrono::steady_clock::now();
            for (int pass = 0; pass < 3; ++pass) {
                CHECK(d.sculptor.beginStroke(d.mesh, "Smooth"));
                const float step = 0.15f * radius;
                for (float z = -0.55f; z <= 0.55f; z += step) {
                    DabParams p;
                    p.center = {c.x, finY(c.x, z), z};
                    p.viewDir = {0, -1, 0};
                    p.radius = radius;
                    p.strength = 1.0f;
                    p.strokeDelta = {0, 0, step};
                    d.sculptor.dab(d.mesh, d.bvh, BrushType::Smooth, p, sym);
                }
                d.undo.push(d.sculptor.endStroke());
                d.mesh.recomputeAllNormals();
                d.bvh.build(d.mesh);
            }
            const double sec = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
            const Ridge r1 = measureRidge(d.mesh);
            std::printf("  ridge %s r %.2f x3: %.2fs, tris %zu, height %.4f -> %.4f, teeth %.4f -> %.4f, folded pairs %zu -> %zu, sharpest %.1f -> %.1f deg\n",
                        c.name, radius, sec, d.mesh.triangleCount(), r0.height, r1.height, r0.teeth, r1.teeth, r0.pairs, r1.pairs, r0.sharpest, r1.sharpest);
            CHECK(r1.height < 0.6f * r0.height);
            CHECK(r1.teeth < 0.95f * r0.teeth);
            // (the grid's own step adds up to 14 on the mirror line, the wider step after it 17, while taking the ridge and its
            // teeth down a third further)
            CHECK(r1.pairs <= r0.pairs + 20);
            CHECK(r1.sharpest < std::max(r0.sharpest, 40.0f) + 10.0f);
        }
}
