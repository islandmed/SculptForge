// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The OS's own H.264 encoder (ai/OsVideoEncoder.h: Media Foundation on Windows, AVFoundation on macOS / iPadOS): an MP4
// with NO ffmpeg on the computer (#off-topic 12-17). Invariants: the colour conversion is BT.709 limited range (white
// 235, black 16, grey neutral); where the OS has an encoder, a timelapse-style export writes a real MP4 (ftyp, an avc1
// track, the duration of the frames) without ffmpeg; SF_VIDEO_ENCODER=ffmpeg and a platform without one use ffmpeg.
#include "TestHarness.h"

#include "ai/OsVideoEncoder.h"
#include "ai/VideoEncoder.h"

#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

using namespace sf::ai;
namespace fs = std::filesystem;

namespace {

void setEnvVar(const char* name, const std::string& value) {
#if defined(_WIN32)
    _putenv_s(name, value.c_str());
#else
    if (value.empty()) unsetenv(name);
    else setenv(name, value.c_str(), 1);
#endif
}

std::vector<uint8_t> solid(int w, int h, uint8_t r, uint8_t g, uint8_t b) {
    std::vector<uint8_t> px(size_t(w) * size_t(h) * 4);
    for (size_t i = 0; i < px.size(); i += 4) px[i] = r, px[i + 1] = g, px[i + 2] = b, px[i + 3] = 255;
    return px;
}

uint32_t be32(const std::string& s, size_t at) {
    return (uint32_t(uint8_t(s[at])) << 24) | (uint32_t(uint8_t(s[at + 1])) << 16) | (uint32_t(uint8_t(s[at + 2])) << 8) |
           uint32_t(uint8_t(s[at + 3]));
}

// The movie's length in seconds from its mvhd box (-1 when there is none).
double mp4Seconds(const std::string& file) {
    const size_t at = file.find("mvhd");
    if (at == std::string::npos || at + 24 > file.size()) return -1;
    const int version = uint8_t(file[at + 4]);
    if (version == 0) return double(be32(file, at + 20)) / double(be32(file, at + 16));
    if (at + 36 > file.size()) return -1;
    const double duration = double(be32(file, at + 28)) * 4294967296.0 + double(be32(file, at + 32));
    return duration / double(be32(file, at + 24));
}

} // namespace

TEST(os_video_nv12_is_bt709_limited_range) {
    std::vector<uint8_t> nv12;
    const int w = 4, h = 2;
    rgbaToNv12(solid(w, h, 255, 255, 255).data(), w, h, nv12);
    CHECK(nv12.size() == size_t(w * h * 3 / 2));
    CHECK(nv12[0] == 235 && nv12[w * h - 1] == 235);
    CHECK(nv12[w * h] == 128 && nv12[w * h + 1] == 128);
    rgbaToNv12(solid(w, h, 0, 0, 0).data(), w, h, nv12);
    CHECK(nv12[0] == 16 && nv12[w * h] == 128 && nv12[w * h + 1] == 128);
    rgbaToNv12(solid(w, h, 255, 0, 0).data(), w, h, nv12); // BT.709 red: Y 63, Cb 102, Cr 240
    CHECK(std::abs(int(nv12[0]) - 63) <= 1);
    CHECK(std::abs(int(nv12[w * h]) - 102) <= 1);
    CHECK(std::abs(int(nv12[w * h + 1]) - 240) <= 1);
    rgbaToNv12(solid(w, h, 0, 0, 255).data(), w, h, nv12); // BT.709 blue: Y 32, Cb 240, Cr 118
    CHECK(std::abs(int(nv12[0]) - 32) <= 1);
    CHECK(std::abs(int(nv12[w * h]) - 240) <= 1);
    CHECK(std::abs(int(nv12[w * h + 1]) - 118) <= 1);
}

TEST(os_video_nv12_chroma_is_the_mean_of_each_2x2_block) {
    // Left 2x2 block red, right block blue: each chroma pair is its own block's colour, not a blend of both.
    const int w = 4, h = 2;
    std::vector<uint8_t> px = solid(w, h, 0, 0, 255);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < 2; ++x) px[(size_t(y) * w + x) * 4] = 255, px[(size_t(y) * w + x) * 4 + 2] = 0;
    std::vector<uint8_t> nv12;
    rgbaToNv12(px.data(), w, h, nv12);
    CHECK(std::abs(int(nv12[w * h + 1]) - 240) <= 1); // red's Cr
    CHECK(std::abs(int(nv12[w * h + 2]) - 240) <= 1); // blue's Cb
}

#if !defined(SF_IOS) // (the test binary on the iPad simulator writes no files here)
TEST(os_video_mp4_without_ffmpeg_where_the_os_has_an_encoder) {
    setEnvVar("SCULPTFORGE_FFMPEG", (fs::temp_directory_path() / "no-such-dir" / "ffmpeg").string()); // no ffmpeg at all
    setEnvVar("SF_VIDEO_ENCODER", "");
    const fs::path dir = fs::temp_directory_path() / "sf-os-video-encoder";
    std::error_code ec;
    fs::remove_all(dir, ec);
    fs::create_directories(dir, ec);
    VideoEncoderSpec spec;
    spec.output = (dir / "turn.mp4").string();
    spec.width = 320;
    spec.height = 240;
    spec.fps = 30;
    spec.what = "timelapse";
    spec.osEncoder = true;
    std::vector<std::string> logged;
    spec.log = [&](const std::string& m) { logged.push_back(m); };
    VideoEncoder enc;
    std::string error;
    const bool started = enc.start(spec, error);
    if (!makeOsVideoEncoder()) { // Linux, Android: no system encoder, so the ffmpeg message as before
        CHECK(!started);
        CHECK(error.find("needs ffmpeg") != std::string::npos);
    } else {
        CHECK(started);
        CHECK(enc.backend() != "ffmpeg");
        std::vector<uint8_t> frame = solid(spec.width, spec.height, 40, 40, 48);
        for (int i = 0; i < 60; ++i) { // two seconds of a square moving across
            for (int y = 100; y < 140; ++y)
                for (int x = 0; x < spec.width; ++x) {
                    uint8_t* p = &frame[(size_t(y) * spec.width + x) * 4];
                    const bool in = x >= i * 4 && x < i * 4 + 40;
                    p[0] = in ? 230 : 40, p[1] = in ? 120 : 40, p[2] = in ? 40 : 48;
                }
            CHECK(enc.write(frame.data(), frame.size()));
        }
        CHECK(enc.finish(error));
        CHECK(error.empty());
        CHECK(logged.empty());
        std::ifstream f(dir / "turn.mp4", std::ios::binary);
        const std::string file((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
        CHECK(file.size() > 1000);
        CHECK(file.size() > 8 && file.compare(4, 4, "ftyp") == 0);
        CHECK(file.find("avc1") != std::string::npos); // an H.264 track
        const double seconds = mp4Seconds(file);
        CHECK(seconds > 1.9 && seconds < 2.1);
        CHECK(!fs::exists(dir / "turn.partial.mp4"));
    }
    fs::remove_all(dir, ec);
    setEnvVar("SCULPTFORGE_FFMPEG", "");
}

TEST(os_video_sf_video_encoder_ffmpeg_turns_the_os_encoder_off) {
    setEnvVar("SF_VIDEO_ENCODER", "ffmpeg");
    CHECK(!makeOsVideoEncoder());
    setEnvVar("SF_VIDEO_ENCODER", "");
}
#endif
