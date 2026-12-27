// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// A thin closed sheet: a stroke laid from the picture on its near wall goes the way it was asked to. The pen touches what faces it: the far
// wall, a hair behind, must not take the side away from the dab's plane.
#include "TestHarness.h"

#include "core/BVH.h"
#include "core/ScreenSculpt.h"
#include "core/Sculpt.h"

#include <glm/gtc/matrix_transform.hpp>

#include <cmath>
#include <cstdio>
#include <functional>

using namespace sf;

namespace {

constexpr int kSize = 512;
constexpr float kRadius = 0.2f;
constexpr uint32_t kRow = 201; // points across each wall, 0.005 apart

std::vector<float> depthOf(const Mesh& m, const ScreenSculpt::View& v) { // every triangle, by hand
    std::vector<float> depth(size_t(kSize) * kSize, 1.0f);
    const glm::mat4 vp = v.proj * v.view;
    for (const glm::uvec3& t : m.triangles) {
        glm::vec3 q[3];
        for (int k = 0; k < 3; ++k) {
            const glm::vec4 c = vp * glm::vec4(m.positions[t[k]], 1.0f);
            q[k] = glm::vec3((c.x / c.w * 0.5f + 0.5f) * kSize, (c.y / c.w * 0.5f + 0.5f) * kSize, c.z / c.w * 0.5f + 0.5f);
        }
        const float area = (q[1].x - q[0].x) * (q[2].y - q[0].y) - (q[1].y - q[0].y) * (q[2].x - q[0].x);
        if (std::abs(area) < 1e-9f) continue;
        const int x0 = std::max(0, int(std::floor(std::min({q[0].x, q[1].x, q[2].x})))), x1 = std::min(kSize - 1, int(std::max({q[0].x, q[1].x, q[2].x})));
        const int y0 = std::max(0, int(std::floor(std::min({q[0].y, q[1].y, q[2].y})))), y1 = std::min(kSize - 1, int(std::max({q[0].y, q[1].y, q[2].y})));
        for (int y = y0; y <= y1; ++y)
            for (int x = x0; x <= x1; ++x) {
                const float px = float(x) + 0.5f, py = float(y) + 0.5f;
                const float u = ((q[1].x - px) * (q[2].y - py) - (q[1].y - py) * (q[2].x - px)) / area, w = ((q[2].x - px) * (q[0].y - py) - (q[2].y - py) * (q[0].x - px)) / area;
                if (u < 0.0f || w < 0.0f || u + w > 1.0f) continue;
                float& d = depth[size_t(y) * kSize + size_t(x)];
                d = std::min(d, u * q[0].z + w * q[1].z + (1.0f - u - w) * q[2].z);
            }
    }
    return depth;
}

// Two walls 1 x 1 facing +z and -z, `thick` apart, closed round the rim.
Mesh sheet(float thick) {
    Mesh m;
    constexpr uint32_t n = kRow * kRow;
    for (const float z : {0.0f, -thick})
        for (uint32_t j = 0; j < kRow; ++j)
            for (uint32_t i = 0; i < kRow; ++i) m.positions.push_back({float(i) / (kRow - 1) - 0.5f, float(j) / (kRow - 1) - 0.5f, z});
    for (uint32_t j = 0; j + 1 < kRow; ++j)
        for (uint32_t i = 0; i + 1 < kRow; ++i) {
            const uint32_t q = j * kRow + i;
            m.triangles.push_back({q, q + 1, q + 1 + kRow}), m.triangles.push_back({q, q + 1 + kRow, q + kRow});
            m.triangles.push_back({q + n, q + n + 1 + kRow, q + n + 1}), m.triangles.push_back({q + n, q + n + kRow, q + n + 1 + kRow});
        }
    std::vector<uint32_t> ring; // the rim, once around
    for (uint32_t i = 0; i < kRow; ++i) ring.push_back(i);
    for (uint32_t j = 2; j <= kRow; ++j) ring.push_back(j * kRow - 1);
    for (uint32_t i = kRow - 1; i-- > 0;) ring.push_back((kRow - 1) * kRow + i);
    for (uint32_t j = kRow - 2; j > 0; --j) ring.push_back(j * kRow);
    for (size_t k = 0; k < ring.size(); ++k) {
        const uint32_t p = ring[k], q = ring[(k + 1) % ring.size()];
        m.triangles.push_back({p, p + n, q + n}), m.triangles.push_back({p, q + n, q});
    }
    m.rebuildTopology();
    m.recomputeAllNormals();
    return m;
}

// Of one wall's points the move along `n` that is largest either way: {toward the eye, away}.
glm::vec2 heights(const Mesh& was, const Mesh& now, size_t from, size_t to, const glm::vec3& n) {
    glm::vec2 out(0.0f);
    for (size_t i = from; i < to; ++i) {
        const float d = glm::dot(now.positions[i] - was.positions[i], n);
        out.x = std::max(out.x, d), out.y = std::min(out.y, d);
    }
    return out;
}

Mesh wall() { // one open wall, facing -z
    Mesh m;
    for (uint32_t j = 0; j < kRow; ++j)
        for (uint32_t i = 0; i < kRow; ++i) m.positions.push_back({float(i) / (kRow - 1) - 0.5f, float(j) / (kRow - 1) - 0.5f, 0.0f});
    for (uint32_t j = 0; j + 1 < kRow; ++j)
        for (uint32_t i = 0; i + 1 < kRow; ++i) {
            const uint32_t q = j * kRow + i;
            m.triangles.push_back({q, q + 1 + kRow, q + 1}), m.triangles.push_back({q, q + kRow, q + 1 + kRow});
        }
    m.rebuildTopology();
    m.recomputeAllNormals();
    return m;
}

struct Case {
    float thick = 0.02f; // of the radius; 0: the open wall, seen from behind
    bool carve = false, rim = false;
    int strokes = 1;
    size_t each = 0;     // of so many points one goes along (the app's way with many: about 1,500 under the brush); 0: no ground()
    float facing = 1.0f; // of the near wall toward the eye (small: a steep flank)
};

void run(const Case& c) {
    // Turned about x, so that the near wall's normal keeps only `facing` of the way to the eye.
    const float turn = std::acos(c.facing);
    const glm::mat3 by = glm::mat3_cast(glm::angleAxis(turn, glm::vec3(1.0f, 0.0f, 0.0f)));
    Mesh start = c.thick > 0.0f ? sheet(c.thick * kRadius) : wall();
    for (glm::vec3& p : start.positions) p = by * p;
    start.recomputeAllNormals();
    const glm::vec3 n = by * glm::vec3(0.0f, 0.0f, 1.0f), eye(0.0f, 0.0f, 3.0f);
    ScreenSculpt::View v;
    v.view = glm::lookAt(eye, glm::vec3(0.0f), glm::vec3(0.0f, 1.0f, 0.0f));
    v.proj = glm::perspective(0.5f, 1.0f, 0.1f, 10.0f);
    v.width = v.height = kSize;
    const float r = kRadius * (v.proj[1][1] * 0.5f * kSize) / 3.0f;
    const auto along = [&](float t) { return by * (c.rim ? glm::vec3(0.46f, t, 0.0f) : glm::vec3(t, 0.0f, 0.0f)); };

    Mesh today = start, ours = start;
    BVH tree;
    tree.build(today);
    Sculptor sc;
    for (int stroke = 0; stroke < c.strokes; ++stroke) {
        CHECK(sc.beginStroke(today, "Sculpt"));
        for (float t = -0.06f; t <= 0.06f; t += kRadius * 0.15f) {
            DabParams p;
            p.center = along(t), p.viewDir = {0.0f, 0.0f, -1.0f}, p.eye = eye, p.radius = kRadius, p.strength = 0.5f, p.invert = c.carve;
            sc.dab(today, tree, BrushType::Standard, p, Symmetry{false, false, false});
        }
        sc.endStroke();

        ScreenSculpt pic;
        ScreenSculpt::Scratch scratch;
        CHECK(pic.begin(v, depthOf(ours, v)));
        if (c.each) pic.ground(ours, c.each);
        for (float t = -0.06f; t <= 0.06f; t += kRadius * 0.15f) {
            const glm::vec4 q = v.proj * v.view * glm::vec4(along(t), 1.0f);
            const glm::vec2 at = (glm::vec2(q) / q.w * 0.5f + 0.5f) * float(kSize);
            ScreenSculpt::Dab d;
            d.x = at.x, d.y = at.y, d.radius = r, d.strength = 0.5f, d.invert = c.carve;
            pic.dab(d);
        }
        std::vector<uint32_t> points;
        std::vector<glm::vec3> moves;
        pic.lay(ours, scratch, points, moves);
        for (size_t k = 0; k < points.size(); ++k) ours.positions[points[k]] += moves[k];
        ours.recomputeAllNormals();
    }

    const size_t front = size_t(kRow) * kRow, end = start.positions.size();
    const glm::vec2 was = heights(start, today, 0, front, n), now = heights(start, ours, 0, front, n);
    const glm::vec2 wasFar = heights(start, today, front, end, n), nowFar = heights(start, ours, front, end, n);
    // Held to: one stroke goes the way asked, and a raised one in the middle stands as high as today's. Printed, not held: the edge (today pushes it
    // outward in its own plane, the rim's normals win), ten strokes and carving (today's brush turns round half way there), the far wall.
    const float way = c.carve ? -now.y : now.x, against = c.carve ? now.x : -now.y;
    std::printf("  %.2f r facing %.2f %-6s %-6s %2d strokes each %zu | near: today +%.4f %.4f, laid +%.4f %.4f | far: today +%.4f %.4f, laid +%.4f %.4f\n", double(c.thick),
                double(c.facing), c.carve ? "carved" : "raised", c.rim ? "rim" : "middle", c.strokes, c.each, double(was.x), double(was.y), double(now.x), double(now.y),
                double(wasFar.x), double(wasFar.y), double(nowFar.x), double(nowFar.y));
    if (c.strokes > 1) return;
    if (c.thick == 0.0f) { // one wall from behind goes away from the eye when raised: today's way and height, whichever that is
        const float height = std::max(was.x, -was.y);
        CHECK(height > 0.005f);
        CHECK(glm::length(now - was) < 0.08f * height);
        return;
    }
    CHECK(way > 0.005f);
    CHECK(way > 4.0f * against);
    if (c.carve || c.rim || c.facing != 1.0f) return;
    float height = was.x;
    if (c.thick < 0.1f) { // today's brush tosses on so thin a sheet: its height on one of 0.3 r is the measure
        Mesh body = sheet(0.3f * kRadius);
        const Mesh before = body;
        BVH bodyTree;
        bodyTree.build(body);
        Sculptor other;
        CHECK(other.beginStroke(body, "Sculpt"));
        for (float t = -0.06f; t <= 0.06f; t += kRadius * 0.15f) {
            DabParams p;
            p.center = along(t), p.viewDir = {0.0f, 0.0f, -1.0f}, p.eye = eye, p.radius = kRadius, p.strength = 0.5f;
            other.dab(body, bodyTree, BrushType::Standard, p, Symmetry{false, false, false});
        }
        other.endStroke();
        height = heights(before, body, 0, front, n).x;
        std::printf("    today's height on the 0.3 r sheet: %.4f\n", double(height));
    }
    CHECK(std::abs(now.x - height) < 0.08f * height);
}

void thickness(float thick) {
    for (const bool carve : {false, true})
        for (const bool rim : {false, true})
            for (const int strokes : {1, 10})
                for (const size_t each : {size_t(0), size_t(8)}) run({thick, carve, rim, strokes, each, 1.0f});
}

} // namespace

TEST(screen_sculpt_thin_sheet_of_2_hundredths_of_the_radius) { thickness(0.02f); }
TEST(screen_sculpt_thin_sheet_of_a_tenth_of_the_radius) { thickness(0.1f); }
TEST(screen_sculpt_thin_sheet_of_19_hundredths_of_the_radius) { thickness(0.19f); }
TEST(screen_sculpt_thin_sheet_of_3_tenths_of_the_radius) { thickness(0.3f); }
TEST(screen_sculpt_open_wall_seen_from_behind) {
    for (const bool carve : {false, true})
        for (const size_t each : {size_t(0), size_t(8)}) run({0.0f, carve, false, 1, each, 1.0f});
}
// Every point under the pen grazes the eye: the far wall must still be told from the near one.
TEST(screen_sculpt_thin_sheet_on_a_steep_flank) {
    for (const bool carve : {false, true})
        for (const size_t each : {size_t(0), size_t(8)}) run({0.02f, carve, false, 1, each, 0.12f});
}
