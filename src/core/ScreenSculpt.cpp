// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/ScreenSculpt.h"

#include "core/Sculpt.h"
#include "core/ThreadPool.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace sf {

namespace {

constexpr float kLeastFacing = 0.35f; // moving out from a surface seen from the side is far in depth: at most 1 / this
constexpr int kSheetCells = 24;       // from the dab's middle to its edge

// The slope between two neighbours; across a jump only the side that belongs to this surface counts.
float slope(float l, float c, float r, float step) {
    const float a = c - l, b = r - c;
    const float s = std::abs(a) < step && std::abs(b) < step ? (a + b) * 0.5f : std::abs(a) < std::abs(b) ? a : b;
    return std::clamp(s, -30.0f, 30.0f);
}

float ease(float v, float a, float b) {
    const float t = std::clamp((v - a) / (b - a), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

constexpr int kCell = 8;          // the edges' cells, pixels
constexpr int kTile = 32;         // pixels: the tiles lay() finds its dabs by
constexpr float kTogether = 0.3f; // dabs are taken as one up to this share of a whole one
constexpr float kAtEdge = 4.0f;   // pixels a stroke may move the edge itself

void spline(float t, float (&w)[3]) { // t: 0..1 across the middle one
    w[0] = 0.5f * (1.0f - t) * (1.0f - t), w[2] = 0.5f * t * t, w[1] = 1.0f - w[0] - w[2];
}

// What a dab may still add where the stroke has moved by `moved` out of `most`: less and less, never a stop that shows.
float held(float add, float moved, float most) {
    const float used = std::clamp((add < 0.0f ? -moved : moved) / most, 0.0f, 1.0f);
    return std::clamp(moved + add * (1.0f - used * used), -most, most) - moved;
}

} // namespace

void ScreenSculpt::Rect::add(const Rect& o) {
    if (o.empty()) return;
    if (empty()) {
        *this = o;
        return;
    }
    x0 = std::min(x0, o.x0), y0 = std::min(y0, o.y0), x1 = std::max(x1, o.x1), y1 = std::max(y1, o.y1);
}

void ScreenSculpt::clear() {
    dabs_ = 0;
    widest_ = 0.0f;
    laid_.clear();
    changed_ = painted_ = {};
    before_.clear(), shown_.clear(), kept_.clear();
}

bool ScreenSculpt::begin(const View& v, std::span<const float> depth, float radius, bool clay) {
    clear();
    const size_t n = size_t(std::max(v.width, 0)) * size_t(std::max(v.height, 0));
    if (n == 0 || depth.size() < n) return false;
    v_ = v;
    ortho_ = v.proj[3][3] == 1.0f;
    f_ = v.proj[1][1] * 0.5f * float(v.height);
    if (!(f_ > 0.0f)) return false;
    const float a = v.proj[2][2], b = v.proj[3][2];
    const auto distance = [&](float s) { return ortho_ ? (b - (2.0f * s - 1.0f)) / a : b / ((2.0f * s - 1.0f) + a); };
    float nearest = 1.0f;
    for (size_t i = 0; i < n; ++i) nearest = std::min(nearest, depth[i]);
    if (nearest >= 1.0f) return false;
    // (from the nearest thing shown, so the numbers stay small)
    d0_ = distance(nearest);
    z0_.resize(n);
    poolFor(n, [&](size_t from, size_t to) {
        for (size_t i = from; i < to; ++i) {
            if (depth[i] >= 1.0f) z0_[i] = kBackground;
            else z0_[i] = ortho_ ? (d0_ - distance(depth[i])) * f_ : -f_ * std::log(distance(depth[i]) / d0_);
        }
    }, 1 << 14);
    z_ = z0_;
    moved_.assign(n, 0.0f);
    findEdges(std::max(radius, 1.0f));
    return true;
}

void ScreenSculpt::beginOn(const ScreenSculpt& b, float radius, bool clay) {
    clear();
    v_ = b.v_, ortho_ = b.ortho_, f_ = b.f_, d0_ = b.d0_;
    const std::span<const float> moved = b.moved();
    const size_t n = b.z_.size();
    z0_.resize(n), z_.resize(n), before_.resize(n), shown_.resize(n), moved_.resize(n);
    poolFor(n, [&](size_t from, size_t to) {
        for (size_t i = from; i < to; ++i) z0_[i] = z_[i] = b.z_[i], before_[i] = shown_[i] = moved[i], moved_[i] = 0.0f;
    }, 1 << 16);
    findEdges(std::max(radius, 1.0f));
}

bool ScreenSculpt::shows(float x, float y) const {
    return x >= 0.0f && y >= 0.0f && x < float(v_.width) && y < float(v_.height) && z_[size_t(int(y)) * size_t(v_.width) + size_t(int(x))] > kBackground;
}

void ScreenSculpt::findEdges(float radius) {
    const int w = v_.width, h = v_.height, nx = (w + kCell - 1) / kCell, ny = (h + kCell - 1) / kCell;
    edges_ = {nx, ny, std::vector<float>(size_t(nx) * size_t(ny))};
    // Only the picture's border holds a stroke back: what lies beyond it stays where it is, so the stroke fades out before it. A step in depth
    // doesn't: the points behind it take the dabs at their own place and depth (wayAt), so nothing tears, and a stroke held back there would
    // leave a dent where two folds meet, deeper with each pass.
    constexpr float inf = std::numeric_limits<float>::infinity();
    std::vector<float>& far = edges_.most;
    poolFor(far.size(), [&](size_t from, size_t to) {
        for (size_t k = from; k < to; ++k) {
            const int x0 = int(k) % nx * kCell, y0 = int(k) / nx * kCell, x1 = std::min(x0 + kCell, w), y1 = std::min(y0 + kCell, h);
            bool border = false;
            for (int y = y0; y < y1 && !border; ++y)
                for (int x = x0; x < x1 && !border; ++x)
                    border = (x == 0 || y == 0 || x == w - 1 || y == h - 1) && z0_[size_t(y) * size_t(w) + size_t(x)] > kBackground;
            far[k] = border ? 0.0f : inf;
        }
    }, 256);
    if (std::all_of(far.begin(), far.end(), [&](float f) { return f == inf; })) {
        far.clear();
        return;
    }
    const float a = float(kCell), b = a * 1.41421356f;
    const auto reach = [&](int x, int y, int ox, int oy, float d) {
        if (x + ox < 0 || y + oy < 0 || x + ox >= nx || y + oy >= ny) return;
        float& f = far[size_t(y * nx + x)];
        f = std::min(f, far[size_t((y + oy) * nx + x + ox)] + d);
    };
    for (int y = 0; y < ny; ++y)
        for (int x = 0; x < nx; ++x) reach(x, y, -1, 0, a), reach(x, y, 0, -1, a), reach(x, y, -1, -1, b), reach(x, y, 1, -1, b);
    for (int y = ny - 1; y >= 0; --y)
        for (int x = nx - 1; x >= 0; --x) reach(x, y, 1, 0, a), reach(x, y, 0, 1, a), reach(x, y, 1, 1, b), reach(x, y, -1, 1, b);
    for (float& f : far) f = kAtEdge + std::clamp(f - a, 0.0f, 4.0f * radius); // (an edge may lie anywhere in its cell)
    for (int round = 0; round < 2; ++round) {
        const std::vector<float> from = far;
        const auto line = [&](int x, int y) {
            const float* row = &from[size_t(std::clamp(y, 0, ny - 1) * nx)];
            return row[std::max(x - 1, 0)] + 2.0f * row[x] + row[std::min(x + 1, nx - 1)];
        };
        for (int y = 0; y < ny; ++y)
            for (int x = 0; x < nx; ++x) far[size_t(y * nx + x)] = (line(x, y - 1) + 2.0f * line(x, y) + line(x, y + 1)) / 16.0f;
    }
}

// (Both fields are kept in cells of about 8 pixels, and what a stroke leaves follows them: read with straight lines from cell to cell, the
// cells show on the mesh as patches. A quadratic spline over nine of them has no kinks.)
float ScreenSculpt::Edges::at(float x, float y) const {
    const float u = std::clamp(x / float(kCell), 0.0f, float(nx)), v = std::clamp(y / float(kCell), 0.0f, float(ny));
    const int i = std::min(int(u), nx - 1), j = std::min(int(v), ny - 1);
    float a[3], b[3], sum = 0.0f;
    spline(u - float(i), a), spline(v - float(j), b);
    for (int q = 0; q < 3; ++q) {
        const float* row = &most[size_t(std::clamp(j + q - 1, 0, ny - 1) * nx)];
        sum += b[q] * (a[0] * row[std::max(i - 1, 0)] + a[1] * row[i] + a[2] * row[std::min(i + 1, nx - 1)]);
    }
    return sum;
}

float ScreenSculpt::Laid::add(float dx, float dy, float z) const {
    const float dz = z - at;
    const float far = dx * dx + dy * dy + dz * dz;
    if (!(far < r * r)) return 0.0f; // (most of what lies under a stroke is too deep: before anything dear)
    const float t = 1.0f - std::sqrt(far) * invR;
    if (!(t > 0.0f)) return 0.0f;
    const float f = focal == 0.0f ? t * t * (3.0f - 2.0f * t) : brushFalloff(1.0f - t, 1.0f, focal);
    float d;
    if (clay) {
        const float gap = std::min(sign * (plane(dx, dy) - z), deepest);
        if (gap <= 0.0f) return 0.0f;
        d = sign * gap * std::min(f * pull, 1.0f);
    } else {
        d = push * f;
    }
    return sheet ? d * sheet->share(dx + ox, dy + oy, z) : d;
}

std::shared_ptr<const ScreenSculpt::Sheet> ScreenSculpt::sheetUnder(float x, float y, float r, float at, bool clay) const {
    const float cell = std::max(r / float(kSheetCells), 1.0f);
    const int half = int(std::ceil(r / cell)) + 1, n = 2 * half + 1;
    auto s = std::make_shared<Sheet>();
    s->n = n, s->from = -float(half) * cell, s->inv = 1.0f / cell;
    std::vector<float> z(size_t(n * n)), step(size_t(n * n), 1.0e30f);
    for (int j = 0; j < n; ++j)
        for (int i = 0; i < n; ++i) {
            const float px = x + s->from + float(i) * cell, py = y + s->from + float(j) * cell;
            const bool in = px >= 0.0f && py >= 0.0f && px < float(v_.width) && py < float(v_.height);
            z[size_t(j * n + i)] = in ? z_[size_t(int(py)) * size_t(v_.width) + size_t(int(px))] : kBackground;
        }
    const int mid = half * n + half;
    z[size_t(mid)] = at, step[size_t(mid)] = 0.0f;
    // The largest step in depth that can't be avoided on the way from the pen to each cell.
    const float free = 3.0f * cell;
    for (bool again = true; again;) {
        again = false;
        const auto visit = [&](int k, const int (&others)[4]) {
            if (z[size_t(k)] <= kBackground) return;
            for (int o : others) {
                const float way = std::max(step[size_t(k + o)], std::abs(z[size_t(k)] - z[size_t(k + o)]) - free);
                if (way < step[size_t(k)]) step[size_t(k)] = way, again = true;
            }
        };
        for (int j = 1; j < n - 1; ++j)
            for (int i = 1; i < n - 1; ++i) visit(j * n + i, {-1, -n - 1, -n, -n + 1});
        for (int j = n - 2; j >= 1; --j)
            for (int i = n - 2; i >= 1; --i) visit(j * n + i, {1, n - 1, n, n + 1});
    }
    bool whole = true;
    s->cells.resize(size_t(n * n));
    for (int j = 0; j < n; ++j)
        for (int i = 0; i < n; ++i) {
            const size_t k = size_t(j * n + i);
            s->cells[k] = {z[k], 1.0f - (clay ? ease(step[k], 0.25f * r, 0.6f * r) : ease(step[k], 0.04f * r, 0.2f * r))};
            if (i > 0 && j > 0 && i < n - 1 && j < n - 1 && z[k] > kBackground && s->cells[k].y < 1.0f) whole = false;
        }
    if (whole) return nullptr;
    return s;
}

float ScreenSculpt::Sheet::share(float dx, float dy, float z) const {
    const float u = (dx - from) * inv + 0.5f, v = (dy - from) * inv + 0.5f; // (a cell's value belongs to its corner: half a cell on, its middle)
    const int i = std::clamp(int(u), 1, n - 2), j = std::clamp(int(v), 1, n - 2);
    const glm::vec2* c = &cells[size_t((j - 1) * n + i - 1)];
    bool full = true;
    for (int q = 0; q < 3 && full; ++q)
        for (int k = 0; k < 3; ++k) full = full && c[q * n + k].y >= 1.0f;
    if (full) return 1.0f;
    float a[3], b[3], sum = 0.0f, all = 0.0f;
    spline(std::clamp(u - float(i), 0.0f, 1.0f), a), spline(std::clamp(v - float(j), 0.0f, 1.0f), b);
    for (int q = 0; q < 3; ++q)
        for (int k = 0; k < 3; ++k) {
            const glm::vec2 o = c[q * n + k];
            if (o.x <= kBackground) continue; // (it says nothing about the surface before it)
            const float d = (z - o.x) * inv * 0.5f, w = (a[k] * b[q] + 0.001f) / (1.0f + d * d * d * d);
            sum += w * o.y, all += w;
        }
    return all > 0.0f ? sum / all : 1.0f;
}

bool ScreenSculpt::dab(const Dab& asked) {
    Dab d = asked;
    const int w = v_.width, h = v_.height;
    const float r = std::max(d.radius, 1.0f);
    if (!std::isfinite(d.x) || !std::isfinite(d.y) || !std::isfinite(d.strength) || !std::isfinite(r)) return false;
    if (!shows(d.x, d.y)) { // (sliding over an outline: as pickNearCursor does on the mesh)
        float best = r * r;
        const int x0 = std::max(0, int(d.x - r)), y0 = std::max(0, int(d.y - r)), x1 = std::min(w, int(d.x + r) + 1), y1 = std::min(h, int(d.y + r) + 1);
        for (int y = y0; y < y1; ++y) {
            const float dy = float(y) + 0.5f - asked.y;
            if (dy * dy >= best) continue;
            for (int x = x0; x < x1; ++x) {
                const float dx = float(x) + 0.5f - asked.x, far = dx * dx + dy * dy;
                if (far < best && z_[size_t(y) * size_t(w) + size_t(x)] > kBackground) best = far, d.x = float(x) + 0.5f, d.y = float(y) + 0.5f;
            }
        }
        if (!shows(d.x, d.y)) return false;
    }
    const float at = z_[size_t(int(d.y)) * size_t(w) + size_t(int(d.x))];
    Laid l;
    l.clay = d.clay, l.x = d.x, l.y = d.y, l.r = r, l.at = at, l.invR = 1.0f / r, l.focal = d.focal, l.share = d.share;
    // Standard is a plain ball, as on the mesh: all that lies in it moves, whichever sheet it is on. (Kept to the sheet under the pen, its hold
    // on what lies behind a rim changed from cell to cell: stairs on the mesh.) Clay fills up to a plane and needs to know which sheet.
    if (d.clay) l.sheet = sheetUnder(d.x, d.y, r, at, true);
    // The mean surface under the brush: how far it leans from the line of sight, and for Clay its height.
    // (Clay weighs all of it by the brush's falloff, as on the mesh; Standard needs only the direction.)
    const float reach = d.clay ? r : r * 0.5f, inv = 1.0f / (reach * reach);
    const int step = std::max(1, int(reach / 12.0f)), count = int(reach / float(step)), cx = int(d.x), cy = int(d.y);
    const auto get = [&](int x, int y) { return z_[size_t(std::clamp(y, 0, h - 1)) * size_t(w) + size_t(std::clamp(x, 0, w - 1))]; };
    float sum = 0.0f, sz = 0.0f, gx = 0.0f, gy = 0.0f, mx = 0.0f, my = 0.0f;
    float xx = 0.0f, xy = 0.0f, yy = 0.0f, xz = 0.0f, yz = 0.0f;
    for (int j = -count; j <= count; ++j)
        for (int i = -count; i <= count; ++i) {
            const int px = cx + i * step, py = cy + j * step;
            if (px < 0 || py < 0 || px >= w || py >= h) continue;
            const float dx = float(px) + 0.5f - d.x, dy = float(py) + 0.5f - d.y, c = get(px, py); // (from the pen's exact place, not its pixel's)
            const float far = (dx * dx + dy * dy + (c - at) * (c - at)) * inv;
            float weight = d.clay ? (far < 1.0f ? brushFalloff(std::sqrt(far), 1.0f, d.focal) : 0.0f) : 1.0f - far;
            if (!(weight > 0.0f)) continue;
            if (l.sheet) weight *= l.sheet->share(dx, dy, c);
            const float jump = 4.0f * float(step);
            sum += weight, sz += weight * c;
            mx += weight * dx, my += weight * dy;
            xx += weight * dx * dx, xy += weight * dx * dy, yy += weight * dy * dy, xz += weight * dx * (c - at), yz += weight * dy * (c - at);
            gx += weight * slope(get(px - step, py), c, get(px + step, py), jump) / float(step);
            gy += weight * slope(get(px, py - step), c, get(px, py + step), jump) / float(step);
        }
    if (!(sum > 0.0f)) return false;
    l.sx = gx / sum, l.sy = gy / sum;
    float lean = l.sx * l.sx + l.sy * l.sy;
    if (!d.clay) {
        // The slopes leave the jumps in depth out, and of folds that lean the picture shows one side only: level ground under them would count as
        // a steep hillside, each dab lifting it up to 1 / kLeastFacing too far. The plane through the same pixels knows the jumps: the flatter one.
        const float ax = mx / sum, ay = my / sum, az = sz / sum - at;
        const float cxx = xx / sum - ax * ax, cxy = xy / sum - ax * ay, cyy = yy / sum - ay * ay, cxz = xz / sum - ax * az, cyz = yz / sum - ay * az;
        const float det = cxx * cyy - cxy * cxy;
        if (det > 1e-3f * cxx * cyy && det > 0.0f) {
            const float px = (cxz * cyy - cyz * cxy) / det, py = (cyz * cxx - cxz * cxy) / det;
            lean = std::min(lean, px * px + py * py);
        }
    }
    const float facing = std::max(1.0f / std::sqrt(1.0f + lean), kLeastFacing);
    const float strength = std::clamp(d.strength, 0.0f, 1.0f);
    l.sign = d.invert ? -1.0f : 1.0f;
    l.push = l.sign * strength * r * 0.06f / facing * d.share; // (as the Standard brush: PlaneKernel::offsetWith)
    // Clay (clayPlaneAt): a plane a little above the mean, never below the surface under the pen; the higher that is, the less
    // the dab pulls, so that it lifts its middle on a round form by what it does on a flat one.
    if (d.clay) l.at += l.sx * (d.x - std::floor(d.x) - 0.5f) + l.sy * (d.y - std::floor(d.y) - 0.5f); // (the pen is beside its pixel's middle: a ring per dab on a steep side)
    const float standoff = r * 0.05f * strength / facing, z0 = (sz - l.sx * mx - l.sy * my) / sum;
    const float up = std::max(standoff, l.sign * (l.at - z0));
    l.base = z0 + l.sign * up;
    l.deepest = 0.35f * r;
    l.pull = clayPull(strength) * (up > 1e-6f ? standoff / up : 1.0f) * d.share;

    // (No stroke moves anything by more than its radius.)
    l.held = !edges_.most.empty() && edges_.at(d.x, d.y) <= r + r * 1.1f + 2.0f * float(kCell);

    laid_.push_back(l);
    if (d.clay && kept_.empty()) kept_.assign(z_.size(), 1.0f);
    Rect box{std::max(0, int(std::floor(d.x - r))), std::max(0, int(std::floor(d.y - r))), std::min(w, int(std::ceil(d.x + r)) + 1),
             std::min(h, int(std::ceil(d.y + r)) + 1)};
    poolFor(size_t(box.y1 - box.y0), [&](size_t from, size_t to) {
        for (int y = box.y0 + int(from); y < box.y0 + int(to); ++y) {
            const float dy = float(y) + 0.5f - d.y, half = std::sqrt(std::max(0.0f, r * r - dy * dy));
            const int a = std::max(box.x0, int(std::floor(d.x - half))), b = std::min(box.x1, int(std::ceil(d.x + half)) + 1);
            float* z = &z_[size_t(y) * size_t(w)];
            const float* z0r = &z0_[size_t(y) * size_t(w)];
            float* m = &moved_[size_t(y) * size_t(w)];
            float* all = shown_.empty() ? nullptr : &shown_[size_t(y) * size_t(w)];
            const float* was = shown_.empty() ? nullptr : &before_[size_t(y) * size_t(w)];
            float* kept = d.clay ? &kept_[size_t(y) * size_t(w)] : nullptr;
            for (int x = a; x < b; ++x) {
                if (z[x] <= kBackground) continue;
                float add = l.add(float(x) + 0.5f - d.x, dy, z[x]);
                if (add == 0.0f) continue;
                if (l.held) add = held(add, z[x] - z0r[x], edges_.at(float(x) + 0.5f, float(y) + 0.5f));
                if (kept)
                    if (const float gap = l.plane(float(x) + 0.5f - d.x, dy) - z[x]; gap * add > 0.0f) kept[x] *= 1.0f - std::min(add / gap, 1.0f);
                z[x] += add;
                m[x] = z[x] - z0r[x];
                if (all) all[x] = was[x] + m[x];
            }
        }
    }, 16);
    changed_.add(box);
    painted_.add(box);
    ++dabs_;
    widest_ = std::max(widest_, r);
    return true;
}

ScreenSculpt::Together ScreenSculpt::together() const {
    Together t;
    for (size_t i = 0; i < laid_.size();) {
        const Laid& a = laid_[i];
        size_t end = i + 1;
        float share = a.share;
        if (!a.clay) // (Clay fills up to a plane: its dabs don't add up)
            for (; end < laid_.size(); ++end) {
                const Laid& b = laid_[end];
                const float dx = b.x - a.x, dy = b.y - a.y;
                if (b.clay || b.sign != a.sign || b.focal != a.focal || share + b.share > kTogether || std::abs(b.r - a.r) > 0.05f * a.r || dx * dx + dy * dy > 0.01f * a.r * a.r) break;
                share += b.share;
            }
        Laid l = laid_[i + (end - i) / 2]; // (its sheet stands for all of them)
        if (end - i > 1) {
            float x = 0, y = 0, r = 0, at = 0, push = 0;
            for (size_t k = i; k < end; ++k) {
                const Laid& b = laid_[k];
                x += b.x * b.push, y += b.y * b.push, r += b.r * b.push, at += b.at * b.push, push += b.push;
                l.held |= b.held;
            }
            if (push != 0.0f) x /= push, y /= push, r /= push, at /= push, l.ox = x - l.x, l.oy = y - l.y, l.x = x, l.y = y, l.r = r, l.invR = 1.0f / r, l.at = at;
            l.push = push, l.share = share;
        }
        t.dabs.push_back(std::move(l));
        i = end;
    }
    t.nx = (v_.width + kTile - 1) / kTile;
    const int ny = (v_.height + kTile - 1) / kTile;
    t.first.push_back(0);
    for (int j = 0; j < ny; ++j)
        for (int i = 0; i < t.nx; ++i) {
            for (size_t k = 0; k < t.dabs.size(); ++k) {
                const Laid& l = t.dabs[k];
                const float dx = l.x - std::clamp(l.x, float(i * kTile), float((i + 1) * kTile)), dy = l.y - std::clamp(l.y, float(j * kTile), float((j + 1) * kTile));
                if (dx * dx + dy * dy < l.r * l.r) t.at.push_back(uint32_t(k));
            }
            t.first.push_back(uint32_t(t.at.size()));
        }
    return t;
}

// As dab() moves a pixel, dab after dab, but at the point's own place and depth: read from the pixels instead, their grid shows on the mesh.
float ScreenSculpt::wayAt(const Together& t, float x, float y, float z) const {
    const float z0 = z;
    float most = -1.0f;
    const size_t tile = size_t(int(y) / kTile) * size_t(t.nx) + size_t(int(x) / kTile);
    for (uint32_t k = t.first[tile]; k < t.first[tile + 1]; ++k) {
        const Laid& l = t.dabs[t.at[k]];
        float add = l.add(x - l.x, y - l.y, z);
        if (add == 0.0f) continue;
        if (l.held) {
            if (most < 0.0f) most = edges_.at(x, y);
            add = held(add, z - z0, most);
        }
        z += add;
    }
    return z - z0;
}

ScreenSculpt::Rect ScreenSculpt::takeChanged() {
    const Rect r = changed_;
    changed_ = {};
    return r;
}

} // namespace sf
