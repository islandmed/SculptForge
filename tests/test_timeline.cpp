// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The Sculpt Timeline (core/Timeline.h): seeking, branches, re-tune, the .sfhist sidecar. SF_BENCH_LIMITS=1 adds
// timing checks on a large mesh.
#include "GeomInvariants.h"
#include "TestHarness.h"

#include "core/Benchmark.h"
#include "core/Commands.h"
#include "core/Masking.h"
#include "core/Micro.h"
#include "core/Primitives.h"
#include "core/Project.h"
#include "core/Timeline.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <limits>
#include <memory>
#include <random>

using namespace sf;

namespace {

// One Standard stroke of `dabs` dabs from `a` towards `b` on the unit sphere.
void stroke(Document& d, glm::vec3 a, glm::vec3 b, float radius = 0.3f, int dabs = 4, BrushType t = BrushType::Standard) {
    d.sculptor.beginStroke(d.mesh, brushName(t));
    for (int i = 0; i < dabs; ++i) {
        DabParams p;
        const glm::vec3 dir = glm::normalize(glm::mix(a, b, dabs > 1 ? float(i) / float(dabs - 1) : 0.0f));
        p.center = dir;
        p.viewDir = -dir;
        // On the surface as it is now (earlier strokes may have moved it off the unit sphere), as the app picks.
        if (RayHit hit; d.bvh.raycast(d.mesh, dir * 4.0f, -dir, hit)) p.center = hit.position;
        p.radius = radius;
        p.strength = 0.6f;
        d.sculptor.dab(d.mesh, d.bvh, t, p, Symmetry{});
    }
    d.undo.push(d.sculptor.endStroke());
}

glm::vec3 randomDir(std::mt19937& rng) {
    std::normal_distribution<float> n;
    return glm::normalize(glm::vec3(n(rng), n(rng), n(rng)));
}

float maxDiff(const std::vector<glm::vec3>& a, const std::vector<glm::vec3>& b) {
    if (a.size() != b.size()) return 1e30f;
    float m = 0.0f;
    for (size_t i = 0; i < a.size(); ++i) m = std::max(m, glm::length(a[i] - b[i]));
    return m;
}

bool benchLimits() {
    const char* e = std::getenv("SF_BENCH_LIMITS");
    return e && std::string(e) == "1";
}

} // namespace

TEST(timeline_seek_matches_undo_history) {
    Document d = makeDoc(makeIcosphere(4));
    auto t = Timeline::attach(d);
    t->checkpointEvery = 3;
    std::mt19937 rng(7);
    std::vector<std::vector<glm::vec3>> states{d.mesh.positions};
    for (int i = 0; i < 14; ++i) {
        stroke(d, randomDir(rng), randomDir(rng));
        t->sync(d); // as the app does every frame
        states.push_back(d.mesh.positions);
    }
    CHECK(t->path().size() == 15);
    CHECK(t->cursor() == 14);
    CHECK(t->checkpointCount() >= 4); // steps 0, 3, 6, 9, 12
    // Jump around: every state must come back exactly, whichever way it is reached.
    for (size_t target : {0u, 14u, 7u, 1u, 13u, 6u, 6u, 0u, 9u, 2u, 14u}) {
        CHECK(t->seek(d, target));
        CHECK(t->cursor() == target);
        CHECK(maxDiff(d.mesh.positions, states[target]) == 0.0f);
    }
    // The undo stack still works as before after the timeline moved steps around.
    CHECK(t->seek(d, 14));
    for (int k = 13; k >= 10; --k) {
        CHECK(d.undo.undo(d.mesh, d.bvh));
        CHECK(maxDiff(d.mesh.positions, states[size_t(k)]) == 0.0f);
    }
    CHECK(d.undo.redo(d.mesh, d.bvh));
    CHECK(maxDiff(d.mesh.positions, states[11]) == 0.0f);
    CHECK(t->cursor() == 11);
    // A checkpoint jump is used for a long seek on a run of strokes.
    CHECK(t->seek(d, 0));
    CHECK(t->seek(d, 13));
    CHECK(maxDiff(d.mesh.positions, states[13]) == 0.0f);
    // The normals follow the positions (compared with a full recompute).
    std::vector<glm::vec3> normals = d.mesh.normals;
    d.mesh.recomputeAllNormals();
    CHECK(maxDiff(normals, d.mesh.normals) < 1e-5f);
}

TEST(timeline_walks_steps_that_are_not_strokes) {
    Document d = makeDoc(makeIcosphere(3));
    CommandRegistry reg;
    auto t = Timeline::attach(d);
    t->checkpointEvery = 2;
    std::vector<std::vector<glm::vec3>> states{d.mesh.positions};
    std::vector<size_t> masked{0};
    stroke(d, {0, 0, 1}, {0, 1, 0});
    t->sync(d);
    states.push_back(d.mesh.positions);
    CHECK(reg.execute(d, "mask_all").ok); // a mask step between strokes: walked by the undo stack
    t->sync(d);
    states.push_back(d.mesh.positions);
    CHECK(reg.execute(d, "mask_clear").ok);
    t->sync(d);
    states.push_back(d.mesh.positions);
    stroke(d, {1, 0, 0}, {0, 0, -1});
    t->sync(d);
    states.push_back(d.mesh.positions);
    CHECK(t->path().size() == 5);
    CHECK(t->node(t->path()[2]).kind == Timeline::Kind::Mask);
    CHECK(t->seek(d, 0));
    CHECK(maxDiff(d.mesh.positions, states[0]) == 0.0f);
    CHECK(t->seek(d, 2));
    CHECK(!d.mesh.mask.empty() && d.mesh.mask[0] > 0.5f); // mask_all is shown
    CHECK(t->seek(d, 4));
    CHECK(maxDiff(d.mesh.positions, states[4]) == 0.0f);
    CHECK(d.mesh.mask.empty() || d.mesh.mask[0] < 0.5f);
    CHECK(t->lastSeek().walked >= 1);
}

