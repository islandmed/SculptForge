// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// ScreenSculpt::pen(): the dabs are the way's, not the pen's speed or how often it reports; between them the picture goes on smoothly.
#include "TestHarness.h"

#include "core/ScreenSculpt.h"
#include "core/StrokePath.h"

#include <glm/gtc/matrix_transform.hpp>

#include <cmath>
#include <cstdio>
#include <vector>

using namespace sf;

namespace {

constexpr int kSize = 320;
constexpr float kR = 50.0f, kSpacing = kR * 0.15f; // pixels

ScreenSculpt::View view() {
    ScreenSculpt::View v;
    v.view = glm::lookAt(glm::vec3(0.0f, 0.0f, 3.0f), glm::vec3(0.0f), glm::vec3(0.0f, 1.0f, 0.0f));
    v.proj = glm::perspective(0.6f, 1.0f, 0.1f, 10.0f);
    v.width = v.height = kSize;
    return v;
}

std::vector<float> waves(const ScreenSculpt::View& v) {
    std::vector<float> depth(size_t(kSize) * kSize);
    for (int y = 0; y < kSize; ++y)
        for (int x = 0; x < kSize; ++x) {
            const glm::vec4 c = v.proj * v.view * glm::vec4(0.0f, 0.0f, 0.06f * std::sin(float(x) * 0.09f) * std::cos(float(y) * 0.07f), 1.0f);
            depth[size_t(y) * kSize + size_t(x)] = c.z / c.w * 0.5f + 0.5f;
        }
    return depth;
}

struct Play {
    ScreenSculpt pic;
    float jump = 0.0f; // the most a pixel goes from one report of the pen to the next
    size_t reports = 0;
    std::vector<float> before;
};

// A straight stroke of 19.4 spacings; the pen reports where `at` says, from 0 to 1.
template <class F> Play play(BrushType brush, int reports, F at) {
    Play p;
    const ScreenSculpt::View v = view();
    CHECK(p.pic.begin(v, waves(v)));
    const glm::vec2 a(80.0f, 120.0f), b = a + glm::normalize(glm::vec2(3.0f, 1.0f)) * (19.4f * kSpacing);
    glm::vec2 last = a;
    for (int i = 0; i <= reports; ++i) {
        const glm::vec2 x = glm::mix(a, b, float(at(double(i) / reports)));
        ScreenSculpt::Dab d;
        d.x = x.x, d.y = x.y, d.radius = kR, d.strength = 0.5f, d.brush = brush, d.share = glm::distance(x, last) / kSpacing;
        last = x;
        CHECK(p.pic.pen(d));
        p.pic.takeChanged();
        const std::span<const float> now = p.pic.moved();
        if (i > 1)
            for (size_t k = 0; k < now.size(); ++k) p.jump = std::max(p.jump, std::abs(now[k] - p.before[k]));
        p.before.assign(now.begin(), now.end());
        ++p.reports;
    }
    p.pic.lift();
    return p;
}

} // namespace

