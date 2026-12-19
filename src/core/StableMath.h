// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Sine, cosine, atan2, exp, log, pow and acos from + - * / and sqrt only (the IEEE operations every platform rounds
// alike), so every operating system gives the same bits: each standard library rounds the last bit of its
// transcendentals its own way, and a drape or a quad remesh that starts a bit apart ends up visibly apart (Quad Remesh
// gave 60240 quads on macOS and 60538 on Linux for the same model). Accurate to a few units in the last place of a
// double; float overloads round the double result.
#pragma once

#include <cmath>
#include <initializer_list>
#include <limits>

namespace sf {

inline void stableSinCos(double x, double& s, double& c) {
    // x = k pi/2 + r, |r| <= pi/4 (pi/2 split in two so k pi/2 is exact for |k| < 2^20)
    constexpr double kTwoOverPi = 0.63661977236758134308;
    constexpr double kPio2Hi = 1.5707963267341256e+00, kPio2Lo = 6.0771005065061922e-11;
    const double k = std::floor(x * kTwoOverPi + 0.5);
    const double r = (x - k * kPio2Hi) - k * kPio2Lo;
    const double r2 = r * r;
    // Taylor series to r^17 / r^16 (the next terms are under 1e-17 on |r| <= pi/4)
    const double sr = r * (1.0 + r2 * (-1.0 / 6.0 + r2 * (1.0 / 120.0 + r2 * (-1.0 / 5040.0 + r2 * (1.0 / 362880.0 +
                      r2 * (-1.0 / 39916800.0 + r2 * (1.0 / 6227020800.0 + r2 * (-1.0 / 1307674368000.0 +
                      r2 * (1.0 / 355687428096000.0)))))))));
    const double cr = 1.0 + r2 * (-0.5 + r2 * (1.0 / 24.0 + r2 * (-1.0 / 720.0 + r2 * (1.0 / 40320.0 +
                      r2 * (-1.0 / 3628800.0 + r2 * (1.0 / 479001600.0 + r2 * (-1.0 / 87178291200.0 +
                      r2 * (1.0 / 20922789888000.0))))))));
    const long q = long(k) & 3;
    s = q == 0 ? sr : q == 1 ? cr : q == 2 ? -sr : -cr;
    c = q == 0 ? cr : q == 1 ? -sr : q == 2 ? -cr : sr;
}

inline double stableSin(double x) {
    double s, c;
    stableSinCos(x, s, c);
    return s;
}
inline double stableCos(double x) {
    double s, c;
    stableSinCos(x, s, c);
    return c;
}
inline float stableSin(float x) { return float(stableSin(double(x))); }
inline float stableCos(float x) { return float(stableCos(double(x))); }

inline double stableExp(double x) {
    if (std::isnan(x)) return x;
    if (x > 709.78) return HUGE_VAL;
    if (x < -745.2) return 0.0;
    // x = k ln2 + r, |r| <= ln2/2 (ln2 split in two so k ln2 is exact for |k| < 2^11)
    constexpr double kInvLn2 = 1.4426950408889634074, kLn2Hi = 6.93147180369123816490e-01, kLn2Lo = 1.90821492927058770002e-10;
    const double k = std::floor(x * kInvLn2 + 0.5);
    const double r = (x - k * kLn2Hi) - k * kLn2Lo;
    // Taylor series to r^14 (the next term is under 1e-19 on |r| <= 0.35)
    double p = 1.0 / 87178291200.0;
    for (double d : {6227020800.0, 479001600.0, 39916800.0, 3628800.0, 362880.0, 40320.0, 5040.0, 720.0, 120.0, 24.0, 6.0, 2.0, 1.0, 1.0})
        p = p * r + 1.0 / d;
    return std::ldexp(p, int(k)); // (exact: a power of two)
}

inline double stableLog(double x) {
    if (std::isnan(x) || x < 0.0) return std::numeric_limits<double>::quiet_NaN();
    if (x == 0.0) return -HUGE_VAL;
    if (std::isinf(x)) return x;
    int e = 0;
    double m = std::frexp(x, &e); // x = m 2^e, m in [0.5, 1) (exact)
    if (m < 0.70710678118654752440) m *= 2.0, --e;
    // log m = 2 atanh f, f = (m - 1) / (m + 1), |f| <= 0.1716: series to f^25 (the next term is under 1e-20)
    const double f = (m - 1.0) / (m + 1.0), f2 = f * f;
    double s = 1.0 / 25.0;
    for (int n = 23; n >= 1; n -= 2) s = s * f2 + 1.0 / double(n);
    constexpr double kLn2Hi = 6.93147180369123816490e-01, kLn2Lo = 1.90821492927058770002e-10;
    return double(e) * kLn2Hi + (double(e) * kLn2Lo + 2.0 * f * s);
}

// x^y for x >= 0 as exp(y log x): NOT FOR GENERAL USE (up to ~250 ulp, about 5e-14 relative, for large results; no
// negative bases, which give NaN). For Quad Remesh's sizes and ratios and the drape only; tests/test_stable_math.cpp
// holds the bounds of every function here.
inline double stablePow(double x, double y) {
    if (y == 0.0) return 1.0;
    if (x == 0.0) return y > 0.0 ? 0.0 : HUGE_VAL;
    return stableExp(y * stableLog(x));
}

namespace detail {
// atan t for 0 <= t <= 1
inline double stableAtan01(double t) {
    constexpr double kSqrt3 = 1.73205080756887729353, kPi6 = 0.52359877559829887308, kTan15 = 0.26794919243112270647;
    double base = 0.0;
    if (t > kTan15) t = (t * kSqrt3 - 1.0) / (t + kSqrt3), base = kPi6; // atan t = pi/6 + atan((t sqrt3 - 1) / (t + sqrt3))
    // |t| <= tan 15 deg: series to t^31 (the next term is under 1e-19)
    const double t2 = t * t;
    double s = 1.0 / 31.0;
    for (int n = 29; n >= 1; n -= 2) s = -s * t2 + 1.0 / double(n);
    return base + t * s;
}
} // namespace detail

inline double stableAtan2(double y, double x) {
    constexpr double kPi = 3.14159265358979323846, kPi2 = 1.57079632679489661923;
    if (std::isnan(x) || std::isnan(y)) return std::numeric_limits<double>::quiet_NaN();
    if (y == 0.0) return std::signbit(x) ? std::copysign(kPi, y) : std::copysign(0.0, y);
    if (x == 0.0) return std::copysign(kPi2, y);
    const double ax = std::abs(x), ay = std::abs(y);
    double a;
    if (std::isinf(ax) || std::isinf(ay)) a = std::isinf(ax) ? (std::isinf(ay) ? 0.25 * kPi : 0.0) : kPi2;
    else a = ay <= ax ? detail::stableAtan01(ay / ax) : kPi2 - detail::stableAtan01(ax / ay);
    if (x < 0.0) a = kPi - a;
    return std::copysign(a, y);
}

inline double stableAcos(double x) {
    if (std::isnan(x) || x < -1.0 || x > 1.0) return std::numeric_limits<double>::quiet_NaN();
    return stableAtan2(std::sqrt((1.0 - x) * (1.0 + x)), x);
}

inline float stableExp(float x) { return float(stableExp(double(x))); }
inline float stableLog(float x) { return float(stableLog(double(x))); }
inline float stablePow(float x, float y) { return float(stablePow(double(x), double(y))); }
inline float stableAtan2(float y, float x) { return float(stableAtan2(double(y), double(x))); }
inline float stableAcos(float x) { return float(stableAcos(double(x))); }

} // namespace sf
