// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// A stroke on the picture by the brush's own formula (ScreenSculpt::roam), and with a mirror image. The card moves and draws every pixel's point; here a
// thin grid of them goes along, which says where the pen touches the surface and how that leans.
#include "core/ScreenSculpt.h"

#include "core/ThreadPool.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <limits>
#include <utility>

namespace sf {

namespace {

constexpr float kOutside = -1.0e9f;
constexpr float kStep = 4.0f;  // pixels of depth per pixel: neighbours farther apart than that at the start aren't taken for one surface
constexpr int kMostApart = 8;  // pixels between two points of the grid, at most
constexpr int kTile = 16;      // blocks

// (std::floor and std::ceil are library calls where the processor's own instruction can't be taken for granted.)
inline int down(float v) {
    const int i = int(v);
    return i - (float(i) > v);
}
inline float slope(float l, float c, float r) {
    const float a = l > ScreenSculpt::kBackground ? c - l : 1.0e9f, b = r > ScreenSculpt::kBackground ? r - c : 1.0e9f; // (nothing there: the other side's)
    if (std::abs(a) < kStep && std::abs(b) < kStep) return (a + b) * 0.5f;
    const float s = std::abs(a) < std::abs(b) ? a : b;
    return std::abs(s) < 1.0e8f ? std::clamp(s, -5.0f, 5.0f) : 0.0f;
}
inline int up(float v) {
    const int i = int(v);
    return i + (float(i) < v);
}

} // namespace

struct ScreenSculpt::Grid {
    struct Point {
        glm::vec3 at{0.0f}, start{0.0f}; // on the model: now, and before this stroke
        glm::vec3 now{0.0f};             // in the picture, its pixel's number and depth
        glm::vec3 n{0.0f};               // the surface's direction there, now
        float note = 0.0f;               // Point::note
        float takes = 1.0f;              // of a dab (begin())
        float area = 0.0f;               // how much of it the point stands for, at the start
        uint8_t state = 0;               // 0: not looked at, 1: on its own pixel, 2: moved
    };
    struct Block { // step x step pixels
        Point first;
        uint8_t kind = 0;             // 0: not looked at, 1: a surface between its first point and the next blocks', 2: each pixel by itself
        std::unique_ptr<Point[]> rest; // kind 2: all its pixels', the first one's unused
    };
    int step = 1, nx = 0, ny = 0, tx = 0;
    std::vector<std::unique_ptr<Block[]>> tiles;
    std::vector<Stroke> earlier; // the strokes before this one on the same picture

