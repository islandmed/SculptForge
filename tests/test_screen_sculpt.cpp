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
    Mesh mesh;
    glm::vec3 n{0.0f}, side{0.0f}, up{0.0f}, on{0.0f};
    ScreenSculpt::View v;
    std::vector<float> depth;
    Scene(float tilt, bool ortho, int resolution = 400) : mesh(makePlane(resolution, 2.0f)) {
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

UndoRecord onPicture(Scene& s, Mesh& m, BVH& bvh, Sculptor& sc, bool clay, int passes, float step = 0.2f) { // step: of the brush's usual spacing
    ScreenSculpt pic;
    const float r = kRadius * s.pixelsPerUnit();
    CHECK(pic.begin(s.v, s.depth, r));
    for (int pass = 0; pass < passes; ++pass)
        for (float t = -kHalfWay; t <= kHalfWay; t += kRadius * 0.15f * step) {
            const glm::vec2 at = s.pixel(s.n * glm::dot(s.on, s.n) + s.up * (pass % 2 ? -t : t));
            ScreenSculpt::Dab d;
            d.x = at.x, d.y = at.y, d.radius = r, d.strength = 0.5f, d.share = step, d.clay = clay;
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

// A slow pen's dabs lie closer (App::screenFirstSpacing): the stroke must not come out higher or lower for it.
TEST(screen_sculpt_height_does_not_depend_on_how_close_the_dabs_lie) {
    for (const bool clay : {false, true})
        for (const int passes : {1, 5}) {
            const float steps[] = {0.2f, 0.08f, 0.02f};
            float high[3], mesh = 0.0f;
            for (int k = 0; k < 3; ++k) {
                Scene s(0.0f, false);
                Mesh m = s.mesh;
                BVH bvh;
                bvh.build(m);
                Sculptor sc;
                onPicture(s, m, bvh, sc, clay, passes, steps[k]);
                high[k] = s.top(m);
                if (k == 0) mesh = onMesh(s, clay, passes);
            }
            std::printf("  %s, %d passes: %.4f radii high at the usual step, %.4f and %.4f with closer dabs, on the mesh %.4f\n", clay ? "Clay" : "Standard", passes, double(high[0] / kRadius),
                        double(high[1] / kRadius), double(high[2] / kRadius), double(mesh / kRadius));
            for (const float h : high) {
                CHECK(std::abs(h - high[0]) < 0.05f * high[0]);
                CHECK(std::abs(h - mesh) < 0.15f * mesh);
            }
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

// Overhangs, narrow walls and hidden sheets under the brush, ten strokes in a row each on the picture the last one left: no point
// may move farther than the picture did, and undo brings every one back. (A guard, not a reproduction: the rounded difference that
// once flung a single point of a 28M model away does not come up in this small scene. beyond() watches for it on any mesh.)
TEST(screen_sculpt_strokes_in_a_row_never_fling_a_point) {
    Scene s(0.0f, false, 1200); // (several points a pixel, as a heavy mesh has)
    Mesh& m = s.mesh;
    for (glm::vec3& p : m.positions) { // folds: some lean over the next
        const float a = glm::dot(p, s.side), b = glm::dot(p, s.up);
        const float fold = std::sin(a * 28.0f + 0.6f * std::sin(b * 5.0f));
        p += s.n * (0.05f * fold) + s.side * (0.05f * std::cos(a * 28.0f) * fold);
    }
    m.recomputeAllNormals();
    // Its depth buffer: every triangle, by hand.
    std::fill(s.depth.begin(), s.depth.end(), 1.0f);
    const glm::mat4 vp = s.v.proj * s.v.view;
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
                float& d = s.depth[size_t(y) * kSize + size_t(x)];
                d = std::min(d, u * q[0].z + v * q[1].z + (1.0f - u - v) * q[2].z);
            }
    }
    BVH bvh;
    bvh.build(m);
    Sculptor sc;
    UndoStack undo;
    std::vector<std::vector<glm::vec3>> before;
    ScreenSculpt::Scratch scratch;
    std::vector<ScreenSculpt> pics(10);
    const float r = kRadius * s.pixelsPerUnit();
    for (size_t k = 0; k < pics.size(); ++k) {
        if (k == 0) CHECK(pics[0].begin(s.v, s.depth, r));
        else pics[k].beginOn(pics[k - 1], r);
        for (float t = -0.3f; t <= 0.3f; t += kRadius * 0.03f) {
            const glm::vec2 at = s.pixel(s.n * glm::dot(s.on, s.n) + s.side * t + s.up * (0.04f * float(k) - 0.2f));
            ScreenSculpt::Dab d;
            d.x = at.x, d.y = at.y, d.radius = r, d.strength = 1.0f, d.share = 0.5f, d.clay = k % 3 == 2;
            pics[k].dab(d);
        }
        std::vector<uint32_t> points;
        std::vector<glm::vec3> moves;
        pics[k].lay(m, scratch, points, moves);
        CHECK(!points.empty());
        CHECK(pics[k].beyond() == 0);
        float far = 0.0f;
        for (const glm::vec3& d : moves) far = std::max(far, glm::length(d));
        CHECK(far < kRadius); // (a stroke never lifts anything by more than its radius)
        before.push_back(m.positions);
        CHECK(sc.beginStroke(m, "Sculpt"));
        sc.moveVertices(m, bvh, points, moves);
        undo.push(sc.endStroke());
    }
    CHECK(undo.undoCount() == pics.size());
    for (size_t k = pics.size(); k-- > 0;) {
        CHECK(undo.undo(m, bvh));
        CHECK(std::memcmp(m.positions.data(), before[k].data(), before[k].size() * sizeof(glm::vec3)) == 0);
    }
}

// A stroke that runs along the border of the view: what lies beyond it stays, so the stroke must fade out before it, not end in a cliff.
TEST(screen_sculpt_fades_out_at_the_border_of_the_view) {
    Scene s(0.0f, false, 800);
    Mesh& m = s.mesh;
    const std::vector<glm::vec3> was = m.positions;
    ScreenSculpt pic;
    const float r = kRadius * s.pixelsPerUnit();
    CHECK(pic.begin(s.v, s.depth, r));
    bool any = false;
    for (float t = 0.3f; t <= 0.7f; t += 0.01f) {
        ScreenSculpt::Dab d;
        d.x = t * float(kSize), d.y = 0.3f * r, d.radius = r, d.strength = 1.0f, d.share = 0.3f;
        any = pic.dab(d) || any;
    }
    CHECK(any);
    std::vector<uint32_t> points;
    std::vector<glm::vec3> moves;
    ScreenSculpt::Scratch scratch;
    pic.lay(m, scratch, points, moves);
    std::vector<float> way(m.positions.size(), 0.0f);
    float most = 0.0f, step = 0.0f;
    for (size_t k = 0; k < points.size(); ++k) way[points[k]] = glm::length(moves[k]), most = std::max(most, way[points[k]]);
    for (const glm::uvec3& t : m.triangles)
        for (int k = 0; k < 3; ++k) step = std::max(step, std::abs(way[t[k]] - way[t[(k + 1) % 3]]));
    std::printf("  %.4f radii high, the longest step between neighbours %.4f\n", double(most / kRadius), double(step / kRadius));
    CHECK(step < 0.1f * kRadius); // (0.07: it falls over a fifth of the radius, as at a fold; cut off at the border it would be 0.2)
}

// The mesh must not show the pixels the stroke was drawn on: along a flank the way from point to point changes evenly.
TEST(screen_sculpt_leaves_no_pixel_grid_on_the_mesh) {
    Scene s(0.0f, false, 1600); // (several points a pixel)
    Mesh& m = s.mesh;
    const std::vector<glm::vec3> was = m.positions;
    ScreenSculpt pic;
    const float r = kRadius * s.pixelsPerUnit();
    CHECK(pic.begin(s.v, s.depth, r));
    ScreenSculpt::Dab d;
    d.x = d.y = 0.5f * float(kSize), d.radius = r, d.strength = 1.0f, d.share = 1.0f;
    CHECK(pic.dab(d));
    std::vector<uint32_t> points;
    std::vector<glm::vec3> moves;
    ScreenSculpt::Scratch scratch;
    pic.lay(m, scratch, points, moves);
    std::vector<float> way(m.positions.size(), 0.0f);
    float most = 0.0f;
    for (size_t k = 0; k < points.size(); ++k) way[points[k]] = glm::length(moves[k]), most = std::max(most, way[points[k]]);
    // The slope over an edge against the mean slope over the edges around it, on the flank.
    double off = 0.0, all = 0.0;
    size_t n = 0;
    for (size_t i = 0; i < way.size(); ++i) {
        if (way[i] < 0.3f * most || way[i] > 0.7f * most) continue;
        float mean = 0.0f, count = 0.0f, steep = 0.0f;
        for (uint32_t j : m.neighbors(uint32_t(i))) mean += way[j], count += 1.0f, steep = std::max(steep, std::abs(way[j] - way[i]));
        if (count < 6.0f) continue;
        off += std::abs(double(mean / count - way[i])), all += double(steep), ++n;
    }
    std::printf("  %zu points on the flank, a point off its neighbours' mean by %.4f of the step between them\n", n, off / all);
    CHECK(n > 1000);
    CHECK(off < 0.02 * all);
}
