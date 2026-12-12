// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// QRemesh 2 (core/QRemesh2.cpp, the default method): poles only where the cross field needs them (a sphere gets
// exactly eight), all quads at the target density, deterministic, exactly mirrored with symmetry, hard edges kept,
// the quality report, and the legacy method still there (method=legacy).
//
// SF_QREMESH_BENCH=<dir> runs the comparison against the legacy method (lion scan, the ICT head, a creature
// sculpted from a sphere, a hard-surface part; 2k / 5k / 10k quads), prints a Markdown table and writes each
// result as <dir>/<model>_<method>_<target>.obj for rendering. SF_BENCH_LIMITS=1 times QRemesh 2 on dense sculpts
// (1.3M, 5.2M and 21M triangles; SF_BENCH_SIZES=1,5,21 picks) with the peak memory of each run.
#include "TestHarness.h"

#include <glm/gtc/matrix_transform.hpp>

#include "core/Commands.h"
#include "core/MeshCheck.h"
#include "core/Primitives.h"
#include "core/QRemesh.h"
#include "core/SurfaceQuery.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

using namespace sf;

namespace {

constexpr double kHornsVsSphere = 40.0; // (qremesh2_invariant_pulled_horns_stay_fast: 13.8x with the cap, 142x without, 11-29)

float diag(const Mesh& m) { return glm::length(m.bounds().extent()); }

Mesh box(glm::vec3 size, glm::vec3 center, int resolution) {
    Mesh m = makeCube(resolution, 2.0f);
    for (glm::vec3& p : m.positions) p = center + p * 0.5f * size;
    m.recomputeAllNormals();
    return m;
}

Mesh combine(const std::vector<Mesh>& parts) {
    Mesh m;
    for (const Mesh& p : parts) {
        const uint32_t base = uint32_t(m.positions.size());
        m.positions.insert(m.positions.end(), p.positions.begin(), p.positions.end());
        for (const glm::uvec3& t : p.triangles) m.triangles.push_back(t + glm::uvec3(base));
    }
    m.rebuildTopology();
    m.recomputeAllNormals();
    return m;
}

void stroke(CommandRegistry& reg, Document& doc, const char* points, const char* brush, double radius, bool invert = false) {
    CHECK(reg.execute(doc, "stroke", {{"points", std::string(points)}, {"brush", std::string(brush)}, {"radius", radius},
                                      {"strength", 1.0}, {"invert", invert}})
              .ok);
}

// A sphere with ridges, a crease and a dent (as test_retopo.cpp), optionally divided.
Mesh sculptedSphere(int subdivide = 0) {
    CommandRegistry reg;
    Document doc;
    reg.execute(doc, "new_sphere", {{"subdivisions", 6.0}});
    stroke(reg, doc, "-0.6,0.3,2 0,0.5,2 0.6,0.3,2", "Standard", 0.18);
    stroke(reg, doc, "-0.5,-0.3,2 0.5,-0.4,2", "Crease", 0.12);
    stroke(reg, doc, "0.1,0,2 0.2,0.1,2", "Clay", 0.25, true);
    if (subdivide > 0) reg.execute(doc, "subdivide", {{"levels", double(subdivide)}});
    return doc.mesh;
}

// A creature blocked out from a sphere: a snout, brow ridges, horns, cheeks and a ridge down the back.
Mesh creature() {
    CommandRegistry reg;
    Document doc;
    reg.execute(doc, "new_sphere", {{"subdivisions", 6.0}});
    stroke(reg, doc, "0,-0.1,2 0,-0.15,2", "Inflate", 0.45);
    stroke(reg, doc, "-0.45,0.35,2 -0.1,0.45,2", "Standard", 0.14);
    stroke(reg, doc, "0.1,0.45,2 0.45,0.35,2", "Standard", 0.14);
    stroke(reg, doc, "-0.5,0.7,2 -0.6,0.95,2", "Standard", 0.12);
    stroke(reg, doc, "0.5,0.7,2 0.6,0.95,2", "Standard", 0.12);
    stroke(reg, doc, "-0.55,-0.15,2 -0.45,-0.25,2", "Clay", 0.2);
    stroke(reg, doc, "0.55,-0.15,2 0.45,-0.25,2", "Clay", 0.2);
    stroke(reg, doc, "-0.3,-0.45,2 0.3,-0.45,2", "Crease", 0.1);
    stroke(reg, doc, "0,0.9,-2 0,0.2,-2 0,-0.6,-2", "Standard", 0.16);
    return doc.mesh;
}

// A hard-surface part: a block with a thin fin and a boss (separate shells, as kitbashed).
Mesh hardSurface() {
    return combine({box({2.0f, 1.0f, 1.2f}, {0, 0, 0}, 24), box({1.4f, 0.6f, 0.08f}, {0, 0.8f, 0}, 32),
                    box({0.5f, 0.3f, 0.5f}, {0.6f, 0.0f, 0.75f}, 12)});
}

// A thin curved horn, 2455 x 691 x 149 like Oslen's Part (Discord): a flat section tapering to a ~4 mm tip.
Mesh horn(int resolution) {
    Mesh m = makeQuadSphere(resolution, 2.0f);
    for (glm::vec3& p : m.positions) {
        const glm::vec3 n = glm::normalize(p);
        const float t = 0.5f * (n.y + 1.0f), taper = 1.0f - 0.95f * t;
        p = {600.0f * t * t + 345.0f * n.x * taper, 2455.0f * t, 75.0f * n.z * taper};
    }
    m.recomputeAllNormals();
    return m;
}

struct Run {
    Mesh out;
    QRemeshStats st;
    bool ok = false;
};

Run run(const Mesh& m, int target, QRemeshMethod method, int symmetry = -1) {
    QRemeshOptions o;
    o.method = method;
    o.targetQuads = target;
    o.symmetryAxis = symmetry;
    Run r;
    std::string err;
    r.ok = qremesh(m, o, r.out, err, {}, &r.st);
    if (!r.ok) std::printf("  QRemesh failed: %s\n", err.c_str());
    return r;
}

void writeObj(const Mesh& m, const std::string& path) {
    std::ofstream f(path);
    for (const glm::vec3& p : m.positions) f << "v " << p.x << ' ' << p.y << ' ' << p.z << '\n';
    for (uint32_t t = 0; t < m.triangleCount(); ++t) {
        glm::uvec4 fc;
        const int k = m.exportFace(t, fc);
        if (k == 4) f << "f " << fc.x + 1 << ' ' << fc.y + 1 << ' ' << fc.z + 1 << ' ' << fc.w + 1 << '\n';
        else if (k == 3) f << "f " << fc.x + 1 << ' ' << fc.y + 1 << ' ' << fc.z + 1 << '\n';
    }
}

// Peak resident memory since the last reset (Linux; 0 elsewhere).
size_t peakRssMb() {
    std::ifstream s("/proc/self/status");
    std::string line;
    while (std::getline(s, line))
        if (line.rfind("VmHWM:", 0) == 0) return size_t(std::atol(line.c_str() + 6)) / 1024;
    return 0;
}
void resetPeakRss() {
    std::ofstream c("/proc/self/clear_refs");
    c << "5";
}

} // namespace

