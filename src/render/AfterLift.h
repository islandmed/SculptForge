// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// What a laid stroke still owes the graphics card, share by share, while the picture of it stands (App::afterLiftBusy). The picture stays up for as long
// as busy() says so, with no limit of its own (app/PictureRest.h), so the promise here is that it ends, and soon: shares of the small size at first, big
// ones once half the time is gone or somebody asks for it (hurry), and at kLast the rest in one go, as before there were shares. Not under a pen that is
// down or a view that turns: no long frame there, the big shares go on, and the first calm frame does the rest. By the clock, not by frames: a slow
// machine has fewer of them. No graphics calls: the renderer does what next() says and reports back.
#pragma once

#include <algorithm>
#include <cstddef>

namespace sf {

// The strokes begun, as last looked at. Counted where they begin: a lift and a press between two frames leave "is a stroke being drawn" as it was.
struct StrokesSeen {
    unsigned seen = 0;
    // Once a frame: whether a stroke began since the last look.
    bool anew(unsigned begun) {
        const bool any = begun != seen;
        seen = begun;
        return any;
    }
};

// Which frames of a spread send no share: the one that took the stroke over (handedOver), and a press's own, whose first dab is placed there (a share was
// some 8 ms on top of it, 28M). One frame left out for either, or for both at once, so quick presses can't starve the landing.
struct SpreadFrame {
    bool handedOver = false;
    bool sends(bool pressed) {
        const bool leave = handedOver || pressed;
        handedOver = false;
        return !leave;
    }
};

class AfterLift {
public:
    enum class Do { Nothing, Share, BigShare, Wait, Swap, AllAtOnce, FullSync };
    enum class Levels { None, Running, Done, GivenUp }; // the coarse levels' job on the solver thread (None: a Part without, or not for this stroke)

    static constexpr double kHurry = 120.0; // ms since the stroke was on the mesh
    static constexpr double kSlow = 33.0;   // ms for one share
    static constexpr double kLast = 220.0;  // so that the frame that does the rest and the one that draws the scene end within 300

    // A stroke is on the mesh: `total` bytes for the card. The one before it is over (its packing waits, or afterLiftFinish() came first).
    void begin(size_t total, Levels levels, double nowMs, bool hurry = false) {
        total_ = total, sent_ = 0, levels_ = levels, began_ = nowMs, hurry_ = hurry;
        failed_ = off_ = false, busy_ = total > 0;
        slowBefore_ = slow_ > 0, slow_ = 0;
    }
    // It is all on the card, or there is nothing left to bring there (the Part deleted or laid out anew, the graphics lost, a stroke cancelled).
    void end() { busy_ = hurry_ = failed_ = off_ = false, total_ = sent_ = 0, levels_ = Levels::None; }
    // Many drivers never refuse: they move memory out to RAM and get slow. One slow share can be another program's doing; two in one landing, or in two
    // landings one after the other, are not: no shares for this model from the next landing on (this one goes on as it is).
    void sent(size_t bytes, double ms = 0.0) {
        sent_ += std::min(bytes, total_ - sent_);
        if (ms > kSlow && ++slow_ >= 2) why_ = Why::SlowTwice;
        else if (ms > kSlow && slowBefore_ && why_ == Why::On) why_ = Why::SlowAgain;
    }
    enum class Why { On, Refused, SlowTwice, SlowAgain }; // (for the log)
    Why why() const { return why_; }
    bool spreads() const { return why_ == Why::On; } // asked before begin(): no = as before there were shares
    void laidOutAnew() { why_ = Why::On, slow_ = 0, slowBefore_ = false; }
    // Given up (the next stroke wants the thread) is an end too: the points go without them, their clusters stay owed and join the next job.
    void levels(Levels now) { levels_ = now; }
    // No room on the card for a share, for the copy that swaps, or for the rest in one go. One step down each time, whatever the pen does: the rest in one
    // go; then the shares are given back (they are likely what took the room), the whole mesh is synced as ever and this model has no shares any more.
    // The caller asks next() again in the SAME frame, before anything is drawn: the live buffer may hold a part of the stroke by then.
    void failed() {
        if (failed_) off_ = true, why_ = Why::Refused;
        failed_ = true;
    }
    // The levels are made and packed: they go the same way, before the swap.
    void add(size_t bytes) { total_ += bytes; }
    void lastAfter(double ms) { last_ = ms; } // tests: a software renderer needs longer than kLast for a single frame
    void hurry() { hurry_ = true; } // the last stroke this picture may carry is laid and nothing waits
    bool busy() const { return busy_; }

    // Once a frame. calm: the pen is up and the view stands still, asked in this very frame. A share the card refused is no matter of calm: failed().
    Do next(double nowMs, bool calm) const {
        if (!busy_) return Do::Nothing;
        if (off_) return Do::FullSync;
        if (failed_) return Do::AllAtOnce;
        if (sent_ >= total_ && levels_ != Levels::Running) return Do::Swap;
        const double t = nowMs - began_;
        if (t >= last_ && calm) return Do::AllAtOnce;
        if (sent_ >= total_) return Do::Wait;
        return hurry_ || t >= kHurry ? Do::BigShare : Do::Share;
    }

private:
    size_t total_ = 0, sent_ = 0;
    Levels levels_ = Levels::None;
    double began_ = 0.0, last_ = kLast;
    bool busy_ = false, hurry_ = false, failed_ = false, off_ = false;
    // Of the model, from landing to landing:
    int slow_ = 0;
    bool slowBefore_ = false;
    Why why_ = Why::On;
};

} // namespace sf
