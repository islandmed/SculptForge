// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// A stroke on the picture (core/ScreenSculpt.h) on a Part with subdivision levels: laid on the current level exactly as
// on a plain mesh, undone exactly, and the other levels follow as after any stroke.
#include "TestHarness.h"

#include "core/Document.h"
#include "core/Sculpt.h"
#include "core/Multires.h"
#include "core/Primitives.h"
#include "core/ScreenSculpt.h"

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

using namespace sf;

namespace {

constexpr int kSize = 512;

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

// A plane with three levels, the top one current.
struct Levels {
    Document d;
    glm::vec3 n{0.0f};
    ScreenSculpt::View v;
    Levels() {
        d.mesh = makePlane(60, 2.0f);
        d.bvh.build(d.mesh);
        std::string err;
        CHECK(subdivDivide(d.mesh, true, err, &d.bvh));
        CHECK(subdivDivide(d.mesh, true, err, &d.bvh));
        n = d.mesh.normals[d.mesh.vertexCount() / 2];
        const glm::vec3 up = std::abs(n.y) > 0.9f ? glm::vec3(1, 0, 0) : glm::vec3(0, 1, 0);
        v.view = glm::lookAt(n * 3.0f, glm::vec3(0.0f), up);
        v.proj = glm::perspective(0.5f, 1.0f, 0.1f, 10.0f);
        v.width = v.height = kSize;
    }
    void level(int k) {
        std::string err;
        CHECK(subdivSetLevel(d.mesh, k, err, &d.bvh));
        CHECK(subdivCurrentLevel(d.mesh) == k);
    }
};

// One stroke across the middle of the view, worked out on the picture of `m`.
void stroke(const Mesh& m, const ScreenSculpt::View& v, std::vector<uint32_t>& points, std::vector<glm::vec3>& moves) {
    ScreenSculpt pic;
    CHECK(pic.begin(v, depthOf(m, v)));
    for (float x = 0.4f * kSize; x <= 0.6f * kSize; x += 2.0f) {
        ScreenSculpt::Dab d;
        d.x = x, d.y = 0.5f * kSize, d.radius = 40.0f, d.strength = 0.5f, d.share = 0.2f;
        pic.dab(d);
    }
    ScreenSculpt::Scratch scratch;
    pic.lay(m, scratch, points, moves);
    CHECK(pic.beyond() == 0);
    CHECK(!points.empty());
}

void lay(Levels& s) { // as App::screenFirstStart and screenFirstLay do
    std::vector<uint32_t> points;
    std::vector<glm::vec3> moves;
    stroke(s.d.mesh, s.v, points, moves);
    CHECK(s.d.sculptor.beginStroke(s.d.mesh, "Sculpt"));
    s.d.sculptor.moveVertices(s.d.mesh, s.d.bvh, points, moves);
    s.d.undo.push(s.d.sculptor.endStroke());
}

float rise(const std::vector<glm::vec3>& was, const std::vector<glm::vec3>& is, const glm::vec3& n) {
    float most = 0.0f;
    for (size_t i = 0; i < was.size() && i < is.size(); ++i) most = std::max(most, glm::dot(is[i] - was[i], n));
    return most;
}

float farthest(const std::vector<glm::vec3>& a, const std::vector<glm::vec3>& b) {
    CHECK(a.size() == b.size());
    float most = 0.0f;
    for (size_t i = 0; i < a.size() && i < b.size(); ++i) most = std::max(most, glm::distance(a[i], b[i]));
    return most;
}

} // namespace

TEST(screen_sculpt_levels_lays_as_on_a_plain_mesh) {
    Levels s;
    Mesh plain = s.d.mesh;
    plain.multires.reset();
    std::vector<uint32_t> ours, theirs;
    std::vector<glm::vec3> ourMoves, theirMoves;
    stroke(s.d.mesh, s.v, ours, ourMoves);
    stroke(plain, s.v, theirs, theirMoves);
    CHECK(ours == theirs);
    CHECK(ourMoves == theirMoves);
}