TEST(qremesh2_sphere_has_eight_poles) {
    const Mesh sphere = makeIcosphere(5);
    const Run r = run(sphere, 2000, QRemeshMethod::V2);
    CHECK(r.ok);
    const TopologyReport t = topologyReport(r.out);
    std::printf("  sphere: %zu quads, %zu poles (%zu x3), corners %.1f deg, Hausdorff %.3f%%\n", r.st.quads, r.st.quality.poles,
                r.st.quality.valence[3], r.st.quality.angleDeviation, r.st.quality.hausdorff);
    CHECK(t.manifold() && t.boundaryEdges == 0 && t.triangles == 0);
    CHECK(std::abs(double(r.st.quads) / 2000.0 - 1.0) < 0.1);
    CHECK(r.st.quality.poles == 8 && r.st.quality.valence[3] == 8); // a cube's layout: eight valence-3 poles
    CHECK(r.st.quality.angleDeviation < 8.0f);
    CHECK(r.st.quality.measured && r.st.quality.hausdorff < 0.5f);
    CHECK(r.st.fallbackPieces == 0);
    // The legacy method on the same sphere: many more poles.
    const Run l = run(sphere, 2000, QRemeshMethod::Legacy);
    CHECK(l.ok);
    std::printf("  legacy: %zu poles, corners %.1f deg\n", l.st.quality.poles, l.st.quality.angleDeviation);
    CHECK(l.st.quality.poles > 4 * r.st.quality.poles);
}