TEST(timeline_branches_keep_the_old_continuation) {
    Document d = makeDoc(makeIcosphere(4));
    auto t = Timeline::attach(d);
    stroke(d, {0, 0, 1}, {0, 0.5f, 1});
    stroke(d, {1, 0, 0}, {1, 0.5f, 0});
    stroke(d, {0, 1, 0}, {0.5f, 1, 0});
    t->sync(d);
    const std::vector<glm::vec3> oldTip = d.mesh.positions;
    const uint32_t oldTipId = t->cursorNode();
    CHECK(t->seek(d, 1)); // back to after the first stroke ...
    stroke(d, {0, -1, 0}, {0, -1, 0.5f}); // ... and sculpt something else: a branch
    t->sync(d);
    const std::vector<glm::vec3> newTip = d.mesh.positions;
    CHECK(t->path().size() == 3);
    CHECK(t->branches().size() == 1);
    CHECK(t->branches()[0].from == 1);
    CHECK(t->branches()[0].length == 2);
    CHECK(t->branches()[0].tip == oldTipId);
    CHECK(!d.undo.canRedo()); // the undo stack sees only the active branch
    // Select the old continuation: it comes back exactly, and the new one becomes the alternative.
    std::string e;
    CHECK(t->select(d, oldTipId, &e));
    CHECK(maxDiff(d.mesh.positions, oldTip) == 0.0f);
    CHECK(t->path().size() == 4);
    CHECK(t->branches().size() == 1);
    CHECK(t->branches()[0].length == 1);
    // ... and back again, through the command.
    CommandRegistry reg;
    const uint32_t newTipId = t->branches()[0].tip;
    CHECK(reg.execute(d, "timeline_select", {{"node", double(newTipId)}}).ok);
    CHECK(maxDiff(d.mesh.positions, newTip) == 0.0f);
    CHECK(reg.execute(d, "timeline_info", {{"list", true}}).ok);
    // Undo then a new edit with the plain undo stack also keeps the redo steps as a branch.
    CHECK(d.undo.undo(d.mesh, d.bvh));
    stroke(d, {0, 0, -1}, {0.3f, 0, -1});
    t->sync(d);
    CHECK(t->branches().size() == 2);
}

TEST(timeline_retune_scales_one_stroke) {
    Document d = makeDoc(makeIcosphere(5));
    auto t = Timeline::attach(d);
    const std::vector<glm::vec3> start = d.mesh.positions;
    stroke(d, {0, 0, 1}, {0, 0.3f, 1}, 0.25f);   // A (front)
    t->sync(d);
    const uint32_t a = t->cursorNode();
    stroke(d, {0, 0, -1}, {0, 0.3f, -1}, 0.25f); // B (back): doesn't overlap A
    t->sync(d);
    // B alone, for comparison.
    Document only = makeDoc(makeIcosphere(5));
    stroke(only, {0, 0, -1}, {0, 0.3f, -1}, 0.25f);
    std::string why;
    CHECK(t->canRetune(a, &why));
    CHECK(t->retune(d, a, 0.0f)); // A gone: exactly B alone where they don't overlap
    CHECK(maxDiff(d.mesh.positions, only.mesh.positions) < 1e-5f);
    CHECK(t->retune(d, a, 2.0f)); // twice as strong
    const glm::vec3 front = d.mesh.positions[0];
    (void)front;
    float maxFront = 0.0f;
    for (const glm::vec3& p : d.mesh.positions)
        if (p.z > 0.5f) maxFront = std::max(maxFront, glm::length(p));
    CHECK(t->retune(d, a, 1.0f));
    float maxFront1 = 0.0f;
    for (const glm::vec3& p : d.mesh.positions)
        if (p.z > 0.5f) maxFront1 = std::max(maxFront1, glm::length(p));
    CHECK(maxFront - 1.0f > 1.8f * (maxFront1 - 1.0f));
    // Seeking still reproduces consistent states with the new strength: start, then back to the end.
    CHECK(t->seek(d, 0));
    CHECK(maxDiff(d.mesh.positions, start) < 1e-6f);
    CHECK(t->retune(d, a, 0.0f)); // re-tuning a stroke ahead of the cursor changes only the stored steps
    CHECK(maxDiff(d.mesh.positions, start) < 1e-6f);
    CHECK(t->seek(d, 2));
    CHECK(maxDiff(d.mesh.positions, only.mesh.positions) < 1e-5f);
    // An overlapping later stroke keeps its displacement on top (the documented approximation): re-tuning to the
    // same strength twice is the identity.
    stroke(d, {0, 0.1f, 1}, {0, 0.2f, 1}, 0.3f); // overlaps A
    t->sync(d);
    const std::vector<glm::vec3> before = d.mesh.positions;
    CHECK(t->retune(d, a, 1.5f));
    CHECK(maxDiff(d.mesh.positions, before) > 1e-4f);
    CHECK(t->retune(d, a, 0.0f));
    CHECK(maxDiff(d.mesh.positions, before) < 1e-5f);
    CHECK(!t->canRetune(t->path()[0], &why)); // the start isn't a stroke
}