TEST(screen_sculpt_the_pens_speed_makes_no_other_dabs) {
    for (const BrushType brush : {BrushType::Standard, BrushType::Clay, BrushType::Flatten, BrushType::Crease}) {
        const Play quick = play(brush, 9, [](double t) { return t; });
        const Play slow = play(brush, 700, [](double t) { return t; });
        const Play uneven = play(brush, 160, [](double t) { return t * t * (3.0 - 2.0 * t); });
        float most = 0.0f;
        for (float m : quick.pic.moved()) most = std::max(most, std::abs(m));
        CHECK(quick.pic.dabs() == 20); // (one at the press, one a spacing; the last 0.4 of one makes none)
        for (const Play* other : {&slow, &uneven}) {
            CHECK(other->pic.dabs() == 20);
            const auto a = quick.pic.onMesh(nullptr, nullptr), b = other->pic.onMesh(nullptr, nullptr);
            CHECK(a.size() == b.size());
            float apart = 0.0f, picture = 0.0f;
            for (size_t i = 0; i < std::min(a.size(), b.size()); ++i) {
                apart = std::max(apart, glm::distance(a[i].kernel.center, b[i].kernel.center) / a[i].kernel.r);
                CHECK(a[i].share == 1.0f);
            }
            for (size_t i = 0; i < quick.pic.moved().size(); ++i) picture = std::max(picture, std::abs(quick.pic.moved()[i] - other->pic.moved()[i]));
            std::printf("  %s, %zu reports against %zu: dabs at most %.6f radii apart, the picture %.5f of %.3f px\n", brushName(brush), other->reports, quick.reports, double(apart), double(picture), double(most));
            CHECK(apart < 1e-3f);
            CHECK(picture < 0.01f * most);
        }
        // Seven hundred reports for twenty dabs: no report shows as much as a whole one at once.
        const Play one = play(brush, 1, [](double) { return 0.0; });
        float dab = 0.0f;
        for (float m : one.pic.moved()) dab = std::max(dab, std::abs(m));
        std::printf("  %s: a report moves a pixel %.4f px at most, a dab %.4f\n", brushName(brush), double(slow.jump), double(dab));
        CHECK(slow.jump < 0.25f * dab);
    }
}

TEST(screen_sculpt_a_begun_dab_leaves_nothing_when_the_pen_lifts) {
    const ScreenSculpt::View v = view();
    const std::vector<float> depth = waves(v);
    for (const BrushType brush : {BrushType::Standard, BrushType::Clay}) {
        ScreenSculpt a, b;
        CHECK(a.begin(v, depth));
        CHECK(b.begin(v, depth));
        ScreenSculpt::Dab d;
        d.x = 150.0f, d.y = 160.0f, d.radius = kR, d.strength = 0.5f, d.brush = brush;
        CHECK(a.pen(d));
        CHECK(b.pen(d));
        d.x += 0.6f * kSpacing, d.share = 0.6f;
        CHECK(b.pen(d));
        CHECK(!b.takeChanged().empty()); // (it shows from here on)
        CHECK(!std::equal(a.moved().begin(), a.moved().end(), b.moved().begin()));
        b.lift();
        CHECK(std::equal(a.moved().begin(), a.moved().end(), b.moved().begin()));
        CHECK(std::equal(a.kept().begin(), a.kept().end(), b.kept().begin(), b.kept().end()));
        CHECK(b.dabs() == 1);
        CHECK(b.onMesh(nullptr, nullptr).size() == 1);
        ScreenSculpt next; // (and the next stroke, on that picture, begins with a whole dab again)
        next.beginOn(b);
        CHECK(next.pen(d));
        CHECK(next.dabs() == 1);
    }
}

namespace {

struct Sample {
    float x, y, pressure;
};

// A bend, drawn harder and softer again: what the pen says of it in so many reports.
std::vector<Sample> bend(int reports) {
    std::vector<Sample> s;
    for (int i = 0; i <= reports; ++i) {
        const float t = float(i) / float(reports), a = 3.6f * t;
        s.push_back({160.0f - 70.0f * std::cos(a), 140.0f + 70.0f * std::sin(a), 0.3f + 0.7f * std::sin(3.1416f * t)});
    }
    return s;
}

ScreenSculpt::Dab at(BrushType brush, const PathDab& p) {
    ScreenSculpt::Dab d;
    d.x = p.x, d.y = p.y, d.brush = brush, d.radius = kR * (0.5f + 0.5f * p.pressure), d.strength = 0.6f * p.pressure;
    return d;
}

std::vector<PathDab> path(const std::vector<Sample>& s, float spacing, int parts = 1) {
    std::vector<PathDab> out;
    StrokePath p;
    p.reset(s[0].x, s[0].y);
    PathDab first;
    first.x = s[0].x, first.y = s[0].y, first.pressure = s[0].pressure;
    out.push_back(first);
    for (size_t i = 1; i < s.size(); ++i) p.addSample(s[i].x, s[i].y, s[i - 1].pressure, s[i].pressure, spacing, true, out, parts);
    return out;
}

// As the app feeds it: the pen's path in fixed parts of the usual spacing (App::pictureParts). frame: so many wait, are run as the app takes them from its
// queue (the parts folded, DabQueue::popFolded) and a frame is drawn; 0: each by itself, no frame.
size_t follow(ScreenSculpt& pic, BrushType brush, const std::vector<PathDab>& way, size_t frame = 0) {
    size_t on = 0, folded = 0;
    DabQueue waiting;
    for (size_t i = 0; i < way.size(); ++i) {
        waiting.push(way[i]);
        if (frame && (i + 1) % frame && i + 1 < way.size()) continue;
        while (!waiting.empty()) {
            const PathDab p = frame ? waiting.popFolded(folded) : waiting.pop();
            ScreenSculpt::Dab d = at(brush, p);
            d.share = p.share;
            on += pic.pen(d);
        }
        if (frame) pic.takeChanged();
    }
    pic.lift();
    return on;
}

} // namespace

