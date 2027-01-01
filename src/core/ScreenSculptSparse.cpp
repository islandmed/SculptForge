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

// Every number has one of its own, with no pattern left of a mesh's rows.
uint32_t scattered(uint32_t v) {
    v ^= v >> 16, v *= 0x85ebca6bu, v ^= v >> 13, v *= 0xc2b2ae35u;
    return v ^ v >> 16;
}
} // namespace

int SparsePoints::apart(const Mesh& mesh, uint32_t v) {
    for (const uint32_t u : mesh.neighbors(v)) {
        const float d = glm::distance(mesh.positions[u], mesh.positions[v]);
        return d > 0.0f && std::isfinite(d) ? std::ilogb(d) : kLow;
    }
    return kNone;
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
    };
    std::vector<Some> kinds = std::vector<Some>(size_t(kKinds));
    struct Block {
        std::array<uint32_t, size_t(kKinds)> found;
        std::vector<std::pair<int, uint64_t>> who;
    };
    std::vector<Block> blocks = std::vector<Block>(kGo / kPiece);
    size_t next = 0;
    int sorted = 0; // so many kinds are in order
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
        if (work_->next < points_) look(mesh);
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
    for (Work::Some& kind : w.kinds)
        if (kind.who.size() >= kRoom) {
            kind.below /= 2;
            std::erase_if(kind.who, [&](uint64_t one) { return uint32_t(one >> 32) > kind.below; });
        }
    w.next = from + n;
}

// Once every point has been looked at: one kind after another put in order, then all into one list.
void SparseSearch::finish() {
    Work& w = *work_;
    while (w.sorted < kKinds && w.kinds[size_t(w.sorted)].who.empty()) ++w.sorted;
    if (w.sorted < kKinds) {
        Work::Some& kind = w.kinds[size_t(w.sorted++)];
        // (The numbers lie evenly over all there are up to `below`: shared out by size first, then each share by itself.)
        constexpr size_t kShares = 64;
        const uint64_t wide = uint64_t(kind.below) / kShares + 1;
        std::array<size_t, kShares + 1> ends{};
        const auto share = [&](uint64_t one) { return size_t((one >> 32) / wide); };
        for (const uint64_t one : kind.who) ++ends[share(one) + 1];
        for (size_t s = 1; s <= kShares; ++s) ends[s] += ends[s - 1];
        std::vector<uint64_t> in(kind.who.size());
        std::array<size_t, kShares + 1> next = ends;
        for (const uint64_t one : kind.who) in[next[share(one)]++] = one;
        poolFor(kShares, [&](size_t b, size_t e) {
            for (size_t s = b; s < e; ++s) std::sort(in.begin() + std::ptrdiff_t(ends[s]), in.begin() + std::ptrdiff_t(ends[s + 1]));
        }, 4);
        in.resize(std::min(in.size(), SparsePoints::kEach)), kind.who = std::move(in);
        return;
    }
    std::vector<size_t> wants;
    for (const Work::Some& kind : w.kinds) wants.push_back(kind.who.size());
    const std::vector<size_t> gets = SparsePoints::shared(wants, SparsePoints::kAll);
    auto all = std::make_shared<SparsePoints>();
    all->who.reserve(std::accumulate(gets.begin(), gets.end(), size_t(0)));
    for (size_t k = 0; k < gets.size(); ++k) {
        if (gets[k] == 0) continue;
        const uint32_t at = uint32_t(all->who.size());
        for (size_t i = 0; i < gets[k]; ++i) all->who.push_back(uint32_t(w.kinds[k].who[i]));
        all->kinds.push_back({int(k) + kLow, w.kinds[k].found, at, uint32_t(all->who.size())});
    }
    all->stamp = stamp_, all->points = points_;
    all->ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - w.began).count();
    made_ = std::move(all), work_.reset();
}

} // namespace sf
