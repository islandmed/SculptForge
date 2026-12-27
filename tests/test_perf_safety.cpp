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
    f.keepStrokesEditable = f.backgroundPreview = f.fastUpload = true;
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
    CHECK(v.reasons.size() == 3);
}

namespace {
PerfMachine micro(size_t base, size_t samples, int level, bool shared, size_t totalGb, size_t freeGb) {
    PerfMachine m;
    m.microBase = base;
    m.microPoints = base * samples;
    m.sceneTriangles = m.microTriangles = base << (2 * level);
    m.totalRamBytes = totalGb * kGB;
    m.freeRamBytes = freeGb * kGB;
    m.unifiedMemory = shared;
    return m;
}
} // namespace

TEST(perf_safety_micro_level_is_never_under_the_measured_peak_nor_far_over) {
    // (12-26, beta 1; the peaks are in PerfSafety.h, without any of the three settings on)
    const struct { PerfMachine m; double peak; } seen[] = {
        {micro(28'023'200, 15, 2, false, 32, 24), 8384.0 * 1048576.0},
        {micro(28'023'200, 45, 3, false, 32, 24), 12935.0 * 1048576.0},
        {micro(437'862, 45, 3, false, 32, 24), 592.0 * 1048576.0},
        {micro(1'751'450, 15, 2, false, 32, 24), 817.0 * 1048576.0},
        {micro(7'005'800, 6, 1, false, 32, 24), 2268.0 * 1048576.0},
        {micro(1'751'450, 153, 4, true, 16, 12), 3819064536.0},
        {micro(1'751'450, 153, 4, true, 31, 24), 3142.0 * 1048576.0},
    };
    for (const auto& s : seen) {
        const double said = double(perfWorkingSetBytes(s.m, PerfFlags{}));
        CHECK(said >= s.peak);
        CHECK(said <= s.peak * 1.3);
    }
}

TEST(perf_safety_background_preview_on_a_billion_is_not_300_gb) {
    PerfFlags f;
    f.backgroundPreview = true;
    CHECK(perfSafety(micro(28'023'200, 45, 3, false, 64, 56), f).allowed.backgroundPreview);
    const PerfVerdict no = perfSafety(micro(28'023'200, 45, 3, false, 32, 24), f); // (15 GB of 24 free is over the share left for the app)
    CHECK(!no.allowed.backgroundPreview);
    CHECK(no.reasons.size() == 1 && no.reasons[0].find("needs about 15 GB") != std::string::npos);
    CHECK(no.reasons[0].find("only 14 GB of the 24 GB free may be used") != std::string::npos); // (says the limit that refused it)
    const PerfVerdict half = perfSafety(micro(28'023'200, 45, 3, false, 24, 0), f);
    CHECK(half.refusals.size() == 1 && half.refusals[0].why == PerfRefusal::Why::Total);
    CHECK(half.reasons[0].find("only 12 GB of this computer's 24 GB may be used") != std::string::npos);
}

TEST(perf_safety_built_in_graphics_share_the_memory) {
    CHECK(perfSharesMemory(GpuKind::Unified));
    CHECK(perfSharesMemory(GpuKind::Integrated));
    CHECK(!perfSharesMemory(GpuKind::Discrete));
    CHECK(!perfSharesMemory(GpuKind::Software));
}

TEST(perf_safety_a_micro_mask_is_a_byte_a_fine_point) {
    PerfMachine free, masked;
    perfAddMicro(free, 28'023'200, size_t(28'023'200) << 6, 45, false);
    perfAddMicro(masked, 28'023'200, size_t(28'023'200) << 6, 45, true);
    free.sceneTriangles = masked.sceneTriangles = free.microTriangles;
    CHECK(perfWorkingSetBytes(masked, PerfFlags{}) - perfWorkingSetBytes(free, PerfFlags{}) == size_t(28'023'200) * 45);
    // A second Part without a mask adds none.
    const size_t before = masked.microMaskPoints;
    perfAddMicro(masked, 1'000'000, 16'000'000, 15, false);
    CHECK(masked.microMaskPoints == before);
    CHECK(masked.microPoints == size_t(28'023'200) * 45 + 15'000'000);
}

TEST(perf_safety_a_plain_part_beside_a_micro_one_still_counts) {
    PerfMachine m = micro(1'000'000, 15, 2, false, 32, 24);
    const size_t alone = perfWorkingSetBytes(m, PerfFlags{});
    m.sceneTriangles += 10'000'000;
    CHECK(perfWorkingSetBytes(m, PerfFlags{}) - alone == 10'000'000 * kPerfBytesPerTriangle);
}

TEST(perf_safety_small_scene_is_never_refused) {
    const PerfVerdict v = perfSafety(laptop(2'000'000, 2), all());
    CHECK(v.allowed == all());
}

TEST(perf_safety_floor_machines_keep_all_three_off) {
    PerfMachine m;
    m.sceneTriangles = 1'000'000;
    m.totalRamBytes = 6 * kGB;
    m.freeRamBytes = 4 * kGB;
    const PerfVerdict v = perfSafety(m, all());
    CHECK(!v.allowed.any());
    CHECK(v.reasons.size() == 3);
}

TEST(perf_safety_fast_upload_needs_buffer_storage) {
    PerfMachine m = laptop(1'000'000, 24);
    m.bufferStorage = false;
    PerfFlags f;
    f.fastUpload = f.backgroundPreview = true;
    const PerfVerdict v = perfSafety(m, f);
    CHECK(!v.allowed.fastUpload);
    CHECK(v.allowed.backgroundPreview);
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
    CHECK(!f.keepStrokesEditable);
}

TEST(perf_trial_rolls_back_only_what_was_turned_on_and_is_still_on) {
    PerfFlags trial;
    trial = perfTrialAdd(trial, PerfFlags{true, false, true});
    trial = perfTrialAdd(trial, PerfFlags{false, true, false});
    CHECK(trial == (PerfFlags{true, true, true}));
    // Background Preview was turned off again since.
    const PerfFlags current{true, false, true};
    const PerfFlags off = perfRollback(current, trial);
    CHECK(off == (PerfFlags{true, false, true}));
    CHECK(perfFlagNames(off) == "Keep Strokes Editable, Fast Upload");
    CHECK(!perfRollback(PerfFlags{}, trial).any());
    CHECK(!perfRollback(current, PerfFlags{}).any());
}
