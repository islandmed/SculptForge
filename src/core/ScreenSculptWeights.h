// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// What a stroke on the picture may move: the one list of weights for ScreenSculpt::Scratch::weights, made once a stroke. The mask and hidden faces
// start it (begin), whatever else holds points back is multiplied into it (take).
#pragma once

#include "core/Mesh.h"
#include "core/PictureMemory.h"
#include "core/ThreadPool.h"

#include <atomic>
#include <span>
#include <utility>
#include <vector>

namespace sf {

class PictureWeights {
public:
    static constexpr float kNotThere = -1.0f; // hidden: neither moved nor counted in a dab's plane (0 is held, and counted). It stays while its neighbours move,
                                              // so they lean as at a mask's edge (weightLeans), as the brush on the mesh finds them.
    static constexpr float kCovered = -2.0f;  // by another shell: neither moved nor counted, and it says nothing about its neighbours either.

    // 1 - mask; kNotThere for a hidden point, which the brush on the mesh doesn't gather either (brushVertices). For one point: what the few that go
    // along with the picture are asked at the press (ScreenSculpt::ground), so that they and the list agree.
    static float of(const Mesh& mesh, uint32_t v) { return mesh.hasHidden() && mesh.vertexHidden(v) ? kNotThere : 1.0f - mesh.maskAt(v); }
    // ... and for all of them.
    void begin(const Mesh& mesh);

    // Takes of(v), 0..1 or below 0 for not there, into every point's weight: they multiply, not there wins. `of` runs on all threads, and
    // isn't asked about points that aren't there, nor about held ones unless it could take them out of the plane too (`alsoHeld`).
    template <class Of> void take(const Mesh& mesh, const Of& of, bool alsoHeld = false) {
        if (list_.size() != mesh.vertexCount()) list_.assign(mesh.vertexCount(), 1.0f);
        poolFor(list_.size(), [&](size_t from, size_t to) {
            for (size_t v = from; v < to; ++v) {
                float& w = list_[v];
                if (w < 0.0f || (w == 0.0f && !alsoHeld)) continue;
                const float by = of(uint32_t(v));
                w = by < 0.0f ? by : w * by;
            }
        }, 1 << 14);
        told_.set(list_.capacity() * sizeof(float));
    }
    // These points are covered, found so after take() asked about them.
    void cover(std::span<const uint32_t> points) {
        for (const uint32_t v : points) list_[v] = kCovered;
    }

    // All lists there are now, in bytes, and the most there were at once since forget() (four bytes a point: 56 MB for 14M points). Any thread.
    static size_t alive() { return alive_.load(std::memory_order_relaxed); }
    static size_t most() { return most_.load(std::memory_order_relaxed); }
    static void forget() { most_.store(alive(), std::memory_order_relaxed); }

    std::span<const float> list() const { return list_; } // empty: every point moves freely

private:
    static inline std::atomic<size_t> alive_{0}, most_{0};
    struct Told { // what alive_ has of this list; goes with it when it is moved, and is off when it ends
        size_t bytes = 0;
        Told() = default;
        Told(Told&& o) noexcept : bytes(std::exchange(o.bytes, 0)) {}
        Told& operator=(Told&& o) noexcept {
            if (this != &o) set(0), bytes = std::exchange(o.bytes, 0);
            return *this;
        }
        ~Told() { set(0); }
        void set(size_t now) {
            const size_t all = alive_.fetch_add(now - bytes, std::memory_order_relaxed) + (now - bytes); // (less wraps round, as it should)
            PictureMemory::shared().add(PictureMemory::Kind::Weights, std::ptrdiff_t(now) - std::ptrdiff_t(bytes));
            bytes = now;
            for (size_t was = most_.load(std::memory_order_relaxed); all > was && !most_.compare_exchange_weak(was, all, std::memory_order_relaxed);) {}
        }
    };
    std::vector<float> list_;
    Told told_;
};

} // namespace sf
