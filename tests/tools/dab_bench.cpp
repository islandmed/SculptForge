// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// One big dab on a dense mesh, part by part. A 240 px brush on 28M triangles reaches a quarter of the mesh (3.6M
// vertices) per dab; this places a short stroke of such dabs the way the app's solver does (dab, then a share of the
// exact normals behind the brush; the rest at the stroke's end) and prints where each dab's time goes: finding the
// vertices, the filters, the area plane, the offsets, moving them, the BVH, the normals. Then the whole mesh's
// fingerprint (positions and normals, bit for bit), so two builds or two thread counts can be compared.
//
//   sf_dab_bench [--tris 28000000] [--share 0.25] [--dabs 12] [--brush standard|clay|flatten|crease|pinch|inflate|smooth]
//                [--fast] [--no-analytic] [--batch N] [--compare N] [--threads N] [--log]
//
// --share: the share of the mesh's vertices a dab reaches. --fast: Fast Big Brushes (Sculptor::adaptiveDabs).
// --one-by-one: the plane brushes' vertices one at a time (Sculptor::wideKernel off).
// --batch N (with --fast): the dabs go to the solver N at a time, as when N are waiting (fused batches, core/SculptBatch.cpp):
// what the exact solve behind a stroke costs per dab when it takes the waiting dabs in one pass.
// --compare N: instead of timing, the same dabs dab by dab (as the app places them when nothing waits) and N at a time (fused), from
// the same mesh, each dab picked on the surface as it is when it is placed (so a group's dabs aim at the surface from before the group):
// how far the two results lie apart, in % of one dab's depth (the largest move one dab makes), and both fingerprints.
// --no-analytic: the exact path (normals from the rings, dab by dab). --brush takes a list (a,b,c): each on the same
// untouched mesh. Threads: --threads or SF_THREADS.
#include "core/Benchmark.h"
#include "core/Document.h"
#include "core/Project.h"
#include "core/ThreadPool.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#ifdef __linux__
#include <malloc.h>
#include <unistd.h>
#endif

using namespace sf;
using Clock = std::chrono::steady_clock;

namespace {

double msSince(Clock::time_point t) { return std::chrono::duration<double, std::milli>(Clock::now() - t).count(); }

double median(std::vector<double> v) {
    if (v.empty()) return 0.0;
    std::sort(v.begin(), v.end());
    return v[v.size() / 2];
}

// The memory the process has in use, in MB (0: not known here). What a vector has only set aside and never touched is not in it.
double residentMB() {
#ifdef __GLIBC__
    malloc_trim(0); // (freed memory given back first: used again, it would hide what is new)
#endif
#ifdef __linux__
    if (std::FILE* f = std::fopen("/proc/self/statm", "r")) {
        long all = 0, resident = 0;
        const int n = std::fscanf(f, "%ld %ld", &all, &resident);
        std::fclose(f);
        if (n == 2) return double(resident) * double(sysconf(_SC_PAGESIZE)) / 1e6;
    }
#endif
    return 0.0;
}

uint64_t fingerprint(const std::vector<glm::vec3>& a) { // FNV-1a over the bytes
    uint64_t h = 1469598103934665603ull;
    const unsigned char* b = reinterpret_cast<const unsigned char*>(a.data());
    for (size_t i = 0, n = a.size() * sizeof(glm::vec3); i < n; ++i) h = (h ^ b[i]) * 1099511628211ull;
    return h;
}

// Where dab i of a stroke of `dabs` lies across the front of the sphere: a seventh of the brush radius a dab (36 px at 240 px). A stroke
// too long for the sphere turns back at 0.8 radius and crosses itself, so every dab lands on it.
float pathX(int i, int dabs, float radius, float ball) { // (the ball's edge turns it back, not the brush's: a small brush goes on and leaves its place)
    const float step = radius / 6.7f, reach = 0.8f * ball;
    if (0.5f * float(dabs - 1) * step <= 0.85f * ball) return (float(i) - 0.5f * float(dabs - 1)) * step;
    const float t = std::fmod(float(i) * step, 4.0f * reach); // -reach .. reach .. -reach
    return t < 2.0f * reach ? t - reach : 3.0f * reach - t;
}

} // namespace

