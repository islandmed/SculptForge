// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// What another piece of the model covers, asked on both sides of a mirror: on a model that is its own image to the bit the two answers are the same for every point.
#include "TestHarness.h"

#include "core/BVH.h"
#include "core/Parts.h"
#include "core/ScreenSculpt.h"
#include "core/ScreenSculptCover.h"
#include "core/Sculpt.h"
#include "core/Symmetry.h"
#include "core/Undo.h"

#include <glm/gtc/matrix_transform.hpp>

#include <cmath>
#include <cstdio>
#include <functional>
#include <memory>
#include <vector>

using namespace sf;

namespace {

constexpr int kSize = 640;
constexpr float kRadius = 1.2f, kPi = 3.14159265f;

// Upright capsules, 0.5 round and 2 high, closed.
// With their images by `copy`, to the bit: its places lie on a grid that a mirror keeps.
Mesh capsules(const std::vector<glm::vec3>& at, int rows, int around, const SymCopy& copy) {
    std::vector<Mesh> all;
    for (const glm::vec3& c : at) {
        Mesh m;
        const float r = 0.5f, q = r * kPi / 2, run = 2 * q + 1.0f;
        for (int i = 1; i < rows; ++i) {
            const float s = run * float(i) / float(rows), t = s < q ? s / r : s < q + 1.0f ? kPi / 2 : (s - 1.0f) / r;
            const float a = r * std::sin(t), y = (s < q ? -0.5f : s > q + 1.0f ? 0.5f : s - q - 0.5f) - r * std::cos(t);
            for (int j = 0; j < around; ++j) m.positions.push_back(c + glm::vec3(a * std::sin(2 * kPi * float(j) / float(around)), y, a * std::cos(2 * kPi * float(j) / float(around))));
        }
        const auto p = [&](int i, int j) { return uint32_t(i * around + j % around); };
        const uint32_t low = uint32_t(m.positions.size()), high = low + 1;
        m.positions.push_back(c - glm::vec3(0, 1, 0)), m.positions.push_back(c + glm::vec3(0, 1, 0));
        for (int j = 0; j < around; ++j) m.triangles.push_back({low, p(0, j + 1), p(0, j)}), m.triangles.push_back({high, p(rows - 2, j), p(rows - 2, j + 1)});
        for (int i = 0; i < rows - 2; ++i)
            for (int j = 0; j < around; ++j) m.triangles.push_back({p(i, j), p(i, j + 1), p(i + 1, j + 1)}), m.triangles.push_back({p(i, j), p(i + 1, j + 1), p(i + 1, j)});
        all.push_back(std::move(m));
    }
    for (Mesh& m : all)
        for (glm::vec3& p : m.positions) p = glm::round(p * 65536.0f) / 65536.0f;
    for (size_t k = 0, n = all.size(); k < n; ++k) {
        Mesh m = all[k];
        for (glm::vec3& p : m.positions) p = copy.point(p);
        for (glm::uvec3& t : m.triangles) std::swap(t.y, t.z);
        all.push_back(std::move(m));
    }
    std::vector<const Mesh*> parts;
    for (const Mesh& m : all) parts.push_back(&m);
    Mesh m = mergeMeshes(parts);
    m.rebuildTopology(), m.recomputeAllNormals();
    return m;
}

SymCopy acrossX(const glm::vec3& pivot) {
    SymCopy c;
    c.m[0].x = -1.0f, c.pivot = pivot;
    return c;
}

ScreenSculpt::View seen(const glm::vec3& eye, const glm::vec3& at, bool ortho) {
    ScreenSculpt::View v;
    v.view = glm::lookAt(eye, at, glm::vec3(0, 1, 0)), v.width = v.height = kSize;
    v.proj = ortho ? glm::ortho(-1.3f, 1.3f, -1.3f, 1.3f, 0.1f, 20.0f) : glm::perspective(0.36f, 1.0f, 0.1f, 20.0f);
    return v;
}

std::shared_ptr<const std::vector<float>> depthOf(const ScreenSculpt::View& v, const Mesh& m, const BVH& tree) {
    return std::make_shared<const std::vector<float>>(ScreenSculpt::castDepth(v, {0, 0, kSize, kSize}, [&](const glm::vec3& from, const glm::vec3& way, glm::vec3& at) {
        RayHit hit;
        if (!tree.raycast(m, from, way, hit)) return false;
        at = hit.position;
        return true;
    }));
}

// As it was: the one pixel a point falls on says that it isn't behind the picture, and no ray is asked.
bool openAtOnePixel(const Mesh& m, const ScreenSculpt::View& v, const std::vector<float>& depth, uint32_t i) {
    const glm::vec4 in = v.view * glm::vec4(m.positions[i], 1.0f), clip = v.proj * in;
    const float px = (clip.x / clip.w * 0.5f + 0.5f) * float(v.width), py = (clip.y / clip.w * 0.5f + 0.5f) * float(v.height);
    if (!(px >= 0.0f && py >= 0.0f && px < float(v.width) && py < float(v.height))) return false;
    const float s = depth[size_t(py) * size_t(v.width) + size_t(px)], a = v.proj[2][2], b = v.proj[3][2];
    const float z = v.proj[3][3] == 1.0f ? (b - (2.0f * s - 1.0f)) / a : b / ((2.0f * s - 1.0f) + a);
    return s >= 1.0f || !(-in.z > z + 0.03f * kRadius);
}

// Points that one side finds covered and the other doesn't their images; how many are covered at all.
size_t unlike(const CoveredSides& s, size_t points, size_t& covered, bool lay = false,
              const std::function<bool(uint32_t)>& open = {}) { // `lay`: as a lay asks, a ray a pixel first; `open`: said of the pen's side before any ray
    const auto all = [&](const CoveredShells& c) {
        std::vector<uint8_t> is(points);
        if (lay) c.layBegins();
        for (size_t i = 0; i < points; ++i) is[i] = lay ? c.atLay(uint32_t(i)) : c(uint32_t(i));
        if (lay)
            for (const uint32_t i : c.rest()) is[i] = 1;
        return is;
    };
    const std::vector<uint8_t> own = all(*s.own), image = all(*s.image);
    const size_t half = points / 2; // (the second half is the first one's image, point by point)
    size_t n = 0;
    for (size_t i = 0; i < points; ++i) {
        const bool a = own[i] != 0 && !(open && open(uint32_t(i))), b = image[i < half ? i + half : i - half] != 0;
        n += a != b, covered += a;
    }
    return n;
}

const glm::vec3 kFar{0.6f, 0.0f, -1.1f};

// Strokes with a mirror, one on the other. -> pairs of which neither point lies at the other's image after the last (at a plane through 0 that is both or none;
// elsewhere the image is rounded, and one is all there can be). `off`: the farthest any point is from its image.
size_t strokes(int count, float strength, bool before, const SymCopy& copy = acrossX(glm::vec3(0.0f)), float* off = nullptr, int* paired = nullptr) {
    const glm::vec3 at = copy.pivot + glm::vec3(1.6f, 0, 0);
    const float x = at.x;
    Mesh m = capsules({at, at + kFar}, 240, 280, copy);
    BVH tree;
    tree.build(m), m.clearDirty();
    const ScreenSculpt::View v = seen(at + glm::vec3(0, 0, 7), at, false);
    const float pixels = kRadius * (v.proj[1][1] * 0.5f * kSize) / 7.0f;
    Sculptor by;
    const auto apart = [&] {
        size_t n = 0;
        for (size_t i = 0, half = m.positions.size() / 2; i < half; ++i) {
            const glm::vec3 &a = m.positions[i], &b = m.positions[i + half], image = copy.point(a);
            n += !(b == image) && !(a == copy.point(b));
            if (off) *off = std::max(*off, glm::length(b - image));
        }
        return n;
    };
    CHECK(apart() == 0);
    for (int s = 0; s < count; ++s) {
        const auto depth = depthOf(v, m, tree);
        const std::shared_ptr<const Shells> shells = shellsIn(m);
        CHECK(shells && shells->count == 4);
        const CoveredSides sides = coveredSides(m, tree, v, depth, shells, kRadius, &copy);
        ScreenSculpt pic;
        CHECK(pic.begin(v, *depth));
        ScreenSculpt::Press press;
        press.weight = [&](uint32_t i) { return !(before && openAtOnePixel(m, v, *depth, i)) && (*sides.own)(i) ? PictureWeights::kCovered : 1.0f; };
        press.imageWeight = [&](uint32_t i) { return (*sides.image)(i) ? PictureWeights::kCovered : 1.0f; };
        const std::shared_ptr<const ScreenSculpt::Twins> twins = ScreenSculpt::twins(m, copy);
        press.twins = twins;
        CHECK(pic.mirror(copy));
        pic.ground(m, press);
        for (float t = -0.45f; t <= 0.45f; t += kRadius * 0.15f) {
            const glm::vec4 q = v.proj * v.view * glm::vec4(x + 0.3f, at.y + t, at.z + 0.4f, 1.0f);
            ScreenSculpt::Dab d;
            d.x = (q.x / q.w * 0.5f + 0.5f) * kSize, d.y = (q.y / q.w * 0.5f + 0.5f) * kSize, d.radius = pixels, d.strength = strength, d.invert = true;
            pic.dab(d);
        }
        PictureWeights own, other;
        own.begin(m), other.begin(m);
        dropCoveredShells(m, pic, *sides.own, own), dropCoveredShells(m, pic, *sides.image, other, &copy);
        ScreenSculpt::Scratch scratch;
        scratch.weights = own.list(), scratch.imageWeights = other.list(), scratch.twins = twins.get();
        std::vector<uint32_t> points;
        std::vector<glm::vec3> moves;
        pic.lay(m, scratch, points, moves);
        if (paired) *paired += pic.inPairs();
        CHECK(!points.empty());
        CHECK(by.beginStroke(m, "Sculpt"));
        by.moveVertices(m, tree, points, moves);
        by.endStroke();
    }
    return apart();
}

} // namespace

