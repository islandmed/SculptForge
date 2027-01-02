// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Dependency-free test harness. Each tests/test_*.cpp file includes this and
// defines TEST(name) { CHECK(...); } cases; tests/test_main.cpp runs them all.
// New test files are picked up by CMake automatically (re-run cmake).
#pragma once

#include "core/Document.h"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <functional>
#include <string>
#include <vector>

namespace sf::test {

inline int g_failures = 0;
inline int g_checks = 0;
inline bool g_skipped = false; // the running test measured nothing (SF_SKIP)

struct TestCase {
    const char* name;
    std::function<void()> fn;
    const char* file; // the tests/test_*.cpp it is in: its area (tests/areas.map [units]), SF_TEST_AREA
};
inline std::vector<TestCase>& registry() {
    static std::vector<TestCase> r;
    return r;
}
// An opt-in bench without its switch: `if (!std::getenv("SF_X_BENCH")) SF_SKIP("set SF_X_BENCH=1");` says [SKIP], not
// [ OK ], and a run in which every test skipped ends with exit code 77 (SKIP_RETURN_CODE: Skipped, not Passed).
#define SF_SKIP(why)                          \
    do {                                      \
        std::printf("  skipped: %s\n", why); \
        sf::test::g_skipped = true;           \
        return;                               \
    } while (0)
struct Register {
    Register(const char* n, std::function<void()> f, const char* file) { registry().push_back({n, std::move(f), file}); }
};

inline Document makeDoc(Mesh m) {
    Document d;
    d.setMesh(std::move(m));
    return d;
}

// `sculptforge_tests --shard K/N` (tests/test_main.cpp) runs shard K of N; every test is in exactly one of the N
// shards (sf::test::inShard). Shards are balanced by time, not by count: the tests in tests/shard_times.inc (the
// slow ones, seconds measured on the PC; tools/test/shard_times.py writes it) go longest first to the shard with the
// least work so far (the time-ordered greedy pass), after every other test is placed by its name's hash (FNV-1a), so
// a quick test stays in its shard when others are added and the slow tests of one file don't land together (CI runs
// every other shard on one machine, ctest -I K,,N; by registration index that machine got all the slow ones).
inline std::uint32_t shardHash(const char* name) {
    std::uint32_t h = 2166136261u;
    for (const char* c = name; *c; ++c) h = (h ^ std::uint8_t(*c)) * 16777619u;
    return h ^ (h >> 16); // the low bits of FNV-1a alone follow the last character too closely
}
// A shard's expected seconds for each of N shards (tests/test_main.cpp), and inShard from it.
std::vector<double> shardSeconds(int shards);
bool inShard(const char* name, int shard, int shards);
// The area (tests/areas.map [units]) of a test file, "" when the map has no line for it.
std::string areaOfFile(const char* file);

// A sanitizer build runs several times slower, unevenly: its times say nothing about the app's speed.
#if defined(__SANITIZE_ADDRESS__) || defined(__SANITIZE_THREAD__)
#define SF_SANITIZED_BUILD 1
#elif defined(__has_feature)
#if __has_feature(address_sanitizer) || __has_feature(thread_sanitizer) || __has_feature(memory_sanitizer)
#define SF_SANITIZED_BUILD 1
#endif
#endif
#ifndef SF_SANITIZED_BUILD
#define SF_SANITIZED_BUILD 0
#endif

// A wall-clock limit for a speed check: the value given on a developer machine, four times that on a CI runner
// (CI or GITHUB_ACTIONS set: shared, often loaded virtual machines, where Windows runners have flaked at 1.1x), and
// the value itself again with SF_BENCH_LIMITS=1, which is how benchmarks are judged. The iPad simulator (SF_IOS) runs on a
// loaded shared Mac, 4x to 20x slower than a runner on these (12-07: a 20 s and a 22 ms limit failed it and skipped the
// TestFlight upload): no limit there, the bodies and correctness checks still run.
inline double timeLimit(double local) {
    if (SF_SANITIZED_BUILD) {
        std::printf("  skipped: time not judged here (sanitizer build)\n");
        return 1e9;
    }
    const char* strict = std::getenv("SF_BENCH_LIMITS");
    if (strict && std::string(strict) == "1") return local;
#ifdef SF_IOS
    return 1e9;
#endif
    if (std::getenv("CI") || std::getenv("GITHUB_ACTIONS")) return local * 4.0;
    // tools/test/run.py sets SF_TIME_LIMIT_SCALE for a parallel run (ctest -jN): the machine is as loaded as CI's.
    const char* scale = std::getenv("SF_TIME_LIMIT_SCALE");
    const double k = scale ? std::atof(scale) : 0.0;
    return k > 1.0 ? local * k : local;
}

// A strict speed check (tools/test/timing_gate.py lists them): `ok` = within its limit. Judged everywhere, except where a workflow says
// SF_TIMING_STRICT=0 (hosted runners: shared machines, 6 of 28 package builds on 12-20/21 went red on their noise alone); there the
// numbers are printed, and written to the job's summary, as ctest hides what a passing test prints. SF_BENCH_LIMITS=1 (the timing gate) always judges.
inline bool timingJudged(const char* strict, const char* bench) {
    return (bench && std::string(bench) == "1") || !strict || std::string(strict) != "0";
}
inline bool timingOk(bool ok, const std::string& numbers) {
    const bool judged = !SF_SANITIZED_BUILD && timingJudged(std::getenv("SF_TIMING_STRICT"), std::getenv("SF_BENCH_LIMITS"));
    const std::string line = numbers + (judged ? "" : ok ? " (within its limit; not judged here)" : " (OVER ITS LIMIT; not judged here)");
    std::printf("%s\n", line.c_str());
    if (const char* f = judged ? nullptr : std::getenv("GITHUB_STEP_SUMMARY"))
        if (std::FILE* o = std::fopen(f, "a")) {
            std::fprintf(o, "- speed: %s\n", line.c_str());
            std::fclose(o);
        }
    return ok || !judged;
}

// Tests that open real network connections (WebRTC peers over the machine's interfaces) return early with
// SF_TEST_NO_NETWORK=1: the release package jobs (.github/workflows/packages.yml) set it, because a runner's network
// can stall them (ar_link_sends_the_model_over_webrtc timed out on the Windows runner); CI and local runs keep them.
inline bool networkTestsOff() {
    const char* off = std::getenv("SF_TEST_NO_NETWORK");
    return off && std::string(off) == "1";
}

// The fastest of `repeats` runs of f, in milliseconds. A speed check on shared runners compares two of these (the same
// work on a size N and 4N input, how it scales) instead of one against a fixed bar: a busy machine slows both runs
// alike, and the minimum drops the runs another process interrupted.
template <class F>
double bestMs(int repeats, F&& f) {
    double best = 1e300;
    for (int i = 0; i < repeats; ++i) {
        const auto t0 = std::chrono::steady_clock::now();
        f();
        best = std::min(best, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
    }
    return best;
}

inline std::string tempPath(const char* name) { return (std::filesystem::temp_directory_path() / name).string(); }

} // namespace sf::test

#define CHECK(cond)                                                                     \
    do {                                                                                \
        ++::sf::test::g_checks;                                                         \
        if (!(cond)) {                                                                  \
            ++::sf::test::g_failures;                                                   \
            std::printf("  FAILED %s:%d: %s\n", __FILE__, __LINE__, #cond);             \
        }                                                                               \
    } while (0)

#define TEST(name)                                                  \
    static void name();                                             \
    static ::sf::test::Register reg_##name(#name, name, __FILE__);  \
    static void name()

using sf::test::bestMs;
using sf::test::makeDoc;
using sf::test::tempPath;
using sf::test::timeLimit;
using sf::test::timingOk;
