// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// StrokePath / DabQueue (core/StrokePath.h): the stroke that keeps its path when a dab costs more than a frame.
#include "TestHarness.h"

#include "core/Document.h"
#include "core/Primitives.h"
#include "core/StrokePath.h"
#include "render/Camera.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <deque>
#include <utility>
#include <vector>

using namespace sf;

namespace {

bool near(float a, float b, float eps = 1e-3f) { return std::abs(a - b) < eps; }

// The loop App::strokeTo used before StrokePath: straight dabs at even spacing, pressure interpolated.
struct Reference {
    float lx = 0, ly = 0, residual = 0;
    void addSample(float x, float y, float p0, float p1, float spacing, std::vector<PathDab>& out) {
        const float dx = x - lx, dy = y - ly;
        const float len = std::sqrt(dx * dx + dy * dy);
        float travelled = spacing - residual;
        while (travelled <= len) {
            const float u = travelled / len;
            out.push_back({lx + dx * u, ly + dy * u, p0 + (p1 - p0) * u});
            travelled += spacing;
        }
        residual = len - (travelled - spacing);
        lx = x;
        ly = y;
    }
};

float lcg(uint32_t& s) {
    s = s * 1664525u + 1013904223u;
    return float(s >> 8) / float(1 << 24);
}

} // namespace

TEST(stroke_path_straight_matches_the_old_loop) {
    uint32_t seed = 7;
    StrokePath path;
    Reference ref;
    path.reset(10.0f, 20.0f);
    ref.lx = 10.0f;
    ref.ly = 20.0f;
    float x = 10.0f, y = 20.0f, p = 0.5f;
    std::vector<PathDab> a, b;
    for (int i = 0; i < 200; ++i) {
        x += (lcg(seed) - 0.5f) * 60.0f;
        y += (lcg(seed) - 0.5f) * 60.0f;
        const float p1 = lcg(seed);
        const float spacing = 3.0f + lcg(seed) * 12.0f;
        path.addSample(x, y, p, p1, spacing, false, a);
        ref.addSample(x, y, p, p1, spacing, b);
        p = p1;
    }
    CHECK(a.size() == b.size());
    CHECK(a.size() > 50);
    const size_t n = std::min(a.size(), b.size());
    int bad = 0;
    for (size_t i = 0; i < n; ++i)
        if (!near(a[i].x, b[i].x, 0.01f) || !near(a[i].y, b[i].y, 0.01f) || !near(a[i].pressure, b[i].pressure, 1e-4f)) ++bad;
    CHECK(bad == 0);
}

TEST(stroke_path_dabs_are_evenly_spaced) {
    StrokePath path;
    path.reset(0.0f, 0.0f);
    std::vector<PathDab> out;
    path.addSample(500.0f, 0.0f, 1.0f, 1.0f, 12.5f, false, out);
    path.addSample(500.0f, 300.0f, 1.0f, 1.0f, 12.5f, false, out); // a corner: spacing carries over it
    CHECK(out.size() > 60);
    int bad = 0;
    for (size_t i = 1; i < out.size(); ++i) {
        const float d = std::hypot(out[i].x - out[i - 1].x, out[i].y - out[i - 1].y);
        // across the corner the straight distance is shorter than the spacing, never longer
        if (d > 12.5f + 1e-3f || d < 12.5f * 0.7f) ++bad;
    }
    CHECK(bad == 0);
}

TEST(stroke_path_curve_stays_a_curve_when_samples_are_far_apart) {
    // A circle of radius 300 px sampled every 40 degrees: a chord is 205 px long, 18 px off the circle in the middle.
    const float r = 300.0f, step = 40.0f * 3.14159265f / 180.0f;
    auto deviation = [&](bool smooth) {
        StrokePath path;
        path.reset(r, 0.0f);
        std::vector<PathDab> out;
        size_t from = 0;
        for (int k = 1; k <= 8; ++k) {
            path.addSample(r * std::cos(k * step), r * std::sin(k * step), 1.0f, 1.0f, 15.0f, smooth, out);
            if (k == 2) from = out.size(); // the first piece has no earlier point to curve through
        }
        float worst = 0.0f;
        for (size_t i = from; i < out.size(); ++i) worst = std::max(worst, std::abs(std::hypot(out[i].x, out[i].y) - r));
        return worst;
    };
    const float straight = deviation(false), curved = deviation(true);
    CHECK(straight > 15.0f);
    CHECK(curved < 6.0f);
    CHECK(curved < straight * 0.4f);
}

