// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The OS's own H.264 encoder (ai/OsVideoEncoder.h: Media Foundation on Windows, AVFoundation on macOS / iPadOS): an MP4
// with NO ffmpeg on the computer (#off-topic 12-17). Invariants: the colour conversion is BT.709 limited range (white
// 235, black 16, grey neutral); where the OS has an encoder, a timelapse-style export writes a real MP4 (ftyp, an avc1
// track, the duration of the frames) without ffmpeg; SF_VIDEO_ENCODER=ffmpeg and a platform without one use ffmpeg.
#include "TestHarness.h"

#include "ai/MfLoad.h"
#include "ai/OsVideoEncoder.h"
#include "ai/VideoEncoder.h"

#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <algorithm>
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

// The system refuses a frame's buffer (made to: the first frame, and one in the middle): an error that says which frame, no crash, no half file, and an
// earlier good file of that name stays. The next export works. (On macOS this runs in the entry os_video_encoder_mac: its name begins like the case above.)
TEST(os_video_mp4_without_ffmpeg_where_the_os_has_an_encoder_and_a_frame_lock_fails) {
    setEnvVar("SCULPTFORGE_FFMPEG", (fs::temp_directory_path() / "no-such-dir" / "ffmpeg").string());
    setEnvVar("SF_VIDEO_ENCODER", "");
    if (makeOsVideoEncoder()) {
        const fs::path dir = fs::temp_directory_path() / "sf-os-video-lock";
        std::error_code ec;
        fs::remove_all(dir, ec);
        fs::create_directories(dir, ec);
        std::ofstream(dir / "turn.mp4", std::ios::binary) << "an earlier film";
        VideoEncoderSpec spec;
        spec.output = (dir / "turn.mp4").string();
        spec.width = 320, spec.height = 240, spec.fps = 30;
        spec.what = "timelapse";
        spec.osEncoder = true;
        std::vector<std::string> logged;
        spec.log = [&](const std::string& m) { logged.push_back(m); };
        const std::vector<uint8_t> frame = solid(spec.width, spec.height, 40, 40, 48);
        for (const long bad : {0L, 7L, -1L}) { // (-1: none refused)
            logged.clear();
            setOsVideoLockFailsForTest(bad);
            VideoEncoder enc;
            std::string error;
            CHECK(enc.start(spec, error));
            long taken = 0;
            while (taken < 12 && enc.write(frame.data(), frame.size())) ++taken;
            CHECK(taken == (bad < 0 ? 12 : bad));
            const bool finished = enc.finish(error);
            CHECK(finished == (bad < 0));
            CHECK(!fs::exists(dir / "turn.partial.mp4"));
            std::ifstream f(dir / "turn.mp4", std::ios::binary);
            const std::string file((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
            if (bad < 0) {
                CHECK(error.empty() && logged.empty());
                CHECK(file.size() > 8 && file.compare(4, 4, "ftyp") == 0);
            } else {
                CHECK(error.find("The timelapse stopped: ") == 0);
                CHECK(error.find("the buffer of frame " + std::to_string(bad)) != std::string::npos || error.find("The buffer of frame " + std::to_string(bad)) != std::string::npos);
                CHECK(logged.size() == 1 && logged[0] == error); // (said once)
                CHECK(file == "an earlier film");
            }
        }
        setOsVideoLockFailsForTest(-1);
        fs::remove_all(dir, ec);
    }
    setEnvVar("SCULPTFORGE_FFMPEG", "");
}

#if defined(_WIN32)
// Windows N without the Media Feature Pack (forced): no Media Foundation call, the ffmpeg way, and a line that says what helps.
TEST(os_video_without_media_foundation_takes_the_ffmpeg_way) {
    setEnvVar("SCULPTFORGE_FFMPEG", (fs::temp_directory_path() / "no-such-dir" / "ffmpeg").string());
    setEnvVar("SF_VIDEO_ENCODER", "");
    setMediaFoundationMissingForTest(true);
    CHECK(!mediaFoundationPresent());
    CHECK(!osVideoEncoderAvailable());
    VideoEncoderSpec spec;
    spec.output = (fs::temp_directory_path() / "sf-no-media-foundation.mp4").string();
    spec.width = 320;
    spec.height = 240;
    spec.fps = 30;
    spec.what = "timelapse";
    spec.osEncoder = true;
    std::vector<std::string> logged;
    spec.log = [&](const std::string& m) { logged.push_back(m); };
    VideoEncoder enc;
    std::string error;
    CHECK(!enc.start(spec, error));
    CHECK(error.find("needs ffmpeg") != std::string::npos);
    CHECK(error.find("Media Feature Pack") != std::string::npos);
    CHECK(logged.size() == 2); // (ffmpeg was tried, and there is none either: said once, as the error)
    CHECK(!logged.empty() && logged[0].find("trying ffmpeg") != std::string::npos);
    CHECK(!logged.empty() && logged.back() == error);
    setMediaFoundationMissingForTest(false);
    CHECK(mediaFoundationPresent()); // (the runner is not an N edition)
    setEnvVar("SCULPTFORGE_FFMPEG", "");
}
#endif

TEST(os_video_sf_video_encoder_ffmpeg_turns_the_os_encoder_off) {
    setEnvVar("SF_VIDEO_ENCODER", "ffmpeg");
    CHECK(!makeOsVideoEncoder());
    CHECK(!osVideoEncoderAvailable());
    setEnvVar("SF_VIDEO_ENCODER", "");
}
// SF_VIDEO_BENCH=1: the same frames through the system encoder and through ffmpeg (when installed), at the sizes the
// exports use: a 30 s 1080p30 timelapse (900 frames) and a 360-degree turntable (360 frames 1080p60). Frames are a lit
// sphere turning over a gradient, as a turntable looks. Prints seconds, MB and the bit rate per backend.
TEST(nightly_video_encoder_bench) {
    if (!std::getenv("SF_VIDEO_BENCH")) return;
    const int w = 1920, h = 1080;
    auto frameAt = [&](int i, int n, std::vector<uint8_t>& px) {
        px.resize(size_t(w) * h * 4);
        const double turn = 6.283185307 * double(i) / double(n);
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x) {
                uint8_t* p = &px[(size_t(y) * w + x) * 4];
                const double dx = (x - w * 0.5) / (h * 0.38), dy = (y - h * 0.5) / (h * 0.38);
                const double r2 = dx * dx + dy * dy;
                if (r2 < 1.0) {
                    const double dz = std::sqrt(1.0 - r2);
                    const double lon = std::atan2(dx, dz) + turn; // surface detail that turns with the model
                    const double bump = 0.08 * std::sin(lon * 23.0) * std::sin(dy * 17.0);
                    const double lit = std::clamp(0.25 + 0.75 * (0.5 * dz - 0.4 * dy + 0.3 * dx + bump), 0.0, 1.0);
                    p[0] = uint8_t(200 * lit + 20), p[1] = uint8_t(180 * lit + 18), p[2] = uint8_t(165 * lit + 16);
                } else {
                    const uint8_t g = uint8_t(28 + 20 * double(y) / h);
                    p[0] = g, p[1] = g, p[2] = uint8_t(g + 4);
                }
                p[3] = 255;
            }
    };
    struct Case { const char* name; int frames, fps; } cases[] = {{"timelapse 30 s 1080p30", 900, 30}, {"turntable 360 1080p60", 360, 60}};
    const fs::path dir = fs::temp_directory_path() / "sf-video-bench";
    std::error_code ec;
    fs::create_directories(dir, ec);
    std::vector<std::vector<uint8_t>> frames;
    for (const Case& c : cases) {
        frames.assign(size_t(c.frames), {});
        for (int i = 0; i < c.frames; ++i) frameAt(i, c.frames, frames[size_t(i)]);
        for (const char* backend : {"os", "ffmpeg"}) {
            setEnvVar("SF_VIDEO_ENCODER", std::strcmp(backend, "ffmpeg") == 0 ? "ffmpeg" : "");
            VideoEncoderSpec spec;
            spec.output = (dir / (std::string(backend) + ".mp4")).string();
            spec.width = w, spec.height = h, spec.fps = c.fps;
            spec.osEncoder = true;
            spec.outputArgs = {"-c:v", "libx264", "-preset", "medium", "-crf", "18", "-pix_fmt", "yuv420p", "-movflags", "+faststart"};
            spec.log = [](const std::string&) {};
            VideoEncoder enc;
            std::string error;
            const auto t0 = std::chrono::steady_clock::now();
            bool ok = enc.start(spec, error);
            for (size_t i = 0; ok && i < frames.size(); ++i) ok = enc.write(frames[i].data(), frames[i].size());
            ok = ok && enc.finish(error);
            const double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
            const double mb = double(fs::file_size(spec.output, ec)) / 1e6;
            if (ok) std::printf("VIDEO BENCH %s: %s: %.2f s (%.0f fps), %.2f MB (%.1f Mbit/s)\n", c.name, enc.backend().c_str(), s,
                                double(c.frames) / s, mb, mb * 8.0 / (double(c.frames) / c.fps));
            else std::printf("VIDEO BENCH %s: %s: not run (%s)\n", c.name, backend, error.c_str());
        }
    }
    setEnvVar("SF_VIDEO_ENCODER", "");
    fs::remove_all(dir, ec);
}
#endif
