// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Guides changed after they were drawn (core/GuideEdit.h): pulled with a falloff, pushed onto hard edges, joined.
#include "TestHarness.h"

#include "core/BVH.h"
#include "core/Commands.h"
#include "core/GuideEdit.h"
#include "core/QRemeshGuides.h"
#include "core/RingGuides.h"
#include "core/Symmetry.h"

#include <cmath>

using namespace sf;
using glm::vec3;

namespace {

constexpr float kPi = 3.14159265f;
constexpr float kRadius = 0.5f;

struct Scene {
    Mesh mesh;
    BVH bvh;
    void finish() {
        mesh.rebuildTopology();
        mesh.recomputeAllNormals();
        bvh.build(mesh);
    }
};

// A drum about the y axis at x: from y -1 to 1, flat ends of rings, a rim of 90 degrees (or cut off by `bevel` in steps).
void addDrum(Mesh& m, float x, float bevel = 0.0f) {
    std::vector<std::pair<float, float>> outline; // (radius, y), from the middle of the bottom to the middle of the top
    for (int i = 1; i <= 12; ++i) outline.push_back({(kRadius - bevel) * float(i) / 12.0f, -1.0f});
    if (bevel > 0.0f)
        for (int i = 1; i <= 4; ++i) {
            const float a = 0.5f * kPi * float(i) / 4.0f;
            outline.push_back({kRadius - bevel + bevel * std::sin(a), -1.0f + bevel - bevel * std::cos(a)});
        }
    const size_t half = outline.size();
    for (int i = 1; i < 60; ++i) outline.push_back({kRadius, glm::mix(outline[half - 1].second, -outline[half - 1].second, float(i) / 60.0f)});
    for (size_t i = half; i-- > 0;) outline.push_back({outline[i].first, -outline[i].second});
    constexpr int kAround = 96;
    const uint32_t base = uint32_t(m.positions.size());
    for (const auto& [r, y] : outline)
        for (int k = 0; k < kAround; ++k) {
            const float a = 2.0f * kPi * float(k) / float(kAround);
            m.positions.push_back({x + r * std::cos(a), y, r * std::sin(a)});
        }
    const uint32_t low = uint32_t(m.positions.size()), high = low + 1;
    m.positions.push_back({x, -1, 0});
    m.positions.push_back({x, 1, 0});
    auto at = [&](size_t i, int k) { return base + uint32_t(i) * uint32_t(kAround) + uint32_t(k % kAround); };
    for (int k = 0; k < kAround; ++k) {
        m.triangles.push_back({low, at(0, k), at(0, k + 1)});
        m.triangles.push_back({high, at(outline.size() - 1, k + 1), at(outline.size() - 1, k)});
        for (size_t i = 0; i + 1 < outline.size(); ++i) {
            m.triangles.push_back({at(i, k), at(i + 1, k), at(i + 1, k + 1)});
            m.triangles.push_back({at(i, k), at(i + 1, k + 1), at(i, k + 1)});
        }
    }
}

vec3 side(float degrees, float y, float x = 0.0f) {
    const float a = degrees * kPi / 180.0f;
    return {x + kRadius * std::cos(a), y, kRadius * std::sin(a)};
}

std::vector<vec3> arc(float from, float to, float y, float x = 0.0f, float shake = 0.0f) {
    std::vector<vec3> out;
    for (int i = 0; i <= 90; ++i) {
        const float t = float(i) / 90.0f;
        out.push_back(side(glm::mix(from, to, t), y + shake * (std::sin(t * 23.0f) + 0.5f * std::sin(t * 71.0f)) / 1.5f, x));
    }
    return out;
}

const Symmetry kNoMirror{false, false, false}, kMirrorX{true, false, false};

size_t nearestPoint(const QRemeshGuide& g, vec3 p) {
    size_t best = 0;
    for (size_t i = 1; i < g.points.size(); ++i)
        if (glm::length(g.points[i] - p) < glm::length(g.points[best] - p)) best = i;
    return best;
}

float nearestDistance(const QRemeshGuide& g, vec3 p) { return glm::length(g.points[nearestPoint(g, p)] - p); }

} // namespace