TEST(timeline_history_sidecar_round_trip) {
    Document d = makeDoc(makeIcosphere(4));
    CommandRegistry reg;
    auto t = Timeline::attach(d);
    std::vector<std::vector<glm::vec3>> states{d.mesh.positions};
    for (int i = 0; i < 5; ++i) {
        stroke(d, glm::vec3(std::cos(float(i)), std::sin(float(i)), 0.3f), glm::vec3(std::cos(float(i) + 0.4f), std::sin(float(i) + 0.4f), 0.3f));
        t->sync(d);
        states.push_back(d.mesh.positions);
    }
    CHECK(t->seek(d, 2));
    stroke(d, {0, 0, 1}, {0, 0.2f, 1}); // a branch
    t->sync(d);
    const std::vector<glm::vec3> branchTip = d.mesh.positions;
    CHECK(t->retune(d, t->path()[1], 0.5f));
    const std::vector<glm::vec3> saved = d.mesh.positions;
    const std::string dir = tempPath("sf_timeline_test");
    std::filesystem::create_directories(dir);
    const std::string project = dir + "/history.sfp";
    std::string err;
    CHECK(saveProject(project, d, err));
    CHECK(saveHistorySidecar(d, project, &err));
    CHECK(std::filesystem::exists(dir + "/history.sfhist"));

    Document e;
    CHECK(loadProject(project, e, err));
    CHECK(maxDiff(e.mesh.positions, saved) == 0.0f);
    CHECK(loadHistorySidecar(e, project, &err) == 1);
    Timeline* u = Timeline::of(e.undo);
    CHECK(u != nullptr);
    if (!u) return;
    CHECK(u->path().size() == 4);
    CHECK(u->cursor() == 3);
    CHECK(u->branches().size() == 1);
    CHECK(u->node(u->path()[1]).strength == 0.5f);
    CHECK(maxDiff(e.mesh.positions, branchTip) > 0.0f); // (re-tuned since)
    CHECK(u->seek(e, 0));
    CHECK(maxDiff(e.mesh.positions, states[0]) < 1e-6f);
    CHECK(u->seek(e, 3));
    CHECK(maxDiff(e.mesh.positions, saved) < 1e-6f);
    CHECK(u->select(e, u->branches()[0].tip, &err));
    CHECK(e.undo.canUndo());
    // A sidecar for another mesh is refused, leaving the history alone.
    Document other = makeDoc(makeIcosphere(4));
    CHECK(loadHistorySidecar(other, project, &err) == 0);
    CHECK(!other.undo.canUndo());
    // Damaged files are refused.
    std::vector<uint8_t> blob;
    CHECK(u->save(blob, e.mesh));
    for (size_t cut : {size_t(9), blob.size() / 2, blob.size() - 1}) {
        std::vector<uint8_t> part(blob.begin(), blob.begin() + long(cut));
        Document f;
        CHECK(loadProject(project, f, err));
        // (loadProject read the saved state; the blob belongs to `e`'s state, which may differ: either way no crash)
        CHECK(!Timeline::load(f, part, &err));
    }
    std::filesystem::remove_all(dir);
}

// Member bug (0.13.9): a timelapse made from a reopened project "recorded nothing inside the micro": the saved history
// kept a Micro stroke's step without its tiles (or refused the whole history as damaged). They are saved with it now:
// after loading, the strokes on the Micro level seek and replay exactly.
TEST(timeline_history_sidecar_keeps_micro_strokes) {
    Document d = makeDoc(makeBenchSphere(3000));
    std::string err;
    CHECK(microDivide(d.mesh, 3, err));
    d.bvh.build(d.mesh);
    auto t = Timeline::attach(d);
    const std::vector<int16_t> start = d.mesh.micro->disp.toVector();
    std::vector<std::vector<int16_t>> states{start};
    Symmetry sym;
    sym.x = false;
    for (int i = 0; i < 3; ++i) {
        CHECK(d.sculptor.beginStroke(d.mesh, "Standard"));
        for (int k = 0; k < 5; ++k) {
            DabParams p;
            p.center = glm::normalize(glm::vec3(0.1f * float(i) + 0.03f * float(k), 0.05f, 1.0f));
            p.viewDir = -p.center;
            p.radius = 0.12f;
            p.strength = 0.8f;
            d.sculptor.dab(d.mesh, d.bvh, BrushType::Standard, p, sym);
        }
        d.undo.push(d.sculptor.endStroke());
        t->sync(d);
        states.push_back(d.mesh.micro->disp.toVector());
        CHECK(states.back() != states[states.size() - 2]); // (the stroke changed the micro level)
    }
    const std::string dir = tempPath("sf_timeline_micro_test");
    std::filesystem::create_directories(dir);
    const std::string project = dir + "/history.sfp";
    CHECK(saveProject(project, d, err));
    CHECK(saveHistorySidecar(d, project, &err));

    Document e;
    CHECK(loadProject(project, e, err));
    CHECK(e.mesh.micro != nullptr);
    CHECK(loadHistorySidecar(e, project, &err) == 1);
    Timeline* u = Timeline::of(e.undo);
    CHECK(u != nullptr);
    if (!u || !e.mesh.micro) return;
    CHECK(u->path().size() == 4);
    CHECK(e.mesh.micro->disp.toVector() == states[3]);
    CHECK(u->seek(e, 0));
    CHECK(e.mesh.micro->disp.toVector() == states[0]);
    CHECK(u->seek(e, 1));
    CHECK(e.mesh.micro->disp.toVector() == states[1]);
    CHECK(u->seek(e, 3));
    CHECK(e.mesh.micro->disp.toVector() == states[3]);
    std::filesystem::remove_all(dir);
}

