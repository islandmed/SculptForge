// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/TurntablePlan.h"

#include <algorithm>
#include <cctype>
#include <cmath>

namespace sf {

namespace {
constexpr double kTwoPi = 6.283185307179586;
int even(int v) { return std::max(2, v & ~1); }
} // namespace

double turntableProgress(double u, bool ease) {
    u = std::clamp(u, 0.0, 1.0);
    return ease ? u * u * (3.0 - 2.0 * u) : u;
}

double turntableAngle(const TurntablePlan& plan, int frame) {
    const int n = std::max(plan.frames, 1);
    const int k = ((frame % n) + n) % n; // (a frame past the end is the start again: the loop)
    return kTwoPi * turntableProgress(double(k) / double(n), plan.options.ease);
}

bool turntableFormatForPath(const std::string& path, TurntableFormat& format) {
    const size_t dot = path.find_last_of('.');
    const size_t slash = path.find_last_of("/\\");
    if (dot == std::string::npos || (slash != std::string::npos && dot < slash)) {
        format = TurntableFormat::Mp4;
        return true;
    }
    std::string ext = path.substr(dot + 1);
    for (char& c : ext) c = char(std::tolower(static_cast<unsigned char>(c)));
    if (ext == "gif") format = TurntableFormat::Gif;
    else if (ext == "mp4" || ext == "m4v" || ext == "mov") format = TurntableFormat::Mp4;
    else return false;
    return true;
}

TurntablePlan planTurntable(const TurntableOptions& in) {
    TurntablePlan plan;
    plan.options = in;
    TurntableOptions& o = plan.options;
    const bool gif = o.format == TurntableFormat::Gif;
    if (!std::isfinite(o.seconds)) o.seconds = 6.0;
    o.seconds = std::clamp(o.seconds, kTurntableMinSeconds, kTurntableMaxSeconds);
    if (o.background == TurntableBackground::Transparent && !gif && !o.framesOnly) {
        plan.ok = false;
        plan.error = "A transparent background needs a GIF or PNG frames: an MP4 has no transparency (use background=dark or light, "
                     "a .gif name, or frames_only=true)";
        return plan;
    }
    // Frame rate: a GIF keeps each picture a whole number of hundredths of a second, so only 10, 20 and 25 play evenly.
    if (gif && !o.framesOnly) {
        if (o.fps <= 0) plan.fps = kTurntableGifDefaultFps;
        else if (o.fps >= 23) plan.fps = 25;
        else if (o.fps >= 15) plan.fps = 20;
        else plan.fps = 10;
    } else {
        plan.fps = o.fps >= 45 ? 60 : kTurntableMp4DefaultFps; // (30, or 60)
    }
    o.fps = plan.fps;
    int size = o.size;
    const int lo = gif ? kTurntableGifMinSize : kTurntableMinSize, hi = gif ? kTurntableGifMaxSize : kTurntableMaxSize;
    if (size <= 0) size = gif ? kTurntableGifDefaultSize : kTurntableMp4DefaultSize;
    size = std::clamp(size, lo, hi);
    plan.frames = std::max(2, int(std::lround(o.seconds * plan.fps)));
    auto dims = [&](int longSide) {
        switch (o.shape) {
        case TurntableShape::Square: plan.width = plan.height = even(longSide); break;
        case TurntableShape::Tall: plan.height = even(longSide), plan.width = even(int(std::lround(longSide * 9.0 / 16.0))); break;
        default: plan.width = even(longSide), plan.height = even(int(std::lround(longSide * 9.0 / 16.0))); break;
        }
    };
    dims(size);
    if (gif && !o.framesOnly) { // (ffmpeg holds every frame until the palette is known)
        const int asked = size;
        while (double(plan.width) * double(plan.height) * 4.0 * double(plan.frames) > kTurntableGifMaxBytes && size > lo) {
            size = std::max(lo, int(size * 0.92));
            dims(size);
        }
        if (size < asked)
            plan.note = "The GIF is kept to " + std::to_string(plan.width) + " x " + std::to_string(plan.height) +
                        " px for this length, so it can be made in memory (a shorter length keeps more)";
    }
    o.size = size;
    return plan;
}

void turntableMatte(const uint8_t* b, const uint8_t* w, size_t pixels, uint8_t* out) {
    for (size_t i = 0; i < pixels; ++i) {
        const uint8_t* pb = b + i * 4;
        const uint8_t* pw = w + i * 4;
        // alpha = 1 - (white - black), the mean over the three channels (they agree up to rounding)
        const int diff = (int(pw[0]) - int(pb[0]) + int(pw[1]) - int(pb[1]) + int(pw[2]) - int(pb[2]));
        const int a = std::clamp(255 - (diff + 1) / 3, 0, 255);
        uint8_t r = 0, g = 0, bl = 0;
        if (a > 0) { // the colour over black is alpha x colour
            r = uint8_t(std::min(255, (int(pb[0]) * 255 + a / 2) / a));
            g = uint8_t(std::min(255, (int(pb[1]) * 255 + a / 2) / a));
            bl = uint8_t(std::min(255, (int(pb[2]) * 255 + a / 2) / a));
        }
        out[i * 4 + 0] = r;
        out[i * 4 + 1] = g;
        out[i * 4 + 2] = bl;
        out[i * 4 + 3] = uint8_t(a);
    }
}

} // namespace sf