TEST(guide_edit_low_falloff_makes_a_v_high_moves_it_all) {
    Scene s;
    addDrum(s.mesh, 0.0f);
    s.finish();
    std::vector<QRemeshGuide> guides;
    CHECK(addQRemeshGuide(guides, s.mesh, s.bvh, arc(0, 360, 0.0f), kNoMirror) == 1);
    CHECK(guides[0].closed);
    const size_t at = nearestPoint(guides[0], side(90, 0));
    const std::vector<float> w = guideFalloff(guides[0], at, 0.3f);
    CHECK(w[at] == 1.0f && w[nearestPoint(guides[0], side(270, 0))] == 0.0f);

    const std::vector<QRemeshGuide> v = dragGuide(guides, s.mesh, s.bvh, 0, at, {0, -0.4f, 0}, 0.3f, kNoMirror);
    CHECK(nearestDistance(v[0], side(90, -0.4f)) < 0.01f);
    CHECK(v[0].closed);
    float back = 0.0f, most = 0.0f, widest = 0.0f;
    for (size_t i = 0; i < v[0].points.size(); ++i) {
        const vec3 p = v[0].points[i];
        if (p.z < 0.0f) back = std::max(back, std::abs(p.y));
        most = std::min(most, p.y);
        CHECK(std::abs(std::hypot(p.x, p.z) - kRadius) < 0.005f); // on the surface
        widest = std::max(widest, glm::length(v[0].points[(i + 1) % v[0].points.size()] - p));
    }
    CHECK(back < 1e-4f && most > -0.41f);
    CHECK(widest < 0.03f); // no gap where it was stretched

    const std::vector<QRemeshGuide> all = dragGuide(guides, s.mesh, s.bvh, 0, at, {0, -0.4f, 0}, 1.0f, kNoMirror);
    for (const vec3& p : all[0].points) CHECK(std::abs(p.y + 0.4f) < 0.005f);
    CHECK(dragGuide(guides, s.mesh, s.bvh, 7, 0, {0, 1, 0}, 1.0f, kNoMirror).size() == 1); // (no such guide)
}

TEST(guide_edit_small_curves_on_a_big_figure) { // an eye, a nail and the side of the nose, in cm on a plate 166 high
    Scene s;
    constexpr int kN = 200;
    for (int j = 0; j <= kN; ++j)
        for (int i = 0; i <= kN; ++i) s.mesh.positions.push_back({-50.0f + 0.5f * float(i), 0.83f * float(j), 0.0f});
    for (uint32_t j = 0; j < kN; ++j)
        for (uint32_t i = 0; i < kN; ++i) {
            const uint32_t a = j * (kN + 1) + i;
            s.mesh.triangles.push_back({a, a + 1, a + kN + 2});
            s.mesh.triangles.push_back({a, a + kN + 2, a + kN + 1});
        }
    s.finish();
    auto add = [&](auto at) {
        std::vector<vec3> path;
        for (int i = 0; i <= 60; ++i) path.push_back(at(float(i) / 60.0f));
        std::vector<QRemeshGuide> guides;
        addQRemeshGuide(guides, s.mesh, s.bvh, path, kMirrorX);
        return guides;
    };
    const auto nail = add([](float t) { return vec3(20.0f + 1.2f * t, 80.0f + 0.3f * std::sin(3.0f * t), 0); });
    CHECK(nail.size() == 2 && nail[0].points.size() > 12);
    const auto eye = add([](float t) { return vec3(3.2f + 1.5f * std::cos(6.2f * t), 150.0f + std::sin(6.2f * t), 0); });
    CHECK(eye.size() == 2 && eye[0].closed && eye[1].closed);
    const auto nose = add([](float t) { return vec3(0.8f, 144.0f + 5.0f * t, 0); });
    CHECK(nose.size() == 2); // both sides of the nose, though they are close
    const auto mouth = add([](float t) { return vec3(0.25f + 2.6f * std::cos(6.2f * t), 140.0f + 1.3f * std::sin(6.2f * t), 0); });
    CHECK(mouth.size() == 1 && mouth[0].closed); // one loop, drawn a little off the middle
    const auto dot = add([](float t) { return vec3(20.0f + 0.05f * t, 80.0f, 0); });
    CHECK(dot.empty());
}

