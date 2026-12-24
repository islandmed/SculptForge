// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Skin and scales. Seamless over the unit square (y down); white is what stands up (pores and creases are dark, so an
// Add brush keeps the skin and a Sub brush... presses the light parts: the help lines say which way each is meant).
#include "core/AlphaKinds.h"

#include "core/AlphaKit.h"

namespace sf::alphakinds {

using namespace alphakit;

namespace {

// Small pits or dots. p0 per side, p1 radius (cells), p2 size variety, p3 skin grain, p4 oval stretch, p5 clumping.
float poresH(float x, float y, const float* p, uint32_t seed) {
    const int n = std::max(2, int(p[0]));
    float wx = x, wy = y;
    warp(wx, wy, 6, 0.25f / float(n), seed);
    const float clump = p[5] > 0.0f ? step01(-0.25f, 0.35f, fbm(x, y, 3, 3, seed + 9u)) : 1.0f;
    const float pit = scatter(wx, wy, n, n, 0.85f, 1, seed, [&](float dx, float dy, const float* r) {
        const float rad = p[1] * (1.0f - p[2] * r[0]);
        rotate(dx, dy, r[1] * kTau);
        const float d = std::hypot(dx * (1.0f + p[4] * r[2]), dy);
        const float t = sat(1.0f - d / std::max(rad, 0.02f));
        return Mark{t * t * (3.0f - 2.0f * t) * (0.65f + 0.35f * r[2]), d < rad ? 1.0f : 0.0f};
    });
    const float grain = (fbm(x, y, n * 2, 3, seed + 3u) * 0.5f + 0.5f) * p[3];
    return sat(pit * mix(1.0f, clump, p[5]) + grain);
}

// Raised bumps. p0 per side, p1 radius (cells), p2 size variety, p3 flat top, p4 irregular, p5 skin grain.
float bumpsH(float x, float y, const float* p, uint32_t seed) {
    const int n = std::max(2, int(p[0]));
    float wx = x, wy = y;
    warp(wx, wy, n, p[4] / float(n), seed);
    float best = 0.0f;
    const float sx = wx * float(n), sy = wy * float(n);
    const int ix = int(std::floor(sx)), iy = int(std::floor(sy));
    for (int dy = -2; dy <= 2; ++dy)
        for (int dx = -2; dx <= 2; ++dx) {
            const int gx = wrapi(ix + dx, n), gy = wrapi(iy + dy, n);
            const float cx = float(ix + dx) + rnd(gx, gy, seed), cy = float(iy + dy) + rnd(gx, gy, seed + 1u);
            const float rad = p[1] * (1.0f - p[2] * rnd(gx, gy, seed + 2u));
            const float d = std::hypot(sx - cx, sy - cy) / std::max(rad, 0.02f);
            if (d >= 1.0f) continue;
            const float h = mix(std::sqrt(1.0f - d * d), 1.0f - step01(0.55f, 1.0f, d), p[3]) * (0.55f + 0.45f * rnd(gx, gy, seed + 3u));
            best = std::max(best, h);
        }
    return sat(best + (fbm(x, y, n * 2, 3, seed + 5u) * 0.5f + 0.5f) * p[5]);
}

// A web of creases between soft plates. p0 cells, p1 crease width, p2 finer web strength, p3 warp, p4 stretch (cells
// wider than tall), p5 plate roundness.
float skinWebH(float x, float y, const float* p, uint32_t seed) {
    const int n = std::max(2, int(p[0])), ny = std::max(2, int(std::lround(float(n) * p[4])));
    float wx = x, wy = y;
    warp(wx, wy, std::max(2, n / 2), p[3] / float(n), seed);
    const Cell a = cells(wx, wy, n, ny, 0.95f, seed);
    const float w = p[1] * (0.6f + 0.8f * (fbm(x, y, 4, 2, seed + 4u) * 0.5f + 0.5f));
    float h = step01(0.0f, std::max(w, 0.02f), a.edge);
    h = mix(h, h * sat(1.0f - a.f1 * a.f1 * 0.9f), p[5]);
    if (p[2] > 0.0f) {
        const Cell b = cells(wx, wy, n * 3, ny * 3, 0.95f, seed + 31u);
        h *= 1.0f - p[2] * (1.0f - step01(0.0f, 0.16f, b.edge));
    }
    return h;
}

// Wrinkle lines running left to right. p0 lines, p1 width (of the spacing), p2 waviness, p3 broken up, p4 sharpness,
// p5 slant variety.
float wrinklesH(float x, float y, const float* p, uint32_t seed) {
    const int n = std::max(1, int(p[0]));
    const float yw = y + fbm(x, y, 3, 2, 3, seed) * p[2] / float(n) + noise(x, y, 2, 2, seed + 2u) * p[5] / float(n);
    float crease = 0.0f;
    const float sy = yw * float(n);
    const int i = int(std::floor(sy));
    for (int k = i - 1; k <= i + 1; ++k) {
        const int kw = wrapi(k, n);
        const float centre = float(k) + 0.5f + 0.4f * (rnd(kw, 0, seed + 5u) - 0.5f);
        const float phase = rnd(kw, 1, seed + 6u);
        const float present = step01(-0.3f, 0.3f, noise(x + phase, 0.5f, 3, 1, seed + uint32_t(kw) * 13u + 7u) + 0.55f - p[3]);
        const float depth = 0.55f + 0.45f * rnd(kw, 2, seed + 8u);
        const float d = std::abs(sy - centre) / std::max(p[1] * (0.35f + 0.65f * present), 0.01f);
        if (d < 1.0f) crease = std::max(crease, std::pow(1.0f - d, mix(1.0f, 2.2f, p[4])) * present * depth);
    }
    const float grain = 0.07f * fbm(x, y, 24, 3, seed + 9u);
    return sat(0.85f - crease * 0.85f + grain);
}

// Creases fanning out from the left edge (eye corners, knuckles): a stamp. p0 lines, p1 spread in degrees,
// p2 width, p3 waviness.
float fanH(float x, float y, const float* p, uint32_t seed) {
    const float u = 2 * x - 1, v = 1 - 2 * y;
    const int n = std::max(2, int(p[0]));
    const float ox = -1.15f;
    float a = std::atan2(v, u - ox);
    const float r = std::hypot(u - ox, v);
    a += noise(x, y, 4, 4, seed) * p[3];
    float out = 0.0f;
    const float spread = p[1] * kPi / 180.0f;
    for (int k = 0; k < n; ++k) {
        const float ak = mix(-spread * 0.5f, spread * 0.5f, float(k) / float(n - 1)) + 0.05f * (rnd(k, 0, seed) - 0.5f);
        const float len = 1.55f + 0.5f * rnd(k, 1, seed);
        const float along = step01(0.3f, 0.75f, r) * step01(len, len - 0.7f, r);
        const float d = std::abs(a - ak) * r / std::max(p[2] * along, 1e-3f);
        if (d < 1.0f) out = std::max(out, (1.0f - d) * along);
    }
    return out * step01(1.0f, 0.82f, std::max(std::abs(u), std::abs(v)));
}

// Rolled folds, each with a deep line under a soft swell. p0 folds, p1 swell, p2 waviness, p3 warp, p4 fine lines.
float foldsH(float x, float y, const float* p, uint32_t seed) {
    const int n = std::max(1, int(p[0]));
    float wx = x, wy = y;
    warp(wx, wy, 3, p[3] / float(n), seed);
    wy += p[2] / float(n) * std::sin(kTau * (wx + 0.3f * noise(x, y, 2, seed + 3u)));
    const float t = fract(wy * float(n) + 0.25f * noise(x, y, 2, seed + 4u));
    const float roll = step01(0.0f, p[1], t) * step01(1.0f, 0.55f, t);
    const float line = step01(0.0f, 0.05f, t) * step01(1.0f, 0.97f, t);
    const float fine = p[4] * (1.0f - ridged(x, y, 3, 24, 2, seed + 6u)) * 0.35f;
    return sat((0.25f + 0.75f * roll) * line - p[4] * 0.3f + fine);
}

// A scar as one stamp, top to bottom. p0 width, p1 stitches (0 none), p2 raised (0 a cut, 1 a ridge), p3 jagged,
// p4 puckering.
float scarH(float x, float y, const float* p, uint32_t seed) {
    const float u = 2 * x - 1, v = 1 - 2 * y;
    const float centre = p[3] * fbm(0.5f, y, 1, 5, 4, seed) + 0.08f * std::sin(v * 2.3f);
    const float ends = step01(0.92f, 0.5f, std::abs(v));
    const float w = p[0] * (0.35f + 0.65f * ends) * (1.0f + 0.3f * fbm(x, y, 5, 3, seed + 3u));
    const float d = std::abs(u - centre);
    const float line = dome(d, std::max(w, 0.01f)) * step01(0.92f, 0.78f, std::abs(v));
    const float lip = dome(std::abs(d - w * 1.5f), w) * ends;
    float out = mix(lip * 0.7f + line * 0.05f, line * (0.8f + 0.2f * fbm(x, y, 14, 3, seed + 4u)), p[2]);
    const int stitches = int(p[1]);
    for (int k = 0; k < stitches; ++k) {
        const float cy = -0.62f + 1.24f * (float(k) + 0.5f) / float(stitches);
        const float slant = 0.07f * (rnd(k, 0, seed) - 0.5f);
        const float s = sdSegment(u, v, centre - 0.25f, cy - slant, centre + 0.25f, cy + slant);
        out = std::max(out, dome(s, 0.04f));
        for (int side : {-1, 1})
            out = std::max(out, 0.55f * dome(std::hypot(u - centre - 0.28f * float(side), v - cy - slant * float(side)), 0.065f));
    }
    if (p[4] > 0.0f) {
        const float fold = std::pow(std::abs(std::sin((v * 9.0f + 2.0f * noise(x, y, 4, seed)) )), 3.0f);
        out = std::max(out, p[4] * 0.5f * fold * step01(0.55f, 0.1f, d) * ends);
    }
    return sat(out);
}

// Overlapping scales in offset rows. p0 across, p1 rows, p2 pointed (0 round), p3 keel, p4 irregular, p5 ribs.
float scaleRowsH(float x, float y, const float* p, uint32_t seed) {
    const int nx = std::max(2, int(p[0])), ny = std::max(2, int(p[1]) & ~1); // (an even row count tiles)
    float wx = x, wy = y;
    warp(wx, wy, 4, p[4] * 0.6f / float(nx), seed);
    const float sx = wx * float(nx), sy = wy * float(ny);
    const int row = int(std::floor(sy));
    // Painted from the lowest row up: each row lies over the one below it.
    float out = 0.04f;
    for (int r = row + 1; r >= row - 2; --r) {
        const float shift = (wrapi(r, ny) & 1) ? 0.5f : 0.0f;
        const int c0 = int(std::floor(sx - shift));
        for (int c = c0 - 1; c <= c0 + 1; ++c) {
            const int wc = wrapi(c, nx), wr = wrapi(r, ny);
            const float dx = (sx - shift - (float(c) + 0.5f)) * 1.62f; // -1..1 about half a cell past each side
            const float dy = (sy - float(r)) / 1.75f;                  // 0 at the root, 1 at the tip
            if (dy < -0.15f || dy > 1.0f || std::abs(dx) > 1.0f) continue;
            const float t = sat(dy);
            // The outline: a half ellipse, drawn out to a point by p2.
            const float roundW = std::sqrt(sat(1.0f - std::pow(sat((t - 0.35f) / 0.65f), 2.0f)));
            const float pointW = sat((1.0f - t) / 0.65f);
            const float width = mix(roundW, pointW, p[2]);
            const float edge = width - std::abs(dx);
            if (edge <= 0.0f) continue;
            const float cover = step01(0.0f, 0.06f, edge);
            float h = 0.25f + 0.55f * step01(-0.15f, 0.9f, t);                       // rises toward the free edge
            h += 0.2f * dome(std::abs(dx), std::max(width, 0.05f)) * (1.0f - t * t); // domed across
            h += p[3] * 0.3f * dome(std::abs(dx), 0.16f) * step01(1.0f, 0.55f, t) * step01(0.0f, 0.3f, t);
            h *= mix(0.55f, 1.0f, step01(0.0f, 0.2f, edge)); // a soft bevelled rim
            if (p[5] > 0.0f) {
                const float ang = std::atan2(dx, dy + 0.25f);
                h -= p[5] * 0.14f * std::pow(0.5f + 0.5f * std::cos(ang * 14.0f), 2.0f) * step01(0.2f, 0.6f, t);
            }
            h *= 0.88f + 0.12f * rnd(wc, wr, seed + 3u);
            out = mix(out, sat(h), cover);
        }
    }
    return out;
}

// Plates divided by grooves (lizard, crocodile, stone-like hide). p0 across, p1 down, p2 groove, p3 dome, p4 grain,
// p5 keel.
float platesH(float x, float y, const float* p, uint32_t seed) {
    const int nx = std::max(2, int(p[0])), ny = std::max(2, int(p[1]));
    float wx = x, wy = y;
    warp(wx, wy, std::max(3, nx / 2), 0.22f / float(nx), seed);
    const Cell c = cells(wx, wy, nx, ny, 0.75f, seed);
    const float body = step01(p[2] * 0.3f, p[2] + 0.06f, c.edge);
    float h = body * mix(1.0f, std::sqrt(sat(c.edge * 2.4f)), p[3]) * (0.75f + 0.25f * c.r(1));
    if (p[5] > 0.0f) h += p[5] * 0.4f * body * dome(std::abs(c.dx + (c.r(2) - 0.5f) * 0.2f), 0.14f) * sat(1.0f - std::abs(c.dy) * 1.6f);
    h += p[4] * 0.18f * fbm(x, y, nx * 3, 3, seed + 8u) * body;
    // Small granules fill the grooves.
    const Cell g = cells(wx, wy, nx * 4, ny * 4, 0.8f, seed + 11u);
    h += (1.0f - body) * 0.14f * dome(g.f1, 0.55f);
    return sat(h);
}

// Diamond scales (snakes). p0 across, p1 groove, p2 keel, p3 dome, p4 irregular, p5 length (scales taller than wide).
float diamondsH(float x, float y, const float* p, uint32_t seed) {
    const int n = std::max(2, int(p[0])), m = std::max(2, int(std::lround(float(n) / std::max(p[5], 0.5f))));
    float wx = x, wy = y;
    warp(wx, wy, 5, p[4] * 0.4f / float(n), seed);
    // A diamond lattice: the two diagonals of an n x m grid.
    const float a = wx * float(n) + wy * float(m), b = wx * float(n) - wy * float(m);
    const float fa = a - std::floor(a) - 0.5f, fb = b - std::floor(b) - 0.5f;
    const float edge = 0.5f - std::max(std::abs(fa), std::abs(fb));
    const float body = step01(p[1] * 0.25f, p[1] + 0.05f, edge);
    const float round = std::sqrt(sat(edge * 2.6f));
    float h = body * mix(0.85f, round, p[3]);
    const float across = (fa + fb) * 0.5f, along = (fa - fb) * 0.5f;
    h += p[2] * 0.35f * body * dome(std::abs(across), 0.11f) * sat(1.0f - std::abs(along) * 2.0f);
    const int ia = int(std::floor(a)), ib = int(std::floor(b));
    h *= 0.85f + 0.15f * rnd(wrapi(ia + ib, 2 * n), wrapi(ia - ib, 2 * m), seed + 4u);
    return sat(h);
}

// Wide belly plates in rows. p0 rows, p1 gap, p2 bow, p3 stagger, p4 grain.
float bellyH(float x, float y, const float* p, uint32_t seed) {
    const int n = std::max(2, int(p[0]));
    const float u = x * 2.0f - 1.0f;
    const float sy = y * float(n) - p[2] * std::cos(kPi * u) * 0.5f + 0.15f * noise(x, y, 4, seed);
    const int row = int(std::floor(sy));
    const float t = sy - float(row);
    float h = step01(0.0f, p[1], t) * (0.45f + 0.55f * step01(0.0f, 0.85f, t)) * step01(1.0f, 0.9f, t);
    if (p[3] > 0.0f) {
        const float joint = fract(x * 2.0f + p[3] * float(wrapi(row, n) % 2));
        h *= step01(0.0f, p[1] * 0.35f, std::min(joint, 1.0f - joint));
    }
    return sat(h + p[4] * 0.12f * fbm(x, y, 20, 3, seed + 3u));
}

// Shell plates with growth rings. p0 plates, p1 groove, p2 rings, p3 ring depth, p4 dome.
float turtleH(float x, float y, const float* p, uint32_t seed) {
    const int n = std::max(2, int(p[0]));
    float wx = x, wy = y;
    warp(wx, wy, 4, 0.1f / float(n), seed);
    const Cell c = cells(wx, wy, n, n, 0.45f, seed);
    const float body = step01(p[1] * 0.3f, p[1] + 0.03f, c.edge);
    // Rings follow the plate's outline: the distance from the border in.
    const float ring = 0.5f + 0.5f * std::cos(kTau * c.edge * p[2] * 2.0f);
    const float inner = step01(0.3f, 0.2f, c.edge);
    float h = body * mix(1.0f, std::sqrt(sat(c.edge * 1.8f)), p[4]);
    h -= body * p[3] * 0.25f * std::pow(1.0f - ring, 3.0f) * (0.4f + 0.6f * inner);
    h += 0.07f * fbm(x, y, 20, 4, seed + 6u) * body;
    return sat(h);
}

// Conical horns and knobs. p0 per side, p1 radius (cells), p2 size variety, p3 sharpness, p4 lean, p5 skin between.
float spikesH(float x, float y, const float* p, uint32_t seed) {
    const int n = std::max(2, int(p[0]));
    const Cell skin = cells(x, y, n * 4, n * 4, 0.8f, seed + 17u);
    const float base = p[5] * step01(0.0f, 0.18f, skin.edge) * 0.8f;
    const float h = scatter(x, y, n, n, 0.6f, 2, seed, [&](float dx, float dy, const float* r) {
        const float rad = p[1] * (1.0f - p[2] * r[0]);
        const float d0 = std::hypot(dx, dy) / std::max(rad, 0.05f);
        if (d0 >= 1.0f) return Mark{};
        const float ly = dy + p[4] * rad * (1.0f - d0);
        const float d = sat(std::hypot(dx, ly) / std::max(rad, 0.05f));
        const float cone = mix(std::sqrt(1.0f - d * d), std::pow(1.0f - d, 1.6f), p[3]);
        return Mark{sat(base * 0.5f * d0 * d0 + cone * (0.7f + 0.3f * r[1])), step01(1.0f, 0.85f, d0)}; // (skin only up its foot)
    }, base);
    return h;
}

} // namespace

const AlphaKind pores{"pores", poresH, {{"Pores across", 4, 40}, {"Size", 0.1f, 0.8f}, {"Size variety", 0, 0.9f}, {"Skin grain", 0, 0.6f}, {"Oval", 0, 1.5f}, {"Clumping", 0, 1}}, true};
const AlphaKind bumps{"bumps", bumpsH, {{"Bumps across", 3, 40}, {"Size", 0.2f, 1.4f}, {"Size variety", 0, 0.9f}, {"Flat top", 0, 1}, {"Irregular", 0, 0.8f}, {"Skin grain", 0, 0.6f}}, true};
const AlphaKind skinWeb{"skin_web", skinWebH, {{"Cells across", 3, 30}, {"Crease width", 0.02f, 0.4f}, {"Fine creases", 0, 1}, {"Warp", 0, 1}, {"Stretch", 0.3f, 3}, {"Plump", 0, 1}}, true};
const AlphaKind wrinkles{"wrinkles", wrinklesH, {{"Lines", 2, 30}, {"Width", 0.05f, 0.6f}, {"Waviness", 0, 2}, {"Breaks", 0, 1}, {"Sharpness", 0, 1}, {"Slant", 0, 2}}, true};
const AlphaKind fan{"fan", fanH, {{"Lines", 2, 14}, {"Spread", 20, 120}, {"Width", 0.02f, 0.12f}, {"Waviness", 0, 0.2f}}, false};
const AlphaKind folds{"folds", foldsH, {{"Folds", 1, 12}, {"Swell", 0.1f, 0.7f}, {"Waviness", 0, 0.8f}, {"Warp", 0, 0.8f}, {"Fine lines", 0, 1}}, true};
const AlphaKind scar{"scar", scarH, {{"Width", 0.03f, 0.3f}, {"Stitches", 0, 10}, {"Raised", 0, 1}, {"Jagged", 0, 1}, {"Puckering", 0, 1}}, false};
const AlphaKind scaleRows{"scale_rows", scaleRowsH, {{"Across", 3, 24}, {"Rows", 4, 30}, {"Pointed", 0, 1}, {"Keel", 0, 1}, {"Irregular", 0, 1}, {"Ribs", 0, 1}}, true};
const AlphaKind plates{"plates", platesH, {{"Across", 2, 30}, {"Down", 2, 30}, {"Groove", 0.02f, 0.25f}, {"Dome", 0, 1}, {"Grain", 0, 1}, {"Keel", 0, 1}}, true};
const AlphaKind diamonds{"diamonds", diamondsH, {{"Across", 3, 24}, {"Groove", 0.02f, 0.2f}, {"Keel", 0, 1}, {"Dome", 0, 1}, {"Irregular", 0, 1}, {"Length", 0.6f, 2.5f}}, true};
const AlphaKind belly{"belly", bellyH, {{"Rows", 2, 16}, {"Gap", 0.05f, 0.4f}, {"Bow", 0, 0.9f}, {"Stagger", 0, 0.5f}, {"Grain", 0, 1}}, true};
const AlphaKind turtle{"turtle", turtleH, {{"Plates", 2, 8}, {"Groove", 0.01f, 0.12f}, {"Rings", 2, 12}, {"Ring depth", 0, 1}, {"Dome", 0, 1}}, true};
const AlphaKind spikes{"spikes", spikesH, {{"Spikes across", 2, 24}, {"Size", 0.3f, 1.6f}, {"Size variety", 0, 0.8f}, {"Sharpness", 0, 1}, {"Lean", -0.8f, 0.8f}, {"Skin", 0, 0.5f}}, true};

} // namespace sf::alphakinds
