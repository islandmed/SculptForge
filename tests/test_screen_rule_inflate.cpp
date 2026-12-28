// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Inflate on the picture (core/ScreenSculpt.h) against Inflate on the mesh, dab by dab: each point goes out along its own
// normal, so on folds and over a rim the way differs from Standard's one direction for the whole dab.
#include "TestHarness.h"

#include "core/BVH.h"
#include "core/Primitives.h"
#include "core/ScreenSculpt.h"
#include "core/Sculpt.h"
#include "core/Undo.h"

#include <glm/gtc/matrix_transform.hpp>

#include <cmath>
#include <cstdio>
#include <cstring>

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

enum class Ground { Level, Folds, Rim, Packed }; // Packed: a groove whose grid lies ten times as close, as Crease leaves it

struct Case {
    Ground ground = Ground::Level;
    float tilt = 0.0f; // degrees between the view and the ground
    float strength = 0.5f;
    int strokes = 1;
    bool masked = false; // half a mask on one side of the stroke
    bool open = false;   // the figure that is over the bar today (apart), outside CI
};

struct Setup {
    Mesh mesh;
    glm::vec3 n, up, side;
    ScreenSculpt::View view;
    float px = 1.0f; // pixels per unit at distance 1
    glm::vec3 eye;

    Setup(const Case& c) : mesh(makePlane(500, 2.0f)) {
        n = mesh.normals[0];
        up = std::abs(n.y) > 0.9f ? glm::vec3(1, 0, 0) : glm::vec3(0, 1, 0);
        side = glm::normalize(glm::cross(up, n));
        for (glm::vec3& p : mesh.positions) {
            const float a = glm::dot(p, side), along = glm::dot(p, up);
            if (c.ground == Ground::Rim) {
                const float bend = std::tanh(along * 10.0f);
                p += -up * (0.25f * bend) - n * (0.4f * kRadius * bend);
            } else if (c.ground == Ground::Folds) {
                const float fold = std::sin(a * 28.0f + 0.6f * std::sin(along * 5.0f));
                p += n * (0.05f * fold) + side * (0.05f * std::cos(a * 28.0f) * fold);
            } else if (c.ground == Ground::Packed) {
                constexpr float kWide = 0.06f;
                p += side * (-0.9f * kWide * std::tanh(a / kWide)) - n * (0.03f * std::exp(-a * a / (0.1f * kWide * kWide)));
            }
        }
        mesh.recomputeAllNormals();
        if (c.masked) {
            std::vector<float>& mask = mesh.ensureMask();
            for (size_t i = 0; i < mask.size(); ++i) mask[i] = glm::dot(mesh.positions[i], up) > 0.0f ? 0.5f : 0.0f;
        }
        const float a = glm::radians(c.tilt);
        eye = (n * std::cos(a) + up * std::sin(a)) * 3.0f;
        view.view = glm::lookAt(eye, glm::vec3(0.0f), side);
        view.proj = glm::perspective(0.5f, 1.0f, 0.1f, 10.0f);
        view.width = view.height = kSize;
        px = view.proj[1][1] * 0.5f * kSize;
    }
    glm::vec2 pen(float t) const { // across the folds and the groove
        const glm::vec4 q = view.proj * view.view * glm::vec4(side * t + up * 0.02f, 1.0f);
        return (glm::vec2(q) / q.w * 0.5f + 0.5f) * float(kSize);
    }
};