    Block& block(int bx, int by) { return tiles[size_t(by / kTile) * size_t(tx) + size_t(bx / kTile)][size_t(by % kTile) * kTile + size_t(bx % kTile)]; }
    // (outside the grid: none)
    Point* point(int x, int y) {
        Block& b = block(x / step, y / step);
        const int i = x % step, j = y % step;
        return i == 0 && j == 0 ? &b.first : b.kind == 2 ? &b.rest[size_t(j * step + i)] : nullptr;
    }
};

void ScreenSculpt::roam() {
    vp_ = v_.proj * v_.view;
    roams_ = true;
}

bool ScreenSculpt::mirrors(const SymCopy& copy) {
    const glm::mat3 back = copy.m * copy.m - glm::mat3(1.0f);
    for (int i = 0; i < 3; ++i)
        if (glm::length(back[i]) > 1.0e-4f) return false;
    return copy.offset == glm::vec3(0.0f) && copy.handedness() < 0.0f;
}

bool ScreenSculpt::mirror(const SymCopy& copy) {
    roam();
    if (!mirrors(copy)) return false;
    copy_ = copy, imageOf_.reset();
    if (ground_) {
        Ground& g = *ground_;
        if (g.sides && g.copy.m == copy.m && g.copy.offset == copy.offset) g.twice = true, g.listRadius = 0.0f;
        else ground_.reset(), planned_ = false; // (the image's side may have few)
    }
    return twice_ = true;
}

namespace {

// The direction across the plane: what the mirror turns round.
glm::vec3 across(const SymCopy& copy) {
    const glm::mat3 twice = glm::mat3(1.0f) - copy.m;
    int most = 0;
    for (int i = 1; i < 3; ++i)
        if (glm::length(twice[i]) > glm::length(twice[most])) most = i;
    return glm::normalize(twice[most]);
}

float offBy(const glm::vec3& a, const glm::vec3& b) { return std::max({std::abs(a.x - b.x), std::abs(a.y - b.y), std::abs(a.z - b.z)}); }

// The list where the image is rounded: each point with the one within Twins::kBits last bits of its image, if each is the other's only one there. Points on the one side
// as they are, those on the other by their images, all into cells about as wide as points lie apart; a point close to a cell's border goes into the next one too.
template <class Used>
std::shared_ptr<const ScreenSculpt::Twins> twinsBeside(const glm::vec3* positions, size_t n, const Used& used, const SymCopy& copy, uint64_t stamp) {
    using Twins = ScreenSculpt::Twins;
    auto out = std::make_shared<Twins>();
    out->copy = copy, out->stamp = stamp, out->exact = false, out->of.resize(n);
    static constexpr uint32_t kParts = 512, kHome = 1;
    const size_t piece = std::max<size_t>(1 << 14, n / 64 + 1), pieces = (n + piece - 1) / piece;
    struct Box {
        glm::vec3 lo{1e30f}, hi{-1e30f};
    };
    std::vector<Box> boxes(pieces);
    poolFor(n, [&](size_t from, size_t to) {
        Box b;
        for (size_t v = from; v < to; ++v) out->of[v] = uint32_t(v), b.lo = glm::min(b.lo, positions[v]), b.hi = glm::max(b.hi, positions[v]);
        boxes[from / piece] = b;
    }, piece);
    Box all;
    for (const Box& b : boxes) all.lo = glm::min(all.lo, b.lo), all.hi = glm::max(all.hi, b.hi);
    const glm::vec3 wide = all.hi - all.lo, way = across(copy);
    const float most = 2.0f * Twins::within(all.lo, all.hi, copy.pivot); // (an image may lie farther out than any point)
    const float cell = std::max({2.0f * std::max({wide.x, wide.y, wide.z}) / std::sqrt(float(std::max<size_t>(n, 1))), 1024.0f * most, 1e-20f}), inv = 1.0f / cell;
    if (!std::isfinite(cell)) return out;
    struct Place {
        glm::vec3 low;
        bool image;
        float within;
    };
    const auto placeOf = [&](size_t v, Place& at) { // false: on the plane, of no triangle, or nowhere
        const glm::vec3 p = positions[v] + 0.0f, q = copy.point(p) + 0.0f; // (no -0)
        at.within = Twins::within(p, q, copy.pivot);
        if (!(offBy(p, q) > 2.0f * at.within) || !used(v)) return false;
        at.image = glm::dot(p - copy.pivot, way) > 0.0f, at.low = at.image ? q : p;
        return std::isfinite(at.low.x + at.low.y + at.low.z);
    };
    // Its own cell, and those it is close to: each one's number, well mixed.
    const float border = 2.0f * most * inv + 1.0e-3f;
    const auto cellsOf = [&](const glm::vec3& low, const auto& in) {
        const glm::vec3 at = glm::clamp((low - all.lo) * inv, glm::vec3(-1.0e9f), glm::vec3(1.0e9f)), whole = glm::floor(at), part = at - whole;
        const glm::ivec3 c(whole);
        int from[3], to[3];
        for (int i = 0; i < 3; ++i) from[i] = part[i] < border ? -1 : 0, to[i] = part[i] > 1.0f - border ? 1 : 0;
        for (int z = from[2]; z <= to[2]; ++z)
            for (int y = from[1]; y <= to[1]; ++y)
                for (int x = from[0]; x <= to[0]; ++x) {
                    uint64_t h = ((uint64_t(uint32_t(c.x + x)) * 0x9E3779B97F4A7C15ull ^ uint32_t(c.y + y)) * 0xC2B2AE3D27D4EB4Full ^ uint32_t(c.z + z)) * 0x9E3779B97F4A7C15ull;
                    h ^= h >> 29, h *= 0xBF58476D1CE4E5B9ull;
                    in(uint32_t(h >> 55), (uint32_t(h >> 20) & ~kHome) | (x == 0 && y == 0 && z == 0 ? kHome : 0u));
                }
    };
    std::vector<std::array<uint32_t, kParts>> at(pieces);
    poolFor(n, [&](size_t from, size_t to) {
        auto& count = at[from / piece];
        count.fill(0);
        Place p;
        for (size_t v = from; v < to; ++v)
            if (placeOf(v, p)) cellsOf(p.low, [&](uint32_t part, uint32_t) { ++count[part]; });
    }, piece);
    std::array<uint32_t, kParts + 1> first{};
    uint32_t sum = 0;
    for (uint32_t k = 0; k < kParts; ++k) {
        first[k] = sum;
        for (auto& count : at) sum += std::exchange(count[k], sum);
    }
    first[kParts] = sum;
    struct Item {
        uint32_t v, key; // (key: the cell's, its lowest bit kHome)
    };
    std::vector<Item> list(sum);
    poolFor(n, [&](size_t from, size_t to) {
        auto& next = at[from / piece];
        Place p;
        for (size_t v = from; v < to; ++v)
            if (placeOf(v, p)) cellsOf(p.low, [&](uint32_t part, uint32_t key) { list[next[part]++] = {uint32_t(v), key}; });
    }, piece);
    poolFor(kParts, [&](size_t from, size_t to) {
        struct In {
            Place at;
            uint32_t v, key;
            bool with(const In& o) const { return (key | kHome) == (o.key | kHome); }
            bool same(const In& o) const { return with(o) && at.low == o.at.low && at.image == o.at.image; }
        };
        std::vector<In> in;
        for (size_t k = from; k < to; ++k) {
            in.clear();
            for (uint32_t i = first[k]; i < first[k + 1]; ++i) placeOf(list[i].v, in.emplace_back(In{{}, list[i].v, list[i].key}).at);
            std::sort(in.begin(), in.end(), [](const In& a, const In& b) {
                const uint32_t ka = a.key | kHome, kb = b.key | kHome;
                if (ka != kb) return ka < kb;
                const glm::vec3 &x = a.at.low, &y = b.at.low;
                return x.x != y.x ? x.x < y.x : x.y != y.y ? x.y < y.y : x.z != y.z ? x.z < y.z : a.at.image != b.at.image ? b.at.image : a.v < b.v;
            });
            size_t own = 0; // where the ones at this very place begin
            for (size_t i = 0; i < in.size(); ++i) {
                const In& a = in[i];
                if (!a.same(in[own])) own = i;
                if (!(a.key & kHome)) continue;
                size_t found = in.size();
                bool several = false;
                const auto look = [&](size_t j) {
                    if (in[j].at.image == a.at.image || !(offBy(in[j].at.low, a.at.low) <= a.at.within)) return;
                    if (found == in.size() || in[j].at.low == in[found].at.low) found = std::min(found, j);
                    else several = true;
                };
                for (size_t j = i; j-- > 0 && in[j].with(a) && a.at.low.x - in[j].at.low.x <= a.at.within;) look(j);
                for (size_t j = i + 1; j < in.size() && in[j].with(a) && in[j].at.low.x - a.at.low.x <= a.at.within; ++j) look(j);
                if (several || found == in.size()) continue;
                const size_t other = found + (i - own); // (several at one place: the first with the first)
                if (other < in.size() && in[other].same(in[found])) out->of[a.v] = in[other].v;
            }
        }
    }, 4);
    // Each the other's, or neither's.
    std::vector<uint8_t> not_(n);
    poolFor(n, [&](size_t from, size_t to) {
        for (size_t v = from; v < to; ++v) not_[v] = out->of[out->of[v]] != uint32_t(v);
    }, 1 << 16);
    poolFor(n, [&](size_t from, size_t to) {
        for (size_t v = from; v < to; ++v)
            if (not_[v]) out->of[v] = uint32_t(v);
    }, 1 << 16);
    return out;
}

template <class Used>
std::shared_ptr<const ScreenSculpt::Twins> twinsOf(const glm::vec3* positions, size_t n, const Used& used, const SymCopy& copy, uint64_t stamp) {
    if (!ScreenSculpt::Twins::exactly(copy)) return twinsBeside(positions, n, used, copy, stamp);
    auto out = std::make_shared<ScreenSculpt::Twins>();
    out->copy = copy, out->stamp = stamp, out->of.resize(n);
    poolFor(n, [&](size_t from, size_t to) {
        for (size_t v = from; v < to; ++v) out->of[v] = uint32_t(v);
    }, 1 << 16);
    // Two twins have the same pair of places; the lower one of the pair, coordinate by coordinate, is where they meet: sorted into parts by it, each part alone.
    struct Place {
        glm::vec3 low;
        bool image; // the point itself is at the other one
    };
    const auto before = [](const glm::vec3& a, const glm::vec3& b) { return a.x != b.x ? a.x < b.x : a.y != b.y ? a.y < b.y : a.z < b.z; };
    const auto placeOf = [&](size_t v, Place& at) { // false: on the plane, of no triangle, or its image's image is beside it
        const glm::vec3 p = positions[v] + 0.0f, q = copy.point(p) + 0.0f; // (no -0)
        if (p == q || !(copy.point(q) == p) || !used(v)) return false;
        at.image = before(q, p), at.low = at.image ? q : p;
        return true;
    };
    constexpr uint32_t kParts = 512, kNone = 0xFFFF;
    const size_t piece = std::max<size_t>(1 << 14, n / 64 + 1), pieces = (n + piece - 1) / piece;
    std::vector<uint16_t> part(n);
    std::vector<std::array<uint32_t, kParts>> at(pieces);
    poolFor(n, [&](size_t from, size_t to) {
        auto& count = at[from / piece];
        count.fill(0);
        for (size_t v = from; v < to; ++v) {
            Place p;
            part[v] = kNone;
            if (!placeOf(v, p)) continue;
            uint32_t b[3];
            std::memcpy(b, &p.low, sizeof b);
            const uint64_t h = ((b[0] * 0x9E3779B97F4A7C15ull ^ b[1]) * 0xC2B2AE3D27D4EB4Full ^ b[2]) * 0x9E3779B97F4A7C15ull;
            ++count[part[v] = uint16_t(h >> 55)];
        }
    }, piece);
    std::array<uint32_t, kParts + 1> first{};
    uint32_t all = 0;
    for (uint32_t k = 0; k < kParts; ++k) {
        first[k] = all;
        for (auto& count : at) all += std::exchange(count[k], all);
    }
    first[kParts] = all;
    std::vector<uint32_t> list(all);
    poolFor(n, [&](size_t from, size_t to) {
        auto& next = at[from / piece];
        for (size_t v = from; v < to; ++v)
            if (part[v] != kNone) list[next[part[v]]++] = uint32_t(v);
    }, piece);
    poolFor(kParts, [&](size_t from, size_t to) {
        std::vector<std::pair<Place, uint32_t>> in;
        for (size_t k = from; k < to; ++k) {
            in.clear();
            for (uint32_t i = first[k]; i < first[k + 1]; ++i) placeOf(list[i], in.emplace_back(Place{}, list[i]).first);
            std::sort(in.begin(), in.end(), [&](const auto& a, const auto& b) {
                return a.first.low != b.first.low ? before(a.first.low, b.first.low) : a.first.image != b.first.image ? b.first.image : a.second < b.second;
            });
            for (size_t i = 0; i < in.size();) { // (several at one place: the first with the first)
                size_t image = i;
                while (image < in.size() && in[image].first.low == in[i].first.low && !in[image].first.image) ++image;
                size_t end = image;
                while (end < in.size() && in[end].first.low == in[i].first.low) ++end;
                for (size_t a = i, b = image; a < image && b < end; ++a, ++b) out->of[in[a].second] = in[b].second, out->of[in[b].second] = in[a].second;
                i = end;
            }
        }
    }, 4);
    return out;
}

} // namespace

bool ScreenSculpt::Twins::exactly(const SymCopy& c) {
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j)
            if (i == j ? std::abs(c.m[i][j]) != 1.0f : c.m[i][j] != 0.0f) return false;
    return c.pivot == glm::vec3(0.0f) && c.offset == glm::vec3(0.0f);
}

