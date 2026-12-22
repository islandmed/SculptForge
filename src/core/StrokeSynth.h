// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
// Human-like stroke synthesis for tests (the UI test step stroke_synth, app/UiTest.cpp).
//
// A seeded generator of pointer samples that move like a hand: a minimum-jerk path through waypoints with a
// slight bow, a skewed speed profile, physiological tremor (8-12 Hz, sub-pixel to a pixel), jittered sample
// times (4-16 ms apart), an overshoot and its correction or an abrupt stop at speed, and for a pen a pressure
// ramp in and out with noise. The same seed gives the identical sample stream on every platform: only + - * /
// and sqrt on doubles (IEEE, correctly rounded; sculptforge_core builds with -ffp-contract=off), its own sine
// instead of libm's, and the output rounded to microseconds, 1/64 px and 1/4096 pressure.
#pragma once

#include <cstdint>
#include <vector>

namespace sf {

enum class SynthProfile { Mouse, Pen };
enum class SynthStop { Smooth, Abrupt };

struct SynthPoint {
    double x = 0.0, y = 0.0; // pixels
};

struct StrokeSynthParams {
    uint64_t seed = 1;
    SynthProfile profile = SynthProfile::Mouse;
    SynthStop stop = SynthStop::Smooth;
    std::vector<SynthPoint> waypoints; // at least 2, pixels
    double seconds = 0.8;              // the movement's time before the seed's +-15%
    double pressure = 0.7;             // pen: the peak pressure before the seed's variation
    double tremorPx = -1.0;            // tremor amplitude, px (-1: the profile's, mouse 0.35, pen 0.5)
    double overshoot = -1.0;           // smooth stop: overshoot as a fraction of the last leg (-1: mouse 0.06, pen 0.03)
};

struct SynthSample {
    int64_t us = 0;        // microseconds since the press (0 = the press itself, at the first waypoint)
    float x = 0.0f, y = 0.0f;
    float pressure = 1.0f; // pen: 0..1; mouse: 1
};

struct StrokeSynthResult {
    std::vector<SynthSample> samples; // samples[0] is the press; the release follows the last sample at once
    double endSpeed = 0.0;            // px/s over the last 3 samples (an abrupt stop lifts at speed)
    uint64_t hash = 0;                // FNV-1a over the quantized samples: equal on every platform for a seed
};

StrokeSynthResult synthesizeStroke(const StrokeSynthParams& p);

// Exposed for the unit test: the generator's sine (|error| < 1e-9 on any finite input) and PRNG.
double synthSin(double x);
struct SynthRng {
    uint64_t state;
    explicit SynthRng(uint64_t seed) : state(seed) {}
    uint64_t next();
    double uniform();                   // [0, 1)
    double range(double a, double b) { return a + (b - a) * uniform(); }
};

} // namespace sf