// A step that moves the base and writes Micro tiles (a big dab's base kernel, Move on the cage) is one record with
// both: seeking must swap the tiles too (the positions-only fast path left them where they were).
TEST(timeline_seek_swaps_micro_tiles_of_steps_that_move_the_base) {
    Document d = makeDoc(makeBenchSphere(3000));
    std::string err;
    CHECK(microDivide(d.mesh, 3, err));
    d.bvh.build(d.mesh);
    auto t = Timeline::attach(d);
    const std::vector<int16_t> start = d.mesh.micro->disp.toVector();
    const std::vector<glm::vec3> basePositions = d.mesh.positions;
    Symmetry sym;
    sym.x = false;
    for (int i = 0; i < 2; ++i) {
        CHECK(d.sculptor.beginStroke(d.mesh, "Standard"));
        for (int k = 0; k < 5; ++k) {
            DabParams p;
            p.center = glm::normalize(glm::vec3(0.1f * float(i) + 0.03f * float(k), 0.05f, 1.0f));
            p.viewDir = -p.center;
            p.radius = 0.12f;
            p.strength = 0.8f;
            d.sculptor.dab(d.mesh, d.bvh, BrushType::Standard, p, sym);
        }
        UndoRecord r = d.sculptor.endStroke();
        CHECK(r.micro != nullptr);
        if (r.micro && i == 1) { // the second one also moved a base vertex
            r.positions.indices = {7};
            r.positions.values = {d.mesh.positions[7]};
            d.mesh.positions[7] += glm::vec3(0.0f, 0.02f, 0.0f);
            d.mesh.markDirty(7);
            d.bvh.refit(d.mesh, r.positions.indices);
        }
        d.undo.push(std::move(r));
        t->sync(d);
    }
    const std::vector<int16_t> end = d.mesh.micro->disp.toVector();
    const std::vector<glm::vec3> endPositions = d.mesh.positions;
    CHECK(end != start);
    CHECK(t->seek(d, 0));
    CHECK(d.mesh.micro->disp.toVector() == start);
    CHECK(maxDiff(d.mesh.positions, basePositions) < 1e-6f);
    CHECK(t->seek(d, 2));
    CHECK(d.mesh.micro->disp.toVector() == end);
    CHECK(maxDiff(d.mesh.positions, endPositions) < 1e-6f);
    CHECK(t->seek(d, 1));
    CHECK(t->seek(d, 2));
    CHECK(d.mesh.micro->disp.toVector() == end);
}

TEST(timeline_follows_the_undo_budget_and_clear) {
    Document d = makeDoc(makeIcosphere(4));
    auto t = Timeline::attach(d);
    stroke(d, {0, 0, 1}, {0, 0.3f, 1});
    t->sync(d);
    d.undo.byteBudget = d.undo.undoBytes() + 1; // room for about one more step
    stroke(d, {1, 0, 0}, {1, 0.3f, 0});
    stroke(d, {0, 1, 0}, {0.3f, 1, 0});
    t->sync(d);
    CHECK(t->path().size() == d.undo.undoCount() + 1);
    CHECK(t->cursor() == d.undo.undoCount());
    CHECK(t->seek(d, 0));
    CHECK(t->seek(d, t->path().size() - 1));
    d.setMesh(makeIcosphere(3)); // a new scene clears the history
    CHECK(Timeline::of(d.undo) == t.get());
    CHECK(t->path().size() == 1);
    // Parts: each history keeps its own timeline.
    stroke(d, {0, 0, 1}, {0, 0.3f, 1});
    t->sync(d);
    d.addPart(makeIcosphere(3), "Other");
    CHECK(Timeline::of(d.undo) == nullptr);
    auto t2 = Timeline::attach(d);
    stroke(d, {0, 0, 1}, {0, 0.3f, 1});
    stroke(d, {0, 1, 0}, {0, 1, 0.3f});
    d.selectPart(0);
    CHECK(Timeline::of(d.undo) == t.get());
    CHECK(t->path().size() == 2);
    d.selectPart(1);
    CHECK(Timeline::of(d.undo) == t2.get());
    CHECK(t2->path().size() == 3);
    CHECK(t2->seek(d, 0));
}


