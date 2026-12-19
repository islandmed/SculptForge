// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/StrokeSynth.h"

#include <algorithm>
#include <cmath>

namespace sf {

namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr double kTwoPi = 2.0 * kPi;

// The minimum-jerk position profile: 0 -> 1 with zero speed and acceleration at both ends.
double minJerk(double t) {
    t = std::clamp(t, 0.0, 1.0);
    return t * t * t * (10.0 + t * (-15.0 + 6.0 * t));
}

double quantize(double v, double step) { return std::floor(v / step + 0.5) * step; }

struct Polyline {
    std::vector<SynthPoint> pts;
    std::vector<double> cum; // arc length at each point

    void push(SynthPoint p) {
        if (!pts.empty()) {
            const double dx = p.x - pts.back().x, dy = p.y - pts.back().y;
            const double d = std::sqrt(dx * dx + dy * dy);
            if (d < 1e-9) return;
            cum.push_back(cum.back() + d);
        } else {
            cum.push_back(0.0);
        }
        pts.push_back(p);
    }
    double length() const { return cum.empty() ? 0.0 : cum.back(); }
    SynthPoint at(double s) const { // the point at arc length s (clamped)
        if (pts.size() < 2) return pts.empty() ? SynthPoint{} : pts[0];
        s = std::clamp(s, 0.0, length());
        const size_t i = size_t(std::upper_bound(cum.begin(), cum.end(), s) - cum.begin());
        const size_t b = std::min(std::max<size_t>(i, 1), pts.size() - 1), a = b - 1;
        const double span = cum[b] - cum[a], u = span > 0.0 ? (s - cum[a]) / span : 0.0;
        return {pts[a].x + (pts[b].x - pts[a].x) * u, pts[a].y + (pts[b].y - pts[a].y) * u};
    }
};

// A Catmull-Rom curve through the waypoints (ends repeated), sampled densely.
Polyline throughWaypoints(const std::vector<SynthPoint>& w) {
    Polyline line;
    constexpr int kPerLeg = 48;
    const size_t n = w.size();
    for (size_t i = 0; i + 1 < n; ++i) {
        const SynthPoint& p0 = w[i == 0 ? 0 : i - 1];
        const SynthPoint& p1 = w[i];
        const SynthPoint& p2 = w[i + 1];
        const SynthPoint& p3 = w[std::min(i + 2, n - 1)];
        for (int k = (i == 0 ? 0 : 1); k <= kPerLeg; ++k) {
            const double t = double(k) / double(kPerLeg), t2 = t * t, t3 = t2 * t;
            auto cr = [&](double a, double b, double c, double d) {
                return 0.5 * (2.0 * b + (-a + c) * t + (2.0 * a - 5.0 * b + 4.0 * c - d) * t2 + (-a + 3.0 * b - 3.0 * c + d) * t3);
            };
            line.push({cr(p0.x, p1.x, p2.x, p3.x), cr(p0.y, p1.y, p2.y, p3.y)});
        }
    }
    return line;
}

void putU64(uint64_t& h, uint64_t v) {
    for (int i = 0; i < 8; ++i) {
        h ^= (v >> (8 * i)) & 0xffu;
        h *= 1099511628211ull;
    }
}

} // namespace

double synthSin(double x) {
    if (!(x == x) || x > 1e12 || x < -1e12) return 0.0;
    double r = x - std::floor(x / kTwoPi + 0.5) * kTwoPi; // [-pi, pi]
    if (r > kPi * 0.5) r = kPi - r;
    else if (r < -kPi * 0.5) r = -kPi - r; // [-pi/2, pi/2]
    const double r2 = r * r;
    // Taylor to x^17: the remainder on [-pi/2, pi/2] is below 1e-13.
    double s = 1.0 / 355687428096000.0;          // 1/17!
    s = s * r2 - 1.0 / 1307674368000.0;          // 1/15!
    s = s * r2 + 1.0 / 6227020800.0;             // 1/13!
    s = s * r2 - 1.0 / 39916800.0;               // 1/11!
    s = s * r2 + 1.0 / 362880.0;                 // 1/9!
    s = s * r2 - 1.0 / 5040.0;                   // 1/7!
    s = s * r2 + 1.0 / 120.0;                    // 1/5!
    s = s * r2 - 1.0 / 6.0;                      // 1/3!
    s = s * r2 + 1.0;
    return s * r;
}