float ScreenSculpt::Twins::within(const glm::vec3& a, const glm::vec3& b, const glm::vec3& pivot) {
    const glm::vec3 m = glm::max(glm::max(glm::abs(a), glm::abs(b)), glm::abs(pivot));
    uint32_t bits;
    const float most = std::max({m.x, m.y, m.z});
    std::memcpy(&bits, &most, sizeof bits);
    float whole; // the power of two at or below it
    bits &= 0x7F800000u, std::memcpy(&whole, &bits, sizeof whole);
    return whole * (kBits / 8388608.0f);
}

bool ScreenSculpt::Twins::beside(const Mesh& mesh, uint32_t v, uint32_t t) const {
    const glm::vec3 &a = mesh.positions[v], &b = mesh.positions[t];
    const float off = std::min(offBy(b, copy.point(a)), offBy(a, copy.point(b)));
    if (!(off <= within(a, b, copy.pivot))) return false;
    float edge = std::numeric_limits<float>::max(); // the shortest at the two, squared
    for (const uint32_t p : {v, t})
        for (const uint32_t o : mesh.neighbors(p)) {
            const glm::vec3 e = mesh.positions[o] - mesh.positions[p];
            edge = std::min(edge, glm::dot(e, e));
        }
    return 1.0e4f * off * off < edge;
}

std::shared_ptr<const ScreenSculpt::Twins> ScreenSculpt::twins(const Mesh& mesh, const SymCopy& copy) {
    const auto used = [&](size_t v) {
        const auto ring = mesh.neighbors(uint32_t(v));
        return ring.begin() != ring.end();
    };
    return twinsOf(mesh.positions.data(), mesh.vertexCount(), used, copy, mesh.trianglesDirty() ? 0 : mesh.triangleStamp);
}

std::shared_ptr<const ScreenSculpt::Twins> ScreenSculpt::twins(std::span<const glm::vec3> positions, std::span<const uint8_t> used, const SymCopy& copy, uint64_t stamp) {
    return twinsOf(positions.data(), positions.size(), [&](size_t v) { return used[v] != 0; }, copy, stamp);
}

std::vector<ScreenSculpt::Stroke> ScreenSculpt::strokes() const {
    std::vector<Stroke> all = earlier_;
    Stroke s;
    s.twice = twice_, s.copy = copy_;
    s.dabs.reserve(laid_.size());
    for (const Laid& l : laid_) {
        s.dabs.push_back(l.mesh);
        if (l.held) s.held.push_back(l.held);
    }
    all.push_back(std::move(s));
    return all;
}

