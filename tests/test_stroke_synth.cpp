// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The stroke synthesizer behind the UI test step stroke_synth (core/StrokeSynth.h): the same seed gives the same
// sample stream on every platform (golden hashes: this test runs on the Linux, Windows and macOS runners), and the
// streams move like a hand: sample gaps 4-16 ms, tremor in the 8-12 Hz band, an abrupt stop lifts at speed and a
// smooth one settles on the end, a pen's pressure ramps in and out.
#include "TestHarness.h"

#include "core/StrokeSynth.h"

#include <cmath>
#include <cstdio>

using namespace sf;

namespace {

StrokeSynthParams line(uint64_t seed, SynthProfile profile, SynthStop stop) {
    StrokeSynthParams p;
    p.seed = seed;
    p.profile = profile;
    p.stop = stop;
    p.waypoints = {{400.0, 300.0}, {900.0, 520.0}};
    p.seconds = 0.8;
    return p;
}

} // namespace

TEST(stroke_synth_sine_matches) {
    double worst = 0.0;
    for (int i = -4000; i <= 4000; ++i) {
        const double x = double(i) * 0.0137;
        worst = std::max(worst, std::abs(synthSin(x) - std::sin(x)));
    }
    std::printf("  synthSin worst error %.3g\n", worst);
    CHECK(worst < 1e-9);
}

TEST(stroke_synth_same_seed_same_stream) {
    for (const SynthProfile profile : {SynthProfile::Mouse, SynthProfile::Pen})
        for (const SynthStop stop : {SynthStop::Smooth, SynthStop::Abrupt}) {
            const StrokeSynthResult a = synthesizeStroke(line(42, profile, stop)), b = synthesizeStroke(line(42, profile, stop));
            CHECK(a.hash == b.hash);
            CHECK(a.samples.size() == b.samples.size());
            CHECK(synthesizeStroke(line(43, profile, stop)).hash != a.hash);
        }
    // The same stream on every platform: these hashes were made on Linux x86-64 (GCC); a runner that differs has
    // a float difference in core/StrokeSynth.cpp (a fused multiply-add, a libm call) to remove, not a hash to update.
    const struct {
        uint64_t seed;
        SynthProfile profile;
        SynthStop stop;
        uint64_t hash;
    } golden[] = {
        {1, SynthProfile::Mouse, SynthStop::Abrupt, 0x61fa7bb911f31929ull},
        {1, SynthProfile::Mouse, SynthStop::Smooth, 0x7f1190ebab991ca5ull},
        {7, SynthProfile::Pen, SynthStop::Smooth, 0x82e778badc8d30f1ull},
        {7, SynthProfile::Pen, SynthStop::Abrupt, 0x5f3acdec56d5f5f5ull},
    };
    for (const auto& g : golden) {
        const StrokeSynthResult r = synthesizeStroke(line(g.seed, g.profile, g.stop));
        std::printf("  seed %llu %s %s: %zu samples, hash 0x%016llxull\n", (unsigned long long)g.seed,
                    g.profile == SynthProfile::Pen ? "pen" : "mouse", g.stop == SynthStop::Abrupt ? "abrupt" : "smooth",
                    r.samples.size(), (unsigned long long)r.hash);
        CHECK(r.hash == g.hash);
    }
}

TEST(stroke_synth_moves_like_a_hand) {
    for (uint64_t seed = 1; seed <= 200; ++seed)
        for (const SynthProfile profile : {SynthProfile::Mouse, SynthProfile::Pen})
            for (const SynthStop stop : {SynthStop::Smooth, SynthStop::Abrupt}) {
                const StrokeSynthParams p = line(seed, profile, stop);
                const StrokeSynthResult r = synthesizeStroke(p);
                const auto& s = r.samples;
                CHECK(s.size() > 20);
                if (s.size() < 4) continue;
                // Gaps 4-16 ms (the last may be shorter: the stroke's end lands between two reports).
                int64_t lo = 1 << 30, hi = 0;
                for (size_t i = 1; i + 1 < s.size(); ++i) {
                    lo = std::min(lo, s[i].us - s[i - 1].us);
                    hi = std::max(hi, s[i].us - s[i - 1].us);
                }
                CHECK(lo >= 4000 && hi <= 16000);
                CHECK(s.back().us > s[s.size() - 2].us);
                // Starts on the first waypoint and ends on the last (within the tremor and the mouse's whole pixels).
                const double tol = 2.0;
                CHECK(std::abs(s.front().x - 400.0) < tol && std::abs(s.front().y - 300.0) < tol);
                CHECK(std::abs(s.back().x - 900.0) < tol && std::abs(s.back().y - 520.0) < tol);
                // An abrupt stop lifts at speed; a smooth one has come to rest (only tremor left).
                if (stop == SynthStop::Abrupt) CHECK(r.endSpeed > 300.0);
                else CHECK(r.endSpeed < 120.0);
                // A smooth stop overshoots the end, then comes back: some sample lies past the end along the stroke.
                if (stop == SynthStop::Smooth) {
                    const double ux = 500.0 / std::sqrt(500.0 * 500.0 + 220.0 * 220.0), uy = 220.0 / std::sqrt(500.0 * 500.0 + 220.0 * 220.0);
                    double past = -1e9;
                    for (const SynthSample& q : s) past = std::max(past, (q.x - 900.0) * ux + (q.y - 520.0) * uy);
                    CHECK(past > 3.0);
                }
                // A pen ramps in and out; its pressure stays in range.
                for (const SynthSample& q : s) CHECK(q.pressure > 0.0f && q.pressure <= 1.0f);
                if (profile == SynthProfile::Pen) {
                    float top = 0.0f;
                    for (const SynthSample& q : s) top = std::max(top, q.pressure);
                    CHECK(s.front().pressure < 0.15f && s.back().pressure < 0.15f && top > 0.5f);
                }
            }
}

TEST(stroke_synth_tremor_band) {
    // A still hand (a pen held on one point: both waypoints the same, no overshoot): what moves is the tremor, and its
    // strongest frequency lies in 8-12 Hz. A plain DFT over the evenly re-sampled x.
    StrokeSynthParams p = line(5, SynthProfile::Pen, SynthStop::Abrupt);
    p.waypoints = {{500.0, 500.0}, {500.0, 500.0}};
    p.seconds = 2.0;
    p.tremorPx = 1.0;
    const StrokeSynthResult r = synthesizeStroke(p);
    const auto& s = r.samples;
    CHECK(s.size() > 100);
    double moved = 0.0;
    for (const SynthSample& q : s) moved = std::max(moved, double(std::abs(q.x - 500.0f)));
    CHECK(moved > 0.3 && moved < 2.0);
    double bestHz = 0.0, bestPower = -1.0;
    const double span = double(s.back().us) * 1e-6;
    for (double hz = 2.0; hz <= 30.0; hz += 0.25) {
        double re = 0.0, im = 0.0;
        for (size_t i = 1; i < s.size(); ++i) {
            const double t = double(s[i].us) * 1e-6, dt = double(s[i].us - s[i - 1].us) * 1e-6;
            re += (s[i].x - 500.0) * std::cos(2.0 * 3.14159265358979 * hz * t) * dt;
            im += (s[i].x - 500.0) * std::sin(2.0 * 3.14159265358979 * hz * t) * dt;
        }
        const double power = (re * re + im * im) / span;
        if (power > bestPower) {
            bestPower = power;
            bestHz = hz;
        }
    }
    std::printf("  tremor peak %.2f Hz\n", bestHz);
    CHECK(bestHz >= 7.5 && bestHz <= 12.5);
}