int main(int argc, char** argv) {
    size_t tris = 28'000'000;
    double share = 0.25;
    int dabs = 12, rounds = 1;
    bool owners = false, half = false, dropped = false; // (half: the list half made when the stroke begins, no step during it)
    std::string ways, file;
    bool slant = false, visible = false, warm = false;
    float strength = 0.5f;
    std::string brush = "standard";
    bool fast = false, analytic = true, log = false, oneByOne = false;
    int threads = 0, batch = 1, compare = 0;
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        auto next = [&]() -> std::string { return i + 1 < argc ? argv[++i] : ""; };
        if (a == "--tris") tris = size_t(std::atof(next().c_str()));
        else if (a == "--share") share = std::atof(next().c_str());
        else if (a == "--dabs") dabs = std::atoi(next().c_str());
        else if (a == "--brush") brush = next();
        else if (a == "--fast") fast = true;
        else if (a == "--one-by-one") oneByOne = true; // (Sculptor::wideKernel off: the fingerprints must be the same)
        else if (a == "--no-analytic") analytic = false;
        else if (a == "--batch") batch = std::max(1, std::atoi(next().c_str()));
        else if (a == "--compare") compare = std::max(2, std::atoi(next().c_str()));
        else if (a == "--threads") threads = std::atoi(next().c_str());
        else if (a == "--log") log = true;
        // --ways 0,o,h: these in turn on one mesh, the tree built anew for each (0 no owner list, o the list ready before the stroke, h half made and
        // left so, d made and dropped again: today's stroke after the same work); --rounds N: that N times, each round beginning one way later.
        else if (a == "--ways") ways = next();
        else if (a == "--file") file = next(); // (a project instead of the ball, its middle at the origin; share is then of a ball as wide as it)
        else if (a == "--rounds") rounds = std::max(1, std::atoi(next().c_str()));
        else if (a == "--visible") visible = true; // (visible only: a ray for every vertex of the dab)
        else if (a == "--warm") warm = true;       // (with --ways: today's way once more before all others, printed as WARM: the first stroke pays for what is made once)
        else if (a == "--slant") slant = true;                      // (the ball turned, so the stroke's normal lies between all three axes)
        else if (a == "--strength") strength = float(std::atof(next().c_str()));
    }
    if (threads > 0) ThreadPool::setSharedThreadCount(threads);
    std::vector<std::string> brushes;
    for (size_t at = 0; at <= brush.size();) {
        const size_t comma = std::min(brush.find(',', at), brush.size());
        if (comma > at) brushes.push_back(brush.substr(at, comma - at));
        at = comma + 1;
    }

    if (!ways.empty()) {
        std::vector<std::string> way, all;
        for (size_t at = 0; at <= ways.size();) {
            const size_t comma = std::min(ways.find(',', at), ways.size());
            if (comma > at) way.push_back(ways.substr(at, comma - at));
            at = comma + 1;
        }
        for (int r = 0; r < rounds; ++r)
            for (const std::string& b : brushes)
                for (size_t w = 0; w < way.size(); ++w) all.push_back(b + ":" + way[(w + size_t(r)) % way.size()]);
        if (warm) all.insert(all.begin(), brushes.front() + ":0");
        brushes = all;
    }

    Document doc;
    auto t0 = Clock::now();
    if (!file.empty()) {
        std::string error;
        if (!loadProject(file, doc, error)) {
            std::printf("%s: %s\n", file.c_str(), error.c_str());
            return 1;
        }
        AABB box;
        for (const glm::vec3& p : doc.mesh.positions) box.expand(p);
        for (glm::vec3& p : doc.mesh.positions) p -= box.center();
    } else {
        doc.mesh = makeBenchSphere(tris);
    }
    doc.mesh.multires.reset();
    glm::mat3 turn(1.0f);
    if (slant) { // (+Z to (1, 1, 1))
        const glm::vec3 z = glm::normalize(glm::vec3(1.0f)), x = glm::normalize(glm::cross(glm::vec3(0, 1, 0), z));
        turn = glm::mat3(x, glm::cross(z, x), z);
        for (glm::vec3& p : doc.mesh.positions) p = turn * p;
    }
    doc.mesh.rebuildTopology();
    if (slant) doc.mesh.recomputeAllNormals();
    const double meshMs = msSince(t0);
    t0 = Clock::now();
    doc.bvh.build(doc.mesh);
    Mesh& m = doc.mesh;
    // The sphere's radius, and the dab radius whose ball holds `share` of its surface: a cap of chord c has the
    // area pi c^2, the sphere 4 pi R^2.
    float R = 0.0f;
    for (size_t v = 0; v < m.vertexCount(); v += std::max<size_t>(1, m.vertexCount() / 1024)) R = std::max(R, glm::length(m.positions[v]));
    if (!file.empty()) { // (half its width)
        R = 0.0f;
        for (const glm::vec3& p : m.positions) R = std::max(R, std::abs(p.x));
    }
    const float radius = 2.0f * R * float(std::sqrt(std::clamp(share, 0.0001, 0.9)));
    std::printf("mesh: %zu triangles, %zu vertices (made in %.0f ms, BVH %.0f ms); %d threads; dab radius %.3f of sphere radius %.3f%s%s\n",
                m.triangleCount(), m.vertexCount(), meshMs, msSince(t0), ThreadPool::shared().threads(), radius, R,
                fast ? ", Fast Big Brushes" : "", analytic ? "" : ", exact normals dab by dab");
    const std::vector<glm::vec3> positions0 = m.positions, normals0 = m.normals;

    for (size_t bi = 0; bi < brushes.size(); ++bi) {
    brush = brushes[bi];
    if (const size_t colon = brush.find(':'); colon != std::string::npos) {
        half = brush.back() == 'h', dropped = brush.back() == 'd', owners = half || dropped || brush.back() == 'o';
        brush.resize(colon);
    }
    BrushType type = BrushType::Standard;
    if (brush == "clay") type = BrushType::Clay;
    else if (brush == "flatten") type = BrushType::Flatten;
    else if (brush == "crease") type = BrushType::Crease;
    else if (brush == "pinch") type = BrushType::Pinch;
    else if (brush == "inflate") type = BrushType::Inflate;
    else if (brush == "smooth") type = BrushType::Smooth;
    if (bi > 0) { // (the mesh as it was)
        m.positions = positions0, m.normals = normals0;
        doc.bvh.build(m);
    }
    if (compare > 0) {
        // The dab list, picked once on the untouched mesh (both runs place the same dabs).
        std::vector<DabParams> list;
        glm::vec3 from(0.0f);
        for (int i = 0; i < dabs; ++i) {
            const float x = pathX(i, dabs, radius, R);
            RayHit hit;
            if (!doc.bvh.raycast(m, glm::vec3(x, 0.1f * R, 5.0f * R), glm::vec3(0, 0, -1), hit)) continue;
            DabParams p;
            p.center = hit.position, p.viewDir = glm::vec3(0, 0, -1), p.radius = radius, p.strength = 0.5f;
            p.strokeDelta = list.empty() ? glm::vec3(0.0f) : hit.position - from;
            p.pickNormal = hit.normal, p.pickDir = glm::vec3(0, 0, -1);
            from = hit.position;
            list.push_back(p);
        }
        const Symmetry none{false, false, false};
        const auto place = [&](bool fused, std::vector<glm::vec3>& out, double& depth) {
            m.positions = positions0, m.normals = normals0;
            doc.bvh.build(m);
            Sculptor& sc = doc.sculptor;
            sc.adaptiveDabs = fused;
            sc.analyticNormals = analytic;
            sc.beginStroke(m, brush);
            depth = 0.0;
            glm::vec3 at(0.0f);
            for (size_t i = 0; i < list.size(); ++i) {
                if (fused && i > 0 && (i - 1) % size_t(compare) == 0) sc.beginBatch(); // (the first dab alone, as a stroke's first is)
                // The pick, as the app's: where the pen's ray meets the surface as it is now. Dab by dab that is after every dab before; in a
                // group nothing has moved yet, and the sculptor carries the picked point through the group's earlier dabs (SculptBatch.cpp).
                DabParams p = list[i];
                RayHit hit;
                if (doc.bvh.raycast(m, glm::vec3(p.center.x, p.center.y, 5.0f * R), glm::vec3(0, 0, -1), hit)) {
                    p.strokeDelta = i ? hit.position - at : glm::vec3(0.0f);
                    p.center = hit.position, p.pickNormal = hit.normal;
                    at = hit.position;
                }
                sc.dab(m, doc.bvh, type, p, none);
                if (fused && i > 0 && ((i - 1) % size_t(compare) == size_t(compare) - 1 || i + 1 == list.size())) sc.endBatch(m, doc.bvh);
                if (i == 0) // one dab's depth: the largest move the first dab makes
                    for (size_t v = 0; v < m.vertexCount(); ++v) depth = std::max(depth, double(glm::distance(m.positions[v], positions0[v])));
            }
            sc.flushDraft(m, doc.bvh);
            UndoRecord rec = sc.endStroke();
            out = m.positions;
            std::printf("%s %s: fingerprint positions %016llx normals %016llx\n", brush.c_str(), fused ? "fused" : "dab by dab",
                        static_cast<unsigned long long>(fingerprint(m.positions)), static_cast<unsigned long long>(fingerprint(m.normals)));
        };
        std::vector<glm::vec3> one, many;
        double depth = 0.0, depthFused = 0.0;
        place(false, one, depth);
        place(true, many, depthFused);
        double worst = 0.0, sum = 0.0, moved = 0.0, deepest = 0.0;
        for (size_t v = 0; v < one.size(); ++v) {
            const double far = double(glm::distance(one[v], positions0[v]));
            if (far <= 0.0 && many[v] == positions0[v]) continue;
            const double d = double(glm::distance(one[v], many[v]));
            worst = std::max(worst, d), sum += d, moved += 1.0, deepest = std::max(deepest, far);
        }
        std::printf("%s, %zu dabs, fused %d at a time against dab by dab: largest difference %.2f %% of one dab's depth, mean %.3f %% (one dab %.5f, the stroke's "
                    "deepest move %.5f, %.2fM vertices moved)\n", brush.c_str(), list.size(), compare, depth > 0.0 ? 100.0 * worst / depth : 0.0,
                    depth > 0.0 && moved > 0.0 ? 100.0 * sum / moved / depth : 0.0, depth, deepest, moved / 1e6);
        continue;
    }
    Sculptor& sc = doc.sculptor;
    sc.adaptiveDabs = fast;
    if (oneByOne) sc.wideKernel = false;
    sc.analyticNormals = analytic;
    size_t steps = 0;
    double stepMost = 0.0, stepSum = 0.0;
    const size_t treeBytes = doc.bvh.memoryBytes();
    const double residentBefore = residentMB();
    for (bool done = !owners; !done; ++steps) { // (in the app's idle steps of about 4 ms)
        const auto step = Clock::now();
        done = doc.bvh.advanceVertexOwners(m, 4.0) || (half && doc.bvh.vertexOwnerList().size() >= m.vertexCount() / 2);
        const double ms = msSince(step);
        stepMost = std::max(stepMost, ms), stepSum += ms;
    }
    std::printf("OWNER LIST: %s; %zu steps, longest %.2f ms, all %.0f ms; the tree %.1f MB, with it %.1f MB; in use %+.1f MB; leaf corners: %s\n", doc.bvh.hasVertexOwners() ? "ready" : doc.bvh.vertexOwnersStarted() ? "half made" : "none", steps, stepMost, stepSum,
                double(treeBytes) / 1e6, double(doc.bvh.memoryBytes()) / 1e6, residentMB() - residentBefore, doc.bvh.hasLeafCorners() ? "yes" : "no");
    if (dropped) doc.bvh.dropVertexOwners();
    if (!ways.empty()) { // (every way begins with all cores awake: the list is made on one, today's tree on all)
        std::vector<float> sink(m.vertexCount());
        for (const auto awake = Clock::now(); msSince(awake) < 80.0;)
            poolFor(sink.size(), [&](size_t b, size_t e) {
                for (size_t v = b; v < e; ++v) sink[v] = std::sqrt(glm::dot(m.positions[v], m.positions[v]) + sink[v]);
            }, 4096);
    }
    sc.beginStroke(m, brush);
    std::vector<double> picks;
    double strokeMs = 0.0, pickAll = 0.0;
    const SculptTimings before = sc.timings;
    const Symmetry sym{false, false, false};
    std::vector<double> wall, query, filter, plane, offset, apply, kernel, bvh, normals, verts;
    glm::vec3 last(0.0f);
    int pendingDabs = 0;
    Clock::time_point batchStart;
    SculptTimings batchBefore;
    const auto closeBatch = [&] { // the waiting dabs in one pass, timed per dab
        if (pendingDabs == 0) return;
        sc.endBatch(m, doc.bvh);
        sc.catchUpBehind(m, doc.bvh, 0.35);
        const double ms = msSince(batchStart) / double(pendingDabs);
        const SculptTimings& a = sc.timings;
        const double n = double(pendingDabs);
        wall.push_back(ms), kernel.push_back((a.kernelMs - batchBefore.kernelMs) / n), bvh.push_back((a.bvhMs - batchBefore.bvhMs) / n);
        normals.push_back((a.normalsMs - batchBefore.normalsMs) / n), verts.push_back(double(a.vertices - batchBefore.vertices) / n);
        query.push_back((a.queryMs - batchBefore.queryMs) / n), filter.push_back(0), plane.push_back((a.planeMs - batchBefore.planeMs) / n);
        offset.push_back((a.offsetMs - batchBefore.offsetMs) / n), apply.push_back((a.applyMs - batchBefore.applyMs) / n);
        if (log) std::printf("batch of %d: %7.1f ms a dab = kernel %6.1f + BVH %5.1f + normals %5.1f\n", pendingDabs, ms, kernel.back(), bvh.back(), normals.back());
        pendingDabs = 0;
    };
    for (int i = 0; i < dabs; ++i) {
        // A stroke across the front of the sphere (pathX).
        const float x = pathX(i, dabs, radius, R);
        RayHit hit;
        const auto pick = Clock::now();
        const glm::vec3 down = turn * glm::vec3(0, 0, -1);
        const bool met = doc.bvh.raycast(m, turn * glm::vec3(x, 0.1f * R, 5.0f * R), down, hit);
        picks.push_back(msSince(pick)), pickAll += picks.back();
        if (!met) continue;
        DabParams p;
        p.center = hit.position;
        p.viewDir = down;
        p.radius = radius;
        p.strength = strength;
        p.visibleOnly = visible;
        p.strokeDelta = i ? hit.position - last : glm::vec3(0.0f);
        last = hit.position;
        p.pickNormal = hit.normal;
        p.pickDir = down;
        if (batch > 1) { // (timed per batch below)
            if (pendingDabs == 0) batchStart = Clock::now(), batchBefore = sc.timings, sc.beginBatch();
            sc.dab(m, doc.bvh, type, p, sym);
            if (++pendingDabs >= batch) closeBatch();
            continue;
        }
        const SculptTimings b = sc.timings;
        const auto t = Clock::now();
        sc.dab(m, doc.bvh, type, p, sym);
        sc.catchUpBehind(m, doc.bvh, 0.35); // (the solver's share of the exact normals, app/AsyncStroke.cpp)
        const double ms = msSince(t);
        strokeMs += ms;
        const SculptTimings& a = sc.timings;
        wall.push_back(ms), query.push_back(a.queryMs - b.queryMs), filter.push_back(a.filterMs - b.filterMs);
        plane.push_back(a.planeMs - b.planeMs), offset.push_back(a.offsetMs - b.offsetMs), apply.push_back(a.applyMs - b.applyMs);
        kernel.push_back(a.kernelMs - b.kernelMs), bvh.push_back(a.bvhMs - b.bvhMs), normals.push_back(a.normalsMs - b.normalsMs);
        verts.push_back(double(a.vertices - b.vertices));
        if (log)
            std::printf("dab %2d: %7.1f ms = kernel %6.1f (query %5.1f, filters %5.1f, plane %5.1f, offsets %5.1f, move %5.1f) + BVH %5.1f + normals %5.1f; %.2fM vertices\n", i,
                        ms, kernel.back(), query.back(), filter.back(), plane.back(), offset.back(), apply.back(), bvh.back(), normals.back(), verts.back() / 1e6);
    }
    closeBatch(); // (the last, shorter batch)
    const SculptTimings laid = sc.timings;
    t0 = Clock::now();
    sc.flushDraft(m, doc.bvh);
    const double flushMs = msSince(t0);
    t0 = Clock::now();
    UndoRecord rec = sc.endStroke();
    const double endMs = msSince(t0);
    std::printf("%s per dab, median of %zu (ms): wall %.1f = kernel %.1f (query %.1f, filters %.1f, plane %.1f, offsets %.1f, move %.1f) + BVH %.1f + normals %.1f; %.2fM vertices = %.1f ns a vertex\n",
                brush.c_str(), wall.size(), median(wall), median(kernel), median(query), median(filter), median(plane), median(offset), median(apply), median(bvh), median(normals),
                median(verts) / 1e6, median(verts) > 0.0 ? median(wall) * 1e6 / median(verts) : 0.0);
    if (warm && bi == 0) std::printf("WARM (the next lay doesn't count)\n");
    std::printf("WAY%s%s strength %.2f threads %d %s: stroke %.1f ms with its lift = dabs %.1f + picks %.3f + lift %.1f (normals %.1f, end %.1f) | find %.1f boxes %.1f "
                "filters %.1f plane %.1f offsets %.1f move %.1f normals %.1f | dabs %zu, a pick %.4f ms\n",
                half ? " HALF" : dropped ? " DROPPED" : owners ? " OWNERS" : "", slant ? " SLANT" : "", double(strength), ThreadPool::shared().threads(), brush.c_str(), strokeMs + pickAll + flushMs + endMs, strokeMs, pickAll,
                flushMs + endMs, flushMs, endMs, laid.queryMs - before.queryMs, laid.bvhMs - before.bvhMs, laid.filterMs - before.filterMs, laid.planeMs - before.planeMs, laid.offsetMs - before.offsetMs,
                laid.applyMs - before.applyMs, laid.normalsMs - before.normalsMs, wall.size(), median(picks));
    std::printf("worst dab %.1f ms; pen-up: normals %.1f ms, end of stroke %.1f ms\n", wall.empty() ? 0.0 : *std::max_element(wall.begin(), wall.end()), flushMs, endMs);
    std::printf("fingerprint: positions %016llx normals %016llx\n", static_cast<unsigned long long>(fingerprint(m.positions)),
                static_cast<unsigned long long>(fingerprint(m.normals)));
    }
    return 0;
}
