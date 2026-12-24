// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Fabric, leather, hard surface and noise fields.
#include "core/AlphaKinds.h"

#include "core/AlphaKit.h"

#include <array>

namespace sf::alphakinds {

using namespace alphakit;

namespace {

// ---------------------------------------------------------------------------
// Fabric and leather
// ---------------------------------------------------------------------------

// Woven threads. p0 threads, p1 warp over, p2 weft over (warp under), p3 step per row, p4 threads grouped, p5 slub.
float weaveH(float x, float y, const float* p, uint32_t seed) {
    const int over = std::max(1, int(p[1])), under = std::max(1, int(p[2])), group = std::max(1, int(p[4]));
    const int cycle = (over + under) * group;
    const int n = std::max(cycle, int(p[0]) / cycle * cycle); // whole repeats, so it tiles
    const float wx = x + 0.3f / float(n) * noise(x, y, 3, 3, seed), wy = y + 0.3f / float(n) * noise(x, y, 3, 3, seed + 1u);
    const float sx = wx * float(n), sy = wy * float(n);
    const int ix = int(std::floor(sx)), iy = int(std::floor(sy));
    const float fx = sx - float(ix), fy = sy - float(iy);
    auto warpUp = [&](int cx, int cy) { return wrapi(cx / group + (cy / group) * int(p[3]), over + under) < over; };
    const int cx = wrapi(ix, n), cy = wrapi(iy, n);
    // Slubs: threads of uneven thickness along their length.
    const float thickW = 1.0f + p[5] * 0.6f * noise(x, float(cx) / float(n), 2, n, seed + 2u);
    const float thickF = 1.0f + p[5] * 0.6f * noise(float(cy) / float(n), y, n, 2, seed + 3u);
    const float acrossW = dome(std::abs(fx - 0.5f), 0.54f * thickW), acrossF = dome(std::abs(fy - 0.5f), 0.54f * thickF);
    // How far the thread on top dips where it goes under again, along its own run.
    auto run = [&](bool warpThread) {
        const bool up = warpThread ? warpUp(cx, cy) : !warpUp(cx, cy);
        const float t = warpThread ? fy : fx;
        const bool prev = warpThread ? warpUp(cx, wrapi(cy - 1, n)) : !warpUp(wrapi(cx - 1, n), cy);
        const bool next = warpThread ? warpUp(cx, wrapi(cy + 1, n)) : !warpUp(wrapi(cx + 1, n), cy);
        const float a = up ? (prev ? 1.0f : 0.35f) : (prev ? 0.35f : 0.0f);
        const float b = up ? (next ? 1.0f : 0.35f) : (next ? 0.35f : 0.0f);
        const float mid = up ? 1.0f : 0.0f;
        return t < 0.5f ? mix(a, mid, step01(0.0f, 0.5f, t)) : mix(mid, b, step01(0.5f, 1.0f, t));
    };
    const float hw = acrossW * (0.3f + 0.7f * run(true)), hf = acrossF * (0.3f + 0.7f * run(false));
    const float fibre = 0.07f * noise(x, y, n * 8, n * 2, seed + 5u) * (hw > hf ? 1.0f : -1.0f);
    return sat(std::max(hw, hf) + fibre);
}

// Knitted loops. p0 stitches across, p1 rows, p2 yarn thickness, p3 ply twist, p4 pattern (0 stockinette, 1 rib,
// 2 garter, 3 seed), p5 irregular.
float knitH(float x, float y, const float* p, uint32_t seed) {
    const int cols = std::max(2, int(p[0])) & ~1, rows = std::max(2, int(p[1])) & ~1;
    const float wx = x + p[5] * 0.3f / float(cols) * noise(x, y, 4, 4, seed);
    const float wy = y + p[5] * 0.3f / float(rows) * noise(x, y, 4, 4, seed + 1u);
    const float sx = wx * float(cols), sy = wy * float(rows);
    const int ix = int(std::floor(sx)), iy = int(std::floor(sy));
    float best = 0.0f;
    for (int dy = -1; dy <= 1; ++dy)
        for (int dx = -1; dx <= 1; ++dx) {
            const int cx = wrapi(ix + dx, cols), cy = wrapi(iy + dy, rows);
            const int mode = int(p[4]);
            const bool purl = mode == 1 ? (cx % 4) >= 2 : mode == 2 ? (cy % 2) == 1 : mode == 3 ? ((cx + cy) % 2) == 1 : false;
            const float lx = sx - float(ix + dx) - 0.5f, ly = sy - float(iy + dy) - 0.5f;
            float h, t;
            if (purl) { // a bump lying sideways
                const float by = ly - 0.2f * std::cos(lx * kPi * 1.6f) + 0.1f;
                h = dome(sdSegment(lx, by, -0.34f, 0.0f, 0.34f, 0.0f), p[2] * 0.5f) * 0.8f;
                t = lx * 3.0f + by * 5.0f;
            } else { // the two plump legs of a V, each reaching into the rows above and below
                h = 0.0f;
                t = 0.0f;
                for (float side : {-1.0f, 1.0f}) {
                    float ex = lx - side * 0.23f, ey = ly;
                    rotate(ex, ey, side * 0.42f);
                    const float leg = dome(std::hypot(ex / (p[2] * 0.42f), ey / 0.78f), 1.0f);
                    if (leg > h) h = leg, t = ex * 5.0f * side + ey * 3.0f;
                }
            }
            h *= 1.0f - p[3] * 0.35f * std::pow(0.5f + 0.5f * std::cos(t * kTau * 1.4f), 2.0f);
            best = std::max(best, h);
        }
    return sat(best);
}

// Cable knit: twisting ropes on a purled ground. p0 cables, p1 twists, p2 width, p3 ground.
float cableH(float x, float y, const float* p, uint32_t seed) {
    const int n = std::max(1, int(p[0]));
    const float sx = x * float(n);
    const float lx = sx - std::floor(sx) - 0.5f;
    const float phase = y * std::max(1.0f, std::floor(p[1])) * kTau;
    float h = 0.0f;
    float top = -2.0f;
    const Cell g = cells(x, y, 36, 44, 0.3f, seed);
    const float ground = p[3] * 0.3f * dome(std::hypot(g.dx, g.dy * 1.4f), 0.75f);
    for (int s = 0; s < 2; ++s) {
        const float c = 0.2f * std::sin(phase + float(s) * kPi), z = std::cos(phase + float(s) * kPi);
        const float d = std::abs(lx - c);
        const float w = p[2] * 0.5f;
        if (d < w && z > top) {
            const float ply = 0.85f + 0.15f * std::cos(((lx - c) * 14.0f + y * float(n) * 50.0f));
            h = dome(d, w) * (0.72f + 0.28f * z) * ply;
            top = z;
        }
    }
    const float rail = dome(std::abs(std::abs(lx) - 0.44f), 0.06f) * 0.6f * (0.7f + 0.3f * std::abs(std::sin(y * 44.0f * kPi)));
    return sat(std::max({h, rail, ground}));
}

// Pebbled hide. p0 pebbles, p1 groove, p2 big creases, p3 crease depth, p4 grain, p5 stretch.
float leatherH(float x, float y, const float* p, uint32_t seed) {
    const int n = std::max(3, int(p[0])), ny = std::max(3, int(std::lround(float(n) * p[5])));
    float wx = x, wy = y;
    warp(wx, wy, n / 2, 0.6f / float(n), seed);
    const Cell c = cells(wx, wy, n, ny, 0.9f, seed + 1u);
    float h = step01(-p[1], p[1] * 2.0f, c.edge) * (0.25f * std::sqrt(sat(c.edge * 2.0f)) + 0.65f * dome(c.f1, 1.05f) + 0.1f * c.r(1)); // plump pebbles
    if (p[3] > 0.0f) {
        const int m = std::max(2, int(p[2]));
        const Cell b = cells(wx, wy, m, m, 1.0f, seed + 9u);
        h *= 1.0f - p[3] * (1.0f - step01(0.0f, 0.1f, b.edge)) * (0.5f + 0.5f * step01(-0.4f, 0.4f, noise(x, y, 3, seed + 10u)));
    }
    return sat(h + p[4] * 0.14f * fbm(x, y, n * 3, 3, seed + 3u));
}

// Open net. p0 squares, p1 cord, p2 diagonal, p3 knots.
float meshH(float x, float y, const float* p, uint32_t seed) {
    const int n = std::max(2, int(p[0]));
    float a = x * float(n), b = y * float(n);
    if (p[2] > 0.5f) a = (x + y) * float(n), b = (x - y) * float(n);
    a += 0.06f * noise(x, y, 5, 5, seed);
    b += 0.06f * noise(x, y, 5, 5, seed + 1u);
    const float da = std::abs(a - std::floor(a + 0.5f)), db = std::abs(b - std::floor(b + 0.5f));
    const float over = wrapi(int(std::floor(a + 0.5f)) + int(std::floor(b + 0.5f)), 2) ? 0.15f : -0.15f;
    float h = std::max(dome(da, p[1] * 0.5f) * (0.75f - over), dome(db, p[1] * 0.5f) * (0.75f + over));
    h = std::max(h, p[3] * dome(std::hypot(da, db), p[1] * 0.85f));
    return sat(h);
}

// Puffed quilting with stitched seams. p0 pads, p1 diamonds, p2 puff, p3 stitches, p4 wrinkles.
float quiltH(float x, float y, const float* p, uint32_t seed) {
    const int n = std::max(1, int(p[0]));
    float a = x * float(n), b = y * float(n);
    if (p[1] > 0.5f) a = (x + y) * float(n), b = (x - y) * float(n);
    const float fa = a - std::floor(a), fb = b - std::floor(b);
    const float puff = std::pow(std::abs(std::sin(kPi * fa) * std::sin(kPi * fb)), mix(0.8f, 0.25f, p[2]));
    const float da = std::min(fa, 1.0f - fa), db = std::min(fb, 1.0f - fb);
    const float s = float(std::max(0, int(p[3])));
    float stitch = 0.0f;
    if (s > 0.0f) {
        if (da < 0.06f) stitch = dome(std::abs(da - 0.035f), 0.02f) * step01(0.0f, 0.35f, std::sin(b * s * kTau));
        if (db < 0.06f) stitch = std::max(stitch, dome(std::abs(db - 0.035f), 0.02f) * step01(0.0f, 0.35f, std::sin(a * s * kTau)));
    }
    const float wr = p[4] * 0.12f * fbm(x, y, n * 4, 3, seed) * (1.0f - std::min(da, db) * 2.0f);
    return sat(0.08f + 0.9f * puff + 0.45f * stitch + wr);
}

// Corduroy ribs. p0 ribs, p1 gap, p2 fuzz, p3 wander.
float ribsH(float x, float y, const float* p, uint32_t seed) {
    const int n = std::max(2, int(p[0]));
    const float t = fract(x * float(n) + p[3] * noise(x, y, 3, 2, seed));
    const float rib = dome(std::abs(t - 0.5f), 0.5f - p[1] * 0.5f);
    const float fuzz = p[2] * (0.3f * noise(x, y, n * 14, 40, seed + 2u) + 0.2f * noise(x, y, n * 5, 120, seed + 3u));
    return sat(rib * (0.85f + fuzz) + 0.04f);
}

// ---------------------------------------------------------------------------
// Hard surface
// ---------------------------------------------------------------------------

// A grid of plates. p0 across, p1 down, p2 groove, p3 bevel, p4 row offset, p5 corner screws.
float panelsH(float x, float y, const float* p, uint32_t seed) {
    const int nx = std::max(1, int(p[0])), ny = std::max(1, int(p[1]));
    const int row = int(std::floor(y * float(ny)));
    const float sx = x * float(nx) + p[4] * float(wrapi(row, 2));
    const float fx = sx - std::floor(sx), fy = y * float(ny) - float(row);
    const float cw = 1.0f / float(nx), ch = 1.0f / float(ny);
    const float d = std::min(std::min(fx, 1.0f - fx) * cw, std::min(fy, 1.0f - fy) * ch); // to the border, in the square
    const float groove = p[2] * 0.5f * std::min(cw, ch);
    float h = step01(groove * 0.7f, groove + p[3] * 0.25f * std::min(cw, ch) + 0.002f, d);
    h *= 0.93f + 0.07f * rnd(wrapi(int(std::floor(sx)), nx), wrapi(row, ny), seed);
    if (p[5] > 0.0f) {
        const float inset = groove * std::max(1.0f / cw, 1.0f / ch) + 0.14f;
        const float ux = (std::min(fx, 1.0f - fx) - inset * (ch < cw ? ch / cw : 1.0f)) * cw;
        const float uy = (std::min(fy, 1.0f - fy) - inset * (cw < ch ? cw / ch : 1.0f)) * ch;
        const float r = p[5] * 0.075f * std::min(cw, ch), dd = std::hypot(ux, uy);
        if (dd < r * 1.5f) h = mix(h, 0.45f + 0.55f * dome(dd, r), step01(r * 1.5f, r * 1.3f, dd));
    }
    return sat(h * 0.9f);
}

// Random machine plating: rectangles split again and again. p0 splits, p1 groove, p2 height variety, p3 details.
float greebleH(float x, float y, const float* p, uint32_t seed) {
    float x0 = 0, y0 = 0, w = 1, h = 1;
    uint32_t id = seed;
    const int splits = std::clamp(int(p[0]), 1, 7);
    for (int i = 0; i < splits; ++i) {
        const float cut = 0.3f + 0.4f * rnd(int(id), i, seed + 1u);
        const bool across = w / h > 1.0f ? true : h / w > 1.0f ? false : (hash(int(id), i, seed + 2u) & 1u) != 0;
        if (i > 2 && rnd(int(id), i, seed + 3u) < 0.18f) break; // some stay large
        if (across) {
            const float m = x0 + w * cut;
            if (x < m) w *= cut, id = hash(int(id), 1, seed);
            else w *= 1.0f - cut, x0 = m, id = hash(int(id), 2, seed);
        } else {
            const float m = y0 + h * cut;
            if (y < m) h *= cut, id = hash(int(id), 3, seed);
            else h *= 1.0f - cut, y0 = m, id = hash(int(id), 4, seed);
        }
    }
    const float lx = x - x0, ly = y - y0;
    const float edge = std::min({lx, w - lx, ly, h - ly});
    float out = step01(p[1] * 0.02f, p[1] * 0.02f + 0.006f, edge) * (0.62f - p[2] * 0.4f * rnd(int(id), 9, seed));
    const float kind = rnd(int(id), 10, seed);
    const float cx = lx - w * 0.5f, cy = ly - h * 0.5f, m = std::min(w, h);
    if (kind < p[3] * 0.25f) { // a hatch
        out = std::max(out, 0.85f * fill(sdBox(cx, cy, w * 0.28f, h * 0.28f, m * 0.08f), 0.006f));
    } else if (kind < p[3] * 0.5f) { // slots
        const bool wide = w > h;
        const float t = fract((wide ? lx : ly) / std::max(m * 0.16f, 0.01f));
        const float area = step01(0.02f, -0.02f, sdBox(cx, cy, w * 0.34f, h * 0.34f) * 10.0f);
        out = mix(out, out * step01(0.3f, 0.45f, std::abs(t - 0.5f) * 2.0f) + 0.05f, area);
    } else if (kind < p[3] * 0.75f) { // a boss with a screw
        const float d = std::hypot(cx, cy);
        out = std::max(out, (0.65f + 0.35f * step01(m * 0.04f, m * 0.07f, d)) * fill(d - m * 0.24f, 0.006f));
    } else if (kind < p[3]) { // a raised strip
        out = std::max(out, 0.9f * fill(sdBox(cx, cy, w > h ? w * 0.38f : w * 0.08f, w > h ? h * 0.08f : h * 0.38f, m * 0.04f), 0.006f));
    }
    return sat(out);
}

// Fastener heads in a grid (1 x 1: a stamp). p0 kind (0 rivet, 1 flat rivet, 2 hex bolt, 3 socket, 4 cross, 5 slot,
// 6 star, 7 stud on washer), p1 across, p2 down, p3 size, p4 washer.
float fastenersH(float x, float y, const float* p, uint32_t) {
    const int nx = std::max(1, int(p[1])), ny = std::max(1, int(p[2]));
    const float fx = fract(x * float(nx)) - 0.5f, fy = fract(y * float(ny)) - 0.5f;
    const float m = 1.0f / float(std::max(nx, ny)); // a cell's short side: heads stay round in oblong cells
    const float u = fx * 2.0f / (float(nx) * m), v = -fy * 2.0f / (float(ny) * m);
    const float s = p[3], r = std::hypot(u, v) / s;
    const float soft = 0.025f * std::max(nx, ny);
    const int kind = int(p[0]);
    float washer = 0.0f;
    if (p[4] > 0.0f) washer = 0.38f * fill(std::hypot(u, v) - std::min(s * 1.4f, 0.96f), soft) * p[4];
    if (kind == 0) return std::max(washer, r < 1.0f ? mix(p[4] * 0.38f, 1.0f, std::sqrt(1.0f - r * r)) : 0.0f);
    if (kind == 1) return std::max(washer, fill((r - 1.0f) * s, soft) * (0.75f + 0.25f * step01(1.0f, 0.55f, r)) - 0.18f * dome(std::abs(r - 0.6f), 0.08f));
    if (kind == 2 || kind == 7) {
        const float d = kind == 2 ? sdNgon(u, v, 6, s) : std::hypot(u, v) - s;
        float h = fill(d, soft) * (0.86f + 0.14f * step01(1.0f, 0.5f, r));
        if (kind == 7) h *= 0.75f + 0.25f * step01(0.35f, 0.42f, r);
        return std::max(washer, h);
    }
    float h = fill((r - 1.0f) * s, soft) * (0.7f + 0.3f * std::sqrt(sat(1.0f - r * r * 0.7f)));
    float hole = 1e9f;
    if (kind == 3) hole = sdNgon(u, v, 6, s * 0.5f);
    else if (kind == 4) hole = std::min(sdBox(u, v, s * 0.6f, s * 0.11f, s * 0.05f), sdBox(u, v, s * 0.11f, s * 0.6f, s * 0.05f));
    else if (kind == 5) hole = sdBox(u * 0.866f + v * 0.5f, v * 0.866f - u * 0.5f, s * 1.1f, s * 0.13f);
    else if (kind == 6) hole = sdStar(u, v, 6, s * 0.58f, 0.68f);
    h *= 1.0f - 0.75f * fill(hole, soft);
    return std::max(washer, sat(h));
}

// Rivets round a circle. p0 count, p1 ring radius, p2 rivet size, p3 band under them.
float rivetRingH(float x, float y, const float* p, uint32_t) {
    const float u = 2 * x - 1, v = 1 - 2 * y;
    const int n = std::max(3, int(p[0]));
    const float seg = kTau / float(n);
    const float a = std::atan2(u, v), r = std::hypot(u, v);
    const float local = a - std::floor(a / seg + 0.5f) * seg;
    const float d = std::hypot(r * std::cos(local) - p[1], r * std::sin(local));
    const float band = p[3] * 0.4f * fill(std::abs(r - p[1]) - p[2] * 1.5f, 0.02f);
    return std::max(band, mix(band, 1.0f, dome(d, p[2])) * step01(p[2] * 1.02f, p[2] * 0.98f, d));
}

// Slots. p0 count, p1 width (of the spacing), p2 length, p3 louvred, p4 frame.
float ventsH(float x, float y, const float* p, uint32_t) {
    const int n = std::max(1, int(p[0]));
    const float u = 2 * x - 1, v = 1 - 2 * y;
    const float area = 0.72f, spacing = 2.0f * area / float(n);
    const float k = std::clamp(std::floor((v + area) / spacing), 0.0f, float(n - 1));
    const float ly = v + area - (k + 0.5f) * spacing;
    const float half = p[1] * spacing * 0.5f;
    const float d = sdBox(u, ly, p[2], half, half);
    float base = 0.62f * fill(sdBox(u, v, 0.94f, 0.94f, 0.14f), 0.025f);
    if (p[4] > 0.0f) base = std::max(base, p[4] * 0.85f * fill(std::abs(sdBox(u, v, 0.88f, 0.88f, 0.12f)) - 0.05f, 0.025f));
    if (d < 0.0f) base = p[3] > 0.0f ? sat(mix(0.95f, 0.05f, sat((ly + half) / (2.0f * half))) ) : 0.05f;
    else if (p[3] > 0.0f && d < 0.02f) base *= 0.9f;
    return base;
}

// Perforated sheet. p0 holes across, p1 hole radius, p2 staggered, p3 sides (0 round), p4 raised rim.
float holesH(float x, float y, const float* p, uint32_t) {
    const int n = std::max(2, int(p[0]));
    const bool stag = p[2] > 0.5f;
    const int ny = stag ? std::max(2, int(std::lround(float(n) * 1.1547f)) & ~1) : n;
    const float sy = y * float(ny);
    float best = 1e9f;
    for (int dy = -1; dy <= 1; ++dy) {
        const int row = int(std::floor(sy)) + dy;
        const float shift = stag && (wrapi(row, ny) & 1) ? 0.5f : 0.0f;
        const float sx = x * float(n) - shift;
        const float lx = sx - std::floor(sx) - 0.5f;
        const float ly = (sy - float(row) - 0.5f) * float(n) / float(ny);
        const float d = int(p[3]) >= 3 ? sdNgon(lx, ly, int(p[3]), p[1]) : std::hypot(lx, ly) - p[1];
        best = std::min(best, d);
    }
    const float sheet = 0.62f + p[4] * 0.38f * dome(std::abs(best - 0.07f), 0.07f);
    return sat(sheet * step01(-0.02f, 0.04f, best));
}

// Hexagons. p0 across, p1 gap, p2 (0 plates, 1 honeycomb walls, 2 domes), p3 height variety.
float hexesH(float x, float y, const float* p, uint32_t seed) {
    const int n = std::max(2, int(p[0]));
    const int m = std::max(2, int(std::lround(float(n) * 0.57735f * 2.0f)) & ~1); // rows of centres
    // Two offset rectangular lattices.
    const float sx = x * float(n), sy = y * float(m) * 0.5f;
    const float hy = float(n) / (float(m) * 0.5f); // a lattice cell's height in cell widths
    auto near = [&](float ox, float oy, float& dx, float& dy, int& gx, int& gy) {
        gx = int(std::floor(sx - ox));
        gy = int(std::floor(sy - oy));
        dx = (sx - ox - float(gx) - 0.5f);
        dy = (sy - oy - float(gy) - 0.5f) * hy;
    };
    float ax, ay, bx, by;
    int agx, agy, bgx, bgy;
    near(0.0f, 0.0f, ax, ay, agx, agy);
    near(0.5f, 0.5f, bx, by, bgx, bgy);
    const bool first = ax * ax + ay * ay < bx * bx + by * by;
    const float dx = std::abs(first ? ax : bx), dy = std::abs(first ? ay : by);
    const float hex = std::max(dx, dx * 0.5f + dy * 0.8660254f); // 0.5 at the border
    const float edge = 0.5f - hex;
    const float var = 1.0f - p[3] * rnd(wrapi(first ? agx : bgx, n) * 2 + (first ? 0 : 1), wrapi(first ? agy : bgy, std::max(1, m / 2)), seed);
    const int mode = int(p[2]);
    if (mode == 1) return 1.0f - step01(p[1] * 0.5f, p[1] * 0.5f + 0.05f, edge);
    const float body = step01(p[1] * 0.3f, p[1] + 0.02f, edge);
    if (mode == 2) return body * std::sqrt(sat(1.0f - std::pow(std::hypot(dx, dy) / 0.56f, 2.0f))) * var;
    return body * var;
}

// Raised lozenges in a checkerboard of two directions. p0 across, p1 length, p2 width.
float checkerPlateH(float x, float y, const float* p, uint32_t) {
    const int n = std::max(2, int(p[0])) & ~1;
    const float sx = x * float(n), sy = y * float(n);
    float best = 0.0f;
    const int ix = int(std::floor(sx)), iy = int(std::floor(sy));
    for (int dy = -1; dy <= 1; ++dy)
        for (int dx = -1; dx <= 1; ++dx) {
            const int cx = ix + dx, cy = iy + dy;
            float lx = sx - float(cx) - 0.5f, ly = sy - float(cy) - 0.5f;
            rotate(lx, ly, (wrapi(cx + cy, 2) ? 1.0f : -1.0f) * kPi / 4.0f);
            const float d = sdSegment(lx, ly, -p[1] * 0.5f, 0.0f, p[1] * 0.5f, 0.0f);
            best = std::max(best, step01(p[2], p[2] * 0.35f, d));
        }
    return 0.12f + 0.88f * best;
}

// Tyre and boot tread. p0 rows, p1 chevron slope, p2 groove, p3 centre groove, p4 blocks across.
float treadH(float x, float y, const float* p, uint32_t) {
    const int n = std::max(2, int(p[0]));
    const float u = x * 2.0f - 1.0f;
    const float t = fract(y * float(n) + p[1] * std::abs(u));
    float h = step01(0.0f, 0.08f, t - p[2] * 0.5f) * step01(0.0f, 0.08f, 1.0f - p[2] * 0.5f - t);
    if (p[3] > 0.0f) h *= step01(p[3] * 0.5f, p[3] * 0.5f + 0.04f, std::abs(u));
    const int across = int(p[4]);
    if (across > 1) {
        const int row = int(std::floor(y * float(n) + p[1] * std::abs(u)));
        const float c = fract(x * float(across) + 0.5f * float(wrapi(row, 2)));
        h *= step01(p[2] * 0.25f, p[2] * 0.25f + 0.04f, std::min(c, 1.0f - c));
    }
    return sat(h);
}

// Knurling. p0 ridges, p1 diamond (else straight), p2 sharpness.
float knurlH(float x, float y, const float* p, uint32_t) {
    const float n = std::floor(std::max(2.0f, p[0]));
    auto ridge = [&](float t) {
        const float tri = 1.0f - std::abs(fract(t) * 2.0f - 1.0f);
        return mix(0.5f - 0.5f * std::cos(kPi * tri), tri, p[2]);
    };
    if (p[1] < 0.5f) return ridge(x * n);
    return std::min(ridge((x + y) * n), ridge((x - y) * n));
}

// Turned metal. p0 ring count, p1 irregular, p2 centre boss. A stamp.
float machinedH(float x, float y, const float* p, uint32_t seed) {
    const float u = 2 * x - 1, v = 1 - 2 * y, r = std::hypot(u, v);
    const float fine = gnoise(r * p[0], 0.5f, 512, 1, seed) * p[1];
    float h = 0.55f + 0.3f * std::sin(r * p[0] * kPi + fine * 3.0f) + 0.15f * fine;
    if (p[2] > 0.0f) h = mix(h, 0.95f * step01(p[2] * 0.35f, p[2] * 0.45f, r), step01(p[2] + 0.02f, p[2] - 0.02f, r));
    return sat(h) * fill(r - 0.94f, 0.03f);
}

// Circuit board traces. p0 cells, p1 track width, p2 pads, p3 chips.
float circuitH(float x, float y, const float* p, uint32_t seed) {
    const int n = std::max(4, int(p[0]));
    const float sx = x * float(n), sy = y * float(n);
    const int ix = int(std::floor(sx)), iy = int(std::floor(sy));
    const float w = p[1] * 0.5f;
    float best = 0.0f;
    for (int dy = -1; dy <= 1; ++dy)
        for (int dx = -1; dx <= 1; ++dx) {
            const int cx = wrapi(ix + dx, n), cy = wrapi(iy + dy, n);
            const float lx = sx - float(ix + dx) - 0.5f, ly = sy - float(iy + dy) - 0.5f;
            const uint32_t h = hash(cx, cy, seed);
            // Each node runs to one neighbour: along, down or at 45 degrees.
            static const int kStep[4][2] = {{1, 0}, {0, 1}, {1, 1}, {1, -1}};
            const int k = int(h % 6u);
            if (k < 4) best = std::max(best, step01(w + 0.04f, w - 0.02f, sdSegment(lx, ly, 0, 0, float(kStep[k][0]), float(kStep[k][1]))) * 0.75f);
            if (rnd(cx, cy, seed + 1u) < p[2]) {
                const float r = std::hypot(lx, ly);
                best = std::max(best, step01(0.3f, 0.26f, r) * step01(0.08f, 0.12f, r));
            }
        }
    if (p[3] > 0.0f) {
        const Cell c = cells(x, y, 3, 3, 0.3f, seed + 7u);
        if (c.r(1) < p[3]) {
            const float hw = 0.2f + 0.14f * c.r(2), hh = 0.12f + 0.14f * c.r(3);
            const float d = sdBox(c.dx, c.dy, hw, hh, 0.02f);
            if (d < 0.0f) best = std::abs(c.dx + hw - 0.08f) < 0.035f && std::abs(c.dy + hh - 0.08f) < 0.035f ? 0.6f : 1.0f;
            else if (d < 0.07f) best = std::fabs(c.dy) < hh - 0.02f && fract(c.dy * 18.0f) < 0.5f ? 0.85f : 0.0f;
        }
    }
    return best;
}

// ---------------------------------------------------------------------------
// Noise
// ---------------------------------------------------------------------------

// p0 scale, p1 octaves, p2 gain, p3 warp, p4 mode (0 smooth, 1 billow, 2 ridged, 3 turbulence, 4 bands), p5 stretch.
float noiseFieldH(float x, float y, const float* p, uint32_t seed) {
    const int f = std::max(1, int(p[0])), oct = std::max(1, int(p[1]));
    const int fy = std::max(1, int(std::lround(float(f) * p[5])));
    float wx = x, wy = y;
    if (p[3] > 0.0f) warp(wx, wy, std::max(1, f / 2 + 1), p[3] / float(f) * 1.5f, seed, 3);
    const int mode = int(p[4]);
    if (mode == 2) return ridged(wx, wy, f, fy, oct, seed, p[2]);
    if (mode == 1 || mode == 3) {
        float sum = 0.0f, amp = 1.0f, norm = 0.0f;
        int a = f, b = fy;
        for (int o = 0; o < oct; ++o) {
            const float n = std::abs(noise(wx + 0.137f * float(o), wy + 0.291f * float(o), a, b, seed + uint32_t(o) * 101u));
            sum += (mode == 1 ? std::sqrt(n) : n) * amp;
            norm += amp;
            amp *= p[2];
            a *= 2;
            b *= 2;
        }
        return mode == 1 ? sum / norm : 1.0f - sum / norm;
    }
    const float v = fbm(wx, wy, f, fy, oct, seed, p[2]);
    if (mode == 4) return 0.5f + 0.5f * std::sin(kTau * (wx * float(f) + v * 1.7f));
    return v;
}

// p0 cells, p1 mode (0 points, 1 bumps, 2 cell borders, 3 flat shards, 4 crystal), p2 jitter, p3 octaves, p4 warp.
float worleyFieldH(float x, float y, const float* p, uint32_t seed) {
    int n = std::max(2, int(p[0]));
    const int mode = int(p[1]), oct = std::max(1, int(p[3]));
    float wx = x, wy = y;
    if (p[4] > 0.0f) warp(wx, wy, n, p[4] / float(n), seed + 3u);
    float sum = 0.0f, amp = 1.0f, norm = 0.0f;
    for (int o = 0; o < oct; ++o) {
        const Cell c = cells(wx, wy, n, n, p[2], seed + uint32_t(o) * 61u);
        float v = 0.0f;
        switch (mode) {
        case 1: v = std::sqrt(sat(1.0f - c.f1 * c.f1)); break;
        case 2: v = step01(0.14f, 0.0f, c.edge); break;
        case 3: v = c.r(1); break;
        case 4: v = sat(c.r(1) + 1.4f * ((c.r(2) - 0.5f) * c.dx + (c.r(3) - 0.5f) * c.dy)); break;
        default: v = sat(c.f1); break;
        }
        sum += v * amp;
        norm += amp;
        amp *= 0.5f;
        n *= 2;
    }
    return sum / norm;
}

// Impact craters. p0 across, p1 size, p2 rim, p3 size variety, p4 rough ground.
float cratersH(float x, float y, const float* p, uint32_t seed) {
    const int n = std::max(1, int(p[0]));
    float wx = x, wy = y;
    warp(wx, wy, n * 3, 0.06f / float(n), seed, 3);
    float h = 0.55f;
    auto layer = [&](int count, uint32_t s, float depth) {
        const float sx = wx * float(count), sy = wy * float(count);
        const int ix = int(std::floor(sx)), iy = int(std::floor(sy));
        for (int dy = -1; dy <= 1; ++dy)
            for (int dx = -1; dx <= 1; ++dx) {
                const int gx = wrapi(ix + dx, count), gy = wrapi(iy + dy, count);
                const float r = p[1] * (1.0f - p[3] * rnd(gx, gy, s + 2u));
                const float d = std::hypot(sx - float(ix + dx) - rnd(gx, gy, s), sy - float(iy + dy) - rnd(gx, gy, s + 1u)) / std::max(r, 0.05f);
                if (d > 1.7f) continue;
                const float bowl = d < 1.0f ? -(1.0f - d * d) : 0.0f;
                const float rim = p[2] * std::exp(-(d - 1.0f) * (d - 1.0f) * 18.0f);
                h += depth * (bowl * 0.45f + rim * 0.4f);
            }
    };
    layer(n, seed, 1.0f);
    layer(n * 3, seed + 20u, 0.45f);
    return h + p[4] * 0.12f * fbm(x, y, n * 6, 4, seed + 9u);
}

// Scattered dots. p0 across, p1 size, p2 size variety, p3 softness, p4 how many are missing.
float speckleH(float x, float y, const float* p, uint32_t seed) {
    const int n = std::max(2, int(p[0]));
    const float sx = x * float(n), sy = y * float(n);
    const int ix = int(std::floor(sx)), iy = int(std::floor(sy));
    float best = 0.0f;
    for (int dy = -1; dy <= 1; ++dy)
        for (int dx = -1; dx <= 1; ++dx) {
            const int gx = wrapi(ix + dx, n), gy = wrapi(iy + dy, n);
            if (rnd(gx, gy, seed + 4u) < p[4]) continue;
            const float r = p[1] * (1.0f - p[2] * rnd(gx, gy, seed + 2u));
            const float d = std::hypot(sx - float(ix + dx) - rnd(gx, gy, seed), sy - float(iy + dy) - rnd(gx, gy, seed + 1u));
            best = std::max(best, step01(r, r * (1.0f - std::max(p[3], 0.1f)), d) * (0.6f + 0.4f * rnd(gx, gy, seed + 3u)));
        }
    return best;
}

// Stepped contour shelves. p0 scale, p1 steps, p2 edge sharpness, p3 warp.
float terracesH(float x, float y, const float* p, uint32_t seed) {
    const int f = std::max(1, int(p[0]));
    float wx = x, wy = y;
    warp(wx, wy, f, p[3] / float(f), seed);
    const float v = sat(fbm(wx, wy, f, 4, seed + 1u) * 0.75f + 0.5f) * std::max(2.0f, p[1]);
    const float t = v - std::floor(v);
    return (std::floor(v) + step01(mix(0.2f, 0.85f, p[2]), 1.0f, t)) / std::max(2.0f, p[1]);
}

} // namespace

const AlphaKind weave{"weave", weaveH, {{"Threads", 4, 80}, {"Over", 1, 4}, {"Under", 1, 4}, {"Step", 0, 4}, {"Grouped", 1, 3}, {"Slub", 0, 1}}, true};
const AlphaKind knit{"knit", knitH, {{"Stitches", 2, 32}, {"Rows", 2, 40}, {"Yarn", 0.2f, 0.8f}, {"Ply twist", 0, 1}, {"Pattern", 0, 3}, {"Irregular", 0, 1}}, true};
const AlphaKind cable{"cable", cableH, {{"Cables", 1, 6}, {"Twists", 1, 8}, {"Width", 0.2f, 0.7f}, {"Ground", 0, 1}}, true};
const AlphaKind leather{"leather", leatherH, {{"Pebbles", 4, 48}, {"Groove", 0.02f, 0.4f}, {"Creases", 2, 8}, {"Crease depth", 0, 1}, {"Grain", 0, 1}, {"Stretch", 0.4f, 2}}, true};
const AlphaKind mesh{"mesh", meshH, {{"Squares", 2, 40}, {"Cord", 0.1f, 0.6f}, {"Diagonal", 0, 1}, {"Knots", 0, 1}}, true};
const AlphaKind quilt{"quilt", quiltH, {{"Pads", 1, 10}, {"Diamonds", 0, 1}, {"Puff", 0, 1}, {"Stitches", 0, 16}, {"Wrinkles", 0, 1}}, true};
const AlphaKind ribs{"ribs", ribsH, {{"Ribs", 4, 40}, {"Gap", 0, 0.6f}, {"Fuzz", 0, 1}, {"Wander", 0, 0.6f}}, true};
const AlphaKind panels{"panels", panelsH, {{"Across", 1, 12}, {"Down", 1, 16}, {"Groove", 0.01f, 0.2f}, {"Bevel", 0, 1}, {"Row offset", 0, 0.5f}, {"Screws", 0, 1}}, false};
const AlphaKind greeble{"greeble", greebleH, {{"Splits", 1, 7}, {"Groove", 0, 1}, {"Height variety", 0, 1}, {"Details", 0, 1}}, true};
const AlphaKind fasteners{"fasteners", fastenersH, {{"Head", 0, 7}, {"Across", 1, 10}, {"Down", 1, 10}, {"Size", 0.2f, 0.95f}, {"Washer", 0, 1}}, false};
const AlphaKind rivetRing{"rivet_ring", rivetRingH, {{"Count", 3, 24}, {"Radius", 0.3f, 0.85f}, {"Size", 0.04f, 0.2f}, {"Band", 0, 1}}, false};
const AlphaKind vents{"vents", ventsH, {{"Slots", 1, 14}, {"Width", 0.2f, 0.8f}, {"Length", 0.2f, 0.75f}, {"Louvred", 0, 1}, {"Frame", 0, 1}}, false};
const AlphaKind holes{"holes", holesH, {{"Across", 2, 24}, {"Hole", 0.1f, 0.48f}, {"Staggered", 0, 1}, {"Sides", 0, 8}, {"Rim", 0, 1}}, false};
const AlphaKind hexes{"hexes", hexesH, {{"Across", 2, 24}, {"Gap", 0.02f, 0.2f}, {"Style", 0, 2}, {"Height variety", 0, 0.9f}}, false};
const AlphaKind checkerPlate{"checker_plate", checkerPlateH, {{"Across", 2, 16}, {"Length", 0.2f, 0.9f}, {"Width", 0.05f, 0.25f}}, false};
const AlphaKind tread{"tread", treadH, {{"Rows", 2, 16}, {"Chevron", -1.5f, 1.5f}, {"Groove", 0.1f, 0.7f}, {"Centre groove", 0, 0.3f}, {"Blocks", 0, 8}}, false};
const AlphaKind knurl{"knurl", knurlH, {{"Ridges", 3, 40}, {"Diamond", 0, 1}, {"Sharpness", 0, 1}}, false};
const AlphaKind machined{"machined", machinedH, {{"Rings", 8, 90}, {"Irregular", 0, 1}, {"Boss", 0, 0.6f}}, false};
const AlphaKind circuit{"circuit", circuitH, {{"Grid", 6, 32}, {"Track", 0.1f, 0.5f}, {"Pads", 0, 0.6f}, {"Chips", 0, 1}}, false};
const AlphaKind noiseField{"noise", noiseFieldH, {{"Scale", 1, 32}, {"Octaves", 1, 7}, {"Gain", 0.3f, 0.8f}, {"Warp", 0, 1}, {"Style", 0, 4}, {"Stretch", 0.1f, 8}}, true};
const AlphaKind worleyField{"worley", worleyFieldH, {{"Cells", 2, 32}, {"Style", 0, 4}, {"Jitter", 0, 1}, {"Octaves", 1, 4}, {"Warp", 0, 1}}, true};
const AlphaKind craters{"craters", cratersH, {{"Across", 1, 10}, {"Size", 0.15f, 0.7f}, {"Rim", 0, 1}, {"Size variety", 0, 0.9f}, {"Rough", 0, 1}}, true};
const AlphaKind speckle{"speckle", speckleH, {{"Across", 3, 80}, {"Size", 0.1f, 0.9f}, {"Size variety", 0, 0.9f}, {"Softness", 0.1f, 1}, {"Missing", 0, 0.9f}}, false};
const AlphaKind terraces{"terraces", terracesH, {{"Scale", 1, 8}, {"Steps", 2, 16}, {"Sharpness", 0, 1}, {"Warp", 0, 1}}, true};

} // namespace sf::alphakinds
