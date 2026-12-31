// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// What another piece of the model covers, asked on both sides of a mirror: on a model that is its own image to the bit the two answers are the same for every point.
#include "TestHarness.h"

#include "core/BVH.h"
#include "core/Parts.h"
#include "core/ScreenSculpt.h"
#include "core/ScreenSculptCover.h"
#include "core/ThreadPool.h"
#include "core/Sculpt.h"
#include "core/Symmetry.h"
#include "core/Undo.h"

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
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

// After a turn the points taken before are asked anew which of them another shell covers, without the mesh and its tree: beside what the rays say, wrong ones both
// ways, and what a dab next to the cover's edge makes of them. Whole view, nearer and close up; points dense and as far apart as a big model's.
TEST(screen_sculpt_what_covers_what_is_asked_anew_for_a_turned_view) {
    const SymCopy copy = acrossX(glm::vec3(0.0f));
    const glm::vec3 at(1.6f, 0, 0);
    const bool price = std::getenv("SF_COVER_PRICE") != nullptr; // (as many points as go along of 28 million: how long it takes)
    enum { Alone, Mirrored, Lopsided, LopsidedMore }; // (lopsided: with a mirror, but the cover on the image's side has been moved, off what it covers or over more of it)
    for (const int kind : {Alone, Mirrored, Lopsided, LopsidedMore}) {
    const bool mirrored = kind != Alone; // (no drawing shows what the image's eye sees)
    Mesh m = price ? capsules({at, at + kFar}, 400, 548, copy) : capsules({at, at + kFar}, 240, 280, copy);
    const size_t piece = m.positions.size() / 4;
    if (kind >= Lopsided) {
        for (size_t i = 2 * piece; i < 3 * piece; ++i) m.positions[i] += glm::vec3(kind == Lopsided ? 0.13f : -0.13f, 0.07f, 0.0f);
        m.recomputeAllNormals();
    }
    BVH tree;
    tree.build(m), m.clearDirty(); // (or its twins don't count)
    const std::shared_ptr<const Shells> shells = shellsIn(m);
    CHECK(shells && shells->count == 4);
    const glm::vec3 look = at + glm::vec3(0.45f, 0.0f, -0.5f);
    for (const float cell : {1.0f, 3.0f, 8.0f, 0.0f})
        for (const size_t each : price ? std::vector<size_t>{1} : std::vector<size_t>{1, 4, 16}) {
            const bool wide = cell == 0.0f; // (a brush wider than the piece, its front and its back nearly cancel: only printed)
            const float zoom = wide ? 1.0f : cell;
            const auto from = [&](const glm::vec3& way) {
                ScreenSculpt::View v = seen(look + way, look, false);
                v.proj = glm::perspective(0.36f / zoom, 1.0f, 0.1f, 20.0f);
                return v;
            };
            const ScreenSculpt::View before = from({-0.6f, 0.3f, 7.0f}), v = from({2.2f, 1.1f, 6.6f});
            const float brush = wide ? 0.9f : std::min(0.35f, 0.9f / zoom), pixels = brush * (v.proj[1][1] * 0.5f * kSize) / 7.0f;
            const auto old = depthOf(before, m, tree), now = depthOf(v, m, tree);
            const CoveredShells was(m, tree, before, old, shells, brush), is(was, v, brush);
            const ScreenSculpt::View imageView = viewOfImage(v, copy);
            const CoveredShells wasThere(m, tree, viewOfImage(before, copy), nullptr, shells, brush), isThere(wasThere, imageView, brush);
            const std::shared_ptr<const ScreenSculpt::Twins> twins = ScreenSculpt::twins(m, copy);
            const auto asks = [](const CoveredShells& c) { return [&c](uint32_t i) { return c(i) ? PictureWeights::kCovered : 1.0f; }; };
            ScreenSculpt first, next, stale, rays;
            const auto begun = [&](ScreenSculpt& s, const ScreenSculpt::View& of, const std::vector<float>& depth) {
                CHECK(s.begin(of, depth));
                s.roam();
            };
            const auto ground = [&](ScreenSculpt& s, const CoveredShells& c, const CoveredShells& there, bool atReach = false) {
                ScreenSculpt::Press press;
                press.each = each, (atReach ? press.atReach : press.weight) = asks(c);
                if (mirrored) {
                    (atReach ? press.imageAtReach : press.imageWeight) = asks(there), press.twins = twins;
                    CHECK(s.mirror(copy));
                }
                s.ground(m, press);
            };
            ScreenSculpt other;
            begun(first, before, *old), ground(first, was, wasThere), begun(other, before, *old), ground(other, was, wasThere);
            begun(next, v, *now), begun(stale, v, *now), begun(rays, v, *now), ground(rays, is, isThere);
            CHECK(next.goesOnFrom(first) && stale.goesOnFrom(other));
            if (mirrored) CHECK(next.mirror(copy) && stale.mirror(copy));
            const auto t0 = std::chrono::steady_clock::now();
            const ScreenSculpt::Covering by = next.coverAnew(is.shells().id, is.lift(), {}, mirrored ? &imageView : nullptr);
            const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
            { // (the same on one thread, point by point, on both sides)
                ScreenSculpt from, one;
                begun(from, before, *old), ground(from, was, wasThere), begun(one, v, *now);
                CHECK(one.goesOnFrom(from));
                if (mirrored) CHECK(one.mirror(copy));
                ThreadPool::shared().setSerial(true);
                const ScreenSculpt::Covering alone = one.coverAnew(is.shells().id, is.lift(), {}, mirrored ? &imageView : nullptr);
                ThreadPool::shared().setSerial(false);
                CHECK(alone.looked == by.looked && alone.covered == by.covered && alone.unknown == by.unknown);
                CHECK(one.whatIsCovered() == next.whatIsCovered());
                if (mirrored) CHECK(one.whatIsCovered(true) == next.whatIsCovered(true));
            }
            CHECK(by.looked <= 40 * next.groundPoints()); // (its price: most points have nothing before them)
            const auto a = next.whatIsCovered(), b = rays.whatIsCovered(), c = stale.whatIsCovered();
            CHECK(a.size() == b.size() && a.size() == c.size());
            size_t missed = 0, wrong = 0, covered = 0, staleOnes = 0, inView = 0;
            for (size_t i = 0; i < std::min(a.size(), b.size()); ++i) {
                CHECK(a[i].first == b[i].first);
                const glm::vec4 q = v.proj * v.view * glm::vec4(m.positions[a[i].first], 1.0f);
                if (!(std::abs(q.x) < q.w && std::abs(q.y) < q.w)) continue; // (no dab reaches far beside the view)
                ++inView, covered += b[i].second, missed += b[i].second && !a[i].second, wrong += a[i].second && !b[i].second, staleOnes += c[i].second != b[i].second;
            }
            size_t unlikeSides = 0;
            if (mirrored) { // (the second half of the model is the first one's image, point by point)
                const auto there = next.whatIsCovered(true);
                std::vector<uint8_t> byNumber(m.positions.size(), 2);
                for (const auto& [i, gone] : there) byNumber[i] = gone;
                const uint32_t half = uint32_t(m.positions.size() / 2);
                for (const auto& [i, gone] : a) {
                    const uint8_t image = byNumber[i < half ? i + half : i - half];
                    unlikeSides += image != 2 && image != uint8_t(gone);
                }
                CHECK(kind >= Lopsided || unlikeSides == 0);
                const auto byRays = rays.whatIsCovered(true);
                size_t gone = 0, holes = 0, more = 0;
                for (size_t i = 0; i < std::min(there.size(), byRays.size()); ++i) {
                    const glm::vec4 q = imageView.proj * imageView.view * glm::vec4(m.positions[there[i].first], 1.0f);
                    if (!(std::abs(q.x) < q.w && std::abs(q.y) < q.w)) continue;
                    gone += byRays[i].second, holes += byRays[i].second && !there[i].second, more += there[i].second && !byRays[i].second;
                }
                std::printf("    the image's side: %zu covered by the rays; %zu taken for free, %zu free for covered; %zu unlike the pen's side\n", gone, holes, more, unlikeSides);
                CHECK((holes + more) * 50 <= std::max<size_t>(gone, 50));
            }
            const auto stroke = [&](ScreenSculpt& s) {
                for (int k = 0; k < 9; ++k) {
                    ScreenSculpt::Dab d;
                    d.x = 0.5f * kSize + 18.0f * float(k - 4), d.y = 0.5f * kSize + 6.0f * float(k - 4), d.radius = std::min(pixels, 120.0f), d.strength = 0.3f;
                    s.dab(d);
                }
                return s.onMesh(nullptr, nullptr);
            };
            // The strokes with the covers asked at reach, as the app has them: given with the press they'd count as a mask, whose edge turns the points beside it.
            ScreenSculpt before1, before2, taken, old1, asked;
            begun(before1, before, *old), ground(before1, was, wasThere, true), begun(before2, before, *old), ground(before2, was, wasThere, true);
            begun(taken, v, *now), begun(old1, v, *now), begun(asked, v, *now), ground(asked, is, isThere, true);
            CHECK(taken.goesOnFrom(before1) && old1.goesOnFrom(before2));
            if (mirrored) CHECK(taken.mirror(copy) && old1.mirror(copy));
            taken.coverAnew(is.shells().id, is.lift(), {}, mirrored ? &imageView : nullptr);
            const auto x = stroke(taken), y = stroke(asked), z = stroke(old1);
            float tilt = 0.0f, place = 0.0f, staleTilt = 0.0f;
            CHECK(x.size() == y.size() && y.size() > 2);
            const auto degrees = [](const glm::vec3& p, const glm::vec3& q) { return glm::degrees(std::acos(std::clamp(glm::dot(p, q), -1.0f, 1.0f))); };
            for (size_t i = 0; i < std::min({x.size(), y.size(), z.size()}); ++i) {
                tilt = std::max(tilt, degrees(x[i].kernel.areaNormal, y[i].kernel.areaNormal)), staleTilt = std::max(staleTilt, degrees(z[i].kernel.areaNormal, y[i].kernel.areaNormal));
                place = std::max(place, glm::distance(x[i].kernel.center, y[i].kernel.center) / y[i].kernel.r);
            }
            std::printf("  %s%.0f times nearer, one point of %zu: %zu in view, %zu covered by the rays; %zu covered taken for free, %zu free for covered (the old view's answers: %zu wrong); dabs %.2f degrees and %.4f of the brush off (%.2f); "
                        "%zu points, %zu no longer, %zu not known, %.0f looked at for each, %.1f ms\n",
                        kind == LopsidedMore ? "LOPSIDED THE OTHER WAY, " : kind == Lopsided ? "LOPSIDED, " : mirrored ? "MIRRORED, " : wide ? "WIDE BRUSH, " : "", double(zoom), each, inView, covered, missed, wrong, staleOnes, double(tilt), double(place), double(staleTilt), a.size(), by.back, by.unknown, double(by.looked) / double(next.groundPoints()), ms);
            CHECK(wide || (tilt < 0.5f && place < 0.004f));
            CHECK((missed + wrong) * 50 <= std::max<size_t>(covered, 50)); // (a few at a cover's very edge)
        }
    }
}

