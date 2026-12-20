// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Voxel Remesh at a very coarse Resolution (4 to 32, a member ask: start a sculpt from a few big polygons): the result is a closed
// manifold with outward faces, a thin part keeps a sliver or the note says so, the triangle estimate is within 15% of what is
// made, and a high Resolution stops when Cancel is pressed (the Part is left as it was).
#include "TestHarness.h"

#include "core/Commands.h"
#include "core/Document.h"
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

// The default head (open at the neck, eye and mouth cavities): a coarse remesh is one closed, head-shaped mesh at every Resolution, never a box or
// a slab (Coarse, 16, once made flat fins; the wide closing meant for torn scans swallowed the whole head).
TEST(voxel_coarse_invariant_open_head_stays_a_head) {
    CommandRegistry reg;
    Document d;
    CHECK(reg.execute(d, "new_head", {}).ok);
    const Mesh& head = d.mesh;
    const glm::vec3 ext = head.bounds().extent();
    const double longest = double(std::max({ext.x, ext.y, ext.z}));
    auto volume = [](const Mesh& m) {
        double v = 0.0;
        for (const glm::uvec3& t : m.triangles)
            v += glm::dot(glm::dvec3(m.positions[t.x]), glm::cross(glm::dvec3(m.positions[t.y]), glm::dvec3(m.positions[t.z])));
        return v / 6.0;
    };
    const Mesh reference = voxelRemesh(head, 64);
    CHECK(reference.triangleCount() > 0);
    const double refVolume = volume(reference);
    for (int r : {4, 8, 12, 16, 20, 24, 32, 48, 64}) {
        std::string err;
        const Mesh out = voxelRemesh(head, r, &err);
        // Closed with no holes or flips; a pinch where two thin lips touch may leave a stray non-manifold edge or two (it does at 64 too).
        std::string why = out.triangleCount() == 0 ? "empty: " + err : std::string();
        if (why.empty()) {
            const MeshReport rep = checkMesh(out);
            if (rep.total() - rep.count[int(MeshIssue::NonManifold)] != 0 || rep.count[int(MeshIssue::NonManifold)] > 4) why = rep.summary();
        }
        const glm::vec3 oe = out.bounds().extent();
        const double ratio = volume(out) / refVolume;
        const double cell = longest / r;
        std::printf("  open head at %d: %zu triangles, volume x%.2f of the 64 remesh, extent %.3f %.3f %.3f (source %.3f %.3f %.3f) %s\n", r,
                    out.triangleCount(), ratio, oe.x, oe.y, oe.z, ext.x, ext.y, ext.z, why.c_str());
        CHECK(why.empty());
        // Head shaped: each side of the box within a voxel and a half (the cap and the smoothing) of the source's, the volume near the fine one's.
        for (int k = 0; k < 3 && r >= 8; ++k) CHECK(std::abs(double(oe[k]) - double(ext[k])) < 1.5 * cell + 0.05 * double(ext[k]));
        CHECK(r < 8 || (ratio > 0.6 && ratio < 1.5));
        if (r >= 12 && out.triangleCount() > 0) { // the estimate under the slider (Coarse said 1366 for the 3850 it made)
            const double est = double(estimateVoxelRemesh(head, r).triangles) / double(out.triangleCount());
            std::printf("    estimate x%.2f of what was made\n", est);
            CHECK(est > 0.85 && est < 1.15);
        }
        CHECK(out.triangleCount() < size_t(6) * size_t(r) * size_t(r) * 3 + 200); // (about 3 triangles per cell of surface: never a slab of fins)
    }
}
