// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// LayAhead on a thread beside the pen's, with a small pool of its own. One stroke at a time.
#pragma once

#include "core/PictureMemory.h"
#include "core/ScreenSculptAhead.h"
#include "core/ThreadPool.h"

#include <atomic>
#include <condition_variable>
#include <cstddef>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <span>
#include <thread>
#include <vector>

namespace sf {

class LayAheadWorker {
public:
    // Threads it may take on a computer whose frames use `frame` of them: half.
    static int threadsFor(int frame) { return frame > 3 ? frame / 2 : 1; }

    // `all`: the threads it has once the stroke is wanted (the lift); `trailing`: those it keeps while the pen trails. Less than 1: `threads`, and none.
    explicit LayAheadWorker(int threads, int all = 0, int trailing = 0);
    // The pen has dabs waiting: the stroke in hand gives way, between its blocks too, till it hasn't, or somebody waits for it (stop, drop, take).
    void trails(bool behind);
    ~LayAheadWorker();
    LayAheadWorker(const LayAheadWorker&) = delete;
    LayAheadWorker& operator=(const LayAheadWorker&) = delete;

    struct Stroke {
        std::shared_ptr<const void> held; // kept as long as anything of the stroke is read here (its dabs' rules); also its name for drop() and take()
        const Mesh* mesh = nullptr;       // stands still until drop() or take() is back
        ScreenSculpt::Scratch scratch;    // its weights, whole: nobody asks for more of them later
        std::function<std::span<const float>()> weigh; // ... or made here, first of all and on this thread's pool: a heavy mesh's list doesn't hold up the press
        const SymCopy* image = nullptr;   // lives as long as `held`
        size_t limit = size_t(512) << 20; // bytes of points; over it the stroke is laid without this
        PictureMemory* account = nullptr; // told what is kept here (but Boxes: whoever makes `beside`), and it may say no as `limit` does. Lives as long as this
        bool shows = false;
        size_t batch = 64; // dabs laid in one go at most: more of them are cheaper, but a reader's news and take() wait for them
        LayAhead::Beside beside;
        // A stroke begun on others' picture and done again now that they are on the mesh (ScreenSculpt::again): instead of feed(), ask() with the dabs asked for. Here
        // they find their places on the mesh, and those are laid.
        std::function<bool(ScreenSculpt& to, const std::vector<ScreenSculpt::Dab>& first)> anew; // begins `to`; false: not from here
        std::function<void(std::shared_ptr<const LayAhead::Seen>)> tell; // before each of them: what is laid of `to` by then
    };
    // A stroke begins. False: another one is still in hand.
    bool begin(Stroke s);
    size_t fed(const void* held) const; // its dabs handed in so far
    void feed(const void* held, const std::vector<ScreenSculpt::OnMesh>& more); // the next ones, in order
    size_t asked(const void* held) const; // with Stroke::anew: the dabs asked for so far
    size_t doneAgain() const; // (tests) ... of the stroke in hand, whose ever: those that have found their places anew
    void ask(const void* held, const std::vector<ScreenSculpt::Dab>& more);
    std::shared_ptr<const LayAhead::Seen> seen(const void* held) const;
    // Nobody wants it any more: the batch in hand ends within a page or a dab, so whoever waits in take() is soon back, with nothing. Back at once; the stroke stays in
    // hand (somebody may hold its store) until drop() or rest().
    void stop(const void* held);
    // It won't be laid from here: back as soon as the mesh isn't read any more, within a page or so (in its first moments: once the whole mesh is looked over). Another stroke's name: nothing.
    void drop(const void* held);
    // The mesh was changed though it should have stood still: whatever stroke is in hand and could still read it is dropped, as drop() does. Its name, or null: none was.
    const void* dropReader();
    bool reads() const; // a stroke is in hand that reads the mesh, or still would
    // To lay it (ScreenSculpt::lay's `ahead`), once nobody asks seen() any more: the dabs laid by now, after the batch in hand; the rest is lay()'s. Null: nothing here. rest() when done.
    LayAhead* take(const void* held);
    // After take(), before rest(): the stroke done again as far as `done` of the dabs asked for; the rest is the caller's. Null: none, or it doesn't stand (again() then).
    ScreenSculpt* again(const void* held, size_t& done);
    void rest(const void* held);
    struct Figures {
        size_t batches = 0, dabs = 0, bytes = 0; // the most it held
        double again = 0.0; // ms of it finding their places anew
        double ms = 0.0, longest = 0.0;          // laying; one batch
        double waited = 0.0;                     // ms take() waited for the batch in hand
        bool over = false;                       // the limit, or the account said no
        bool unshown = false;                    // the account was short: the pen was given nothing newer from then on
        LayAhead::Cost cost;
    };
    Figures figures() const; // of the last stroke

    // What strokes laid ahead have left in the process: their points are freed, but in pages so small that the allocator may keep them for itself. Bytes, since the last
    // giveBack() that was carried out.
    size_t owed() const;
    // `back` is called on the thread, once, as soon as no stroke is in hand: to give that memory back to the system (it holds the allocator's lock for tens of ms, so
    // only the caller knows when). Forgotten if a stroke begins before.
    void giveBack(std::function<void()> back);

private:
    struct Job {
        Stroke s;
        LayAhead store;
        std::vector<ScreenSculpt::OnMesh> dabs;
        std::vector<ScreenSculpt::Dab> asked;
        std::unique_ptr<ScreenSculpt> to; // the reading thread's; after take() the taker's, as `done`
        size_t done = 0;                  // of `asked`
        bool stands = false;              // `to` is again()'s, as far as it goes
        std::atomic<bool> stop{false}, hurry{false};
        bool begun = false, reading = false, taken = false; // guarded by mutex_, as `dabs`
    };
    static constexpr size_t kAgain = 16; // of the dabs done again, at most in one go
    void loop();
    void hurryUp() { pool_.allow(all_); } // (mutex_ held)
    void leave(); // job_ to the thread, which gives its memory back (mutex_ held)

    mutable std::mutex mutex_;
    std::condition_variable work_, still_;
    std::shared_ptr<Job> job_;
    std::deque<std::shared_ptr<Job>> gone_;
    Figures figures_;
    size_t owed_ = 0;
    std::function<void()> back_;
    bool end_ = false;
    const int threads_, all_, trailing_;
    ThreadPool pool_; // (of all_, threads_ of them at work while the stroke is drawn)
    std::thread thread_;
};

} // namespace sf
