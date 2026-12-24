// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// ai/ScreenRecorder.h (File > Record video): the video's size, the fit, the logo, the pointer, the file name, and a short
// recording through ffmpeg (skipped where there is none).
#include "TestHarness.h"
#include "ai/Process.h"
#include "ai/ScreenRecorder.h"


#include <filesystem>
#include <fstream>

using namespace sf;
using namespace sf::ai;
using namespace sf::test;

namespace {
std::vector<uint8_t> solid(int w, int h, uint8_t v) { return std::vector<uint8_t>(size_t(w) * size_t(h) * 4, v); }
int at(const std::vector<uint8_t>& p, int w, int x, int y) { return p[(size_t(y) * size_t(w) + size_t(x)) * 4]; }
} // namespace

TEST(record_the_video_is_even_keeps_the_shape_and_is_at_most_1) {
    int w = 0, h = 0;
    recordSize(1280, 721, 1920, w, h);
    CHECK(w == 1280);
    CHECK(h == 720);
    recordSize(3840, 2160, 1920, w, h);
    CHECK(w == 1920);
    CHECK(h == 1080);
    recordSize(1000, 3000, 1920, w, h);
    CHECK(w == 640);
    CHECK(h == 1920);
}

TEST(record_a_window_of_another_shape_is_centred_on_black_a_lo) {
    std::vector<uint8_t> out;
    const auto src = solid(100, 100, 200);
    recordFit(src.data(), 100, 100, out, 200, 100);
    CHECK(at(out, 200, 10, 50) == 0);
    CHECK(at(out, 200, 100, 50) == 200);
    CHECK(at(out, 200, 190, 50) == 0);
    const auto odd = solid(101, 51, 77);
    recordFit(odd.data(), 101, 51, out, 100, 50);
    CHECK(at(out, 100, 0, 0) == 77);
    CHECK(at(out, 100, 99, 49) == 77);
    std::vector<uint8_t> marked = solid(5, 3, 10); // (the same size: each pixel where it was, opaque)
    marked[(2 * 5 + 3) * 4] = 200;
    marked[(2 * 5 + 3) * 4 + 3] = 0;
    recordFit(marked.data(), 5, 3, out, 4, 2);
    CHECK(out.size() == 4u * 2u * 4u);
    recordFit(marked.data(), 5, 3, out, 5, 3);
    CHECK(at(out, 5, 3, 2) == 200);
    CHECK(out[(2 * 5 + 3) * 4 + 3] == 255);
}

TEST(record_the_logo_stays_inside_its_corner) {
    for (int c = 0; c < 4; ++c) {
        const LogoRect r = recordLogoRect(1920, 1080, 256, 256, LogoCorner(c));
        CHECK(r.w == 108);
        CHECK(r.x >= 0);
        CHECK(r.x + r.w <= 1920);
        CHECK(r.y >= 0);
        CHECK(r.y + r.h <= 1080);
        CHECK((r.x < 960) == (c % 2 == 0));
        CHECK((r.y < 540) == (c < 2));
    }
    Image logo;
    logo.width = logo.height = 2;
    logo.rgba = solid(2, 2, 255);
    auto frame = solid(200, 100, 10);
    recordDrawLogo(frame, 200, 100, logo, LogoCorner::TopLeft);
    const LogoRect r = recordLogoRect(200, 100, 2, 2, LogoCorner::TopLeft);
    CHECK(at(frame, 200, r.x, r.y) == 255);
    CHECK(at(frame, 200, 199, 99) == 10);
}

TEST(record_the_pointer_is_drawn_and_clipped_at_the_edges) {
    auto frame = solid(50, 50, 100);
    recordDrawPointer(frame, 50, 50, 0.0f, 0.0f, 8.0f, true);
    CHECK(at(frame, 50, 0, 0) == 240);
    CHECK(at(frame, 50, 40, 40) == 100);
    recordDrawPointer(frame, 50, 50, -5.0f, 10.0f, 8.0f, false); // (outside: nothing)
    CHECK(at(frame, 50, 0, 20) == 100);
}

TEST(record_a_file_name_never_replaces_a_recording) {
    const auto dir = std::filesystem::temp_directory_path() / "sf-record-names";
    std::filesystem::remove_all(dir);
    std::filesystem::create_directories(dir);
    std::tm when{};
    when.tm_year = 126, when.tm_mon = 11, when.tm_mday = 22, when.tm_hour = 9, when.tm_min = 5;
    const std::string first = recordPath(dir.string(), when);
    CHECK(first.find("sculptforge-2026-12-22-090500.mp4") != std::string::npos);
    std::ofstream(first) << "x";
    CHECK(recordPath(dir.string(), when).find("090500-2.mp4") != std::string::npos);
    std::filesystem::remove_all(dir);
}

TEST(record_the_video_lasts_as_long_as_the_recording_late_fram) {
    if (findFfmpegExe().empty()) return;
    const auto file = std::filesystem::temp_directory_path() / "sf-record-test.mp4";
    std::filesystem::remove(file);
    VideoEncoderSpec spec;
    spec.output = file.string();
    spec.width = 64, spec.height = 48, spec.fps = 30, spec.what = "recording";
    spec.outputArgs = {"-c:v", "libx264", "-pix_fmt", "yuv420p"};
    ScreenRecorder rec;
    std::string error;
    const bool started = rec.start(spec, Image{}, LogoCorner::BottomRight, error);
    CHECK(started);
    if (!started) return;
    auto frame = [] {
        RecordFrame f;
        f.width = 64, f.height = 48;
        f.rgba = solid(64, 48, 128);
        return f;
    };
    CHECK(rec.wants(0.0));
    rec.push(frame(), 0.0);
    CHECK(!rec.wants(0.01)); // (the same thirtieth of a second)
    CHECK(rec.wants(0.5));
    rec.asked(0.5);
    CHECK(!rec.wants(0.51)); // (on its way from the GPU: not asked for twice)
    CHECK(rec.wants(0.54));  // (the next thirtieth is, before the one on its way has arrived)
    rec.push(frame(), 0.5);
    CHECK(rec.framesQueued() == 16);
    CHECK(rec.stop(1.0, error));
    CHECK(std::filesystem::file_size(file) > 0);
    std::filesystem::remove(file);
}
