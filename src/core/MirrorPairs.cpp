// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/MirrorPairs.h"

#include "core/ThreadPool.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <limits>
#include <utility>

namespace sf {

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

// The list where the image is rounded: each point with the one within MirrorTwins::kBits last bits of its image, if each is the other's only one there. Points on the one side
// as they are, those on the other by their images, all into cells about as wide as points lie apart; a point close to a cell's border goes into the next one too.
// With a tolerance: the one within that instead, where it is more than the last bits.
template <class Used>
std::shared_ptr<MirrorTwins> twinsBeside(const glm::vec3* positions, size_t n, const Used& used, const SymCopy& copy, uint64_t stamp, float tolerance = 0.0f) {
    auto out = std::make_shared<MirrorTwins>();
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
    const float bits = 2.0f * MirrorTwins::within(all.lo, all.hi, copy.pivot), most = std::max(bits, 2.0f * tolerance); // (an image may lie farther out than any point)
    const float cell = std::max({2.0f * std::max({wide.x, wide.y, wide.z}) / std::sqrt(float(std::max<size_t>(n, 1))), 1024.0f * bits, 32.0f * tolerance, 1e-20f}), inv = 1.0f / cell;
    if (!std::isfinite(cell)) return out;
    struct Place {
        glm::vec3 low;
        bool image;
        float within;
    };
    const auto placeOf = [&](size_t v, Place& at) { // false: on the plane, of no triangle, or nowhere
        const glm::vec3 p = positions[v] + 0.0f, q = copy.point(p) + 0.0f; // (no -0)
        at.within = MirrorTwins::within(p, q, copy.pivot);
        if (!(offBy(p, q) > 2.0f * at.within) || !used(v)) return false;
        at.within = std::max(at.within, tolerance);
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
std::shared_ptr<MirrorTwins> twinsOf(const glm::vec3* positions, size_t n, const Used& used, const SymCopy& copy, uint64_t stamp) {
    if (!MirrorTwins::exactly(copy)) return twinsBeside(positions, n, used, copy, stamp);
    auto out = std::make_shared<MirrorTwins>();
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

bool MirrorTwins::exactly(const SymCopy& c) {
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j)
            if (i == j ? std::abs(c.m[i][j]) != 1.0f : c.m[i][j] != 0.0f) return false;
    return c.pivot == glm::vec3(0.0f) && c.offset == glm::vec3(0.0f);
}

float MirrorTwins::within(const glm::vec3& a, const glm::vec3& b, const glm::vec3& pivot) {
    const glm::vec3 m = glm::max(glm::max(glm::abs(a), glm::abs(b)), glm::abs(pivot));
    uint32_t bits;
    const float most = std::max({m.x, m.y, m.z});
    std::memcpy(&bits, &most, sizeof bits);
    float whole; // the power of two at or below it
    bits &= 0x7F800000u, std::memcpy(&whole, &bits, sizeof whole);
    return whole * (kBits / 8388608.0f);
}

namespace {

// How far two points are from being each other's image, and the shortest edge at the two (squared), by places `at` gives.
template <class At>
bool apart(const Mesh& mesh, const SymCopy& copy, const At& at, uint32_t v, uint32_t t, float& off, float& bits, float& edge) {
    const glm::vec3 a = at(v), b = at(t);
    off = std::min(offBy(b, copy.point(a)), offBy(a, copy.point(b))), bits = MirrorTwins::within(a, b, copy.pivot);
    edge = std::numeric_limits<float>::max();
    for (const uint32_t p : {v, t}) {
        const glm::vec3 from = p == v ? a : b;
        const auto ring = mesh.neighbors(p);
        if (ring.begin() == ring.end()) return false; // (of no triangle any more)
        for (const uint32_t o : ring) {
            const glm::vec3 e = at(o) - from;
            edge = std::min(edge, glm::dot(e, e));
        }
    }
    return true;
}

template <class At>
MirrorPair::Kind kindOf(const Mesh& mesh, const SymCopy& copy, float tolerance, const At& at, uint32_t v, uint32_t t) {
    float off, bits, edge;
    if (!apart(mesh, copy, at, v, t, off, bits, edge)) return MirrorPair::Kind::None;
    if (off == 0.0f || (off <= bits && 1.0e4f * off * off < edge)) return MirrorPair::Kind::Strict;
    return off <= tolerance && 16.0f * off * off < edge ? MirrorPair::Kind::Wide : MirrorPair::Kind::None;
}

// The strict list, and with a tolerance those it leaves alone by the second one.
template <class Used>
std::shared_ptr<MirrorTwins> twinsWithin(const glm::vec3* positions, size_t n, const Used& used, const SymCopy& copy, uint64_t stamp, float tolerance) {
    auto out = twinsOf(positions, n, used, copy, stamp);
    if (!(tolerance > 0.0f) || !std::isfinite(tolerance)) return out;
    const auto wide = twinsBeside(positions, n, used, copy, stamp, tolerance);
    std::vector<uint8_t> takes(n);
    poolFor(n, [&](size_t from, size_t to) {
        for (size_t v = from; v < to; ++v) takes[v] = out->of[v] == uint32_t(v) && out->of[wide->of[v]] == wide->of[v];
    }, 1 << 16);
    poolFor(n, [&](size_t from, size_t to) {
        for (size_t v = from; v < to; ++v)
            if (takes[v]) out->of[v] = wide->of[v];
    }, 1 << 16);
    out->tolerance = tolerance;
    return out;
}

} // namespace

bool MirrorTwins::beside(const Mesh& mesh, uint32_t v, uint32_t t) const {
    float off, bits, edge;
    return apart(mesh, copy, [&](uint32_t p) { return mesh.positions[p]; }, v, t, off, bits, edge) && off <= bits && 1.0e4f * off * off < edge;
}

std::shared_ptr<const MirrorTwins> mirrorTwins(const Mesh& mesh, const SymCopy& copy, float tolerance) {
    const auto used = [&](size_t v) {
        const auto ring = mesh.neighbors(uint32_t(v));
        return ring.begin() != ring.end();
    };
    return twinsWithin(mesh.positions.data(), mesh.vertexCount(), used, copy, mesh.trianglesDirty() ? 0 : mesh.triangleStamp, tolerance);
}

std::shared_ptr<const MirrorTwins> mirrorTwins(std::span<const glm::vec3> positions, std::span<const uint8_t> used, const SymCopy& copy, uint64_t stamp) {
    return twinsOf(positions.data(), positions.size(), [&](size_t v) { return used[v] != 0; }, copy, stamp);
}

void mirrorPairs(const Mesh& mesh, const MirrorTwins& twins, const std::function<glm::vec3(uint32_t)>& start, std::span<const uint32_t> points, std::vector<MirrorPair>& out) {
    out.resize(points.size());
    poolFor(points.size(), [&](size_t from, size_t to) {
        for (size_t i = from; i < to; ++i) {
            const uint32_t v = points[i], t = v < twins.of.size() ? twins.of[v] : v;
            const auto kind = t == v ? MirrorPair::Kind::None : kindOf(mesh, twins.copy, twins.tolerance, start, v, t);
            out[i] = {kind == MirrorPair::Kind::None ? v : t, kind};
        }
    }, 1 << 10);
}

void mirrorPairsAmong(const Mesh& mesh, const SymCopy& copy, float tolerance, const std::function<glm::vec3(uint32_t)>& start, std::span<const uint32_t> points,
                      std::vector<MirrorPair>& out) {
    const size_t n = points.size();
    out.resize(n);
    std::vector<glm::vec3> at(n);
    poolFor(n, [&](size_t from, size_t to) {
        for (size_t i = from; i < to; ++i) at[i] = start(points[i]);
    }, 1 << 12);
    const auto used = [&](size_t i) {
        const auto ring = mesh.neighbors(points[i]);
        return ring.begin() != ring.end();
    };
    const auto list = twinsWithin(at.data(), n, used, copy, 0, tolerance); // (by their places in `points`)
    poolFor(n, [&](size_t from, size_t to) {
        for (size_t i = from; i < to; ++i) {
            const uint32_t v = points[i], t = points[list->of[i]];
            const auto kind = t == v ? MirrorPair::Kind::None : kindOf(mesh, copy, list->tolerance, start, v, t);
            out[i] = {kind == MirrorPair::Kind::None ? v : t, kind};
        }
    }, 1 << 10);
}

} // namespace sf