TEST(screen_sculpt_levels_undo_is_exact_and_the_other_levels_follow) {
    Levels s;
    s.level(0);
    const std::vector<glm::vec3> low = s.d.mesh.positions;
    s.level(2);
    const std::vector<glm::vec3> top = s.d.mesh.positions;

    lay(s);
    CHECK(rise(top, s.d.mesh.positions, s.n) > 0.001f);
    CHECK(s.d.undo.undo(s.d.mesh, s.d.bvh));
    CHECK(s.d.mesh.positions == top);
    s.level(0);
    CHECK(s.d.mesh.positions == low);
    s.level(2);

    lay(s);
    const std::vector<glm::vec3> sculpted = s.d.mesh.positions;
    s.level(0);
    CHECK(rise(low, s.d.mesh.positions, s.n) > 0.0005f); // (the base carries the stroke)
    s.level(2);
    CHECK(farthest(sculpted, s.d.mesh.positions) < 1e-5f);
}

TEST(screen_sculpt_levels_a_stroke_on_a_middle_level_reaches_the_top) {
    Levels s;
    const std::vector<glm::vec3> top = s.d.mesh.positions;
    s.level(1);
    const std::vector<glm::vec3> middle = s.d.mesh.positions;
    lay(s);
    const float there = rise(middle, s.d.mesh.positions, s.n);
    CHECK(there > 0.001f);
    s.level(2);
    const float above = rise(top, s.d.mesh.positions, s.n);
    CHECK(above > 0.85f * there && above < 1.15f * there);
}

namespace {

// Ripples of the top level's own, too fine for the middle level's points to hold all of them.
void ripple(Levels& s) {
    for (glm::vec3& p : s.d.mesh.positions) p += s.n * (0.004f * std::sin(p.x * 150.0f) * std::sin(p.z * 150.0f));
    s.d.mesh.recomputeAllNormals();
    s.d.bvh.refitAll(s.d.mesh);
}

// The top level after the middle level's points are simply set to `middle`.
std::vector<glm::vec3> topFor(const std::vector<glm::vec3>& middle, bool detail) {
    Levels s;
    if (detail) ripple(s);
    s.level(1);
    s.d.mesh.positions = middle;
    s.d.mesh.recomputeAllNormals();
    s.d.bvh.refitAll(s.d.mesh);
    s.level(2);
    return s.d.mesh.positions;
}

} // namespace

TEST(screen_sculpt_levels_detail_rides_along_as_after_todays_brush) {
    Levels laid;
    const std::vector<glm::vec3> flat = laid.d.mesh.positions;
    ripple(laid);
    const std::vector<glm::vec3> rippled = laid.d.mesh.positions;
    CHECK(farthest(flat, rippled) > 0.002f); // (there are ripples to carry)
    laid.level(1);
    const std::vector<glm::vec3> before = laid.d.mesh.positions;
    lay(laid);
    const std::vector<glm::vec3> ours = laid.d.mesh.positions;
    laid.level(2);
    CHECK(laid.d.mesh.positions == topFor(ours, true)); // (to the bit)
    // The detail under the stroke (the points it lifted) is as large after it as before: what the middle level doesn't
    // hold, measured from the plain subdivision of that level.
    const std::vector<glm::vec3> flatWas = topFor(before, false), flatIs = topFor(ours, false);
    float was = 0.0f, is = 0.0f;
    size_t under = 0;
    for (size_t i = 0; i < flatIs.size(); ++i) {
        if (glm::distance(flatIs[i], flatWas[i]) <= 0.001f) continue;
        ++under;
        was = std::max(was, glm::distance(rippled[i], flatWas[i]));
        is = std::max(is, glm::distance(laid.d.mesh.positions[i], flatIs[i]));
    }
    std::printf("  detail under the stroke: %.5f before, %.5f after, on %zu points\n", was, is, under);
    CHECK(under > 20);
    CHECK(was > 0.0002f);
    CHECK(is > 0.8f * was && is < 1.25f * was);

    Levels brush;
    ripple(brush);
    brush.level(1);
    CHECK(brush.d.sculptor.beginStroke(brush.d.mesh, "Sculpt"));
    DabParams p;
    p.center = glm::vec3(0.0f), p.viewDir = -brush.n, p.radius = 0.2f, p.strength = 0.5f;
    brush.d.sculptor.dab(brush.d.mesh, brush.d.bvh, BrushType::Standard, p, Symmetry{false, false, false});
    brush.d.undo.push(brush.d.sculptor.endStroke());
    const std::vector<glm::vec3> theirs = brush.d.mesh.positions;
    brush.level(2);
    CHECK(brush.d.mesh.positions == topFor(theirs, true));
}