glm::vec3 ScreenSculpt::seenAt(const glm::vec3& p) const {
    const glm::vec4 c = vp_ * glm::vec4(p, 1.0f);
    if (!(c.w > 0.0f)) return glm::vec3(kOutside);
    return {(c.x / c.w + 1.0f) * (0.5f * float(v_.width)), (c.y / c.w + 1.0f) * (0.5f * float(v_.height)),
            ortho_ ? ((v_.view * glm::vec4(p, 1.0f)).z + d0_) * f_ : -f_ * std::log(c.w / d0_)};
}

// The blocks of a part of the picture, each point of them known: where it was and where the strokes before this one have left it.
void ScreenSculpt::know(const Rect& r) const {
    Grid& g = *grid_;
    const int w = v_.width, h = v_.height, s = g.step;
    for (int ty = r.y0 / kTile; ty * kTile < r.y1; ++ty)
        for (int tx = r.x0 / kTile; tx * kTile < r.x1; ++tx)
            if (auto& t = g.tiles[size_t(ty) * size_t(g.tx) + size_t(tx)]; !t) t = std::make_unique<Grid::Block[]>(size_t(kTile * kTile));
    const auto start = [&](int x, int y) { return z0_[size_t(y) * size_t(w) + size_t(x)]; };
    const float handed = glm::determinant(glm::mat3(back_)) < 0.0f ? -1.0f : 1.0f; // (a mirrored model)
    const auto look = [&](Grid::Point& p, int x, int y, float stands) {
        if (p.state) return;
        p.now = {float(x), float(y), start(x, y)};
        p.state = 1;
        if (p.now.z <= kBackground) return;
        p.takes = takesAt(x, y);
        p.at = inMesh(float(x) + 0.5f, float(y) + 0.5f, p.now.z);
        const float c = p.now.z, gx = slope(x > 0 ? start(x - 1, y) : kBackground, c, x + 1 < w ? start(x + 1, y) : kBackground),
                    gy = slope(y > 0 ? start(x, y - 1) : kBackground, c, y + 1 < h ? start(x, y + 1) : kBackground);
        const glm::vec3 one = glm::cross(inMesh(float(x) + 1.0f, float(y) + 0.5f, c + 0.5f * gx) - inMesh(float(x), float(y) + 0.5f, c - 0.5f * gx),
                                         inMesh(float(x) + 0.5f, float(y) + 1.0f, c + 0.5f * gy) - inMesh(float(x) + 0.5f, float(y), c - 0.5f * gy));
        p.area = glm::length(one), p.n = p.area > 0.0f ? one * (handed / p.area) : glm::vec3(0.0f, 0.0f, 1.0f), p.area *= stands;
        for (const Stroke& st : earlier_) {
            Point q{p.at, Point{}.from, p.n, p.takes};
            const OnMesh::Image image{&st.copy, p.takes};
            for (const OnMesh& d : st.dabs)
                if (d.carry(q, std::exp2(2.0f * std::clamp(d.kernel.focal, -1.0f, 1.0f)), glm::vec3(0.0f), st.twice ? &image : nullptr)) p.state = 2;
            p.at = q.x, p.n = q.normal;
        }
        p.start = Point{}.from; // (Clay's memory: none yet in this stroke)
        if (p.state == 2) p.now = seenAt(p.at) - glm::vec3(0.5f, 0.5f, 0.0f);
    };
    // Whether a block's pixels can't be taken for one even surface with its neighbours.
    const auto alone = [&](int bx, int by) {
        const int x0 = bx * s, y0 = by * s;
        if (s == 1 || x0 + s >= w || y0 + s >= h) return true;
        float low = 1.0e30f, high = -1.0e30f;
        for (int y = y0; y <= y0 + s; ++y)
            for (int x = x0; x <= x0 + s; ++x) {
                const float z = start(x, y);
                if (z <= kBackground || (x > x0 && std::abs(z - start(x - 1, y)) > kStep) || (y > y0 && std::abs(z - start(x, y - 1)) > kStep)) return true;
                low = std::min(low, z), high = std::max(high, z);
            }
        return high - low > 3.0f * float(s);
    };
    poolFor(size_t(std::max(r.y1 - r.y0, 0)), [&](size_t from, size_t to) {
        for (int by = r.y0 + int(from); by < r.y0 + int(to); ++by)
            for (int bx = r.x0; bx < r.x1; ++bx) {
                Grid::Block& b = g.block(bx, by);
                if (b.kind) continue;
                const uint8_t kind = alone(bx, by) ? 2 : 1;
                look(b.first, bx * s, by * s, kind == 1 ? float(s * s) : 1.0f);
                b.kind = kind;
                if (b.kind == 1 || s == 1) continue;
                b.rest = std::make_unique<Grid::Point[]>(size_t(s * s));
                for (int y = by * s; y < std::min(by * s + s, h); ++y)
                    for (int x = bx * s; x < std::min(bx * s + s, w); ++x)
                        if (x != bx * s || y != by * s) look(b.rest[size_t((y - by * s) * s + x - bx * s)], x, y, 1.0f);
            }
    }, 2);
}

ScreenSculpt::Rect ScreenSculpt::blocksOf(float x0, float y0, float x1, float y1) const {
    const float s = float(grid_->step);
    const auto cut = [&](float v, int most) { return int(std::clamp(v / s, 0.0f, float(most))); };
    return {cut(x0, grid_->nx), cut(y0, grid_->ny), cut(x1 + s, grid_->nx), cut(y1 + s, grid_->ny)};
}

void ScreenSculpt::layGrid(float r) {
    if (grid_) return;
    grid_ = std::make_shared<Grid>();
    Grid& g = *grid_;
    g.step = std::clamp(int(r / trySteps + 0.1f), 1, kMostApart);
    g.nx = (v_.width + g.step - 1) / g.step, g.ny = (v_.height + g.step - 1) / g.step;
    g.tx = (g.nx + kTile - 1) / kTile;
    g.tiles.resize(size_t(g.tx) * size_t((g.ny + kTile - 1) / kTile));
}

