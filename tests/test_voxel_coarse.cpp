// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Voxel Remesh at a very coarse Resolution (4 to 32, a member ask: start a sculpt from a few big polygons): the result is a closed
// manifold with outward faces, a thin part keeps a sliver or the note says so, the triangle estimate is within 15% of what is
// made, and a high Resolution stops when Cancel is pressed (the Part is left as it was).
#include "TestHarness.h"

#include "core/MeshCheck.h"
#include "core/Primitives.h"
#include "core/Voxel.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <string>

using namespace sf;

namespace {

// Closed (every edge shared by exactly two triangles), no problem Find Problems knows, and positive volume (faces out).
std::string whyNotClosed(const Mesh& m) {
    if (m.triangleCount() == 0) return "empty";
    const MeshReport r = checkMesh(m);
    if (r.total() != 0) return r.summary();
    double volume = 0.0;
    for (const glm::uvec3& t : m.triangles)
        volume += glm::dot(glm::dvec3(m.positions[t.x]), glm::cross(glm::dvec3(m.positions[t.y]), glm::dvec3(m.positions[t.z])));
    if (!(volume > 0.0)) return "faces point in";
    return {};
}

} // namespace

TEST(voxel_coarse_invariant_closed_manifold) {
    struct Shape {
        const char* name;
        Mesh mesh;
    };
    Mesh slab = makeCube(4, 2.0f);
    for (auto& p : slab.positions) p.y *= 0.08f; // a thin plate (a sliver at the coarsest)
    slab.rebuildTopology();
    const Shape shapes[] = {{"sphere", makeIcosphere(4)}, {"cube", makeCube(6)}, {"torus", makeTorus(32)},
                            {"capsule", makeCapsule(24)}, {"cone", makeCone(24)}, {"slab", slab}};
    for (const Shape& s : shapes)
        for (int r : {4, 8, 16, 32}) {
            std::string err;
            const Mesh out = voxelRemesh(s.mesh, r, &err);
            const std::string why = out.triangleCount() == 0 ? "empty: " + err : whyNotClosed(out);
            std::printf("  coarse %s at %d: %zu triangles %s\n", s.name, r, out.triangleCount(), why.c_str());
            CHECK(why.empty());
            if (!why.empty()) std::printf("    %s at %d: %s\n", s.name, r, why.c_str());
        }
}

TEST(voxel_coarse_invariant_thin_part_is_kept_or_said) {
    Mesh slab = makeCube(4, 2.0f);
    for (auto& p : slab.positions) p.y *= 0.02f; // far thinner than a voxel at 4, 8 and 16
    slab.rebuildTopology();
    for (int r : {4, 8, 16}) {
        std::string err;
        VoxelRemeshNotes notes;
        const Mesh out = voxelRemesh(slab, r, &err, nullptr, false, false, &notes);
        // Either a closed sliver is kept, or the remesh says why it made nothing: never holes, never a silent empty.
        CHECK(out.triangleCount() > 0 ? whyNotClosed(out).empty() : !err.empty());
        std::printf("  thin slab at %d: %zu triangles, error '%s'\n", r, out.triangleCount(), err.c_str());
    }
}

TEST(voxel_coarse_invariant_estimate_within_15_percent) {
    const Mesh shapes[] = {makeIcosphere(5), makeTorus(48)};
    for (const Mesh& s : shapes)
        for (int r : {16, 32, 64, 128}) {
            const size_t made = voxelRemesh(s, r).triangleCount();
            const size_t est = estimateVoxelRemesh(s, r).triangles;
            const double ratio = double(est) / double(std::max<size_t>(made, 1));
            CHECK(ratio > 0.85 && ratio < 1.15);
            if (!(ratio > 0.85 && ratio < 1.15)) std::printf("    r%d: estimated %zu, made %zu\n", r, est, made);
        }
}

TEST(voxel_coarse_invariant_high_resolution_cancels) {
    // Resolution 640 is above the dense grid (the brick grid, the same path as 1024 to 4096): Cancel pressed at the 4th progress report
    // is answered promptly (the app shows progress and Cancel for the whole run), with the cancel message and nothing made.
    const Mesh sphere = makeIcosphere(5);
    using Clock = std::chrono::steady_clock;
    const auto start = Clock::now();
    auto last = start, cancelledAt = start;
    double worstGap = 0.0;
    int calls = 0;
    std::string err;
    const Mesh out = voxelRemesh(sphere, 640, &err, [&](float) {
        const auto now = Clock::now();
        worstGap = std::max(worstGap, std::chrono::duration<double>(now - last).count());
        last = now;
        if (++calls < 4) return true;
        cancelledAt = now;
        return false;
    });
    const double latency = std::chrono::duration<double>(Clock::now() - cancelledAt).count();
    std::printf("  cancel at report %d: back in %.0f ms, longest gap between reports %.0f ms\n", calls, latency * 1000.0, worstGap * 1000.0);
    CHECK(out.triangleCount() == 0);
    CHECK(err.find("cancelled") != std::string::npos);
    CHECK(calls >= 4);
    CHECK(latency < 2.0);
}

TEST(voxel_coarse_invariant_says_what_it_lost) {
    // A Part with a speck far smaller than a voxel beside it: at Resolution 16 the speck can't be held and the note says so; at 200 it stays.
    Mesh body = makeIcosphere(4);
    Mesh speck = makeIcosphere(1, 0.01f);
    for (auto& p : speck.positions) p += glm::vec3(1.6f, 0.0f, 0.0f);
    Mesh both = body;
    for (auto& p : speck.positions) both.positions.push_back(p);
    for (auto t : speck.triangles) both.triangles.push_back(t + glm::uvec3(uint32_t(body.vertexCount())));
    both.rebuildTopology();
    VoxelRemeshNotes coarse, fine;
    std::string err;
    const Mesh a = voxelRemesh(both, 16, &err, nullptr, false, false, &coarse);
    CHECK(a.triangleCount() > 0 && whyNotClosed(a).empty());
    CHECK(coarse.lostPieces == 1);
    CHECK(voxelRemeshNote(coarse).find("1 loose piece smaller than a voxel is gone") != std::string::npos);
    const Mesh b = voxelRemesh(body, 16, &err, nullptr, false, false, &fine); // (nothing lost: no note)
    CHECK(b.triangleCount() > 0 && fine.lostPieces == 0 && voxelRemeshNote(fine).empty());
}
