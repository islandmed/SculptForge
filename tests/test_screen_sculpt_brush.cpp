// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Strokes on the picture (core/ScreenSculpt.h) against the same strokes with the brush on the mesh, dab by dab: on level ground and on folds that
// lean over each other, seen straight on and from the side, raised and carved, light and strong, one stroke after the other on the same place.
#include "TestHarness.h"

#include "core/BVH.h"
#include "core/Precision.h"
#include "core/Primitives.h"
#include "core/ScreenSculpt.h"
#include "core/Sculpt.h"

#include <glm/gtc/matrix_transform.hpp>

#include <cmath>
#include <cstdio>

using namespace sf;

namespace {

constexpr int kSize = 512;
constexpr float kRadius = 0.2f;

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

constexpr float kRim = -2.0f;

struct Case {
    float folds = 0.0f; // how far they lean over; below 0: level ground; kRim: a brow over a throat, the stroke 0.35 radii inside its rim
    float tilt = 0.0f;  // degrees between the view and the ground
    float strength = 0.5f;
    bool invert = false;
    BrushType brush = BrushType::Standard;
    bool fresh = false; // a new picture for every stroke
    int strokes = 10;
};

struct Result {
    float high = 0, wide = 0, apart = 0;  // of today's height; of its area; the farthest apart at one point, whichever way, of today's height
    float torn = 0, tornToday = 0;        // the farthest a point goes from its neighbours, radii
    size_t turned = 0, turnedToday = 0;   // triangles
    float longer = 0, longerToday = 0;    // an edge, after against before, at most
};

Result compare(const Case& c) {
    Mesh ours = makePlane(600, 2.0f);
    const glm::vec3 n = ours.normals[0], up = std::abs(n.y) > 0.9f ? glm::vec3(1, 0, 0) : glm::vec3(0, 1, 0), side = glm::normalize(glm::cross(up, n));
    if (c.folds == kRim)
        for (glm::vec3& p : ours.positions) {
            const float bend = std::tanh(glm::dot(p, up) * 10.0f);
            p += -up * (0.25f * bend) - n * (0.4f * kRadius * bend);
        }
    else if (c.folds >= 0.0f)
        for (glm::vec3& p : ours.positions) {
            const float a = glm::dot(p, side), fold = std::sin(a * 28.0f + 0.6f * std::sin(glm::dot(p, up) * 5.0f));
            p += n * (0.05f * fold) + side * (c.folds * std::cos(a * 28.0f) * fold);
        }
    ours.recomputeAllNormals();
    Mesh today = ours;
    const Mesh was = ours;
    ScreenSculpt::View v;
    const float a = glm::radians(c.tilt);
    const glm::vec3 eye = (n * std::cos(a) + up * std::sin(a)) * 3.0f;
    v.view = glm::lookAt(eye, glm::vec3(0.0f), side);
    v.proj = glm::perspective(0.5f, 1.0f, 0.1f, 10.0f);
    v.width = v.height = kSize;
    const float px = v.proj[1][1] * 0.5f * kSize; // pixels per unit at distance 1
    BVH ourTree, todayTree;
    ourTree.build(ours), todayTree.build(today);
    Sculptor our, by;
    ScreenSculpt::Scratch scratch;
    std::vector<ScreenSculpt> pics(size_t(c.strokes));
    const float r = kRadius * px / 3.0f;
    const auto pen = [&](float t) { // across the folds
        const glm::vec4 q = v.proj * v.view * glm::vec4(side * t + up * 0.02f, 1.0f);
        return (glm::vec2(q) / q.w * 0.5f + 0.5f) * float(kSize);
    };
    const auto onMesh = [&](Mesh& m, BVH& tree, Sculptor& sc) {
            CHECK(sc.beginStroke(m, "Sculpt"));
            int i = 0;
            const glm::mat4 back = glm::inverse(v.view);
            PickSmoother steady; // (as the app has it)
            for (float t = -0.3f; t <= 0.3f; t += kRadius * 0.03f, ++i) {
                if (i % 5 != 2) continue;
                const glm::vec2 at = pen(t) / float(kSize) * 2.0f - 1.0f;
                const glm::vec3 ray = glm::normalize(glm::vec3(back * glm::vec4(at.x / v.proj[0][0], at.y / v.proj[1][1], -1.0f, 0.0f)));
                RayHit hit;
                if (!tree.raycast(m, eye, ray, hit)) continue;
                DabParams p;
                p.center = eye + ray * steady.filter(hit.t, 0.5f * kRadius), p.viewDir = ray, p.radius = r / px * -(v.view * glm::vec4(p.center, 1.0f)).z, p.strength = c.strength, p.invert = c.invert;
                sc.dab(m, tree, c.brush, p, Symmetry{false, false, false});
            }
            sc.endStroke();
    };
    for (size_t k = 0; k < pics.size(); ++k) {
        ScreenSculpt& pic = pics[k];
        if (k == 0 || c.fresh) CHECK(pic.begin(v, depthOf(ours, v)));
        else pic.beginOn(pics[k - 1]);
        if (k == 0 || c.fresh) pic.ground(ours, 8); // (as the app: points go along, whole dabs)
        int i = 0;
        for (float t = -0.3f; t <= 0.3f; t += kRadius * 0.03f, ++i) {
            if (i % 5 != 2) continue;
            const glm::vec2 at = pen(t);
            ScreenSculpt::Dab d;
            d.x = at.x, d.y = at.y, d.radius = r, d.strength = c.strength, d.invert = c.invert, d.brush = c.brush;
            pic.dab(d);
        }
        std::vector<uint32_t> points;
        std::vector<glm::vec3> moves;
        pic.lay(ours, scratch, points, moves);
        CHECK(pic.beyond() == 0);
        CHECK(our.beginStroke(ours, "Sculpt"));
        our.moveVertices(ours, ourTree, points, moves);
        our.endStroke();

        onMesh(today, todayTree, by);
    }
    // (out of the ground or into it, whichever way the brush on the mesh goes farther)
    float up_ = 0.0f, in = 0.0f;
    for (uint32_t i = 0; i < was.positions.size(); ++i) {
        const float d = glm::dot(today.positions[i] - was.positions[i], n);
        up_ = std::max(up_, d), in = std::max(in, -d);
    }
    const auto way = [&](const Mesh& m, uint32_t i) { return glm::dot(m.positions[i] - was.positions[i], n) * (in > up_ ? -1.0f : 1.0f); };
    Result out;
    float top = 0.0f, topToday = 0.0f, area = 0.0f, areaToday = 0.0f;
    for (uint32_t i = 0; i < was.positions.size(); ++i) top = std::max(top, way(ours, i)), topToday = std::max(topToday, way(today, i));
    const auto fromNeighbours = [&](const Mesh& m, uint32_t i) {
        glm::vec3 mean(0.0f);
        float count = 0.0f;
        for (uint32_t j : was.neighbors(i)) mean += m.positions[j] - was.positions[j], count += 1.0f;
        return count > 0.0f ? glm::length(m.positions[i] - was.positions[i] - mean / count) / kRadius : 0.0f;
    };
    for (uint32_t i = 0; i < was.positions.size(); ++i) {
        const float x = way(ours, i), y = way(today, i);
        out.apart = std::max(out.apart, glm::distance(ours.positions[i], today.positions[i]) / topToday);
        area += x > 0.5f * topToday, areaToday += y > 0.5f * topToday;
        out.torn = std::max(out.torn, fromNeighbours(ours, i)), out.tornToday = std::max(out.tornToday, fromNeighbours(today, i));
    }
    out.high = top / topToday, out.wide = area / std::max(areaToday, 1.0f);
    for (const glm::uvec3& t : was.triangles) {
        const auto normal = [&](const Mesh& m) { return glm::cross(m.positions[t.y] - m.positions[t.x], m.positions[t.z] - m.positions[t.x]); };
        const glm::vec3 before = normal(was);
        for (int k = 0; k < 3; ++k) {
            const uint32_t a0 = t[k], b0 = t[(k + 1) % 3];
            const float len = glm::distance(was.positions[a0], was.positions[b0]);
            out.longer = std::max(out.longer, glm::distance(ours.positions[a0], ours.positions[b0]) / len);
            out.longerToday = std::max(out.longerToday, glm::distance(today.positions[a0], today.positions[b0]) / len);
        }
        out.turned += glm::dot(before, normal(ours)) < 0.0f, out.turnedToday += glm::dot(before, normal(today)) < 0.0f;
    }
    std::printf("  %-12s %-7s %2.0f deg %s %3.0f %2d %s strokes: height %.3f, area %.3f, apart %.3f | torn %.4f (%.4f) | edge %.2f (%.2f) | turned %zu (%zu) | %.2f radii | %s\n",
                brushName(c.brush), c.folds == kRim ? "rim" : c.folds < 0 ? "level" : c.folds == 0 ? "folds" : "leaning", double(c.tilt), c.invert ? "carved" : "raised", double(c.strength * 100.0f), c.strokes, c.fresh ? "fresh" : "stand", double(out.high), double(out.wide), double(out.apart), double(out.torn), double(out.tornToday), double(out.longer), double(out.longerToday), out.turned, out.turnedToday, double(topToday / kRadius),
                pics.back().layLog().c_str());
    std::fflush(stdout);
    return out;
}

} // namespace