ScreenSculpt::Rect ScreenSculpt::ballBox(const glm::vec3& middle, float r) const {
    const glm::vec3 c = seenAt(middle);
    if (!(c.x > kOutside)) return {};
    const float far = ortho_ ? 1.0f : d0_ * std::exp(-c.z / f_), near = ortho_ ? 1.0f : far - r;
    if (!(near > 0.05f * far)) return {0, 0, grid_->nx, grid_->ny};
    // (beside the middle of a perspective view a ball is drawn longer than wide)
    const float ax = (2.0f * c.x / float(v_.width) - 1.0f) / v_.proj[0][0], ay = (2.0f * c.y / float(v_.height) - 1.0f) / v_.proj[1][1];
    const float p = r * f_ / near * (ortho_ ? 1.0f : std::sqrt(1.0f + ax * ax + ay * ay)) + aside_ + 2.0f;
    return blocksOf(c.x - p, c.y - p, c.x + p, c.y + p);
}

bool ScreenSculpt::planeIn(const glm::vec3& center, float r, float focal, const glm::vec3& viewDir, glm::vec3& normal, glm::vec3& middle) {
    Grid& g = *grid_;
    const Rect box = ballBox(center, r);
    if (box.empty()) return false;
    know(box);
    struct Sums {
        glm::dvec3 normal{0.0}, center{0.0};
        double weight = 0.0;
    };
    std::vector<Sums> rows(size_t(box.y1 - box.y0)); // (added up row by row: the same whatever the threads do)
    const int rest = g.step * g.step;
    poolFor(rows.size(), [&](size_t from, size_t to) {
        for (size_t row = from; row < to; ++row) {
            Sums& s = rows[row];
            const auto take = [&](const Grid::Point& p) {
                const glm::vec3 o = p.at - center;
                const float far = glm::dot(o, o);
                if (!(far < r * r) || !(p.area > 0.0f)) return;
                const float w = brushFalloff(std::sqrt(far), r, focal) * p.area;
                s.normal += glm::dvec3(p.n * w), s.center += glm::dvec3(o * w), s.weight += double(w);
            };
            for (int bx = box.x0; bx < box.x1; ++bx) {
                const Grid::Block& b = g.block(bx, box.y0 + int(row));
                take(b.first);
                if (b.rest)
                    for (int i = 1; i < rest; ++i) take(b.rest[size_t(i)]);
            }
        }
    }, 4);
    Sums all;
    for (const Sums& s : rows) all.normal += s.normal, all.center += s.center, all.weight += s.weight;
    if (!(all.weight > 0.0)) return false;
    PlaneKernel::frameFromSums(all.normal, all.center, all.weight, viewDir, normal, middle);
    middle += center;
    return true;
}

glm::vec3 ScreenSculpt::touched(const glm::vec3& center, float r, const glm::vec3& viewDir) {
    constexpr float kBeside = 0.1f, kSheet = 0.2f; // radii (as onMesh())
    Grid& g = *grid_;
    const Rect box = ballBox(center, 1.5f * kSheet * r);
    if (box.empty()) return center;
    know(box);
    glm::vec3 middle(0.0f), normal(0.0f);
    float all = 0.0f;
    const auto take = [&](const Grid::Point& p) {
        const glm::vec3 o = p.at - center;
        const float along = glm::dot(o, viewDir), w = (1.0f - (glm::dot(o, o) - along * along) / (kBeside * kBeside * r * r)) * p.area;
        if (w > 0.0f && std::abs(along) < kSheet * r) middle += o * w, normal += p.n * w, all += w;
    };
    for (int by = box.y0; by < box.y1; ++by)
        for (int bx = box.x0; bx < box.x1; ++bx) {
            const Grid::Block& b = g.block(bx, by);
            take(b.first);
            if (b.rest)
                for (int i = 1; i < g.step * g.step; ++i) take(b.rest[size_t(i)]);
        }
    const float len = glm::length(normal);
    if (!(all > 0.0f) || !(len > 0.0f)) return center;
    const float across = glm::dot(normal / len, viewDir);
    return std::abs(across) > 0.2f ? center + viewDir * std::clamp(glm::dot(middle / all, normal / len) / across, -kSheet * r, kSheet * r) : center;
}

int ScreenSculpt::stepOfGrid() const { return grid_ ? grid_->step : 1; }

