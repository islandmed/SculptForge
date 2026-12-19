// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// core/StableMath.h gives the same bits on every platform (Quad Remesh and the garment drape depend on it), and it is
// accurate: checked against a fixed table of correctly rounded results (tests/stable_math_ref.h, made with 60-digit
// decimal arithmetic by tools/gen_stable_math_ref.py), never against the platform's own libm, plus the special values.
#include "TestHarness.h"

#include "core/StableMath.h"
#include "stable_math_ref.h"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>

using namespace sf;

namespace {

int64_t ordered(double x) {
    int64_t i;
    std::memcpy(&i, &x, 8);
    return i < 0 ? -(i & 0x7fffffffffffffffll) : i;
}

int64_t ulps(double got, double want) {
    if (got == want) return 0;
    if (std::isnan(got) || std::isnan(want) || std::isinf(got) || std::isinf(want)) return std::numeric_limits<int64_t>::max();
    const int64_t d = ordered(got) - ordered(want);
    return d < 0 ? -d : d;
}

template <size_t N, class F>
int64_t worst(const stable_math_ref::Row (&rows)[N], F f) {
    int64_t w = 0;
    for (const auto& r : rows) w = std::max(w, ulps(f(r.a, r.b), r.want));
    return w;
}

bool same(double a, double b) { // bit-for-bit, NaN equal to NaN, -0 apart from +0
    if (std::isnan(a) || std::isnan(b)) return std::isnan(a) && std::isnan(b);
    return a == b && std::signbit(a) == std::signbit(b);
}

constexpr double kInf = std::numeric_limits<double>::infinity();
constexpr double kNan = std::numeric_limits<double>::quiet_NaN();
constexpr double kPi = 3.14159265358979323846;

} // namespace

TEST(stable_math_matches_reference_within_ulp_bounds) {
    const int64_t a = worst(stable_math_ref::atan2Rows, [](double y, double x) { return stableAtan2(y, x); });
    const int64_t e = worst(stable_math_ref::expRows, [](double x, double) { return stableExp(x); });
    const int64_t l = worst(stable_math_ref::logRows, [](double x, double) { return stableLog(x); });
    const int64_t p = worst(stable_math_ref::powRows, [](double x, double y) { return stablePow(x, y); });
    const int64_t c = worst(stable_math_ref::acosRows, [](double x, double) { return stableAcos(x); });
    const int64_t s = worst(stable_math_ref::sinRows, [](double x, double) { return stableSin(x); });
    const int64_t o = worst(stable_math_ref::cosRows, [](double x, double) { return stableCos(x); });
    std::printf("stable math worst ulp: atan2 %lld exp %lld log %lld pow %lld acos %lld sin %lld cos %lld\n", (long long)a, (long long)e,
                (long long)l, (long long)p, (long long)c, (long long)s, (long long)o);
    CHECK(a <= 4);
    CHECK(e <= 2);
    CHECK(l <= 3);
    CHECK(p <= 256); // exp(y log x): not for general use (StableMath.h)
    CHECK(c <= 4);
    CHECK(s <= 3);
    CHECK(o <= 3);
}

