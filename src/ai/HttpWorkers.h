// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The threads that wait on the network (the update check, the member sign-in, an update's download) belong to an
// owner that ends them before the program does. A detached one could still be running while the process exits and
// its libraries tear down (TLS's exit cleanup under a handshake: a crash on quit). stop() cancels the requests its
// threads have in progress (only theirs: ai::bindRequestCancel) and joins the threads, waiting at most the given time.
#pragma once

#include <atomic>
#include <condition_variable>
#include <cstddef>
#include <functional>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

namespace sf::ai {

class HttpWorkers {
public:
    HttpWorkers();
    ~HttpWorkers(); // stop(kStopWaitMs)
    HttpWorkers(const HttpWorkers&) = delete;
    HttpWorkers& operator=(const HttpWorkers&) = delete;

    static constexpr int kStopWaitMs = 2000; // how long quitting waits for them

    // Runs `job` on a thread of its own (finished ones are joined here). After stop(), nothing more starts: false.
    bool start(std::function<void()> job);
    // Cancels the requests in progress and joins every thread, waiting at most `maxMs`. Returns how many are still
    // running after that (left detached: the caller ends the process without its exit cleanup, main.cpp).
    size_t stop(int maxMs = kStopWaitMs);
    size_t running() const;

private:
    struct Shared { // (outlives this object for a thread left running)
        std::mutex mutex;
        std::condition_variable finished;
        size_t running = 0;
        std::atomic<bool> cancel{false}; // the threads' requests (ai::bindRequestCancel)
    };
    struct Worker {
        std::thread thread;
        std::shared_ptr<std::atomic<bool>> done;
    };
    void reap(); // joins the finished ones (mutex_ held)
    std::shared_ptr<Shared> shared_;
    mutable std::mutex mutex_;
    std::vector<Worker> workers_;
    bool stopped_ = false;
};

} // namespace sf::ai