bool ScreenSculpt::roamingDab(const Dab& asked, Laid* only) {
    Dab d = asked;
    const float r = std::max(d.radius, 1.0f);
    if (!askPicker(asked, only != nullptr)) return false;
    layGrid(r);
    const auto look = [&] {
        if (!(d.x >= 0.0f && d.y >= 0.0f && d.x < float(v_.width) && d.y < float(v_.height))) return false;
        surfaceAt(int(d.x), int(d.y), 1, 1, around_);
        return around_[4] > kBackground;
    };
    const float full = std::isfinite(d.full) ? std::max(d.full, r) : r;
    glm::vec3 where(0.0f); // the pen touches
    bool known = false;
    if (ground_ && (told_ || !ground_->masked || now_) && !place(d.x, d.y, full, where, known)) return false;
    if (!look()) { // (sliding over an outline: as pickNearCursor does on the mesh)
        const float z = known ? toPicture(where).z : nearestShown(d.x, d.y, full);
        if (z <= kBackground) return false;
        if (known || !look()) around_.assign(9, kBackground), around_[4] = z;
    }
    // (the pen is beside its pixel's middle)
    float at = around_[4] + slope(around_[3], around_[4], around_[5]) * (d.x - std::floor(d.x) - 0.5f) + slope(around_[1], around_[4], around_[7]) * (d.y - std::floor(d.y) - 0.5f);
    if (const float z = known && byMesh_ ? toPicture(where).z : at; std::abs(z - at) > 0.02f * full) at = z;
    const glm::mat3 turn(back_);
    DabParams p;
    p.center = inMesh(d.x, d.y, at);
    p.viewDir = -glm::normalize(turn[2]);
    const glm::vec3 ray = ortho_ ? p.viewDir : glm::normalize(p.center - glm::vec3(back_[3]));
    p.radius = toldRadius_ > 0.0f ? toldRadius_ : r * (ortho_ ? 1.0f : d0_ * std::exp(-at / f_)) / f_;
    p.strength = std::clamp(d.strength, 0.0f, 1.0f), p.invert = d.invert, p.focal = d.focal;
    p.strokeDelta = laid_.empty() ? glm::vec3(0.0f) : p.center - laid_.back().mesh.kernel.center;
    Laid l;
    l.held = d.rule, l.brush = d.brush, l.x = d.x, l.y = d.y, l.r = r, l.at = at, l.invR = 1.0f / r, l.focal = d.focal, l.share = d.share, l.sign = d.invert ? -1.0f : 1.0f;
    l.mesh = {PlaneKernel::forDab(d.brush, p, -p.viewDir, p.center), d.share, d.rule ? d.rule.get() : ruleOf(d.brush), glm::normalize(turn[1])};
    l.mesh.ray = ray, l.mesh.full = p.radius * full / r;
    PlaneKernel& k = l.mesh.kernel;
    const auto fromGrid = [&] {
        k.center = ground_ && told_ ? where : touched(p.center, p.radius, ray); // (a place asked of the mesh stays: only the plane is the grid's)
        return planeIn(k.center, p.radius, d.focal, p.viewDir, k.areaNormal, k.areaCenter);
    };
    if (ground_) {
        // As dab() does: too few points, on either side, and the whole stroke has its planes from the mesh at lay(); the picture's until then.
        l.mesh.from = told_ ? OnMesh::From::Asked : known ? OnMesh::From::Pixel : OnMesh::From::Mean;
        const OnMesh seen = l.mesh;
        if (!known) where = meanPlace(*ground_, l.mesh, !only);
        PickSmoother shown = steady_; // (a dab only shown reads it and doesn't feed it)
        if (!(toldRadius_ > 0.0f)) where = steady(only ? shown : steady_, where, l.mesh.full); // (else the picker has)
        const Under under = planeUnder(l.mesh, where, r, only != nullptr);
        const size_t on = under.on, there = under.there;
        const bool all = under.all;
        bool scarce = on < kFew && !all;
        if (scarce) {
            l.mesh = seen;
            if (!fromGrid()) return false;
        } else if (on == 0) {
            return false;
        } else if (twice_ && ground_->sides && there < kFew && !all && !(there == 0 && (under.asked || covered(k.center, k.r, r)))) {
            scarce = true;
            l.mesh.alone = l.mesh.uneven = false; // (the pen's plane for both, until then)
        }
        if (scarce && !only) ++scarce_, doubt();
        if (twice_ && !only && ground_->twin.empty()) unpaired_ = true;
        if (!laid_.empty())
            if (const glm::vec3 way = k.center - laid_.back().mesh.kernel.center; glm::length(way) > 1e-12f) k.strokeDir = glm::normalize(way);
        if (l.mesh.rule) l.mesh.rule->onPlane(l.mesh, sampleUnder(l.mesh, where, under, only != nullptr));
    } else if (!fromGrid()) {
        return false;
    }
    if (only) {
        *only = l;
        return true;
    }
    if (ground_) {
        if (l.mesh.rule && l.mesh.rule->remembers && ground_->notes.empty()) ground_->notes.assign(ground_->pos.size(), 0.0f);
        if ((l.mesh.rule || d.brush == BrushType::Clay) && ground_->first.empty()) ground_->first.assign(ground_->pos.size(), Point{}.from);
        moveGround(*ground_, l.mesh);
        if (twice_ && !imageOf_) imageOf_ = std::make_shared<const SymCopy>(copy_);
        ground_->past.push_back(l.mesh), ground_->images.push_back(twice_ ? imageOf_ : nullptr);
        if (d.rule) ground_->held.push_back(d.rule);
    }
    laid_.push_back(l);
    if (picker_) {
        if (twice_) picker_->mirrored(copy_);
        picker_->laid(l.mesh);
    }
    moveGrid(laid_.back().mesh);
    ++dabs_;
    return true;
}

float ScreenSculpt::asideWith(const OnMesh& d) const {
    Grid& g = *grid_;
    const int w = v_.width, h = v_.height, s = g.step;
    float all = 0.0f;
    for (int k = 0; k < (twice_ ? 2 : 1); ++k) {
        const Rect r = ballBox(k ? copy_.point(d.kernel.center) : d.kernel.center, d.reach());
        if (r.empty()) continue;
        know(r);
        std::vector<float> rows(size_t(r.y1 - r.y0), 0.0f);
        poolFor(rows.size(), [&](size_t from, size_t to) {
            for (size_t row = from; row < to; ++row) {
                const int by = r.y0 + int(row);
                const auto look = [&](const Grid::Point& p, int x, int y) {
                    glm::vec3 move;
                    const OnMesh::Image image{&copy_, p.takes}; // (a point is held for the image as for the dab)
                    if (p.now.z <= kBackground || !d.offset({p.at, p.start, p.n, p.takes, kNoPoint, p.note}, twice_ ? &image : nullptr, move)) return;
                    const glm::vec3 now = seenAt(p.at + move) - glm::vec3(0.5f, 0.5f, 0.0f);
                    rows[row] = std::max(rows[row], std::max(std::abs(now.x - float(x)), std::abs(now.y - float(y))));
                };
                for (int bx = r.x0; bx < r.x1; ++bx) {
                    const Grid::Block& b = g.block(bx, by);
                    look(b.first, bx * s, by * s);
                    if (!b.rest) continue;
                    for (int y = by * s; y < std::min(by * s + s, h); ++y)
                        for (int x = bx * s; x < std::min(bx * s + s, w); ++x)
                            if (x != bx * s || y != by * s) look(b.rest[size_t((y - by * s) * s + x - bx * s)], x, y);
                }
            }
        }, 2);
        for (float v : rows) all = std::max(all, v);
    }
    return all;
}

