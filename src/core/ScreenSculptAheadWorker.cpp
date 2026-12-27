// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/ScreenSculptAheadWorker.h"

#include "core/ThreadPool.h"

#include <algorithm>
#include <chrono>
#include <new>
#include <utility>

namespace sf {

LayAheadWorker::LayAheadWorker(int threads) : thread_([this, threads] { loop(threads); }) {}

LayAheadWorker::~LayAheadWorker() {
    {
        std::lock_guard lock(mutex_);
        end_ = true;
        if (job_) job_->stop = true;
    }
    work_.notify_all();
    thread_.join();
}

bool LayAheadWorker::begin(Stroke s) {
    std::lock_guard lock(mutex_);
    if (job_ || !s.held || !s.mesh) return false;
    job_ = std::make_shared<Job>();
    job_->s = std::move(s);
    figures_ = {};
    work_.notify_all();
    return true;
}

size_t LayAheadWorker::fed(const void* held) const {
    std::lock_guard lock(mutex_);
    return job_ && job_->s.held.get() == held ? job_->dabs.size() : 0;
}

void LayAheadWorker::feed(const void* held, const std::vector<ScreenSculpt::OnMesh>& more) {
    if (more.empty()) return;
    std::lock_guard lock(mutex_);
    if (!job_ || job_->s.held.get() != held || job_->taken) return;
    job_->dabs.insert(job_->dabs.end(), more.begin(), more.end());
    work_.notify_all();
}

std::shared_ptr<const LayAhead::Seen> LayAheadWorker::seen(const void* held) const {
    std::lock_guard lock(mutex_);
    return job_ && job_->s.held.get() == held && !job_->stop ? job_->store.seen() : nullptr;
}

void LayAheadWorker::leave() {
    gone_.push_back(std::move(job_));
    job_.reset();
    work_.notify_all();
}

void LayAheadWorker::drop(const void* held) {
    std::unique_lock lock(mutex_);
    if (!job_ || job_->s.held.get() != held) return;
    job_->stop = true;
    still_.wait(lock, [&] { return !job_->reading; });
    leave();
}

LayAhead* LayAheadWorker::take(const void* held) {
    std::unique_lock lock(mutex_);
    if (!job_ || job_->s.held.get() != held) return nullptr;
    job_->taken = true;
    still_.wait(lock, [&] { return !job_->reading; });
    if (!job_->stop && job_->begun && job_->store.dabs() > 0) {
        job_->store.unshow();
        return &job_->store;
    }
    leave();
    return nullptr;
}

void LayAheadWorker::rest(const void* held) {
    std::unique_lock lock(mutex_);
    if (job_ && job_->s.held.get() == held && !job_->reading) leave();
}

LayAheadWorker::Figures LayAheadWorker::figures() const {
    std::lock_guard lock(mutex_);
    return figures_;
}

void LayAheadWorker::loop(int threads) {
    ThreadPool own(std::max(threads, 1));
    const PoolInstead instead(own);
    std::unique_lock lock(mutex_);
    const auto next = [this] { return job_ && !job_->stop && !job_->taken && (!job_->begun || job_->dabs.size() > job_->store.dabs()); };
    for (;;) {
        work_.wait(lock, [&] { return end_ || !gone_.empty() || next(); });
        if (end_) return;
        if (!next()) { // (memory last: nobody waits for it)
            std::deque<std::shared_ptr<Job>> gone = std::exchange(gone_, {});
            lock.unlock();
            gone.clear();
            lock.lock();
            continue;
        }
        const std::shared_ptr<Job> job = job_;
        job->reading = true;
        const bool begins = !job->begun;
        const std::vector<ScreenSculpt::OnMesh> dabs(job->dabs.begin(), job->dabs.begin() + std::ptrdiff_t(std::min(job->dabs.size(), job->store.dabs() + kBatch)));
        lock.unlock();
        const auto t0 = std::chrono::steady_clock::now();
        bool over = false;
        try {
            if (begins) job->store.begin(*job->s.mesh, job->s.scratch, job->s.image, job->s.shows, job->s.beside);
            else job->store.add(dabs, [&job] { return job->stop.load(std::memory_order_relaxed); });
        } catch (const std::bad_alloc&) {
            over = true;
        }
        const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        const size_t bytes = job->store.bytes();
        over = over || bytes > job->s.limit;
        if (over) job->store.clear(); // (its memory at once)
        lock.lock();
        job->begun = true, job->reading = false;
        if (over) job->stop = true;
        figures_.batches += !begins, figures_.dabs = job->store.dabs(), figures_.bytes = std::max(figures_.bytes, bytes), figures_.ms += ms, figures_.longest = std::max(figures_.longest, ms);
        figures_.over = figures_.over || over;
        still_.notify_all();
    }
}

} // namespace sf
