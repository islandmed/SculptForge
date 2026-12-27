// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// What a brush gets to know of each point (ScreenSculpt::Point): how much a mask lets it move, its number, its normal; and a rule the dab carries.
#include "TestHarness.h"

#include "core/BVH.h"
#include "core/Primitives.h"
#include "core/ScreenSculpt.h"
#include "core/Sculpt.h"

#include <glm/gtc/matrix_transform.hpp>

#include <atomic>
#include <cmath>
#include <cstdio>

using namespace sf;

namespace {

constexpr int kSize = 400;
constexpr float kRadius = 0.2f;

struct Ground { // level, seen straight on and without perspective: the picture's depths are one number
    Mesh mesh = makePlane(400, 2.0f);
    glm::vec3 n = mesh.normals[0], up = std::abs(n.y) > 0.9f ? glm::vec3(1, 0, 0) : glm::vec3(0, 1, 0), side = glm::normalize(glm::cross(up, n));
    ScreenSculpt::View v;
    std::vector<float> depth;
    Ground() {
        v.view = glm::lookAt(n * 3.0f, glm::vec3(0.0f), up);
        v.proj = glm::ortho(-0.8f, 0.8f, -0.8f, 0.8f, 0.1f, 10.0f);
        v.width = v.height = kSize;
        const glm::vec4 c = v.proj * v.view * glm::vec4(0.0f, 0.0f, 0.0f, 1.0f);
        depth.assign(size_t(kSize) * kSize, c.z / c.w * 0.5f + 0.5f);
    }
    float px() const { return v.proj[1][1] * 0.5f * kSize; }
    void stroke(ScreenSculpt& pic, float strength, std::shared_ptr<const ScreenSculpt::Rule> rule = nullptr) const {
        CHECK(pic.begin(v, depth));
        for (float t = -0.3f; t <= 0.3f; t += kRadius * 0.15f) {
            const glm::vec4 c = v.proj * v.view * glm::vec4(side * t, 1.0f);
            ScreenSculpt::Dab d;
            d.x = (c.x / c.w * 0.5f + 0.5f) * kSize, d.y = (c.y / c.w * 0.5f + 0.5f) * kSize, d.radius = kRadius * px(), d.strength = strength, d.rule = rule;
            CHECK(pic.dab(d));
        }
    }
};

std::vector<glm::vec3> laid(ScreenSculpt& pic, const Mesh& m, ScreenSculpt::Scratch& scratch) {
    std::vector<uint32_t> points;
    std::vector<glm::vec3> moves, all(m.vertexCount(), glm::vec3(0.0f));
    pic.lay(m, scratch, points, moves);
    CHECK(pic.beyond() == 0);
    for (size_t i = 0; i < points.size(); ++i) all[points[i]] = moves[i];
    return all;
}

} // namespace

TEST(screen_sculpt_a_masked_point_moves_as_much_as_with_the_brush_on_the_mesh) {
    Ground g;
    Mesh today = g.mesh;
    today.mask.resize(today.vertexCount());
    std::vector<float> weights(today.vertexCount());
    for (uint32_t i = 0; i < today.vertexCount(); ++i) { // free on one side of the stroke, held on the other, from one to the other across half a radius
        today.mask[i] = std::clamp(glm::dot(today.positions[i], g.up) / (0.5f * kRadius) + 0.5f, 0.0f, 1.0f);
        weights[i] = vertexInfluence(today, i);
    }
    BVH tree;
    tree.build(today);
    Sculptor by;
    CHECK(by.beginStroke(today, "Sculpt"));
    for (float t = -0.3f; t <= 0.3f; t += kRadius * 0.15f) {
        RayHit hit;
        const glm::vec3 eye = g.side * t + g.n * 3.0f;
        if (!tree.raycast(today, eye, -g.n, hit)) continue;
        DabParams p;
        p.center = eye - g.n * hit.t, p.viewDir = -g.n, p.radius = kRadius, p.strength = 0.5f;
        by.dab(today, tree, BrushType::Standard, p, Symmetry{false, false, false});
    }
    by.endStroke();
    ScreenSculpt pic;
    g.stroke(pic, 0.5f);
    ScreenSculpt::Scratch scratch;
    scratch.weights = weights;
    const std::vector<glm::vec3> way = laid(pic, g.mesh, scratch);
    float top = 0.0f, apart = 0.0f;
    bool held = true;
    for (uint32_t i = 0; i < way.size(); ++i) {
        const glm::vec3 there = today.positions[i] - g.mesh.positions[i];
        top = std::max(top, glm::length(there)), apart = std::max(apart, glm::distance(way[i], there));
        if (weights[i] == 0.0f && way[i] != glm::vec3(0.0f)) held = false;
    }
    std::printf("  half masked: %.4f high, at most %.4f apart\n", double(top), double(apart));
    CHECK(held);
    CHECK(top > 0.05f * kRadius);
    CHECK(apart < 0.05f * top);
}