// Large meshes with a long history. Always runs small; SF_BENCH_LIMITS=1 runs SF_TIMELINE_MILLIONS (default 5)
// with SF_TIMELINE_STROKES strokes (default 64; a third of them big) and checks the times. SF_TIMELINE_UNDO_GB
// raises the undo and timeline budgets (default: the app's 1 GiB undo, 1.5 GiB timeline extras) to keep them all.
TEST(timeline_seek_large_mesh_timing) {
    const bool limits = benchLimits();
    auto env = [](const char* k, double fallback) { return std::getenv(k) ? std::atof(std::getenv(k)) : fallback; };
    const double millions = limits ? env("SF_TIMELINE_MILLIONS", 5.0) : 0.3;
    const int strokes = limits ? int(env("SF_TIMELINE_STROKES", 64)) : 12;
    using C = std::chrono::steady_clock;
    auto ms = [](C::time_point a) { return std::chrono::duration<double, std::milli>(C::now() - a).count(); };
    const size_t rss0 = residentBytes();
    auto c0 = C::now();
    Document d = makeDoc(makeBenchSphere(size_t(millions * 1e6)));
    const double buildMs = ms(c0);
    auto t = Timeline::attach(d);
    if (const double gb = env("SF_TIMELINE_UNDO_GB", 0.0); gb > 0) {
        d.undo.byteBudget = size_t(gb * double(1u << 30));
        t->branchBudget = size_t(gb * double(1u << 30));
    }
    const size_t rssMesh = residentBytes();
    std::mt19937 rng(3);
    double strokeMs = 0.0, syncMs = 0.0;
    size_t touchedSum = 0, touchedMax = 0;
    for (int i = 0; i < strokes; ++i) {
        const bool big = i % 3 == 2; // every third stroke a big one (a sixth of the sphere and more)
        const glm::vec3 a = randomDir(rng);
        const glm::vec3 b = glm::normalize(a + randomDir(rng) * (big ? 0.9f : 0.35f));
        c0 = C::now();
        const size_t before = d.undo.undoCount();
        stroke(d, a, b, big ? 0.45f : 0.12f, big ? 8 : 10);
        if (std::getenv("SF_TIMELINE_DEBUG") && d.undo.undoCount() == before)
            std::printf("    stroke %d (%s) changed nothing: a %.2f %.2f %.2f b %.2f %.2f %.2f\n", i, big ? "big" : "small", a.x, a.y, a.z, b.x, b.y, b.z);
        strokeMs += ms(c0);
        c0 = C::now();
        t->sync(d);
        syncMs += ms(c0);
        touchedSum += t->node(t->cursorNode()).touched;
        touchedMax = std::max<size_t>(touchedMax, t->node(t->cursorNode()).touched);
    }
    const size_t last = t->path().size() - 1; // the undo budget may have dropped the oldest strokes
    const std::vector<glm::vec3> end = d.mesh.positions;
    // Scrubbing one step at a time back over the last 40 steps, as dragging the scrubber slowly does.
    std::vector<double> stepMs;
    for (size_t i = last; i > 0 && i + 40 > last; --i) {
        c0 = C::now();
        CHECK(t->seek(d, i - 1));
        stepMs.push_back(ms(c0));
    }
    // Long jumps: to the start, to the end, and between random points (a fast drag or a click).
    c0 = C::now();
    CHECK(t->seek(d, 0));
    const double toStart = ms(c0);
    const bool startCk = t->lastSeek().usedCheckpoint;
    c0 = C::now();
    CHECK(t->seek(d, last));
    const double toEnd = ms(c0);
    const bool endCk = t->lastSeek().usedCheckpoint;
    CHECK(maxDiff(d.mesh.positions, end) == 0.0f);
    std::vector<double> jumpMs;
    int jumpsCk = 0;
    std::uniform_int_distribution<size_t> pick(0, last);
    for (int k = 0; k < 20; ++k) {
        const size_t to = pick(rng);
        c0 = C::now();
        CHECK(t->seek(d, to));
        jumpMs.push_back(ms(c0));
        jumpsCk += t->lastSeek().usedCheckpoint;
    }
    CHECK(t->seek(d, last));
    CHECK(maxDiff(d.mesh.positions, end) == 0.0f);
    auto pct = [](std::vector<double> v, double q) {
        if (v.empty()) return 0.0;
        std::sort(v.begin(), v.end());
        return v[std::min(v.size() - 1, size_t(q * double(v.size())))];
    };
    std::printf("  timeline %.1fM tris (%.1fM verts), %d strokes (avg %zu, max %zu verts; %zu kept by the undo budget): "
                "build %.0f ms, strokes avg %.0f ms, capture avg %.1f ms\n"
                "    scrub 1 step: p50 %.1f ms, max %.1f ms | to start %.0f ms (%s) | to end %.0f ms (%s) | random jumps p50 %.0f ms, "
                "max %.0f ms (%d of 20 from checkpoints)\n"
                "    memory: mesh RSS %.2f GB, undo %.2f GB, timeline extras %.2f GB, checkpoints %zu = %.2f GB (every %zu steps), "
                "process RSS %.2f GB\n",
                double(d.mesh.triangleCount()) / 1e6, double(d.mesh.vertexCount()) / 1e6, strokes, touchedSum / size_t(strokes),
                touchedMax, last, buildMs, strokeMs / strokes, syncMs / strokes, pct(stepMs, 0.5), pct(stepMs, 1.0), toStart,
                startCk ? "checkpoint" : "walked", toEnd, endCk ? "checkpoint" : "walked", pct(jumpMs, 0.5), pct(jumpMs, 1.0), jumpsCk,
                double(rssMesh - std::min(rssMesh, rss0)) / double(1u << 30), double(d.undo.undoBytes()) / double(1u << 30),
                double(t->extraBytes()) / double(1u << 30), t->checkpointCount(), double(t->checkpointBytes()) / double(1u << 30),
                t->checkpointEvery, double(residentBytes()) / double(1u << 30));
    if (limits) { // generous: other work on the machine shares the cores
        CHECK(pct(stepMs, 0.5) < 50.0);
        CHECK(toStart < 1500.0);
        CHECK(toEnd < 1500.0);
    }
}