uint64_t SynthRng::next() { // splitmix64
    uint64_t z = (state += 0x9e3779b97f4a7c15ull);
    z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ull;
    z = (z ^ (z >> 27)) * 0x94d049bb133111ebull;
    return z ^ (z >> 31);
}

double SynthRng::uniform() { return double(next() >> 11) * (1.0 / 9007199254740992.0); }

StrokeSynthResult synthesizeStroke(const StrokeSynthParams& p) {
    StrokeSynthResult out;
    if (p.waypoints.size() < 2) return out;
    const bool pen = p.profile == SynthProfile::Pen, abrupt = p.stop == SynthStop::Abrupt;
    SynthRng rng(p.seed * 0x2545f4914f6cdd1dull + 0x1234567u);
    // Every draw comes in this fixed order, whatever the options, so one option doesn't reshuffle the others.
    const double duration = std::max(0.05, p.seconds) * rng.range(0.85, 1.15);
    const double skew = rng.range(-0.25, 0.25);                   // speed peak earlier or later than half way
    const double bow = rng.range(-1.0, 1.0) * (pen ? 0.02 : 0.03); // sideways curve, fraction of the chord
    const double pressDwell = pen ? rng.range(0.010, 0.040) : rng.range(0.0, 0.025);
    const double stopAt = rng.range(0.62, 0.80);                  // abrupt: where on the bell the hand halts
    const double overshootScale = rng.range(0.6, 1.4), overshootSide = rng.range(-0.3, 0.3);
    const double correction = rng.range(0.10, 0.18), endDwell = rng.range(0.03, 0.08);
    const double tremor = (p.tremorPx >= 0.0 ? p.tremorPx : (pen ? 0.5 : 0.35));
    double tf[4], tph[4], ta[4];
    for (int i = 0; i < 4; ++i) { // x: two oscillators, y: two
        tf[i] = rng.range(8.0, 12.0);
        tph[i] = rng.range(0.0, kTwoPi);
        ta[i] = (i % 2 == 0) ? rng.range(0.5, 1.0) : rng.range(0.2, 0.5);
    }
    const double peak = std::min(1.0, std::max(0.0, p.pressure) * rng.range(0.85, 1.10));
    const double rampIn = rng.range(0.04, 0.09), startPressure = rng.range(0.02, 0.08);
    const double rampOut = abrupt ? rng.range(0.008, 0.016) : rng.range(0.03, 0.07), endPressure = rng.range(0.02, 0.06);
    const double waveF = rng.range(1.0, 3.0), wavePh = rng.range(0.0, kTwoPi);

    // The path: through the waypoints, bowed sideways off the chord.
    Polyline base = throughWaypoints(p.waypoints);
    const SynthPoint first = p.waypoints.front(), last = p.waypoints.back();
    const double cx = last.x - first.x, cy = last.y - first.y, chord = std::sqrt(cx * cx + cy * cy);
    const double nx = chord > 0.0 ? -cy / chord : 0.0, ny = chord > 0.0 ? cx / chord : 0.0;
    Polyline path;
    const double baseLen = base.length();
    for (size_t i = 0; i < base.pts.size(); ++i) {
        const double u = baseLen > 0.0 ? base.cum[i] / baseLen : 0.0;
        const double off = bow * chord * synthSin(kPi * u);
        path.push({base.pts[i].x + nx * off, base.pts[i].y + ny * off});
    }
    // Smooth stop: the movement carries on past the end along its last direction, then a corrective sub-movement.
    SynthPoint overshootTo = last;
    if (!abrupt) {
        const size_t n = path.pts.size();
        const SynthPoint a = path.pts[n >= 2 ? n - 2 : 0], b = path.pts[n - 1];
        const double dx = b.x - a.x, dy = b.y - a.y, d = std::sqrt(dx * dx + dy * dy);
        const SynthPoint& legFrom = p.waypoints[p.waypoints.size() - 2];
        const double lx = last.x - legFrom.x, ly = last.y - legFrom.y;
        const double leg = std::sqrt(lx * lx + ly * ly);
        const double dist = (p.overshoot >= 0.0 ? p.overshoot : (pen ? 0.03 : 0.06)) * leg * overshootScale;
        if (d > 0.0 && dist > 0.0) {
            const double ux = dx / d, uy = dy / d;
            overshootTo = {b.x + ux * dist - uy * dist * overshootSide, b.y + uy * dist + ux * dist * overshootSide};
            path.push(overshootTo);
        }
    }
    const double length = path.length();
    const double moveEnd = pressDwell + duration;
    const double total = abrupt ? moveEnd : moveEnd + correction + endDwell;
    const double bellEnd = minJerk(stopAt);

    auto position = [&](double t) -> SynthPoint {
        SynthPoint q;
        if (t <= pressDwell) {
            q = path.pts.front();
        } else if (t < moveEnd || abrupt) {
            const double tau = std::clamp((t - pressDwell) / duration, 0.0, 1.0);
            const double warped = tau + skew * tau * (1.0 - tau);
            const double f = abrupt ? minJerk(warped * stopAt) / bellEnd : minJerk(warped);
            q = path.at(f * length);
        } else {
            const double f = minJerk((t - moveEnd) / correction);
            q = {overshootTo.x + (last.x - overshootTo.x) * f, overshootTo.y + (last.y - overshootTo.y) * f};
        }
        q.x += tremor * (ta[0] * synthSin(kTwoPi * tf[0] * t + tph[0]) + ta[1] * synthSin(kTwoPi * tf[1] * t + tph[1]));
        q.y += tremor * (ta[2] * synthSin(kTwoPi * tf[2] * t + tph[2]) + ta[3] * synthSin(kTwoPi * tf[3] * t + tph[3]));
        return q;
    };
    auto pressure = [&](double t) -> double {
        if (!pen) return 1.0;
        double v = peak * (1.0 + 0.06 * synthSin(kTwoPi * waveF * t + wavePh));
        if (t < rampIn) {
            const double f = minJerk(t / rampIn);
            v = startPressure + (v - startPressure) * f;
        }
        if (t > total - rampOut) {
            const double f = minJerk((t - (total - rampOut)) / rampOut);
            v = v + (endPressure - v) * f;
        }
        return v;
    };

    // Sample times: a mouse reports every 4-16 ms; a pen at ~240 Hz with a coalesced gap now and then.
    std::vector<double> times{0.0};
    for (double t = 0.0;;) {
        double step;
        if (pen) step = rng.uniform() < 0.9 ? rng.range(0.0040, 0.0044) : rng.range(0.008, 0.016);
        else step = rng.range(0.004, 0.016);
        t += step;
        if (t >= total) break;
        times.push_back(t);
    }
    times.push_back(total);

    const double xyStep = pen ? 1.0 / 64.0 : 1.0; // a mouse counts whole pixels
    uint64_t h = 1469598103934665603ull;
    for (const double t : times) {
        const SynthPoint q = position(t);
        SynthSample s;
        s.us = int64_t(std::floor(t * 1e6 + 0.5));
        s.x = float(quantize(q.x, xyStep));
        s.y = float(quantize(q.y, xyStep));
        const double noise = pen ? rng.range(-0.012, 0.012) : 0.0;
        s.pressure = float(pen ? quantize(std::clamp(pressure(t) + noise, 1.0 / 4096.0, 1.0), 1.0 / 4096.0) : 1.0);
        if (!out.samples.empty() && out.samples.back().us == s.us) continue; // (two times rounding to one microsecond)
        out.samples.push_back(s);
        putU64(h, uint64_t(s.us));
        putU64(h, uint64_t(int64_t(std::floor(double(s.x) * 64.0 + 0.5))));
        putU64(h, uint64_t(int64_t(std::floor(double(s.y) * 64.0 + 0.5))));
        putU64(h, uint64_t(int64_t(std::floor(double(s.pressure) * 4096.0 + 0.5))));
    }
    out.hash = h;
    const size_t n = out.samples.size();
    if (n >= 4) {
        const SynthSample &a = out.samples[n - 4], &b = out.samples[n - 1];
        const double dt = double(b.us - a.us) * 1e-6;
        const double dx = double(b.x - a.x), dy = double(b.y - a.y);
        out.endSpeed = dt > 0.0 ? std::sqrt(dx * dx + dy * dy) / dt : 0.0;
    }
    return out;
}

} // namespace sf
