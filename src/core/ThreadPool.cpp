// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/ThreadPool.h"

#include <algorithm>
#include <optional>
#include <cerrno>
#include <cstdlib>
#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#elif defined(__APPLE__)
#include <pthread.h>
#include <sys/qos.h>
#elif defined(__linux__)
#include <sys/resource.h>
#include <sys/syscall.h>
#include <unistd.h>
#endif

namespace sf {

namespace {
thread_local bool insidePoolJob = false;
}

LowerThreadPriority::LowerThreadPriority() {
#if defined(_WIN32)
    old_ = GetThreadPriority(GetCurrentThread());
    set_ = old_ != THREAD_PRIORITY_ERROR_RETURN && SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
#elif defined(__APPLE__)
    set_ = pthread_set_qos_class_self_np(QOS_CLASS_UTILITY, 0) == 0; // (std::async: a thread of its own here)
#elif defined(__linux__)
    const id_t tid = static_cast<id_t>(syscall(SYS_gettid)); // (per thread on Linux: its own nice)
    errno = 0;
    old_ = getpriority(PRIO_PROCESS, tid);
    set_ = errno == 0 && setpriority(PRIO_PROCESS, tid, std::min(old_ + 10, 19)) == 0;
#endif
}

LowerThreadPriority::~LowerThreadPriority() {
    if (!set_) return;
#if defined(_WIN32)
    SetThreadPriority(GetCurrentThread(), old_);
#elif defined(__linux__)
    setpriority(PRIO_PROCESS, static_cast<id_t>(syscall(SYS_gettid)), old_); // (may be refused unprivileged: harmless)
#endif
}

bool drawingThreadFirst() {
#if defined(_WIN32)
    if (const char* v = std::getenv("SF_DRAW_FIRST"); v && *v == '0') return true;
    return SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_HIGHEST) != 0;
#else
    return true;
#endif
}

ThreadPool::ThreadPool(int threads, bool lower) {
    for (int i = 1; i < threads; ++i)
        workers_.emplace_back([this, lower] {
            std::optional<LowerThreadPriority> below;
            if (lower) below.emplace();
            workerLoop();
        });
}

ThreadPool::~ThreadPool() {
    {
        std::lock_guard lock(mutex_);
        stop_ = true;
    }
    wake_.notify_all();
    for (auto& t : workers_) t.join();
}

namespace {
std::atomic<int> g_penFirst{0};
std::mutex g_penMutex;
std::condition_variable g_penDone;
std::atomic<int> g_sharedThreads{0};
std::atomic<bool> g_sharedMade{false};
} // namespace

bool ThreadPool::setSharedThreadCount(int threads) {
    g_sharedThreads.store(std::clamp(threads, 0, kMaxThreads));
    return !g_sharedMade.load();
}

int ThreadPool::sharedSizeFor(int requested, int env, unsigned hardware) {
    const int wanted = requested > 0 ? requested : env;
    if (wanted > 0) return std::min(wanted, kMaxThreads);
    return int(std::clamp(hardware, 1u, unsigned(kDefaultMaxThreads)));
}

ThreadPool& ThreadPool::shared() {
    static ThreadPool pool([] {
        g_sharedMade.store(true);
        // SF_THREADS: a parallel test run (tools/test/run.py --threads-per-test) gives each process its share of
        // the cores; ten processes with a pool as big as the machine each spend their time waiting for a core.
        const char* env = std::getenv("SF_THREADS");
        return sharedSizeFor(g_sharedThreads.load(), env ? std::atoi(env) : 0, std::thread::hardware_concurrency());
    }());
    return pool;
}

// Runs jobs of `run` until none are left; returns how many this thread ran. A job's exception stays in run.error
// and no further job starts: thrown through here, it left run() waiting for ever (its Run gone, workers still in it).
PenFirst::PenFirst() { ++g_penFirst; }

PenFirst::~PenFirst() {
    {
        std::lock_guard lock(g_penMutex);
        --g_penFirst;
    }
    g_penDone.notify_all();
}

void PenFirst::wait() {
    if (g_penFirst.load(std::memory_order_relaxed) == 0) return;
    std::unique_lock lock(g_penMutex);
    g_penDone.wait(lock, [] { return g_penFirst == 0; });
}

size_t ThreadPool::drain(Run& run) {
    const bool wasInside = insidePoolJob;
    insidePoolJob = true;
    size_t ran = 0;
    try {
        for (;; ++ran) {
            if (givesWay_) PenFirst::wait();
            const size_t i = run.next.fetch_add(1);
            if (i >= run.count) break;
            (*run.job)(i);
        }
    } catch (...) {
        run.next.store(run.count);
        std::lock_guard lock(mutex_);
        if (!run.error) run.error = std::current_exception();
    }
    insidePoolJob = wasInside;
    return ran;
}

void ThreadPool::workerLoop() {
    uint64_t seen = 0;
    std::unique_lock lock(mutex_);
    for (;;) {
        // Brush strokes run one job after another: spin a little before sleeping, so the next dab's job
        // doesn't wait for the thread to wake up.
        lock.unlock();
        for (int i = 0; i < 1000 && generation_.load(std::memory_order_relaxed) == seen; ++i) std::this_thread::yield();
        lock.lock();
        wake_.wait(lock, [&] { return stop_ || generation_ != seen; });
        if (stop_) return;
        seen = generation_;
        Run* run = current_;
        if (!run) continue;
        ++run->users;
        lock.unlock();
        const size_t ran = drain(*run);
        lock.lock();
        run->finished += ran;
        if (--run->users == 0 && (run->finished == run->count || run->error)) done_.notify_all();
    }
}

void ThreadPool::run(size_t count, const std::function<void(size_t)>& job) {
    if (count == 0) return;
    std::unique_lock runLock(runMutex_, std::defer_lock);
    const bool alone = count == 1 || workers_.empty() || serial_ || insidePoolJob;
    size_t first = 0; // (the jobs before it are done)
    if (alone) {
        for (; first < count; ++first) job(first);
        return;
    }
    // Taken: one job here, then asked again. What holds it is mostly a frame's short run; a packing of 88 MB that met one went
    // on alone to its end, 830 ms in place of 140.
    while (!runLock.try_lock()) {
        job(first);
        if (++first < count) continue;
        ++takenHere();
        return;
    }
    running_.store(true, std::memory_order_relaxed);
    struct Clear { std::atomic<bool>& b; ~Clear() { b.store(false, std::memory_order_relaxed); } } clear{running_};
    Run run;
    run.job = &job;
    run.count = count;
    run.next = run.finished = first;
    {
        std::lock_guard lock(mutex_);
        current_ = &run;
        ++generation_;
    }
    wake_.notify_all();
    const size_t ran = drain(run);
    std::unique_lock lock(mutex_);
    run.finished += ran;
    done_.wait(lock, [&] { return run.users == 0 && (run.finished == run.count || run.error); });
    current_ = nullptr;
    if (run.error) std::rethrow_exception(run.error);
}

} // namespace sf
