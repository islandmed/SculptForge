// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The coarse preview's own thread (Renderer::postStrokePreview): its jobs one after the other, in the order given. The main thread neither
// waits for a dab nor works one out; it sends the points that are ready. Jobs run without the pool: that takes one job at a time, and a
// solver's pass that found it taken would run on one thread.
#pragma once

#include "core/TraceSpans.h"
#include "core/ThreadPool.h"

#include <condition_variable>
#include <deque>
#include <functional>
#include <mutex>
#include <thread>
#include <utility>

namespace sf {

class PreviewWorker {
public:
    PreviewWorker() = default;
    ~PreviewWorker() {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            quit_ = true;
            jobs_.clear();
        }
        wake_.notify_all();
        if (thread_.joinable()) thread_.join();
    }
    PreviewWorker(const PreviewWorker&) = delete;
    PreviewWorker& operator=(const PreviewWorker&) = delete;

    void post(std::function<void()> job) {
        {
            spans::Span sp("M.postLock");
            std::lock_guard<std::mutex> lock(mutex_);
            sp.end();
            if (jobs_.empty() && !running_) posted_ = spans::now(); // (the thread sleeps: how long it takes to wake)
            if (failed_) return;
            try { // (the thread first: a job queued with none to run it would be waited for without end)
                if (!thread_.joinable()) thread_ = std::thread([this] { loop(); });
                jobs_.push_back(std::move(job));
            } catch (...) {
                failed_ = true;
                jobs_.clear();
            }
        }
        wake_.notify_all();
    }
    // Until every job given has run.
    void wait() {
        spans::Span sp("M.waitPreview");
        std::unique_lock<std::mutex> lock(mutex_);
        idle_.wait(lock, [this] { return jobs_.empty() && !running_; });
    }
    // Those not begun are dropped, the one running is waited for.
    void cancel() {
        spans::Span sp("M.cancelPreview");
        std::unique_lock<std::mutex> lock(mutex_);
        jobs_.clear();
        idle_.wait(lock, [this] { return !running_; });
    }
    // Whether more jobs wait (asked from within one).
    bool more() {
        std::lock_guard<std::mutex> lock(mutex_);
        return !jobs_.empty();
    }
    // A job threw (no memory), or the system gave no thread: the ones after it were dropped and none is taken until reset.
    bool failed() {
        std::lock_guard<std::mutex> lock(mutex_);
        return failed_;
    }
    // As if a job had thrown (the main thread's part of the work ran out of memory).
    void fail() {
        cancel();
        std::lock_guard<std::mutex> lock(mutex_);
        failed_ = true;
    }
    void reset() {
        cancel();
        std::lock_guard<std::mutex> lock(mutex_);
        failed_ = false;
    }

private:
    void loop() {
        PoolInline alone;
        for (;;) {
            std::function<void()> job;
            {
                std::unique_lock<std::mutex> lock(mutex_);
                wake_.wait(lock, [this] { return quit_ || !jobs_.empty(); });
                if (quit_) return;
                job = std::move(jobs_.front());
                jobs_.pop_front();
                running_ = true;
                if (posted_ > 0.0) spans::point("V.wakeMs", spans::now(), (spans::now() - posted_) * 1e3), posted_ = 0.0;
            }
            bool threw = false;
            try {
                spans::Span sp("V.job");
                job();
            } catch (...) {
                threw = true;
            }
            job = nullptr; // (what it holds goes before anybody is told it is done)
            {
                std::lock_guard<std::mutex> lock(mutex_);
                running_ = false;
                if (threw) failed_ = true, jobs_.clear();
            }
            idle_.notify_all();
        }
    }
    std::thread thread_;
    std::mutex mutex_;
    std::condition_variable wake_, idle_;
    std::deque<std::function<void()>> jobs_;
    double posted_ = 0.0;
    bool running_ = false, quit_ = false, failed_ = false;
};

} // namespace sf
