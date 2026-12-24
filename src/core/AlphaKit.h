// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The drawing kit of the alpha catalogue (core/AlphaCatalog.h): periodic noise, cells and scattering over the unit
// square (so a pattern repeats with no seam) and soft shapes. Everything is a pure function of its arguments: the
// same alpha comes out on every run, machine and thread count.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace sf::alphakit {

constexpr float kPi = 3.14159265f;
constexpr float kTau = 6.2831853f;

inline float sat(float t) { return std::clamp(t, 0.0f, 1.0f); }
inline float mix(float a, float b, float t) { return a + (b - a) * t; }
inline float fract(float t) { return t - std::floor(t); }
// Smooth 0 -> 1 as t goes from a to b (a > b runs it the other way).
inline float step01(float a, float b, float t) {
    const float s = sat((t - a) / (b - a == 0.0f ? 1e-6f : b - a));
    return s * s * (3.0f - 2.0f * s);
}
// 1 inside a shape (signed distance d < 0), fading over `soft` around its edge.
inline float fill(float d, float soft) { return step01(soft * 0.5f, -soft * 0.5f, d); }
// A round cross-section: 1 at d = 0, 0 at d >= r.
inline float dome(float d, float r) {
    const float t = d / std::max(r, 1e-6f);
    return t < 1.0f ? std::sqrt(1.0f - t * t) : 0.0f;
}

inline int wrapi(int i, int n) {
    const int m = i % n;
    return m < 0 ? m + n : m;
}
// The shortest way from b to a around the unit circle (-0.5 .. 0.5).
inline float wrapd(float a, float b) {
    const float d = a - b;
    return d - std::floor(d + 0.5f);
}

inline uint32_t hash(int x, int y, uint32_t seed) {
    uint32_t h = uint32_t(x) * 0x8da6b343u ^ uint32_t(y) * 0xd8163841u ^ seed * 0xcb1ab31fu;
    h ^= h >> 13;
    h *= 0x5bd1e995u;
    h ^= h >> 15;
    return h;
}
inline float rnd(int x, int y, uint32_t seed) { return float(hash(x, y, seed) >> 8) / 16777215.0f; }

// Gradient noise (about -1..1) on a lattice that repeats every px x py cells; x, y in lattice units.
inline float gnoise(float x, float y, int px, int py, uint32_t seed) {
    static const float kGrad[8][2] = {{1, 0},          {-1, 0},          {0, 1},          {0, -1},
                                      {0.7071f, 0.7071f}, {-0.7071f, 0.7071f}, {0.7071f, -0.7071f}, {-0.7071f, -0.7071f}};
    const float fx = std::floor(x), fy = std::floor(y);
    const int ix = int(fx), iy = int(fy);
    const float tx = x - fx, ty = y - fy;
    auto dot = [&](int dx, int dy) {
        const float* g = kGrad[hash(wrapi(ix + dx, px), wrapi(iy + dy, py), seed) & 7u];
        return g[0] * (tx - float(dx)) + g[1] * (ty - float(dy));
    };
    auto fade = [](float t) { return t * t * t * (t * (t * 6.0f - 15.0f) + 10.0f); };
    const float u = fade(tx), v = fade(ty);
    return 1.4f * mix(mix(dot(0, 0), dot(1, 0), u), mix(dot(0, 1), dot(1, 1), u), v);
}

// One octave over the unit square: fx x fy whole cells.
inline float noise(float x, float y, int fx, int fy, uint32_t seed) {
    return gnoise(x * float(fx), y * float(fy), fx, fy, seed);
}
inline float noise(float x, float y, int f, uint32_t seed) { return noise(x, y, f, f, seed); }

// Octaves of periodic noise, about -1..1.
inline float fbm(float x, float y, int fx, int fy, int octaves, uint32_t seed, float gain = 0.5f) {
    float sum = 0.0f, amp = 1.0f, norm = 0.0f;
    for (int o = 0; o < octaves; ++o) {
        sum += noise(x + 0.137f * float(o), y + 0.291f * float(o), fx, fy, seed + uint32_t(o) * 101u) * amp;
        norm += amp;
        amp *= gain;
        fx *= 2;
        fy *= 2;
    }
    return sum / std::max(norm, 1e-6f);
}
inline float fbm(float x, float y, int f, int octaves, uint32_t seed) { return fbm(x, y, f, f, octaves, seed); }

