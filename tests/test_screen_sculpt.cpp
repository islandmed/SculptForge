// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Strokes on the picture (core/ScreenSculpt.h): laid on the mesh they stand as high as the same stroke placed on the mesh dab by
// dab, one undo step brings every bit back, and what the view did not show is not torn off.
#include "TestHarness.h"

#include "core/BVH.h"
#include "core/Primitives.h"
#include "core/ScreenSculpt.h"
#include "core/Sculpt.h"
#include "core/Undo.h"

#include <glm/gtc/matrix_transform.hpp>

#include <cmath>
#include <cstring>

using namespace sf;

namespace {

constexpr int kSize = 512;

// The plane through the mesh's first vertex, seen `tilt` radians off its normal, and the depth buffer that view has.
struct Scene {
    Mesh mesh = makePlane(400, 2.0f);
    glm::vec3 n{0.0f}, side{0.0f}, up{0.0f}, on{0.0f};
    ScreenSculpt::View v;
    std::vector<float> depth;
    Scene(float tilt, bool ortho) {
        n = mesh.normals[0], on = mesh.positions[0];
        up = std::abs(n.y) > 0.9f ? glm::vec3(1, 0, 0) : glm::vec3(0, 1, 0);
        side = glm::normalize(glm::cross(up, n));
        const glm::vec3 eye = (n * std::cos(tilt) + side * std::sin(tilt)) * 3.0f;
        v.view = glm::lookAt(eye, glm::vec3(0.0f), up);
        v.proj = ortho ? glm::ortho(-0.8f, 0.8f, -0.8f, 0.8f, 0.1f, 10.0f) : glm::perspective(0.5f, 1.0f, 0.1f, 10.0f);
        v.width = v.height = kSize;
        depth.assign(size_t(kSize) * kSize, 1.0f);
        const glm::mat4 back = glm::inverse(v.proj * v.view);
        for (int y = 0; y < kSize; ++y)
            for (int x = 0; x < kSize; ++x) {
                const glm::vec2 s((float(x) + 0.5f) / kSize * 2.0f - 1.0f, (float(y) + 0.5f) / kSize * 2.0f - 1.0f);
                glm::vec4 a = back * glm::vec4(s, -1.0f, 1.0f), b = back * glm::vec4(s, 1.0f, 1.0f);
                const glm::vec3 p(a / a.w), q(b / b.w);
                const float t = glm::dot(on - p, n) / glm::dot(q - p, n);
                const glm::vec3 hit = p + (q - p) * t;
                if (std::abs(glm::dot(hit, up)) > 1.0f || std::abs(glm::dot(hit, side)) > 1.0f) continue;
                const glm::vec4 c = v.proj * v.view * glm::vec4(hit, 1.0f);
                depth[size_t(y) * kSize + size_t(x)] = c.z / c.w * 0.5f + 0.5f;
            }
    }
    float pixelsPerUnit() const { return v.proj[1][1] * 0.5f * kSize / (v.proj[3][3] == 1.0f ? 1.0f : 3.0f); }
    glm::vec2 pixel(const glm::vec3& p) const {
        const glm::vec4 c = v.proj * v.view * glm::vec4(p, 1.0f);
        return (glm::vec2(c) / c.w * 0.5f + 0.5f) * float(kSize);
    }
    float top(const Mesh& m) const {
        float h = 0.0f;
        for (const glm::vec3& p : m.positions)
            if (std::abs(glm::dot(p, up)) < 0.1f) h = std::max(h, glm::dot(p - on, n));
        return h;
    }
};

constexpr float kRadius = 0.2f, kHalfWay = 0.4f;

UndoRecord onPicture(Scene& s, Mesh& m, BVH& bvh, Sculptor& sc, bool clay, int passes) {
    ScreenSculpt pic;
    const float r = kRadius * s.pixelsPerUnit();
    CHECK(pic.begin(s.v, s.depth, r));
    for (int pass = 0; pass < passes; ++pass)
        for (float t = -kHalfWay; t <= kHalfWay; t += kRadius * 0.03f) {
            const glm::vec2 at = s.pixel(s.n * glm::dot(s.on, s.n) + s.up * (pass % 2 ? -t : t));
            ScreenSculpt::Dab d;
            d.x = at.x, d.y = at.y, d.radius = r, d.strength = 0.5f, d.share = 0.2f, d.clay = clay;
            CHECK(pic.dab(d));
        }
    std::vector<uint32_t> points;
    std::vector<glm::vec3> moves;
    ScreenSculpt::Scratch scratch;
    pic.lay(m, scratch, points, moves);
    CHECK(!points.empty());
    CHECK(sc.beginStroke(m, "Sculpt"));
    sc.moveVertices(m, bvh, points, moves);
    return sc.endStroke();
}

float onMesh(const Scene& s, bool clay, int passes) {
    Mesh m = s.mesh;
    BVH bvh;
    bvh.build(m);
    Sculptor sc;
    CHECK(sc.beginStroke(m, "Sculpt"));
    for (int pass = 0; pass < passes; ++pass)
        for (float t = -kHalfWay; t <= kHalfWay; t += kRadius * 0.15f) {
            const glm::vec3 flat = s.n * glm::dot(s.on, s.n) + s.up * (pass % 2 ? -t : t);
            float best = 1e30f, h = 0.0f;
            for (const glm::vec3& p : m.positions) {
                const glm::vec3 d = p - flat;
                const float far = glm::dot(d, d) - glm::dot(d, s.n) * glm::dot(d, s.n);
                if (far < best) best = far, h = glm::dot(d, s.n);
            }
            DabParams p;
            p.center = flat + s.n * h, p.viewDir = -s.n, p.radius = kRadius, p.strength = 0.5f;
            sc.dab(m, bvh, clay ? BrushType::Clay : BrushType::Standard, p, Symmetry{false, false, false});
        }
    sc.endStroke();
    return s.top(m);
}

} // namespace

TEST(screen_sculpt_stands_as_high_as_the_brush_on_the_mesh) {
    for (const bool ortho : {false, true})
        for (const bool clay : {false, true})
            for (const int passes : {1, 4}) {
                Scene s(0.0f, ortho);
                Mesh m = s.mesh;
                BVH bvh;
                bvh.build(m);
                Sculptor sc;
                onPicture(s, m, bvh, sc, clay, passes);
                const float got = s.top(m), want = onMesh(s, clay, passes);
                std::printf("  %s %s, %d passes: %.4f radii high, on the mesh %.4f\n", ortho ? "ortho" : "perspective", clay ? "Clay" : "Standard", passes, double(got / kRadius), double(want / kRadius));
                CHECK(got > want * 0.85f && got < want * 1.15f);
            }
}

TEST(screen_sculpt_undo_brings_every_bit_back) {
    for (const float tilt : {0.0f, 0.7f}) {
        Scene s(tilt, false);
        Mesh m = s.mesh;
        BVH bvh;
        bvh.build(m);
        Sculptor sc;
        UndoStack undo;
        undo.push(onPicture(s, m, bvh, sc, true, 1));
        CHECK(std::memcmp(m.positions.data(), s.mesh.positions.data(), m.positions.size() * sizeof(glm::vec3)) != 0);
        CHECK(undo.undo(m, bvh));
        CHECK(std::memcmp(m.positions.data(), s.mesh.positions.data(), m.positions.size() * sizeof(glm::vec3)) == 0);
        CHECK(std::memcmp(m.normals.data(), s.mesh.normals.data(), m.normals.size() * sizeof(glm::vec3)) == 0);
    }
}
