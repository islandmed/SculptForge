// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// When a stroke is on the mesh: its points, normals and tree are right while the stroke thread still packs them for the graphics card, which on a heavy model
// takes longer than laying them. Who only READS the mesh may begin then (App::strokeMeshRight), and holds it meanwhile (MeshReaders): nobody writes until it is let go.
#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <utility>
#include <vector>

namespace sf {

// Which stroke the mesh is right for. The frame loop begins a round and takes it back, the stroke thread says that it is right: in one step, and only while the
// round it began is still wanted. So a word that comes after the taking back is never heard.
class MeshRight {
public:
    void begin(uint64_t stroke) { state_.store(stroke << 1, std::memory_order_release); } // frame loop; 0: a round that says nothing
    void none() { state_.store(0, std::memory_order_release); }                           // frame loop
    bool right(uint64_t stroke) { // the stroke thread. False: nobody waits for it any more
        uint64_t runs = stroke << 1;
        return stroke && state_.compare_exchange_strong(runs, runs | 1, std::memory_order_acq_rel);
    }
    uint64_t stroke() const { // 0: of none
        const uint64_t s = state_.load(std::memory_order_acquire);
        return s & 1 ? s >> 1 : 0;
    }
    void rightWhateverCame(uint64_t stroke) { state_.store(stroke << 1 | 1); } // (tests: what right() is there to prevent)

private:
    std::atomic<uint64_t> state_{0}; // the stroke, twice; odd: it is right
};

// Who reads the mesh across frames. Frame loop only. A reader marks nothing dirty: the packing under way ends by clearing the marks.
class MeshReaders {
public:
    struct Reader {
        std::string name;
        std::function<void()> ask;    // somebody wants to write: returns at once; the reader comes to its end soon and lets go
        std::function<void()> finish; // the reading is over when it returns, without another frame
        double seconds = 0.05;        // ... how long after ask() it may take, before whoever lays the next stroke calls finish()
        bool undoEnds = false;        // Undo ends it and is as quick as ever; else Undo waits for the landing
    };

    bool none() const { return readers_.empty(); }
    size_t count() const { return readers_.size(); }
    void hold(Reader r) {
        release(r.name);
        readers_.push_back({std::move(r)});
    }
    void release(const std::string& name) {
        for (size_t i = 0; i < readers_.size(); ++i)
            if (readers_[i].r.name == name) return void(readers_.erase(readers_.begin() + ptrdiff_t(i)));
    }
    // Asks those not asked yet. True: nobody reads now.
    bool ask(double now) {
        for (Held* h = notAsked(); h; h = notAsked()) {
            h->asked = true, h->at = now;
            if (const auto ask = h->r.ask) ask(); // (a copy: it may let go in there)
        }
        return none();
    }
    // To write: true, or ask again next frame. Who had its time since it was asked is finished here.
    bool mayWrite(double now) {
        if (ask(now)) return true;
        for (size_t i = 0; i < readers_.size();)
            if (now - readers_[i].at >= readers_[i].r.seconds) finish(i);
            else ++i;
        return none();
    }
    void finishAll() {
        while (!readers_.empty()) finish(0);
    }
    // For Undo. False: one of them doesn't end for it, and none was ended.
    bool finishForUndo() {
        for (const Held& h : readers_)
            if (!h.r.undoEnds) return false;
        return finishAll(), true;
    }

private:
    struct Held {
        Reader r;
        bool asked = false;
        double at = 0.0;
    };
    Held* notAsked() {
        for (Held& h : readers_)
            if (!h.asked) return &h;
        return nullptr;
    }
    void finish(size_t i) {
        const Reader r = std::move(readers_[i].r);
        readers_.erase(readers_.begin() + ptrdiff_t(i)); // (it may let go in there, which finds nothing then)
        if (r.finish) r.finish();
    }
    std::vector<Held> readers_;
};

} // namespace sf