// Octaves of sharp crests (0..1): 1 on the noise's zero lines.
inline float ridged(float x, float y, int fx, int fy, int octaves, uint32_t seed, float gain = 0.5f) {
    float sum = 0.0f, amp = 1.0f, norm = 0.0f;
    for (int o = 0; o < octaves; ++o) {
        const float n = 1.0f - std::min(std::abs(noise(x + 0.137f * float(o), y + 0.291f * float(o), fx, fy, seed + uint32_t(o) * 101u)) * 1.6f, 1.0f);
        sum += n * n * amp;
        norm += amp;
        amp *= gain;
        fx *= 2;
        fy *= 2;
    }
    return sum / std::max(norm, 1e-6f);
}

// Shifts (x, y) by periodic noise, `amount` in units of the square.
inline void warp(float& x, float& y, int f, float amount, uint32_t seed, int octaves = 2) {
    const float dx = fbm(x, y, f, octaves, seed + 7001u), dy = fbm(x, y, f, octaves, seed + 7919u);
    x += dx * amount;
    y += dy * amount;
}

// Worley cells on an nx x ny lattice that repeats. Distances are in cell widths.
struct Cell {
    float f1 = 1e9f;   // to the nearest point
    float edge = 1e9f; // to the nearest border between cells (an even width, unlike f2 - f1)
    float dx = 0, dy = 0; // from the nearest point to here
    uint32_t id = 0;
    float r(int k) const { return float(hash(int(id), k, 0x51u) >> 8) / 16777215.0f; }
};
inline Cell cells(float x, float y, int nx, int ny, float jitter, uint32_t seed) {
    const float sx = x * float(nx), sy = y * float(ny);
    const int ix = int(std::floor(sx)), iy = int(std::floor(sy));
    const float fx = sx - float(ix), fy = sy - float(iy);
    auto point = [&](int gx, int gy, float& ox, float& oy) {
        const uint32_t h = hash(wrapi(gx, nx), wrapi(gy, ny), seed);
        ox = float(gx - ix) + 0.5f + jitter * (float(h & 0xffffu) / 65535.0f - 0.5f) - fx;
        oy = float(gy - iy) + 0.5f + jitter * (float(h >> 16) / 65535.0f - 0.5f) - fy;
    };
    Cell c;
    float bx = 0, by = 0;
    int bgx = 0, bgy = 0;
    for (int dy = -1; dy <= 1; ++dy)
        for (int dx = -1; dx <= 1; ++dx) {
            float ox, oy;
            point(ix + dx, iy + dy, ox, oy);
            const float d = ox * ox + oy * oy;
            if (d < c.f1) c.f1 = d, bx = ox, by = oy, bgx = ix + dx, bgy = iy + dy;
        }
    for (int dy = -2; dy <= 2; ++dy)
        for (int dx = -2; dx <= 2; ++dx) {
            float ox, oy;
            point(bgx + dx, bgy + dy, ox, oy);
            const float ex = ox - bx, ey = oy - by, len = std::sqrt(ex * ex + ey * ey);
            if (len < 1e-5f) continue;
            c.edge = std::min(c.edge, ((bx + ox) * ex + (by + oy) * ey) * 0.5f / len);
        }
    c.f1 = std::sqrt(c.f1);
    c.dx = -bx;
    c.dy = -by;
    c.id = hash(wrapi(bgx, nx), wrapi(bgy, ny), seed + 977u);
    return c;
}

