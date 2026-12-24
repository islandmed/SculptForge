// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Bark, wood, stone, sand, plants, feathers and fur. Seamless unless the entry says it is a stamp.
#include "core/AlphaKinds.h"

#include "core/AlphaKit.h"

namespace sf::alphakinds {

using namespace alphakit;

namespace {

// p0 ridges across, p1 wander, p2 cross breaks, p3 roughness, p4 sharp crests, p5 furrow width.
float barkH(float x, float y, const float* p, uint32_t seed) {
    const int n = std::max(2, int(p[0]));
    float wx = x + fbm(x, y, 3, 2, 4, seed) * p[1] * 1.6f / float(n);
    float wy = y + fbm(x, y, 2, 3, 3, seed + 3u) * 0.05f;
    const Cell c = cells(wx, wy, n, std::max(2, int(std::lround(float(n) * p[2]))), 0.9f, seed + 5u);
    const float furrow = step01(0.02f, p[5], c.edge);
    const float crest = mix(std::sqrt(sat(c.edge * 2.0f)), 1.0f - sat(std::abs(c.dx) * 1.7f), p[4]);
    const float rough = fbm(x, y, n * 3, n, 4, seed + 7u, 0.6f);
    const float fibre = ridged(wx, wy, n * 4, 3, 3, seed + 9u);
    return sat(furrow * (0.45f + 0.4f * crest + 0.15f * c.r(1)) + p[3] * (0.3f * rough - 0.12f * fibre));
}

// Long grain. p0 lines, p1 wander, p2 knots, p3 pores, p4 hard-line sharpness.
float woodGrainH(float x, float y, const float* p, uint32_t seed) {
    const int lines = std::max(2, int(p[0]));
    float wx = x + fbm(x, y, 2, 1, 3, seed) * p[1] * 0.12f;
    float knot = 0.0f;
    const int knots = int(p[2]);
    for (int k = 0; k < knots; ++k) {
        const float kx = rnd(k, 0, seed + 4u), ky = fract(float(k) / float(knots) + 0.3f * rnd(k, 1, seed + 4u));
        const float dx = wrapd(x, kx), dy = wrapd(y, ky) * 0.55f;
        const float r = std::hypot(dx, dy);
        const float pull = std::exp(-r * r * 90.0f);
        wx -= dx * pull * 0.85f; // the grain bends round the knot
        knot = std::max(knot, step01(0.055f, 0.02f, r) * (0.75f + 0.25f * std::cos(r * 420.0f)));
    }
    const float t = fract(wx * float(lines) + 0.35f * noise(x, y, 3, 2, seed + 6u));
    const float ring = std::pow(0.5f - 0.5f * std::cos(t * kTau), mix(1.0f, 4.0f, p[4]));
    const float pores = step01(0.25f, 0.55f, noise(wx, y, lines * 10, 14, seed + 8u));
    const float fibre = 0.12f * fbm(wx, y, lines * 6, 3, 3, seed + 9u);
    return sat(std::max(0.3f + 0.55f * ring - p[3] * 0.35f * pores + fibre, knot));
}

// Rough stone. p0 scale, p1 octaves, p2 warp, p3 cracks, p4 sharp facets, p5 layers.
float rockH(float x, float y, const float* p, uint32_t seed) {
    const int f = std::max(1, int(p[0])), oct = std::max(1, int(p[1]));
    float wx = x, wy = y;
    warp(wx, wy, f, p[2] / float(f), seed, 3);
    float h = fbm(wx, wy, f, f, oct, seed + 1u, 0.55f) * 0.5f + 0.5f;
    if (p[4] > 0.0f) {
        const Cell a = cells(wx, wy, f * 2, f * 2, 1.0f, seed + 2u);
        const float tilt = (a.r(1) - 0.5f) * a.dx + (a.r(2) - 0.5f) * a.dy;
        h = mix(h, sat(0.25f + 0.5f * a.r(3) + tilt * 0.9f + 0.25f * h), p[4]);
    }
    if (p[5] > 0.0f) {
        const float t = fract(wy * 5.0f + 0.4f * fbm(x, y, 2, 2, seed + 5u));
        h = mix(h, sat(step01(0.0f, 0.8f, t) * 0.75f + 0.25f * h), p[5]);
    }
    if (p[3] > 0.0f) {
        const Cell c = cells(wx, wy, f, f, 1.0f, seed + 7u);
        const float line = 1.0f - step01(0.0f, 0.06f + 0.05f * noise(x, y, 8, seed + 8u), c.edge);
        h -= p[3] * 0.45f * line * step01(-0.3f, 0.2f, fbm(x, y, 3, 2, seed + 9u));
    }
    return h;
}

// p0 plates, p1 crack width, p2 wander, p3 fine cracks, p4 curled plate edges, p5 surface grain.
float cracksH(float x, float y, const float* p, uint32_t seed) {
    const int n = std::max(2, int(p[0]));
    float wx = x, wy = y;
    warp(wx, wy, n * 2, p[2] / float(n), seed, 3);
    const Cell c = cells(wx, wy, n, n, 0.95f, seed + 1u);
    const float w = p[1] * (0.5f + fbm(x, y, 5, 2, seed + 3u) * 0.5f + 0.5f);
    float h = step01(w * 0.35f, w, c.edge);
    h *= 1.0f - p[4] * 0.35f * step01(0.02f, 0.35f, c.edge);
    if (p[3] > 0.0f) {
        const Cell f = cells(wx, wy, n * 3, n * 3, 0.95f, seed + 5u);
        h -= p[3] * 0.4f * (1.0f - step01(0.0f, 0.07f, f.edge)) * step01(-0.1f, 0.3f, noise(x, y, 4, seed + 6u)) * h;
    }
    return sat(h * (0.85f + 0.15f * c.r(1)) + p[5] * 0.15f * fbm(x, y, n * 4, 4, seed + 9u));
}

// Packed polygon columns at different heights. p0 across, p1 gap, p2 height variety, p3 tilt, p4 grain.
float columnsH(float x, float y, const float* p, uint32_t seed) {
    const int n = std::max(2, int(p[0]));
    const Cell c = cells(x, y, n, n, 0.6f, seed);
    const float top = 1.0f - p[2] * c.r(1) + p[3] * ((c.r(2) - 0.5f) * c.dx + (c.r(3) - 0.5f) * c.dy);
    return sat(step01(p[1] * 0.4f, p[1], c.edge) * top + p[4] * 0.12f * fbm(x, y, n * 5, 3, seed + 5u));
}

// Ripples across. p0 count, p1 wander, p2 sharp crests, p3 forks, p4 grain, p5 second direction.
float ripplesH(float x, float y, const float* p, uint32_t seed) {
    const int n = std::max(1, int(p[0]));
    const float phase = y * float(n) + p[1] * fbm(x, y, 2, 2, 3, seed) * 2.0f + p[3] * noise(x, y, 4, 5, seed + 2u);
    float t = fract(phase);
    // A gentle windward slope and a short steep one.
    float h = t < 0.68f ? step01(0.0f, 0.68f, t) : step01(1.0f, 0.68f, t);
    h = mix(h, std::pow(h, 2.2f), p[2]);
    if (p[5] > 0.0f) {
        const float q = 0.5f + 0.5f * std::sin(kTau * (x * 3.0f + y * 2.0f + 0.6f * fbm(x, y, 3, 2, seed + 4u)));
        h = mix(h, h * 0.5f + 0.5f * q, p[5]);
    }
    return sat(h * (0.85f + 0.15f * fbm(x, y, 3, 2, seed + 6u)) + p[4] * 0.12f * noise(x, y, 180, seed + 8u));
}

// Stones lying together. p0 across, p1 size, p2 size variety, p3 surface grain, p4 flatness.
float pebblesH(float x, float y, const float* p, uint32_t seed) {
    const int n = std::max(2, int(p[0]));
    auto layer = [&](int count, uint32_t s, float size, float base) {
        float wx = x, wy = y;
        warp(wx, wy, count, 0.18f / float(count), s);
        return scatter(wx, wy, count, count, 0.9f, 2, s, [&](float dx, float dy, const float* r) {
            rotate(dx, dy, r[0] * kTau);
            const float rx = size * (1.0f - p[2] * r[1]), ry = rx * (0.65f + 0.35f * r[2]);
            const float d = std::hypot(dx / rx, dy / ry);
            if (d >= 1.0f) return Mark{};
            const float h = mix(std::sqrt(1.0f - d * d), step01(1.0f, 0.6f, d), p[4]) * (0.55f + 0.45f * r[2]);
            return Mark{0.15f + 0.85f * h, step01(1.0f, 0.88f, d)};
        }, base);
    };
    const float small = layer(n * 3, seed + 20u, 0.7f, 0.0f) * 0.35f;
    const float big = layer(n, seed, p[1], small);
    return sat(big + p[3] * 0.14f * fbm(x, y, n * 5, 3, seed + 9u));
}

// Soft clumps of tiny tufts. p0 clumps, p1 tuft size, p2 bare patches, p3 height variety.
float mossH(float x, float y, const float* p, uint32_t seed) {
    const int n = std::max(2, int(p[0]));
    float wx = x, wy = y;
    warp(wx, wy, n * 2, 0.4f / float(n), seed);
    const Cell clump = cells(wx, wy, n, n, 1.0f, seed);
    const float mound = dome(clump.f1, 0.95f) * (1.0f - p[3] * clump.r(1));
    const Cell tuft = cells(wx, wy, n * 9, n * 9, 1.0f, seed + 3u);
    const float t = dome(tuft.f1, p[1]) * (0.5f + 0.5f * tuft.r(2));
    const float bare = step01(p[2] - 0.6f, p[2] - 0.2f, fbm(x, y, 3, 3, seed + 5u));
    return sat((0.45f * mound + 0.55f * t * (0.35f + 0.65f * mound)) * mix(1.0f, bare, p[2] > 0.0f ? 1.0f : 0.0f));
}

// Round crusts with ruffled rims. p0 across, p1 size, p2 rim ruffle, p3 cups.
float lichenH(float x, float y, const float* p, uint32_t seed) {
    const int n = std::max(2, int(p[0]));
    float wx = x, wy = y;
    warp(wx, wy, n * 4, p[2] * 0.25f / float(n), seed, 3);
    float h = scatter(wx, wy, n, n, 0.9f, 2, seed, [&](float dx, float dy, const float* r) {
        const float rad = p[1] * (0.45f + 0.55f * r[0]);
        const float a = std::atan2(dy, dx);
        const float d = std::hypot(dx, dy) / (rad * (1.0f + 0.14f * std::sin(a * float(6 + int(r[1] * 6.0f)) + r[2] * kTau)));
        if (d >= 1.0f) return Mark{};
        const float rim = dome(std::abs(d - 0.82f), 0.18f);
        return Mark{0.35f + 0.55f * rim + 0.1f * std::cos(d * 17.0f) * p[3], step01(1.0f, 0.94f, d)};
    });
    const Cell cup = cells(wx, wy, n * 8, n * 8, 1.0f, seed + 8u);
    if (h > 0.2f) h += p[3] * 0.25f * (dome(std::abs(cup.f1 - 0.3f), 0.18f) - 0.3f) * step01(0.5f, 0.8f, cup.r(1));
    return sat(h);
}

// A leaf shape about the origin, stem at -y: {height, cover}. len/width in the caller's units.
Mark leafShape(float dx, float dy, float len, float width, int veins, float serrate) {
    const float t = (dy / len + 1.0f) * 0.5f; // 0 at the stem, 1 at the tip
    if (t <= 0.0f || t >= 1.0f) return {};
    float w = width * std::pow(std::sin(kPi * std::pow(t, 0.8f)), 0.85f);
    w *= 1.0f - serrate * 0.12f * fract(t * 14.0f);
    const float e = w - std::abs(dx);
    if (e <= 0.0f) return {};
    const float side = std::abs(dx) / std::max(w, 1e-4f);
    const float midrib = dome(std::abs(dx), width * 0.09f * (1.1f - t));
    const float v = fract(t * float(veins) - side * 0.8f);
    const float vein = dome(std::abs(v - 0.5f), 0.12f) * (1.0f - side) * 0.8f;
    const float h = 0.45f + 0.2f * dome(side, 1.0f) + 0.3f * midrib + 0.22f * vein;
    return {sat(h), step01(0.0f, width * 0.08f, e)};
}

// p0 across, p1 length, p2 width, p3 angle spread (0 all up, 1 any way), p4 veins, p5 toothed edge.
float leavesH(float x, float y, const float* p, uint32_t seed) {
    const int n = std::max(2, int(p[0]));
    auto layer = [&](uint32_t s, float base) {
        return scatter(x, y, n, n, 0.9f, 2, s, [&](float dx, float dy, const float* r) {
            rotate(dx, dy, (r[0] - 0.5f) * kTau * p[3]);
            Mark m = leafShape(dx, -dy, p[1] * (0.75f + 0.25f * r[1]), p[2] * (0.8f + 0.2f * r[2]), std::max(3, int(p[4])), p[5]);
            m.h *= 0.7f + 0.3f * r[2];
            return m;
        }, base);
    };
    const float under = layer(seed + 40u, 0.0f) * 0.5f;
    return layer(seed, under);
}

// One leaf as a stamp. p0 width, p1 veins, p2 toothed, p3 curl.
float leafStampH(float x, float y, const float* p, uint32_t) {
    float u = 2 * x - 1, v = 1 - 2 * y;
    u -= p[3] * 0.25f * (1.0f - v * v);
    const Mark m = leafShape(u, v + 0.04f, 0.9f, p[0], std::max(3, int(p[1])), p[2]);
    const float stem = dome(sdSegment(u, v, 0, -0.92f, 0, -0.75f), 0.035f) * 0.7f;
    return std::max(m.h * m.cover, stem);
}

// One vane: shaft along y (tip at +y), barbs slanting out. {height, cover}
Mark vane(float dx, float dy, float len, float width, float barbs, float split, uint32_t seed) {
    const float t = (dy / len + 1.0f) * 0.5f;
    if (t <= 0.0f || t >= 1.0f) return {};
    float w = width * std::pow(sat(std::sin(kPi * std::pow(t, 0.75f))), 0.55f);
    const float side = std::abs(dx);
    const float slant = t - side / std::max(len, 1e-4f) * 0.55f;
    const float gap = noise(slant, dx > 0 ? 0.25f : 0.75f, 9, 2, seed);
    w *= 1.0f - split * step01(0.25f, 0.55f, gap) * 0.45f;
    const float e = w - side;
    if (e <= 0.0f) return {};
    const float barb = std::pow(0.5f + 0.5f * std::cos(kTau * slant * barbs), 0.6f);
    const float shaft = dome(side, width * 0.11f * (1.15f - t));
    const float h = sat(0.3f + 0.22f * barb + 0.2f * dome(side / std::max(w, 1e-4f), 1.0f) + 0.4f * shaft);
    return {h, step01(0.0f, width * 0.1f, e)};
}

// Layered plumage. p0 across, p1 rows, p2 width, p3 barbs, p4 split, p5 jitter.
float feathersH(float x, float y, const float* p, uint32_t seed) {
    const int nx = std::max(2, int(p[0])), ny = std::max(2, int(p[1]) & ~1);
    const float sx = x * float(nx), sy = y * float(ny);
    const int row = int(std::floor(sy));
    float out = 0.08f;
    for (int r = row + 2; r >= row - 2; --r) {
        const float shift = (wrapi(r, ny) & 1) ? 0.5f : 0.0f;
        const int c0 = int(std::floor(sx - shift));
        for (int c = c0 - 2; c <= c0 + 2; ++c) {
            const int wc = wrapi(c, nx), wr = wrapi(r, ny);
            float dx = sx - shift - (float(c) + 0.5f) + p[5] * 0.3f * (rnd(wc, wr, seed) - 0.5f);
            float dy = sy - float(r) - 0.9f;
            rotate(dx, dy, p[5] * 0.35f * (rnd(wc, wr, seed + 1u) - 0.5f));
            const Mark m = vane(dx, -dy, 1.35f, p[2], p[3], p[4], seed + uint32_t(wr * nx + wc) % 17u);
            if (m.cover <= 0.0f) continue;
            const float lift = 0.55f + 0.45f * step01(-0.8f, 1.2f, dy); // each rises toward its free tip
            out = mix(out, sat(m.h * lift + 0.1f), m.cover);
        }
    }
    return out;
}

// One feather as a stamp. p0 width, p1 barbs, p2 split, p3 bend.
float featherStampH(float x, float y, const float* p, uint32_t seed) {
    float u = 2 * x - 1, v = 1 - 2 * y;
    u -= p[3] * 0.3f * (v * v - 0.3f);
    const Mark m = vane(u, v - 0.1f, 0.84f, p[0], p[1], p[2], seed);
    const float quill = dome(sdSegment(u, v, 0, -0.91f, 0, -0.6f), 0.04f);
    return std::max(m.h * m.cover, quill * 0.8f);
}

// Strands: short marks scattered. p0 across, p1 length (cells), p2 width (cells), p3 direction in degrees (0 = down),
// p4 direction spread, p5 clumping.
float fibresH(float x, float y, const float* p, uint32_t seed) {
    const int n = std::max(2, int(p[0]));
    float wx = x, wy = y;
    warp(wx, wy, 4, 0.04f, seed);
    const float base = p[3] * kPi / 180.0f;
    const float flow = fbm(x, y, 3, 2, seed + 3u) * p[4] * kPi;
    auto layer = [&](uint32_t s, float level) {
        const float sx = wx * float(n), sy = wy * float(n);
        const int ix = int(std::floor(sx)), iy = int(std::floor(sy));
        const int reach = std::clamp(int(std::ceil(p[1] * 0.5f + 0.5f)), 1, 4);
        float best = 0.0f;
        for (int dy = -reach; dy <= reach; ++dy)
            for (int dx = -reach; dx <= reach; ++dx) {
                const int gx = wrapi(ix + dx, n), gy = wrapi(iy + dy, n);
                float lx = sx - (float(ix + dx) + rnd(gx, gy, s)), ly = sy - (float(iy + dy) + rnd(gx, gy, s + 1u));
                const float len = p[1] * (0.6f + 0.4f * rnd(gx, gy, s + 3u));
                const float far = len * 0.62f + p[2];
                if (lx * lx + ly * ly > far * far) continue;
                float a = base + flow + (rnd(gx, gy, s + 2u) - 0.5f) * p[4] * kPi;
                if (p[5] > 0.0f) { // neighbours lean toward one clump point (a 4 x 4 block's)
                    const int bx = gx / 4, by = gy / 4;
                    a += p[5] * std::clamp((rnd(bx, by, s + 9u) * 4.0f - float(gx % 4)) * 0.5f, -1.2f, 1.2f);
                }
                rotate(lx, ly, a);
                const float t = ly / len + 0.5f;
                if (t <= 0.0f || t >= 1.0f) continue;
                const float w = p[2] * (1.0f - 0.8f * t);
                const float h = dome(std::abs(lx - 0.12f * len * std::sin(t * kPi) * (rnd(gx, gy, s + 4u) - 0.5f) * 2.0f), w) *
                                (0.55f + 0.45f * rnd(gx, gy, s + 5u)) * (0.45f + 0.55f * step01(0.0f, 0.7f, t));
                best = std::max(best, h);
            }
        return best * level;
    };
    return sat(std::max(layer(seed, 1.0f), layer(seed + 50u, 0.6f)));
}

// Holes ringed by raised walls (coral, sponge). p0 across, p1 hole size, p2 wall, p3 irregular, p4 small holes.
float coralH(float x, float y, const float* p, uint32_t seed) {
    const int n = std::max(2, int(p[0]));
    float wx = x, wy = y;
    warp(wx, wy, n * 2, p[3] / float(n), seed);
    const Cell c = cells(wx, wy, n, n, 0.8f, seed);
    const float rad = p[1] * (0.6f + 0.4f * c.r(1));
    const float rim = dome(std::abs(c.f1 - rad - p[2] * 0.5f), p[2]);
    float h = 0.45f + 0.55f * rim;
    h *= step01(rad * 0.55f, rad, c.f1);
    if (p[4] > 0.0f) {
        const Cell s = cells(wx, wy, n * 4, n * 4, 1.0f, seed + 4u);
        h *= 1.0f - p[4] * step01(0.3f, 0.12f, s.f1) * step01(0.4f, 0.7f, s.r(1)) * step01(rad, rad + 0.15f, c.f1);
    }
    return sat(h + 0.08f * fbm(x, y, n * 6, 3, seed + 7u));
}

// A fan shell as a stamp. p0 ribs, p1 rib depth, p2 growth lines, p3 spread in degrees.
float shellH(float x, float y, const float* p, uint32_t seed) {
    const float u = 2 * x - 1, v = 1 - 2 * y;
    const float ox = 0.0f, oy = -0.78f;
    const float a = std::atan2(u - ox, v - oy), r = std::hypot(u - ox, v - oy);
    const float half = p[3] * kPi / 360.0f;
    const float rib = std::abs(std::cos(a / half * p[0] * kPi * 0.5f));
    // The rim lies on an ellipse that keeps a wide fan inside the stamp.
    const float outer = 1.0f / std::hypot(std::sin(a) / 0.94f, std::cos(a) / 1.66f) - 0.05f * p[1] * (1.0f - rib);
    const float body = step01(0.02f, -0.02f, r - outer) * step01(half + 0.02f, half - 0.02f, std::abs(a));
    const float swell = std::sqrt(sat(1.0f - std::pow((r - outer * 0.55f) / (outer * 0.62f), 2.0f)));
    float h = swell * (1.0f - p[1] * 0.45f * (1.0f - std::pow(rib, 0.5f)));
    h -= p[2] * 0.12f * std::pow(0.5f + 0.5f * std::cos(r * 30.0f + 2.0f * noise(x, y, 5, seed)), 4.0f);
    const float hinge = fill(sdBox(u, v - oy + 0.02f, 0.3f, 0.1f, 0.04f), 0.03f) * 0.5f;
    return std::max(sat(h) * body, hinge);
}

} // namespace

const AlphaKind bark{"bark", barkH, {{"Ridges", 2, 16}, {"Wander", 0, 1.5f}, {"Cross breaks", 0.1f, 1.5f}, {"Roughness", 0, 1}, {"Sharp crests", 0, 1}, {"Furrow", 0.06f, 0.5f}}, true};
const AlphaKind woodGrain{"wood_grain", woodGrainH, {{"Lines", 3, 40}, {"Wander", 0, 2}, {"Knots", 0, 4}, {"Pores", 0, 1}, {"Sharpness", 0, 1}}, true};
const AlphaKind rock{"rock", rockH, {{"Scale", 1, 16}, {"Detail", 1, 7}, {"Warp", 0, 1}, {"Cracks", 0, 1}, {"Facets", 0, 1}, {"Layers", 0, 1}}, true};
const AlphaKind cracks{"cracks", cracksH, {{"Plates", 2, 16}, {"Crack width", 0.01f, 0.2f}, {"Wander", 0, 0.8f}, {"Fine cracks", 0, 1}, {"Curled edges", 0, 1}, {"Grain", 0, 1}}, true};
const AlphaKind columns{"columns", columnsH, {{"Across", 3, 20}, {"Gap", 0.02f, 0.2f}, {"Height variety", 0, 0.9f}, {"Tilt", 0, 1}, {"Grain", 0, 1}}, true};
const AlphaKind ripples{"ripples", ripplesH, {{"Count", 2, 24}, {"Wander", 0, 1.5f}, {"Sharp crests", 0, 1}, {"Forks", 0, 1}, {"Grain", 0, 1}, {"Cross ripples", 0, 1}}, true};
const AlphaKind pebbles{"pebbles", pebblesH, {{"Across", 2, 20}, {"Size", 0.4f, 1.1f}, {"Size variety", 0, 0.8f}, {"Grain", 0, 1}, {"Flatness", 0, 1}}, true};
const AlphaKind moss{"moss", mossH, {{"Clumps", 2, 12}, {"Tuft size", 0.3f, 1}, {"Bare patches", 0, 1}, {"Height variety", 0, 0.9f}}, true};
const AlphaKind lichen{"lichen", lichenH, {{"Across", 2, 12}, {"Size", 0.3f, 1.4f}, {"Ruffle", 0, 1}, {"Cups", 0, 1}}, true};
const AlphaKind leaves{"leaves", leavesH, {{"Across", 2, 10}, {"Length", 0.5f, 1.4f}, {"Width", 0.15f, 0.8f}, {"Turn variety", 0, 1}, {"Veins", 3, 10}, {"Toothed", 0, 1}}, true};
const AlphaKind leafStamp{"leaf_stamp", leafStampH, {{"Width", 0.2f, 0.85f}, {"Veins", 3, 12}, {"Toothed", 0, 1}, {"Curl", -1, 1}}, false};
const AlphaKind feathers{"feathers", feathersH, {{"Across", 3, 14}, {"Rows", 4, 16}, {"Width", 0.3f, 0.9f}, {"Barbs", 6, 30}, {"Split", 0, 1}, {"Jitter", 0, 1}}, true};
const AlphaKind featherStamp{"feather_stamp", featherStampH, {{"Width", 0.2f, 0.7f}, {"Barbs", 8, 40}, {"Split", 0, 1}, {"Bend", -1, 1}}, false};
const AlphaKind fibres{"fibres", fibresH, {{"Across", 6, 80}, {"Length", 0.8f, 7}, {"Width", 0.08f, 0.8f}, {"Direction", -180, 180}, {"Spread", 0, 2}, {"Clumping", 0, 1.5f}}, true};
const AlphaKind coral{"coral", coralH, {{"Across", 3, 20}, {"Hole size", 0.1f, 0.5f}, {"Wall", 0.05f, 0.4f}, {"Irregular", 0, 0.8f}, {"Small holes", 0, 1}}, true};
const AlphaKind shell{"shell", shellH, {{"Ribs", 5, 30}, {"Rib depth", 0, 1}, {"Growth lines", 0, 1}, {"Spread", 60, 170}}, false};

} // namespace sf::alphakinds
