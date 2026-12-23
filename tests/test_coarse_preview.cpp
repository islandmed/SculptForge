// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// render/CoarsePreview: a dab shown on a coarse level before the solver has run it. The shape it shows is the solver's within half a
// pixel, and a point takes its exact place only once the solver has passed the last dab shown on it (never back and forward again).
#include "TestHarness.h"

#include "core/Primitives.h"
#include "core/ThreadPool.h"
#include "core/UploadOrder.h"
#include "render/CoarsePreview.h"
#include "render/PreviewWorker.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <numeric>
#include <stdexcept>
#include <thread>

using namespace sf;

namespace {

struct Scene {
    Document doc;
    UploadOrder order;
    CoarseLevels levels;
    explicit Scene(int subdivisions = 8) { // 655k vertices, a ball of radius 1
        doc.setMesh(makeIcosphere(subdivisions));
        order.build(doc.mesh);
        levels = buildCoarseLevels(doc.mesh, order);
        doc.syncBvh();
        doc.sculptor.adaptiveDabs = false;
    }
    std::vector<uint32_t> cells(int level) const {
        std::vector<uint32_t> c(levels.levels[size_t(level)].keys.size());
        std::iota(c.begin(), c.end(), levels.levels[size_t(level)].base);
        return c;
    }
};

DabParams dabAt(const glm::vec3& at, float radius) {
    DabParams p;
    p.center = at;
    p.viewDir = glm::vec3(0.0f, 0.0f, -1.0f);
    p.radius = radius;
    p.strength = 0.5f;
    p.pressure = 1.0f;
    return p;
}

} // namespace

TEST(coarse_preview_shows_standard_where_the_solver_puts_it) {
    Scene s;
    const float radius = 0.4f, px = radius / 240.0f;
    Symmetry sym;
    sym.x = true;
    CoarsePreview preview;
    preview.begin(s.levels, 0);
    CHECK(preview.active());
    s.doc.sculptor.beginStroke(s.doc.mesh, "Standard", -1);
    for (int i = 0; i < 10; ++i) {
        const DabParams p = dabAt(glm::normalize(glm::vec3(0.15f + 0.06f * float(i), 0.1f, 1.0f)), radius);
        CHECK(CoarsePreview::supports(BrushType::Standard, p));
        CHECK(preview.dab(BrushType::Standard, p, sym, uint64_t(i + 1)) > 100);
        s.doc.sculptor.dab(s.doc.mesh, s.doc.bvh, BrushType::Standard, p, sym);
    }
    s.doc.undo.push(s.doc.sculptor.endStroke());
    std::vector<uint32_t> clusters(s.order.clusters().size());
    std::iota(clusters.begin(), clusters.end(), 0u);
    const std::vector<glm::vec3> before = s.levels.positions;
    updateCoarseLevels(s.levels, s.doc.mesh, s.order, clusters);
    float worst = 0.0f, highest = 0.0f;
    for (size_t k = 0; k < preview.shown().size(); ++k) {
        const glm::vec3 exact = s.levels.positions[preview.base() + k];
        worst = std::max(worst, glm::distance(preview.shown()[k], exact) / px);
        highest = std::max(highest, glm::distance(before[preview.base() + k], exact) / px);
    }
    std::printf("  %zu points, moved up to %.1f px, preview off by up to %.3f px\n", preview.shown().size(), double(highest), double(worst));
    CHECK(highest > 20.0f);
    CHECK(worst < 0.5f);
}