// However many parts a step is fed in, the dabs the mesh gets and the picture left at the lift are those of five parts, to the bit: pressure that rises and
// falls, a bend, a turn straight back, frames drawn between, parts folded as the app folds those that wait.
TEST(screen_sculpt_more_parts_of_a_step_change_no_bit) {
    const ScreenSculpt::View v = view();
    const std::vector<float> depth = waves(v);
    std::vector<Sample> turned = bend(161);
    for (int i = 1; i <= 40; ++i) turned.push_back({turned[size_t(161 - i)].x, turned[size_t(161 - i)].y, 1.0f - 0.02f * float(i)});
    CHECK(picturePartsOf(kSpacing) > 5);
    for (const BrushType brush : {BrushType::Standard, BrushType::Clay, BrushType::Flatten, BrushType::Crease})
        for (const std::vector<Sample>& s : {bend(701), bend(10), turned}) {
            ScreenSculpt five;
            CHECK(five.begin(v, depth));
            follow(five, brush, path(s, kSpacing, 5));
            const auto a = five.onMesh(nullptr, nullptr);
            CHECK(!a.empty());
            for (const int parts : {picturePartsOf(kSpacing), 64, 256})
              for (const size_t frame : {size_t(1), size_t(3), size_t(1000)}) {
                ScreenSculpt many;
                CHECK(many.begin(v, depth));
                follow(many, brush, path(s, kSpacing, parts), frame);
                const auto b = many.onMesh(nullptr, nullptr);
                CHECK(a.size() == b.size());
                size_t other = 0;
                for (size_t i = 0; i < std::min(a.size(), b.size()); ++i) {
                    const PlaneKernel &p = a[i].kernel, &q = b[i].kernel;
                    other += p.center != q.center || p.areaNormal != q.areaNormal || p.areaCenter != q.areaCenter || p.strokeDir != q.strokeDir || p.r != q.r ||
                             p.s != q.s || p.sign != q.sign || a[i].share != b[i].share;
                }
                CHECK(other == 0);
                CHECK(std::equal(five.moved().begin(), five.moved().end(), many.moved().begin(), many.moved().end()));
                CHECK(std::equal(five.depths().begin(), five.depths().end(), many.depths().begin(), many.depths().end()));
                CHECK(std::equal(five.kept().begin(), five.kept().end(), many.kept().begin(), many.kept().end()));
                if (other) std::printf("  %s, %d parts: %zu of %zu dabs are not five parts'\n", brushName(brush), parts, other, a.size());
            }
        }
}