TEST(screen_sculpt_mirrored_cover_is_the_same_on_both_sides) {
    size_t asWas = 0, now = 0, nowAtLay = 0, covered = 0, some = 0;
    for (const glm::vec3& pivot : {glm::vec3(0.0f), glm::vec3(0.5f, 0.25f, -0.75f)})
        for (int k = 0; k < 10; ++k) { // (outlines: the back piece ever farther aside, behind and up)
            const SymCopy copy = acrossX(pivot);
            const glm::vec3 at(pivot.x + 1.6f, 0.0f, 0.0f), behind(0.35f + 0.05f * float(k), 0.13f * float(k % 4), -0.85f - 0.07f * float(k));
            const Mesh m = capsules({at, at + behind}, 90, 110, copy);
            BVH tree;
            tree.build(m);
            const std::shared_ptr<const Shells> shells = shellsIn(m);
            CHECK(shells && shells->count == 4);
            const glm::vec3 ways[] = {{0, 0, 7}, {2.6f, 2.1f, 6.1f}, {-3.7f, -1.3f, 5.8f}};
            for (const bool ortho : {false, true})
                for (const glm::vec3& way : ways) {
                    const ScreenSculpt::View v = seen(at + way, at, ortho);
                    const auto depth = depthOf(v, m, tree);
                    size_t none = 0, here = 0;
                    const CoveredSides sides = coveredSides(m, tree, v, depth, shells, kRadius, &copy);
                    asWas += unlike(sides, m.positions.size(), none, false, [&](uint32_t i) { return openAtOnePixel(m, v, *depth, i); });
                    const size_t n = unlike(sides, m.positions.size(), here);
                    const size_t l = unlike(sides, m.positions.size(), none, true);
                    if (n || l) std::printf("  outline %d, pivot %.2f, eye %.1f %.1f %.1f%s: %zu unlike, at the lay %zu\n", k, double(pivot.x), double(way.x), double(way.y), double(way.z), ortho ? ", no perspective" : "", n, l);
                    now += n, nowAtLay += l, covered += here, some += here > 0;
                }
        }
    std::printf("  120 views, %zu with covered points, %zu points covered: on one side only %zu, at the lay %zu; with the picture first on the pen's side %zu\n", some, covered, now, nowAtLay, asWas);
    CHECK(some > 60 && asWas > 0); // (else it says nothing)
    CHECK(now == 0 && nowAtLay == 0);
}