void ScreenSculpt::moveGrid(const OnMesh& d) {
    Grid& g = *grid_;
    const int w = v_.width, h = v_.height, s = g.step;
    const float kexp = std::exp2(2.0f * std::clamp(d.kernel.focal, -1.0f, 1.0f));
    const Rect own = ballBox(d.kernel.center, d.reach()), other = twice_ ? ballBox(copy_.point(d.kernel.center), d.reach()) : Rect{};
    for (int k = 0; k < 2; ++k)
        if (const Rect& r = k ? other : own; !r.empty()) reached_[k].add({r.x0 * s, r.y0 * s, std::min(r.x1 * s, w), std::min(r.y1 * s, h)});
    const auto run = [&](const Rect& r, const Rect& had) {
        if (r.empty()) return;
        know(r);
        struct Row {
            float most = -1.0f, x0 = 1.0e30f, y0 = 1.0e30f, x1 = -1.0e30f, y1 = -1.0e30f;
        };
        std::vector<Row> rows(size_t(r.y1 - r.y0));
        poolFor(rows.size(), [&](size_t from, size_t to) {
            for (size_t row = from; row < to; ++row) {
                const int by = r.y0 + int(row);
                Row& out = rows[row];
                const auto move = [&](Grid::Point& p, int x, int y) {
                    if (p.now.z <= kBackground) return;
                    Point q{p.at, p.start, p.n, p.takes, kNoPoint, p.note};
                    const OnMesh::Image image{&copy_, p.takes};
                    const bool carried = d.carry(q, kexp, glm::vec3(0.0f), twice_ ? &image : nullptr);
                    p.start = q.from;
                    if (!carried) return;
                    const glm::vec3 was = p.now;
                    p.at = q.x, p.n = q.normal, p.note = q.note, p.state = 2;
                    p.now = seenAt(p.at) - glm::vec3(0.5f, 0.5f, 0.0f);
                    out.most = std::max(out.most, std::max(std::abs(p.now.x - float(x)), std::abs(p.now.y - float(y))));
                    out.x0 = std::min({out.x0, was.x, p.now.x}), out.x1 = std::max({out.x1, was.x, p.now.x});
                    out.y0 = std::min({out.y0, was.y, p.now.y}), out.y1 = std::max({out.y1, was.y, p.now.y});
                };
                for (int bx = r.x0; bx < r.x1; ++bx) {
                    if (bx >= had.x0 && bx < had.x1 && by >= had.y0 && by < had.y1) continue; // (it had its turn)
                    Grid::Block& b = g.block(bx, by);
                    move(b.first, bx * s, by * s);
                    if (!b.rest) continue;
                    for (int y = by * s; y < std::min(by * s + s, h); ++y)
                        for (int x = bx * s; x < std::min(bx * s + s, w); ++x)
                            if (x != bx * s || y != by * s) move(b.rest[size_t((y - by * s) * s + x - bx * s)], x, y);
                }
            }
        }, 2);
        for (const Row& k : rows) {
            if (k.most < 0.0f) continue;
            aside_ = std::max(aside_, k.most);
            const auto cut = [](float v, int most) { return int(std::clamp(v, 0.0f, float(most))); };
            const float more = float(s) + 1.0f; // (what lies between it and the next one)
            changed_.add({cut(k.x0 - more, w), cut(k.y0 - more, h), cut(k.x1 + more + 1.0f, w), cut(k.y1 + more + 1.0f, h)});
        }
    };
    run(own, {});
    run(other, own);
}

