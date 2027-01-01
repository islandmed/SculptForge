// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The test runner itself: CI runs sculptforge_tests as several shards at once (--shard K/N), which must
// together run every test exactly once, balanced by time (tests/shard_times.inc).
#include "TestHarness.h"

#include <algorithm>
#include <numeric>
#include <string>
#include <vector>

TEST(test_shards_cover_every_test_once) {
    using sf::test::inShard;
    const auto& tests = sf::test::registry();
    CHECK(tests.size() > 100); // the whole suite is registered
    for (int shards = 1; shards <= 40; ++shards) { // (CI's Windows build has 40, .github/workflows/ci.yml; the others 16)
        bool once = true;
        for (const auto& t : tests) {
            int runs = 0;
            for (int k = 0; k < shards; ++k) runs += inShard(t.name, k, shards) ? 1 : 0;
            once = once && runs == 1;
        }
        CHECK(once);
    }
    // Shards stay balanced by count: with 16 shards (CMakeLists.txt; 40 on CI's Windows) none gets more than twice its share, and with
    // CI's 2 and 4 machines (every other / every fourth shard) none more than 1.3 times.
    for (int shards : {2, 4, 16, 24, 40}) {
        std::vector<std::size_t> n(std::size_t(shards), 0);
        for (const auto& t : tests)
            for (int k = 0; k < shards; ++k) n[std::size_t(k)] += inShard(t.name, k, shards) ? 1 : 0;
        const double share = double(tests.size()) / shards;
        for (std::size_t c : n) CHECK(double(c) <= share * (shards >= 16 ? 2.0 : 1.3));
        // And by time: no shard expects more than 1.2 times the mean.
        const std::vector<double> sec = sf::test::shardSeconds(shards);
        const double mean = std::accumulate(sec.begin(), sec.end(), 0.0) / shards;
        const double most = *std::max_element(sec.begin(), sec.end());
        std::printf("  %d shards: %zu tests in all, %.1f s expected each, the most %.1f s\n", shards,
                    std::accumulate(n.begin(), n.end(), std::size_t(0)), mean, most);
        CHECK(most <= 1.2 * mean);
    }
}

#ifdef SF_VOXEL_ALL // (set by CMakeLists.txt wherever it adds the ctest entries, on every system)
namespace sf::test {
bool wantedBy(const char* name, const std::vector<const char*>& filters, const std::vector<const char*>& skips); // tests/test_main.cpp
}

// The voxel and remesh nightlies run as ctest entries from the same lists: the timed case alone, the rest as two entries on Windows and one
// elsewhere. Checked on every system: each case is in exactly one of the three, and they hold nothing else.
TEST(test_voxel_nightly_entries_hold_every_case_once) {
    struct Entry {
        std::vector<std::string> words;
        std::vector<const char*> filters, skips;
        explicit Entry(const std::string& list) {
            for (std::size_t at = 0; at <= list.size();) {
                const std::size_t end = std::min(list.find(',', at), list.size());
                words.push_back(list.substr(at, end - at));
                at = end + 1;
            }
            for (std::size_t i = 0; i < words.size(); ++i) {
                if (words[i] == "--skip" && i + 1 < words.size()) skips.push_back(words[++i].c_str());
                else filters.push_back(words[i].c_str());
            }
        }
        bool runs(const char* name) const { return sf::test::wantedBy(name, filters, skips); }
    };
    const Entry all(SF_VOXEL_ALL), strokes(SF_VOXEL_STROKES), rest(SF_VOXEL_REST), alone(SF_VOXEL_ALONE);
    int inAll = 0, inStrokes = 0, inRest = 0, inAlone = 0;
    for (const auto& t : sf::test::registry()) {
        if (std::string(t.name).rfind("nightly_", 0) != 0) continue;
        const int a = all.runs(t.name), s = strokes.runs(t.name), r = rest.runs(t.name), o = alone.runs(t.name);
        if (s + r + o != a) std::printf("  %s: in %d of the entries, %d expected\n", t.name, s + r + o, a);
        CHECK(s + r + o == a);
        inAll += a, inStrokes += s, inRest += r, inAlone += o;
    }
    std::printf("  %d cases: %d + %d + %d\n", inAll, inStrokes, inRest, inAlone);
    CHECK(inStrokes > 0 && inRest > 0 && inAlone == 1);
}
#endif

// The strict speed checks judge by default: only SF_TIMING_STRICT=0 stops that, and never in the timing gate (SF_BENCH_LIMITS=1).
TEST(speed_checks_judge_unless_a_workflow_says_print_only) {
    using sf::test::timingJudged;
    CHECK(timingJudged(nullptr, nullptr));
    CHECK(timingJudged("1", nullptr));
    CHECK(timingJudged("", nullptr));
    CHECK(!timingJudged("0", nullptr));
    CHECK(!timingJudged("0", "0"));
    CHECK(timingJudged("0", "1"));
}