TEST(stroke_path_curve_ends_on_the_sample_and_keeps_the_spacing) {
    StrokePath path;
    path.reset(0.0f, 0.0f);
    std::vector<PathDab> out;
    path.addSample(100.0f, 0.0f, 0.0f, 0.5f, 10.0f, true, out);
    path.addSample(180.0f, 90.0f, 0.5f, 1.0f, 10.0f, true, out);
    path.addSample(200.0f, 250.0f, 1.0f, 0.2f, 10.0f, true, out);
    CHECK(!out.empty());
    // the last dab is within one spacing of the last sample
    CHECK(std::hypot(out.back().x - 200.0f, out.back().y - 250.0f) <= 10.0f + 1e-3f);
    // pressure stays within what the samples carried
    for (const PathDab& d : out) CHECK(d.pressure >= -1e-4f && d.pressure <= 1.0f + 1e-4f);
}

TEST(stroke_path_hairpin_turn_does_not_loop) {
    StrokePath path;
    path.reset(0.0f, 0.0f);
    std::vector<PathDab> out;
    path.addSample(200.0f, 0.0f, 1.0f, 1.0f, 8.0f, true, out);
    path.addSample(0.0f, 10.0f, 1.0f, 1.0f, 8.0f, true, out); // straight back
    for (const PathDab& d : out) {
        CHECK(std::isfinite(d.x) && std::isfinite(d.y));
        CHECK(d.x > -1.0f && d.x < 201.0f);
        CHECK(d.y > -1.0f && d.y < 11.0f);
    }
}

TEST(stroke_path_dense_samples_barely_change) {
    // At ordinary speeds (gaps under two spacings) smoothing does nothing at all.
    uint32_t seed = 3;
    StrokePath s, t;
    s.reset(0, 0);
    t.reset(0, 0);
    std::vector<PathDab> a, b;
    float x = 0, y = 0;
    for (int i = 0; i < 300; ++i) {
        x += 3.0f + lcg(seed) * 4.0f;
        y += (lcg(seed) - 0.5f) * 6.0f;
        s.addSample(x, y, 1.0f, 1.0f, 10.0f, true, a);
        t.addSample(x, y, 1.0f, 1.0f, 10.0f, false, b);
    }
    CHECK(a.size() == b.size());
    for (size_t i = 0; i < std::min(a.size(), b.size()); ++i) CHECK(near(a[i].x, b[i].x) && near(a[i].y, b[i].y));
}

TEST(dab_queue_keeps_order_and_thins_from_the_old_end) {
    DabQueue q;
    for (int i = 0; i < 100; ++i) q.push({float(i), 0.0f, 1.0f});
    CHECK(q.thin(0) == 0 && q.size() == 100); // 0: never
    const size_t dropped = q.thin(24);
    CHECK(q.size() <= 24 && q.size() > 0);
    CHECK(dropped == 100 - q.size());
    float last = -1.0f, newest = 0.0f;
    bool ordered = true;
    while (!q.empty()) {
        const PathDab d = q.pop();
        if (d.x <= last) ordered = false;
        last = d.x;
        newest = d.x;
    }
    CHECK(ordered);
    CHECK(near(newest, 99.0f)); // the newest dab always stays
}

TEST(dab_queue_invariant_a_replayed_stroke_keeps_its_whole_path) {
    DabQueue q;
    q.keep(true);
    for (int i = 0; i < 50; ++i) q.push({float(i), 0.0f, 1.0f}); // a replayed stroke
    q.keep(false);
    for (int i = 50; i < 100; ++i) q.push({float(i), 0.0f, 1.0f}); // the pen still moving
    q.thin(4);
    size_t kept = 0, live = 0;
    float last = -1.0f;
    while (!q.empty()) {
        const PathDab d = q.pop();
        CHECK(d.x > last); // in the order drawn
        last = d.x;
        if (d.keep) CHECK(near(d.x, float(kept))); // every point of the replayed path, none skipped
        (d.keep ? kept : live) += 1;
    }
    CHECK(kept == 50);
    CHECK(live > 0 && live <= 4);
    CHECK(near(last, 99.0f));
}