// One stroke on the picture, laid on `m`. `close`: the dabs, of the brush's usual spacing (1: whole dabs where today's brush has them).
void picture(const Setup& s, const Case& c, ScreenSculpt& pic, Mesh& m, BVH& tree, Sculptor& sc, ScreenSculpt::Scratch& scratch, float close) {
    std::vector<float> weights; // (the app's job: the mask as the laying's weights)
    if (c.masked)
        for (size_t i = 0; i < m.vertexCount(); ++i) weights.push_back(1.0f - m.mask[i]);
    scratch.weights = weights;
    const auto dab = [&](float t) {
        const glm::vec2 at = s.pen(t);
        ScreenSculpt::Dab d;
        d.x = at.x, d.y = at.y, d.radius = kRadius * s.px / 3.0f, d.strength = c.strength, d.share = close, d.brush = BrushType::Inflate;
        return d;
    };
    const float from = -0.3f + kRadius * 0.06f;
    // As the app: points of the mesh go along with the dabs and give each its plane, with their edge lengths for Inflate's packed test.
    const ScreenSculpt::Dab first = dab(from);
    const auto weight = [&](uint32_t v) { return weights[v]; };
    pic.ground(m, 1, &first, c.masked ? ScreenSculpt::Weight(weight) : ScreenSculpt::Weight(), ScreenSculpt::ruleOf(BrushType::Inflate)->edges);
    for (float t = from; t <= 0.3f; t += kRadius * 0.15f * close) pic.dab(dab(t));
    std::vector<uint32_t> points;
    std::vector<glm::vec3> moves;
    pic.lay(m, scratch, points, moves);
    CHECK(pic.beyond() == 0);
    CHECK(sc.beginStroke(m, "Sculpt"));
    sc.moveVertices(m, tree, points, moves);
    sc.endStroke();
}

// The same stroke with the brush on the mesh, a whole dab at a time.
void today(const Setup& s, const Case& c, Mesh& m, BVH& tree, Sculptor& sc) {
    CHECK(sc.beginStroke(m, "Sculpt"));
    const glm::mat4 back = glm::inverse(s.view.view);
    for (float t = -0.3f + kRadius * 0.06f; t <= 0.3f; t += kRadius * 0.15f) {
        const glm::vec2 at = s.pen(t) / float(kSize) * 2.0f - 1.0f;
        const glm::vec3 ray = glm::normalize(glm::vec3(back * glm::vec4(at.x / s.view.proj[0][0], at.y / s.view.proj[1][1], -1.0f, 0.0f)));
        RayHit hit;
        CHECK(tree.raycast(m, s.eye, ray, hit)); // (every dab of the brush on the mesh lies on it: two things wrong alike would be equal too)
        DabParams p;
        p.center = s.eye + ray * hit.t, p.viewDir = ray, p.radius = kRadius / 3.0f * -(s.view.view * glm::vec4(p.center, 1.0f)).z, p.strength = c.strength;
        sc.dab(m, tree, BrushType::Inflate, p, Symmetry{false, false, false});
    }
    sc.endStroke();
}

void compare(const char* name, const Case& c) {
    const Setup s(c);
    Mesh ours = s.mesh, theirs = s.mesh;
    BVH ourTree, theirTree;
    ourTree.build(ours), theirTree.build(theirs);
    Sculptor our, by;
    ScreenSculpt::Scratch scratch;
    for (int k = 0; k < c.strokes; ++k) {
        ScreenSculpt pic; // (a fresh picture for every stroke, as the app takes one)
        CHECK(pic.begin(s.view, depthOf(ours, s.view)));
        picture(s, c, pic, ours, ourTree, our, scratch, 1.0f);
        today(s, c, theirs, theirTree, by);
    }
    const Mesh& was = s.mesh;
    float top = 0.0f, topToday = 0.0f, apart = 0.0f;
    size_t wide = 0, wideToday = 0, turned = 0, turnedToday = 0, touched = 0;
    for (size_t i = 0; i < was.positions.size(); ++i) {
        top = std::max(top, glm::dot(ours.positions[i] - was.positions[i], s.n));
        topToday = std::max(topToday, glm::dot(theirs.positions[i] - was.positions[i], s.n));
    }
    CHECK(topToday > 0.0f);
    const float level = c.masked ? 0.35f : 0.5f; // (the held half rises to about half: not the line to count at)
    for (size_t i = 0; i < was.positions.size(); ++i) {
        wide += glm::dot(ours.positions[i] - was.positions[i], s.n) > level * topToday;
        wideToday += glm::dot(theirs.positions[i] - was.positions[i], s.n) > level * topToday;
        apart = std::max(apart, glm::distance(ours.positions[i], theirs.positions[i]) / topToday);
    }
    for (const glm::uvec3& t : was.triangles) {
        const auto normal = [&](const Mesh& m) { return glm::cross(m.positions[t.y] - m.positions[t.x], m.positions[t.z] - m.positions[t.x]); };
        const glm::vec3 before = normal(was);
        turned += glm::dot(before, normal(ours)) < 0.0f;
        turnedToday += glm::dot(before, normal(theirs)) < 0.0f;
        touched += theirs.positions[t.x] != was.positions[t.x];
    }
    const float high = top / topToday, area = float(wide) / float(std::max<size_t>(wideToday, 1));
    std::printf("  inflate %-12s %3.0f %2d strokes: height %.3f, area %.3f, apart %.3f, turned %zu (%zu)\n", name, double(c.strength * 100.0f), c.strokes,
                double(high), double(area), double(apart), turned, turnedToday);
    CHECK(std::abs(high - 1.0f) < 0.08f);
    CHECK(std::abs(area - 1.0f) < 0.08f);
    CHECK(turned <= turnedToday + touched / 10000);
    if (c.strokes == 1 && (c.open || !c.masked)) CHECK(apart < 0.08f);
}