// Oslen's horn (Discord): the sharp tip used to get one singularity of index +4/4 that a quad mesh can't have, the
// grid map folded across the whole part (Hausdorff 7 %, thousands of poles, tens of seconds at high targets), and the
// quads stopped short of the point. Here (30k triangles, 3000 quads): 7.5 % and 1037 poles before, 0.5 % and 264
// after, about 2 s on the laptop. The thresholds leave room: the exact result moves with the compiler's rounding.
TEST(qremesh2_thin_horn_stays_clean) {
    const Mesh m = horn(50);
    const auto t0 = std::chrono::steady_clock::now();
    const Run r = run(m, 3000, QRemeshMethod::V2);
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    CHECK(r.ok);
    std::printf("  horn: %zu tris in, %zu quads, %zu poles, Hausdorff %.3f%%, %.0f ms\n", m.triangleCount(), r.st.quads,
                r.st.quality.poles, r.st.quality.hausdorff, ms);
    const TopologyReport t = topologyReport(r.out);
    CHECK(t.manifold() && t.boundaryEdges == 0);
    CHECK(r.st.quality.measured && r.st.quality.hausdorff < 2.0f);
    CHECK(r.st.quality.poles < 600);
    CHECK(ms < timeLimit(30000.0)); // "takes an eternity" guard only: CI machines differ
}

// Long thin horns pulled out of a ~20k-triangle sphere with Move (a member, 0.14.5: "stalls at 70%", minutes on a
// small model): the sharp-tip passes and Size Variation grew the proxy to 13x the even one (266k triangles) and the grid
// map solve to minutes. The proxy's growth is capped (QRemesh2.cpp kGrowth), so the horns take a small multiple of a
// plain sphere's time; the bar never goes back (a retry takes the rest of it, it doesn't start over).
namespace {
Mesh pulledHorns() {
    Mesh m = makeQuadSphere(40, 2.0f); // 19200 triangles
    const glm::vec3 dirs[5] = {{1, 0.1f, 0}, {0.9f, 0.4f, 0.2f}, {0.8f, -0.5f, 0.1f}, {0.9f, 0.1f, -0.5f}, {0.6f, 0.7f, -0.3f}};
    std::vector<glm::vec3> start = m.positions;
    for (glm::vec3 d : dirs) {
        d = glm::normalize(d);
        for (size_t v = 0; v < start.size(); ++v) {
            const float dist = glm::length(glm::normalize(start[v]) - d);
            if (dist < 0.05f) m.positions[v] += d * (10.0f * 0.5f * (1.0f + std::cos(3.14159265f * dist / 0.05f)));
        }
    }
    m.recomputeAllNormals();
    return m;
}
} // namespace

TEST(qremesh2_invariant_pulled_horns_stay_fast) {
    using Clock = std::chrono::steady_clock;
    const Mesh horns = pulledHorns(), sphere = makeQuadSphere(40, 2.0f);
    QRemeshOptions o;
    o.targetQuads = 5000;
    std::string err;
    Mesh out;
    CHECK(qremesh(sphere, o, out, err)); // warm-up (cold caches, thread start)
    auto t0 = Clock::now();
    CHECK(qremesh(sphere, o, out, err));
    const double plain = std::chrono::duration<double>(Clock::now() - t0).count();
    std::vector<float> bar;
    QRemeshStats st;
    t0 = Clock::now();
    const bool ok = qremesh(horns, o, out, err, [&](float f) { return bar.push_back(f), true; }, &st);
    const double horned = std::chrono::duration<double>(Clock::now() - t0).count();
    std::printf("  pulled horns: %zu quads in %.2f s, plain sphere %.2f s (%.1fx), %d attempts\n", st.quads, horned, plain,
                horned / plain, st.attempts);
    CHECK(ok);
    CHECK(topologyReport(out).manifold());
    CHECK(st.quads > 0.8 * 5000.0 && st.quads < 1.2 * 5000.0);
    CHECK(horned < kHornsVsSphere * plain); // a ratio, not a time: CI machines differ
    CHECK(std::is_sorted(bar.begin(), bar.end())); // the bar never goes back
}

