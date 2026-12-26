// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/ScreenSculpt.h"

#include "core/AtomicRef.h"
#include "core/Sculpt.h"
#include "core/ThreadPool.h"

#include <algorithm>
#include <bit>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <limits>

namespace sf {

namespace {

constexpr float kLeastFacing = 0.35f; // moving out from a surface seen from the side is far in depth: at most 1 / this
constexpr float kShown = 4.0f;        // a point this far behind the picture still counts as shown
constexpr float kWall = 12.0f;        // neighbouring pixels further apart in depth: two sheets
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
constexpr float kAtEdge = 4.0f;   // pixels a stroke may move the edge itself
constexpr float kNothing = 1.0e30f;
constexpr float kFollow = 1.6f;   // what isn't shown follows its neighbours: this many pixels along the surface, one less
constexpr uint32_t kNone = 0xffffffffu;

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
    changed_ = painted_ = {};
}

bool ScreenSculpt::begin(const View& v, std::span<const float> depth, float radius) {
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

void ScreenSculpt::findEdges(float radius) {
    const int w = v_.width, h = v_.height, nx = (w + kCell - 1) / kCell, ny = (h + kCell - 1) / kCell;
    edges_ = {nx, ny, std::vector<float>(size_t(nx) * size_t(ny))};
    // A step up to the first (in radii) is a fold the stroke goes over, from the second on an edge.
    const float fold = std::max(0.05f * radius, 6.0f), edge = std::max(0.25f * radius, 12.0f), inf = std::numeric_limits<float>::infinity();
    std::vector<float>& far = edges_.most;
    poolFor(far.size(), [&](size_t from, size_t to) {
        for (size_t k = from; k < to; ++k) {
            const int x0 = int(k) % nx * kCell, y0 = int(k) / nx * kCell;
            float step = 0.0f;
            for (int y = y0; y < std::min(y0 + kCell, h); ++y)
                for (int x = x0; x < std::min(x0 + kCell, w); ++x) {
                    const float c = z0_[size_t(y) * size_t(w) + size_t(x)];
                    const float right = z0_[size_t(y) * size_t(w) + size_t(std::min(x + 1, w - 1))];
                    const float above = z0_[size_t(std::min(y + 1, h - 1)) * size_t(w) + size_t(x)];
                    step = std::max({step, std::abs(c - right), std::abs(c - above)});
                }
            far[k] = step <= fold ? inf : (1.0f - ease(step, fold, edge)) * radius;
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

float ScreenSculpt::Edges::at(float x, float y) const {
    const float u = std::clamp(x / float(kCell) - 0.5f, 0.0f, float(nx - 1)), v = std::clamp(y / float(kCell) - 0.5f, 0.0f, float(ny - 1));
    const int i = std::min(int(u), std::max(nx - 2, 0)), j = std::min(int(v), std::max(ny - 2, 0));
    const float fu = u - float(i), fv = v - float(j);
    const auto get = [&](int a, int b) { return most[size_t(std::min(b, ny - 1) * nx + std::min(a, nx - 1))]; };
    return (get(i, j) * (1.0f - fu) + get(i + 1, j) * fu) * (1.0f - fv) + (get(i, j + 1) * (1.0f - fu) + get(i + 1, j + 1) * fu) * fv;
}

float ScreenSculpt::Laid::add(float dx, float dy, float z) const {
    const float dz = z - at;
    const float t = 1.0f - std::sqrt(dx * dx + dy * dy + dz * dz) * invR;
    if (!(t > 0.0f)) return 0.0f;
    const float f = focal == 0.0f ? t * t * (3.0f - 2.0f * t) : brushFalloff(1.0f - t, 1.0f, focal);
    float d;
    if (clay) {
        const float gap = std::min(sign * (base + sx * dx + sy * dy - z), deepest);
        if (gap <= 0.0f) return 0.0f;
        d = sign * gap * std::min(f * pull, 1.0f);
    } else {
        d = push * f;
    }
    return sheet ? d * sheet->share(dx, dy, z) : d;
}

std::shared_ptr<const ScreenSculpt::Sheet> ScreenSculpt::sheetUnder(float x, float y, float r, float at) const {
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
            s->cells[k] = {z[k], 1.0f - ease(step[k], 0.04f * r, 0.2f * r)};
            if (i > 0 && j > 0 && i < n - 1 && j < n - 1 && z[k] > kBackground && s->cells[k].y < 1.0f) whole = false;
        }
    if (whole) return nullptr;
    return s;
}

float ScreenSculpt::Sheet::share(float dx, float dy, float z) const {
    const float u = (dx - from) * inv, v = (dy - from) * inv;
    const int i = std::clamp(int(u), 0, n - 2), j = std::clamp(int(v), 0, n - 2);
    const glm::vec2 c[4] = {cells[size_t(j * n + i)], cells[size_t(j * n + i + 1)], cells[size_t((j + 1) * n + i)], cells[size_t((j + 1) * n + i + 1)]};
    if (c[0].y >= 1.0f && c[1].y >= 1.0f && c[2].y >= 1.0f && c[3].y >= 1.0f) return 1.0f;
    const float fu = std::clamp(u - float(i), 0.0f, 1.0f), fv = std::clamp(v - float(j), 0.0f, 1.0f);
    const float near[4] = {(1.0f - fu) * (1.0f - fv), fu * (1.0f - fv), (1.0f - fu) * fv, fu * fv};
    float sum = 0.0f, all = 0.0f;
    for (int k = 0; k < 4; ++k) {
        if (c[k].x <= kBackground) continue; // (it says nothing about the surface before it)
        const float d = (z - c[k].x) * inv * 0.5f, w = (near[k] + 0.001f) / (1.0f + d * d * d * d);
        sum += w * c[k].y, all += w;
    }
    return all > 0.0f ? sum / all : 1.0f;
}

bool ScreenSculpt::dab(const Dab& asked) {
    Dab d = asked;
    const int w = v_.width, h = v_.height;
    const float r = std::max(d.radius, 1.0f);
    if (!std::isfinite(d.x) || !std::isfinite(d.y) || !std::isfinite(d.strength) || !std::isfinite(r)) return false;
    const auto shows = [&](float x, float y) { return x >= 0.0f && y >= 0.0f && x < float(w) && y < float(h) && z_[size_t(int(y)) * size_t(w) + size_t(int(x))] > kBackground; };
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
    l.clay = d.clay, l.x = d.x, l.y = d.y, l.r = r, l.at = at, l.invR = 1.0f / r, l.focal = d.focal;
    l.sheet = sheetUnder(d.x, d.y, r, at);
    // The mean surface under the brush: how far it leans from the line of sight, and for Clay its height.
    // (Clay weighs all of it by the brush's falloff, as on the mesh; Standard needs only the direction.)
    const float reach = d.clay ? r : r * 0.5f, inv = 1.0f / (reach * reach);
    const int step = std::max(1, int(reach / 12.0f)), count = int(reach / float(step)), cx = int(d.x), cy = int(d.y);
    const auto get = [&](int x, int y) { return z_[size_t(std::clamp(y, 0, h - 1)) * size_t(w) + size_t(std::clamp(x, 0, w - 1))]; };
    float sum = 0.0f, sz = 0.0f, gx = 0.0f, gy = 0.0f, mx = 0.0f, my = 0.0f;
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
            gx += weight * slope(get(px - step, py), c, get(px + step, py), jump) / float(step);
            gy += weight * slope(get(px, py - step), c, get(px, py + step), jump) / float(step);
        }
    if (!(sum > 0.0f)) return false;
    l.sx = gx / sum, l.sy = gy / sum;
    const float facing = std::max(1.0f / std::sqrt(1.0f + l.sx * l.sx + l.sy * l.sy), kLeastFacing);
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

    Rect box{std::max(0, int(std::floor(d.x - r))), std::max(0, int(std::floor(d.y - r))), std::min(w, int(std::ceil(d.x + r)) + 1),
             std::min(h, int(std::ceil(d.y + r)) + 1)};
    poolFor(size_t(box.y1 - box.y0), [&](size_t from, size_t to) {
        for (int y = box.y0 + int(from); y < box.y0 + int(to); ++y) {
            const float dy = float(y) + 0.5f - d.y, half = std::sqrt(std::max(0.0f, r * r - dy * dy));
            const int a = std::max(box.x0, int(std::floor(d.x - half))), b = std::min(box.x1, int(std::ceil(d.x + half)) + 1);
            float* z = &z_[size_t(y) * size_t(w)];
            const float* z0r = &z0_[size_t(y) * size_t(w)];
            float* m = &moved_[size_t(y) * size_t(w)];
            for (int x = a; x < b; ++x) {
                if (z[x] <= kBackground) continue;
                float add = l.add(float(x) + 0.5f - d.x, dy, z[x]);
                if (add == 0.0f) continue;
                if (l.held) add = held(add, z[x] - z0r[x], edges_.at(float(x) + 0.5f, float(y) + 0.5f));
                z[x] += add;
                m[x] = z[x] - z0r[x];
            }
        }
    }, 16);
    changed_.add(box);
    painted_.add(box);
    ++dabs_;
    return true;
}

ScreenSculpt::Rect ScreenSculpt::takeChanged() {
    const Rect r = changed_;
    changed_ = {};
    return r;
}

void ScreenSculpt::lay(const Mesh& mesh, std::vector<uint32_t>& points, std::vector<glm::vec3>& moves) {
    const std::vector<glm::vec3>& positions = mesh.positions;
    points.clear();
    moves.clear();
    layLog_.clear();
    if (painted_.empty()) return;
    const auto t0 = std::chrono::steady_clock::now();
    const int w = v_.width, h = v_.height;
    const glm::mat4 vp = v_.proj * v_.view;
    const glm::mat4 back = glm::inverse(v_.view);
    const glm::vec3 eye(back[3]);
    // (ortho: one pixel of depth toward the viewer, in the mesh's own units)
    const glm::vec3 toward = glm::vec3(back[2]) / f_;
    const float hw = 0.5f * float(w), hh = 0.5f * float(h);
    // Where a point can move at all: a hidden one takes at most the longest way, less a pixel in kFollow along the surface, so it lies
    // within `reach` of something that moved, in depth too. Per cell of the picture: the deepest that is (as the distance to the
    // eye: a point farther than it stays where it is). It leaves out the far side of the model.
    float longest = 0.0f;
    constexpr int kCell = 8;
    const int cw = (w + kCell - 1) / kCell, ch = (h + kCell - 1) / kCell;
    std::vector<float> deep(size_t(cw) * size_t(ch), kNothing);
    for (int y = painted_.y0; y < painted_.y1; ++y)
        for (int x = painted_.x0; x < painted_.x1; ++x) {
            const size_t at = size_t(y) * size_t(w) + size_t(x);
            if (moved_[at] == 0.0f) continue;
            longest = std::max(longest, std::abs(moved_[at]));
            float& d = deep[size_t(y / kCell) * size_t(cw) + size_t(x / kCell)];
            d = std::min(d, z0_[at]);
        }
    if (longest == 0.0f) return;
    const float reach = (longest * kFollow + 4.0f) * 1.1f;
    {
        const int cells = int(std::ceil(reach / float(kCell))) + 1;
        std::vector<float> across(deep.size());
        const auto least = [&](const std::vector<float>& from, std::vector<float>& to, int n, int step, int lines, int next) {
            for (int l = 0; l < lines; ++l)
                for (int i = 0; i < n; ++i) {
                    float m = kNothing;
                    for (int k = std::max(i - cells, 0); k <= std::min(i + cells, n - 1); ++k) m = std::min(m, from[size_t(l) * size_t(next) + size_t(k) * size_t(step)]);
                    to[size_t(l) * size_t(next) + size_t(i) * size_t(step)] = m;
                }
        };
        least(deep, across, cw, 1, ch, cw);
        least(across, deep, ch, cw, cw, 1);
        for (float& d : deep) {
            if (d == kNothing) d = -kNothing;
            else d = ortho_ ? d0_ - (d - reach) / f_ : d0_ * std::exp(-(d - reach) / f_);
        }
    }
    const glm::vec4 away(-v_.view[0][2], -v_.view[1][2], -v_.view[2][2], -v_.view[3][2]);
    constexpr size_t kPart = 1 << 14;
    constexpr float kUnknown = std::numeric_limits<float>::quiet_NaN();
    std::vector<std::vector<Node>> parts((positions.size() + kPart - 1) / kPart);
    poolFor(positions.size(), [&](size_t from, size_t to) {
        std::vector<Node>& out = parts[from / kPart];
        for (size_t i = from; i < to; ++i) {
            const glm::vec3& p = positions[i];
            const glm::vec4 c = vp * glm::vec4(p, 1.0f);
            if (!(c.w > 0.0f)) continue;
            const float x = (c.x / c.w + 1.0f) * hw, y = (c.y / c.w + 1.0f) * hh;
            if (!(x >= 0.0f && y >= 0.0f && x < float(w) && y < float(h))) continue;
            if (glm::dot(away, glm::vec4(p, 1.0f)) > deep[size_t(int(y) / kCell) * size_t(cw) + size_t(int(x) / kCell)]) continue;
            // Shown: no deeper than what the nine pixels around it show, where they are one sheet; beside a step, one of them must show
            // its own depth (else the rim falls back by the pixel grid's stairs).
            const float z = ortho_ ? ((v_.view * glm::vec4(p, 1.0f)).z + d0_) * f_ : -f_ * std::log(c.w / d0_);
            float lo = 1e30f, hi = -1e30f;
            bool own = false;
            for (int py = std::max(int(y) - 1, 0); py <= std::min(int(y) + 1, h - 1); ++py)
                for (int px = std::max(int(x) - 1, 0); px <= std::min(int(x) + 1, w - 1); ++px) {
                    const float at = z0_[size_t(py) * size_t(w) + size_t(px)];
                    if (at > kBackground) lo = std::min(lo, at), hi = std::max(hi, at), own |= std::abs(at - z) < kShown;
                }
            if (!(lo <= hi) || (hi - lo > kWall ? !own : z < lo - kShown)) {
                out.push_back({uint32_t(i), kUnknown});
                continue;
            }
            // What the pixels around it moved, those at its own depth above all: beside a low fold the next pixel can be the other layer.
            float sum = 0.0f, all = 0.0f;
            for (int py = std::max(int(y) - 1, 0); py <= std::min(int(y) + 1, h - 1); ++py)
                for (int px = std::max(int(x) - 1, 0); px <= std::min(int(x) + 1, w - 1); ++px) {
                    const size_t at = size_t(py) * size_t(w) + size_t(px);
                    if (z0_[at] <= kBackground) continue;
                    const float dx = 1.0f - std::abs(float(px) + 0.5f - x) / 1.5f, dy = 1.0f - std::abs(float(py) + 0.5f - y) / 1.5f;
                    if (!(dx > 0.0f && dy > 0.0f)) continue;
                    const float d = (z - z0_[at]) * 0.5f, near = dx * dy / (1.0f + d * d * d * d);
                    sum += near * moved_[at], all += near;
                }
            if (sum != 0.0f) out.push_back({uint32_t(i), sum / all}); // (one that stays needs no place: see follow)
        }
    }, kPart);
    std::vector<Node> nodes;
    size_t total = 0;
    for (const auto& p : parts) total += p.size();
    nodes.reserve(total);
    for (auto& p : parts) {
        nodes.insert(nodes.end(), p.begin(), p.end());
        std::vector<Node>().swap(p);
    }
    const auto t1 = std::chrono::steady_clock::now();
    follow(mesh, nodes);
    const auto t2 = std::chrono::steady_clock::now();
    char text[256];
    std::snprintf(text, sizeof text, "%zu points under it %.1f, hidden ones %.1f%s", total, std::chrono::duration<double, std::milli>(t1 - t0).count(),
                  std::chrono::duration<double, std::milli>(t2 - t1).count(), layLog_.c_str());
    layLog_ = text;
    points.reserve(total);
    moves.reserve(total);
    for (const Node& n : nodes)
        if (n.way != 0.0f) {
            points.push_back(n.point);
            moves.push_back(ortho_ ? toward * n.way : (positions[n.point] - eye) * std::expm1(-n.way / f_));
        }
}

// The ways of the nodes not shown. Each lies between two bounds that start at its shown neighbours and change by one pixel
// in kFollow along the surface: `low` falls from what moved, `high` rises from what did not. Where a wall is too short for
// both, the way goes evenly from one end to the other.
void ScreenSculpt::follow(const Mesh& mesh, std::vector<Node>& nodes) {
    double sum = 0.0;
    size_t unknown = 0;
    for (const Node& n : nodes)
        if (std::isnan(n.way)) ++unknown;
        else sum += double(n.way);
    if (unknown == 0) return;
    const float sign = sum < 0.0 ? -1.0f : 1.0f; // (one stroke raises or carves: the bounds are for the side it moves most)
    if (slot_.size() != mesh.vertexCount()) slot_.assign(mesh.vertexCount(), kNone);
    poolFor(nodes.size(), [&](size_t b, size_t e) {
        for (size_t k = b; k < e; ++k) slot_[nodes[k].point] = uint32_t(k);
    }, 1 << 14);
    const std::vector<glm::vec3>& P = mesh.positions;
    // (the stroke's own scale is enough: a pixel's width where the point is)
    const glm::vec4 depth(v_.view[0][2], v_.view[1][2], v_.view[2][2], v_.view[3][2]);
    const auto length = [&](uint32_t a, uint32_t b) {
        const float far = -glm::dot(depth, glm::vec4(P[a], 1.0f));
        return glm::distance(P[a], P[b]) * (ortho_ ? f_ : f_ / std::max(far, 1e-9f));
    };
    const auto beside = [&](uint32_t i, auto&& visit) {
        for (uint32_t j : mesh.neighbors(i)) visit(j);
    };
    const float inf = std::numeric_limits<float>::infinity();
    struct Bound {
        float v, way, from; // the bound, the way where it starts, pixels from there
    };
    struct Start {
        uint32_t node;
        Bound low, high;
    };
    const auto t0 = std::chrono::steady_clock::now();
    std::vector<std::vector<Start>> starts((nodes.size() + 4095) / 4096);
    poolFor(nodes.size(), [&](size_t b, size_t e) {
        for (size_t k = b; k < e; ++k) {
            if (!std::isnan(nodes[k].way)) continue;
            Start s{uint32_t(k), {-inf, 0.0f, 0.0f}, {inf, 0.0f, 0.0f}};
            beside(nodes[k].point, [&](uint32_t j) {
                const uint32_t q = slot_[j];
                const float way = q == kNone ? 0.0f : nodes[q].way * sign; // (one without a place stays: shown and not moved, or out of reach)
                if (std::isnan(way)) return;
                const float len = length(nodes[k].point, j);
                if (way - len / kFollow > s.low.v) s.low = {way - len / kFollow, way, len};
                if (way + len / kFollow < s.high.v) s.high = {way + len / kFollow, way, len};
            });
            if (s.low.v > 0.0f || s.high.v < inf) starts[b / 4096].push_back(s);
        }
    }, 4096);
    const auto t1 = std::chrono::steady_clock::now();
    // A bound and the way where it starts, in one word that sorts by the bound: many threads can keep the best.
    std::vector<uint64_t> low(nodes.size(), 0), high(nodes.size(), 0);
    const auto word = [](float v, float way) { return uint64_t(std::bit_cast<uint32_t>(std::max(v, 0.0f))) << 32 | std::bit_cast<uint32_t>(way); };
    const auto bound = [](uint64_t w) { return std::bit_cast<float>(uint32_t(w >> 32)); };
    const auto wayOf = [](uint64_t w) { return std::bit_cast<float>(uint32_t(w)); };
    const auto better = [](uint64_t& at, uint64_t w) {
        AtomicRef<uint64_t> a(at);
        uint64_t old = a.load(std::memory_order_relaxed);
        while (old < w)
            if (a.compare_exchange_weak(old, w, std::memory_order_relaxed)) return true;
        return false;
    };
    // Outwards from the best bounds, a band of kBand pixels at a time, each until nothing in it changes.
    constexpr float kBand = 8.0f, kTop = 65536.0f; // (`high` is kept as kTop less the bound: the best is again the largest)
    // (Which thread gets there first doesn't matter: each point ends at the best word any way leads to it.)
    size_t settled = 0, rounds = 0;
    std::vector<uint8_t> waits(nodes.size(), 0); // in a list already
    const auto spread = [&](std::vector<uint32_t> line, std::vector<uint64_t>& of, auto&& allowed) {
        std::vector<uint32_t> now, later;
        std::vector<std::vector<uint32_t>> out;
        for (uint32_t k : line) waits[k] = 1;
        while (!line.empty()) {
            float top = 0.0f;
            for (uint32_t k : line) top = std::max(top, bound(of[k]));
            const float floor = top - kBand;
            now.clear(), later.clear();
            for (uint32_t k : line) (bound(of[k]) >= floor ? now : later).push_back(k);
            while (!now.empty()) {
                settled += now.size(), ++rounds;
                constexpr size_t kBlock = 256;
                out.resize((now.size() + kBlock - 1) / kBlock);
                poolFor(now.size(), [&](size_t b, size_t e) {
                    std::vector<uint32_t>& found = out[b / kBlock];
                    found.clear();
                    for (size_t i = b; i < e; ++i) {
                        const uint32_t k = now[i];
                        AtomicRef<uint8_t>(waits[k]).exchange(0); // (before the bound is read: a better one from here on lists it again)
                        std::atomic_thread_fence(std::memory_order_acquire);
                        const uint64_t at = AtomicRef<uint64_t>(of[k]).load();
                        beside(nodes[k].point, [&](uint32_t j) {
                            const uint32_t q = slot_[j];
                            if (q == kNone || !std::isnan(nodes[q].way)) return;
                            const float next = bound(at) - length(nodes[k].point, j) / kFollow;
                            if (!(next > 0.0f) || !allowed(q, next, wayOf(at)) || !better(of[q], word(next, wayOf(at)))) return;
                            std::atomic_thread_fence(std::memory_order_release);
                            if (!AtomicRef<uint8_t>(waits[q]).exchange(1)) found.push_back(q);
                        });
                    }
                }, kBlock);
                now.clear();
                for (const auto& f : out)
                    for (uint32_t k : f) (bound(of[k]) >= floor ? now : later).push_back(k);
            }
            line.swap(later);
        }
    };
    std::vector<uint32_t> line;
    for (const auto& part : starts)
        for (const Start& s : part)
            if (s.low.v > 0.0f) low[s.node] = word(s.low.v, s.low.way), line.push_back(s.node);
    spread(line, low, [](uint32_t, float, float) { return true; });
    line.clear();
    for (const auto& part : starts)
        for (const Start& s : part)
            if (low[s.node] != 0 && s.high.v < inf) high[s.node] = word(kTop - s.high.v, s.high.way), line.push_back(s.node);
    spread(line, high, [&](uint32_t q, float next, float) { return low[q] != 0 && kTop - next < wayOf(low[q]); });
    const auto t2 = std::chrono::steady_clock::now();
    char text[128];
    std::snprintf(text, sizeof text, ": %zu hidden, starts %.1f, %zu reached in %.1f, %zu rounds", unknown, std::chrono::duration<double, std::milli>(t1 - t0).count(), settled,
                  std::chrono::duration<double, std::milli>(t2 - t1).count(), rounds);
    layLog_ = text;
    poolFor(nodes.size(), [&](size_t b, size_t e) {
        for (size_t k = b; k < e; ++k) {
            slot_[nodes[k].point] = kNone;
            if (!std::isnan(nodes[k].way)) continue;
            float way = low[k] ? bound(low[k]) : 0.0f;
            if (way > 0.0f && high[k]) {
                // (how far each bound has come is the difference to the way it started from)
                const float up = kTop - bound(high[k]), a = wayOf(low[k]), b2 = wayOf(high[k]);
                if (way > up) {
                    const float fromA = a - way, fromB = up - b2;
                    way = (a * fromB + b2 * fromA) / std::max(fromA + fromB, 1e-6f);
                }
            }
            nodes[k].way = way * sign;
        }
    }, 1 << 14);
}

} // namespace sf