TEST(coarse_preview_a_stroke_tried_out_can_be_taken_back) {
    Scene s(7);
    CoarsePreview preview;
    preview.begin(s.levels, 0);
    preview.dab(BrushType::Standard, dabAt(glm::vec3(0.0f, 0.0f, 1.0f), 0.3f), {}, 1);
    const std::vector<glm::vec3> one(preview.shown().begin(), preview.shown().end()), oneN(preview.shownNormals().begin(), preview.shownNormals().end());
    const size_t waiting = preview.waiting();
    std::vector<std::pair<uint32_t, uint32_t>> runs;
    preview.takeChanged(runs);
    const auto next = [&](uint64_t number) { // two dabs of the next stroke, overlapping the first one's
        preview.dab(BrushType::Standard, dabAt(glm::normalize(glm::vec3(0.2f, 0.0f, 1.0f)), 0.3f), {}, number);
        preview.dab(BrushType::Standard, dabAt(glm::normalize(glm::vec3(0.4f, 0.0f, 1.0f)), 0.3f), {}, number + 1);
        return std::vector<glm::vec3>(preview.shown().begin(), preview.shown().end());
    };
    preview.tryOut();
    const std::vector<glm::vec3> tried = next(2);
    CHECK(tried != one && preview.waiting() > waiting);
    preview.takeChanged(runs);
    preview.takeBack();
    CHECK(std::equal(one.begin(), one.end(), preview.shown().begin()) && std::equal(oneN.begin(), oneN.end(), preview.shownNormals().begin()));
    CHECK(preview.waiting() == waiting);
    preview.takeChanged(runs);
    CHECK(!runs.empty()); // (what went back is sent)
    // Kept: nothing left to take back. And the same dabs come out the same as before.
    preview.tryOut();
    CHECK(next(2) == tried);
    preview.keep();
    preview.takeBack();
    CHECK(std::equal(tried.begin(), tried.end(), preview.shown().begin()));
}

TEST(coarse_preview_a_point_waits_for_the_last_dab_shown_on_it) {
    Scene s(7);
    CoarsePreview preview;
    preview.begin(s.levels, 0);
    const std::vector<uint32_t> cells = s.cells(0);
    const std::vector<glm::vec3> start(preview.shown().begin(), preview.shown().end());
    // Two dabs shown, apart but overlapping; the solver has run neither.
    preview.dab(BrushType::Standard, dabAt(glm::vec3(0.0f, 0.0f, 1.0f), 0.3f), {}, 1);
    const std::vector<glm::vec3> one(preview.shown().begin(), preview.shown().end());
    preview.dab(BrushType::Standard, dabAt(glm::normalize(glm::vec3(0.4f, 0.0f, 1.0f)), 0.3f), {}, 2);
    const std::vector<glm::vec3> two(preview.shown().begin(), preview.shown().end());
    std::vector<uint8_t> first(two.size()), second(two.size());
    size_t both = 0, onlyFirst = 0;
    for (size_t k = 0; k < two.size(); ++k) {
        first[k] = one[k] != start[k], second[k] = two[k] != one[k];
        both += first[k] && second[k], onlyFirst += first[k] && !second[k];
    }
    std::printf("  %zu points: %zu moved by both dabs, %zu by the first alone\n", two.size(), both, onlyFirst);
    CHECK(both > 50 && onlyFirst > 50);
    const size_t waiting = preview.waiting();
    std::vector<std::pair<uint32_t, uint32_t>> runs;
    preview.takeChanged(runs);
    CHECK(!runs.empty());
    // A catch-up batch while both wait to be run: it carries what the solver has passed (dab 3 of an earlier stroke would be 0 here:
    // number 1 is the first, so nothing passed is no result at all; an earlier number than any mark releases none).
    // The stroke's numbers start at 11 in this second preview, the solver has passed 10.
    CoarsePreview later;
    later.begin(s.levels, 0);
    later.dab(BrushType::Standard, dabAt(glm::vec3(0.0f, 0.0f, 1.0f), 0.3f), {}, 11);
    const std::vector<glm::vec3> shown(later.shown().begin(), later.shown().end());
    const size_t held = later.waiting();
    later.exact({}, {}, {}, 10);
    CHECK(later.waiting() == held && std::equal(shown.begin(), shown.end(), later.shown().begin()));
    // The solver has run the first dab: the exact points of all it moved, and some the second one's preview stands on.
    std::vector<glm::vec3> after(start);
    for (size_t k = 0; k < after.size(); ++k)
        if (first[k]) after[k] = start[k] * 1.001f;
    preview.exact(cells, after, std::span<const glm::vec3>(), 1);
    CHECK(preview.waiting() < waiting && preview.waiting() > 0);
    size_t wrong = 0;
    for (size_t k = 0; k < after.size(); ++k) {
        if (second[k]) wrong += preview.shown()[k] != two[k];       // still the preview: not back to before the second dab
        else if (first[k]) wrong += preview.shown()[k] != after[k]; // its last dab is passed: exact
    }
    CHECK(wrong == 0);
    // The second one passed, and it moved nothing (masked, dropped): the result names no cell, the points go to the exact ones all the same.
    preview.exact({}, {}, {}, 2);
    CHECK(preview.waiting() == 0);
    CHECK(std::equal(after.begin(), after.end(), preview.shown().begin()));
    preview.takeChanged(runs);
    CHECK(!runs.empty());
    preview.takeChanged(runs);
    CHECK(runs.empty()); // (sent once)
    // An exact result where nothing waits shows at once; undo and the like show exact whatever waits.
    std::vector<glm::vec3> moved(after);
    moved[5] *= 1.01f;
    preview.exact(cells, moved, std::span<const glm::vec3>(), 2);
    CHECK(preview.shown()[5] == moved[5]);
    preview.dab(BrushType::Standard, dabAt(glm::vec3(0.0f, 0.0f, 1.0f), 0.3f), {}, 3);
    CHECK(preview.waiting() > 0);
    preview.showExact();
    CHECK(preview.waiting() == 0 && std::equal(moved.begin(), moved.end(), preview.shown().begin()));
}

