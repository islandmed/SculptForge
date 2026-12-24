// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The four experimental Performance settings and when they are safe (app/PerfSafety.h): the crash of 12-20 (the owner's laptop,
// 33M triangles, all four on, Help > Benchmark again: the app vanished) must never come from a settings combination this
// check lets through, and what a benchmark suggests is never more than the check allows.
#include "TestHarness.h"

#include "app/PerfSafety.h"

using namespace sf;

namespace {
constexpr size_t kGB = size_t(1) << 30;
PerfFlags all() {
    PerfFlags f;
    f.keepStrokesEditable = f.backgroundPreview = f.fastUpload = f.fastBigBrushes = true;
    return f;
}
PerfMachine laptop(size_t tris, size_t freeGb) { // the owner's M1 Pro: 31 GB shared memory
    PerfMachine m;
    m.sceneTriangles = tris;
    m.totalRamBytes = 31 * kGB;
    m.freeRamBytes = freeGb * kGB;
    m.unifiedMemory = true;
    return m;
}
} // namespace

TEST(perf_safety_owner_laptop_33m_with_plenty_free_carries_all_four) {
    const PerfVerdict v = perfSafety(laptop(33'200'000, 24), all());
    CHECK(v.allowed == all());
    CHECK(v.reasons.empty());
}

TEST(perf_safety_owner_laptop_33m_short_of_memory_drops_the_costly_ones_first) {
    // 12-20: other work held most of the 31 GB (about 11 GB free): the replay set and the preview copy do not fit.
    const PerfVerdict v = perfSafety(laptop(33'200'000, 11), all());
    CHECK(!v.allowed.keepStrokesEditable);
    CHECK(v.reasons.size() >= 1);
    CHECK(v.reasons[0].find("Keep Strokes Editable") == 0);
    // whatever is left fits what is free
    CHECK(double(perfWorkingSetBytes(laptop(33'200'000, 11), v.allowed)) <= 11.0 * double(kGB) * kPerfMaxShareOfFree);
}

TEST(perf_safety_nothing_fits_everything_is_off_with_a_reason_each) {
    const PerfVerdict v = perfSafety(laptop(104'000'000, 6), all());
    CHECK(!v.allowed.any());
    CHECK(v.reasons.size() == 4);
}

TEST(perf_safety_small_scene_is_never_refused) {
    const PerfVerdict v = perfSafety(laptop(2'000'000, 2), all());
    CHECK(v.allowed == all());
}

TEST(perf_safety_floor_machines_keep_all_four_off) {
    PerfMachine m;
    m.sceneTriangles = 1'000'000;
    m.totalRamBytes = 6 * kGB;
    m.freeRamBytes = 4 * kGB;
    const PerfVerdict v = perfSafety(m, all());
    CHECK(!v.allowed.any());
    CHECK(v.reasons.size() == 4);
}

TEST(perf_safety_fast_upload_needs_buffer_storage) {
    PerfMachine m = laptop(1'000'000, 24);
    m.bufferStorage = false;
    PerfFlags f;
    f.fastUpload = f.fastBigBrushes = true;
    const PerfVerdict v = perfSafety(m, f);
    CHECK(!v.allowed.fastUpload);
    CHECK(v.allowed.fastBigBrushes);
}

TEST(perf_safety_unknown_memory_is_not_a_refusal) {
    PerfMachine m;
    m.sceneTriangles = 33'000'000;
    CHECK(perfSafety(m, all()).allowed == all());
}

TEST(perf_suggestion_is_never_more_than_the_safety_check_allows) {
    // Every (scene, free memory) pair a benchmark could meet: the suggestion passes the check on its own.
    for (size_t tris : {1'000'000ull, 5'000'000ull, 15'000'000ull, 33'000'000ull, 104'000'000ull, 400'000'000ull})
        for (size_t freeGb : {1, 4, 8, 12, 16, 24, 31}) {
            const PerfMachine m = laptop(size_t(tris), freeGb);
            const PerfFlags s = perfSuggestion(m);
            const PerfVerdict v = perfSafety(m, s);
            CHECK(v.allowed == s);
            CHECK(v.reasons.empty());
        }
}

TEST(perf_suggestion_small_scene_suggests_nothing_and_dense_one_suggests_the_cheap_ones) {
    CHECK(!perfSuggestion(laptop(1'000'000, 24)).any());
    const PerfFlags f = perfSuggestion(laptop(8'000'000, 24));
    CHECK(f.backgroundPreview);
    CHECK(!f.fastBigBrushes); // (by hand only, until its groups are proven on rough and thin models)
    CHECK(!f.keepStrokesEditable);
}

TEST(perf_trial_rolls_back_only_what_was_turned_on_and_is_still_on) {
    PerfFlags trial;
    trial = perfTrialAdd(trial, PerfFlags{true, false, true, false});
    trial = perfTrialAdd(trial, PerfFlags{false, true, false, false});
    CHECK(trial == (PerfFlags{true, true, true, false}));
    // Fast Big Brushes was on before the trial (not in it); Background Preview was turned off again since.
    const PerfFlags current{true, false, true, true};
    const PerfFlags off = perfRollback(current, trial);
    CHECK(off == (PerfFlags{true, false, true, false}));
    CHECK(perfFlagNames(off) == "Keep Strokes Editable, Fast Upload");
    CHECK(!perfRollback(PerfFlags{}, trial).any());
    CHECK(!perfRollback(current, PerfFlags{}).any());
}
