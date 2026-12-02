// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Voxel Remesh of a torn scan (a member's imported head: 1250 holes, 4500 non-manifold edges, loose flaps): the cracks are
// wider than the one cell the wall closing seals and no cap closes them (their rims run along non-manifold edges), so the
// flood fill poured in and only a pocket of the inside stayed solid (a face, not the whole head), or the remesh refused.
// The repro is our own: a UV sphere with clusters of triangles torn out and two fins on every second rim edge.
#include "TestHarness.h"

#include "core/Mesh.h"
#include "core/MeshCheck.h"
#include "core/Voxel.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <map>
#include <string>
#include <utility>
#include <vector>

using namespace sf;

#define CHECK_MSG(cond, msg)                                                       \
    do {                                                                           \
        const bool ok_ = (cond);                                                   \
        CHECK(ok_);                                                                \
        if (!ok_) std::printf("    %s\n", std::string(msg).c_str());             \
    } while (0)

namespace {

constexpr float kRadius = 0.25f;

// A UV sphere (outward triangles) with `holes` clusters of triangles removed (every triangle whose centre lies within
// `reach` of a cluster centre; the centres are spread by a fixed golden-angle walk, no randomness) and two fins on every
// second open edge, which makes those edges non-manifold: the rim of a hole stops being a loop a cap can follow.
Mesh tornSphere(int holes, float reach) {
    constexpr int nu = 120, nv = 60;
    Mesh m;
    m.positions.push_back({0, 0, kRadius});
    for (int j = 1; j < nv; ++j) {
        const float th = 3.14159265f * float(j) / float(nv);
        for (int i = 0; i < nu; ++i) {
            const float ph = 6.2831853f * float(i) / float(nu);
            m.positions.push_back(kRadius * glm::vec3(std::sin(th) * std::cos(ph), std::sin(th) * std::sin(ph), std::cos(th)));
        }
    }
    m.positions.push_back({0, 0, -kRadius});
    auto vid = [&](int j, int i) { return uint32_t(1 + (j - 1) * nu + ((i % nu) + nu) % nu); };
    std::vector<glm::uvec3> all;
    for (int i = 0; i < nu; ++i) all.push_back({0, vid(1, i), vid(1, i + 1)});
    for (int j = 1; j < nv - 1; ++j)
        for (int i = 0; i < nu; ++i) {
            const uint32_t a = vid(j, i), b = vid(j, i + 1), c = vid(j + 1, i + 1), d = vid(j + 1, i);
            all.push_back({a, d, b});
            all.push_back({b, d, c});
        }
    const uint32_t last = uint32_t(m.positions.size() - 1);
    for (int i = 0; i < nu; ++i) all.push_back({last, vid(nv - 1, i + 1), vid(nv - 1, i)});

    std::vector<glm::vec3> centres;
    for (int k = 0; k < holes; ++k) {
        const float z = 1.0f - 2.0f * (float(k) + 0.5f) / float(holes), ph = 2.39996323f * float(k);
        const float s = std::sqrt(1.0f - z * z);
        centres.push_back(kRadius * glm::vec3(s * std::cos(ph), s * std::sin(ph), z));
    }
    for (const glm::uvec3& t : all) {
        const glm::vec3 c = (m.positions[t.x] + m.positions[t.y] + m.positions[t.z]) / 3.0f;
        bool torn = false;
        for (const glm::vec3& h : centres) torn = torn || glm::distance(c, h) < reach;
        if (!torn) m.triangles.push_back(t);
    }
    std::map<std::pair<uint32_t, uint32_t>, int> edges;
    for (const glm::uvec3& t : m.triangles)
        for (int k = 0; k < 3; ++k) ++edges[{std::min(t[k], t[(k + 1) % 3]), std::max(t[k], t[(k + 1) % 3])}];
    int n = 0;
    for (const auto& [e, count] : edges) {
        if (count != 1 || (n++ & 1)) continue;
        const glm::vec3 mid = 0.5f * (m.positions[e.first] + m.positions[e.second]);
        const float len = glm::length(mid);
        for (int k = 0; k < 2; ++k) {
            const uint32_t apex = uint32_t(m.positions.size());
            m.positions.push_back(mid / len * (len + (k ? 0.02f : 0.012f)));
            m.triangles.push_back(k ? glm::uvec3(e.second, e.first, apex) : glm::uvec3(e.first, e.second, apex));
        }
    }
    m.rebuildTopology();
    return m;
}

double signedVolume(const Mesh& m) {
    double v = 0.0;
    for (const glm::uvec3& t : m.triangles)
        v += glm::dot(glm::dvec3(m.positions[t.x]), glm::cross(glm::dvec3(m.positions[t.y]), glm::dvec3(m.positions[t.z])));
    return v / 6.0;
}

} // namespace

// The remesh of a torn sphere is the whole sphere (its volume, its extent), not a pocket of it and not a refusal.
TEST(voxel_remesh_invariant_torn_scan_comes_out_whole) {
    const double sphere = 4.0 / 3.0 * 3.14159265 * kRadius * kRadius * kRadius;
    const std::pair<int, float> tears[] = {{30, 0.012f}, {60, 0.008f}};
    for (const auto& [holes, reach] : tears) {
        const Mesh torn = tornSphere(holes, reach);
        CHECK(hasOpenBoundary(torn));
        for (int resolution : {100, 140, -100}) { // (negative: the brick grid, as above Resolution 512)
            if (resolution < 0) setVoxelSparseAbove(50);
            const std::string what = std::to_string(holes) + " tears, res " + std::to_string(resolution) + ": ";
            std::string error;
            const Mesh out = voxelRemesh(torn, std::abs(resolution), &error);
            setVoxelSparseAbove(kVoxelDenseMax);
            CHECK_MSG(out.triangleCount() > 0, what + "no surface: " + error);
            if (!out.triangleCount()) continue;
            CHECK_MSG(!hasOpenBoundary(out), what + "the remesh has open edges");
            const double ratio = signedVolume(out) / sphere;
            CHECK_MSG(ratio > 0.9 && ratio < 1.25, what + "volume " + std::to_string(ratio) + " of the sphere's");
            const AABB box = out.bounds();
            CHECK_MSG(box.min.x < -0.9f * kRadius && box.max.x > 0.9f * kRadius && box.min.z < -0.9f * kRadius && box.max.z > 0.9f * kRadius,
                      what + "the surface does not span the sphere");
        }
    }
}