// What the timeline stores of a step (its points after it, their bounds) is worked out on every core: the same to the bit as one point after the
// other, for any number of points, and a jump back and forth ends on the very same points.
TEST(timeline_captures_a_step_as_one_point_after_the_other) {
    const Mesh sphere = makeIcosphere(7); // 163,842 vertices: more than a few blocks of 16,384
    const uint32_t nv = uint32_t(sphere.vertexCount());
    const float nan = std::numeric_limits<float>::quiet_NaN();
    auto same = [](const glm::vec3& a, const glm::vec3& b) { return std::memcmp(&a, &b, sizeof a) == 0; };
    auto samePoints = [](const std::vector<glm::vec3>& a, const std::vector<glm::vec3>& b) {
        return a.size() == b.size() && std::memcmp(a.data(), b.data(), a.size() * sizeof(glm::vec3)) == 0;
    };
    for (const uint32_t n : {1u, 7u, 16383u, 16384u, 65535u, 65536u, 65537u, nv})
        for (const bool odd : {false, true}) { // odd: NaN, 0 and -0 among them
            Document d = makeDoc(sphere);
            const std::shared_ptr<Timeline> t = Timeline::attach(d);
            const std::vector<glm::vec3> before = d.mesh.positions;
            std::mt19937 rng(n + odd);
            std::vector<uint32_t> order(nv);
            for (uint32_t v = 0; v < nv; ++v) order[v] = v;
            std::shuffle(order.begin(), order.end(), rng);
            UndoRecord r;
            r.label = "Standard";
            for (uint32_t i = 0; i < n; ++i) r.positions.add(order[i], d.mesh.positions[order[i]]);
            for (uint32_t i = 0; i < n; ++i) {
                glm::vec3& p = d.mesh.positions[order[i]];
                p *= 1.0f + 0.1f * float(rng() % 100) / 100.0f;
                if (odd) p = {rng() % 2 ? 0.0f : -0.0f, rng() % 9 ? p.y : nan, rng() % 2 ? 0.0f : -0.0f};
            }
            const std::vector<glm::vec3> after = d.mesh.positions;
            d.undo.push(std::move(r));
            t->sync(d);

            glm::vec3 lo(1e30f), hi(-1e30f);
            std::vector<glm::vec3> other;
            for (uint32_t i = 0; i < n; ++i) {
                lo = glm::min(lo, after[order[i]]);
                hi = glm::max(hi, after[order[i]]);
                other.push_back(after[order[i]]);
            }
            const glm::vec3 center = (lo + hi) * 0.5f;
            const float radius = glm::length(hi - lo) * 0.5f;
            const Timeline::Node& node = t->node(t->cursorNode());
            CHECK(node.captured && node.fast);
            CHECK(same(node.center, center));
            CHECK(std::memcmp(&node.radius, &radius, sizeof radius) == 0);
            CHECK(samePoints(node.other, other));
            if (odd) continue; // (no tree over NaN)
            CHECK(t->seek(d, 0));
            CHECK(samePoints(d.mesh.positions, before));
            CHECK(t->seek(d, 1));
            CHECK(samePoints(d.mesh.positions, after));
        }
}

TEST(timeline_leaves_a_step_with_a_vertex_the_mesh_lacks_alone) {
    Document d = makeDoc(makeIcosphere(7));
    const std::shared_ptr<Timeline> t = Timeline::attach(d);
    const uint32_t nv = uint32_t(d.mesh.vertexCount());
    UndoRecord r;
    r.label = "Standard";
    for (uint32_t v = 0; v < nv; ++v) r.positions.add(v == 100000 ? nv : v, glm::vec3(0.0f));
    d.undo.push(std::move(r));
    t->sync(d);
    const Timeline::Node& node = t->node(t->cursorNode());
    CHECK(node.captured && !node.fast && node.other.empty() && node.radius == 0.0f);
}

