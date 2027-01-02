// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/ScreenSculptSparse.h"
#include "core/ThreadPool.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <numeric>
#include <utility>

namespace sf {
namespace {
constexpr int kLow = -149, kKinds = 128 - kLow; // every power of two a float has
constexpr size_t kPiece = 1 << 12, kGo = 1 << 15; // points of a block, and looked at in one go (some tenths of a millisecond)
constexpr size_t kRoom = 3 * SparsePoints::kEach;  // of one kind, until the half of them goes
constexpr size_t kShares = 64, kSorts = 8;         // a kind is put in order in so many shares, so many of them in one go

// Every number has one of its own, with no pattern left of a mesh's rows.
uint32_t scattered(uint32_t v) {
    v ^= v >> 16, v *= 0x85ebca6bu, v ^= v >> 13, v *= 0xc2b2ae35u;
    return v ^ v >> 16;
}
} // namespace

int SparsePoints::kind(float apart) { return apart > 0.0f && std::isfinite(apart) ? std::ilogb(apart) : kLow; }
int SparsePoints::apart(const Mesh& mesh, uint32_t v) {
    return apart(mesh, v, [&](uint32_t u) { return mesh.positions[u]; });
}

std::vector<size_t> SparsePoints::shared(const std::vector<size_t>& wants, size_t most) {
    std::vector<size_t> order(wants.size()), out(wants.size(), 0);
    std::iota(order.begin(), order.end(), size_t(0));
    std::stable_sort(order.begin(), order.end(), [&](size_t a, size_t b) { return wants[a] < wants[b]; });
    for (size_t k = 0; k < order.size(); ++k) most -= out[order[k]] = std::min(wants[order[k]], most / (order.size() - k));
    return out;
}

struct SparseSearch::Work {
    // Of each kind those with the smallest scattered numbers: the same ones whoever looks first. Too many: those in the upper half of the numbers go. (Of three times
    // as many as are wanted always more than enough stay.)
    struct Some {
        size_t found = 0;
        uint32_t below = ~0u;      // no greater number is kept
        std::vector<uint64_t> who; // (the scattered number, the point's own)
        std::vector<uint32_t> first; // (once in order: the points wanted of it)
    };
    std::vector<Some> kinds = std::vector<Some>(size_t(kKinds));
    struct Block {
        std::array<uint32_t, size_t(kKinds)> found;
        std::vector<std::pair<int, uint64_t>> who;
    };
    std::vector<Block> blocks = std::vector<Block>(kGo / kPiece);
    size_t next = 0;
    // The kind that has too many: looked through up to `seen`, of those `kept` stay.
    int full = kKinds;
    size_t seen = 0, kept = 0;
    int sorted = 0; // so many kinds are in order
    // The next one on its way there: its numbers counted by the share they belong to, then put there, then share after share sorted until enough are.
    std::array<size_t, kShares + 1> ends{}, to{};
    std::unique_ptr<uint64_t[]> in;
    size_t at = 0, shares = 0;
    std::chrono::steady_clock::time_point began = std::chrono::steady_clock::now();
};

SparseSearch::SparseSearch() = default;
SparseSearch::~SparseSearch() = default;

bool SparseSearch::of(const Mesh& mesh) const {
    return mesh_ == &mesh && stamp_ != 0 && stamp_ == mesh.triangleStamp && points_ == mesh.vertexCount() && !mesh.trianglesDirty();
}

void SparseSearch::begin(const Mesh& mesh) {
    mesh_ = &mesh, stamp_ = mesh.triangleStamp, points_ = mesh.vertexCount(), made_.reset(), figures_ = {};
    work_ = std::make_unique<Work>();
}

bool SparseSearch::step(const Mesh& mesh, double ms) {
    if (!of(mesh)) return false;
    if (made_) return true;
    const auto t0 = std::chrono::steady_clock::now();
    const auto spent = [&] { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count(); };
    double dearest = 0.0;
    for (double before = 0.0; !made_ && before + dearest < ms;) {
        if (work_->full < kKinds) halve();
        else if (work_->next < points_) look(mesh);
        else finish();
        const double now = spent();
        dearest = std::max(dearest, now - before), before = now;
    }
    ++figures_.steps, figures_.ms += spent(), figures_.most = std::max(figures_.most, spent());
    return made_ != nullptr;
}

void SparseSearch::look(const Mesh& mesh) {
    Work& w = *work_;
    const size_t from = w.next, n = std::min(points_ - from, kGo);
    poolFor(n, [&](size_t b, size_t e) {
        Work::Block& block = w.blocks[b / kPiece];
        block.found.fill(0), block.who.clear();
        for (size_t i = b; i < e; ++i) {
            const uint32_t v = uint32_t(from + i);
            // (Read off the mesh: no stroke can move it meanwhile. App::screenFirstSparse goes on only with none waiting or being laid, and one begins on this same thread.)
            const int wide = SparsePoints::apart(mesh, v);
            if (wide == SparsePoints::kNone) continue;
            const int kind = wide - kLow;
            ++block.found[size_t(kind)];
            if (const uint32_t at = scattered(v); at <= w.kinds[size_t(kind)].below) block.who.emplace_back(kind, uint64_t(at) << 32 | v);
        }
    }, kPiece);
    for (size_t b = 0; b * kPiece < n; ++b) {
        for (size_t k = 0; k < size_t(kKinds); ++k) w.kinds[k].found += w.blocks[b].found[k];
        for (const auto& [kind, one] : w.blocks[b].who) w.kinds[size_t(kind)].who.push_back(one);
    }
    w.next = from + n, w.full = 0;
    while (w.full < kKinds && w.kinds[size_t(w.full)].who.size() < kRoom) ++w.full;
}

// Of a kind with too many those in the upper half of the numbers go, a small part at a time.
void SparseSearch::halve() {
    Work& w = *work_;
    Work::Some& kind = w.kinds[size_t(w.full)];
    if (w.seen == 0) kind.below /= 2;
    for (const size_t to = std::min(kind.who.size(), w.seen + kGo); w.seen < to; ++w.seen) {
        const uint64_t one = kind.who[w.seen];
        kind.who[w.kept] = one, w.kept += uint32_t(one >> 32) <= kind.below;
    }
    if (w.seen < kind.who.size()) return;
    kind.who.resize(w.kept), w.seen = w.kept = 0;
    while (w.full < kKinds && w.kinds[size_t(w.full)].who.size() < kRoom) ++w.full;
}

// Once every point has been looked at, also a small part at a time: one kind after another put in order, then all into one list.
void SparseSearch::finish() {
    Work& w = *work_;
    while (w.sorted < kKinds && w.kinds[size_t(w.sorted)].who.empty()) ++w.sorted;
    if (w.sorted < kKinds) {
        Work::Some& kind = w.kinds[size_t(w.sorted)];
        const size_t n = kind.who.size();
        // (The numbers lie evenly over all there are up to `below`.)
        const uint64_t wide = uint64_t(kind.below) / kShares + 1;
        const auto share = [&](uint64_t one) { return size_t((one >> 32) / wide); };
        if (w.at < n) {
            if (w.at == 0) w.ends = {};
            for (const size_t to = std::min(n, w.at + kGo); w.at < to; ++w.at) ++w.ends[share(kind.who[w.at]) + 1];
            if (w.at < n) return;
            for (size_t s = 1; s <= kShares; ++s) w.ends[s] += w.ends[s - 1];
            w.to = w.ends, w.in = std::make_unique_for_overwrite<uint64_t[]>(n), w.shares = 0;
        } else if (w.at < 2 * n) {
            for (const size_t to = std::min(2 * n, w.at + kGo); w.at < to; ++w.at) {
                const uint64_t one = kind.who[w.at - n];
                w.in[w.to[share(one)]++] = one;
            }
        } else {
            poolFor(kSorts, [&](size_t b, size_t e) {
                for (size_t s = w.shares + b; s < w.shares + e; ++s) std::sort(w.in.get() + w.ends[s], w.in.get() + w.ends[s + 1]);
            }, 1);
            w.shares += kSorts;
            const size_t enough = std::min(n, SparsePoints::kEach);
            if (w.ends[w.shares] < enough) return;
            kind.first.resize(enough);
            for (size_t i = 0; i < enough; ++i) kind.first[i] = uint32_t(w.in[i]);
            w.at = 0, ++w.sorted;
        }
        return;
    }
    std::vector<size_t> wants;
    for (const Work::Some& kind : w.kinds) wants.push_back(kind.first.size());
    const std::vector<size_t> gets = SparsePoints::shared(wants, SparsePoints::kAll);
    auto all = std::make_shared<SparsePoints>();
    all->who.reserve(std::accumulate(gets.begin(), gets.end(), size_t(0)));
    for (size_t k = 0; k < gets.size(); ++k) {
        if (gets[k] == 0) continue;
        const uint32_t at = uint32_t(all->who.size());
        all->who.insert(all->who.end(), w.kinds[k].first.begin(), w.kinds[k].first.begin() + std::ptrdiff_t(gets[k]));
        all->kinds.push_back({int(k) + kLow, w.kinds[k].found, at, uint32_t(all->who.size())});
    }
    all->stamp = stamp_, all->points = points_;
    all->ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - w.began).count();
    made_ = std::move(all), work_.reset();
}

} // namespace sf