// The cap only acts on a proxy that would grow past it: ordinary models come out exactly as without it.
TEST(qremesh2_invariant_growth_cap_leaves_ordinary_models_alone) {
    for (const Mesh& m : {makeQuadSphere(40, 2.0f), creature()}) {
        QRemeshOptions o;
        o.targetQuads = 3000;
        std::string err;
        Mesh capped, uncapped;
        CHECK(qremesh(m, o, capped, err));
#if defined(_WIN32)
        _putenv_s("SF_QR2_GROWCAP", "1e9");
        CHECK(qremesh(m, o, uncapped, err));
        _putenv_s("SF_QR2_GROWCAP", "");
#else
        setenv("SF_QR2_GROWCAP", "1e9", 1);
        CHECK(qremesh(m, o, uncapped, err));
        unsetenv("SF_QR2_GROWCAP");
#endif
        CHECK(capped.positions == uncapped.positions && capped.triangles == uncapped.triangles);
    }
}

// gh#226 (Quad Remesh held at 52% and Cancel did nothing): Cancel from another thread, as the app's button does, at
// points spread over a whole run (each phase: proxy build, cross field, grid map, extraction, relax) returns within a
// second and writes nothing; the run after it is the same as an uncancelled one. Two sizes keep it inside the 20 s
// test budget (the first draft ran 25 s on the PC): the ~82k-triangle sculpt takes every press point with and without
// Symmetry, and the ~330k one (the dense path, parallel pre-decimation) three points.
namespace {
// Presses Cancel at each fraction of a warm uncancelled run's time (the first run is the warm-up and the reference for
// the same-result check); returns the worst Cancel-to-return latency in seconds.
double cancelSweep(const Mesh& m, const QRemeshOptions& o, const std::vector<double>& points) {
    using Clock = std::chrono::steady_clock;
    Mesh whole, again;
    std::string err;
    CHECK(qremesh(m, o, whole, err)); // warm-up: the first run pays cold caches and thread start, so it is no timing
    const auto t0 = Clock::now();
    CHECK(qremesh(m, o, again, err));
    const double total = std::chrono::duration<double>(Clock::now() - t0).count();
    CHECK(again.positions == whole.positions && again.triangles == whole.triangles);
    double worst = 0.0;
    for (double at : points) {
        std::atomic<bool> cancel{false};
        Clock::time_point asked{};
        Mesh out;
        std::thread button([&] {
            std::this_thread::sleep_for(std::chrono::duration<double>(at * total));
            asked = Clock::now();
            cancel = true;
        });
        const bool ok = qremesh(m, o, out, err, [&](float) { return !cancel.load(); });
        const auto back = Clock::now();
        button.join();
        if (ok) continue; // finished before the press (a faster run than the timed one)
        const double latency = std::chrono::duration<double>(back - asked).count();
        worst = std::max(worst, latency);
        std::printf("  %u tris, symmetry %d, cancel at %.0f%% of %.2f s: back in %.0f ms\n", m.triangleCount(),
                    o.symmetryAxis, 100.0 * at, total, 1000.0 * latency);
        CHECK(err.find("cancelled") != std::string::npos);
        CHECK(out.triangleCount() == 0); // nothing written
        CHECK(latency < timeLimit(1.0));
    }
    std::printf("  %u tris, symmetry %d: worst Cancel latency %.0f ms\n", m.triangleCount(), o.symmetryAxis, 1000.0 * worst);
    return worst;
}
} // namespace

TEST(qremesh2_cancel_answers_within_a_second) {
    const Mesh small = sculptedSphere(0);
    for (int symmetry : {-1, 0}) { // Symmetry on adds the mirror-plane search and the cut before the pieces
        QRemeshOptions o;
        o.targetQuads = 3000;
        o.symmetryAxis = symmetry;
        cancelSweep(small, o, {0.05, 0.2, 0.35, 0.5, 0.65, 0.8, 0.92});
    }
    QRemeshOptions o;
    o.targetQuads = 3000;
    cancelSweep(sculptedSphere(1), o, {0.05, 0.25, 0.6}); // dense path: decimation first
}