// The picture as the grid has it now, at the pixels (cx + i * step, cy + j * step), i and j from -count to count.
void ScreenSculpt::surfaceAt(int cx, int cy, int step, int count, std::vector<float>& out) const {
    Grid& g = *grid_;
    const int w = v_.width, h = v_.height, s = g.step, n = 2 * count + 1, x0 = cx - count * step, y0 = cy - count * step;
    out.assign(size_t(n) * size_t(n), kBackground);
    const float aside = aside_ + 2.0f;
    const Rect r = blocksOf(float(x0) - aside, float(y0) - aside, float(x0 + (n - 1) * step) + aside, float(y0 + (n - 1) * step) + aside);
    if (r.empty()) return;
    const Rect more{r.x0, r.y0, std::min(r.x1 + 2, g.nx), std::min(r.y1 + 2, g.ny)}; // (a face at the edge has corners between the next two)
    know(more);
    const auto moved = [&](int bx, int by) { // a block of kind 1: whether any of the four around it has
        return g.block(bx, by).first.state == 2 || g.block(bx + 1, by).first.state == 2 || g.block(bx, by + 1).first.state == 2 || g.block(bx + 1, by + 1).first.state == 2;
    };
    const auto start = [&](int x, int y) { return z0_[size_t(y) * size_t(w) + size_t(x)]; };
    // Where a pixel's point is now.
    const auto place = [&](int x, int y) {
        if (const Grid::Point* p = g.point(x, y)) return p->now;
        const int bx = x / s, by = y / s;
        const auto gone = [&](int i, int j) { return g.block(i, j).first.now - glm::vec3(float(i * s), float(j * s), start(i * s, j * s)); };
        const float u = float(x - bx * s) / float(s), v = float(y - by * s) / float(s);
        const glm::vec3 low = glm::mix(gone(bx, by), gone(bx + 1, by), u), high = glm::mix(gone(bx, by + 1), gone(bx + 1, by + 1), u);
        return glm::vec3(float(x), float(y), start(x, y)) + glm::mix(low, high, v);
    };
    for (int j = 0; j < n; ++j) // (what hasn't moved)
        for (int i = 0; i < n; ++i) {
            const int x = x0 + i * step, y = y0 + j * step;
            if (x < 0 || y < 0 || x >= w || y >= h) continue;
            const int bx = x / s, by = y / s;
            const Grid::Point* p = g.block(bx, by).kind == 2 ? g.point(x, y) : nullptr;
            if (p ? p->state != 2 : !moved(bx, by)) out[size_t(j * n + i)] = start(x, y);
        }
    struct Corner {
        glm::vec3 now;
        float x, y, z; // at the start
    };
    const float inv = 1.0f / float(step);
    constexpr size_t kRows = 8;
    std::vector<std::vector<float>> parts((size_t(r.y1 - r.y0) + kRows - 1) / kRows);
    poolFor(size_t(r.y1 - r.y0), [&](size_t from, size_t to) {
        std::vector<float>& z = parts[from / kRows];
        const auto fill = [&](const Corner& ca, const Corner& cb, const Corner& cc, bool even) {
            const glm::vec3 &a = ca.now, &b = cb.now, &c = cc.now;
            const int i0 = std::max(0, up((std::min({a.x, b.x, c.x}) - 0.01f - float(x0)) * inv)), i1 = std::min(n - 1, down((std::max({a.x, b.x, c.x}) + 0.01f - float(x0)) * inv));
            if (i0 > i1) return;
            const int j0 = std::max(0, up((std::min({a.y, b.y, c.y}) - 0.01f - float(y0)) * inv)), j1 = std::min(n - 1, down((std::max({a.y, b.y, c.y}) + 0.01f - float(y0)) * inv));
            if (j0 > j1) return;
            if (ca.z <= kBackground || cb.z <= kBackground || cc.z <= kBackground) return;
            // (A step in depth that was there at the start: nobody has seen what lies between. One the stroke itself has pulled apart is one surface.)
            if (!even && std::max({ca.z, cb.z, cc.z}) - std::min({ca.z, cb.z, cc.z}) > kStep * 1.41421356f) return;
            const float area = (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
            if (std::abs(area) < 1e-6f) return;
            for (int j = j0; j <= j1; ++j)
                for (int i = i0; i <= i1; ++i) {
                    const float px = float(x0 + i * step), py = float(y0 + j * step);
                    if (px < 0.0f || py < 0.0f || px >= float(w) || py >= float(h)) continue;
                    const float u = ((b.x - px) * (c.y - py) - (b.y - py) * (c.x - px)) / area, v = ((c.x - px) * (a.y - py) - (c.y - py) * (a.x - px)) / area, t = 1.0f - u - v;
                    if (u < -0.01f || v < -0.01f || t < -0.01f) continue; // (a hair more: between blocks of the two kinds)
                    float here = u * a.z + v * b.z + t * c.z;
                    if (even) { // the start picture's own shape between the grid's points
                        const float x = std::clamp(u * ca.x + v * cb.x + t * cc.x, 0.0f, float(w - 2)), y = std::clamp(u * ca.y + v * cb.y + t * cc.y, 0.0f, float(h - 2));
                        const int ix = int(x), iy = int(y);
                        const float fx = x - float(ix), fy = y - float(iy);
                        const float e = start(ix, iy), f = start(ix + 1, iy), k = start(ix, iy + 1), m = start(ix + 1, iy + 1);
                        if (std::min({e, f, k, m}) > kBackground) here += (e * (1 - fx) + f * fx) * (1 - fy) + (k * (1 - fx) + m * fx) * fy - (u * ca.z + v * cb.z + t * cc.z);
                    }
                    if (z.empty()) z.assign(size_t(n) * size_t(n), kBackground);
                    float& best = z[size_t(j * n + i)];
                    best = std::max(best, here);
                }
        };
        for (int by = r.y0 + int(from); by < r.y0 + int(to); ++by)
            for (int bx = r.x0; bx < r.x1; ++bx) {
                const Grid::Block& block = g.block(bx, by);
                if (block.kind == 1) {
                    if (!moved(bx, by)) continue;
                    const auto corner = [&](int i, int j) { return Corner{g.block(i, j).first.now, float(i * s), float(j * s), start(i * s, j * s)}; };
                    const Corner a = corner(bx, by), b = corner(bx + 1, by), c = corner(bx, by + 1), d = corner(bx + 1, by + 1);
                    fill(a, b, c, true), fill(b, d, c, true);
                    continue;
                }
                for (int y = by * s; y < std::min(by * s + s, h); ++y)
                    for (int x = bx * s; x < std::min(bx * s + s, w); ++x) {
                        const auto corner = [&](int i, int j) { return Corner{place(i, j), float(i), float(j), start(i, j)}; };
                        const Corner a = corner(x, y);
                        const Grid::Point* p = g.point(x, y);
                        if (p->state == 2) { // (one alone beside a step, or on a steep side: at least its own pixel)
                            const int px = down(a.now.x + 0.5f) - x0, py = down(a.now.y + 0.5f) - y0;
                            if (px >= 0 && py >= 0 && px % step == 0 && py % step == 0 && px / step < n && py / step < n) {
                                if (z.empty()) z.assign(size_t(n) * size_t(n), kBackground);
                                float& best = z[size_t(py / step * n + px / step)];
                                if (best <= kBackground) best = a.now.z;
                            }
                        }
                        if (x + 1 >= w || y + 1 >= h) continue;
                        const Corner b = corner(x + 1, y), c = corner(x, y + 1), d = corner(x + 1, y + 1);
                        const auto still = [](const Corner& k) { return k.now.x == k.x && k.now.y == k.y && k.now.z == k.z; };
                        if (still(a) && still(b) && still(c) && still(d)) continue;
                        fill(a, b, c, false), fill(b, d, c, false);
                        if (d.z > kBackground && (b.z <= kBackground || c.z <= kBackground)) fill(a, d, c, false), fill(a, b, d, false); // (at an outline: the corner the other cut leaves out)
                    }
            }
    }, kRows);
    for (const auto& z : parts)
        for (size_t i = 0; i < z.size(); ++i) out[i] = std::max(out[i], z[i]);
}

// The nearest place to (x, y) the surface shows, within r pixels; its depth, or kBackground.
float ScreenSculpt::nearestShown(float& x, float& y, float r) const {
    Grid& g = *grid_;
    const int w = v_.width, h = v_.height, s = g.step;
    const float reach = r + aside_ + 1.0f;
    const Rect box = blocksOf(x - reach, y - reach, x + reach, y + reach);
    if (box.empty()) return kBackground;
    know(box);
    float best = r * r;
    glm::vec3 found(0.0f, 0.0f, kBackground);
    const auto take = [&](const Grid::Point& p) {
        if (p.now.z <= kBackground || p.now.x < 0.0f || p.now.y < 0.0f || p.now.x + 0.5f >= float(w) || p.now.y + 0.5f >= float(h)) return;
        const float dx = p.now.x + 0.5f - x, dy = p.now.y + 0.5f - y, far = dx * dx + dy * dy;
        if (far < best) best = far, found = p.now;
    };
    for (int by = box.y0; by < box.y1; ++by)
        for (int bx = box.x0; bx < box.x1; ++bx) {
            const Grid::Block& b = g.block(bx, by);
            take(b.first);
            if (!b.rest) continue;
            for (int y = by * s; y < std::min(by * s + s, h); ++y)
                for (int px = bx * s; px < std::min(bx * s + s, w); ++px)
                    if (px != bx * s || y != by * s) take(b.rest[size_t((y - by * s) * s + px - bx * s)]);
        }
    if (found.z > kBackground) x = found.x + 0.5f, y = found.y + 0.5f;
    return found.z;
}

} // namespace sf