TEST(guide_edit_mirrors) {
    Scene s;
    addDrum(s.mesh, -0.8f);
    addDrum(s.mesh, 0.8f);
    s.finish();
    std::vector<QRemeshGuide> guides;
    CHECK(addQRemeshGuide(guides, s.mesh, s.bvh, arc(0, 360, 0.2f, 0.8f), kMirrorX) == 2);
    const size_t at = nearestPoint(guides[0], side(60, 0.2f, 0.8f));
    std::vector<size_t> changed;
    const std::vector<QRemeshGuide> out = dragGuide(guides, s.mesh, s.bvh, 0, at, {0, 0.3f, 0}, 0.3f, kMirrorX, &changed);
    CHECK(changed.size() == 2);
    CHECK(nearestDistance(out[1], side(60, 0.5f, 0.8f) * vec3(-1, 1, 1)) < 0.015f);
    CHECK(dragGuide(guides, s.mesh, s.bvh, 0, at, {0, 0.3f, 0}, 0.3f, kNoMirror)[1].points == guides[1].points);

    // A loop across the mirror plane stays its own mirror image.
    Scene one;
    addDrum(one.mesh, 0.0f);
    one.finish();
    guides.clear();
    CHECK(addQRemeshGuide(guides, one.mesh, one.bvh, arc(0, 360, 0.0f), kMirrorX) == 1);
    const std::vector<QRemeshGuide> own =
        dragGuide(guides, one.mesh, one.bvh, 0, nearestPoint(guides[0], side(50, 0)), {0, 0.3f, 0}, 0.2f, kMirrorX);
    CHECK(nearestDistance(own[0], side(50, 0.3f)) < 0.02f);
    CHECK(nearestDistance(own[0], side(130, 0.3f)) < 0.02f);
}

TEST(guide_edit_pushes_a_shaky_line_onto_a_hard_edge) {
    Scene s;
    addDrum(s.mesh, 0.0f);
    s.finish();
    const float size = glm::length(s.mesh.bounds().extent());
    std::vector<QRemeshGuide> guides;
    CHECK(addQRemeshGuide(guides, s.mesh, s.bvh, arc(0, 360, 0.975f, 0.0f, 0.015f), kNoMirror) == 1);
    CHECK(guideToHardEdges(guides[0], s.mesh, s.bvh, 0.03f * size) > 0);
    CHECK(guides[0].closed && guides[0].points.size() > 50);
    float off = 0.0f;
    for (const vec3& p : guides[0].points) off = std::max({off, std::abs(p.y - 1.0f), std::abs(std::hypot(p.x, p.z) - kRadius)});
    std::printf("  farthest from the rim: %.5f of a drum 2 high\n", double(off));
    CHECK(off < 0.001f);

    // An open one, and one that is only partly near the edge: the rest keeps to its place.
    guides.clear();
    std::vector<vec3> dive = arc(0, 90, 0.98f);
    for (int i = 1; i <= 60; ++i) dive.push_back(side(90, 0.98f - 0.01f * float(i)));
    CHECK(addQRemeshGuide(guides, s.mesh, s.bvh, dive, kNoMirror) == 1);
    CHECK(guideToHardEdges(guides[0], s.mesh, s.bvh, 0.03f * size) > 0);
    CHECK(nearestDistance(guides[0], side(30, 1.0f)) < 0.01f);
    CHECK(nearestDistance(guides[0], side(90, 0.6f)) < 0.01f);
    // Nothing near: untouched, on a round side that bends everywhere alike too.
    guides.clear();
    CHECK(addQRemeshGuide(guides, s.mesh, s.bvh, arc(0, 360, 0.0f), kNoMirror) == 1);
    std::vector<vec3> lengthways;
    for (int i = 0; i <= 60; ++i) lengthways.push_back(side(20, -0.6f + 0.02f * float(i)));
    CHECK(addQRemeshGuide(guides, s.mesh, s.bvh, lengthways, kNoMirror) == 1);
    for (QRemeshGuide& g : guides) {
        const std::vector<vec3> before = g.points;
        CHECK(guideToHardEdges(g, s.mesh, s.bvh, 0.03f * size) == 0 && g.points == before);
    }
}