TEST(coarse_preview_is_the_same_with_multithreading_off_and_falls_back_where_it_would_lie) {
    Scene s(7);
    std::vector<glm::vec3> result[2];
    for (const bool threads : {true, false}) {
        ThreadPool::shared().setSerial(!threads);
        CoarsePreview preview;
        preview.begin(s.levels, 0);
        for (int i = 0; i < 6; ++i) preview.dab(BrushType::Standard, dabAt(glm::normalize(glm::vec3(0.1f * float(i), 0.2f, 1.0f)), 0.5f), {}, uint64_t(i + 1));
        result[threads].assign(preview.shown().begin(), preview.shown().end());
        ThreadPool::shared().setSerial(false);
    }
    CHECK(result[0] == result[1]);
    DabParams p = dabAt(glm::vec3(0.0f, 0.0f, 1.0f), 0.3f);
    CHECK(!CoarsePreview::supports(BrushType::Clay, p));
    CHECK(!CoarsePreview::supports(BrushType::Smooth, p));
    p.accumulate = false;
    CHECK(!CoarsePreview::supports(BrushType::Standard, p));
    CoarsePreview preview;
    preview.begin(s.levels, 0);
    CHECK(preview.dab(BrushType::Standard, p, {}, 1) == 0 && preview.waiting() == 0);
}

TEST(coarse_preview_pick_finds_the_front_of_the_shown_surface) {
    Scene s(7);
    CoarsePreview preview;
    CoarsePreview::prepare(s.levels);
    std::vector<uint32_t>().swap(s.levels.indices); // (as the renderer does once they are on the GPU)
    preview.begin(s.levels, 0);
    CHECK(preview.active());
    glm::vec3 at, n;
    CHECK(preview.pick(glm::vec3(0.2f, 0.1f, 5.0f), glm::vec3(0.0f, 0.0f, -1.0f), at, n));
    CHECK(std::abs(glm::length(at) - 1.0f) < 0.01f && at.z > 0.0f && n.z > 0.8f);
    const float height = glm::length(at);
    preview.dab(BrushType::Standard, dabAt(at, 0.3f), {}, 1);
    glm::vec3 raised;
    CHECK(preview.pick(glm::vec3(0.2f, 0.1f, 5.0f), glm::vec3(0.0f, 0.0f, -1.0f), raised, n));
    CHECK(glm::length(raised) > height + 0.004f); // (0.5 x 0.3 x 0.06 = 0.009 at the middle)
    CHECK(!preview.pick(glm::vec3(3.0f, 0.0f, 5.0f), glm::vec3(0.0f, 0.0f, -1.0f), at, n));
    // A group picks on the surface as it began, whatever its dabs do; the next one on what they left.
    preview.beginGroup();
    preview.dab(BrushType::Standard, dabAt(raised, 0.3f), {}, 2);
    glm::vec3 same, next;
    CHECK(preview.pick(glm::vec3(0.2f, 0.1f, 5.0f), glm::vec3(0.0f, 0.0f, -1.0f), same, n) && same == raised);
    preview.beginGroup();
    CHECK(preview.pick(glm::vec3(0.2f, 0.1f, 5.0f), glm::vec3(0.0f, 0.0f, -1.0f), next, n) && glm::length(next) > glm::length(raised) + 0.004f);
    // The next stroke, on the levels as they are (nothing solved): back to the exact surface, the same tree.
    preview.end();
    preview.begin(s.levels, 0);
    CHECK(preview.active() && preview.pick(glm::vec3(0.2f, 0.1f, 5.0f), glm::vec3(0.0f, 0.0f, -1.0f), at, n) && std::abs(glm::length(at) - height) < 1e-5f);
}