// gh#226: a dense sculpt with grain (pores, scan noise) along its normals. The grain's sharp edges join into a net
// that is no hard edge, its points are no sharp tips, and a field with a singularity every few quads goes to the
// legacy method instead of the grid map: it finishes in seconds near the target (on the member's 2.4M triangles the
// grain gave 1.4M "hard edges", 690k singularities and a grid map that never finished). The target is 1500 quads: at
// 5000 the run took 15 s alone on the PC (20 s under load, over the budget); the mesh and the grain are the same
// (835 singularities, 9.5 s). Whether the field falls back to legacy depends on the singularities per target quad, so
// the test asserts the result (near the target, in time), not the path.
TEST(qremesh2_grainy_sculpt_is_not_hard_edges) {
    using Clock = std::chrono::steady_clock;
    Mesh m = sculptedSphere(1);
    m.recomputeAllNormals();
    const float d = diag(m);
    uint32_t state = 12345u;
    for (size_t v = 0; v < m.positions.size(); ++v) {
        state = state * 1664525u + 1013904223u;
        m.positions[v] += m.normals[v] * (0.002f * d * (2.0f * float(state >> 8) / float(1u << 24) - 1.0f));
    }
    m.recomputeAllNormals();
    const auto t0 = Clock::now();
    const Run r = run(m, 1500, QRemeshMethod::V2);
    const double s = std::chrono::duration<double>(Clock::now() - t0).count();
    std::printf("  grainy %u triangles: %.2f s, %zu quads, %zu singularities, %zu legacy pieces\n", m.triangleCount(),
                s, r.out.triangleCount() / 2, r.st.singularities, r.st.fallbackPieces);
    CHECK(r.ok);
    const double quads = double(r.out.triangleCount()) / 2.0;
    CHECK(quads > 0.75 * 1500.0 && quads < 1.25 * 1500.0);
    CHECK(s < timeLimit(20.0));
}

TEST(qremesh2_is_deterministic) {
    const Mesh m = creature();
    const Run a = run(m, 3000, QRemeshMethod::V2), b = run(m, 3000, QRemeshMethod::V2);
    CHECK(a.ok && b.ok);
    CHECK(a.out.positions == b.out.positions && a.out.triangles == b.out.triangles);
}

TEST(qremesh2_sculpt_beats_legacy) {
    const Mesh m = sculptedSphere();
    const Run v2 = run(m, 4000, QRemeshMethod::V2), legacy = run(m, 4000, QRemeshMethod::Legacy);
    CHECK(v2.ok && legacy.ok);
    const QuadQuality &a = v2.st.quality, &b = legacy.st.quality;
    std::printf("  sculpt 4000: v2 %zu poles, %.1f deg, mean %.3f%% | legacy %zu poles, %.1f deg, mean %.3f%%\n", a.poles,
                a.angleDeviation, a.meanDistance, b.poles, b.angleDeviation, b.meanDistance);
    CHECK(topologyReport(v2.out).manifold());
    CHECK(a.poles * 3 < b.poles);
    CHECK(a.angleDeviation < b.angleDeviation + 1.0f); // about as square, with a twentieth of the poles
    CHECK(a.meanDistance <= b.meanDistance * 1.1f);
}

TEST(qremesh2_symmetry_is_exact) {
    const Mesh m = creature(); // symmetric about x = 0 (the strokes are mirrored)
    const Run r = run(m, 3000, QRemeshMethod::V2, 0);
    CHECK(r.ok && r.st.symmetryUsed);
    const TopologyReport t = topologyReport(r.out);
    CHECK(t.manifold() && t.boundaryEdges == 0);
    // Every vertex has its mirror image among the vertices.
    TriangleBVH points;
    std::vector<glm::uvec3> tri(r.out.vertexCount());
    for (uint32_t v = 0; v < r.out.vertexCount(); ++v) tri[v] = {v, v, v};
    points.build(r.out.positions, tri);
    float worst = 0.0f;
    for (const glm::vec3& p : r.out.positions) {
        SurfaceHit hit;
        points.closestPoint({-p.x, p.y, p.z}, 1.0f, hit);
        worst = std::max(worst, hit.distance);
    }
    std::printf("  symmetric creature: %zu quads, worst mirror mismatch %.2e of the size\n", r.st.quads, double(worst / diag(m)));
    CHECK(worst < 1e-4f * diag(m));
}