TEST(guide_edit_finds_the_middle_of_a_bevel) {
    Scene s;
    addDrum(s.mesh, 0.0f, 0.03f);
    s.finish();
    std::vector<QRemeshGuide> guides;
    CHECK(addQRemeshGuide(guides, s.mesh, s.bvh, arc(0, 360, 0.93f, 0.0f, 0.01f), kNoMirror) == 1);
    CHECK(guideToHardEdges(guides[0], s.mesh, s.bvh, 0.12f) > 0);
    const float mid = 0.03f * (1.0f - std::sqrt(0.5f)); // how far the bevel's middle lies in from the corner
    float off = 0.0f;
    for (const vec3& p : guides[0].points) off = std::max({off, std::abs(p.y - (1.0f - mid)), std::abs(std::hypot(p.x, p.z) - (kRadius - mid))});
    std::printf("  farthest from the bevel's middle: %.4f (bevel 0.03)\n", double(off));
    CHECK(off < 0.008f);
}

namespace {
// How much a loop wobbles: the mean turn from one point to the next, in degrees, beyond the one turn a loop has to make.
float wobble(const QRemeshGuide& g) {
    const size_t n = g.points.size();
    float sum = 0.0f;
    for (size_t i = 0; i < n; ++i) {
        const vec3 a = glm::normalize(g.points[(i + 1) % n] - g.points[i]), b = glm::normalize(g.points[(i + 2) % n] - g.points[(i + 1) % n]);
        sum += std::acos(std::clamp(glm::dot(a, b), -1.0f, 1.0f)) * 180.0f / kPi;
    }
    return (sum - 360.0f) / float(n);
}
} // namespace

TEST(guide_edit_soft_creases_on_a_bumpy_surface) {
    Scene s;
    addDrum(s.mesh, 0.0f, 0.06f);
    uint32_t seed = 7;
    for (vec3& p : s.mesh.positions)
        for (int k = 0; k < 3; ++k) seed = seed * 1664525u + 1013904223u, p[k] += 0.003f * (float(seed >> 16 & 0xffff) / 32768.0f - 1.0f);
    s.finish();
    std::vector<QRemeshGuide> guides;
    CHECK(addQRemeshGuide(guides, s.mesh, s.bvh, arc(0, 360, 0.92f, 0.0f, 0.01f), kNoMirror, 0.008f) == 1);
    const float drawn = wobble(guides[0]);
    for (const float reach : {0.02f, 0.05f, 0.1f}) { // the first less than a triangle
        QRemeshGuide g = guides[0];
        const int on = guideToHardEdges(g, s.mesh, s.bvh, reach);
        std::printf("  reach %.2f: %d of %zu on the edge, wobble %.1f (drawn %.1f)\n", double(reach), on, g.points.size(), double(wobble(g)), double(drawn));
        CHECK(wobble(g) < std::max(drawn * 1.3f, 5.0f));
    }
    // The bumps of the flat side are no edges.
    guides.clear();
    CHECK(addQRemeshGuide(guides, s.mesh, s.bvh, arc(0, 360, 0.0f), kNoMirror) == 1);
    for (const float reach : {0.02f, 0.05f, 0.1f}) {
        QRemeshGuide g = guides[0];
        CHECK(guideToHardEdges(g, s.mesh, s.bvh, reach, 30.0f) == 0);
    }
}

