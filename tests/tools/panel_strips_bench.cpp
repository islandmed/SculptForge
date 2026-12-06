// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// sf_panel_strips_bench: Make panel (core/PanelStrips.h) on a bumpy quad sphere of --tris triangles with a face group cap of
// --cap triangles (a hard-surface plate), timed the way the app runs it.
//   sf_panel_strips_bench [--tris N] [--cap N] [--runs R]
// Rows (median of --runs): region (panelRegion, once per selection), patch (panelRegionMesh: the region cut out, once per
// selection or Part edit), then per slider change the panel on the patch with: depth (gap + depth), bevel (gap + depth + bevel,
// 3 segments), the live preview's cost of dragging Depth; step (panelInPlace: Make panel on the whole Part, once), solid (panelSolid:
// As new Part), and the result: triangles added, watertight (no open edge), peak RSS. Run one size per process.
#include "core/MeshCheck.h"
#include "core/PanelStrips.h"
#include "core/Primitives.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <vector>

#if defined(__unix__) || defined(__APPLE__)
#include <sys/resource.h>
#endif

using namespace sf;

namespace {

using Clock = std::chrono::steady_clock;
double msSince(Clock::time_point a) { return std::chrono::duration<double, std::milli>(Clock::now() - a).count(); }

double peakRssMb() {
#if defined(__unix__) || defined(__APPLE__)
    rusage ru{};
    if (getrusage(RUSAGE_SELF, &ru) == 0) {
#if defined(__APPLE__)
        return double(ru.ru_maxrss) / (1024.0 * 1024.0);
#else
        return double(ru.ru_maxrss) / 1024.0;
#endif
    }
#endif
    return 0.0;
}

double median(std::vector<double> v) {
    std::sort(v.begin(), v.end());
    return v.empty() ? 0.0 : v[v.size() / 2];
}

Mesh bumpySphere(size_t tris) {
    const int r = std::max(2, int(std::lround(std::sqrt(double(tris) / 12.0))));
    Mesh m = makeQuadSphere(r, 2.0f);
    for (glm::vec3& p : m.positions) {
        const glm::vec3 n = glm::normalize(p);
        const float d = 0.03f * std::sin(7.0f * n.x) * std::sin(5.0f * n.y) + 0.008f * std::sin(23.0f * n.z + 3.0f * n.x);
        p = n * (1.0f + d);
    }
    return m;
}

} // namespace