TEST(dab_queue_invariant_a_dab_keeps_its_number_when_others_are_dropped) {
    DabQueue q;
    for (int i = 0; i < 40; ++i) q.push({float(i), 0.0f, 1.0f});
    CHECK(q.given() == 40 && q.taken() == 0);
    CHECK(q.thin(8) > 0);
    CHECK(q.taken() == q.items().front().number - 1); // (the dropped ones count as taken)
    while (!q.empty()) {
        const PathDab d = q.pop();
        CHECK(d.number == uint64_t(d.x) + 1); // its own, not its place in the queue
    }
    CHECK(q.taken() == 40);
    q.push({0.0f, 0.0f, 1.0f});
    q.clear();
    q.push({0.0f, 0.0f, 1.0f});
    CHECK(q.items().front().number == 42); // the next stroke's are never the last one's again
}

// What a heavy model's stroke hangs on (App::queueDab, queuedView): its dabs are placed long after they were drawn, and the view may have
// turned and zoomed by then. Placed by their numbers, each with the view it was drawn in, they leave the mesh they leave when each is placed as it
// is drawn, bit for bit; all of them placed in the newest view, they don't.
TEST(dab_queue_invariant_dabs_placed_late_land_where_they_were_drawn) {
    const float w = 1200.0f, h = 900.0f;
    const Mesh ball = makeIcosphere(7); // 164k vertices, radius 1
    Camera drawnIn;
    drawnIn.aspect = w / h;
    Camera turned = drawnIn;
    turned.orbit(120.0f, 40.0f);
    turned.zoom(2.0f);
    CHECK(!(turned == drawnIn));
    const int dabs = 24;
    const auto cameraAt = [&](int i) -> const Camera& { return i < dabs / 2 ? drawnIn : turned; };
    const auto pointAt = [&](int i) { return PathDab{420.0f + 14.0f * float(i), 400.0f + 4.0f * float(i), 1.0f}; };
    const auto start = [&](Document& d) {
        d.setMesh(ball);
        d.syncBvh();
        d.sculptor.beginStroke(d.mesh, "Standard");
    };
    const auto place = [&](Document& d, const PathDab& at, const Camera& cam) {
        glm::vec3 from, dir;
        cam.screenRay(at.x, at.y, w, h, from, dir);
        RayHit hit;
        const bool met = d.bvh.raycast(d.mesh, from, dir, hit);
        CHECK(met);
        if (!met) return;
        DabParams p;
        p.center = hit.position;
        p.viewDir = cam.forward();
        p.radius = 40.0f * cam.worldPerPixel(hit.position, h);
        p.strength = 0.5f;
        d.sculptor.dab(d.mesh, d.bvh, BrushType::Standard, p, Symmetry{});
    };
    Document asDrawn, late, newest;
    start(asDrawn), start(late), start(newest);
    DabQueue q;
    std::deque<std::pair<uint64_t, Camera>> views; // (from this dab on)
    for (int i = 0; i < dabs; ++i) {
        place(asDrawn, pointAt(i), cameraAt(i));
        q.push(pointAt(i));
        if (views.empty() || !(views.back().second == cameraAt(i))) views.emplace_back(q.given(), cameraAt(i));
    }
    CHECK(views.size() == 2);
    while (!q.empty()) {
        const PathDab d = q.pop();
        place(late, d, d.number >= views[1].first ? views[1].second : views[0].second);
        place(newest, d, views[1].second);
    }
    const auto same = [&](const Mesh& a, const Mesh& b) {
        return a.positions.size() == b.positions.size() && std::memcmp(a.positions.data(), b.positions.data(), a.positions.size() * sizeof(glm::vec3)) == 0;
    };
    CHECK(!same(asDrawn.mesh, ball));
    CHECK(same(asDrawn.mesh, late.mesh));
    CHECK(!same(asDrawn.mesh, newest.mesh)); // (the test can tell)
}

