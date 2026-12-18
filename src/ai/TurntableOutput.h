// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Where a turntable's frames go (core/TurntablePlan.h is what they are): an MP4 through the system's own H.264 encoder
// (Windows 10/11, macOS, iPad) or ffmpeg, a looping GIF through ffmpeg (the same VideoEncoder and ffmpeg lookup as Export
// timelapse), or, when ffmpeg is needed and isn't installed or the artist wants editors' files, a folder of PNG frames with the one command that makes the video from them. It never fails silently: a result always
// carries the message to show. Shared by the window, the in-app command and the headless CLI.
//
// Smooth playback: constant frame rate, MP4 H.264 yuv420p (BT.709) CRF 18 with faststart; GIF with one palette for the
// whole turn (palettegen stats_mode=diff) and a fixed Bayer pattern (no shimmer), looping forever, delays in whole
// hundredths of a second.
#pragma once

#include "ai/VideoEncoder.h"
#include "core/TurntablePlan.h"

#include <cstdint>
#include <functional>
#include <memory>
#include <string>

namespace sf::ai {

struct TurntableDone {
    bool ok = false;
    std::string message;   // one line for the status bar and the window
    std::string path;      // the file written, or the frames' folder
    std::string command;   // PNG frames written because ffmpeg is missing: the command that makes the video from them
    std::string warning;   // a big file: what to change
    uint64_t bytes = 0;    // the file's size (the frames' total for a folder)
    bool frames = false;   // PNG frames in a folder (asked for, or ffmpeg isn't installed)
    bool ffmpegMissing = false;
};

class TurntableOutput {
public:
    // Opens the output. False with `error` when it can't (no folder to write to ...). With ffmpeg missing, begin still
    // succeeds and the frames go to a folder (framesFolder()).
    bool begin(const TurntablePlan& plan, const std::string& path, std::string& error,
               std::function<void(const std::string&)> log = nullptr);
    // One frame (width x height x 4 bytes, straight alpha). False once it can't take more: call finish() for why.
    bool write(const uint8_t* rgba);
    // After the last frame: closes the file and says what was written. After a failed write: why.
    TurntableDone finish();
    // The user stopped it: the partial file or the frames written are removed.
    void cancel();

    bool toFrames() const { return frames_; }
    const std::string& framesFolder() const { return folder_; }
    int written() const { return written_; }

    // "<name>-frames" beside the video's name (the folder PNG frames go to).
    static std::string framesFolderFor(const std::string& path);
    // The arguments ffmpeg is given after its input (tests read them).
    static std::vector<std::string> encoderArgs(const TurntablePlan& plan);
    // ffmpeg is needed for this plan: a GIF, or an MP4 where the system has no H.264 encoder (Linux, Windows "N"). PNG frames
    // need nothing.
    static bool needsFfmpeg(const TurntablePlan& plan);
    // The ffmpeg command line that makes `out` from `folder`'s frame_0001.png ...
    static std::string commandFor(const TurntablePlan& plan, const std::string& folder, const std::string& out);

private:
    bool startEncoder(const TurntablePlan& plan, const std::string& path, std::string& error,
                      std::function<void(const std::string&)> log);
    TurntablePlan plan_;
    std::string path_, folder_, error_;
    std::unique_ptr<VideoEncoder> encoder_; // (a new one for each file: a finished ChildProcess is not started again)
    bool frames_ = false, ffmpegMissing_ = false, failed_ = false, begun_ = false;
    int written_ = 0;
    uint64_t frameBytes_ = 0;
};

// "3.4 MB" / "820 KB".
std::string turntableSizeText(uint64_t bytes);

} // namespace sf::ai