TEST(guide_edit_angle_decides_what_is_an_edge) { // a roof that turns by 40 degrees along x = 0
    Scene s;
    const float rise = std::tan(20.0f * kPi / 180.0f);
    for (int j = 0; j <= 50; ++j)
        for (int i = 0; i <= 50; ++i) {
            const float x = -1.0f + 0.04f * float(i);
            s.mesh.positions.push_back({x, -1.0f + 0.04f * float(j), -rise * std::abs(x)});
        }
    for (uint32_t j = 0; j < 50; ++j)
        for (uint32_t i = 0; i < 50; ++i) {
            const uint32_t a = j * 51 + i;
            s.mesh.triangles.push_back({a, a + 1, a + 52});
            s.mesh.triangles.push_back({a, a + 52, a + 51});
        }
    s.finish();
    std::vector<vec3> path;
    for (int i = 0; i <= 50; ++i) path.push_back({0.04f + 0.01f * std::sin(0.7f * float(i)), -0.8f + 0.032f * float(i), 0});
    std::vector<QRemeshGuide> guides;
    CHECK(addQRemeshGuide(guides, s.mesh, s.bvh, path, kNoMirror) == 1);
    QRemeshGuide g = guides[0];
    CHECK(guideToHardEdges(g, s.mesh, s.bvh, 0.1f, 50.0f) == 0);
    CHECK(guideToHardEdges(g, s.mesh, s.bvh, 0.1f, 30.0f) > 0);
    for (const vec3& p : g.points) CHECK(std::abs(p.x) < 0.002f);
}

TEST(guide_edit_relax) {
    Scene s;
    addDrum(s.mesh, -0.8f);
    addDrum(s.mesh, 0.8f);
    s.finish();
    std::vector<QRemeshGuide> guides;
    CHECK(addQRemeshGuide(guides, s.mesh, s.bvh, arc(0, 360, 0.0f, 0.8f, 0.02f), kMirrorX, 0.01f) == 2);
    const float before = wobble(guides[0]);
    std::vector<QRemeshGuide> out = guides;
    for (int i = 0; i < 5; ++i) out = relaxGuide(out, s.mesh, s.bvh, 0, 0, 1.0f, 4, kMirrorX);
    std::printf("  wobble %.2f, relaxed %.2f\n", double(before), double(wobble(out[0])));
    CHECK(wobble(out[0]) < 0.35f * before && wobble(out[1]) < 0.35f * before);
    for (const vec3& p : out[0].points) CHECK(std::abs(std::hypot(p.x - 0.8f, p.z) - kRadius) < 0.005f); // on the surface, no smaller
    // With a low falloff the far side stays as it was, point for point.
    const size_t at = nearestPoint(guides[0], side(90, 0, 0.8f));
    out = relaxGuide(guides, s.mesh, s.bvh, 0, at, 0.2f, 8, kNoMirror);
    CHECK(out[1].points == guides[1].points);
    for (const vec3& p : guides[0].points)
        if (p.z < -0.1f) CHECK(nearestDistance(out[0], p) == 0.0f);
    // The ends of an open curve stay.
    guides.clear();
    CHECK(addQRemeshGuide(guides, s.mesh, s.bvh, arc(0, 120, 0.0f, 0.8f, 0.02f), kNoMirror) == 1);
    out = relaxGuide(guides, s.mesh, s.bvh, 0, 5, 1.0f, 40, kNoMirror);
    CHECK(glm::length(out[0].points.front() - guides[0].points.front()) < 1e-4f && glm::length(out[0].points.back() - guides[0].points.back()) < 1e-4f);
}