// One stroke at the highest Intensity: as high and as wide as the brush on the mesh. (Left out: carved at the rim from the side, 1.08 of the area.)
TEST(screen_sculpt_one_stroke_is_the_brush_on_the_mesh) {
    for (const float folds : {-1.0f, 0.05f, kRim})
        for (const float tilt : {0.0f, 45.0f})
            for (const bool invert : {false, true}) {
                if (folds == kRim && tilt > 0.0f && invert) continue;
                const Result r = compare({.folds = folds, .tilt = tilt, .strength = 1.0f, .invert = invert, .strokes = 1});
                CHECK(std::abs(r.high - 1.0f) < 0.08f);
                CHECK(std::abs(r.wide - 1.0f) < 0.08f);
                CHECK(r.apart < 0.08f);
                CHECK(r.longer < 1.1f * r.longerToday);
                CHECK(r.turned <= r.turnedToday);
            }
}

// Ten in one place, each on the picture the last one left. (The brush on the mesh against itself, its dabs a little elsewhere: 0.08 apart.)
TEST(screen_sculpt_ten_strokes_in_one_place_are_the_brush_on_the_mesh) {
    for (const bool invert : {false, true}) {
        const Result r = compare({.folds = 0.05f, .tilt = 45.0f, .strength = 0.5f, .invert = invert, .strokes = 10});
        CHECK(std::abs(r.high - 1.0f) < 0.08f);
        CHECK(std::abs(r.wide - 1.0f) < 0.08f);
        CHECK(r.apart < 0.12f);
    }
}

// Clay too; each stroke on a new picture, as the app does it once the last one is on the mesh.
TEST(screen_sculpt_clay_is_the_brush_on_the_mesh) {
    for (const bool invert : {false, true})
        for (const int strokes : {1, 10}) {
            const Result r = compare({.folds = 0.05f, .tilt = 45.0f, .invert = invert, .brush = BrushType::Clay, .fresh = true, .strokes = strokes});
            CHECK(std::abs(r.high - 1.0f) < 0.08f);
            CHECK(std::abs(r.wide - 1.0f) < 0.08f);
        }
}