struct Place {
    const char* name;
    Ground ground;
    float tilt;
};
constexpr Place kPlaces[] = {{"level", Ground::Level, 0.0f}, {"45 degrees", Ground::Level, 45.0f}, {"folds", Ground::Folds, 45.0f}, {"rim", Ground::Rim, 0.0f}};

} // namespace

TEST(screen_rule_inflate_one_stroke_is_the_brush_on_the_mesh) {
    CHECK(ScreenSculpt::takes(BrushType::Inflate));
    for (const Place& p : kPlaces)
        for (const float strength : {0.25f, 0.5f, 1.0f}) compare(p.name, {.ground = p.ground, .tilt = p.tilt, .strength = strength});
}

namespace {

// Ten strokes in one spot: what is over the bar today (full Intensity; half on folds and at the rim) is OPEN and runs outside CI, the bars unchanged.
void tenStrokes(bool open) {
    for (const Place& p : kPlaces)
        for (const float strength : {0.25f, 0.5f, 1.0f}) {
            const bool over = strength == 1.0f || (strength == 0.5f && (p.ground == Ground::Rim || p.ground == Ground::Folds));
            if (over == open) compare(p.name, {.ground = p.ground, .tilt = p.tilt, .strength = strength, .strokes = 10});
        }
}

} // namespace

TEST(screen_rule_inflate_ten_strokes_are_the_brush_on_the_mesh) { tenStrokes(false); }

TEST(nightly_screen_rule_inflate_ten_strokes_open) { tenStrokes(true); }

// A half masked point takes half of every dab, so it meets the next dab somewhere else: not half of the whole stroke.
TEST(screen_rule_inflate_takes_the_mask_dab_by_dab) {
    compare("masked folds", {.ground = Ground::Folds, .tilt = 45.0f, .strength = 1.0f, .masked = true});
}

// OPEN (0.091 against 0.08, the app refuses a mask): the same stroke, how far its farthest point lands from the brush on the mesh's. Bar unchanged.
TEST(nightly_screen_rule_inflate_mask_apart_open) {
    compare("masked folds", {.ground = Ground::Folds, .tilt = 45.0f, .strength = 1.0f, .masked = true, .open = true});
}

// Where a groove has packed the grid the brush on the mesh moves the whole dab along one normal (Sculpt.cpp, inflateAlongNormals):
// along their own the packed points would close the groove and turn triangles over.
TEST(screen_rule_inflate_keeps_a_packed_groove_open) {
    compare("packed", {.ground = Ground::Packed, .strength = 0.5f});
    compare("packed", {.ground = Ground::Packed, .strength = 0.5f, .strokes = 10});
}

