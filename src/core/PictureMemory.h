// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// One account of what the picture strokes keep beside the model so that nobody waits for it: what is laid ahead while the pen draws (LayAheadWorker) and what
// Smooth has read of the model at rest. One sum, and one place that says no. When it runs short, what was read at rest goes first: it costs a press a moment, what
// is laid ahead costs the end of a stroke seconds.
#pragma once

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>

namespace sf {

class PictureMemory {
public:
    static constexpr size_t kMost = size_t(700) << 20;
    static constexpr size_t kSpare = size_t(64) << 20; // so much before the end what was read at rest has to go: the frame loop needs a moment for it
    enum class Kind : uint8_t { Ahead, Copies, Boxes, Rest, Count }; // laid ahead: its points, older ones still being read, the pen's boxes; read at rest

    static PictureMemory& shared() {
        static PictureMemory one;
        return one;
    }
    // Any thread, each kind by its one owner: there is so much of it now (0: none).
    void has(Kind kind, size_t bytes) { held_[size_t(kind)].store(bytes, std::memory_order_relaxed); }
    size_t of(Kind kind) const { return held_[size_t(kind)].load(std::memory_order_relaxed); }
    size_t all() const {
        size_t sum = 0;
        for (const auto& h : held_) sum += h.load(std::memory_order_relaxed);
        return sum;
    }
    // May there be `bytes` of this kind, in place of what there is of it? For what is laid ahead, what was read at rest is no hindrance: it goes.
    bool room(Kind kind, size_t bytes) const {
        size_t others = 0;
        for (size_t k = 0; k < held_.size(); ++k)
            if (Kind(k) != kind && Kind(k) != Kind::Rest) others += of(Kind(k));
        return others + bytes + (kind == Kind::Rest ? kSpare : 0) <= kMost;
    }
    // Its owner gives it back as soon as nothing reads it, and has(Rest, 0). Asked every frame, with a stroke going too.
    bool restMustGo() const { return of(Kind::Rest) > 0 && all() + kSpare > kMost; }

private:
    std::array<std::atomic<size_t>, size_t(Kind::Count)> held_{};
};

} // namespace sf