TEST(guide_edit_erase) {
    Scene s;
    addDrum(s.mesh, 0.0f);
    s.finish();
    // A loop is opened, its other points untouched; a second cut makes two curves that can be deleted one by one.
    std::vector<QRemeshGuide> guides;
    CHECK(addQRemeshGuide(guides, s.mesh, s.bvh, arc(0, 360, 0.0f), kNoMirror) == 1);
    const QRemeshGuide loop = guides[0];
    CHECK(eraseGuides(guides, side(90, 0.0f), 0.05f, kNoMirror) == 1);
    CHECK(guides.size() == 1 && !guides[0].closed);
    for (const vec3& p : {guides[0].points.front(), guides[0].points.back()}) CHECK(std::abs(glm::length(p - side(90, 0.0f)) - 0.05f) < 0.002f);
    for (const vec3& p : loop.points)
        CHECK((nearestDistance(guides[0], p) == 0.0f) == (glm::length(p - side(90, 0.0f)) >= 0.05f));
    CHECK(eraseGuides(guides, side(270, 0.0f), 0.05f, kNoMirror) == 1);
    CHECK(guides.size() == 2 && guides[0].stroke != guides[1].stroke);
    CHECK(eraseGuides(guides, side(0, 0.9f), 0.05f, kNoMirror) == 0 && guides.size() == 2); // nothing there
    // Drawn on from the cut ends it is a loop again.
    for (const float a : {90.0f, 270.0f}) {
        std::vector<vec3> patch;
        for (int i = 0; i <= 20; ++i) patch.push_back(side(a - 5.7f + 0.57f * float(i), 0.0f));
        addQRemeshGuide(guides, s.mesh, s.bvh, patch, kNoMirror, 0.01f);
        joinGuides(guides, s.mesh, s.bvh, {guides.size() - 1}, 0.02f);
    }
    CHECK(guides.size() == 1 && guides[0].closed);
    // A radius smaller than the gaps between the points still cuts; the other kind of guide is left alone.
    guides.clear();
    addQRemeshGuide(guides, s.mesh, s.bvh, arc(0, 90, 0.0f), kNoMirror, 0.05f);
    const vec3 middle = 0.5f * (guides[0].points[5] + guides[0].points[6]);
    CHECK(eraseGuides(guides, middle, 0.004f, kNoMirror, true) == 0 && guides.size() == 1);
    CHECK(eraseGuides(guides, middle, 0.004f, kNoMirror) == 1 && guides.size() == 2);
    // All of it, and both sides with symmetry, the matching pieces under one number.
    CHECK(eraseGuides(guides, side(45, 0.0f), 2.0f, kNoMirror) == 2 && guides.empty());
    CHECK(addQRemeshGuide(guides, s.mesh, s.bvh, arc(-60, 60, 0.0f), kMirrorX) == 2);
    CHECK(eraseGuides(guides, side(0, 0.0f), 0.05f, kMirrorX) == 2 && guides.size() == 4);
    int pairs = 0;
    for (size_t i = 0; i < 4; ++i)
        for (size_t j = i + 1; j < 4; ++j)
            if (guides[i].stroke == guides[j].stroke) {
                ++pairs;
                CHECK(nearestDistance(guides[j], guides[i].points[3] * vec3(-1, 1, 1)) < 0.02f);
            }
    CHECK(pairs == 2);
}

