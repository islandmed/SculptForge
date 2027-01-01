// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/ThreadPool.h"

#include <algorithm>
#include <optional>
#include <cerrno>
#include <cstdlib>
#include <utility>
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
        workers_.emplace_back([this, lower, i] {
            std::optional<LowerThreadPriority> below;
            if (lower) below.emplace();
            workerLoop(i);
        });
}

ThreadPool::~ThreadPool() {
    {
        std::lock_guard lock(mutex_);
        stop_ = true;
    }
    wake_.notify_all();
    gate_.notify_all();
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

// Runs jobs of `run` until none are left, and counts each as done by itself. A job's exception stays in run.error and no
// further job starts (those count as done): thrown through here, it left run() waiting for ever.
void ThreadPool::allow(int threads) {
    {
        std::lock_guard lock(mutex_);
        allowed_ = threads;
    }
    gate_.notify_all();
}

void ThreadPool::drain(Run& run, int number) {
    const bool wasInside = insidePoolJob;
    insidePoolJob = true;
    for (;;) {
        if (givesWay_) PenFirst::wait();
        if (number >= allowed_.load(std::memory_order_relaxed)) { // (before a job is claimed: nobody waits for one of this thread's)
            std::unique_lock lock(mutex_);
            gate_.wait(lock, [&] { return stop_ || number < allowed_ || run.next.load() >= run.count; });
        }
        const size_t i = run.next.fetch_add(1);
        if (i >= run.count) break;
        size_t done = 1;
        try {
            (*run.job)(i);
        } catch (...) {
            const size_t unstarted = run.next.exchange(run.count);
            if (unstarted < run.count) done += run.count - unstarted;
            std::lock_guard lock(mutex_);
            if (!run.error) run.error = std::current_exception();
        }
        if (run.finished.fetch_add(done) + done == run.count) {
            std::lock_guard lock(mutex_); // (run() is either before its look at the count or asleep)
            done_.notify_all();
            gate_.notify_all(); // (the held ones have nothing left to wait for)
        }
    }
    insidePoolJob = wasInside;
}

void ThreadPool::workerLoop(int number) {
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
        std::shared_ptr<Run> run = current_;
        if (!run) continue;
        lock.unlock();
        drain(*run, number);
        run.reset();
        lock.lock();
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
    const auto run = std::make_shared<Run>();
    run->job = &job;
    run->count = count;
    run->next = first;
    run->finished = first;
    {
        std::lock_guard lock(mutex_);
        current_ = run;
        ++generation_;
    }
    wake_.notify_all();
    drain(*run, 0);
    std::unique_lock lock(mutex_);
    done_.wait(lock, [&] { return run->finished.load() == count; });
    current_.reset();
    if (run->error) std::rethrow_exception(std::exchange(run->error, nullptr)); // (it dies here, not with a late worker)
}

} // namespace sf