TEST(screen_sculpt_on_a_bend_the_pens_dabs_are_those_of_the_brush_on_the_mesh) {
    const ScreenSculpt::View v = view();
    const std::vector<float> depth = waves(v);
    for (const BrushType brush : {BrushType::Standard, BrushType::Clay}) {
        std::vector<ScreenSculpt::OnMesh> most;
        for (const int reports : {701, 161, 10}) {
            const std::vector<Sample> s = bend(reports);
            ScreenSculpt mine, today;
            CHECK(mine.begin(v, depth));
            CHECK(today.begin(v, depth));
            follow(mine, brush, path(s, kSpacing, picturePartsOf(kSpacing)));
            for (const PathDab& p : path(s, kSpacing)) CHECK(today.dab(at(brush, p))); // (App::strokeTo's spacing for the brush on the mesh)
            const auto a = mine.onMesh(nullptr, nullptr), b = today.onMesh(nullptr, nullptr);
            if (most.empty()) most = a;
            const auto apart = [](const std::vector<ScreenSculpt::OnMesh>& p, const std::vector<ScreenSculpt::OnMesh>& q, float& size, float& strength) {
                float far = 0.0f;
                size = strength = 0.0f;
                for (size_t i = 0; i < std::min(p.size(), q.size()); ++i) {
                    far = std::max(far, glm::distance(p[i].kernel.center, q[i].kernel.center) / q[i].kernel.r);
                    size = std::max(size, std::abs(p[i].kernel.r / q[i].kernel.r - 1.0f)), strength = std::max(strength, std::abs(p[i].kernel.s - q[i].kernel.s));
                }
                return far;
            };
            float size, strength, size2, strength2;
            const float far = apart(a, b, size, strength), other = apart(a, most, size2, strength2);
            std::printf("  a bend, %s, %d reports: %zu dabs (today %zu), at most %.4f radii from today's, size %.4f, strength %.4f; from those of 701 reports %.4f\n", brushName(brush), reports, a.size(),
                        b.size(), double(far), double(size), double(strength), double(other));
            CHECK(a.size() == b.size()); // (one more or fewer is a brush's width at the lift)
            CHECK(far < 1e-4f);
            CHECK(size < 1e-4f);
            CHECK(strength < 1e-4f);
            CHECK(reports < 100 || other < 0.05f);
        }
    }
}

TEST(screen_sculpt_a_press_beside_the_model_begins_where_the_pen_comes_onto_it) {
    const ScreenSculpt::View v = view();
    std::vector<float> depth = waves(v);
    for (int y = 0; y < kSize; ++y)
        for (int x = 0; x < 150; ++x) depth[size_t(y) * kSize + size_t(x)] = 1.0f; // (nothing there)
    const std::vector<Sample> s = {{40.0f, 160.0f, 1.0f}, {70.0f, 161.0f, 1.0f}, {130.0f, 160.0f, 1.0f}, {180.0f, 158.0f, 1.0f}, {240.0f, 160.0f, 1.0f}};
    ScreenSculpt mine, today;
    CHECK(mine.begin(v, depth));
    CHECK(today.begin(v, depth));
    CHECK(!mine.pen(at(BrushType::Clay, path(s, kSpacing)[0]))); // (no surface under the brush, and nothing laid)
    CHECK(mine.dabs() == 0);
    mine.lift();
    const std::vector<PathDab> fine = path(s, kSpacing, picturePartsOf(kSpacing));
    const size_t on = follow(mine, BrushType::Clay, fine);
    CHECK(on > 0 && on < fine.size());
    for (const PathDab& p : path(s, kSpacing)) today.dab(at(BrushType::Clay, p));
    const auto a = mine.onMesh(nullptr, nullptr), b = today.onMesh(nullptr, nullptr);
    std::printf("  beside the model: %zu dabs, today %zu\n", a.size(), b.size());
    CHECK(a.size() == b.size() && !a.empty());
    for (size_t i = 0; i < a.size() && i < b.size(); ++i) CHECK(glm::distance(a[i].kernel.center, b[i].kernel.center) < 0.05f * b[i].kernel.r);
    // Parts folded on the way onto the model (fewer looks there): the same dabs, the first one in the same place, to the bit.
    for (const size_t frame : {size_t(3), size_t(1000)}) {
        ScreenSculpt folded;
        CHECK(folded.begin(v, depth));
        follow(folded, BrushType::Clay, fine, frame);
        const auto c = folded.onMesh(nullptr, nullptr);
        CHECK(c.size() == a.size());
        for (size_t i = 0; i < std::min(a.size(), c.size()); ++i) CHECK(a[i].kernel.center == c[i].kernel.center && a[i].kernel.r == c[i].kernel.r && a[i].kernel.s == c[i].kernel.s);
    }
}