TEST(guide_edit_joins_ends) {
    Scene s;
    addDrum(s.mesh, 0.0f);
    s.finish();
    // Three lines round the drum, each beginning a little off the end of the one before, one of them drawn backwards.
    std::vector<QRemeshGuide> guides;
    addQRemeshGuide(guides, s.mesh, s.bvh, arc(0, 118, 0.0f), kNoMirror);
    CHECK(joinGuides(guides, s.mesh, s.bvh, {0}, 0.04f) == 0 && guides.size() == 1);
    addQRemeshGuide(guides, s.mesh, s.bvh, arc(240, 121, 0.02f), kNoMirror);
    CHECK(joinGuides(guides, s.mesh, s.bvh, {1}, 0.04f) == 1);
    CHECK(guides.size() == 1 && !guides[0].closed);
    CHECK(nearestDistance(guides[0], side(60, 0.0f)) < 0.01f && nearestDistance(guides[0], side(200, 0.02f)) < 0.01f);
    addQRemeshGuide(guides, s.mesh, s.bvh, arc(358, 242, 0.0f), kNoMirror);
    CHECK(joinGuides(guides, s.mesh, s.bvh, {1}, 0.04f) == 2); // to the line, and round to its start
    CHECK(guides.size() == 1 && guides[0].closed);
    const size_t n = guides[0].points.size();
    for (size_t i = 0; i < n; ++i) { // no gap and no turning back at the joins
        const vec3 a = guides[0].points[i], b = guides[0].points[(i + 1) % n], c = guides[0].points[(i + 2) % n];
        CHECK(glm::length(b - a) < 0.03f);
        CHECK(glm::dot(glm::normalize(b - a), glm::normalize(c - b)) > 0.6f);
    }
    // Too far apart, and a Fold guide beside a Quad Remesh one: apart they stay.
    guides.clear();
    addQRemeshGuide(guides, s.mesh, s.bvh, arc(0, 80, 0.0f), kNoMirror);
    addQRemeshGuide(guides, s.mesh, s.bvh, arc(100, 180, 0.0f), kNoMirror);
    addQRemeshGuide(guides, s.mesh, s.bvh, arc(181, 220, 0.0f), kNoMirror, 0.0f, true);
    CHECK(joinGuides(guides, s.mesh, s.bvh, {0, 1, 2}, 0.04f) == 0 && guides.size() == 3);
}

TEST(guide_edit_a_touch_up_does_not_make_the_whole_curve_fine) {
    Scene s;
    addDrum(s.mesh, 0.0f);
    s.finish();
    std::vector<QRemeshGuide> guides;
    addQRemeshGuide(guides, s.mesh, s.bvh, arc(0, 300, 0.0f), kNoMirror, 0.01f);
    const size_t before = guides[0].points.size();
    // Close up, a hundredth as long and fine.
    addQRemeshGuide(guides, s.mesh, s.bvh, arc(300, 302, 0.0f), kNoMirror, 0.0005f);
    const size_t patch = guides[1].points.size();
    CHECK(patch > 20);
    CHECK(joinGuides(guides, s.mesh, s.bvh, {1}, 0.005f) == 1);
    CHECK(guides[0].points.size() <= before + patch && guides[0].points.size() >= before + patch - 4);
    // One that is far too dense already (from a version that did that) thins out when it is next changed.
    guides.clear();
    addQRemeshGuide(guides, s.mesh, s.bvh, arc(0, 360, 0.0f), kNoMirror, 0.0004f);
    CHECK(guides[0].points.size() > 7000);
    const std::vector<QRemeshGuide> out = relaxGuide(guides, s.mesh, s.bvh, 0, 0, 0.3f, 1, kNoMirror);
    CHECK(out[0].points.size() <= 2100 && out[0].points.size() > 500 && out[0].closed);
}

TEST(guide_edit_quad_remesh_follows_a_very_dense_curve) {
    Document doc;
    addDrum(doc.mesh, 0.0f);
    doc.mesh.rebuildTopology();
    doc.mesh.recomputeAllNormals();
    doc.bvh.build(doc.mesh);
    CHECK(addQRemeshGuide(doc.qremeshGuides, doc.mesh, doc.bvh, arc(0, 360, 0.13f), kNoMirror, 0.0004f) == 1);
    CHECK(doc.qremeshGuides[0].points.size() > 7000);
    CommandRegistry reg;
    CHECK(reg.execute(doc, "qremesh", {{"target", 1500.0}}).ok);
    size_t on = 0;
    float farthest = 0.0f;
    for (const vec3& p : doc.mesh.positions)
        if (std::abs(p.y - 0.13f) < 0.02f) ++on, farthest = std::max(farthest, std::abs(p.y - 0.13f));
    std::printf("  %zu corners along the curve, at most %.4f off it\n", on, double(farthest));
    CHECK(on >= 30);
}

