// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai/HttpWorkers.h"

#include "ai/Http.h"

#include <chrono>

namespace sf::ai {

HttpWorkers::HttpWorkers() : shared_(std::make_shared<Shared>()) {}

HttpWorkers::~HttpWorkers() { stop(kStopWaitMs); }

void HttpWorkers::reap() {
    for (size_t i = 0; i < workers_.size();) {
        if (*workers_[i].done) {
            workers_[i].thread.join();
            workers_.erase(workers_.begin() + long(i));
        } else {
            ++i;
        }
    }
}

bool HttpWorkers::start(std::function<void()> job) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (stopped_) return false;
    reap();
    auto done = std::make_shared<std::atomic<bool>>(false);
    std::shared_ptr<Shared> shared = shared_;
    {
        std::lock_guard<std::mutex> l(shared->mutex);
        ++shared->running;
    }
    workers_.push_back({std::thread([job = std::move(job), done, shared] {
                            struct Finish {
                                std::atomic<bool>& done;
                                Shared& shared;
                                ~Finish() {
                                    std::lock_guard<std::mutex> l(shared.mutex);
                                    done = true;
                                    --shared.running;
                                    shared.finished.notify_all();
                                }
                            } finish{*done, *shared};
                            bindRequestCancel(&shared->cancel);
                            job();
                        }),
                        done});
    return true;
}

size_t HttpWorkers::stop(int maxMs) {
    std::lock_guard<std::mutex> lock(mutex_);
    stopped_ = true;
    if (workers_.empty()) return 0;
    shared_->cancel = true; // (each transfer of theirs notices within about a second)
    cancelRequests(&shared_->cancel);
    {
        std::unique_lock<std::mutex> l(shared_->mutex);
        shared_->finished.wait_for(l, std::chrono::milliseconds(maxMs), [&] { return shared_->running == 0; });
    }
    reap();
    for (Worker& w : workers_) w.thread.detach(); // still blocked after the wait: the process ends without them
    const size_t left = workers_.size();
    workers_.clear();
    return left;
}

size_t HttpWorkers::running() const {
    std::lock_guard<std::mutex> l(shared_->mutex);
    return shared_->running;
}

} // namespace sf::ai
