// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Strokes on the picture (core/ScreenSculpt.h) over a mask, over hidden faces and into a layer, against the same strokes with the brush on the
// mesh: what is masked or hidden keeps its place to the bit, what is half masked goes as far as it does today, undo gives everything back.
#include "TestHarness.h"

#include "core/BVH.h"
#include "core/Primitives.h"
#include "core/ScreenSculpt.h"
#include "core/ScreenSculptWeights.h"
#include "core/Sculpt.h"
#include "core/Stroke.h"
#include "core/Undo.h"

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>

using namespace sf;

namespace {

constexpr int kSize = 512;
constexpr float kRadius = 0.2f;

std::vector<float> depthOf(const Mesh& m, const ScreenSculpt::View& v) { // every triangle that shows, by hand
    std::vector<float> depth(size_t(kSize) * kSize, 1.0f);
    const glm::mat4 vp = v.proj * v.view;
    for (uint32_t tri = 0; tri < m.triangleCount(); ++tri) {
        if (m.triangleHidden(tri)) continue;
        const glm::uvec3& t = m.triangles[tri];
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

enum class Ground { Level, Folds, Rim };
// A mask that ends in a step, one that fades over a radius, one of a half everywhere; faces hidden beside the stroke, or where it goes; nothing.
enum class Over { Hard, Soft, Half, Hidden, HiddenAhead, Free };

struct Case {
    Ground ground = Ground::Level;
    Over over = Over::Hard;
    float tilt = 0.0f; // degrees between the view and the ground
    float strength = 0.5f;
    bool invert = false;
    BrushType brush = BrushType::Standard;
    int strokes = 1;
};

struct Scene {
    Mesh mesh;
    glm::vec3 n, up, side;
    ScreenSculpt::View view;
    glm::vec3 eye;
    float px = 1.0f; // pixels per unit at distance 1
};

Scene sceneOf(Ground ground, float tilt) {
    Scene s;
    s.mesh = makePlane(400, 2.0f);
    s.n = s.mesh.normals[0];
    s.up = std::abs(s.n.y) > 0.9f ? glm::vec3(1, 0, 0) : glm::vec3(0, 1, 0), s.side = glm::normalize(glm::cross(s.up, s.n));
    for (glm::vec3& p : s.mesh.positions) {
        const float a = glm::dot(p, s.side), b = glm::dot(p, s.up), bend = std::tanh(b * 10.0f), fold = std::sin(a * 28.0f + 0.6f * std::sin(b * 5.0f));
        if (ground == Ground::Rim) p += -s.up * (0.25f * bend) - s.n * (0.4f * kRadius * bend);
        if (ground == Ground::Folds) p += s.n * (0.05f * fold) + s.side * (0.05f * std::cos(a * 28.0f) * fold);
    }
    s.mesh.recomputeAllNormals();
    const float a = glm::radians(tilt);
    s.eye = (s.n * std::cos(a) + s.up * std::sin(a)) * 3.0f;
    s.view.view = glm::lookAt(s.eye, glm::vec3(0.0f), s.side);
    s.view.proj = glm::perspective(0.5f, 1.0f, 0.1f, 10.0f);
    s.view.width = s.view.height = kSize;
    s.px = s.view.proj[1][1] * 0.5f * kSize;
    return s;
}

// A mask: the far half of the stroke's way, from its middle on.
void cover(Scene& s, Over over) {
    Mesh& m = s.mesh;
    if (over == Over::Free) return;
    if (over == Over::Hidden || over == Over::HiddenAhead) {
        // (beside it: from 0.3 radii off the pen's way on)
        m.hidden.assign(m.triangleCount(), 0);
        for (uint32_t t = 0; t < m.triangleCount(); ++t) {
            const glm::vec3& p = m.positions[m.triangles[t].x];
            m.hidden[t] = over == Over::Hidden ? glm::dot(p, s.up) > 0.02f + 0.3f * kRadius : glm::dot(p, s.side) > 0.0f;
        }
        return;
    }
    std::vector<float>& mask = m.ensureMask();
    for (uint32_t v = 0; v < m.vertexCount(); ++v) {
        const float a = glm::dot(m.positions[v], s.side), t = std::clamp(a / kRadius + 0.5f, 0.0f, 1.0f);
        mask[v] = over == Over::Half ? 0.5f : over == Over::Hard ? (a > 0.0f ? 1.0f : 0.0f) : t * t * (3.0f - 2.0f * t);
    }
}

glm::vec2 penAt(const Scene& s, float t) {
    const glm::vec4 q = s.view.proj * s.view.view * glm::vec4(s.side * t + s.up * 0.02f, 1.0f);
    return (glm::vec2(q) / q.w * 0.5f + 0.5f) * float(kSize);
}

// The stroke on the picture of `m`, laid on it through the stroke's own undo record.
UndoRecord onPicture(const Scene& s, Mesh& m, BVH& tree, Sculptor& sc, const Case& c, int layer = -1) {
    ScreenSculpt pic;
    ScreenSculpt::Scratch scratch;
    CHECK(pic.begin(s.view, depthOf(m, s.view)));
    for (float t = -0.3f; t <= 0.3f; t += kRadius * 0.15f) { // (whole dabs, where the brush on the mesh has its own)
        const glm::vec2 at = penAt(s, t);
        ScreenSculpt::Dab d;
        d.x = at.x, d.y = at.y, d.radius = kRadius * s.px / 3.0f, d.strength = c.strength, d.invert = c.invert, d.brush = c.brush;
        pic.dab(d);
    }
    std::vector<uint32_t> points;
    std::vector<glm::vec3> moves;
    PictureWeights weights;
    weights.begin(m);
    scratch.weights = weights.list();
    pic.lay(m, scratch, points, moves);
    CHECK(pic.beyond() == 0);
    CHECK(!points.empty());
    CHECK(sc.beginStroke(m, "Sculpt", layer));
    sc.moveVertices(m, tree, points, moves);
    return sc.endStroke();
}

void onMesh(const Scene& s, Mesh& m, BVH& tree, Sculptor& sc, const Case& c) {
    CHECK(sc.beginStroke(m, "Sculpt"));
    const glm::mat4 back = glm::inverse(s.view.view);
    for (float t = -0.3f; t <= 0.3f; t += kRadius * 0.15f) {
        // (over the hidden half the pen is off the surface: there the app takes the nearest place within the brush, as the picture does)
        glm::vec3 ray(0.0f);
        const auto castAt = [&](float x, float y, RayHit& h) {
            const glm::vec2 at = glm::vec2(x, y) / float(kSize) * 2.0f - 1.0f;
            ray = glm::normalize(glm::vec3(back * glm::vec4(at.x / s.view.proj[0][0], at.y / s.view.proj[1][1], -1.0f, 0.0f)));
            return tree.raycast(m, s.eye, ray, h);
        };
        const glm::vec2 at = penAt(s, t);
        RayHit hit;
        if (!pickNearCursor(at.x, at.y, kRadius * s.px / 3.0f, castAt, hit)) continue;
        ray = glm::normalize(hit.position - s.eye);
        DabParams p;
        p.center = hit.position, p.viewDir = ray, p.radius = kRadius / 3.0f * -(s.view.view * glm::vec4(p.center, 1.0f)).z, p.strength = c.strength, p.invert = c.invert;
        sc.dab(m, tree, c.brush, p, Symmetry{false, false, false});
    }
    sc.endStroke();
}

void compare(const Case& c) {
    Scene s = sceneOf(c.ground, c.tilt);
    cover(s, c.over);
    const Mesh was = s.mesh;
    Mesh ours = was, today = was;
    BVH ourTree, todayTree;
    ourTree.build(ours), todayTree.build(today);
    Sculptor our, by;
    for (int k = 0; k < c.strokes; ++k) {
        const std::vector<glm::vec3> before = ours.positions;
        UndoRecord r = onPicture(s, ours, ourTree, our, c);
        const std::vector<glm::vec3> after = ours.positions;
        r.positions.swapWith(ours.positions);
        CHECK(ours.positions == before); // undo, to the bit
        r.positions.swapWith(ours.positions);
        CHECK(ours.positions == after);
        onMesh(s, today, todayTree, by, c);
    }
    size_t held = 0, heldMoved = 0;
    float out = 0.0f, in = 0.0f;
    for (uint32_t i = 0; i < was.vertexCount(); ++i) {
        if (vertexInfluence(was, i) <= 0.0f) {
            ++held, heldMoved += ours.positions[i] != was.positions[i];
            CHECK(today.positions[i] == was.positions[i]);
        }
        const float d = glm::dot(today.positions[i] - was.positions[i], s.n);
        out = std::max(out, d), in = std::max(in, -d);
    }
    const float sign = in > out ? -1.0f : 1.0f, topToday = std::max(in, out);
    float top = 0.0f, apart = 0.0f, area = 0.0f, areaToday = 0.0f;
    for (uint32_t i = 0; i < was.vertexCount(); ++i) {
        const float x = sign * glm::dot(ours.positions[i] - was.positions[i], s.n), y = sign * glm::dot(today.positions[i] - was.positions[i], s.n);
        top = std::max(top, x), apart = std::max(apart, glm::distance(ours.positions[i], today.positions[i]) / topToday);
        area += x > 0.5f * topToday, areaToday += y > 0.5f * topToday;
    }
    size_t turned = 0, turnedToday = 0, touched = 0;
    for (const glm::uvec3& t : was.triangles) {
        const auto normal = [&](const Mesh& m) { return glm::cross(m.positions[t.y] - m.positions[t.x], m.positions[t.z] - m.positions[t.x]); };
        for (int k = 0; k < 3; ++k)
            if (today.positions[t[k]] != was.positions[t[k]]) { ++touched; break; }
        turned += glm::dot(normal(was), normal(ours)) < 0.0f, turnedToday += glm::dot(normal(was), normal(today)) < 0.0f;
    }
    static const char* const kGround[] = {"level", "folds", "rim"};
    static const char* const kOver[] = {"hard mask", "soft mask", "half mask", "hidden", "ahead", "free"};
    std::printf("  %-8s %-5s %-9s %2.0f deg %s %3.0f, %d strokes: height %.3f, area %.3f, apart %.3f | held %zu, of them moved %zu | turned %zu (%zu) | %.2f radii\n", brushName(c.brush), kGround[int(c.ground)],
                kOver[int(c.over)], double(c.tilt), c.invert ? "carved" : "raised", double(c.strength * 100.0f), c.strokes, double(top / topToday), double(area / std::max(areaToday, 1.0f)), double(apart), held, heldMoved,
                turned, turnedToday, double(topToday / kRadius));
    std::fflush(stdout);
    if (c.over == Over::Free) return; // (to read the others by; other tests judge it)
    CHECK((c.over == Over::Half) == (held == 0));
    CHECK(heldMoved == 0);
    if (c.over == Over::HiddenAhead) return;
    CHECK(topToday > 0.02f * kRadius);
    CHECK(std::abs(top / topToday - 1.0f) < 0.08f);
    CHECK(std::abs(area / std::max(areaToday, 1.0f) - 1.0f) < 0.08f);
    CHECK(apart < (c.strokes > 1 ? 0.12f : 0.08f));
    CHECK(turned <= turnedToday + touched / 10000); // (single triangles don't decide: one in ten thousand of those the stroke touches)
}

void everyGround(Over over, BrushType brush) {
    for (const Ground ground : {Ground::Level, Ground::Folds, Ground::Rim})
        for (const float tilt : {0.0f, 45.0f}) compare({.ground = ground, .over = over, .tilt = tilt, .brush = brush});
}

} // namespace

TEST(screen_sculpt_standard_keeps_to_the_mask) {
    for (const Over over : {Over::Hard, Over::Soft, Over::Half}) everyGround(over, BrushType::Standard);
}

// Clay goes toward a plane: a half masked point must take half of every dab, not half of the way in all.
TEST(screen_sculpt_clay_keeps_to_the_mask) {
    for (const Over over : {Over::Free, Over::Hard, Over::Soft, Over::Half}) everyGround(over, BrushType::Clay);
}

TEST(screen_sculpt_keeps_hidden_faces_where_they_are) {
    for (const BrushType brush : {BrushType::Standard, BrushType::Clay}) everyGround(Over::Hidden, brush);
    // Into the hidden half: past its edge both take the nearest place that shows, each in its own way, as at any outline. Only what is held is judged.
    for (const BrushType brush : {BrushType::Standard, BrushType::Clay}) compare({.over = Over::HiddenAhead, .brush = brush});
}

TEST(screen_sculpt_mask_light_strong_carved_and_ten_times) {
    compare({.ground = Ground::Folds, .over = Over::Free, .tilt = 45.0f, .strokes = 10});
    for (const Over over : {Over::Soft, Over::Hidden}) {
        for (const float strength : {0.25f, 1.0f})
            for (const bool invert : {false, true}) compare({.ground = Ground::Folds, .over = over, .tilt = 45.0f, .strength = strength, .invert = invert});
        compare({.ground = Ground::Folds, .over = over, .tilt = 45.0f, .strokes = 10});
    }
}

// Into the active layer, whatever its weight: the mesh as without layers, the base and the other layer untouched, undo to the bit.
TEST(screen_sculpt_writes_the_active_layer) {
    for (const float weight : {1.0f, 0.5f, -0.5f}) {
        const Case c{.ground = Ground::Folds, .tilt = 45.0f};
        Scene s = sceneOf(c.ground, c.tilt);
        cover(s, Over::Soft);
        Mesh plain = s.mesh, layered = s.mesh;
        const int other = layered.addLayer("Other"), layer = layered.addLayer("Active");
        for (uint32_t v = 0; v < layered.vertexCount(); ++v) layered.layers[size_t(other)].delta[v] = s.n * (0.01f * std::sin(float(v % 97)));
        layered.layers[size_t(other)].weight = 0.7f;
        layered.layers[size_t(layer)].weight = weight;
        layered.evaluateAll();
        layered.recomputeAllNormals();
        plain.positions = layered.positions;
        plain.recomputeAllNormals();
        const Mesh was = layered;
        BVH plainTree, tree;
        plainTree.build(plain), tree.build(layered);
        Sculptor a, b;
        onPicture(s, plain, plainTree, a, c);
        UndoRecord r = onPicture(s, layered, tree, b, c, layer);
        CHECK(r.layer == layer);
        CHECK(layered.positions == plain.positions);
        CHECK(layered.base == was.base);
        CHECK(layered.layers[size_t(other)].delta == was.layers[size_t(other)].delta);
        Mesh again = layered;
        again.evaluateAll();
        float off = 0.0f;
        for (uint32_t v = 0; v < again.vertexCount(); ++v) off = std::max(off, glm::distance(again.positions[v], layered.positions[v]));
        std::printf("  layer at %.1f: the stack is %.2g from what is shown\n", double(weight), double(off));
        CHECK(off < 1e-5f);
        r.positions.swapWith(layered.layers[size_t(layer)].delta);
        CHECK(layered.layers[size_t(layer)].delta == was.layers[size_t(layer)].delta);
    }
}

// What the brush on the mesh does with points that may not move: a masked one counts in the dab's plane, a hidden one doesn't. Seen on one dab whose far
// half rises to a ramp in one mesh and not in the other: where that half is hidden the near half moves the same to the bit, where it is masked it doesn't.
TEST(screen_sculpt_hidden_points_are_not_in_the_plane_masked_ones_are) {
    for (const BrushType brush : {BrushType::Standard, BrushType::Clay})
        for (const Over over : {Over::HiddenAhead, Over::Hard}) {
            std::vector<glm::vec3> way[2];
            const Case c{.over = over, .brush = brush};
            size_t near = 0;
            float top = 0.0f, apart = 0.0f;
            for (int k = 0; k < 2; ++k) {
                Scene s = sceneOf(Ground::Level, 0.0f);
                for (glm::vec3& p : s.mesh.positions)
                    if (k == 1) p += s.n * std::max(0.0f, glm::dot(p, s.side) - 0.1f * kRadius);
                s.mesh.recomputeAllNormals();
                cover(s, over);
                const Mesh was = s.mesh;
                BVH tree;
                tree.build(s.mesh);
                Sculptor sc;
                CHECK(sc.beginStroke(s.mesh, "Sculpt"));
                DabParams p;
                p.center = s.side * (-0.05f * kRadius), p.viewDir = -s.n, p.radius = kRadius, p.strength = 0.5f;
                sc.dab(s.mesh, tree, c.brush, p, Symmetry{false, false, false});
                sc.endStroke();
                way[k].assign(was.vertexCount(), glm::vec3(0.0f));
                for (uint32_t v = 0; v < was.vertexCount(); ++v)
                    if (glm::dot(was.positions[v], s.side) < 0.0f) way[k][v] = s.mesh.positions[v] - was.positions[v];
            }
            for (size_t v = 0; v < way[0].size(); ++v) near += way[0][v] != glm::vec3(0.0f), top = std::max(top, glm::length(way[0][v])), apart = std::max(apart, glm::distance(way[0][v], way[1][v]));
            std::printf("  %s, the far half %s: %zu points moved, %.5f at most, %.6f apart for a ramp there\n", brushName(brush), over == Over::HiddenAhead ? "hidden" : "masked", near, double(top), double(apart));
            CHECK(near > 100);
            CHECK((apart == 0.0f) == (over == Over::HiddenAhead));
        }
}
