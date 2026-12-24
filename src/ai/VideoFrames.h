// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Frames from a video file the user picked, with no external program: on Windows the operating system's own decoder
// (Media Foundation's Source Reader), which is how a video works for Splats > Train without ffmpeg. Frames only: the
// first video stream, never audio, tags or subtitles; a file path only, never a URL or a network share. Elsewhere
// videoFramesAvailable() is false (Linux and macOS keep the optional ffmpeg).
//
// Every read is capped (file size, frames, frame size, decode time, bytes written) and any decoder problem is a clean
// failure with a message, never a crash; the caller then falls back to the "ffmpeg is needed" window. Blocking: run it on
// a worker thread (it starts COM there).
#pragma once

#include <cstdint>
#include <functional>
#include <string>

namespace sf::ai {

struct VideoFrameLimits {
    double fps = 5.0;                         // frames kept per second of video (ffmpeg's `fps=5`)
    int maxFrames = 240;                      // 48 s at 5 fps; reading stops there
    int maxSourceSide = 4096;                 // a video with a longer side than this is refused
    int maxOutputSide = 1600;                 // each frame is scaled down to this before it is written
    double maxSeconds = 120.0;                // decode time budget
    uint64_t maxFileBytes = 8ull << 30;       // the file's size (8 GB, the phone link's limit)
    uint64_t maxOutputBytes = 512ull << 20;   // the JPEGs written, together
    int jpgQuality = 92;
    int timeUpAfterFrames = 0;                // tests: count the time budget as spent after this many frames (0: the clock only)
};

struct VideoFramesResult {
    int frames = 0;
    bool cancelled = false;
    double cutAtSeconds = 0.0; // > 0: the time budget ran out; the frames kept are the video's first this many seconds
    std::string error; // why it failed ("" on success); names the Windows HEVC extension when that is the cause
};

// True where this build can read frames itself (Windows with Media Foundation present; N editions without the Media
// Feature Pack: false).
bool videoFramesAvailable();

// The checks that need no decoder: a plain local file path (no URL, no network share), a regular file, not empty, within
// the size cap. False with the reason in `error`.
bool checkVideoFile(const std::string& path, const VideoFrameLimits& limits, std::string& error);

// Keeps the frames nearest each tick of `fps`, from the timestamps of the decoded frames in order.
class FrameSampler {
public:
    explicit FrameSampler(double fps) : period_(fps > 0.0 ? 1.0 / fps : 0.2) {}
    bool take(double seconds);

private:
    double period_;
    double next_ = 0.0;
    bool first_ = true;
};

// Fewer frames than this at the time limit and the read fails (a splat needs several views).
constexpr int kFewestVideoFrames = 3;

// Writes NNNNN.jpg (1-based) into `dir` (which exists). `onFrame(count)` is called after each one; `shouldStop` is polled (cancel).
// At the time limit the frames read so far are kept (cutAtSeconds says how far that got). Returns true with at least one frame (or cancelled); false with `result.error` otherwise.
bool readVideoFrames(const std::string& video, const std::string& dir, const VideoFrameLimits& limits,
                     const std::function<bool()>& shouldStop, const std::function<void(int)>& onFrame, VideoFramesResult& result);

#if defined(_WIN32)
// The Windows read runs in a helper process (this program started again with `--read-video-frames VIDEO DIR RESULT ...`),
// so a fault inside Windows' own parser or decoder, or a decoder that hangs, costs the helper and not the app. Call
// isVideoFramesHelper at the top of main(), before anything else starts, and return runVideoFramesHelper() when it is true.
bool isVideoFramesHelper(int argc, char** argv);
int runVideoFramesHelper();
#endif

} // namespace sf::ai
