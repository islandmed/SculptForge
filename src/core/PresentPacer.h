// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Windows paces the main window by DwmFlush (the desktop's next composition) at swap interval 0, not by the driver's vertical sync
// (App::presentPacing), at the start only: the blink this cures comes at start-up, and on a 239 Hz display a turning
// view ran at 114-180 frames a second with the flush against a steady 248 with the driver's vsync. The flush only paces while the desktop composes for the window: minimised, a locked screen, the display off, a
// remote session or a bypassed composition make DwmFlush fail or return at once, and a loop at interval 0 would then run flat out.
// This decides, from what each flush did, whether to keep pacing or go back to the driver's vsync, and when to try again.
#pragma once

namespace sf {

class PresentPacer {
public:
    static constexpr int kFastFlushes = 24;       // this many flushes in a row under kFastMs: it is not waiting
    static constexpr double kFastMs = 0.5;        // (one in six is that fast legitimately on a 240 Hz display, 24 in a row never)
    static constexpr double kRetrySeconds = 60.0; // vsync for this long, then the flush is tried again
    static constexpr double kStartSeconds = 10.0; // after the window shows; then the first pause hands over to the driver's vsync
    static constexpr double kQuietSeconds = 0.25; // how long nothing must be going on: the change costs one long frame

    // The main window is on screen (call as often as you like: the first call counts).
    void windowShown(double now) {
        if (startOverAt_ < 0.0) startOverAt_ = now + kStartSeconds;
    }
    bool handedOver() const { return handedOver_; }
    // Seconds until a frame could next hand over (0 before the window shows).
    double dueIn(double now) const {
        const double at = quietSince_ >= 0.0 ? quietSince_ + kQuietSeconds : startOverAt_;
        return at > now ? at - now : 0.0;
    }
    // Each frame, with whether nothing is going on (no press, stroke or moving view). True once, when the start is over and it
    // has been quiet for kQuietSeconds: from then on the driver's vsync, for the rest of the run. There is no time limit: the
    // switch makes one frame 45-60 ms late, which a pause hides and a drag would show.
    bool handOver(double now, bool quiet) {
        if (handedOver_ || startOverAt_ < 0.0 || now < startOverAt_ || !quiet) {
            quietSince_ = -1.0;
            return false;
        }
        if (quietSince_ < 0.0) quietSince_ = now;
        if (now - quietSince_ < kQuietSeconds) return false;
        handedOver_ = true;
        return true;
    }

    // Whether to pace by the flush now (the swap interval is 0) or leave the driver's vsync (1). Call before each frame's swap.
    bool paced(double now) {
        if (handedOver_) return false;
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
    double startOverAt_ = -1.0; // when the start is over (-1: the window has not shown yet)
    double quietSince_ = -1.0;
    bool handedOver_ = false;
};

} // namespace sf