// An eye: fine skin that goes over a coarse ball as a lid, back under it and on behind the ball. Beside the lid's rim the lid's own points lie nearest on the picture to
// what the ball covers, and they are of the skin's own shell: whose surface the drawing shows there says it, not which point is next.
// The other way round too, a coarse lid over a fine ball.
TEST(screen_sculpt_what_covers_what_beside_a_fine_lid_over_a_coarse_ball) {
    struct Kind {
        float skin; // how far its points stand apart
        int ball;   // rows
    };
    for (const auto& [kFine, up] : {Kind{0.007f, 28}, Kind{0.007f, 56}, Kind{0.03f, 160}}) {
    Mesh skin;
    std::vector<glm::vec2> way; // x, z from the lid's outside round its rim, along its inside and back behind the ball
    const float apart = kFine;
    const auto line = [&, apart](glm::vec2 a, glm::vec2 b) {
        const int n = std::max(int(glm::distance(a, b) / apart), 1);
        for (int i = 0; i < n; ++i) way.push_back(glm::mix(a, b, float(i) / float(n)));
    };
    const auto bend = [&, apart](glm::vec2 c, float r, float from, float to) {
        const int n = std::max(int(r * std::abs(to - from) / apart), 5);
        for (int i = 0; i < n; ++i) way.push_back(c + r * glm::vec2(std::cos(glm::mix(from, to, float(i) / float(n))), std::sin(glm::mix(from, to, float(i) / float(n)))));
    };
    line({-0.8f, 1.0f}, {0.05f, 1.0f}), bend({0.05f, 0.95f}, 0.05f, 0.5f * kPi, -0.5f * kPi), line({0.05f, 0.9f}, {-0.3f, 0.9f}), bend({-0.3f, 0.45f}, 0.45f, 0.5f * kPi, 1.5f * kPi), line({-0.3f, 0.0f}, {0.9f, 0.0f});
    const int rows = int(1.4f / apart), along = int(way.size());
    for (int j = 0; j < rows; ++j)
        for (const glm::vec2& q : way) skin.positions.push_back({q.x, -0.7f + apart * float(j), q.y});
    for (int j = 0; j + 1 < rows; ++j)
        for (int i = 0; i + 1 < along; ++i) {
            const uint32_t a = uint32_t(j * along + i), b = a + 1, c = a + uint32_t(along), d = c + 1;
            skin.triangles.push_back({a, b, d}), skin.triangles.push_back({a, d, c});
        }
    {
        Mesh ball;
        const int around = up * 10 / 7;
        const glm::vec3 mid(0.2f, 0.0f, 0.45f);
        for (int i = 1; i < up; ++i)
            for (int j = 0; j < around; ++j) {
                const float t = kPi * float(i) / float(up), a = 2 * kPi * float(j) / float(around);
                ball.positions.push_back(mid + 0.35f * glm::vec3(std::sin(t) * std::sin(a), -std::cos(t), std::sin(t) * std::cos(a)));
            }
        for (int i = 0; i + 2 < up; ++i)
            for (int j = 0; j < around; ++j) {
                const auto q = [&](int r, int k) { return uint32_t(r * around + k % around); };
                ball.triangles.push_back({q(i, j), q(i, j + 1), q(i + 1, j + 1)}), ball.triangles.push_back({q(i, j), q(i + 1, j + 1), q(i + 1, j)});
            }
        Mesh m = mergeMeshes({&skin, &ball});
        m.rebuildTopology(), m.recomputeAllNormals();
        BVH tree;
        tree.build(m), m.clearDirty();
        const std::shared_ptr<const Shells> shells = shellsIn(m);
        CHECK(shells && shells->count == 2);
        const glm::vec3 look(0.2f, 0.0f, 0.4f);
        for (const float zoom : {1.0f, 3.0f})
            for (const size_t each : {size_t(1), size_t(4)}) {
                const auto from = [&](const glm::vec3& at) {
                    ScreenSculpt::View v = seen(look + at, look, false);
                    v.proj = glm::perspective(0.36f / zoom, 1.0f, 0.1f, 20.0f);
                    return v;
                };
                const ScreenSculpt::View before = from({-1.5f, 0.4f, 6.8f}), v = from({1.4f, 0.7f, 6.8f});
                const auto old = depthOf(before, m, tree), now = depthOf(v, m, tree);
                const float brush = 0.35f;
                const CoveredShells was(m, tree, before, old, shells, brush), is(was, v, brush);
                ScreenSculpt first, next;
                ScreenSculpt::Press press;
                press.each = each, press.atReach = [&](uint32_t i) { return was(i) ? PictureWeights::kCovered : 1.0f; };
                CHECK(first.begin(before, *old) && next.begin(v, *now));
                first.roam(), next.roam(), first.ground(m, press);
                CHECK(next.goesOnFrom(first));
                const ScreenSculpt::Covering by = next.coverAnew(is.shells().id, is.lift(), {});
                size_t covered = 0, missed = 0, wrong = 0, unlikeOld = 0;
                for (const auto& [i, gone] : next.whatIsCovered()) {
                    const glm::vec4 q = v.proj * v.view * glm::vec4(m.positions[i], 1.0f);
                    if (!(std::abs(q.x) < q.w && std::abs(q.y) < q.w)) continue;
                    const bool rays = is(i);
                    covered += rays, missed += rays && !gone, wrong += gone && !rays, unlikeOld += rays != was(i);
                }
                std::printf("  skin %.3f, ball %d rows, %.0f times nearer, one point of %zu: %zu covered by the rays, %zu taken for free, %zu free for covered (the old view: %zu unlike); %zu not known; %.0f looked at for each point\n", double(apart), up, double(zoom), each, covered, missed, wrong, unlikeOld, by.unknown,
                            double(by.looked) / double(next.groundPoints()));
                CHECK(covered > 200 && unlikeOld > 100); // (else it says nothing)
                CHECK((missed + wrong) * 50 <= covered);
                CHECK(by.looked <= 600 * next.groundPoints()); // (its price: a layer behind a layer all over the view is the dearest there is)
            }
    }
    }
}