TEST(stable_math_special_values) {
    const double sub = std::numeric_limits<double>::denorm_min(), tiny = 1e-310;
    // atan2: four quadrants, signed zeros, infinities, NaN
    CHECK(std::abs(stableAtan2(1.0, 1.0) - 0.25 * kPi) < 1e-15);
    CHECK(std::abs(stableAtan2(1.0, -1.0) - 0.75 * kPi) < 1e-15);
    CHECK(std::abs(stableAtan2(-1.0, -1.0) + 0.75 * kPi) < 1e-15);
    CHECK(std::abs(stableAtan2(-1.0, 1.0) + 0.25 * kPi) < 1e-15);
    CHECK(same(stableAtan2(0.0, 1.0), 0.0));
    CHECK(same(stableAtan2(-0.0, 1.0), -0.0));
    CHECK(same(stableAtan2(0.0, 0.0), 0.0));
    CHECK(same(stableAtan2(-0.0, 0.0), -0.0));
    CHECK(same(stableAtan2(0.0, -0.0), kPi));
    CHECK(same(stableAtan2(-0.0, -0.0), -kPi));
    CHECK(same(stableAtan2(0.0, -1.0), kPi));
    CHECK(same(stableAtan2(1.0, 0.0), 0.5 * kPi));
    CHECK(same(stableAtan2(-1.0, -0.0), -0.5 * kPi));
    CHECK(same(stableAtan2(1.0, kInf), 0.0));
    CHECK(same(stableAtan2(1.0, -kInf), kPi));
    CHECK(same(stableAtan2(kInf, 1.0), 0.5 * kPi));
    CHECK(same(stableAtan2(kInf, kInf), 0.25 * kPi));
    CHECK(same(stableAtan2(-kInf, -kInf), -0.75 * kPi));
    CHECK(std::isnan(stableAtan2(kNan, 1.0)) && std::isnan(stableAtan2(1.0, kNan)));
    CHECK(same(stableAtan2(sub, 1.0), sub));
    // exp
    CHECK(same(stableExp(0.0), 1.0) && same(stableExp(-0.0), 1.0));
    CHECK(same(stableExp(kInf), kInf) && same(stableExp(-kInf), 0.0) && std::isnan(stableExp(kNan)));
    CHECK(same(stableExp(1000.0), kInf) && same(stableExp(-1000.0), 0.0));
    CHECK(same(stableExp(sub), 1.0));
    CHECK(stableExp(-740.0) > 0.0 && stableExp(-740.0) < 1e-320); // a subnormal result
    // log
    CHECK(same(stableLog(1.0), 0.0));
    CHECK(same(stableLog(0.0), -kInf) && same(stableLog(-0.0), -kInf));
    CHECK(std::isnan(stableLog(-1.0)) && std::isnan(stableLog(-kInf)) && std::isnan(stableLog(kNan)));
    CHECK(same(stableLog(kInf), kInf));
    CHECK(std::abs(stableLog(sub) + 744.44007192138126) < 1e-12);
    CHECK(std::abs(stableLog(tiny) + 713.8013788281542) < 1e-12);
    // pow
    CHECK(same(stablePow(0.0, 2.0), 0.0) && same(stablePow(0.0, -1.0), kInf) && same(stablePow(0.0, 0.0), 1.0));
    CHECK(same(stablePow(5.0, 0.0), 1.0) && same(stablePow(-5.0, 0.0), 1.0));
    CHECK(std::isnan(stablePow(-2.0, 2.0)) && std::isnan(stablePow(-2.0, 0.5))); // negative bases are not supported
    CHECK(std::abs(stablePow(2.0, 10.0) - 1024.0) < 1e-12);
    CHECK(std::abs(stablePow(2.5, 3.0) - 15.625) < 1e-13);
    CHECK(std::abs(stablePow(9.0, 0.5) - 3.0) < 1e-15);
    // acos
    CHECK(same(stableAcos(1.0), 0.0));
    CHECK(same(stableAcos(-1.0), kPi));
    CHECK(std::abs(stableAcos(0.0) - 0.5 * kPi) < 1e-15);
    CHECK(std::isnan(stableAcos(1.0000001)) && std::isnan(stableAcos(-2.0)) && std::isnan(stableAcos(kNan)));
    // sin / cos
    CHECK(same(stableSin(0.0), 0.0) && same(stableCos(0.0), 1.0));
    CHECK(std::abs(stableSin(0.5 * kPi) - 1.0) < 1e-15 && std::abs(stableCos(kPi) + 1.0) < 1e-15);
    // float overloads round the double result
    CHECK(stableAtan2(1.0f, 1.0f) == float(0.25 * kPi));
    CHECK(stableExp(1.0f) == float(stableExp(1.0)));
}
