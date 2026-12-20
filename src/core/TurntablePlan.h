// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The turntable video's plan: what File > Export > Turntable video... and the `turntable_video` command ask for, made
// into frames. Pure numbers (no GPU, no ffmpeg), so the same plan drives the window, the headless CLI and the tests.
//
// Smooth playback is the point (owner 12-16), so the plan fixes it:
//   - frame k of N sits at exactly 360 * k / N degrees from the start (never wall-clock time, never the live view);
//   - the last frame is one step short of the first, so the loop repeats no picture and has no speed change;
//   - the speed is even; "Ease in/out" is a choice, never the default;
//   - the frame rate is constant: MP4 30 (or 60); a GIF 25 (its delays are whole hundredths of a second: 25, 20, 10).
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

namespace sf {

enum class TurntableFormat { Mp4, Gif };
enum class TurntableBackground { Dark, Light, Transparent };
enum class TurntableShape { Wide, Square, Tall }; // 16:9, 1:1, 9:16

struct TurntableOptions {
    TurntableFormat format = TurntableFormat::Mp4;
    double seconds = 6.0;     // 2 to 30
    int size = 0;             // pixels on the long side; 0 = the format's default
    int fps = 0;              // 0 = the format's default
    TurntableShape shape = TurntableShape::Wide;
    TurntableBackground background = TurntableBackground::Dark;
    bool ease = false;        // ease in/out (slow at the start of the turn)
    bool framesOnly = false;  // PNG frames in a folder, no video or GIF
};

struct TurntablePlan {
    bool ok = true;
    std::string error;        // why not, when !ok
    std::string note;         // what was brought to a limit ("GIF kept to 640 px: ..."), "" when nothing
    TurntableOptions options; // as used
    int width = 0, height = 0; // even
    int fps = 30;
    int frames = 0;           // N = seconds x fps
    bool transparent() const { return options.background == TurntableBackground::Transparent; }
};

constexpr double kTurntableMinSeconds = 2.0, kTurntableMaxSeconds = 30.0;
constexpr int kTurntableMp4DefaultSize = 1080, kTurntableMinSize = 480, kTurntableMaxSize = 2160;
constexpr int kTurntableGifDefaultSize = 640, kTurntableGifMinSize = 240, kTurntableGifMaxSize = 960;
constexpr int kTurntableMp4DefaultFps = 30, kTurntableGifDefaultFps = 25;
// The most a GIF's frames take in ffmpeg's filter (it holds them all until the palette is known).
constexpr double kTurntableGifMaxBytes = 900e6;

// The options, brought to their limits (never refused for being out of range), then the picture size and frame count.
// Not ok: a transparent background asked of an MP4 (it has no transparency; a GIF or PNG frames do).
TurntablePlan planTurntable(const TurntableOptions& options);

// The format a file name asks for: .gif, else MP4 (.mp4, .m4v, .mov, no extension). False for any other extension.
bool turntableFormatForPath(const std::string& path, TurntableFormat& format);

// Where frame `frame` (0 .. frames-1) sits in the turn, in radians from the start, in [0, 2 pi). Even speed: frame * 2 pi / N.
double turntableAngle(const TurntablePlan& plan, int frame);
// The share of the turn done at time u in 0..1: u itself, or smoothstep for ease in/out.
double turntableProgress(double u, bool ease);

// A transparent background without touching the renderer: the same frame drawn over black and over white. Where the two
// agree the pixel is solid; where they differ the model lets the background through by that much. Writes straight-alpha
// RGBA (`out` may be `onBlack`). Both are RGBA8 with `pixels` pixels.
void turntableMatte(const uint8_t* onBlack, const uint8_t* onWhite, size_t pixels, uint8_t* out);

} // namespace sf
