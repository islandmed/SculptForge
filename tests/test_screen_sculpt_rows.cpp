// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Strokes on the picture (core/ScreenSculpt.h), nine in a row over folds that lean over the next: on the mesh no point stands apart
// from the ones around it, neither at a fold's rim nor in what is hidden under it.
#include "TestHarness.h"

#include "core/BVH.h"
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
    std::vector<float> depth(size_t(kSize) * kSize);
    std::fill(depth.begin(), depth.end(), 1.0f);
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
                const float u = ((q[1].x - px) * (q[2].y - py) - (q[1].y - py) * (q[2].x - px)) / area, v = ((q[2].x - px) * (q[0].y - py) - (q[2].y - py) * (q[0].x - px)) / area;
                if (u < 0.0f || v < 0.0f || u + v > 1.0f) continue;
                float& d = depth[size_t(y) * kSize + size_t(x)];
                d = std::min(d, u * q[0].z + v * q[1].z + (1.0f - u - v) * q[2].z);
            }
    }
    return depth;
}

void strokesOverFolds(float lean, float roughest) {
    Mesh m = makePlane(1200, 2.0f); // (several points a pixel, as a heavy mesh has)
    const glm::vec3 n = m.normals[0], up = std::abs(n.y) > 0.9f ? glm::vec3(1, 0, 0) : glm::vec3(0, 1, 0), side = glm::normalize(glm::cross(up, n));
    for (glm::vec3& p : m.positions) {
        const float a = glm::dot(p, side), fold = std::sin(a * 28.0f + 0.6f * std::sin(glm::dot(p, up) * 5.0f));
        p += n * (0.05f * fold) + side * (lean * std::cos(a * 28.0f) * fold);
    }
    m.recomputeAllNormals();
    ScreenSculpt::View v;
    v.view = glm::lookAt(n * 3.0f, glm::vec3(0.0f), up);
    v.proj = glm::perspective(0.5f, 1.0f, 0.1f, 10.0f);
    v.width = v.height = kSize;
    const float px = v.proj[1][1] * 0.5f * kSize / 3.0f; // pixels per unit
    const std::vector<float> depth = depthOf(m, v);
    const std::vector<glm::vec3> was = m.positions;
    BVH bvh;
    bvh.build(m);
    Sculptor sc;
    ScreenSculpt::Scratch scratch;
    std::vector<ScreenSculpt> pics(9);
    for (size_t k = 0; k < pics.size(); ++k) {
        if (k == 0) CHECK(pics[0].begin(v, depth));
        else pics[k].beginOn(pics[k - 1]);
        for (float t = -0.3f; t <= 0.3f; t += kRadius * 0.03f) {
            const glm::vec4 c = v.proj * v.view * glm::vec4(up * t + side * (0.02f * float(k) - 0.08f), 1.0f);
            ScreenSculpt::Dab d;
            d.x = (c.x / c.w * 0.5f + 0.5f) * kSize, d.y = (c.y / c.w * 0.5f + 0.5f) * kSize, d.radius = kRadius * px, d.strength = 0.5f, d.share = 0.2f;
            pics[k].dab(d);
        }
        std::vector<uint32_t> points;
        std::vector<glm::vec3> moves;
        pics[k].lay(m, scratch, points, moves);
        if (k == 0) { // one thread or many: the same bits
            PoolInline one;
            std::vector<uint32_t> points1;
            std::vector<glm::vec3> moves1;
            pics[k].lay(m, scratch, points1, moves1);
            CHECK(points == points1 && moves == moves1);
        }
        CHECK(pics[k].beyond() == 0);
        CHECK(sc.beginStroke(m, "Sculpt"));
        sc.moveVertices(m, bvh, points, moves);
        sc.endStroke();
    }
    // How far each point's way in all is from the mean of its neighbours' ways, in pixels.
    const auto way = [&](uint32_t i) { return glm::dot(m.positions[i] - was[i], n) * px; };
    double sum = 0.0;
    size_t moved = 0, torn = 0;
    float worst = 0.0f, top = 0.0f;
    for (uint32_t i = 0; i < was.size(); ++i) {
        float mean = 0.0f;
        int count = 0;
        for (uint32_t j : m.neighbors(i)) mean += way(j), ++count;
        if (count == 0 || way(i) < 0.5f) continue;
        const float apart = std::abs(way(i) - mean / float(count));
        sum += double(apart) * double(apart), ++moved, torn += apart > 2.0f, worst = std::max(worst, apart), top = std::max(top, way(i));
    }
    const double rough = std::sqrt(sum / double(std::max<size_t>(moved, 1)));
    std::printf("  folds leaning %.2f: %.0f px high, %zu points torn, the worst %.2f px from its neighbours, rough %.4f; %s\n", double(lean), double(top), torn, double(worst), rough, pics.back().layLog().c_str());
    CHECK(top > 50.0f);
    CHECK(torn == 0);
    CHECK(rough < double(roughest));
}

} // namespace

