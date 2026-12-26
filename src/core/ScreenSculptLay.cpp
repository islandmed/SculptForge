// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// A finished stroke on the picture, written onto the mesh: which points it moves and how far (ScreenSculpt::lay).
#include "core/ScreenSculpt.h"

#include "core/AtomicRef.h"
#include "core/ThreadPool.h"

#include <algorithm>
#include <atomic>
#include <bit>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <limits>

namespace sf {

namespace {

constexpr float kShown = 4.0f;        // a point this far behind the picture still counts as shown
constexpr float kWall = 12.0f;        // neighbouring pixels further apart in depth: two sheets
constexpr float kFollow = 1.6f;   // what isn't shown follows its neighbours: this many pixels along the surface, one less
constexpr uint32_t kNone = 0xffffffffu;
constexpr float kNothing = 1.0e30f;

} // namespace

void ScreenSculpt::lay(const Mesh& mesh, Scratch& scratch, std::vector<uint32_t>& points, std::vector<glm::vec3>& moves) {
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
    follow(mesh, scratch.slot, nodes);
    const auto t2 = std::chrono::steady_clock::now();
    char text[256];
    std::snprintf(text, sizeof text, "%zu points under it %.1f, hidden ones %.1f%s", total, std::chrono::duration<double, std::milli>(t1 - t0).count(),
                  std::chrono::duration<double, std::milli>(t2 - t1).count(), layLog_.c_str());
    layLog_ = text;
    points.reserve(total);
    moves.reserve(total);
    size_t beyond = 0;
    for (Node& n : nodes)
        if (n.way != 0.0f) {
            // Nothing moves farther than the picture did. (None ever should: it is counted, and the log says so.)
            if (!(std::abs(n.way) <= longest * 1.001f)) {
                ++beyond;
                n.way = std::isfinite(n.way) ? std::clamp(n.way, -longest, longest) : 0.0f;
                if (n.way == 0.0f) continue;
            }
            points.push_back(n.point);
            moves.push_back(ortho_ ? toward * n.way : (positions[n.point] - eye) * std::expm1(-n.way / f_));
        }
    beyond_ = beyond;
    if (beyond) layLog_ += ", WRONG: " + std::to_string(beyond) + " points beyond the picture";
}

// The ways of the nodes not shown. Each lies between two bounds that start at its shown neighbours and change by one pixel
// in kFollow along the surface: `low` falls from what moved, `high` rises from what did not. Where a wall is too short for
// both, the way goes evenly from one end to the other.
void ScreenSculpt::follow(const Mesh& mesh, std::vector<uint32_t>& slot, std::vector<Node>& nodes) {
    double sum = 0.0;
    size_t unknown = 0;
    for (const Node& n : nodes)
        if (std::isnan(n.way)) ++unknown;
        else sum += double(n.way);
    if (unknown == 0) return;
    const float sign = sum < 0.0 ? -1.0f : 1.0f; // (one stroke raises or carves: the bounds are for the side it moves most)
    if (slot.size() != mesh.vertexCount()) slot.assign(mesh.vertexCount(), kNone);
    poolFor(nodes.size(), [&](size_t b, size_t e) {
        for (size_t k = b; k < e; ++k) slot[nodes[k].point] = uint32_t(k);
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
                const uint32_t q = slot[j];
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
                            const uint32_t q = slot[j];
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
            slot[nodes[k].point] = kNone;
            if (!std::isnan(nodes[k].way)) continue;
            float way = low[k] ? bound(low[k]) : 0.0f;
            if (way > 0.0f && high[k]) {
                // (how far each bound has come is the difference to the way it started from)
                const float up = kTop - bound(high[k]), a = wayOf(low[k]), b2 = wayOf(high[k]);
                if (way > up) {
                    // (`up` is rounded to 1/128 pixel: never past either end, and where both are there, half way)
                    const float fromA = std::max(a - way, 0.0f), fromB = std::max(up - b2, 0.0f), both = fromA + fromB;
                    way = both > 0.02f ? (a * fromB + b2 * fromA) / both : 0.5f * (a + b2);
                    way = std::clamp(way, std::min(a, b2), std::max(a, b2));
                }
            }
            nodes[k].way = way * sign;
        }
    }, 1 << 14);
}

} // namespace sf
