// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// A small persistent thread pool for the per-dab work of brushes (kernels, normals, BVH refits), where
// starting threads for every dab (core/Parallel.h) would cost more than the work.
//
// poolFor() splits [0, n) into fixed-size blocks: which block a thread takes varies, but the blocks
// themselves, and so any per-block partial results combined in block order, don't depend on the thread
// count, so results are deterministic. Small ranges run inline on the calling thread.
#pragma once

#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <cstddef>
#include <exception>
#include <functional>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

namespace sf {

class ThreadPool {
public:
    // `lower`: its workers run below the other threads for good (work beside the pen: LowerThreadPriority).
    explicit ThreadPool(int threads, bool lower = false);
    // How often a run() of the calling thread found the pool taken and did all its jobs alone (SF_STROKE_LOG).
    static size_t& takenHere() {
        thread_local size_t n = 0;
        return n;
    }
    ~ThreadPool();
    ThreadPool(const ThreadPool&) = delete;
    ThreadPool& operator=(const ThreadPool&) = delete;

    // A pool that gives way takes no further block while a PenFirst is alive (the lay's, while a stroke's first dab is placed: the same cores). Before the pool is used.
    void giveWay() { givesWay_ = true; }
    // Only this many of its threads, the caller first, take a further block; the rest wait until more may (0: all of them, and a run() with them).
    // From any thread, also while a run is under way. Who waits for a run of this pool must allow one first.
    void allow(int threads);
    // The pool brushes use, the caller included: the count set below (the hardware profile's, a user's override up to
    // every hardware thread), else one thread per hardware thread up to 16 (kDefaultMaxThreads).
    static ThreadPool& shared();
    static constexpr int kDefaultMaxThreads = 16;
    static constexpr int kMaxThreads = 256;
    // The size shared() takes: `requested` (setSharedThreadCount) or `env` (SF_THREADS) when > 0, else the hardware
    // threads up to kDefaultMaxThreads. Pure, for tests.
    static int sharedSizeFor(int requested, int env, unsigned hardware);
    // Threads for shared() (the hardware profile's, core/HardwareProfile.h), honoured if called before its first
    // use; 0 = automatic. Returns false when the pool already exists (the count applies at the next start).
    static bool setSharedThreadCount(int threads);

    int threads() const { return int(workers_.size()) + 1; }
    // Serial: every run() executes inline on the calling thread (tests compare results against this).
    void setSerial(bool serial) { serial_ = serial; }
    bool serial() const { return serial_; }
    // Calls job(i) for every i in [0, count), spread over the pool and the calling thread; returns when all
    // are done. Runs inline when called from inside a job or when count <= 1. While another thread is using
    // the pool it does one job after another here, and has the workers for the rest as soon as the pool is free. A job that throws stops the jobs not yet started; run() rethrows the first exception once every
    // job under way has ended (the pool stays usable).
    void run(size_t count, const std::function<void(size_t)>& job);
    // Another thread's run() has the pool right now (a run() from here would go inline): a hint, for sizing work.
    bool busy() const { return running_.load(std::memory_order_relaxed); }

private:
    // One run(), shared with the workers that took it up while it was current. run() waits for the jobs only, never for a
    // worker: one the system has taken off its core before it claimed a job must not hold the caller (with every core busy
    // that was once per run: a remesh of many short runs took 100 times as long). A late worker finds no job left and
    // touches nothing but this, which it keeps alive.
    struct Run {
        const std::function<void(size_t)>* job = nullptr; // the caller's: called only for a claimed job, which run() waits for
        size_t count = 0;
        std::atomic<size_t> next{0};
        std::atomic<size_t> finished{0}; // jobs done, or never to be started (after a throw)
        std::exception_ptr error; // the first job's exception, guarded by mutex_
    };
    void workerLoop(int number); // 1..: the caller of run() is number 0
    void drain(Run& run, int number);

    std::vector<std::thread> workers_;
    std::mutex runMutex_; // one run() at a time
    std::mutex mutex_;
    std::condition_variable wake_, done_, gate_;
    std::atomic<int> allowed_{kMaxThreads};
    std::shared_ptr<Run> current_;
    std::atomic<uint64_t> generation_{0};
    bool stop_ = false;
    bool givesWay_ = false;
    std::atomic<bool> serial_{false};
    std::atomic<bool> running_{false}; // (runMutex_ held: busy())
};

// While one is alive, pools that give way wait before their next block. Its holder must never wait for such a pool.
struct PenFirst {
    PenFirst();
    ~PenFirst();
    PenFirst(const PenFirst&) = delete;
    PenFirst& operator=(const PenFirst&) = delete;
    static void wait(); // (a pool that gives way, between blocks)
};

// While one is alive, poolFor on this thread runs inline: background work (a stroke's undo packing after the
// release) that must never hold the pool the frame's dabs use.
struct PoolInline {
    PoolInline() { ++depth(); }
    ~PoolInline() { --depth(); }
    PoolInline(const PoolInline&) = delete;
    PoolInline& operator=(const PoolInline&) = delete;
    static int& depth() {
        thread_local int d = 0;
        return d;
    }
};

// While one is alive, poolFor on this thread uses `pool` instead of the shared one: work beside the pen for which a frame's own must never have to go inline.
struct PoolInstead {
    explicit PoolInstead(ThreadPool& pool) : was_(current()) { current() = &pool; }
    ~PoolInstead() { current() = was_; }
    PoolInstead(const PoolInstead&) = delete;
    PoolInstead& operator=(const PoolInstead&) = delete;
    static ThreadPool*& current() {
        thread_local ThreadPool* p = nullptr;
        return p;
    }

private:
    ThreadPool* was_;
};

// While one is alive, the calling thread runs at a lower priority than the frame's (a stroke's undo packing after the
// release, #184: at the same priority it slowed the next frames' pool work up to 5x on the floor tier); the old
// priority comes back after (std::async may run on a pooled thread). Best effort: nothing if the system refuses.
class LowerThreadPriority {
public:
    LowerThreadPriority();
    ~LowerThreadPriority();
    LowerThreadPriority(const LowerThreadPriority&) = delete;
    LowerThreadPriority& operator=(const LowerThreadPriority&) = delete;
private:
    int old_ = 0;
    bool set_ = false;
};

// The calling thread, the one that draws, goes before the app's own workers from now on. On Windows a stroke being laid on a big model
// (every core at the same priority) kept the drawing waiting for up to 20 ms at a time. Only there: elsewhere a program may not raise
// itself (Linux), or its main thread goes first already (macOS). SF_DRAW_FIRST=0 leaves it as it was, to compare. False: refused.
bool drawingThreadFirst();

// Calls fn(begin, end) for the blocks [b * block, min(n, (b + 1) * block)) of [0, n) on the shared pool.
// Each block is one call, so per-block partial results indexed by begin / block are deterministic. Fewer than
// `minBlocks` blocks run inline, in order (waking threads would cost more than the work).
template <class F>
void poolFor(size_t n, F&& fn, size_t block = 4096, size_t minBlocks = 4) {
    if (n == 0) return;
    block = std::max<size_t>(block, 1);
    const size_t blocks = (n + block - 1) / block;
    if (blocks < std::max<size_t>(minBlocks, 2) || PoolInline::depth() > 0) {
        for (size_t b = 0; b < blocks; ++b) fn(b * block, std::min(n, (b + 1) * block));
        return;
    }
    const std::function<void(size_t)> job = [&](size_t b) { fn(b * block, std::min(n, (b + 1) * block)); };
    (PoolInstead::current() ? *PoolInstead::current() : ThreadPool::shared()).run(blocks, job);
}

} // namespace sf