TEST(screen_sculpt_mirrored_strokes_beside_an_outline_keep_both_sides_alike) {
    const size_t three = strokes(3, 0.2f, false), ten = strokes(10, 0.06f, false), was = strokes(3, 0.2f, true);
    std::printf("  points not at their image's place: three strokes %zu, ten %zu; three with the picture first on the pen's side %zu\n", three, ten, was);
    CHECK(three == 0 && ten == 0);
    CHECK(was > 0);
}

// A Part off the origin, and one that is turned too: the image is rounded, and every stroke must leave the pairs what they are.
TEST(screen_sculpt_mirrored_strokes_across_a_plane_off_the_origin_keep_the_pairs) {
    SymCopy turned = acrossX(glm::vec3(0.37f, -0.21f, 0.83f));
    const glm::vec3 across = glm::normalize(glm::vec3(1.0f, 0.12f, -0.09f));
    turned.m = glm::mat3(1.0f) - 2.0f * glm::outerProduct(across, across);
    for (const SymCopy& copy : {acrossX(glm::vec3(0.5f, 0.25f, -0.75f)), acrossX(glm::vec3(0.37f, -0.21f, 0.83f)), turned}) {
        float one = 0.0f, ten = 0.0f;
        int paired = 0;
        const size_t a = strokes(1, 0.2f, false, copy, &one, &paired), b = strokes(10, 0.06f, false, copy, &ten, &paired);
        std::printf("  pivot %.2f%s: pairs lost after one stroke %zu, after ten %zu; farthest from its image %.3g and %.3g\n", double(copy.pivot.x), copy.m[0].y != 0.0f ? ", turned" : "", a, b, double(one), double(ten));
        std::printf("    laid in pairs: %d of 11 strokes\n", paired);
        CHECK(a == 0 && b == 0);
        CHECK(paired == 11); // (else nothing is shown of them)
    }
}

