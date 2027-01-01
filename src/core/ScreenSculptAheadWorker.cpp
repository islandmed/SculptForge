// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/ScreenSculptAheadWorker.h"

#include "core/ThreadPool.h"

#include <algorithm>
#include <chrono>
#include <new>
#include <utility>

namespace sf {

LayAheadWorker::LayAheadWorker(int threads, int all, int trailing)
    : threads_(std::max(threads, 1)), all_(std::max(all, threads_)), trailing_(std::clamp(trailing, 0, threads_)), pool_(all_), thread_([this] { loop(); }) {
    pool_.allow(threads_);
}

void LayAheadWorker::trails(bool behind) {
    std::lock_guard lock(mutex_);
    if (job_ && !job_->taken && !job_->stop) pool_.allow(behind ? trailing_ : threads_);
}

LayAheadWorker::~LayAheadWorker() {
    {
        std::lock_guard lock(mutex_);
        end_ = true;
        if (job_) job_->stop = true;
        hurryUp();
    }
    work_.notify_all();
    thread_.join();
}

bool LayAheadWorker::begin(Stroke s) {
    std::lock_guard lock(mutex_);
    if (job_ || !s.held || !s.mesh) return false;
    job_ = std::make_shared<Job>();
    job_->s = std::move(s);
    pool_.allow(threads_);
    figures_ = {}, back_ = nullptr;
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
    if (!job_ || job_->s.held.get() != held || job_->taken || job_->s.anew) return;
    job_->dabs.insert(job_->dabs.end(), more.begin(), more.end());
    work_.notify_all();
}

size_t LayAheadWorker::asked(const void* held) const {
    std::lock_guard lock(mutex_);
    return job_ && job_->s.held.get() == held ? job_->asked.size() : 0;
}

size_t LayAheadWorker::doneAgain() const {
    std::lock_guard lock(mutex_);
    return job_ && job_->stands ? job_->done : 0;
}

void LayAheadWorker::ask(const void* held, const std::vector<ScreenSculpt::Dab>& more) {
    if (more.empty()) return;
    std::lock_guard lock(mutex_);
    if (!job_ || job_->s.held.get() != held || job_->taken || !job_->s.anew) return;
    job_->asked.insert(job_->asked.end(), more.begin(), more.end());
    work_.notify_all();
}

ScreenSculpt* LayAheadWorker::again(const void* held, size_t& done) {
    std::lock_guard lock(mutex_);
    if (!job_ || job_->s.held.get() != held || !job_->taken || !job_->to || !job_->stands) return nullptr;
    done = job_->done;
    return job_->to.get();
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

void LayAheadWorker::stop(const void* held) {
    std::lock_guard lock(mutex_);
    if (job_ && job_->s.held.get() == held) job_->stop = true, hurryUp();
}

void LayAheadWorker::drop(const void* held) {
    std::unique_lock lock(mutex_);
    if (!job_ || job_->s.held.get() != held) return;
    job_->stop = true;
    hurryUp();
    still_.wait(lock, [&] { return !job_->reading; });
    leave();
}

bool LayAheadWorker::reads() const {
    std::lock_guard lock(mutex_);
    return job_ && !job_->taken && (!job_->stop || job_->reading);
}

const void* LayAheadWorker::dropReader() {
    std::unique_lock lock(mutex_);
    if (!job_ || job_->taken || (job_->stop && !job_->reading)) return nullptr; // (taken: whoever lays it has the mesh)
    const void* const held = job_->s.held.get();
    job_->stop = true;
    hurryUp();
    still_.wait(lock, [&] { return !job_->reading; });
    leave();
    return held;
}

LayAhead* LayAheadWorker::take(const void* held) {
    std::unique_lock lock(mutex_);
    if (!job_ || job_->s.held.get() != held) return nullptr;
    job_->taken = job_->hurry = true; // (hurry: no more dabs find their places here, all the threads are faster at it)
    hurryUp();
    const auto t0 = std::chrono::steady_clock::now();
    still_.wait(lock, [&] { return !job_->reading; });
    figures_.waited = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    if (!job_->stop && job_->begun && job_->store.dabs() > 0) {
        job_->store.unshow();
        return &job_->store;
    }
    if (!(job_->to && job_->stands)) leave(); // (over the limit its places still hold: again())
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

size_t LayAheadWorker::owed() const {
    std::lock_guard lock(mutex_);
    return owed_;
}

void LayAheadWorker::giveBack(std::function<void()> back) {
    std::lock_guard lock(mutex_);
    if (job_) return;
    back_ = std::move(back);
    work_.notify_all();
}

void LayAheadWorker::loop() {
    const PoolInstead instead(pool_);
    std::unique_lock lock(mutex_);
    const auto next = [this] { return job_ && !job_->stop && !job_->taken && (!job_->begun || job_->dabs.size() > job_->store.dabs() || (job_->s.anew && job_->asked.size() > job_->done)); };
    for (;;) {
        work_.wait(lock, [&] { return end_ || !gone_.empty() || back_ || next(); });
        if (end_) return;
        if (!next()) { // (memory last: nobody waits for it)
            if (gone_.empty()) {
                const std::function<void()> back = std::exchange(back_, nullptr);
                owed_ = 0;
                lock.unlock();
                back();
                lock.lock();
                continue;
            }
            std::deque<std::shared_ptr<Job>> gone = std::exchange(gone_, {});
            for (const auto& job : gone) owed_ += job->store.bytes();
            lock.unlock();
            PictureMemory* account = nullptr;
            for (const auto& job : gone) account = job->s.account ? job->s.account : account;
            gone.clear();
            if (account) // (a stroke begun since tells its own with its first batch)
                for (const auto kind : {PictureMemory::Kind::Ahead, PictureMemory::Kind::Copies, PictureMemory::Kind::Boxes}) account->has(kind, 0);
            lock.lock();
            continue;
        }
        const std::shared_ptr<Job> job = job_;
        job->reading = true;
        const bool begins = !job->begun;
        std::vector<ScreenSculpt::OnMesh> dabs(job->dabs.begin(), job->dabs.begin() + std::ptrdiff_t(std::min(job->dabs.size(), job->store.dabs() + job->s.batch)));
        const std::vector<ScreenSculpt::Dab> asked(job->asked.begin() + std::ptrdiff_t(job->done), job->asked.begin() + std::ptrdiff_t(std::min(job->asked.size(), job->done + kAgain)));
        const bool more = job->dabs.size() > dabs.size() || job->asked.size() > job->done + asked.size();
        lock.unlock();
        const auto t0 = std::chrono::steady_clock::now();
        bool over = false;
        double again = 0.0;
        size_t done = 0;
        std::vector<ScreenSculpt::OnMesh> found;
        bool stands = job->stands;
        const auto halt = [&job] { return job->stop.load(std::memory_order_relaxed); };
        const auto unread = [&job] { return job->hurry.load(std::memory_order_relaxed); }; // (the pen has lifted: no ray asks for the boxes any more)
        try {
            if (!begins && !asked.empty()) {
                if (!job->to) job->to = std::make_unique<ScreenSculpt>(), stands = job->s.anew(*job->to, asked) && job->to->stand();
                for (; stands && done < asked.size() && !halt() && !job->hurry.load(std::memory_order_relaxed); ++done) {
                    if (job->s.tell) job->s.tell(job->store.seen());
                    job->to->dab(asked[done]);
                    stands = job->to->stand();
                }
                if (stands) found = job->to->settled(job->dabs.size()), dabs.insert(dabs.end(), found.begin(), found.end()); // (nobody else writes `dabs` of such a stroke)
                again = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
            }
            if (begins && job->s.weigh) job->s.scratch.weights = job->s.weigh();
            if (begins) job->store.begin(*job->s.mesh, job->s.scratch, job->s.image, job->s.shows, job->s.beside);
            else if (stands || !job->s.anew) job->store.add(dabs, halt, more, unread);
        } catch (const std::bad_alloc&) {
            over = true, stands = false; // (`to` may have half a dab: all of it is done again at the lay)
        }
        const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        const size_t bytes = job->store.bytes();
        const LayAhead::Cost cost = job->store.cost();
        over = over || bytes > job->s.limit || (job->s.account && !job->s.account->room(PictureMemory::Kind::Ahead, bytes));
        if (over) job->store.clear(); // (its memory at once)
        bool unshown = false;
        if (PictureMemory* const a = job->s.account) {
            a->has(PictureMemory::Kind::Ahead, over ? 0 : bytes), a->has(PictureMemory::Kind::Copies, over ? 0 : job->store.copies());
            unshown = !over && a->mustGo(PictureMemory::Kind::Copies);
            if (unshown) job->store.unshow();
            if (over || unshown) a->has(PictureMemory::Kind::Boxes, 0);
        }
        lock.lock();
        job->begun = true, job->reading = false;
        job->dabs.insert(job->dabs.end(), found.begin(), found.end());
        job->done += done, job->stands = stands;
        if (over || (job->s.anew && job->to && !stands)) job->stop = true;
        figures_.batches += !begins, figures_.dabs = job->store.dabs(), figures_.bytes = std::max(figures_.bytes, bytes), figures_.ms += ms, figures_.again += again, figures_.longest = std::max(figures_.longest, ms);
        figures_.unshown = figures_.unshown || unshown;
        figures_.over = figures_.over || over, figures_.cost = cost;
        still_.notify_all();
    }
}

} // namespace sf