TEST(screen_sculpt_strokes_in_a_row_tear_nothing_along_folds) {
    strokesOverFolds(0.0f, 0.05f);
    strokesOverFolds(0.05f, 0.08f); // (the brush on the mesh, dab by dab: 0.047)
}

// A brow over a throat, as under a chin: strokes over the rim of a sheet that turns back under itself and comes out again `behind` radii
// deeper. No point leaves the one beside it by more than the brush on the mesh, dab by dab, leaves them apart: no step in what the picture
// did not show. (A sheet cut out of the picture in cells left stairs there, now and then: it depended on where the dabs fell.)
namespace {

struct BehindRim {
    float behind = 0.8f;
    int passes = 1;     // to and fro in one stroke
    float close = 0.2f; // the dabs, of the brush's usual spacing: 0.2 are laid as they are, 0.04 mostly together
    bool clay = false, invert = false, judge = true;
    std::vector<float> beside{-0.08f, -0.05f, -0.02f, 0.0f, 0.03f, 0.06f, 0.09f}; // of the rim, from the brow to below it
};

void strokesBehindARim(const char* name, const BehindRim& o) {
    Mesh m = makePlane(800, 2.0f);
    const glm::vec3 n = m.normals[0], up = std::abs(n.y) > 0.9f ? glm::vec3(1, 0, 0) : glm::vec3(0, 1, 0), side = glm::normalize(glm::cross(up, n));
    for (glm::vec3& p : m.positions) {
        const float bend = std::tanh(glm::dot(p, side) * 10.0f);
        p += side * (0.3f * glm::dot(p, up) - 0.25f * bend) - n * (0.5f * o.behind * kRadius * bend);
    }
    m.recomputeAllNormals();
    ScreenSculpt::View v;
    v.view = glm::lookAt(n * 3.0f, glm::vec3(0.0f), up);
    v.proj = glm::perspective(0.5f, 1.0f, 0.1f, 10.0f);
    v.width = v.height = kSize;
    const float px = v.proj[1][1] * 0.5f * kSize / 3.0f;
    const std::vector<float> depth = depthOf(m, v);
    // How far two points side by side have moved apart, at most, per length between them.
    const auto steepest = [&](const std::vector<glm::vec3>& to) {
        float most = 0.0f;
        for (uint32_t i = 0; i < to.size(); ++i)
            for (uint32_t j : m.neighbors(i)) most = std::max(most, glm::length((to[i] - m.positions[i]) - (to[j] - m.positions[j])) / glm::distance(m.positions[i], m.positions[j]));
        return most;
    };
    const float spacing = kRadius * 0.15f;
    float bar = 1e30f; // 1.1 times what the brush on the mesh leaves on the open brow, the first stroke (at the rim it tears more itself)
    for (float beside : o.beside) {
        const auto pen = [&](float way) { // along the stroke, to and fro
            const float at = std::fmod(way, 1.2f), t = (at < 0.6f ? at : 1.2f - at) - 0.3f;
            return up * t + side * (0.09f + beside + 0.3f * t);
        };
        const float all = 0.6f * float(o.passes);
        ScreenSculpt pic;
        CHECK(pic.begin(v, depth));
        for (int k = 0; float(k) * spacing * o.close <= all; ++k) {
            const glm::vec4 c = v.proj * v.view * glm::vec4(pen(float(k) * spacing * o.close), 1.0f);
            ScreenSculpt::Dab d;
            d.x = (c.x / c.w * 0.5f + 0.5f) * kSize, d.y = (c.y / c.w * 0.5f + 0.5f) * kSize, d.radius = kRadius * px, d.strength = 0.8f, d.share = o.close, d.brush = o.clay ? BrushType::Clay : BrushType::Standard, d.invert = o.invert;
            pic.dab(d);
        }
        Mesh brushed = m;
        BVH bvh;
        bvh.build(brushed);
        Sculptor sc;
        CHECK(sc.beginStroke(brushed, "Sculpt"));
        for (int k = 0; float(k) * spacing <= all; ++k) {
            const glm::vec3 at = pen(float(k) * spacing);
            float high = -1e30f; // what the pen touches: the highest of what lies under it
            for (const glm::vec3& p : brushed.positions) {
                const glm::vec3 q = p - at;
                const float h = glm::dot(q, n);
                if (h > high && glm::dot(q, q) - h * h < 1.0e-5f) high = h;
            }
            if (high < -1.0f) continue;
            DabParams p;
            p.center = at + n * high, p.viewDir = -n, p.radius = kRadius, p.strength = 0.8f, p.invert = o.invert;
            sc.dab(brushed, bvh, o.clay ? BrushType::Clay : BrushType::Standard, p, Symmetry{false, false, false});
        }
        sc.endStroke();
        ScreenSculpt::Scratch scratch;
        std::vector<uint32_t> points;
        std::vector<glm::vec3> moves;
        pic.lay(m, scratch, points, moves);
        std::vector<glm::vec3> to = m.positions;
        float top = 0.0f, topBrush = 0.0f;
        for (size_t q = 0; q < points.size(); ++q) to[points[q]] += moves[q], top = std::max(top, glm::length(moves[q]) / kRadius);
        for (size_t q = 0; q < to.size(); ++q) topBrush = std::max(topBrush, glm::distance(brushed.positions[q], m.positions[q]) / kRadius);
        const float steep = steepest(to), onMesh = steepest(brushed.positions);
        bar = std::min(bar, 1.1f * onMesh);
        std::printf("  %s, %.2f beside the rim: %.2f radii, steepest %.3f; on the mesh %.2f and %.3f, the bar %.3f\n", name, double(beside), double(top), double(steep), double(topBrush), double(onMesh), double(bar));
        CHECK(top > 0.05f);
        if (o.judge) CHECK(steep < bar);
    }
}

} // namespace