TEST(screen_sculpt_cover_without_a_mirror_asks_the_picture_first) {
    const SymCopy copy = acrossX(glm::vec3(0.0f));
    const Mesh m = capsules({{1.6f, 0, 0}, glm::vec3(1.6f, 0, 0) + kFar}, 90, 110, copy);
    BVH tree;
    tree.build(m);
    const ScreenSculpt::View v = seen({1.6f, 0, 7}, {1.6f, 0, 0}, false);
    const auto depth = depthOf(v, m, tree);
    const CoveredSides sides = coveredSides(m, tree, v, depth, shellsIn(m), kRadius, nullptr);
    CHECK(sides.own && !sides.image && sides.own->depth() == depth);
}

// Without a mirror the picture is asked first, and says what the points' own rays say: a stroke on a picture that is done again by rays leaves the same points alone.
TEST(screen_sculpt_cover_by_the_picture_is_the_one_by_rays) {
    const SymCopy copy = acrossX(glm::vec3(0.0f));
    size_t onePixel = 0, off = 0, offAtLay = 0, covered = 0, some = 0, points = 0;
    for (int k = 0; k < 10; ++k) {
        const glm::vec3 at(1.6f, 0.0f, 0.0f), behind(0.35f + 0.05f * float(k), 0.13f * float(k % 4), -0.85f - 0.07f * float(k));
        const Mesh m = capsules({at, at + behind}, 90, 110, copy);
        BVH tree;
        tree.build(m);
        const std::shared_ptr<const Shells> shells = shellsIn(m);
        const glm::vec3 ways[] = {{0, 0, 7}, {2.6f, 2.1f, 6.1f}, {-3.7f, -1.3f, 5.8f}};
        for (const bool ortho : {false, true})
            for (const glm::vec3& way : ways) {
                const ScreenSculpt::View v = seen(at + way, at, ortho);
                const auto depth = depthOf(v, m, tree);
                const CoveredSides sides = coveredSides(m, tree, v, depth, shells, kRadius, nullptr);
                const CoveredShells rays(m, tree, v, nullptr, shells, kRadius), lay(*sides.own, depth);
                lay.layBegins();
                size_t n = 0, l = 0, here = 0;
                for (uint32_t i = 0; i < uint32_t(m.positions.size()); ++i) {
                    const bool is = rays(i);
                    n += (*sides.own)(i) != is, l += lay(i) != is, here += is;
                    onePixel += is && openAtOnePixel(m, v, *depth, i);
                }
                if (n || l) std::printf("  outline %d, eye %.1f %.1f %.1f%s: %zu points not as their rays say, at the lay %zu\n", k, double(way.x), double(way.y), double(way.z), ortho ? ", no perspective" : "", n, l);
                off += n, offAtLay += l, covered += here, some += here > 0, points += m.positions.size();
            }
    }
    std::printf("  60 views, %zu with covered points, %zu of %zu points covered: not as their rays say %zu, at the lay %zu; asked of one pixel %zu\n", some, covered, points, off, offAtLay, onePixel);
    CHECK(some > 30 && onePixel > 0); // (else it says nothing)
    CHECK(off == 0 && offAtLay == 0);
}