TEST(qremesh2_hard_edges_and_groups) {
    const Mesh m = hardSurface();
    const Run r = run(m, 3000, QRemeshMethod::V2);
    CHECK(r.ok);
    std::printf("  hard surface: %zu quads, %zu poles, Hausdorff %.3f%%, %zu legacy pieces\n", r.st.quads, r.st.quality.poles,
                r.st.quality.hausdorff, r.st.fallbackPieces);
    CHECK(topologyReport(r.out).manifold());
    CHECK(r.st.quality.hausdorff < 1.0f); // the corners and the fin stay sharp
    // Follow Face Groups on a cube: the result keeps the six groups, each quad in one.
    CommandRegistry reg;
    Document doc;
    doc.setMesh(makeCube(24));
    CHECK(reg.execute(doc, "facegroup_auto_by_normals", {{"angle", 40.0}}).ok);
    QRemeshOptions o;
    o.targetQuads = 1200;
    o.keepGroups = true;
    o.detectEdges = false;
    Mesh out;
    std::string err;
    QRemeshStats st;
    CHECK(qremesh(doc.mesh, o, out, err, {}, &st));
    CHECK(out.hasFaceGroups());
    for (size_t t = 0; t + 1 < out.triangleCount(); t += 2) CHECK(out.facegroups[t] == out.facegroups[t + 1]);
    CHECK(st.quality.poles == 8); // a cube: one valence-3 pole per corner
}

TEST(qremesh2_command_method_and_report) {
    CommandRegistry reg;
    Document doc;
    reg.execute(doc, "new_sphere", {{"subdivisions", 4.0}});
    CommandResult r = reg.execute(doc, "qremesh", {{"target", 800.0}});
    CHECK(r.ok);
    std::printf("  %s\n", r.message.c_str());
    CHECK(r.message.find("Quality: 8 poles") != std::string::npos);
    CHECK(reg.execute(doc, "undo", {}).ok);
    r = reg.execute(doc, "qremesh", {{"target", 800.0}, {"method", std::string("legacy")}});
    CHECK(r.ok && r.message.find("legacy method") != std::string::npos);
    CHECK(!reg.execute(doc, "qremesh", {{"method", std::string("unknown")}}).ok);
    r = reg.execute(doc, "qremesh", {{"target", 500.0}, {"quality", false}});
    CHECK(r.ok && r.message.find("Quality") == std::string::npos);
}

TEST(qremesh2_benchmark) {
    const char* dir = std::getenv("SF_QREMESH_BENCH");
    if (!dir) return;
    CommandRegistry reg;
    struct Model {
        std::string name;
        Mesh mesh;
        int symmetry;
    };
    std::vector<Model> models;
    {
        Document doc;
        std::string lion = __FILE__;
        lion = lion.substr(0, lion.rfind("tests")) + "assets/demo/lion-head.glb";
        if (reg.execute(doc, "open", {{"path", lion}, {"subdivisions", 0.0}}).ok) models.push_back({"lion", doc.mesh, -1});
    }
    {
        Document doc;
        if (reg.execute(doc, "new_head", {}).ok) models.push_back({"head", doc.partMesh(0), 0});
    }
    models.push_back({"creature", creature(), 0});
    models.push_back({"hardsurface", hardSurface(), -1});
    models.push_back({"sculpt1m", sculptedSphere(2), -1});
    std::printf("\n| model | triangles | target | method | quads | time s | poles | x3/x5/other | corner dev deg | mean dist %% | Hausdorff %% |\n");
    std::printf("|---|---|---|---|---|---|---|---|---|---|---|\n");
    const char* only = std::getenv("SF_QREMESH_BENCH_MODELS"); // e.g. "lion,head"
    for (const Model& md : models)
        for (int target : {2000, 5000, 10000})
            for (QRemeshMethod method : {QRemeshMethod::Legacy, QRemeshMethod::V2}) {
                if (only && std::string(only).find(md.name) == std::string::npos) continue;
                if (method == QRemeshMethod::Legacy && std::getenv("SF_QREMESH_BENCH_V2_ONLY")) continue;
                const Run r = run(md.mesh, target, method, md.symmetry);
                if (!r.ok) continue;
                const QuadQuality& q = r.st.quality;
                const char* mname = method == QRemeshMethod::V2 ? "v2" : "legacy";
                std::printf("| %s | %zu | %d | %s | %zu | %.2f | %zu | %zu/%zu/%zu | %.1f | %.3f | %.2f |\n", md.name.c_str(),
                            md.mesh.triangleCount(), target, mname, r.st.quads + r.st.triangles, r.st.seconds, q.poles,
                            q.valence[3], q.valence[5], q.poles - q.valence[3] - q.valence[5], q.angleDeviation,
                            q.meanDistance, q.hausdorff);
                std::fflush(stdout);
                writeObj(r.out, std::string(dir) + "/" + md.name + "_" + mname + "_" + std::to_string(target) + ".obj");
            }
}

