// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai/OsVideoEncoder.h"

#include <cstdlib>
#include <cstring>

namespace sf::ai {

void rgbaToNv12(const uint8_t* rgba, int width, int height, std::vector<uint8_t>& nv12) {
    const size_t w = size_t(width), h = size_t(height);
    nv12.resize(w * h + w * h / 2);
    uint8_t* y = nv12.data();
    uint8_t* uv = nv12.data() + w * h;
    // BT.709 limited range, in 8.8 fixed point (Y = 16 + 219 * Y', U/V = 128 + 224 * (B'-Y')/1.8556, (R'-Y')/1.5748).
    for (size_t r = 0; r < h; ++r) {
        const uint8_t* p = rgba + r * w * 4;
        uint8_t* yr = y + r * w;
        for (size_t c = 0; c < w; ++c, p += 4)
            yr[c] = uint8_t((47 * p[0] + 157 * p[1] + 16 * p[2] + 128) / 256 + 16);
    }
    for (size_t r = 0; r < h; r += 2) {
        uint8_t* uvr = uv + (r / 2) * w;
        for (size_t c = 0; c < w; c += 2) {
            int R = 0, G = 0, B = 0; // the 2x2 block's mean
            for (size_t dy = 0; dy < 2; ++dy)
                for (size_t dx = 0; dx < 2; ++dx) {
                    const uint8_t* p = rgba + ((r + dy) * w + c + dx) * 4;
                    R += p[0], G += p[1], B += p[2];
                }
            const int u = (-26 * R - 87 * G + 112 * B + 512) / 1024 + 128;
            const int v = (112 * R - 102 * G - 10 * B + 512) / 1024 + 128;
            uvr[c] = uint8_t(u < 16 ? 16 : u > 240 ? 240 : u);
            uvr[c + 1] = uint8_t(v < 16 ? 16 : v > 240 ? 240 : v);
        }
    }
}

#if !defined(_WIN32) && !defined(__APPLE__)
std::unique_ptr<OsVideoEncoder> makeOsVideoEncoder() { return nullptr; } // (Linux, Android: ffmpeg)
bool osVideoEncoderAvailable() { return false; }
#endif

static long g_lockFailsAt = -1;
void setOsVideoLockFailsForTest(long frame) { g_lockFailsAt = frame; }
bool osVideoLockFailsForTest(long frame) { return g_lockFailsAt >= 0 && frame == g_lockFailsAt; }

bool osVideoEncoderDisabled() {
    const char* v = std::getenv("SF_VIDEO_ENCODER");
    return v && std::strcmp(v, "ffmpeg") == 0;
}

} // namespace sf::ai
