// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The operating system's own H.264 encoder, for an MP4 with nothing to install (#off-topic 12-17: a member stuck 3 h
// installing ffmpeg for a timelapse): Media Foundation on Windows 10/11 (OsVideoEncoderWin.cpp), AVAssetWriter on
// macOS and iPadOS (OsVideoEncoderApple.mm). No new library and no network: the encoder and its H.264 licence are the
// OS vendor's. Elsewhere (Linux, Android for now) there is none and ai/VideoEncoder uses ffmpeg, as it does when this
// one fails to start (a Windows "N" edition without the Media Feature Pack, a size the hardware refuses).
#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace sf::ai {

struct OsVideoSpec {
    std::string output;        // the .mp4 to write (a temporary name: VideoEncoder renames it at the end)
    int width = 0, height = 0; // even sizes
    int fps = 30;
    double bitsPerPixel = 0.04; // average bit rate = width * height * fps * this (0.04: 1080p30 ~2.5 Mbit/s, ~9 MB for 30 s;
                                // 12-17 PC: Media Foundation fills the target, 0.2 made a 46.6 MB timelapse, too big to share)
};

class OsVideoEncoder {
public:
    virtual ~OsVideoEncoder() = default;
    virtual bool start(const OsVideoSpec& spec, std::string& error) = 0;
    // One RGBA frame, top row first (width*height*4 bytes).
    virtual bool write(const uint8_t* rgba, std::string& error) = 0;
    // Ends the file (the moov box written): true when it is complete.
    virtual bool finish(std::string& error) = 0;
    // Stops; the caller removes the file.
    virtual void cancel() = 0;
    virtual const char* name() const = 0; // for the log: "Media Foundation", "AVFoundation"
};

// This platform's encoder, or null when there is none (or SF_VIDEO_ENCODER=ffmpeg asks for ffmpeg).
std::unique_ptr<OsVideoEncoder> makeOsVideoEncoder();
bool osVideoEncoderDisabled(); // SF_VIDEO_ENCODER=ffmpeg (comparisons, a fallback a person can choose)
// An MP4 can be made with no ffmpeg here (Windows: Media Foundation starts; macOS / iPadOS: always; else false).
bool osVideoEncoderAvailable();
// Tests: the frame buffer of this frame (0 = the first) can't be locked, as when the system refuses; -1: none.
void setOsVideoLockFailsForTest(long frame);
bool osVideoLockFailsForTest(long frame);

// RGBA (top row first) to NV12: the Y plane, then interleaved U,V at half size; BT.709, limited range (16-235), as
// players assume for HD H.264. width and height even. `nv12` is resized to width*height*3/2. Portable: Windows feeds it
// to Media Foundation (its H.264 encoder takes NV12, not RGB); tested everywhere.
void rgbaToNv12(const uint8_t* rgba, int width, int height, std::vector<uint8_t>& nv12);

} // namespace sf::ai