TEST(qremesh2_large_inputs) {
    if (!std::getenv("SF_BENCH_LIMITS")) return;
    std::vector<int> sizes{1, 5, 21};
    if (const char* s = std::getenv("SF_BENCH_SIZES")) {
        sizes.clear();
        std::stringstream ss(s);
        std::string item;
        while (std::getline(ss, item, ',')) sizes.push_back(std::atoi(item.c_str()));
    }
    std::printf("\n| input triangles | target | quads | time s | peak RSS MB (QRemesh) | poles | corner dev deg | mean dist %% | Hausdorff %% |\n");
    std::printf("|---|---|---|---|---|---|---|---|---|\n");
    for (int millions : sizes) {
        const int levels = millions >= 20 ? 4 : millions >= 5 ? 3 : 2; // 1.3M, 5.2M, 21M
        Mesh m = sculptedSphere(levels);
        m.clearQuads();
        for (int target : {2000, 5000, 10000}) {
            resetPeakRss();
            const size_t base = peakRssMb();
            const auto t0 = std::chrono::steady_clock::now();
            const Run r = run(m, target, QRemeshMethod::V2);
            const double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
            CHECK(r.ok);
            CHECK(topologyReport(r.out).manifold());
            const QuadQuality& q = r.st.quality;
            std::printf("| %zu | %d | %zu | %.1f (%.1f + report) | %zu (+%zu over the sculpt) | %zu | %.1f | %.3f | %.2f |\n",
                        m.triangleCount(), target, r.st.quads, s, r.st.seconds, peakRssMb(), peakRssMb() - base, q.poles,
                        q.angleDeviation, q.meanDistance, q.hausdorff);
            std::fflush(stdout);
            CHECK(r.st.seconds < (m.triangleCount() > 10'000'000 ? 120.0 : 30.0)); // timing-ok: the test returns early without SF_BENCH_LIMITS
        }
    }
}

// 12-12 crash report (a 592k-triangle AI mesh after Delete Masked, mesh_fix all and close_holes twice: a cut-open Part with
// duplicated triangles, where the cap of a duplicate is a duplicate again, then qremesh fill_holes=true): the same defects
// on a small sphere. The command must answer (done or an error), never take the app with it, and the Part must stay editable.
namespace {
Mesh damagedSphere() {
    Mesh m = makeIcosphere(5);
    std::vector<glm::uvec3> kept;
    for (size_t i = 0; i < m.triangles.size(); ++i) {
        const glm::uvec3 t = m.triangles[i];
        const glm::vec3 c = (m.positions[t.x] + m.positions[t.y] + m.positions[t.z]) / 3.0f;
        if (c.z > 0.9f || (c.x > 0.8f && std::abs(c.y) < 0.15f)) continue; // two cut-open patches
        kept.push_back(t);
        if (i % 97 == 0) kept.push_back(t); // duplicated triangles (non-manifold edges)
        if (i % 211 == 0) kept.push_back({t.z, t.y, t.x}); // and flipped copies
    }
    m.triangles = kept;
    m.rebuildTopology();
    return m;
}
} // namespace