TEST(guide_edit_joins_only_the_ends_asked_for) {
    Scene s;
    addDrum(s.mesh, 0.0f);
    s.finish();
    // Nearly all the way round: drawn by hand it stays open, and a loop only when it ends right on its start.
    std::vector<QRemeshGuide> guides;
    CHECK(addQRemeshGuide(guides, s.mesh, s.bvh, arc(0, 352, 0.0f), kNoMirror, 0.01f, false, false) == 1);
    CHECK(!guides[0].closed && glm::length(guides[0].points.back() - side(352, 0.0f)) < 0.01f);
    CHECK(addQRemeshGuide(guides, s.mesh, s.bvh, arc(0, 352, 0.3f), kNoMirror, 0.01f) == 1 && guides[1].closed); // (a script's)
    std::vector<vec3> round = arc(0, 352, 0.6f);
    round.push_back(round.front());
    CHECK(addQRemeshGuide(guides, s.mesh, s.bvh, round, kNoMirror, 0.01f, false, false) == 1 && guides[2].closed);
    // One that starts on the end of another and ends beside a third: the end isn't to join.
    guides.clear();
    addQRemeshGuide(guides, s.mesh, s.bvh, arc(0, 100, 0.0f), kNoMirror, 0.01f, false, false);
    addQRemeshGuide(guides, s.mesh, s.bvh, arc(202, 300, 0.0f), kNoMirror, 0.01f, false, false);
    addQRemeshGuide(guides, s.mesh, s.bvh, arc(100, 200, 0.0f), kNoMirror, 0.01f, false, false);
    std::vector<QRemeshGuide> both = guides;
    CHECK(joinGuides(guides, s.mesh, s.bvh, {2}, 0.04f, kGuideStart) == 1 && guides.size() == 2);
    CHECK(joinGuides(both, s.mesh, s.bvh, {2}, 0.04f) == 2 && both.size() == 1 && !both[0].closed);
    // Nor does joining at one end close a loop over a gap at the other.
    guides.clear();
    addQRemeshGuide(guides, s.mesh, s.bvh, arc(0, 180, 0.0f), kNoMirror, 0.01f, false, false);
    addQRemeshGuide(guides, s.mesh, s.bvh, arc(180, 357, 0.0f), kNoMirror, 0.01f, false, false);
    both = guides;
    CHECK(joinGuides(guides, s.mesh, s.bvh, {1}, 0.04f, kGuideStart) == 1 && guides.size() == 1 && !guides[0].closed);
    CHECK(joinGuides(both, s.mesh, s.bvh, {1}, 0.04f) == 2 && both[0].closed);
}

TEST(guide_edit_half_loops_meet_their_mirror_images) { // drawn on one side with symmetry on, in two strokes
    Scene s;
    addDrum(s.mesh, 0.0f);
    s.finish();
    std::vector<QRemeshGuide> guides;
    for (const auto& [from, to] : {std::pair{89.0f, 2.0f}, std::pair{-1.0f, -89.0f}}) {
        const size_t before = guides.size();
        const int added = addQRemeshGuide(guides, s.mesh, s.bvh, arc(from, to, 0.0f), kMirrorX);
        std::vector<size_t> fresh;
        for (int i = 0; i < added; ++i) fresh.push_back(before + size_t(i));
        joinGuides(guides, s.mesh, s.bvh, fresh, 0.04f);
    }
    CHECK(guides.size() == 1 && guides[0].closed);
}
