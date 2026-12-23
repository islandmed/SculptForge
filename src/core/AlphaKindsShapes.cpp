// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Basic stamps (falloffs, polygons, rings, bars) and symbols. u, v run -1..1 (v up); each is 0 at the image's edges.
#include "core/AlphaKinds.h"

#include "core/AlphaKit.h"

#include <algorithm>
#include <array>

namespace sf::alphakinds {

using namespace alphakit;

namespace {

// p0 profile: 0 smooth, 1 straight, 2 bell (Gaussian), 3 dome, 4 point, 5 cup (a raised rim); p1 flat centre 0..0.95.
float falloffH(float x, float y, const float* p, uint32_t) {
    const float u = 2 * x - 1, v = 1 - 2 * y, d = std::hypot(u, v) / 0.98f;
    if (d >= 1.0f) return 0.0f;
    const float t = sat((d - p[1]) / (1.0f - p[1]));
    switch (int(p[0])) {
    case 1: return 1.0f - t;
    case 2: return (std::exp(-4.5f * t * t) - std::exp(-4.5f)) / (1.0f - std::exp(-4.5f));
    case 3: return std::sqrt(1.0f - t * t);
    case 4: return std::pow(1.0f - t, 2.4f);
    case 5: return (1.0f - step01(0.75f, 1.0f, t)) * mix(0.25f, 1.0f, std::pow(t, 3.0f));
    default: return 1.0f - t * t * (3.0f - 2.0f * t);
    }
}

// p0 sides (3..8), p1 edge softness, p2 star depth (0 = polygon), p3 corner rounding, p4 turn in degrees, p5 dome.
float polygonH(float x, float y, const float* p, uint32_t) {
    float u = 2 * x - 1, v = 1 - 2 * y;
    rotate(u, v, p[4] * kPi / 180.0f);
    const int sides = std::max(3, int(p[0]));
    const float round = p[3], r = 0.9f - round;
    const float d = (p[2] > 0.0f ? sdStar(u, v, sides, r, 1.0f - p[2]) : sdNgon(u, v, sides, r)) - round;
    const float body = fill(d, std::max(p[1], 0.012f));
    if (p[5] <= 0.0f) return body;
    const float height = std::sqrt(sat(1.0f - std::hypot(u, v)));
    return body * mix(1.0f, height, p[5]);
}

// p0 rings, p1 line width (share of the spacing), p2 softness, p3 outer radius, p4 fade toward the centre.
float ringsH(float x, float y, const float* p, uint32_t) {
    const float u = 2 * x - 1, v = 1 - 2 * y, d = std::hypot(u, v);
    const int n = std::max(1, int(p[0]));
    const float spacing = p[3] / float(n), half = spacing * p[1] * 0.5f;
    float out = 0.0f;
    for (int k = 1; k <= n; ++k) {
        const float r = spacing * float(k) - spacing * 0.5f;
        const float e = std::abs(d - r) / std::max(half, 1e-4f);
        const float h = e < 1.0f ? mix(1.0f, std::sqrt(1.0f - e * e), p[2]) : 0.0f;
        const float level = mix(1.0f, float(k) / float(n), p[4]);
        out = std::max(out, h * level * fill(std::abs(d - r) - half, 0.015f));
    }
    return out;
}

// p0 half length, p1 half thickness, p2 softness, p3 turn in degrees, p4 arms (1 bar, 2 cross, 3 star of bars), p5 taper.
float barsH(float x, float y, const float* p, uint32_t) {
    const float u0 = 2 * x - 1, v0 = 1 - 2 * y;
    const int arms = std::max(1, int(p[4]));
    float out = 0.0f;
    for (int a = 0; a < arms; ++a) {
        float u = u0, v = v0;
        rotate(u, v, (p[3] + 180.0f * float(a) / float(arms)) * kPi / 180.0f);
        const float along = sat(std::abs(u) / p[0]);
        const float th = p[1] * (1.0f - p[5] * along);
        const float d = sdSegment(u, v, -p[0], 0.0f, p[0], 0.0f) - th;
        const float body = fill(d, std::max(p[2] * p[1] * 2.0f, 0.012f));
        out = std::max(out, body * mix(1.0f, dome(std::abs(v), th + 0.02f), p[2]));
    }
    return out;
}

// p0 how far the second circle is off, p1 its radius, p2 softness.
float crescentH(float x, float y, const float* p, uint32_t) {
    const float u = 2 * x - 1, v = 1 - 2 * y;
    const float d = std::max(std::hypot(u, v) - 0.9f, p[1] - std::hypot(u - p[0], v - p[0] * 0.35f));
    return fill(d, p[2]);
}

// ---------------------------------------------------------------------------
// Symbols: p0 which, p1 softness, p2 dome. Signed distances, drawn here (our own shapes).
// ---------------------------------------------------------------------------
// A closed polygon's signed distance.
template <int N>
float sdPoly(float u, float v, const float (&pt)[N][2]) {
    float d = 1e9f;
    bool inside = false;
    for (int i = 0, j = N - 1; i < N; j = i++) {
        d = std::min(d, sdSegment(u, v, pt[j][0], pt[j][1], pt[i][0], pt[i][1]));
        if ((pt[i][1] > v) != (pt[j][1] > v) && u < (pt[j][0] - pt[i][0]) * (v - pt[i][1]) / (pt[j][1] - pt[i][1]) + pt[i][0]) inside = !inside;
    }
    return inside ? -d : d;
}
// Two round lobes and the straight sides that run from them to the tip.
float sdHeart(float u, float v) {
    u = std::abs(u);
    static const float kSide[4][2] = {{-0.02f, -0.8f}, {0.674f, -0.038f}, {0.36f, 0.24f}, {-0.02f, 0.24f}};
    return std::min(std::hypot(u - 0.36f, v - 0.24f) - 0.42f, sdPoly(u, v, kSide));
}
// A closed smooth outline through control points (Catmull-Rom), as a fine polygon.
template <int N>
std::array<std::array<float, 2>, N * 8> smoothOutline(const float (&c)[N][2]) {
    std::array<std::array<float, 2>, N * 8> out{};
    for (int i = 0; i < N; ++i)
        for (int k = 0; k < 8; ++k) {
            const float t = float(k) / 8.0f;
            for (int a = 0; a < 2; ++a) {
                const float p0 = c[(i + N - 1) % N][a], p1 = c[i][a], p2 = c[(i + 1) % N][a], p3 = c[(i + 2) % N][a];
                out[size_t(i * 8 + k)][size_t(a)] = 0.5f * (2.0f * p1 + (p2 - p0) * t + (2.0f * p0 - 5.0f * p1 + 4.0f * p2 - p3) * t * t +
                                                          (3.0f * p1 - p0 - 3.0f * p2 + p3) * t * t * t);
            }
        }
    return out;
}
template <size_t N>
float sdOutline(float u, float v, const std::array<std::array<float, 2>, N>& pt) {
    float d = 1e9f;
    bool inside = false;
    for (size_t i = 0, j = N - 1; i < N; j = i++) {
        d = std::min(d, sdSegment(u, v, pt[j][0], pt[j][1], pt[i][0], pt[i][1]));
        if ((pt[i][1] > v) != (pt[j][1] > v) && u < (pt[j][0] - pt[i][0]) * (v - pt[i][1]) / (pt[j][1] - pt[i][1]) + pt[i][0]) inside = !inside;
    }
    return inside ? -d : d;
}
// Three tongues over a round base, with a smaller flame cut out of its heart.
float sdFlame(float u, float v) {
    static const float kOuter[11][2] = {{0.08f, 0.92f},   {0.18f, 0.48f},   {0.52f, 0.12f},  {0.58f, 0.52f},
                                        {0.68f, -0.32f},  {0.3f, -0.84f},   {-0.3f, -0.84f}, {-0.66f, -0.36f},
                                        {-0.5f, 0.34f},   {-0.28f, 0.0f},   {-0.2f, 0.46f}};
    static const float kInner[6][2] = {{0.06f, 0.14f}, {0.24f, -0.3f}, {0.16f, -0.6f}, {-0.12f, -0.62f}, {-0.24f, -0.36f}, {-0.06f, -0.16f}};
    static const auto outer = smoothOutline(kOuter);
    static const auto inner = smoothOutline(kInner);
    return std::max(sdOutline(u, v, outer), -sdOutline(u, v, inner));
}
float sdSymbol(int which, float u, float v) {
    const float r = std::hypot(u, v), a = std::atan2(u, v);
    switch (which) {
    case 0: return sdHeart(u, v);
    case 2: { // sun
        const float rays = std::max(sdStar(u, v, 12, 0.92f, 0.62f), 0.5f - r);
        return std::min(r - 0.4f, rays);
    }
    case 3: { // lightning
        static const float kBolt[7][2] = {{0.12f, 0.92f}, {-0.46f, -0.08f}, {-0.05f, -0.08f}, {-0.2f, -0.92f},
                                          {0.48f, 0.2f},  {0.08f, 0.2f},    {0.46f, 0.92f}};
        return sdPoly(u, v, kBolt);
    }
    case 4: { // drop
        const float low = std::hypot(u, v + 0.3f) - 0.52f;
        const float tip = std::max(std::abs(u) * 0.866f + (v + 0.3f) * 0.5f - 0.52f, -0.04f - v);
        return std::min(low, std::max(tip, std::abs(u) - 0.52f));
    }
    case 5: return sdFlame(u, v);
    case 6: { // paw
        float d = std::hypot(u * 0.9f, (v + 0.32f) * 1.1f) - 0.42f;
        const float toes[4][2] = {{-0.6f, 0.18f}, {-0.24f, 0.55f}, {0.24f, 0.55f}, {0.6f, 0.18f}};
        for (const auto& t : toes) d = std::min(d, std::hypot((u - t[0]) * 1.2f, v - t[1]) - 0.2f);
        return d;
    }
    case 7: { // gear
        const float tooth = step01(-0.25f, 0.25f, std::cos(a * 10.0f));
        const float body = r - mix(0.66f, 0.88f, tooth);
        return std::max(body, 0.26f - r);
    }
    case 8: { // snowflake
        const float seg = kTau / 6.0f;
        const float b = std::abs(std::fmod(a + kTau + seg * 0.5f, seg) - seg * 0.5f);
        const float px = r * std::cos(b), py = r * std::sin(b);
        float d = sdSegment(px, py, 0, 0, 0.86f, 0) - 0.055f;
        d = std::min(d, sdSegment(px, py, 0.34f, 0, 0.54f, 0.2f) - 0.045f);
        d = std::min(d, sdSegment(px, py, 0.6f, 0, 0.76f, 0.16f) - 0.04f);
        return d;
    }
    case 9: { // arrow
        const float shaft = sdBox(u, v + 0.3f, 0.14f, 0.55f);
        const float head = std::max(std::abs(u) * 0.8f + v * 0.6f - 0.53f, 0.2f - v);
        return std::min(shaft, head);
    }
    case 10: { // chevron
        float d = 1e9f;
        for (int k = 0; k < 2; ++k) {
            const float y0 = 0.38f - 0.55f * float(k);
            d = std::min(d, sdSegment(std::abs(u), v, 0.0f, y0 + 0.28f, 0.66f, y0 - 0.18f) - 0.11f);
        }
        return d;
    }
    case 11: { // shield
        const float top = sdBox(u, v - 0.45f, 0.66f, 0.36f, 0.06f);
        const float low = std::max(std::hypot(std::abs(u) + 0.354f, v - 0.12f) - 1.014f, v - 0.14f);
        return std::min(top, low);
    }
    case 12: { // crown
        float d = sdBox(u, v + 0.45f, 0.7f, 0.16f);
        for (int k = -1; k <= 1; ++k) {
            const float cx = 0.55f * float(k);
            const float spike = std::max(std::abs(u - cx) * 0.95f + (v - 0.5f) * 0.31f, -0.45f - v);
            d = std::min(d, std::max(spike, std::abs(u) - 0.7f));
            d = std::min(d, std::hypot(u - cx, v - 0.58f) - 0.11f);
        }
        return d;
    }
    case 13: { // anchor
        float d = sdSegment(u, v, 0, -0.7f, 0, 0.45f) - 0.09f;
        d = std::min(d, std::abs(std::hypot(u, v - 0.62f) - 0.17f) - 0.07f);
        d = std::min(d, sdSegment(u, v, -0.34f, 0.3f, 0.34f, 0.3f) - 0.075f);
        d = std::min(d, std::max(std::abs(std::hypot(u, v + 0.08f) - 0.64f) - 0.09f, v + 0.24f));
        d = std::min(d, sdNgon(std::abs(u) - 0.6f, v + 0.2f, 3, 0.2f));
        return d;
    }
    case 14: { // compass rose
        const float big = sdStar(u, v, 4, 0.94f, 0.22f);
        float a2 = u, b2 = v;
        rotate(a2, b2, kPi / 4.0f);
        return std::min(std::min(big, sdStar(a2, b2, 4, 0.55f, 0.3f)), std::abs(r - 0.62f) - 0.025f);
    }
    case 15: { // spiral
        const float turns = (r / 0.86f) * 2.6f - (a / kTau);
        const float e = std::abs(turns - std::floor(turns + 0.5f)) * 0.86f / 2.6f;
        return std::max(e - 0.065f, r - 0.86f);
    }
    case 16: { // eye
        const float lid = std::max(std::hypot(u, v + 0.62f) - 1.08f, std::hypot(u, v - 0.62f) - 1.08f);
        const float ring = std::abs(lid) - 0.055f;
        const float iris = std::max(std::hypot(u, v) - 0.34f, 0.13f - std::hypot(u, v));
        return std::min(ring, std::min(iris, std::hypot(u, v) - 0.08f));
    }
    case 18: { // claw scratches
        float d = 1e9f;
        for (int k = -1; k <= 1; ++k) {
            const float off = 0.42f * float(k);
            const float cx = off + 0.22f * v * v - 0.1f;
            const float taper = sat(1.0f - std::pow(std::abs(v + 0.06f * float(k)) / 0.85f, 2.0f));
            d = std::min(d, std::max(std::abs(u - cx - 0.12f * v) - 0.09f * taper, std::abs(v) - 0.86f));
        }
        return d;
    }
    case 19: { // bite
        float d = 1e9f;
        for (int k = 0; k < 14; ++k) {
            const float t = kTau * (float(k) + 0.5f) / 14.0f;
            const float cx = 0.66f * std::cos(t), cy = 0.6f * std::sin(t);
            d = std::min(d, std::hypot((u - cx) * 1.1f, v - cy) - (k % 7 == 2 || k % 7 == 4 ? 0.15f : 0.1f));
        }
        return d;
    }
    case 20: { // leaf
        const float lid = std::max(std::hypot(u + 0.62f, v) - 1.06f, std::hypot(u - 0.62f, v) - 1.06f);
        const float vein = sdSegment(u, v, 0, -0.95f, 0, 0.6f) - 0.025f;
        return std::max(lid, -vein);
    }
    case 21: { // skull, a plain icon
        float d = std::min(std::hypot(u, v - 0.18f) - 0.66f, sdBox(u, v + 0.45f, 0.34f, 0.3f, 0.1f));
        d = std::max(d, -(std::hypot((std::abs(u) - 0.27f), (v - 0.08f) * 1.15f) - 0.18f));
        d = std::max(d, -sdNgon(u, v + 0.2f, 3, 0.13f));
        const float slot = std::max(std::min(std::abs(u), std::abs(std::abs(u) - 0.13f)) - 0.022f, v + 0.52f); // teeth
        d = std::max(d, -slot);
        return d;
    }
    case 22: { // four-leaf flower
        const float petal = std::min(std::hypot(std::abs(u) - 0.42f, v) - 0.4f, std::hypot(u, std::abs(v) - 0.42f) - 0.4f);
        return std::max(petal, 0.13f - r);
    }
    case 23: return std::min(std::abs(r - 0.72f) - 0.09f, std::min(std::hypot(std::abs(u) - 0.25f, v - 0.2f) - 0.09f, std::max(std::abs(std::hypot(u, v) - 0.4f) - 0.06f, v + 0.12f))); // smile
    default: return r - 0.8f;
    }
}

// A punched hole: a jagged bore, a ring of chips flaked off around it and cracks that fork and taper away.
// p0 hole size, p1 cracks, p2 branching.
float impactH(float x, float y, const float* p, uint32_t seed) {
    const float u = 2 * x - 1, v = 1 - 2 * y, r = std::hypot(u, v);
    const float turn = fract(std::atan2(v, u) / kTau + 1.0f);
    // A straight-edged outline with a radius picked at each of n corners: its radius in this direction.
    const auto jagged = [&](int n, uint32_t salt, float lo, float hi, int& side) {
        side = int(turn * float(n)) % n;
        const float a0 = kTau * float(side) / float(n), a1 = kTau * float(side + 1) / float(n);
        const float r0 = mix(lo, hi, rnd(side, 0, salt)), r1 = mix(lo, hi, rnd((side + 1) % n, 0, salt));
        const float x0 = r0 * std::cos(a0), y0 = r0 * std::sin(a0), ex = r1 * std::cos(a1) - x0, ey = r1 * std::sin(a1) - y0;
        const float cx = std::cos(turn * kTau), cy = std::sin(turn * kTau), den = cx * ey - cy * ex;
        return std::abs(den) > 1e-6f ? (x0 * ey - y0 * ex) / den : r0;
    };
    int bore = 0, chip = 0;
    const float inner = jagged(17, seed + 1u, p[0] * 0.7f, p[0] * 1.15f, bore);
    const float outer = jagged(11, seed + 2u, p[0] * 1.55f, p[0] * 2.4f, chip);
    float best = fill(r - inner, 0.012f);
    if (r > inner && r < outer) {
        // Each chip is a tilted facet, deeper toward the bore.
        const float t = (r - inner) / std::max(outer - inner, 1e-3f);
        const float facet = mix(0.86f, 0.46f, t) + 0.36f * (rnd(chip, 1, seed + 3u) - 0.5f) + 0.3f * (turn * 11.0f - float(chip) - 0.5f);
        best = std::max(best, sat(facet) * step01(1.0f, 0.93f, t));
    }
    const int cracks = std::max(3, int(p[1]));
    constexpr int kSteps = 8;
    using Line = std::array<StrokePoint, kSteps>;
    const float from = p[0] * 0.85f;
    const auto cut = [&](const Line& line) {
        float w;
        const float q = alongStroke(u, v, line.data(), line.size(), w);
        if (q < 1.6f) best = std::max(best, sat((1.6f - q) / 1.2f) * step01(0.0f, 0.012f, w));
    };
    const auto walk = [&](StrokePoint at, float heading, float length, int id) {
        Line line;
        const float width = at.w;
        for (int i = 0; i < kSteps; ++i) {
            line[size_t(i)] = at;
            const float a = heading + 1.1f * (rnd(id, i, seed + 4u) - 0.5f);
            at.x += std::cos(a) * length / float(kSteps - 1);
            at.y += std::sin(a) * length / float(kSteps - 1);
            at.w = width * (1.0f - float(i + 1) / float(kSteps - 1));
        }
        return line;
    };
    for (int k = 0; k < cracks; ++k) {
        const float a = kTau * (float(k) + 0.7f * rnd(k, 0, seed + 5u)) / float(cracks);
        const float length = mix(0.48f, 0.96f - from, rnd(k, 1, seed + 5u));
        const Line trunk = walk({from * std::cos(a), from * std::sin(a), 0.04f}, a, length, k);
        cut(trunk);
        if (p[2] <= 0.0f) continue;
        for (int b = 0; b < 2; ++b) {
            const StrokePoint root = trunk[size_t(2 + b * 2)];
            const float side = (b == 0) == (rnd(k, 2, seed + 5u) < 0.5f) ? 1.0f : -1.0f;
            const float reach = p[2] * length * mix(0.22f, 0.42f, rnd(k, 3 + b, seed + 5u));
            cut(walk({root.x, root.y, root.w * 0.75f}, a + side * mix(0.6f, 1.0f, rnd(k, 5 + b, seed + 5u)), reach, 100 + k * 2 + b));
        }
    }
    return sat(best) * step01(0.98f, 0.92f, r);
}

float symbolH(float x, float y, const float* p, uint32_t) {
    const float u = (2 * x - 1) / 0.96f, v = (1 - 2 * y) / 0.96f;
    const float d = sdSymbol(int(p[0]), u, v);
    const float body = fill(d, std::max(p[1], 0.014f));
    if (p[2] <= 0.0f) return body;
    return body * mix(1.0f, std::sqrt(sat(-d / 0.2f + 0.12f)), p[2]);
}

// ---------------------------------------------------------------------------
// Glyphs: digits and letters from our own stroke shapes on a 4 x 6 grid. p0 which (0..35), p1 weight, p2 roundness.
// Each string is polylines of "xy" pairs (x 0..4, y 0..6 up), separated by spaces.
// ---------------------------------------------------------------------------
const char* const kGlyphs[36] = {
    "01 05 16 36 45 41 30 10 01", "15 26 20 10 30",             "05 16 36 45 44 00 40", "06 46 23 33 42 41 30 10 01",
    "36 02 42|36 30",                "46 06 03 33 42 41 30 00",    "46 16 05 01 10 30 41 42 33 03", "06 46 10",
    "13 04 05 16 36 45 44 33 13 02 01 10 30 41 42 33",           "43 13 04 05 16 36 45 41 30 10",
    "00 04 26 44 40|02 42",       "00 06 36 45 44 33 03|33 42 41 30 00", "45 36 16 05 01 10 30 41", "00 06 26 44 42 20 00",
    "46 06 00 40|03 33",          "46 06 00|03 33",             "45 36 16 05 01 10 30 41 43 23",     "00 06|40 46|03 43",
    "16 36|26 20|10 30",          "46 41 30 10 01",             "00 06|46 02|13 40",   "06 00 40",
    "00 06 23 46 40",             "00 06 40 46",                "10 01 05 16 36 45 41 30 10",        "00 06 36 45 44 33 03",
    "10 01 05 16 36 45 41 30 10|22 40", "00 06 36 45 44 33 03|23 40", "45 36 16 05 04 13 33 42 41 30 10 01", "06 46|26 20",
    "06 01 10 30 41 46",          "06 20 46",                   "06 10 23 30 46",      "00 46|06 40",
    "06 23 46|23 20",             "06 46 00 40",
};

float glyphH(float x, float y, const float* p, uint32_t) {
    const float u = 2 * x - 1, v = 1 - 2 * y;
    const char* s = kGlyphs[std::clamp(int(p[0]), 0, 35)];
    float d = 1e9f;
    bool down = false;
    float lx = 0, ly = 0;
    for (const char* c = s; *c;) {
        if (*c == ' ') {
            ++c;
            continue;
        }
        if (*c == '|') {
            down = false;
            ++c;
            continue;
        }
        const float gx = (float(c[0] - '0') - 2.0f) * 0.25f, gy = (float(c[1] - '0') - 3.0f) * 0.23f;
        c += 2;
        if (down) d = std::min(d, sdSegment(u, v, lx, ly, gx, gy));
        down = true;
        lx = gx;
        ly = gy;
    }
    const float w = p[1];
    return fill(d - w, 0.02f) * mix(1.0f, dome(d, w * 1.02f), p[2]);
}

} // namespace

const AlphaKind falloff{"falloff", falloffH, {{"Profile", 0, 5}, {"Flat centre", 0, 0.95f}}, false};
const AlphaKind polygon{"polygon", polygonH,
                        {{"Sides", 3, 8}, {"Softness", 0, 0.6f}, {"Star depth", 0, 0.75f}, {"Corner round", 0, 0.4f}, {"Turn", -180, 180}, {"Dome", 0, 1}},
                        false};
const AlphaKind rings{"rings", ringsH, {{"Rings", 1, 10}, {"Line width", 0.1f, 1}, {"Roundness", 0, 1}, {"Radius", 0.3f, 1}, {"Fade inward", 0, 1}}, false};
const AlphaKind bars{"bars", barsH, {{"Length", 0.2f, 0.9f}, {"Thickness", 0.02f, 0.5f}, {"Softness", 0, 1}, {"Turn", -180, 180}, {"Arms", 1, 6}, {"Taper", 0, 1}}, false};
const AlphaKind crescent{"crescent", crescentH, {{"Offset", 0, 1.2f}, {"Cut radius", 0.3f, 1.2f}, {"Softness", 0.012f, 0.4f}}, false};
const AlphaKind symbol{"symbol", symbolH, {{"Shape", 0, 23}, {"Softness", 0, 0.4f}, {"Dome", 0, 1}}, false};
const AlphaKind impact{"impact", impactH, {{"Hole size", 0.1f, 0.35f}, {"Cracks", 3, 12}, {"Branching", 0, 1}}, false};
const AlphaKind glyph{"glyph", glyphH, {{"Character", 0, 35}, {"Weight", 0.04f, 0.2f}, {"Roundness", 0, 1}}, false};

} // namespace sf::alphakinds