// What the thread that laid a stroke hands to its step (Timeline::prepare, takePrepared) is what the main thread would have copied.
namespace {
void openStroke(Document& d, std::mt19937& rng, BrushType t = BrushType::Standard) {
    d.sculptor.beginStroke(d.mesh, brushName(t), d.activeLayer);
    const glm::vec3 a = randomDir(rng), b = glm::normalize(a + 0.3f * randomDir(rng));
    for (int i = 0; i < 4; ++i) {
        DabParams p;
        const glm::vec3 dir = glm::normalize(glm::mix(a, b, float(i) / 3.0f));
        p.center = dir;
        p.viewDir = -dir;
        if (RayHit hit; d.bvh.raycast(d.mesh, dir * 4.0f, -dir, hit)) p.center = hit.position;
        p.radius = 0.3f;
        p.strength = 0.6f;
        d.sculptor.dab(d.mesh, d.bvh, t, p, Symmetry{});
    }
}
// The stroke's end as the app has it. Returns why the step did not take it (null: it did).
const char* closeWithPrepared(Document& d, Timeline& t) {
    Timeline::Prepared p;
    Timeline::prepare(d.sculptor.strokePositions(), d.mesh, d.sculptor.strokeId(), t.checkpointNext(d.mesh), p);
    d.undo.push(d.sculptor.endStroke());
    return t.takePrepared(p, d.sculptor.strokeId(), d.mesh);
}
template <class T> bool sameBits(const std::vector<T>& a, const std::vector<T>& b) {
    return a.size() == b.size() && (a.empty() || std::memcmp(a.data(), b.data(), a.size() * sizeof(T)) == 0);
}
bool sameNode(const Timeline::Node& a, const Timeline::Node& b) {
    return a.captured == b.captured && a.fast == b.fast && a.touched == b.touched && std::memcmp(&a.center, &b.center, sizeof a.center) == 0 &&
           std::memcmp(&a.radius, &b.radius, sizeof a.radius) == 0 && sameBits(a.other, b.other);
}
} // namespace

TEST(timeline_prepared_is_what_sync_copies) {
    Document a, b;
    a.setMesh(makeIcosphere(5));
    b.setMesh(makeIcosphere(5));
    auto ta = Timeline::attach(a), tb = Timeline::attach(b);
    ta->checkpointEvery = tb->checkpointEvery = 3;
    std::mt19937 ra(7), rb(7);
    for (int i = 0; i < 20; ++i) {
        openStroke(a, ra);
        openStroke(b, rb);
        const char* why = closeWithPrepared(a, *ta);
        CHECK(why == nullptr);
        CHECK(ta->node(ta->cursorNode()).captured); // (before any sync)
        CHECK(ta->hasCheckpoint(ta->cursorNode()) == ((i + 1) % 3 == 0)); // (this too: left to sync() it costs the frame after every 16th stroke)
        ta->sync(a);
        b.undo.push(b.sculptor.endStroke());
        tb->sync(b);
        CHECK(sameNode(ta->node(ta->cursorNode()), tb->node(tb->cursorNode())));
        CHECK(ta->hasCheckpoint(ta->cursorNode()) == tb->hasCheckpoint(tb->cursorNode()));
    }
    CHECK(ta->checkpointCount() == 7); // steps 0, 3 ... 18
    CHECK(ta->capturedHere() == 0);
    CHECK(tb->capturedHere() == 20);
    CHECK(sameBits(a.mesh.positions, b.mesh.positions));
    for (size_t to : {size_t(2), size_t(19), size_t(7), size_t(0), size_t(20), size_t(9)}) {
        CHECK(ta->seek(a, to));
        CHECK(tb->seek(b, to));
        CHECK(sameBits(a.mesh.positions, b.mesh.positions));
    }
    CHECK(ta->retune(a, ta->path()[4], 0.5f));
    CHECK(tb->retune(b, tb->path()[4], 0.5f));
    CHECK(sameBits(a.mesh.positions, b.mesh.positions));
    CHECK(ta->seek(a, 20));
    CHECK(tb->seek(b, 20));
    while (a.undo.undo(a.mesh, a.bvh)) {
        CHECK(b.undo.undo(b.mesh, b.bvh));
        CHECK(sameBits(a.mesh.positions, b.mesh.positions));
    }
    CHECK(sameBits(a.mesh.positions, makeIcosphere(5).positions));
}

TEST(timeline_prepared_four_quick_strokes_four_undos) {
    // No frame, so no sync, between the strokes; then four undos.
    Document d;
    d.setMesh(makeIcosphere(5));
    auto t = Timeline::attach(d);
    std::mt19937 rng(11);
    std::vector<std::vector<glm::vec3>> states{d.mesh.positions};
    for (int i = 0; i < 4; ++i) {
        openStroke(d, rng);
        CHECK(closeWithPrepared(d, *t) == nullptr);
        states.push_back(d.mesh.positions);
        const Timeline::Node& n = t->node(t->cursorNode());
        const auto& idx = t->recordOf(t->cursorNode())->positions.indices;
        bool own = n.fast && n.other.size() == idx.size();
        for (size_t k = 0; own && k < idx.size(); ++k) own = n.other[k] == d.mesh.positions[idx[k]];
        CHECK(own);
    }
    for (int i = 3; i >= 0; --i) {
        CHECK(d.undo.undo(d.mesh, d.bvh));
        CHECK(sameBits(d.mesh.positions, states[size_t(i)]));
    }
    for (int i = 1; i <= 4; ++i) {
        CHECK(d.undo.redo(d.mesh, d.bvh));
        CHECK(sameBits(d.mesh.positions, states[size_t(i)]));
    }
    CHECK(t->capturedHere() == 0);
}

