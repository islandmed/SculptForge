// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <mutex>
#include <new>
#include <thread>
#include <vector>

namespace sf {

// What is known of the points met so far: four bytes for each of the mesh's, room for the thing itself only for those. (Points met far apart: in pages of
// neighbours each brings its whole page, on a big model all of it.)
template <class T> class Met {
public:
    void begin(size_t points) {
        using Slot = std::atomic<uint32_t>;
        static_assert(sizeof(Slot) == sizeof(uint32_t) && Slot::is_always_lock_free);
        slot_.reset(static_cast<Slot*>(std::calloc(std::max<size_t>(points, 1), sizeof(Slot)))); // (0 is free; the system gives the room out as it is touched)
        if (!slot_) throw std::bad_alloc();
        chunks_.clear(), chunks_.resize(points / kChunk + 1), count_ = 0, points_ = points;
    }
    // Any number of threads, any points: whoever meets one first makes it, `make`(T&), and the others wait for that. `make` throws (memory ran out): so does
    // this, the point is as if it had not been met, and the next to ask makes it.
    template <class Make> T& once(uint32_t v, Make&& make) {
        std::atomic<uint32_t>& slot = slot_.get()[v];
        for (;;) {
            uint32_t at = slot.load(std::memory_order_acquire);
            if (at == 0 && slot.compare_exchange_strong(at, kBusy, std::memory_order_acquire)) {
                try {
                    {
                        const std::lock_guard<std::mutex> lock(growing_);
                        if (count_ / kChunk == chunks_.size()) throw std::bad_alloc(); // (a throw leaves its place unused: more of them than there is room for)
                        if (auto& chunk = chunks_[count_ / kChunk]; !chunk) chunk = std::make_unique<std::array<T, kChunk>>();
                        at = ++count_;
                    }
                    T& it = (*chunks_[(at - 1) / kChunk])[(at - 1) % kChunk];
                    make(it);
                    slot.store(at, std::memory_order_release);
                    return it;
                } catch (...) {
                    slot.store(0, std::memory_order_release); // (left busy, the others would wait for ever)
                    throw;
                }
            }
            if (at != 0 && at != kBusy) return (*chunks_[(at - 1) / kChunk])[(at - 1) % kChunk];
            std::this_thread::yield();
        }
    }
    T& at(uint32_t v) { return once(v, [](T&) {}); }
    size_t bytes() const { return points_ * sizeof(uint32_t) + (count_ + kChunk - 1) / kChunk * kChunk * sizeof(T); } // at most

private:
    static constexpr size_t kChunk = 4096;
    static constexpr uint32_t kBusy = ~0u;
    std::unique_ptr<std::atomic<uint32_t>, decltype(&std::free)> slot_{nullptr, &std::free};
    std::vector<std::unique_ptr<std::array<T, kChunk>>> chunks_;
    std::mutex growing_;
    uint32_t count_ = 0;
    size_t points_ = 0;
};

} // namespace sf
