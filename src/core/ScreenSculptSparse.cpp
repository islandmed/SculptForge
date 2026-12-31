// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/ScreenSculptSparse.h"
#include "core/ThreadPool.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <numeric>
#include <utility>

namespace sf {
namespace {
constexpr int kLow = -149, kKinds = 128 - kLow; // every power of two a float has
constexpr size_t kPiece = 1 << 8, kGo = 1 << 19; // points a thread looks at before it looks whether the mesh still rests (some hundredths of a millisecond); at most in one go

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
    // Of each kind those with the smallest scattered numbers: the same ones whoever looks first.
    struct Some {
        size_t found = 0;
        uint32_t below = ~0u; // none above it is among the smallest
        std::vector<uint32_t> who;
        void take(uint32_t v) {
            if (scattered(v) > below) return;
            who.push_back(v);
            if (who.size() >= 2 * SparsePoints::kEach) cut(SparsePoints::kEach);
        }
        void cut(size_t to) {
            const auto less = [](uint32_t a, uint32_t b) { return scattered(a) < scattered(b); };
            if (who.size() > to) {
                std::nth_element(who.begin(), who.begin() + std::ptrdiff_t(to), who.end(), less);
                below = scattered(who[to]), who.resize(to);
            }
        }
    };
    std::vector<Some> kinds = std::vector<Some>(size_t(kKinds));
    std::vector<int16_t> seen; // of the points looked at in this go
    size_t next = 0;
    std::chrono::steady_clock::time_point began = std::chrono::steady_clock::now();
};

SparseSearch::SparseSearch(int threads) : thread_([this, threads] { run(threads); }) {}

SparseSearch::~SparseSearch() {
    {
        const std::lock_guard<std::mutex> lock(mutex_);
        over_ = true;
    }
    wake_.notify_all();
    thread_.join();
}

void SparseSearch::begin(const Mesh& mesh) {
    close();
    const std::lock_guard<std::mutex> lock(mutex_);
    mesh_ = &mesh, stamp_ = mesh.triangleStamp, points_ = mesh.vertexCount(), anew_ = true, made_.reset(), waited_ = 0.0;
}

void SparseSearch::drop() {
    close();
    const std::lock_guard<std::mutex> lock(mutex_);
    mesh_ = nullptr, stamp_ = 0, made_.reset();
}

bool SparseSearch::of(const Mesh& mesh) const {
    const std::lock_guard<std::mutex> lock(mutex_);
    return mesh_ == &mesh && stamp_ != 0 && stamp_ == mesh.triangleStamp && points_ == mesh.vertexCount() && !mesh.trianglesDirty();
}

void SparseSearch::open(const Mesh& mesh) {
    if (!of(mesh)) return;
    {
        const std::lock_guard<std::mutex> lock(mutex_);
        if (made_) return;
        if (gate_.load() % 2 == 0) ++gate_;
    }
    wake_.notify_all();
}

void SparseSearch::close() {
    if (gate_.load() % 2 == 0) return;
    ++gate_;
    if (readers_.load() == 0) return;
    const auto t0 = std::chrono::steady_clock::now();
    while (readers_.load() != 0) std::this_thread::yield();
    waited_ = std::max(waited_, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
}

std::shared_ptr<const SparsePoints> SparseSearch::made() const {
    const std::lock_guard<std::mutex> lock(mutex_);
    return made_;
}

void SparseSearch::run(int threads) {
    ThreadPool pool(std::max(1, threads)); // (not below the others: whoever waits in close() would wait for them all)
    Work work;
    work.seen.resize(kGo);
    std::unique_lock<std::mutex> lock(mutex_);
    for (;;) {
        wake_.wait(lock, [&] { return over_ || (mesh_ && gate_.load() % 2 && !made_); });
        if (over_) return;
        if (std::exchange(anew_, false)) work = Work{}, work.seen.resize(kGo);
        const Mesh& mesh = *mesh_;
        const size_t n = points_, from = work.next, most = std::min(n - from, kGo), pieces = (most + kPiece - 1) / kPiece;
        const uint64_t stamp = stamp_, rest = gate_.load();
        lock.unlock();
        if (rest % 2 == 0) { // (over again already)
            lock.lock();
            continue;
        }
        std::atomic<size_t> taken{0}; // (in a row, and whoever takes one does it: those taken are done, without a gap)
        pool.run(size_t(pool.threads()), [&](size_t) {
            for (bool more = true; more;) {
                ++readers_;
                more = gate_.load() == rest;
                if (const size_t piece = more ? taken.fetch_add(1) : pieces; piece < pieces) {
                    const size_t b = piece * kPiece, e = std::min(most, b + kPiece);
                    for (size_t i = b; i < e; ++i) work.seen[i] = int16_t(SparsePoints::apart(mesh, uint32_t(from + i)));
                } else more = false;
                --readers_;
            }
        });
        const size_t to = from + std::min(most, taken.load() * kPiece);
        for (size_t v = from; v < to; ++v)
            if (const int wide = work.seen[v - from]; wide != SparsePoints::kNone) {
                Work::Some& kind = work.kinds[size_t(wide - kLow)];
                ++kind.found, kind.take(uint32_t(v));
            }
        work.next = to;
        std::shared_ptr<SparsePoints> all;
        if (to == n) {
            all = std::make_shared<SparsePoints>();
            std::vector<size_t> wants;
            for (Work::Some& kind : work.kinds) kind.cut(SparsePoints::kEach), wants.push_back(kind.who.size());
            const std::vector<size_t> gets = SparsePoints::shared(wants, SparsePoints::kAll);
            all->who.reserve(std::accumulate(gets.begin(), gets.end(), size_t(0)));
            for (size_t k = 0; k < gets.size(); ++k) {
                std::vector<uint32_t>& who = work.kinds[k].who;
                if (who.empty()) continue;
                std::sort(who.begin(), who.end(), [](uint32_t a, uint32_t b) { return scattered(a) < scattered(b); });
                const uint32_t at = uint32_t(all->who.size());
                all->who.insert(all->who.end(), who.begin(), who.begin() + std::ptrdiff_t(gets[k]));
                all->kinds.push_back({int(k) + kLow, work.kinds[k].found, at, uint32_t(all->who.size())});
            }
            all->stamp = stamp, all->points = n;
            all->ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - work.began).count();
            work = Work{}; // (nothing is kept while nobody searches)
        }
        lock.lock();
        if (all && !anew_ && mesh_ && stamp_ == stamp) made_ = std::move(all);
    }
}

} // namespace sf