TEST(qremesh_invariant_damaged_part_with_fill_holes_answers_and_stays_on_the_surface) {
    CommandRegistry reg;
    Document doc = makeDoc(damagedSphere());
    const size_t before = doc.mesh.triangleCount();
    const auto start = std::chrono::steady_clock::now();
    CommandResult r = reg.execute(doc, "qremesh", {{"target", 800.0}, {"fill_holes", true}, {"keep_original", true}, {"quality", false}});
    const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    std::printf("  %.1f s: %s\n", seconds, r.message.c_str());
    CHECK(!r.message.empty());
    // The duplicates go first: kept in, their false non-manifold edges made the grid map take 24 s here (0.4 s without them).
    CHECK(r.message.find("duplicate triangles first") != std::string::npos);
    CHECK(seconds < timeLimit(10.0));
    if (r.ok) {
        CHECK(doc.mesh.triangleCount() > 0 && doc.partCount() == 2);
        // The promise: the quads lie on the sphere the damaged Part came from (no vertex off the surface, nothing non-finite),
        // and no triangle repeats another.
        float worst = 0.0f;
        for (const glm::vec3& p : doc.mesh.positions) worst = std::max(worst, std::abs(glm::length(p) - 1.0f));
        CHECK(worst < 0.15f); // (a flat cap over the cut-open patch is 0.1 off the sphere at most)
        CHECK(checkMesh(doc.mesh).count[size_t(MeshIssue::Duplicate)] == 0);
    }
    else CHECK(doc.mesh.triangleCount() == before); // a failure leaves the Part as it was
    CHECK(reg.execute(doc, "undo", {}).ok || !r.ok);
}

TEST(qremesh_command_steps_match_the_command_and_fail_safe) {
    CommandRegistry reg;
    Document a = makeDoc(makeIcosphere(4));
    Document b = makeDoc(makeIcosphere(4));
    const Args args{{"target", 600.0}, {"quality", false}};
    CHECK(reg.execute(a, "qremesh", args).ok);
    // The same in three steps, as the app's worker runs it: plan (copies the Part), run (no Document), finish (one undo step).
    QRemeshCommandPlan plan;
    std::string error;
    CHECK(planQRemeshCommand(b, args, plan, error));
    QRemeshCommandResult done;
    float last = 0.0f;
    CHECK(runQRemeshCommand(plan, done, error, [&](float f) { last = f; return true; }));
    CHECK(last > 0.0f);
    const size_t untouched = b.mesh.triangleCount();
    CHECK(finishQRemeshCommand(b, plan, std::move(done)).ok);
    CHECK(b.mesh.triangleCount() == a.mesh.triangleCount());
    CHECK(b.mesh.triangleCount() != untouched);
    CHECK(b.undo.canUndo());

    // Cancel: an error and nothing to apply.
    Document c = makeDoc(makeIcosphere(4));
    CHECK(planQRemeshCommand(c, args, plan, error));
    QRemeshCommandResult cancelled;
    CHECK(!runQRemeshCommand(plan, cancelled, error, [](float) { return false; }));
    CHECK(!error.empty());
    CHECK(c.mesh.triangleCount() == untouched);

    // A failure inside (here: the progress hook throws, as a bad_alloc deep in a solver would) is the command's error.
    CHECK(planQRemeshCommand(c, args, plan, error));
    QRemeshCommandResult failed;
    error.clear();
    CHECK(!runQRemeshCommand(plan, failed, error, [](float) -> bool { throw std::bad_alloc(); }));
    CHECK(error.find("unchanged") != std::string::npos);
    CHECK(c.mesh.triangleCount() == untouched);

    // Everything masked: refused up front, before any copy.
    Document d = makeDoc(makeIcosphere(3));
    d.mesh.mask.assign(d.mesh.vertexCount(), 1.0f);
    CHECK(!planQRemeshCommand(d, {{"keep_masked", true}}, plan, error));
}

// ASan, 12-12: applyQRemesh read the active Part's transform through a reference into doc.parts after addPart had grown (and
// freed) the vector: the hidden "Original" got whatever the freed memory held. Its place and name come from the Part as it was.
TEST(qremesh_keep_original_copies_the_parts_place_and_name) {
    CommandRegistry reg;
    Document doc = makeDoc(makeIcosphere(3));
    for (int i = 0; i < 5; ++i) doc.addPart(makeIcosphere(2), "Filler " + std::to_string(i), false); // (a vector that must grow on insert)
    doc.activePart = 0;
    doc.parts[0].name = "Hamster";
    const glm::mat4 place = glm::translate(glm::mat4(1.0f), glm::vec3(2.0f, -1.0f, 0.5f));
    doc.parts[0].transform = place;
    CHECK(reg.execute(doc, "qremesh", {{"target", 300.0}, {"keep_original", true}, {"quality", false}}).ok);
    CHECK(doc.partCount() == 7);
    CHECK(doc.parts[1].name == "Hamster Original");
    CHECK(!doc.parts[1].visible);
    CHECK(doc.parts[1].transform == place);
}