TEST(screen_sculpt_leaves_no_step_on_what_lies_behind_a_rim) {
    strokesBehindARim("raised", {});
    strokesBehindARim("raised by a slow pen", {.close = 0.04f});
    strokesBehindARim("carved, what lies behind out of reach at first", {.behind = 1.3f, .passes = 2, .invert = true, .beside = {-0.33f, -0.29f, -0.25f, -0.21f, -0.17f}});
    strokesBehindARim("carved over the rim (not judged)", {.behind = 1.15f, .passes = 3, .invert = true, .judge = false});
    strokesBehindARim("Clay (not judged)", {.clay = true, .judge = false});
}

// A slow pen lays many small shares of a dab. lay() takes some of them as one: the mesh still gets what the picture showed.
TEST(screen_sculpt_close_dabs_together_leave_the_same_shape) {
    Mesh m = makePlane(600, 2.0f);
    const glm::vec3 n = m.normals[0], up = std::abs(n.y) > 0.9f ? glm::vec3(1, 0, 0) : glm::vec3(0, 1, 0);
    ScreenSculpt::View v;
    v.view = glm::lookAt(n * 3.0f, glm::vec3(0.0f), up);
    v.proj = glm::ortho(-0.77f, 0.77f, -0.77f, 0.77f, 0.1f, 10.0f); // (level ground, seen straight on: along the line of sight and out of the surface are one way)
    v.width = v.height = kSize;
    const float px = v.proj[1][1] * 0.5f * kSize;
    ScreenSculpt pic;
    CHECK(pic.begin(v, depthOf(m, v)));
    for (int k = 0; k <= 200; ++k) {
        ScreenSculpt::Dab d;
        d.x = 0.35f * kSize + 0.3f * kSize * float(k) / 200.0f, d.y = 0.5f * kSize + 20.0f * std::sin(float(k) * 0.05f), d.radius = kRadius * px, d.strength = 0.3f + 0.4f * float(k) / 200.0f, d.share = 0.04f;
        pic.dab(d);
    }
    ScreenSculpt::Scratch scratch;
    std::vector<uint32_t> points;
    std::vector<glm::vec3> moves;
    pic.lay(m, scratch, points, moves);
    const std::span<const float> moved = pic.moved();
    float top = 0.0f, apart = 0.0f;
    for (size_t k = 0; k < points.size(); ++k) {
        const glm::vec4 c = v.proj * v.view * glm::vec4(m.positions[points[k]], 1.0f);
        const float x = (c.x / c.w * 0.5f + 0.5f) * kSize - 0.5f, y = (c.y / c.w * 0.5f + 0.5f) * kSize - 0.5f, way = glm::dot(moves[k], n) * px;
        const int i = int(x), j = int(y);
        const float a = x - float(i), b = y - float(j);
        const auto at = [&](int p, int q) { return moved[size_t(q) * kSize + size_t(p)]; };
        const float shown = (1 - b) * ((1 - a) * at(i, j) + a * at(i + 1, j)) + b * ((1 - a) * at(i, j + 1) + a * at(i + 1, j + 1));
        top = std::max(top, shown), apart = std::max(apart, std::abs(way - shown));
    }
    std::printf("  close dabs: %.2f px high, the mesh at most %.3f px from the picture; %s\n", double(top), double(apart), pic.layLog().c_str());
    CHECK(top > 5.0f);
    CHECK(apart < 0.01f * top);
}

