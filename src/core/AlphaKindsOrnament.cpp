// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Ornament, and the strips for Roll stroke (core/RollStroke.h): a strip repeats from top to bottom (the stroke runs
// along it) and is 0 at its sides.
#include "core/AlphaKinds.h"

#include "core/AlphaKit.h"

#include <array>

namespace sf::alphakinds {

using namespace alphakit;

namespace {

// Height of the thing on top of two or more strands crossing: the larger z wins where both cover.
struct Over {
    float z = -1e9f, h = 0.0f;
    void put(float depth, float height) {
        if (height > 0.0f && depth > z) z = depth, h = height;
    }
};

// Twisted rope. p0 strands, p1 turns in the tile, p2 half width, p3 fibres, p4 ropes side by side.
float ropeH(float x, float y, const float* p, uint32_t seed) {
    const int strands = std::max(2, int(p[0])), turns = std::max(1, int(p[1])), ropes = std::max(1, int(p[4]));
    const float rx = x * float(ropes), lx = (rx - std::floor(rx) - 0.5f) * 2.0f / std::max(p[2] * 2.0f, 0.1f);
    if (std::abs(lx) >= 1.0f) return 0.0f;
    // The angle round the rope seen at this point; strands wind with y.
    const float a = std::asin(std::clamp(lx, -1.0f, 1.0f));
    const float t = fract((a / kTau + y * float(turns) / float(strands)) * float(strands));
    const float strand = dome(std::abs(t - 0.5f), 0.5f); // 0 in the grooves between strands
    const float fibre = p[3] * 0.1f * noise(fract(a / kTau * float(strands) + y * float(turns)), y, 14, 2, seed);
    const float body = std::sqrt(sat(1.0f - lx * lx)); // round, down to 0 at both sides
    return sat(body * (0.3f + 0.7f * strand) + fibre * body);
}

// Interlocking links, one flat and one on edge. p0 links per tile, p1 half width, p2 thickness.
float chainH(float x, float y, const float* p, uint32_t) {
    const int n = std::max(1, int(p[0]));
    const float period = 1.0f / float(n);
    const float u = x - 0.5f;
    Over o;
    const float th = p[2] * period;
    for (int k = -1; k <= 1; ++k) {
        const float base = (std::floor(y / period) + float(k)) * period;
        // The flat link: a stadium ring.
        const float cy = base + 0.25f * period;
        const float radius = std::min(p[1], period * 0.3f), hl = std::max(period * 0.38f - radius, 0.0f);
        const float d = std::abs(sdSegment(u, y - cy, 0.0f, -hl, 0.0f, hl) - radius);
        o.put(0.0f, dome(d, th) * 0.85f);
        // The link seen on edge: a bar through the ends of its two neighbours.
        const float cy2 = base + 0.75f * period;
        const float d2 = sdSegment(u, y - cy2, 0.0f, -period * 0.34f, 0.0f, period * 0.34f);
        const float h2 = dome(d2, th * 1.1f);
        o.put(h2 > 0.45f ? 1.0f : -0.5f, h2);
    }
    return o.h;
}

// Plaits: tapered locks leaning in from each side by turns, each lying over the one before. p0 crossings in the tile,
// p1 strands (3 or more: that many less one columns of locks), p2 width, p3 fibres.
float braidH(float x, float y, const float* p, uint32_t seed) {
    const int n = std::max(1, int(p[0])) * 2, columns = std::clamp(int(p[1]) - 1, 2, 4);
    const float u = (x - 0.5f) / std::max(p[2], 0.1f); // -1..1 across the plait
    const float step = 1.0f / float(n);
    const float colW = 2.0f / float(columns);
    float out = 0.0f;
    const int base = int(std::floor(y / step));
    for (int k = base - 3; k <= base + 3; ++k) {
        for (int c = 0; c < columns; ++c) {
            if (((wrapi(k, n) + c) & 1) != (c & 1)) continue; // neighbouring columns take turns, half a step apart
            const float lean = (c * 2 < columns) ? 1.0f : -1.0f;
            const float cx = -1.0f + colW * (float(c) + 0.5f);
            const float cy = (float(k) + 0.5f + (c * 2 < columns ? 0.0f : 1.0f)) * step;
            float ex = (u - cx) / colW, ey = (y - cy) / (step * 2.0f);
            rotate(ex, ey, lean * 0.82f);
            const float t = ex / 1.05f; // along the lock
            if (std::abs(t) >= 1.0f) continue;
            const float w = 0.5f * std::sqrt(1.0f - t * t);
            const float s = std::abs(ey) / std::max(w, 1e-4f);
            if (s >= 1.0f) continue;
            const float grain = 1.0f - p[3] * 0.25f * std::pow(0.5f + 0.5f * std::cos(ey * 34.0f + noise(x, y, 4, 4, seed) * 2.0f), 2.0f);
            const float h = (0.3f + 0.7f * std::sqrt(1.0f - s * s)) * (0.75f + 0.25f * t) * grain;
            out = mix(out, h, step01(1.0f, 0.82f, s));
        }
    }
    return sat(out * step01(0.5f, 0.47f, std::abs(x - 0.5f))); // (nothing at a strip's sides, at any Width)
}

// Rows of linked rings. p0 rings across, p1 rows, p2 thickness, p3 ring size.
float chainMailH(float x, float y, const float* p, uint32_t) {
    const int nx = std::max(2, int(p[0])), ny = std::max(2, int(p[1])) & ~1;
    const float sx = x * float(nx), sy = y * float(ny);
    const float ratio = float(nx) / float(ny); // a row's height in ring spacings
    const int row = int(std::floor(sy));
    Over o;
    for (int r = row - 2; r <= row + 2; ++r) {
        const bool odd = wrapi(r, ny) & 1;
        const float shift = odd ? 0.5f : 0.0f;
        const int c0 = int(std::floor(sx - shift));
        for (int c = c0 - 1; c <= c0 + 1; ++c) {
            const float lx = sx - shift - (float(c) + 0.5f), ly = (sy - (float(r) + 0.5f)) * ratio;
            const float d = std::abs(std::hypot(lx, ly * 1.1f) - p[3]);
            const float ring = dome(d, p[2]);
            if (ring <= 0.0f) continue;
            const float tilt = (odd ? -1.0f : 1.0f) * ly * 0.6f; // each row leans the other way
            o.put(tilt + ring * 0.3f, ring * sat(0.72f + 0.28f * tilt * 2.0f));
        }
    }
    return o.h;
}

// Bands woven on the two diagonals, over and under in turn. p0 cells, p1 band width, p2 rounded, p3 double line.
float interlaceH(float x, float y, const float* p, uint32_t) {
    int n = std::max(1, int(p[0]));
    if (p[2] > 0.0f) n += n & 1; // (bowed bands repeat only over an even count)
    const float a = (x + y) * float(n), b = (x - y) * float(n);
    const float fa = a - std::floor(a) - 0.5f, fb = b - std::floor(b) - 0.5f;
    const float wob = p[2] * 0.12f; // (the bands bow as they cross)
    const float da = std::abs(fa - wob * std::sin(kPi * b)), db = std::abs(fb - wob * std::sin(kPi * a));
    const float w = p[1] * 0.5f;
    const bool aOver = wrapi(int(std::floor(a)) + int(std::floor(b)), 2) == 0;
    auto band = [&](float d) {
        if (d >= w) return 0.0f;
        float h = 0.6f + 0.4f * dome(d, w);
        if (p[3] > 0.0f) h -= p[3] * 0.35f * dome(std::abs(d - w * 0.35f), w * 0.18f);
        return h;
    };
    const float ha = band(da), hb = band(db);
    if (ha > 0.0f && hb > 0.0f) return aOver ? ha : hb;
    // Beside a crossing, the lower band dips under the upper one's shadow.
    if (ha > 0.0f) return ha * (!aOver && db < w * 1.45f ? 0.45f : 1.0f);
    if (hb > 0.0f) return hb * (aOver && da < w * 1.45f ? 0.45f : 1.0f);
    return 0.0f;
}

// Waving lines (guilloche). p0 lines, p1 waves in the tile, p2 height, p3 line width.
float waveBandH(float x, float y, const float* p, uint32_t) {
    const int lines = std::max(1, int(p[0])), waves = std::max(1, int(p[1]));
    const float u = x - 0.5f;
    Over o;
    for (int k = 0; k < lines; ++k) {
        const float ph = kTau * (y * float(waves) + float(k) / float(lines));
        const float c = p[2] * std::sin(ph);
        const float slope = p[2] * std::cos(ph) * kTau * float(waves);
        const float d = std::abs(u - c) / std::sqrt(1.0f + slope * slope);
        o.put(std::cos(ph), dome(d, p[3]) * (0.8f + 0.2f * std::cos(ph)));
    }
    const float rail = dome(std::abs(std::abs(u) - p[2] - p[3] * 2.2f), p[3] * 0.9f) * 0.8f;
    return std::max(o.h, rail);
}

// A spiral about (cx, cy) with `turns`, winding `dir`: {distance to the line, how far out 0..1}.
void spiral(float dx, float dy, float radius, float turns, float dir, float& dist, float& out) {
    const float r = std::hypot(dx, dy);
    const float a = std::atan2(dy, dx) * dir;
    const float t = r / radius * turns - a / kTau;
    const float nearest = std::floor(t + 0.5f);
    const float ring = (nearest + a / kTau) / turns; // the line's radius at this angle
    dist = std::abs(r - std::clamp(ring, 0.0f, 1.0f) * radius);
    out = sat(r / radius);
}

// A scroll strip. p0 curls in the tile, p1 turns, p2 line width, p3 tendrils.
float scrollsH(float x, float y, const float* p, uint32_t) {
    const int n = std::max(2, int(p[0]));
    float best = 0.0f;
    const float period = 1.0f / float(n);
    const float u = x - 0.5f;
    for (int k = -1; k <= 1; ++k) {
        const float idx = std::floor(y / period) + float(k);
        const float side = (wrapi(int(idx), 2) == 0) ? 1.0f : -1.0f;
        const float cx = 0.13f * side, cy = (idx + 0.5f) * period;
        const float rad = std::min(period * 0.56f, 0.3f);
        float d, o;
        spiral(u - cx, y - cy, rad, p[1], side, d, o);
        if (std::hypot(u - cx, y - cy) < rad * 1.02f) best = std::max(best, dome(d, p[2] * 0.5f * (0.4f + 0.6f * o)));
        // Stem from curl to curl.
        const float t = (y - cy) / period;
        if (std::abs(t) <= 1.0f) {
            const float sx = 0.14f * side * std::cos(t * kPi);
            best = std::max(best, dome(std::abs(u - sx), p[2] * 0.45f) * 0.85f);
        }
        if (p[3] > 0.0f) {
            float d2, o2;
            spiral(u + cx * 1.5f, y - cy - period * 0.25f, rad * 0.45f, p[1] * 0.7f, -side, d2, o2);
            if (std::hypot(u + cx * 1.5f, y - cy - period * 0.25f) < rad * 0.46f) best = std::max(best, p[3] * 0.8f * dome(d2, p[2] * 0.3f));
        }
    }
    return best;
}

// A rosette stamp. p0 petals, p1 rings of petals, p2 petal width, p3 centre, p4 rim beads, p5 pointed.
// A cubic Bezier as a line, its half width going from w0 to w1 with `swell` more in the middle.
template <size_t N>
std::array<StrokePoint, N> curve(float ax, float ay, float bx, float by, float cx, float cy, float dx, float dy, float w0, float w1, float swell = 0.0f) {
    std::array<StrokePoint, N> out;
    for (size_t i = 0; i < N; ++i) {
        const float t = float(i) / float(N - 1), s = 1.0f - t;
        out[i] = {s * s * s * ax + 3 * s * s * t * bx + 3 * s * t * t * cx + t * t * t * dx,
                  s * s * s * ay + 3 * s * s * t * by + 3 * s * t * t * cy + t * t * t * dy, mix(w0, w1, t) + swell * std::sin(kPi * t)};
    }
    return out;
}

// A clockwise curl about (cx, cy) from radius r0 at angle a0 (from +x, y up) in to r1.
template <size_t N>
std::array<StrokePoint, N> curl(float cx, float cy, float r0, float r1, float a0, float turns, float w0, float w1) {
    std::array<StrokePoint, N> out;
    for (size_t i = 0; i < N; ++i) {
        const float t = float(i) / float(N - 1), a = a0 - t * turns * kTau, r = mix(r0, r1, t);
        out[i] = {cx + r * std::cos(a), cy + r * std::sin(a), mix(w0, w1, t)};
    }
    return out;
}

// A rounded line: the height of its cross-section where (u, v) is on it.
template <size_t N>
float relief(float u, float v, const std::array<StrokePoint, N>& pts) {
    float w;
    const float q = alongStroke(u, v, pts.data(), N, w);
    return q < 1.0f ? std::sqrt(1.0f - q * q) : 0.0f;
}

// An acanthus S-scroll: a swelling stem that curls in at both ends, with leaves off its back. p0 width, p1 turns,
// p2 leaves.
float sScrollH(float x, float y, const float* p, uint32_t) {
    float u = 2 * x - 1, v = 1 - 2 * y;
    const float w = p[0], turns = p[1];
    float best = 0.0f;
    for (int half = 0; half < 2; ++half, u = -u, v = -v) { // the other half is this one turned half round
        const auto stem = curve<16>(0.0f, 0.0f, -0.05f, 0.12f, -0.12f, 0.16f, -0.12f, 0.34f, w * 1.15f, w);
        const auto end = curl<64>(0.25f, 0.34f, 0.37f, 0.07f, kPi, turns, w, w * 0.34f);
        best = std::max({best, relief(u, v, stem), relief(u, v, end), 0.9f * dome(std::hypot(u - end.back().x, v - end.back().y), w * 0.8f)});
        if (p[2] <= 0.0f) continue;
        // Leaves: a fat blade with a groove down its middle, rooted in the stem.
        const std::array<std::array<StrokePoint, 20>, 3> leaves = {
            curve<20>(-0.11f, 0.24f, -0.34f, 0.24f, -0.52f, 0.36f, -0.50f, 0.66f, w * 0.5f, 0.004f, w * 0.75f),
            curve<20>(0.02f, 0.66f, 0.06f, 0.86f, 0.24f, 0.90f, 0.42f, 0.85f, w * 0.4f, 0.004f, w * 0.55f),
            curve<20>(0.58f, 0.46f, 0.82f, 0.44f, 0.88f, 0.24f, 0.78f, 0.04f, w * 0.4f, 0.004f, w * 0.55f)};
        for (const auto& leaf : leaves) {
            float lw;
            const float q = alongStroke(u, v, leaf.data(), leaf.size(), lw);
            if (q < 1.0f) best = std::max(best, p[2] * 0.82f * std::sqrt(1.0f - q * q) * (0.55f + 0.45f * step01(0.0f, 0.3f, q)));
        }
    }
    return sat(best);
}

// Filigree: fine wire in eight mirrored curls around a boss, set with granules. p0 wire, p1 granules.
float filigreeH(float x, float y, const float* p, uint32_t) {
    const float au = std::abs(2 * x - 1), av = std::abs(2 * y - 1);
    const float s = std::max(au, av), t = std::min(au, av); // along an axis, and off it
    const float w = p[0], r = std::hypot(au, av);
    // A heart of two curls on each arm, and a smaller curl filling the way to the corner.
    const auto arm = curve<16>(0.19f, 0.0f, 0.42f, 0.0f, 0.46f, 0.30f, 0.66f, 0.30f, w, w);
    const auto head = curl<48>(0.66f, 0.155f, 0.145f, 0.035f, kPi * 0.5f, 1.6f, w, w * 0.6f);
    const auto tip = curve<12>(0.19f, 0.0f, 0.5f, 0.0f, 0.72f, 0.0f, 0.90f, 0.0f, w * 1.3f, w * 0.3f);
    const auto corner = curve<16>(0.62f, 0.30f, 0.52f, 0.40f, 0.44f, 0.46f, 0.46f, 0.58f, w * 0.8f, w * 0.8f);
    const auto bud = curl<40>(0.555f, 0.58f, 0.095f, 0.025f, kPi, 1.4f, w * 0.8f, w * 0.5f);
    float best = std::max({relief(s, t, arm), relief(s, t, head), relief(s, t, tip), relief(s, t, corner), relief(s, t, bud)});
    best = std::max({best * 0.85f, dome(r, 0.13f), 0.8f * dome(std::abs(r - 0.19f), w)});
    if (p[1] <= 0.0f) return sat(best);
    const auto grain = [&](float gx, float gy, float rad) { return p[1] * dome(std::hypot(s - gx, t - gy), rad); };
    const float d = 0.5f * std::sqrt(2.0f);
    for (float k : {0.34f, 0.43f, 0.51f}) best = std::max(best, grain(k * d, k * d, 0.042f - 0.02f * (k - 0.34f)));
    best = std::max({best, grain(0.66f, 0.155f, 0.05f), grain(0.94f, 0.0f, 0.04f), grain(0.80f, 0.0f, 0.03f), grain(0.555f, 0.58f, 0.038f),
                     grain(0.80f, 0.40f, 0.035f), grain(0.83f, 0.50f, 0.026f)});
    return sat(best);
}

float rosetteH(float x, float y, const float* p, uint32_t) {
    const float u = 2 * x - 1, v = 1 - 2 * y, r = std::hypot(u, v), a = std::atan2(u, v);
    const int petals = std::max(3, int(p[0])), rings = std::max(1, int(p[1]));
    float out = 0.0f;
    for (int k = rings - 1; k >= 0; --k) {
        const float outer = 0.86f - 0.23f * float(k), inner = 0.12f;
        const float seg = kTau / float(petals);
        const float aa = a + (k & 1 ? seg * 0.5f : 0.0f);
        const float local = aa - std::floor(aa / seg + 0.5f) * seg;
        const float t = (r - inner) / (outer - inner);
        if (t <= 0.0f || t >= 1.0f) continue;
        const float prof = mix(std::pow(std::sin(kPi * std::pow(t, 0.9f)), 0.5f), std::sin(kPi * std::pow(t, 1.4f)), p[5]);
        const float half = p[2] * seg * 0.5f * prof * (inner + (outer - inner) * 0.7f) / std::max(r, 0.05f);
        const float side = std::abs(local) / std::max(half, 1e-4f);
        if (side >= 1.0f) continue;
        const float h = 0.3f + 0.15f * float(k) + 0.3f * step01(1.0f, 0.6f, side) + 0.2f * step01(0.0f, 1.0f, t) - 0.18f * step01(0.45f, 0.0f, side);
        out = mix(out, sat(h), step01(1.0f, 0.85f, side));
    }
    out = std::max(out, p[3] * dome(r, 0.2f));
    if (p[4] > 0.0f) {
        const float seg = kTau / float(petals * 3);
        const float local = a - std::floor(a / seg + 0.5f) * seg;
        out = std::max(out, p[4] * dome(std::hypot(r * std::cos(local) - 0.925f, r * std::sin(local)), 0.045f));
    }
    return out;
}

// Borders of beads and bars. p0 per tile, p1 half width, p2 bead and reel (else beads), p3 rails.
float beadsH(float x, float y, const float* p, uint32_t) {
    const int n = std::max(1, int(p[0]));
    const float u = x - 0.5f;
    const float period = 1.0f / float(n);
    const float t = fract(y / period) - 0.5f; // -0.5..0.5 of one period
    const float w = p[1];
    float h = 0.0f;
    if (p[2] > 0.5f) {
        h = dome(std::hypot(u / w, (t + 0.15f) * period / w * 1.25f), 1.0f);
        for (float off : {0.3f, 0.45f}) h = std::max(h, 0.75f * dome(std::hypot(u / (w * 0.85f), wrapd(t, off) * period / (w * 0.16f)), 1.0f));
    } else
        h = dome(std::hypot(u / w, t * period / std::min(w, period * 0.49f)), 1.0f);
    if (p[3] > 0.0f) h = std::max(h, p[3] * dome(std::abs(std::abs(u) - w - 0.08f), 0.035f));
    return h;
}

// Overlapping arcs. p0 across, p1 rows, p2 rings inside each.
float scallopH(float x, float y, const float* p, uint32_t) {
    const int nx = std::max(1, int(p[0])), ny = std::max(2, int(p[1])) & ~1;
    const float sx = x * float(nx), sy = y * float(ny);
    const float ratio = float(nx) / float(ny);
    const int row = int(std::floor(sy));
    const int rings = std::max(1, int(p[2]));
    for (int r = row - 2; r <= row + 2; ++r) { // the upper scallops lie on top
        const float shift = (wrapi(r, ny) & 1) ? 0.5f : 0.0f;
        const float lx = sx - shift - std::floor(sx - shift) - 0.5f, ly = (sy - float(r)) * ratio;
        const float d = std::hypot(lx, ly);
        if (d < 0.56f && ly >= -0.05f) {
            const float t = d / 0.56f;
            return sat(0.4f + 0.45f * std::pow(0.5f + 0.5f * std::cos(t * kTau * float(rings)), 2.0f) + 0.15f * t) * step01(1.0f, 0.96f, t);
        }
    }
    return 0.0f;
}

// A squared key border, drawn as polylines of our own. p0 keys per tile, p1 line width, p2 rails.
float meanderH(float x, float y, const float* p, uint32_t) {
    const int n = std::max(1, int(p[0]));
    const float u = (x - 0.5f) / 0.62f + 0.5f; // the band's width, 0..1
    const float t = fract(y * float(n));
    static const float kPts[9][2] = {{0.1f, 0.0f}, {0.1f, 0.8f}, {0.9f, 0.8f}, {0.9f, 0.25f}, {0.42f, 0.25f},
                                     {0.42f, 0.53f}, {0.65f, 0.53f}, {0.1f, 1.0f}, {0.1f, 0.8f}};
    float d = 1e9f;
    for (int k = -1; k <= 1; ++k) {
        const float ty = t + float(k);
        for (int i = 0; i + 1 < 7; ++i) d = std::min(d, sdSegment(u, ty, kPts[i][0], kPts[i][1], kPts[i + 1][0], kPts[i + 1][1]));
        d = std::min(d, sdSegment(u, ty, 0.1f, 0.8f, 0.1f, 1.0f));
    }
    float h = step01(p[1], p[1] * 0.6f, d);
    if (p[2] > 0.0f) h = std::max(h, step01(p[1], p[1] * 0.6f, std::min(std::abs(u + 0.12f), std::abs(u - 1.12f))));
    return h;
}

// A tile of eight-point stars and crosses between them. p0 across, p1 star depth, p2 gap, p3 centre.
float starTileH(float x, float y, const float* p, uint32_t) {
    const int n = std::max(1, int(p[0]));
    const float fx = fract(x * float(n)) - 0.5f, fy = fract(y * float(n)) - 0.5f;
    float a = fx, b = fy;
    rotate(a, b, kPi / 4.0f);
    const float star = std::min(sdBox(fx, fy, p[1], p[1]), sdBox(a, b, p[1], p[1]));
    float h = 0.0f;
    if (star < 0.0f) h = 0.62f + 0.3f * step01(0.0f, -0.12f, star);
    else h = 0.4f * step01(p[2], p[2] + 0.02f, star);
    const float r = std::hypot(fx, fy);
    if (p[3] > 0.0f && r < 0.16f) h = std::max(h, p[3] * dome(r, 0.16f));
    const float corner = std::hypot(std::abs(fx) - 0.5f, std::abs(fy) - 0.5f);
    if (p[3] > 0.0f) h = std::max(h, p[3] * dome(corner, 0.1f));
    return h;
}

// Sewn seams. p0 style (0 running, 1 zigzag, 2 cross, 3 blanket, 4 double, 5 overlock), p1 stitches per tile,
// p2 thread width, p3 stitch length, p4 seam groove, p5 spread.
float stitchH(float x, float y, const float* p, uint32_t seed) {
    const int style = int(p[0]), n = std::max(1, int(p[1]));
    const float u = x - 0.5f, period = 1.0f / float(n);
    const float th = p[2], half = p[3] * period * 0.5f, spread = p[5];
    float best = 0.0f, hole = 0.0f;
    auto thread = [&](float ax, float ay, float bx, float by) {
        const float d = sdSegment(u, y, ax, ay, bx, by);
        const float twist = 0.86f + 0.14f * std::cos((u * 1.3f + y) / std::max(th, 0.005f) * 2.2f);
        best = std::max(best, dome(d, th) * twist);
        hole = std::max({hole, dome(std::hypot(u - ax, y - ay), th * 1.4f), dome(std::hypot(u - bx, y - by), th * 1.4f)});
    };
    for (int k = -1; k <= 1; ++k) {
        const float idx = std::floor(y / period) + float(k);
        const float c = (idx + 0.5f) * period;
        const float j = 0.012f * (rnd(wrapi(int(idx), n), 0, seed) - 0.5f);
        switch (style) {
        case 1: thread(-spread, c - period * 0.5f, spread, c), thread(spread, c, -spread, c + period * 0.5f); break;
        case 2: thread(-spread, c - half, spread, c + half), thread(spread, c - half, -spread, c + half); break;
        case 3: thread(-spread, c, spread, c), thread(-spread, c - period * 0.5f, -spread, c + period * 0.5f); break;
        case 4: thread(-spread + j, c - half, -spread - j, c + half), thread(spread - j, c - half, spread + j, c + half); break;
        case 5:
            thread(-spread, c - period * 0.5f, spread, c - period * 0.1f), thread(spread, c - period * 0.1f, -spread, c + period * 0.5f);
            thread(-spread, c - period * 0.5f, -spread, c + period * 0.5f);
            break;
        default: thread(j, c - half, -j, c + half); break;
        }
    }
    // The cloth: a shallow groove along the seam that the threads pull down.
    const float fabric = p[4] * 0.45f * dome(std::abs(u), 0.46f) * (1.0f - 0.6f * dome(std::abs(u), std::max(spread * 1.2f, 0.09f)));
    return sat(std::max(best, fabric * (1.0f - 0.55f * hole)));
}

// A zip. p0 teeth per side in the tile, p1 tooth length, p2 tape.
float zipperH(float x, float y, const float* p, uint32_t seed) {
    const int n = std::max(2, int(p[0]));
    const float u = x - 0.5f;
    float best = 0.0f;
    for (int side : {-1, 1}) {
        const float t = fract(y * float(n) + (side > 0 ? 0.5f : 0.0f)) - 0.5f;
        const float cx = float(side) * (p[1] * 0.45f);
        const float d = sdBox(u - cx, t / float(n), p[1] * 0.55f, 0.27f / float(n), 0.18f / float(n));
        const float knob = std::hypot(u - float(side) * 0.0f, t / float(n)) - 0.02f;
        best = std::max(best, step01(0.004f, -0.008f, std::min(d, knob + 0.006f)) * (0.82f + 0.18f * dome(std::abs(u - cx), p[1] * 0.6f)));
    }
    const float au = std::abs(u);
    const float tape = p[2] * 0.45f * step01(0.46f, 0.43f, au) * step01(p[1] * 0.85f, p[1], au) * (0.9f + 0.1f * noise(x, y, 60, 60, seed));
    const float seam = p[2] * 0.6f * dome(std::abs(au - p[1] - 0.09f), 0.018f) * step01(0.1f, 0.35f, std::sin(y * float(n) * kPi));
    return sat(std::max({best, tape, seam}));
}

// A welded bead: overlapping ripples. p0 ripples, p1 half width, p2 irregular, p3 spatter.
float weldH(float x, float y, const float* p, uint32_t seed) {
    const int n = std::max(2, int(p[0]));
    const float u = x - 0.5f;
    const float w = p[1] * (1.0f + p[2] * 0.22f * fbm(0.5f, y, 1, 4, 3, seed));
    const float cu = u - p[2] * 0.035f * fbm(0.3f, y, 1, 3, 2, seed + 1u);
    const float bead = dome(std::abs(cu), w);
    const float t = fract(y * float(n) - 0.9f * std::pow(cu / std::max(w, 0.01f), 2.0f) + p[2] * 0.4f * noise(x, y, 3, n, seed + 2u));
    const float ripple = 0.72f + 0.28f * std::pow(t, 0.7f) * step01(1.0f, 0.86f, t) + 0.05f * fbm(x, y, 40, 3, seed + 3u);
    const Cell s = cells(x, y, 18, 18, 1.0f, seed + 5u);
    const float spat = s.r(1) < p[3] * 0.35f ? dome(s.f1, 0.3f * s.r(2) + 0.08f) * 0.45f * step01(w, w * 1.2f, std::abs(cu)) * step01(0.48f, 0.4f, std::abs(u)) : 0.0f;
    return sat(std::max(bead * ripple, spat));
}

// A vine with leaves. p0 waves, p1 leaves per wave, p2 leaf size, p3 stem width.
float vineH(float x, float y, const float* p, uint32_t seed) {
    const int waves = std::max(1, int(p[0])), per = std::max(1, int(p[1]));
    const float u = x - 0.5f;
    auto stem = [&](float yy) { return 0.11f * std::sin(kTau * yy * float(waves)); };
    const float slope = 0.11f * std::cos(kTau * y * float(waves)) * kTau * float(waves);
    float best = dome(std::abs(u - stem(y)) / std::sqrt(1.0f + slope * slope), p[3]) * 0.8f;
    const int n = waves * per * 2;
    const float period = 1.0f / float(n);
    for (int k = -3; k <= 3; ++k) {
        const int idx = int(std::floor(y / period)) + k;
        const float side = wrapi(idx, 2) ? 1.0f : -1.0f;
        const float cy = (float(idx) + 0.5f) * period, cx = stem(cy);
        float lx = u - cx, ly = y - cy;
        rotate(lx, ly, -side * (0.95f + 0.25f * (rnd(wrapi(idx, n), 0, seed) - 0.5f)));
        const float len = p[2];
        const float t = (lx * side) / len;
        if (t <= 0.0f || t >= 1.0f) continue;
        const float w = len * 0.3f * std::pow(std::sin(kPi * std::pow(t, 0.8f)), 0.9f);
        const float s = std::abs(ly) / std::max(w, 1e-4f);
        if (s >= 1.0f) continue;
        const float h = 0.45f + 0.35f * step01(1.0f, 0.3f, s) - 0.22f * dome(std::abs(ly), len * 0.025f) + 0.2f * t;
        best = std::max(best, h * step01(1.0f, 0.85f, s));
    }
    return sat(best);
}

} // namespace

const AlphaKind rope{"rope", ropeH, {{"Strands", 2, 6}, {"Turns", 1, 10}, {"Width", 0.15f, 0.48f}, {"Fibres", 0, 1}, {"Ropes", 1, 4}}, false};
const AlphaKind chain{"chain", chainH, {{"Links", 1, 6}, {"Width", 0.08f, 0.42f}, {"Thickness", 0.08f, 0.22f}}, false};
const AlphaKind braid{"braid", braidH, {{"Crossings", 1, 16}, {"Strands", 2, 5}, {"Width", 0.2f, 0.48f}, {"Fibres", 0, 1}}, false};
const AlphaKind chainMail{"chain_mail", chainMailH, {{"Across", 2, 16}, {"Rows", 4, 32}, {"Thickness", 0.06f, 0.25f}, {"Ring size", 0.35f, 0.75f}}, false};
const AlphaKind interlace{"interlace", interlaceH, {{"Cells", 1, 8}, {"Band", 0.2f, 0.75f}, {"Curve", 0, 1}, {"Double line", 0, 1}}, false};
const AlphaKind waveBand{"wave_band", waveBandH, {{"Lines", 1, 6}, {"Waves", 1, 8}, {"Height", 0.05f, 0.35f}, {"Line width", 0.01f, 0.08f}}, false};
const AlphaKind sScroll{"sscroll", sScrollH, {{"Line width", 0.04f, 0.13f}, {"Turns", 1, 2.5f}, {"Leaves", 0, 1}}, false};
const AlphaKind filigree{"filigree", filigreeH, {{"Wire", 0.012f, 0.045f}, {"Granules", 0, 1}}, false};
const AlphaKind scrolls{"scrolls", scrollsH, {{"Curls", 2, 6}, {"Turns", 1, 4}, {"Line width", 0.02f, 0.14f}, {"Tendrils", 0, 1}}, false};
const AlphaKind rosette{"rosette", rosetteH, {{"Petals", 3, 24}, {"Layers", 1, 3}, {"Width", 0.3f, 1}, {"Centre", 0, 1}, {"Beads", 0, 1}, {"Pointed", 0, 1}}, false};
const AlphaKind beads{"beads", beadsH, {{"Per tile", 1, 12}, {"Width", 0.06f, 0.35f}, {"Reels", 0, 1}, {"Rails", 0, 1}}, false};
const AlphaKind scallop{"scallop", scallopH, {{"Across", 1, 12}, {"Rows", 2, 24}, {"Rings", 1, 5}}, false};
const AlphaKind meander{"meander", meanderH, {{"Keys", 1, 8}, {"Line width", 0.03f, 0.12f}, {"Rails", 0, 1}}, false};
const AlphaKind starTile{"star_tile", starTileH, {{"Across", 1, 8}, {"Star", 0.15f, 0.34f}, {"Gap", 0.01f, 0.1f}, {"Centre", 0, 1}}, false};
const AlphaKind stitch{"stitch", stitchH, {{"Style", 0, 5}, {"Per tile", 1, 16}, {"Thread", 0.008f, 0.06f}, {"Length", 0.2f, 1.0f}, {"Seam", 0, 1}, {"Spread", 0.04f, 0.3f}}, false};
const AlphaKind zipper{"zipper", zipperH, {{"Teeth", 2, 24}, {"Tooth", 0.06f, 0.2f}, {"Tape", 0, 1}}, false};
const AlphaKind weld{"weld", weldH, {{"Ripples", 3, 24}, {"Width", 0.1f, 0.4f}, {"Irregular", 0, 1}, {"Spatter", 0, 1}}, false};
const AlphaKind vine{"vine", vineH, {{"Waves", 1, 4}, {"Leaves", 1, 6}, {"Leaf size", 0.1f, 0.4f}, {"Stem", 0.01f, 0.06f}}, false};

} // namespace sf::alphakinds
