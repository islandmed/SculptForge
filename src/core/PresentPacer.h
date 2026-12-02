// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Windows paces the main window by DwmFlush (the desktop's next composition) at swap interval 0, not by the driver's vertical sync
// (App::presentPacing). That only paces while the desktop composes for the window: minimised, a locked screen, the display off, a
// remote session or a bypassed composition make DwmFlush fail or return at once, and a loop at interval 0 would then run flat out.
// This decides, from what each flush did, whether to keep pacing or go back to the driver's vsync, and when to try again.
#pragma once

namespace sf {

class PresentPacer {
public:
    static constexpr int kFastFlushes = 24;       // this many flushes in a row under kFastMs: it is not waiting
    static constexpr double kFastMs = 0.5;        // (one in six is that fast legitimately on a 240 Hz display, 24 in a row never)
    static constexpr double kRetrySeconds = 60.0; // vsync for this long, then the flush is tried again

    // Whether to pace by the flush now (the swap interval is 0) or leave the driver's vsync (1). Call before each frame's swap.
    bool paced(double now) {
        if (!paced_ && now >= retryAt_) {
            paced_ = true;
            fast_ = 0;
        }
        return paced_;
    }

    // After a flush: did it succeed, and how long (ms) did it wait. True when pacing was just given up (set the swap interval to 1).
    bool noteFlush(bool ok, double ms, double now) {
        if (!paced_) return false;
        fast_ = ok && ms < kFastMs ? fast_ + 1 : 0;
        if (ok && fast_ < kFastFlushes) return false;
        paced_ = false;
        retryAt_ = now + kRetrySeconds;
        return true;
    }

private:
    bool paced_ = true;
    int fast_ = 0;
    double retryAt_ = 0.0;
};

} // namespace sf
