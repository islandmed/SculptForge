// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// One account of what the picture strokes keep beside the model so that the pen and the end of a stroke needn't wait: what Smooth has read of the model at rest,
// the corners the pen's ray has brought up, what is laid ahead while the pen draws, the lay's own lists, where a stroke on a layer found its points. One sum, one place that says no, and one order in which
// they go when it runs short, the cheapest to be without first. Whoever refuses or gives back logs it. The room a drag on the graphics card keeps its places in
// is in it too: it is there between strokes only for the next press, so it goes before everything else and is never in anything's way.
#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>

namespace sf {

class PictureMemory {
public:
    static constexpr size_t kMost = size_t(1536) << 20; // ... and never more than a quarter of what was free at the press, with what is kept here already
    static constexpr size_t kSpare = size_t(64) << 20;  // so much before the end something has to go: its owner needs a moment for it
    // In the order they go: a drag's kept places on the card (render/CardKept.h); read at rest; the ray's corners (it asks the mesh then); older pages of what is laid ahead that are still being read (the pen is given
    // no newer ones then), the boxes with them; the points laid ahead. The ray's boxes, the
    // list of what a mask and hidden faces hold, the points Smooth has walked (Walk), the lay's own lists and the places a stroke on a layer found its points at (Places) are needed, they never go: whoever drops his corners still has the boxes, so they are not among the corners.
    enum class Kind : uint8_t { CardPlaces, Rest, Corners, Copies, Boxes, Ahead, RayBoxes, Weights, Walk, Lists, Places, Count };

    static PictureMemory& shared() {
        static PictureMemory one;
        return one;
    }
    // A stroke begins, and so much memory is free (0: unknown). What is kept here is no longer free, but it is ours to give: without it the limit would shrink as it fills.
    void press(size_t free) {
        limit_.store(free ? std::min(kMost, (free + all()) / 4) : kMost, std::memory_order_relaxed);
        needed_.store(0, std::memory_order_relaxed);
        peak_.store(0, std::memory_order_relaxed);
        told();
    }
    // The corners had to go again within a few dabs, at so many bytes: the pen needs them as they are. Until the next press older pages make room for them (else
    // these would stay for good, since the corners go before them, and the ray would fill up and drop at every other dab).
    void cornersNeeded(size_t bytes) {
        for (size_t was = needed_.load(std::memory_order_relaxed); bytes > was && !needed_.compare_exchange_weak(was, bytes, std::memory_order_relaxed);) {}
    }
    // Any thread, a kind of one owner: there is so much of it now (0: none).
    void has(Kind kind, size_t bytes) { held_[size_t(kind)].store(bytes, std::memory_order_relaxed), told(); }
    // Any thread, a kind of several owners (Weights; Corners, RayBoxes: a ray at the pen, one of a stroke done again): so much more or less than this one said last; at its
    // end it takes back all it has said. A kind goes by has() or by add(), never both.
    void add(Kind kind, std::ptrdiff_t more) { held_[size_t(kind)].fetch_add(size_t(more), std::memory_order_relaxed), told(); }
    size_t of(Kind kind) const { return held_[size_t(kind)].load(std::memory_order_relaxed); }
    size_t all() const { return from(Kind::CardPlaces, Kind::Count); }
    size_t limit() const { return limit_.load(std::memory_order_relaxed); }
    size_t peak() const { return peak_.load(std::memory_order_relaxed); } // the most since the last press
    size_t atPeak(Kind kind) const { return then_[size_t(kind)].load(std::memory_order_relaxed); } // ... and what there was of it then, about
    // May there be `bytes` of this kind, in place of what there is of it? Whatever goes before it is no hindrance.
    bool room(Kind kind, size_t bytes) const { return from(kind, kind) + bytes + (kind == Kind::Ahead ? 0 : kSpare) + (kind == Kind::Copies ? needed_.load(std::memory_order_relaxed) : 0) <= limit(); }
    // May there be so much more of what never goes, with everything there is now? Whoever hears no does without it from the start.
    bool roomBeside(size_t bytes) const { return all() + bytes + kSpare <= limit(); }
    // Its owner gives it back as soon as nothing reads it, and tells has(kind, 0). Asked every frame or every batch, with a stroke going too.
    bool mustGo(Kind kind) const { return of(kind) > 0 && !room(kind, of(kind)); }
    bool restMustGo() const { return mustGo(Kind::Rest); }

private:
    void told() {
        const size_t now = all();
        for (size_t was = peak_.load(std::memory_order_relaxed); now > was;)
            if (peak_.compare_exchange_weak(was, now, std::memory_order_relaxed)) {
                for (size_t k = 0; k < held_.size(); ++k) then_[k].store(of(Kind(k)), std::memory_order_relaxed);
                break;
            }
    }
    // All from `first` on in the order, but `without`.
    size_t from(Kind first, Kind without) const {
        size_t sum = 0;
        for (size_t k = size_t(first); k < held_.size(); ++k)
            if (Kind(k) != without) sum += of(Kind(k));
        return sum;
    }
    std::array<std::atomic<size_t>, size_t(Kind::Count)> held_{}, then_{};
    std::atomic<size_t> limit_{kMost}, peak_{0}, needed_{0};
};

} // namespace sf