int main(int argc, char** argv) {
    size_t tris = 1000000, cap = 20000;
    int runs = 5;
    for (int i = 1; i + 1 < argc; ++i) {
        if (!std::strcmp(argv[i], "--tris")) tris = size_t(std::atof(argv[++i]));
        else if (!std::strcmp(argv[i], "--cap")) cap = size_t(std::atof(argv[++i]));
        else if (!std::strcmp(argv[i], "--runs")) runs = std::max(1, std::atoi(argv[++i]));
    }
    Mesh m = bumpySphere(tris);
    m.facegroups.assign(m.triangleCount(), 0u);
    // The plate: the triangles nearest +Y, `cap` of them.
    std::vector<std::pair<float, uint32_t>> order(m.triangleCount());
    for (uint32_t t = 0; t < m.triangleCount(); ++t) {
        const glm::uvec3& c = m.triangles[t];
        order[t] = {-(m.positions[c.x].y + m.positions[c.y].y + m.positions[c.z].y), t};
    }
    std::partial_sort(order.begin(), order.begin() + std::ptrdiff_t(std::min(cap, order.size())), order.end());
    for (size_t k = 0; k < std::min(cap, order.size()); ++k) m.facegroups[order[k].second] = 1;
    m.rebuildTopology();
    m.recomputeAllNormals();
    std::printf("Part: %zu triangles, plate group of %zu\n", m.triangleCount(), std::min(cap, order.size()));

    std::vector<double> tRegion, tPatch, tDepth, tBevel, tStep, tSolid;
    std::vector<uint32_t> region;
    Mesh patch;
    for (int r = 0; r < runs; ++r) {
        auto t0 = Clock::now();
        region = panelRegion(m, PanelSource::FaceGroup, 1);
        tRegion.push_back(msSince(t0));
        t0 = Clock::now();
        patch = panelRegionMesh(m, region);
        tPatch.push_back(msSince(t0));
    }
    const float side = 2.0f;
    PanelPatchCache cacheA, cacheB; // (the live drag: a change of Depth only moves the panel's vertices)
    for (int r = 0; r < runs * 4; ++r) {
        PanelOptions o;
        o.gap = 0.01f * side;
        o.depth = (0.01f + 0.002f * float(r)) * side;
        auto t0 = Clock::now();
        const PanelResult a = panelPatch(patch, o, &cacheA);
        tDepth.push_back(msSince(t0));
        o.bevel = 0.004f * side;
        o.bevelSegments = 3;
        t0 = Clock::now();
        const PanelResult b = panelPatch(patch, o, &cacheB);
        tBevel.push_back(msSince(t0));
        if (!a.ok || !b.ok) {
            std::printf("patch failed: %s %s\n", a.error.c_str(), b.error.c_str());
            return 1;
        }
    }
    PanelOptions o;
    o.gap = 0.01f * side;
    o.depth = 0.02f * side;
    o.bevel = 0.004f * side;
    o.bevelSegments = 2;
    PanelResult step;
    for (int r = 0; r < std::max(1, runs / 2); ++r) {
        auto t0 = Clock::now();
        step = panelInPlace(m, region, o);
        tStep.push_back(msSince(t0));
        t0 = Clock::now();
        const PanelResult solid = panelSolid(m, region, o);
        tSolid.push_back(msSince(t0));
        if (!step.ok || !solid.ok) {
            std::printf("step failed: %s %s\n", step.error.c_str(), solid.error.c_str());
            return 1;
        }
    }
    {
        // Which stage leaves a hole (a messy region: staircase border of a quad mesh): groove, groove + depth, + bevel.
        const float gaps[] = {0.0f, o.gap, o.gap, o.gap}, depths[] = {0.0f, 0.0f, o.depth, o.depth}, bevels[] = {0.0f, 0.0f, 0.0f, o.bevel};
        const char* names[] = {"flush(no gap,no depth)", "groove", "groove+depth", "groove+depth+bevel"};
        for (int k = 0; k < 4; ++k) {
            PanelOptions q = o;
            q.gap = gaps[k], q.depth = depths[k], q.bevel = bevels[k];
            if (k == 0) q.depth = 0.01f;
            const PanelResult w = panelInPlace(m, region, q);
            const MeshReport rr = w.ok ? checkMesh(w.mesh) : MeshReport{};
            std::printf("  stage %-22s ok %d holes %zu nonmanifold %zu flipped %zu zero-area %zu %s\n", names[k], int(w.ok),
                        rr.count[int(MeshIssue::Holes)], rr.count[int(MeshIssue::NonManifold)], rr.count[int(MeshIssue::Flipped)],
                        rr.count[int(MeshIssue::ZeroArea)], w.error.c_str());
        }
    }
    for (float bw : {0.0005f, 0.001f, 0.002f, 0.004f, 0.008f})
        for (int seg : {1, 2}) {
            PanelOptions q = o;
            q.bevel = bw * side;
            q.bevelSegments = seg;
            const PanelResult w = panelInPlace(m, region, q);
            const MeshReport rr = checkMesh(w.mesh);
            std::printf("  bevel %.4f seg %d: used %.5f holes %zu zero-area %zu flipped %zu degenerate %zu faces %zu\n", bw, seg, w.bevelUsed, rr.count[int(MeshIssue::Holes)], rr.count[int(MeshIssue::ZeroArea)], rr.count[int(MeshIssue::Flipped)], rr.count[int(MeshIssue::Degenerate)], w.bevelFaces);
        }
    {   // the shortest edges of the wall's top (cap border): what holds a bevel back
        PanelOptions q = o;
        q.bevel = 0.0f;
        const PanelResult w = panelInPlace(m, region, q);
        std::vector<float> len;
        std::map<uint64_t, int> uses;
        for (const glm::uvec3& t : w.mesh.triangles)
            for (int k = 0; k < 3; ++k) ++uses[(uint64_t(std::min(t[k], t[(k + 1) % 3])) << 32) | std::max(t[k], t[(k + 1) % 3])];
        for (const auto& [e, n] : uses) {
            const float l = glm::length(w.mesh.positions[uint32_t(e >> 32)] - w.mesh.positions[uint32_t(e & 0xffffffffu)]);
            if (glm::length(w.mesh.positions[uint32_t(e >> 32)]) > 1.0f + 0.015f && l > 1e-9f) len.push_back(l);
        }
        std::sort(len.begin(), len.end());
        std::printf("  edges high on the panel: %zu, shortest %.5f, 1%% %.5f, median %.5f\n", len.size(), len.empty() ? 0.0f : len[0],
                    len.empty() ? 0.0f : len[len.size() / 100], len.empty() ? 0.0f : len[len.size() / 2]);
    }
    const MeshReport rep = checkMesh(step.mesh);
    std::printf("region %.2f ms, patch cut %.2f ms (%zu triangles)\n", median(tRegion), median(tPatch), patch.triangleCount());
    std::printf("per slider change: depth %.2f ms, depth+bevel %.2f ms (preview; the drag's per-frame cost)\n", median(tDepth), median(tBevel));
    std::printf("Make panel in place %.1f ms, as new Part %.1f ms\n", median(tStep), median(tSolid));
    std::printf("result: +%zu triangles, holes %zu, non-manifold %zu, peak RSS %.0f MB\n", step.panelFaces,
                rep.count[int(MeshIssue::Holes)], rep.count[int(MeshIssue::NonManifold)], peakRssMb());
    return 0;
}