// The preview's thread (render/PreviewWorker.h): the jobs in their order, wait and cancel as the renderer relies on them.
TEST(coarse_preview_thread_runs_its_jobs_in_order) {
    std::vector<int> ran; // (the thread's until wait says it is done)
    std::atomic<bool> begun{false}, go{false};
    PreviewWorker worker;
    for (int i = 0; i < 100; ++i) worker.post([&ran, i] { ran.push_back(i); });
    worker.wait();
    bool ordered = ran.size() == 100;
    for (size_t i = 0; i < ran.size(); ++i) ordered &= ran[i] == int(i);
    CHECK(ordered);
    // cancel: the one running ends, those behind it never run
    ran.clear();
    worker.post([&] {
        begun = true;
        while (!go) std::this_thread::yield();
        ran.push_back(1);
    });
    worker.post([&] { ran.push_back(2); });
    while (!begun) std::this_thread::yield();
    CHECK(worker.more());
    std::thread later([&] { go = true; });
    worker.cancel();
    later.join();
    CHECK(ran.size() <= 2 && !ran.empty() && ran[0] == 1);
    worker.wait();
    // a job that throws ends it until reset
    worker.post([] { throw std::runtime_error("no memory"); });
    worker.wait();
    CHECK(worker.failed());
    ran.clear();
    worker.post([&] { ran.push_back(3); });
    worker.wait();
    CHECK(ran.empty());
    worker.reset();
    CHECK(!worker.failed());
    worker.fail();
    CHECK(worker.failed());
    worker.post([&] { ran.push_back(5); });
    worker.wait();
    CHECK(ran.empty());
    worker.reset();
    worker.post([&] { ran.push_back(4); });
    worker.wait();
    CHECK(ran.size() == 1);
}

// A stroke worked out on the thread leaves the points it leaves without one, to the bit.
TEST(coarse_preview_on_its_thread_shows_the_same_points) {
    Scene s(7);
    Symmetry sym;
    sym.x = true;
    CoarsePreview here, there;
    here.begin(s.levels, 0);
    std::vector<glm::vec3> alone;
    const auto stroke = [&](CoarsePreview& preview, uint64_t i) {
        if (i > 0 && (i - 1) % 4 == 0) preview.beginGroup();
        glm::vec3 at, n;
        if (!preview.pick(glm::vec3(-0.3f + 0.03f * float(i), 0.1f, 5.0f), glm::vec3(0.0f, 0.0f, -1.0f), at, n)) return;
        DabParams p = dabAt(at, 0.3f);
        p.pickNormal = n;
        preview.dab(BrushType::Standard, p, sym, i + 1);
    };
    for (uint64_t i = 0; i < 17; ++i) stroke(here, i);
    alone.assign(here.shown().begin(), here.shown().end());
    here.end(); // (both pick on the levels' one search tree: not at the same time)
    there.begin(s.levels, 0);
    PreviewWorker worker;
    for (uint64_t i = 0; i < 17; ++i) worker.post([&, i] { stroke(there, i); });
    worker.wait();
    CHECK(there.waiting() > 0);
    CHECK(alone.size() == there.shown().size() && std::equal(alone.begin(), alone.end(), there.shown().begin()));
}