TEST(dab_queue_under_the_limit_is_untouched) {
    DabQueue q;
    for (int i = 0; i < 10; ++i) q.push({float(i), 0.0f, 1.0f});
    CHECK(q.thin(24) == 0);
    CHECK(q.size() == 10);
    DabQueue one;
    one.push({1.0f, 1.0f, 1.0f});
    CHECK(one.thin(1) == 0 && one.size() == 1);
}

TEST(stroke_backlog_invariant_large_brushes_keep_their_queue) {
    // The promise of the 25 ms queue (HardwareTier strokeBacklogMs) over every dab cost (0.05-300 ms) and brush size
    // (1-2000 px): a brush of 240 px or more keeps exactly the queue it had at 50 ms (its dabs are not thinned harder),
    // a larger brush never keeps fewer waiting dabs than a smaller one at the same cost, and no brush keeps fewer than
    // the slow-dab floor (one dab, or kStrokeBacklogMinDabs where dabs are quick).
    const double tier = 0.025, floorSeconds = 0.15;
    for (double dab = 0.00005; dab <= 0.3; dab *= 1.25) {
        size_t previous = 0;
        for (float radius = 1.0f; radius <= 2000.0f; radius *= 1.1f) {
            const size_t limit = strokeBacklogLimit(dab, -1, strokeBacklogSecondsFor(radius, tier), 4, floorSeconds);
            const size_t floor = strokeBacklogLimit(dab, -1, 0.0, 4, floorSeconds);
            CHECK(limit >= floor && limit >= 1);
            CHECK(limit >= previous);
            if (radius >= 240.0f) CHECK(limit == strokeBacklogLimit(dab, -1, 0.05, 4, floorSeconds));
            previous = limit;
        }
    }
}

TEST(stroke_backlog_keeps_a_heavy_brush_near_the_pointer) {
    // About 50 ms of dabs may wait: a 45 ms dab on a 21M-triangle mesh keeps the floor of 4 (0.9.6 kept 24, a
    // second behind the pointer), a cheap dab keeps hundreds so a fast small brush keeps its spacing.
    CHECK(strokeBacklogLimit(0.045) == 4);
    CHECK(strokeBacklogLimit(0.0001) == 500);
    CHECK(strokeBacklogLimit(0.0) == 4);        // not measured yet
    CHECK(strokeBacklogLimit(0.045, 0) == 0);   // SF_STROKE_BACKLOG=0: never thinned
    CHECK(strokeBacklogLimit(0.0001, 10) == 10); // a fixed limit
    // A floor in time: slow dabs keep fewer waiting (at least one), quick ones the usual floor.
    CHECK(strokeBacklogLimit(0.07, -1, 0.05, 4, 0.15) == 2);  // a 240 px dab on a 28M scan: two waiting, not four
    CHECK(strokeBacklogLimit(0.04, -1, 0.05, 4, 0.15) == 3);
    CHECK(strokeBacklogLimit(0.02, -1, 0.05, 4, 0.15) == 4);
    CHECK(strokeBacklogLimit(0.0001, -1, 0.05, 4, 0.15) == 500);
    CHECK(strokeBacklogLimit(0.0, -1, 0.05, 4, 0.15) == 4);
    CHECK(strokeBacklogLimit(0.2, -1, 0.05, 4, 0.15) == 1);    // slower still: one
    // The floor tier's 25 ms (HardwareTier strokeBacklogMs): half the work waits, but a large brush keeps the dabs it had
    // at 50 ms (its time floor of 1-4 decides, not the budget), and a cheap dab still keeps hundreds.
    for (double dab : {0.012, 0.02, 0.04, 0.07, 0.2})
        CHECK(strokeBacklogLimit(dab, -1, 0.025, 4, 0.15) == strokeBacklogLimit(dab, -1, 0.05, 4, 0.15));
    CHECK(strokeBacklogLimit(0.0001, -1, 0.025, 4, 0.15) == 250);
    CHECK(strokeBacklogLimit(0.003, -1, 0.025, 4, 0.15) == 8);  // a 25 px dab on a 112M scan: 8 waiting, as SF_STROKE_BACKLOG=8
    CHECK(strokeBacklogLimit(0.003, -1, 0.05, 4, 0.15) == 16);
    // A large brush keeps the queue it had at 50 ms: twice the tier's work from 240 px, the tier's own up to 120 px.
    CHECK(strokeBacklogSecondsFor(25.0f, 0.025) == 0.025);
    CHECK(strokeBacklogSecondsFor(120.0f, 0.025) == 0.025);
    CHECK(std::abs(strokeBacklogSecondsFor(180.0f, 0.025) - 0.0375) < 1e-9);
    CHECK(strokeBacklogSecondsFor(240.0f, 0.025) == 0.05);
    CHECK(strokeBacklogSecondsFor(600.0f, 0.025) == 0.05);
    CHECK(strokeBacklogLimit(0.006, -1, strokeBacklogSecondsFor(240.0f, 0.025), 4, 0.15) == strokeBacklogLimit(0.006, -1, 0.05, 4, 0.15));
    // Thinned to the limit, the newest dab stays.
    DabQueue q;
    for (int i = 0; i < 30; ++i) q.push(PathDab{float(i), 0.0f, 1.0f});
    q.thin(strokeBacklogLimit(0.045));
    CHECK(q.size() <= 4 && !q.empty());
    PathDab last{};
    while (!q.empty()) last = q.pop();
    CHECK(last.x == 29.0f);
}