// Two layers at a slant. A roof of the point's own skin rising away over it, with another piece in between here and there: the roof has some point close by at any depth,
// and still the piece comes first. And a ridge of its own skin, seen from the side, before a sheet of another piece: what stands behind the ridge is free, as for the ray.
TEST(screen_sculpt_what_covers_what_beside_a_slanting_wall_and_an_own_ridge) {
    constexpr float kApart = 0.01f;
    const auto strip = [](const std::vector<glm::vec2>& corners, float deep) { // (corners: x, z; `deep` to both sides in y)
        std::vector<glm::vec2> way;
        for (size_t k = 0; k + 1 < corners.size(); ++k) {
            const int n = std::max(int(glm::distance(corners[k], corners[k + 1]) / kApart), 1);
            for (int i = 0; i < n; ++i) way.push_back(glm::mix(corners[k], corners[k + 1], float(i) / float(n)));
        }
        Mesh m;
        const int rows = int(2.0f * deep / kApart), along = int(way.size());
        for (int j = 0; j < rows; ++j)
            for (const glm::vec2& q : way) m.positions.push_back({q.x, -deep + kApart * float(j), q.y});
        for (int j = 0; j + 1 < rows; ++j)
            for (int i = 0; i + 1 < along; ++i) {
                const uint32_t a = uint32_t(j * along + i), b = a + 1, c = a + uint32_t(along), d = c + 1;
                m.triangles.push_back({a, b, d}), m.triangles.push_back({a, d, c});
            }
        return m;
    };
    std::vector<glm::vec2> ridge;
    for (int i = 0; i <= 200; ++i) {
        const float x = -1.0f + 0.01f * float(i);
        ridge.push_back({x, 0.35f * std::exp(-x * x / 0.0144f)});
    }
    struct Scene {
        const char* name;
        Mesh skin, other;
        glm::vec3 before, now; // from where it is seen
    };
    const Scene scenes[] = {
        {"a slanting roof", strip({{0.9f, 1.3f}, {-0.8f, 0.45f}, {-0.9f, 0.2f}, {-0.8f, 0.0f}, {0.9f, 0.0f}}, 0.7f), strip({{0.5f, 0.25f}, {-0.5f, 0.25f}}, 0.5f), {-1.0f, 0.4f, 6.8f}, {1.4f, 0.7f, 6.8f}},
        {"an own ridge", strip(ridge, 0.7f), strip({{-1.6f, 0.9f}, {0.4f, 0.9f}}, 0.7f), {0.5f, 0.3f, 6.9f}, {-4.0f, 0.5f, 5.6f}},
    };
    for (const Scene& scene : scenes) {
        Mesh m = mergeMeshes({&scene.skin, &scene.other});
        m.rebuildTopology(), m.recomputeAllNormals();
        BVH tree;
        tree.build(m), m.clearDirty();
        const std::shared_ptr<const Shells> shells = shellsIn(m);
        CHECK(shells && shells->count == 2);
        const uint32_t own = uint32_t(scene.skin.positions.size());
        const glm::vec3 look(0.0f, 0.0f, 0.3f);
        for (const size_t each : {size_t(1), size_t(4)}) {
            const auto from = [&](const glm::vec3& at) {
                ScreenSculpt::View v = seen(look + at, look, false);
                v.proj = glm::perspective(0.3f, 1.0f, 0.1f, 20.0f);
                return v;
            };
            const ScreenSculpt::View before = from(scene.before), v = from(scene.now);
            const auto old = depthOf(before, m, tree), now = depthOf(v, m, tree);
            const CoveredShells was(m, tree, before, old, shells, 0.35f), is(was, v, 0.35f);
            ScreenSculpt first, next;
            ScreenSculpt::Press press;
            press.each = each, press.atReach = [&](uint32_t i) { return was(i) ? PictureWeights::kCovered : 1.0f; };
            CHECK(first.begin(before, *old) && next.begin(v, *now));
            first.roam(), next.roam(), first.ground(m, press);
            CHECK(next.goesOnFrom(first));
            const ScreenSculpt::Covering by = next.coverAnew(is.shells().id, is.lift(), {});
            size_t covered = 0, missed = 0, wrong = 0, behindOwn = 0;
            for (const auto& [i, gone] : next.whatIsCovered()) {
                const glm::vec4 q = v.proj * v.view * glm::vec4(m.positions[i], 1.0f);
                if (!(std::abs(q.x) < q.w && std::abs(q.y) < q.w)) continue;
                const bool rays = is(i);
                covered += rays, missed += rays && !gone, wrong += gone && !rays;
                if (i < own && !rays && glm::dot(m.normals[i], glm::normalize(look + scene.now - m.positions[i])) > 0.1f) { // (free although something lies before it: its own skin comes first)
                    RayHit hit;
                    behindOwn += surfaceRaycast(m, tree, m.positions[i] + is.lift() * glm::normalize(look + scene.now - m.positions[i]), glm::normalize(look + scene.now - m.positions[i]), hit);
                }
            }
            std::printf("  %s, one point of %zu: %zu covered by the rays, %zu taken for free, %zu free for covered; %zu behind their own skin first; %.0f looked at for each point\n", scene.name, each, covered, missed, wrong, behindOwn,
                        double(by.looked) / double(next.groundPoints()));
            CHECK(covered * each > 1000 && behindOwn * each > 1000); // (else it says nothing)
            CHECK((missed + wrong) * 50 <= covered);
        }
    }
}