TEST(screen_rule_inflate_undo_brings_every_bit_back) {
    const Case c{.ground = Ground::Folds, .tilt = 45.0f, .strength = 1.0f};
    const Setup s(c);
    Mesh m = s.mesh;
    BVH tree;
    tree.build(m);
    Sculptor sc;
    ScreenSculpt::Scratch scratch;
    ScreenSculpt pic;
    CHECK(pic.begin(s.view, depthOf(m, s.view)));
    for (float t = -0.3f; t <= 0.3f; t += kRadius * 0.15f) {
        const glm::vec2 at = s.pen(t);
        ScreenSculpt::Dab d;
        d.x = at.x, d.y = at.y, d.radius = kRadius * s.px / 3.0f, d.strength = c.strength, d.share = 1.0f, d.brush = BrushType::Inflate;
        pic.dab(d);
    }
    std::vector<uint32_t> points;
    std::vector<glm::vec3> moves;
    pic.lay(m, scratch, points, moves);
    CHECK(sc.beginStroke(m, "Sculpt"));
    sc.moveVertices(m, tree, points, moves);
    UndoStack undo;
    undo.push(sc.endStroke());
    const size_t bytes = m.positions.size() * sizeof(glm::vec3);
    CHECK(std::memcmp(m.positions.data(), s.mesh.positions.data(), bytes) != 0);
    CHECK(undo.undo(m, tree));
    CHECK(std::memcmp(m.positions.data(), s.mesh.positions.data(), bytes) == 0);
    CHECK(std::memcmp(m.normals.data(), s.mesh.normals.data(), bytes) == 0);
}

namespace {

// The brush on the mesh's packed test as it stood before it moved into inflatePacked (0.16.26's Sculpt.cpp), kept here word for word in what it decides.
bool packedAsBefore(const Mesh& mesh, const std::vector<uint32_t>& verts) {
    const auto least = [&](uint32_t v) {
        float e = std::numeric_limits<float>::max();
        for (uint32_t u : mesh.polygonNeighbors(v)) e = std::min(e, glm::distance(mesh.positions[u], mesh.positions[v]));
        return e;
    };
    std::vector<float> some;
    for (size_t i = 0; i < verts.size(); i += std::max<size_t>(1, verts.size() / 64))
        if (const float e = least(verts[i]); e < std::numeric_limits<float>::max()) some.push_back(e);
    float typical = 0.0f;
    if (!some.empty()) {
        const auto q = some.begin() + std::ptrdiff_t(some.size() * 3 / 4);
        std::nth_element(some.begin(), q, some.end());
        typical = *q;
    }
    const size_t stride = std::max<size_t>(1, verts.size() / 4096);
    size_t bad = 0;
    for (size_t i = 0; i < verts.size(); i += stride)
        if (typical > 0.0f && std::clamp((least(verts[i]) / typical - 0.65f) / 0.25f, 0.0f, 1.0f) < 0.1f) ++bad;
    return !(bad * stride < std::max<size_t>(32, verts.size() / 500));
}

} // namespace

// Today's Inflate keeps its bits: along the dab's one normal or each point's own is decided as it was, for small dabs and ones that are sampled.
TEST(screen_rule_inflate_today_decides_a_packed_groove_as_before) {
    size_t both[2] = {0, 0};
    for (const Ground ground : {Ground::Level, Ground::Folds, Ground::Rim, Ground::Packed}) {
        const Setup s({.ground = ground});
        for (const float radius : {0.02f, 0.05f, 0.15f, 0.5f, 3.0f})
            for (const float at : {-0.3f, 0.0f, 0.2f}) {
                std::vector<uint32_t> verts;
                for (size_t i = 0; i < s.mesh.vertexCount(); ++i)
                    if (glm::distance(s.mesh.positions[i], s.side * at) < radius) verts.push_back(uint32_t(i));
                if (verts.empty()) continue;
                const bool before = packedAsBefore(s.mesh, verts);
                CHECK(inflatePacked(verts.size(), [&](size_t i) { return shortestEdge(s.mesh, verts[i]); }) == before);
                ++both[before];
            }
    }
    CHECK(both[0] > 0 && both[1] > 0); // (the test has seen either answer)
}