// The picture's way in parts (App::pictureParts): the last part of each step is the very dab the mesh gets, whatever the pen does, and none is lost at the lift.
TEST(stroke_path_in_parts_has_the_same_dabs) {
    uint32_t seed = 11;
    const auto u = [&](float a, float b) { return a + (b - a) * lcg(seed); };
    size_t strokes = 0, dabs = 0;
    size_t behind = 0;
    for (int kind = 0; kind < 5; ++kind) // level by whole pixels, slanted, curved, a turn at the end, a brush that grows and shrinks on the way
        for (int k = 0; k < 500; ++k, ++strokes) {
            float spacing = std::max(1.0f, std::round(u(4.0f, k % 4 ? 120.0f : 2000.0f)) * 0.15f); // (up to the most parts a step has)
            float x = std::round(u(200, 900)), y = std::round(u(200, 700)), a = kind ? u(0, 6.28f) : 0.0f, by = u(1, 40);
            if (!kind) by = std::round(by);
            StrokePath whole, fine;
            whole.reset(x, y), fine.reset(x, y);
            std::vector<PathDab> w, f, last;
            for (int i = 0; i < 30; ++i) {
                a += kind == 2 ? 0.1f : kind == 3 && i > 24 ? 0.5f : 0.0f;
                const float x0 = x;
                const size_t from = w.size();
                x += by * std::cos(a), y += by * std::sin(a);
                if (kind == 4) spacing = u(3.0f, 15.0f);
                const int parts = picturePartsOf(spacing);
                whole.addSample(x, y, 0.5f, 1.0f, spacing, true, w);
                fine.addSample(x, y, 0.5f, 1.0f, spacing, true, f, parts);
                behind += w.size() > from && (w[from].x - x0) * (x - x0) < 0.0f;
            }
            float way = 0.0f;
            size_t odd = 0; // parts that say otherwise than their shares
            for (const PathDab& d : f)
                if (way += d.share, odd += d.part != !(way > 0.999f); way > 0.999f) {
                    CHECK(way < 1.001f);
                    way = 0.0f, last.push_back(d);
                }
            CHECK(odd == 0);
            CHECK(last.size() == w.size());
            for (size_t i = 0; i < std::min(w.size(), last.size()); ++i) CHECK(last[i].x == w[i].x && last[i].y == w[i].y && last[i].pressure == w[i].pressure);
            dabs += w.size();
        }
    std::printf("  %zu strokes, %zu dabs, %zu behind the report they came with\n", strokes, dabs, behind);
    CHECK(behind > 0); // (the shrinking brush was played)
}