TEST(timeline_prepared_is_taken_whole_or_not_at_all) {
    Document d;
    d.setMesh(makeIcosphere(5));
    auto t = Timeline::attach(d);
    std::mt19937 rng(13);
    const auto untouched = [&] {
        const Timeline::Node& n = t->node(t->cursorNode());
        return !n.captured && !n.fast && n.other.empty();
    };
    // Another stroke's number: nothing of it, and the frame's sync does it as ever.
    Timeline::Prepared p, old;
    openStroke(d, rng);
    Timeline::prepare(d.sculptor.strokePositions(), d.mesh, d.sculptor.strokeId() + 1, false, p);
    d.undo.push(d.sculptor.endStroke());
    CHECK(t->takePrepared(p, d.sculptor.strokeId(), d.mesh) != nullptr);
    CHECK(!p.ready && p.other.empty());
    CHECK(untouched());
    t->sync(d);
    CHECK(t->node(t->cursorNode()).fast);
    CHECK(t->capturedHere() == 1);
    // The right number with another list; nothing prepared; a step that has its copy already.
    openStroke(d, rng);
    std::vector<uint32_t> other = d.sculptor.strokePositions();
    Timeline::prepare(other, d.mesh, d.sculptor.strokeId(), false, p);
    Timeline::prepare(d.sculptor.strokePositions(), d.mesh, d.sculptor.strokeId(), false, old);
    d.undo.push(d.sculptor.endStroke());
    CHECK(t->takePrepared(p, d.sculptor.strokeId(), d.mesh) != nullptr);
    CHECK(untouched());
    CHECK(t->takePrepared(p, d.sculptor.strokeId(), d.mesh) != nullptr); // (empty by now)
    CHECK(untouched());
    t->sync(d);
    CHECK(t->takePrepared(old, d.sculptor.strokeId(), d.mesh) != nullptr);
    // Undone before it was taken: the step it belongs to isn't the last one any more.
    openStroke(d, rng);
    Timeline::prepare(d.sculptor.strokePositions(), d.mesh, d.sculptor.strokeId(), false, p);
    d.undo.push(d.sculptor.endStroke());
    CHECK(d.undo.undo(d.mesh, d.bvh));
    CHECK(t->takePrepared(p, d.sculptor.strokeId(), d.mesh) != nullptr);
    // A stroke that moved nothing makes no step, and leaves the one before alone.
    const uint32_t before = t->cursorNode();
    d.sculptor.beginStroke(d.mesh, "Nothing");
    CHECK(closeWithPrepared(d, *t) != nullptr);
    CHECK(t->cursorNode() == before);
}

TEST(timeline_prepared_on_a_layer_has_the_box_only) {
    Document a, b;
    std::shared_ptr<Timeline> t[2];
    Document* docs[2] = {&a, &b};
    for (int k = 0; k < 2; ++k) {
        docs[k]->setMesh(makeIcosphere(5));
        docs[k]->activeLayer = docs[k]->mesh.addLayer("Layer 1");
        t[k] = Timeline::attach(*docs[k]);
        std::mt19937 rng(17);
        openStroke(*docs[k], rng);
        if (k == 0) CHECK(closeWithPrepared(a, *t[0]) == nullptr);
        else b.undo.push(b.sculptor.endStroke()), t[1]->sync(b);
    }
    CHECK(sameNode(t[0]->node(t[0]->cursorNode()), t[1]->node(t[1]->cursorNode())));
    CHECK(t[0]->node(t[0]->cursorNode()).radius > 0.0f);
    CHECK(!t[0]->node(t[0]->cursorNode()).fast);
    t[0]->sync(a);
    CHECK(t[0]->capturedHere() == 0);
}

// The promise to the sculptor: taking the copy changes nothing about the stroke. On a sphere of 1.3M triangles, mirrored: the same surface to
// the bit as without it, both sides alike, nothing thrown inside out, a build stroke that never digs, and undo brings the sphere back whole.
TEST(timeline_invariant_the_copy_leaves_the_stroke_as_it_is) {
    Document with = geom::denseSphere(), without = geom::denseSphere();
    const std::vector<glm::vec3> before = with.mesh.positions, normals = with.mesh.normals;
    auto tw = Timeline::attach(with), to = Timeline::attach(without);
    for (Document* d : {&with, &without}) {
        CHECK(d->sculptor.beginStroke(d->mesh, "Standard"));
        for (int i = 0; i < 6; ++i) {
            DabParams p;
            p.center = glm::normalize(glm::vec3(0.35f + 0.05f * float(i), 0.3f, 0.8f));
            p.viewDir = -p.center;
            p.radius = 0.18f;
            p.strength = 0.5f;
            d->sculptor.dab(d->mesh, d->bvh, BrushType::Standard, p, Symmetry{true, false, false});
        }
    }
    CHECK(closeWithPrepared(with, *tw) == nullptr);
    without.undo.push(without.sculptor.endStroke());
    to->sync(without);
    CHECK(sameBits(with.mesh.positions, without.mesh.positions));
    CHECK(sameBits(with.mesh.normals, without.mesh.normals));
    CHECK(sameNode(tw->node(tw->cursorNode()), to->node(to->cursorNode())));
    CHECK(geom::maxRise(before, with.mesh, normals) > 0.001f); // (there was a stroke)
    CHECK(geom::maxSink(before, with.mesh, normals) < 1e-4f);
    CHECK(geom::nonFinite(with.mesh) == 0);
    CHECK(geom::flippedFaces(before, with.mesh) == 0);
    CHECK(geom::symmetryError(with.mesh, geom::mirrorMapX(geom::denseSphereFixture().mesh)) < 1e-4f);
    CHECK(with.undo.undo(with.mesh, with.bvh));
    CHECK(sameBits(with.mesh.positions, before));
}