// Shapes scattered one per lattice cell and painted over each other in a random (fixed) order. `shape(dx, dy, r)`
// gets the offset from the shape's centre in cell widths and three random numbers, and returns {height, coverage}.
// `reach`: how far (in cells) a shape may stretch from its cell, 1 or 2.
struct Mark {
    float h = 0.0f, cover = 0.0f;
};
template <class F>
float scatter(float x, float y, int nx, int ny, float jitter, int reach, uint32_t seed, F&& shape, float base = 0.0f) {
    const float sx = x * float(nx), sy = y * float(ny);
    const int ix = int(std::floor(sx)), iy = int(std::floor(sy));
    struct Hit {
        float order, h, cover;
    };
    std::array<Hit, 25> hits;
    int n = 0;
    for (int dy = -reach; dy <= reach; ++dy)
        for (int dx = -reach; dx <= reach; ++dx) {
            const int gx = ix + dx, gy = iy + dy;
            const int wx = wrapi(gx, nx), wy = wrapi(gy, ny);
            const float px = float(gx) + 0.5f + jitter * (rnd(wx, wy, seed) - 0.5f);
            const float py = float(gy) + 0.5f + jitter * (rnd(wx, wy, seed + 1u) - 0.5f);
            const float r[3] = {rnd(wx, wy, seed + 2u), rnd(wx, wy, seed + 3u), rnd(wx, wy, seed + 4u)};
            const Mark m = shape(sx - px, sy - py, r);
            if (m.cover > 0.0f) hits[size_t(n++)] = {rnd(wx, wy, seed + 5u), m.h, std::min(m.cover, 1.0f)};
        }
    std::sort(hits.begin(), hits.begin() + n, [](const Hit& a, const Hit& b) { return a.order < b.order; });
    float out = base;
    for (int i = 0; i < n; ++i) out = mix(out, hits[size_t(i)].h, hits[size_t(i)].cover);
    return out;
}

inline void rotate(float& x, float& y, float angle) {
    const float c = std::cos(angle), s = std::sin(angle), rx = c * x - s * y;
    y = s * x + c * y;
    x = rx;
}

// Signed distances (negative inside).
inline float sdBox(float x, float y, float hx, float hy, float round = 0.0f) {
    const float qx = std::abs(x) - hx + round, qy = std::abs(y) - hy + round;
    return std::hypot(std::max(qx, 0.0f), std::max(qy, 0.0f)) + std::min(std::max(qx, qy), 0.0f) - round;
}
inline float sdSegment(float x, float y, float ax, float ay, float bx, float by) {
    const float vx = bx - ax, vy = by - ay;
    const float t = sat(((x - ax) * vx + (y - ay) * vy) / std::max(vx * vx + vy * vy, 1e-12f));
    return std::hypot(x - ax - vx * t, y - ay - vy * t);
}
// A regular polygon of `sides` around the origin, circumradius r, a corner at the top (y up).
inline float sdNgon(float x, float y, int sides, float r) {
    const float seg = kTau / float(sides);
    float a = std::atan2(x, y); // 0 at the top
    a = std::fmod(a + kTau, seg) - seg * 0.5f;
    const float len = std::hypot(x, y);
    const float qx = len * std::cos(a), qy = std::abs(len * std::sin(a));
    const float half = r * std::sin(seg * 0.5f), apothem = r * std::cos(seg * 0.5f);
    const float d = qx - apothem;
    if (qy <= half) return d;
    return std::hypot(d, qy - half);
}
// A star with `points` tips, outer radius r, inner radius r * inner, one tip up (y up).
inline float sdStar(float x, float y, int points, float r, float inner) {
    const float seg = kTau / float(points);
    float a = std::atan2(x, y);
    a = std::abs(std::fmod(a + kTau + seg * 0.5f, seg) - seg * 0.5f); // 0 at a tip
    const float len = std::hypot(x, y);
    const float px = len * std::cos(a), py = len * std::sin(a);
    const float ix = r * inner * std::cos(seg * 0.5f), iy = r * inner * std::sin(seg * 0.5f);
    const float d = sdSegment(px, py, r, 0.0f, ix, iy);
    const float cross = (ix - r) * (py - 0.0f) - iy * (px - r);
    return cross > 0.0f ? -d : d;
}

// A drawn line whose half width changes along it: the points carry it, so it can taper to nothing.
struct StrokePoint {
    float x, y, w;
};
// How near the point comes to the line, in half widths (< 1 inside), and that half width.
inline float alongStroke(float x, float y, const StrokePoint* pts, size_t n, float& width) {
    float best = 1e9f;
    width = 0.0f;
    for (size_t i = 0; i + 1 < n; ++i) {
        const StrokePoint &a = pts[i], &b = pts[i + 1];
        const float vx = b.x - a.x, vy = b.y - a.y;
        const float t = sat(((x - a.x) * vx + (y - a.y) * vy) / std::max(vx * vx + vy * vy, 1e-12f));
        const float w = mix(a.w, b.w, t);
        const float q = std::hypot(x - a.x - vx * t, y - a.y - vy * t) / std::max(w, 1e-6f);
        if (q < best) best = q, width = w;
    }
    return best;
}

} // namespace sf::alphakit
