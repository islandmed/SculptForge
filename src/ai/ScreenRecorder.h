// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// File > Record video (app/PanelRecord.cpp): frames read back from the window go to an MP4, with a logo in a corner and
// the pointer drawn. The video runs at a constant rate on the app's own clock: a frame that came late is filled with the
// one before it, so the video lasts as long as the recording did. The scaling, the logo, the pointer and the encoding run
// on a thread of its own, so a slow disk or encoder never holds up a stroke. No sound, no network.
#pragma once

#include "ai/VideoEncoder.h"
#include "core/Image.h"

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <ctime>
#include <deque>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace sf::ai {

enum class LogoCorner { TopLeft = 0, TopRight, BottomLeft, BottomRight };

// The video's size for a source of width x height: the same shape, the longer side at most `maxSide`, both even.
void recordSize(int width, int height, int maxSide, int& outWidth, int& outHeight);
// `src` (top row first) fitted into `dst` (dw x dh), centred on black bars when the shape differs (a window resized while
// recording): each target pixel is the average of the source pixels it covers.
void recordFit(const uint8_t* src, int sw, int sh, std::vector<uint8_t>& dst, int dw, int dh);
// Where the logo goes: its longer side is a tenth of the video's shorter side, a small margin in from the corner.
struct LogoRect {
    int x = 0, y = 0, w = 0, h = 0;
};
LogoRect recordLogoRect(int width, int height, int logoWidth, int logoHeight, LogoCorner corner);
// The logo alpha-blended over the frame.
void recordDrawLogo(std::vector<uint8_t>& rgba, int width, int height, const Image& logo, LogoCorner corner);
// The pointer: a light ring with a dark edge; filled while pressed. Clipped at the frame's edges.
void recordDrawPointer(std::vector<uint8_t>& rgba, int width, int height, float x, float y, float radius, bool pressed);
// "sculptforge-2026-12-22-153000.mp4" in `folder`, "-2", "-3" ... when taken: a recording never replaces a file.
std::string recordPath(const std::string& folder, const std::tm& when);

// One frame as read back from GL.
struct RecordFrame {
    std::vector<uint8_t> rgba; // bottom row first
    int width = 0, height = 0;
    float pointerX = -1.0f, pointerY = -1.0f; // in this frame's pixels from the top left; outside it: not drawn
    float pointerRadius = 0.0f;
    bool pressed = false;
};

class ScreenRecorder {
public:
    ScreenRecorder() = default;
    ScreenRecorder(const ScreenRecorder&) = delete;
    ScreenRecorder& operator=(const ScreenRecorder&) = delete;
    ~ScreenRecorder();

    // False with `error` when the encoder could not start (no ffmpeg, a folder that can't be written).
    bool start(const VideoEncoderSpec& spec, Image logo, LogoCorner corner, std::string& error);
    bool running() const { return thread_.joinable(); }
    // True when the frame for `seconds` since the start has not been asked for or taken yet and there is room for it.
    bool wants(double seconds) const;
    // That frame is on its way (a read-back reaches push() frames later): its place in the video is not asked for again.
    void asked(double seconds) { asked_ = slotAt(seconds); }
    // A buffer of `bytes` for the next frame, one the encoder's thread has finished with when there is one.
    std::vector<uint8_t> buffer(size_t bytes);
    // The frame shown `seconds` after the start (only after wants()).
    void push(RecordFrame frame, double seconds);
    bool failed() const { return failed_; }
    // Ends the video `seconds` after the start and waits for the file. False: `error` says why, and there is no file.
    bool stop(double seconds, std::string& error);
    long framesQueued() const { return slots_; }
    // For the log, after stop(): frames of the video filled with the one before, and the encoder thread's time per picture.
    long framesHeld() const { return held_; }
    float workMs(double quantile) const;
    const std::string& path() const { return spec_.output; }
    int width() const { return spec_.width; }
    int height() const { return spec_.height; }

private:
    struct Job {
        RecordFrame frame;
        long hold = 0; // times the frame before is written again first
    };
    // A standstill (the app blocked or away) longer than this is cut short: a minute of it would be 3600 frames to encode
    // while Stop waits.
    long maxHold() const { return 5L * spec_.fps; }
    long slotAt(double seconds) const { return static_cast<long>(seconds * spec_.fps + 1e-6); }
    void work();

    VideoEncoderSpec spec_;
    Image logo_;
    LogoCorner corner_ = LogoCorner::BottomRight;
    std::thread thread_;
    mutable std::mutex mutex_;
    std::condition_variable wake_;
    std::deque<Job> jobs_;
    std::vector<std::vector<uint8_t>> spare_;
    std::string error_;
    long slots_ = 0, tailHold_ = 0;
    long asked_ = -1; // the newest place asked for
    long held_ = 0;
    std::vector<float> workMs_; // the encoder thread's until it is joined
    int startState_ = 0; // 0 starting, 1 started, -1 failed
    bool stopping_ = false, ok_ = false;
    std::atomic<bool> failed_{false};
};

} // namespace sf::ai