namespace {

// Standard's own formula as a rule, with all a rule can ask for.
struct Same final : ScreenSculpt::Rule {
    mutable std::atomic<size_t> pixels{0}, points{0}, wrong{0};
    explicit Same(bool along) { normals = along; }
    glm::vec3 offset(const ScreenSculpt::OnMesh& d, const ScreenSculpt::Point& p) const override {
        ++(p.index == ScreenSculpt::kNoPoint ? pixels : points);
        if (std::abs(glm::length(p.normal) - 1.0f) > 1e-3f) ++wrong;
        const PlaneKernel& k = d.kernel;
        return k.offsetWith(p.x, brushFalloff(glm::distance(p.x, k.center), k.r, k.focal)) * d.share;
    }
};

} // namespace

TEST(screen_sculpt_a_dab_brings_its_own_rule) {
    const Ground g;
    ScreenSculpt::Scratch scratch;
    scratch.apart = true;
    ScreenSculpt plain;
    g.stroke(plain, 1.0f);
    const std::vector<glm::vec3> want = laid(plain, g.mesh, scratch);
    // How far a picture is from its own strokes on the mesh, pixels: Standard's takes its direction from the brush's inner half, a rule's from all of it.
    const auto off = [&](const ScreenSculpt& pic, const std::vector<glm::vec3>& way) {
        float most = 0.0f;
        for (uint32_t i = 0; i < way.size(); ++i) {
            if (way[i] == glm::vec3(0.0f)) continue;
            const glm::vec4 c = g.v.proj * g.v.view * glm::vec4(g.mesh.positions[i] + way[i], 1.0f);
            const float x = (c.x / c.w * 0.5f + 0.5f) * kSize - 0.5f, y = (c.y / c.w * 0.5f + 0.5f) * kSize - 0.5f;
            const int x0 = int(std::floor(x)), y0 = int(std::floor(y));
            if (x0 < 0 || y0 < 0 || x0 + 1 >= kSize || y0 + 1 >= kSize) continue;
            const auto at = [&](int a, int b) { return pic.moved()[size_t(b) * kSize + size_t(a)]; };
            const float u = x - float(x0), v = y - float(y0);
            const float here = glm::mix(glm::mix(at(x0, y0), at(x0 + 1, y0), u), glm::mix(at(x0, y0 + 1), at(x0 + 1, y0 + 1), u), v);
            most = std::max(most, std::abs(here - glm::dot(way[i], g.n) * g.px()));
        }
        return most;
    };
    const float plainOff = off(plain, want);
    for (const bool along : {false, true}) {
        ScreenSculpt pic;
        const auto rule = std::make_shared<Same>(along);
        std::weak_ptr<const Same> held = rule;
        g.stroke(pic, 1.0f, rule);
        const std::vector<glm::vec3> way = laid(pic, g.mesh, scratch);
        float top = 0.0f, apart = 0.0f, shown = 0.0f;
        for (size_t i = 0; i < way.size(); ++i) top = std::max(top, glm::length(want[i])), apart = std::max(apart, glm::distance(way[i], want[i]));
        shown = off(pic, way);
        std::printf("  a rule%s: %.4f high, at most %.6f apart, the picture %.4f px from it (Standard %.4f); asked for %zu pixels, %zu points\n", along ? " with normals" : "", double(top), double(apart), double(shown), double(plainOff), rule->pixels.load(), rule->points.load());
        CHECK(top > 0.1f * kRadius);
        CHECK(apart < 0.01f * top);
        CHECK(shown < std::max(0.01f * top * g.px(), 1.05f * plainOff));
        CHECK(rule->pixels > 0);
        CHECK(rule->points > 0);
        CHECK(rule->wrong == 0);
        CHECK(!held.expired());
    }
}