// ... and on wavy ground, seen from the side: laid together against each by itself.
TEST(screen_sculpt_close_dabs_together_leave_the_same_shape_on_waves) {
    Mesh m = makePlane(600, 2.0f);
    const glm::vec3 n = m.normals[0], up = std::abs(n.y) > 0.9f ? glm::vec3(1, 0, 0) : glm::vec3(0, 1, 0), side = glm::normalize(glm::cross(up, n));
    for (glm::vec3& p : m.positions) p += n * (0.04f * std::sin(glm::dot(p, side) * 14.0f) * std::cos(glm::dot(p, up) * 9.0f));
    m.recomputeAllNormals();
    ScreenSculpt::View v;
    v.view = glm::lookAt((n + up * 0.6f) * 2.6f, glm::vec3(0.0f), up);
    v.proj = glm::perspective(0.5f, 1.0f, 0.1f, 10.0f);
    v.width = v.height = kSize;
    const float px = v.proj[1][1] * 0.5f * kSize / 3.0f;
    ScreenSculpt pic;
    CHECK(pic.begin(v, depthOf(m, v)));
    for (int k = 0; k <= 200; ++k) {
        ScreenSculpt::Dab d;
        d.x = 0.35f * kSize + 0.3f * kSize * float(k) / 200.0f, d.y = 0.5f * kSize + 20.0f * std::sin(float(k) * 0.05f), d.radius = kRadius * px, d.strength = 0.3f + 0.4f * float(k) / 200.0f;
        CHECK(pic.pen(d)); // (whole dabs, as the app lays them)
    }
    std::vector<glm::vec3> way[2];
    float top = 0.0f, apart = 0.0f;
    for (int k = 0; k < 2; ++k) {
        ScreenSculpt::Scratch scratch;
        scratch.apart = k == 1;
        std::vector<uint32_t> points;
        std::vector<glm::vec3> moves;
        pic.lay(m, scratch, points, moves);
        std::printf("  waves, %s: %s\n", k ? "apart" : "together", pic.layLog().c_str());
        way[k].assign(m.vertexCount(), glm::vec3(0.0f));
        for (size_t i = 0; i < points.size(); ++i) way[k][points[i]] = moves[i];
    }
    for (size_t i = 0; i < way[0].size(); ++i) top = std::max(top, glm::length(way[1][i])), apart = std::max(apart, glm::distance(way[0][i], way[1][i]));
    std::printf("  waves: %.4f high, %.6f apart\n", double(top), double(apart));
    CHECK(top > 0.05f * kRadius);
    CHECK(apart < 0.01f * top);
}
