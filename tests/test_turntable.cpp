// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The turntable video's promises (core/TurntablePlan.h, ai/TurntableOutput.h): smooth playback is made by the schedule, so it
// is tested as numbers. Frame k sits at exactly 360 k / N degrees (equal steps, no drift), the last frame is one step short of
// the first (the loop repeats no picture and has no speed change), the speed is even unless Ease in/out is chosen, the frame
// rate is constant (MP4 30 or 60, a GIF 25 / 20 / 10: its delays are whole hundredths), sizes are even and within limits, a
// transparent MP4 is refused, and the transparent matte gives back what was drawn. With ffmpeg and ffprobe installed, a short
// MP4 and GIF are written and ffprobe reads their rate, frame count, duration, codec, pixel format and loop; without ffmpeg
// the PNG frames are written with the command that makes the video, except an MP4 where the system has its own H.264 encoder
// (Windows, macOS, iPad): that one is made with no ffmpeg at all.
#include "TestHarness.h"

#ifndef SF_IOS // (the iPad starts no other programs)

#include "ai/OsVideoEncoder.h"
#include "ai/Process.h"
#include "ai/TurntableOutput.h"
#include "core/TurntablePlan.h"

#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>

using namespace sf;
namespace fs = std::filesystem;

namespace {

constexpr double kTwoPi = 6.283185307179586;

void setEnv(const char* name, const std::string& value) {
#if defined(_WIN32)
    _putenv_s(name, value.c_str());
#else
    setenv(name, value.c_str(), 1);
#endif
}

TurntablePlan planOf(TurntableFormat f, double seconds = 6.0, int size = 0, int fps = 0, bool ease = false) {
    TurntableOptions o;
    o.format = f;
    o.seconds = seconds;
    o.size = size;
    o.fps = fps;
    o.ease = ease;
    return planTurntable(o);
}

// A picture that changes with the frame, so a dropped or repeated frame shows in the count and a moving object in the file.
std::vector<uint8_t> picture(int w, int h, int frame, bool alpha = false) {
    std::vector<uint8_t> px(size_t(w) * size_t(h) * 4);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            uint8_t* p = &px[(size_t(y) * size_t(w) + size_t(x)) * 4];
            const bool dot = std::abs(x - (4 + frame * 2) % w) < 6 && std::abs(y - h / 2) < 6;
            p[0] = dot ? 230 : 30;
            p[1] = dot ? 120 : 40;
            p[2] = dot ? 60 : 50;
            p[3] = alpha && !dot ? 0 : 255;
        }
    return px;
}

std::string probe(const std::string& file, const std::string& entries) { // ffprobe's value lines, "" when it isn't installed
    const std::string exe = ai::findOnPath("ffprobe");
    if (exe.empty()) return {};
    std::string out;
    ai::runProcess(exe, {"-v", "error", "-select_streams", "v:0", "-count_frames", "-show_entries", entries, "-of",
                         "default=noprint_wrappers=1", file}, out, fs::temp_directory_path().string());
    return out;
}
std::string field(const std::string& text, const std::string& key) {
    const size_t at = text.find(key + "=");
    if (at == std::string::npos) return {};
    const size_t end = text.find_first_of("\r\n", at);
    return text.substr(at + key.size() + 1, end == std::string::npos ? std::string::npos : end - at - key.size() - 1);
}
double frac(const std::string& r) { // "30/1"
    const size_t s = r.find('/');
    return s == std::string::npos ? std::atof(r.c_str()) : std::atof(r.substr(0, s).c_str()) / std::atof(r.substr(s + 1).c_str());
}

} // namespace

TEST(turntable_even_steps_and_loop_closure) {
    for (const TurntableFormat f : {TurntableFormat::Mp4, TurntableFormat::Gif}) {
        const TurntablePlan p = planOf(f, 6.0);
        CHECK(p.ok);
        CHECK(p.frames == 6 * p.fps); // N = seconds x fps
        const double step = kTwoPi / double(p.frames);
        CHECK(std::abs(turntableAngle(p, 0)) < 1e-12);
        double worst = 0.0;
        for (int k = 1; k < p.frames; ++k) worst = std::max(worst, std::abs((turntableAngle(p, k) - turntableAngle(p, k - 1)) - step));
        CHECK(worst < 1e-9); // equal angle steps, 360 / N degrees each
        // One step short of the first: the last frame plus a step is the start again, and no frame repeats another
        CHECK(std::abs(turntableAngle(p, p.frames - 1) + step - kTwoPi) < 1e-9);
        CHECK(turntableAngle(p, p.frames - 1) < kTwoPi - 0.5 * step);
        CHECK(std::abs(turntableAngle(p, p.frames)) < 1e-12); // (past the end: the start, the loop)
    }
}

TEST(turntable_ease_is_a_choice_and_closes_the_loop) {
    CHECK(!TurntableOptions{}.ease); // never the default
    const TurntablePlan p = planOf(TurntableFormat::Mp4, 4.0, 0, 0, true);
    CHECK(p.options.ease);
    double previous = -1.0, firstStep = 0.0, midStep = 0.0, lastStep = 0.0;
    for (int k = 0; k < p.frames; ++k) {
        const double a = turntableAngle(p, k);
        CHECK(a > previous || k == 0); // never backwards
        if (k == 1) firstStep = a - previous;
        if (k == p.frames / 2) midStep = a - previous;
        if (k == p.frames - 1) lastStep = a - previous;
        previous = a;
    }
    CHECK(firstStep < 0.1 * midStep); // eases in
    CHECK(lastStep < 0.1 * midStep);  // and out: the loop point is at rest, no jump
    CHECK(std::abs(turntableProgress(0.0, true)) < 1e-12 && std::abs(turntableProgress(1.0, true) - 1.0) < 1e-12);
    CHECK(turntableAngle(p, p.frames - 1) < kTwoPi);
}

TEST(turntable_plan_limits_and_rates) {
    TurntablePlan p = planOf(TurntableFormat::Mp4);
    CHECK(p.fps == 30 && p.options.size == 1080 && p.width == 1080 && p.height == 608 && p.frames == 180);
    p = planOf(TurntableFormat::Mp4, 6.0, 0, 60);
    CHECK(p.fps == 60 && p.frames == 360);
    p = planOf(TurntableFormat::Mp4, 6.0, 0, 41);
    CHECK(p.fps == 30); // only 30 and 60
    p = planOf(TurntableFormat::Gif);
    CHECK(p.fps == 25 && p.width == 640 && p.height == 360 && p.frames == 150);
    for (const int asked : {7, 12, 15, 18, 24, 25, 30, 60}) { // a GIF's delay is whole hundredths of a second
        const int fps = planOf(TurntableFormat::Gif, 6.0, 0, asked).fps;
        CHECK(fps == 10 || fps == 20 || fps == 25);
    }
    CHECK(planOf(TurntableFormat::Mp4, 1.0).options.seconds == 2.0 && planOf(TurntableFormat::Mp4, 99.0).options.seconds == 30.0);
    CHECK(planOf(TurntableFormat::Mp4, 6.0, 100).options.size == 480 && planOf(TurntableFormat::Mp4, 6.0, 9000).options.size == 2160);
    CHECK(planOf(TurntableFormat::Gif, 6.0, 4000).options.size == 960);
    for (const TurntableShape shape : {TurntableShape::Wide, TurntableShape::Square, TurntableShape::Tall})
        for (const int size : {481, 777, 1081, 2159}) {
            TurntableOptions o;
            o.shape = shape;
            o.size = size;
            const TurntablePlan q = planTurntable(o);
            CHECK(q.width % 2 == 0 && q.height % 2 == 0 && q.width > 0 && q.height > 0); // (yuv420p)
            CHECK(std::max(q.width, q.height) <= size + 1);
        }
    // A long, large GIF is kept to what ffmpeg can hold, and says so
    p = planOf(TurntableFormat::Gif, 30.0, 960);
    CHECK(double(p.width) * p.height * 4.0 * p.frames <= kTurntableGifMaxBytes && !p.note.empty());
    // Transparent: a GIF or frames; never an MP4
    TurntableOptions t;
    t.background = TurntableBackground::Transparent;
    CHECK(!planTurntable(t).ok && !planTurntable(t).error.empty());
    t.format = TurntableFormat::Gif;
    CHECK(planTurntable(t).ok);
    t.format = TurntableFormat::Mp4;
    t.framesOnly = true;
    CHECK(planTurntable(t).ok);
    TurntableFormat f{};
    CHECK(turntableFormatForPath("a/b.GIF", f) && f == TurntableFormat::Gif);
    CHECK(turntableFormatForPath("x.mp4", f) && f == TurntableFormat::Mp4);
    CHECK(turntableFormatForPath("x.folder/name", f) && f == TurntableFormat::Mp4);
    CHECK(!turntableFormatForPath("x.png", f));
}

TEST(turntable_matte_gives_back_what_was_drawn) {
    // A red pixel, half see-through, and a solid one, over black and over white
    const uint8_t black[8] = {100, 0, 0, 255, 40, 80, 120, 255};
    const uint8_t white[8] = {227, 127, 127, 255, 40, 80, 120, 255};
    uint8_t out[8];
    turntableMatte(black, white, 2, out);
    CHECK(std::abs(int(out[3]) - 128) <= 2 && std::abs(int(out[0]) - 200) <= 3 && out[1] <= 2 && out[2] <= 2);
    CHECK(out[7] == 255 && out[4] == 40 && out[5] == 80 && out[6] == 120);
    const uint8_t nothingB[4] = {0, 0, 0, 255}, nothingW[4] = {255, 255, 255, 255};
    turntableMatte(nothingB, nothingW, 1, out);
    CHECK(out[3] == 0);
}

TEST(turntable_frames_folder_and_missing_ffmpeg) {
    const fs::path dir = fs::temp_directory_path() / "sf-turntable-frames";
    std::error_code ec;
    fs::remove_all(dir, ec);
    fs::create_directories(dir, ec);
    TurntableOptions o;
    o.format = TurntableFormat::Gif;
    o.seconds = 2.0;
    o.size = 240;
    o.fps = 10;
    TurntablePlan plan = planTurntable(o);
    CHECK(plan.frames == 20);
    // ffmpeg is not found: the frames are written, and the message says how to make the file (never a silent nothing)
    setEnv("SCULPTFORGE_FFMPEG", "/no/such/folder/ffmpeg");
    ai::TurntableOutput out;
    std::string error;
    const std::string target = (dir / "spin.gif").string();
    CHECK(out.begin(plan, target, error));
    CHECK(out.toFrames());
    for (int k = 0; k < plan.frames; ++k) CHECK(out.write(picture(plan.width, plan.height, k).data()));
    const ai::TurntableDone done = out.finish();
    setEnv("SCULPTFORGE_FFMPEG", "");
    CHECK(done.ok && done.frames && done.ffmpegMissing);
    CHECK(done.message.find("ffmpeg") != std::string::npos);
    CHECK(done.command.find("ffmpeg -framerate 10 ") == 0 && done.command.find("palettegen") != std::string::npos &&
          done.command.find("-loop 0") != std::string::npos && done.command.find("frame_%04d.png") != std::string::npos);
    int pngs = 0;
    for (const auto& e : fs::directory_iterator(dir / "spin-frames", ec)) pngs += e.path().extension() == ".png";
    CHECK(pngs == plan.frames);
    CHECK(fs::exists(dir / "spin-frames" / "frame_0001.png") && fs::exists(dir / "spin-frames" / "frame_0020.png"));
    // Stop removes what was written
    ai::TurntableOutput stopped;
    CHECK(stopped.begin(plan, (dir / "stop.gif").string(), error));
    stopped.write(picture(plan.width, plan.height, 0).data());
    stopped.cancel();
    CHECK(!fs::exists(dir / "stop-frames"));
    // PNG frames asked for: written even where ffmpeg is installed
    o.framesOnly = true;
    plan = planTurntable(o);
    ai::TurntableOutput framesOnly;
    CHECK(framesOnly.begin(plan, (dir / "only.mp4").string(), error) && framesOnly.toFrames());
    for (int k = 0; k < plan.frames; ++k) framesOnly.write(picture(plan.width, plan.height, k).data());
    const ai::TurntableDone d2 = framesOnly.finish();
    CHECK(d2.ok && !d2.ffmpegMissing && d2.message.find("PNG frames") != std::string::npos);
    fs::remove_all(dir, ec);
}

TEST(turntable_writes_an_mp4_and_a_gif_ffprobe_agrees) {
    if (ai::findFfmpegExe().empty() || ai::findOnPath("ffprobe").empty()) {
        std::printf("  (skipped: ffmpeg and ffprobe are not installed)\n");
        return;
    }
    const fs::path dir = fs::temp_directory_path() / "sf-turntable-files";
    std::error_code ec;
    fs::remove_all(dir, ec);
    fs::create_directories(dir, ec);
    ai::TurntableOutput shared; // (one writer, file after file: the app keeps one)
    { // MP4: 2 s at 30 fps, odd-looking size rounded to even
        TurntableOptions o;
        o.seconds = 2.0;
        o.size = 480;
        const TurntablePlan plan = planTurntable(o);
        ai::TurntableOutput& out = shared;
        std::string error;
        CHECK(out.begin(plan, (dir / "t.mp4").string(), error));
        for (int k = 0; k < plan.frames; ++k) CHECK(out.write(picture(plan.width, plan.height, k).data()));
        const ai::TurntableDone d = out.finish();
        CHECK(d.ok && d.bytes > 0 && !d.frames);
        const std::string info = probe((dir / "t.mp4").string(), "stream=codec_name,pix_fmt,width,height,r_frame_rate,avg_frame_rate,nb_read_frames,duration");
        CHECK(field(info, "codec_name") == "h264" && field(info, "pix_fmt") == "yuv420p");
        CHECK(field(info, "width") == std::to_string(plan.width) && field(info, "height") == std::to_string(plan.height));
        CHECK(std::abs(frac(field(info, "r_frame_rate")) - 30.0) < 1e-6 && std::abs(frac(field(info, "avg_frame_rate")) - 30.0) < 1e-6);
        CHECK(field(info, "nb_read_frames") == "60");
        CHECK(std::abs(std::atof(field(info, "duration").c_str()) - 2.0) < 0.05);
        std::ifstream f(dir / "t.mp4", std::ios::binary); // faststart: the index (moov) comes before the pictures (mdat)
        std::string head(4096, '\0');
        f.read(head.data(), std::streamsize(head.size()));
        CHECK(head.find("moov") != std::string::npos && (head.find("mdat") == std::string::npos || head.find("moov") < head.find("mdat")));
    }
    { // GIF: 2 s at 25 fps, loops forever
        TurntableOptions o;
        o.format = TurntableFormat::Gif;
        o.seconds = 2.0;
        o.size = 240;
        const TurntablePlan plan = planTurntable(o);
        ai::TurntableOutput& out = shared;
        std::string error;
        CHECK(out.begin(plan, (dir / "t.gif").string(), error));
        for (int k = 0; k < plan.frames; ++k) CHECK(out.write(picture(plan.width, plan.height, k).data()));
        const ai::TurntableDone d = out.finish();
        CHECK(d.ok && d.bytes > 0);
        const std::string info = probe((dir / "t.gif").string(), "stream=codec_name,width,height,r_frame_rate,nb_read_frames,duration");
        CHECK(field(info, "codec_name") == "gif" && field(info, "nb_read_frames") == "50");
        CHECK(std::abs(frac(field(info, "r_frame_rate")) - 25.0) < 1e-6);
        CHECK(std::abs(std::atof(field(info, "duration").c_str()) - 2.0) < 0.05);
        std::ifstream f(dir / "t.gif", std::ios::binary); // the NETSCAPE2.0 block with loop count 0: forever
        std::string bytes((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
        const size_t at = bytes.find("NETSCAPE2.0");
        CHECK(at != std::string::npos && bytes.size() > at + 16 && bytes[at + 11] == 3 && bytes[at + 12] == 1 && bytes[at + 13] == 0 && bytes[at + 14] == 0);
    }
    { // A transparent GIF keeps its transparency (a palette entry is transparent)
        TurntableOptions o;
        o.format = TurntableFormat::Gif;
        o.background = TurntableBackground::Transparent;
        o.seconds = 2.0;
        o.size = 240;
        const TurntablePlan plan = planTurntable(o);
        ai::TurntableOutput& out = shared;
        std::string error;
        CHECK(out.begin(plan, (dir / "a.gif").string(), error));
        for (int k = 0; k < plan.frames; ++k) CHECK(out.write(picture(plan.width, plan.height, k, true).data()));
        CHECK(out.finish().ok);
        const std::string info = probe((dir / "a.gif").string(), "stream=nb_read_frames");
        CHECK(field(info, "nb_read_frames") == "50");
    }
    fs::remove_all(dir, ec);
}

namespace {
uint32_t be32(const std::string& s, size_t at) {
    return (uint32_t(uint8_t(s[at])) << 24) | (uint32_t(uint8_t(s[at + 1])) << 16) | (uint32_t(uint8_t(s[at + 2])) << 8) |
           uint32_t(uint8_t(s[at + 3]));
}
double mp4Seconds(const std::string& file) { // the mvhd box's duration (-1 without one)
    const size_t at = file.find("mvhd");
    if (at == std::string::npos || at + 24 > file.size()) return -1;
    if (uint8_t(file[at + 4]) == 0) return double(be32(file, at + 20)) / double(be32(file, at + 16));
    if (at + 36 > file.size()) return -1;
    return (double(be32(file, at + 28)) * 4294967296.0 + double(be32(file, at + 32))) / double(be32(file, at + 24));
}
} // namespace

// The smoothness bar the system encoder is held to: 6 s at 60 fps, 1080p = 360 frames exactly one degree apart.
TEST(turntable_1080p60_is_360_even_frames) {
    const TurntablePlan p = planOf(TurntableFormat::Mp4, 6.0, 1920, 60);
    CHECK(p.ok && p.frames == 360 && p.width == 1920 && p.height == 1080 && p.fps == 60);
    const double step = kTwoPi / 360.0;
    for (int k = 1; k < p.frames; ++k) CHECK(std::abs(turntableAngle(p, k) - turntableAngle(p, k - 1) - step) < 1e-9);
    const TurntablePlan g = planOf(TurntableFormat::Gif, 6.0, 640, 20); // a GIF: the same even steps at its own rate
    CHECK(g.ok && g.frames == 120);
    for (int k = 1; k < g.frames; ++k) CHECK(std::abs(turntableAngle(g, k) - turntableAngle(g, k - 1) - kTwoPi / 120.0) < 1e-9);
}

// No ffmpeg anywhere: an MP4 is made by the system's encoder where there is one (Windows 10/11, macOS), else (Linux, a
// Windows "N" edition: SF_VIDEO_ENCODER=ffmpeg stands in for it) the PNG frames with the command. A GIF always needs ffmpeg.
TEST(turntable_mp4_without_ffmpeg_uses_the_system_encoder) {
    const fs::path dir = fs::temp_directory_path() / "sf-turntable-os";
    std::error_code ec;
    fs::remove_all(dir, ec);
    fs::create_directories(dir, ec);
    setEnv("SCULPTFORGE_FFMPEG", (dir / "no-such-dir" / "ffmpeg").string());
    setEnv("SF_VIDEO_ENCODER", "");
    const TurntablePlan mp4 = planOf(TurntableFormat::Mp4, 2.0, 480, 60);
    CHECK(mp4.frames == 120);
    CHECK(ai::TurntableOutput::needsFfmpeg(mp4) == !ai::osVideoEncoderAvailable());
    CHECK(ai::TurntableOutput::needsFfmpeg(planOf(TurntableFormat::Gif)));
    {
        ai::TurntableOutput out;
        std::string error;
        CHECK(out.begin(mp4, (dir / "spin.mp4").string(), error));
        CHECK(out.toFrames() == !ai::osVideoEncoderAvailable());
        for (int k = 0; k < mp4.frames; ++k) CHECK(out.write(picture(mp4.width, mp4.height, k).data()));
        const ai::TurntableDone d = out.finish();
        CHECK(d.ok);
        if (ai::osVideoEncoderAvailable()) {
            CHECK(!d.frames && !d.ffmpegMissing && d.command.empty());
            std::ifstream f(dir / "spin.mp4", std::ios::binary);
            const std::string file((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
            CHECK(file.size() > 1000 && file.compare(4, 4, "ftyp") == 0);
            CHECK(file.find("avc1") != std::string::npos);                             // H.264
            CHECK(file.find("moov") != std::string::npos);
#if defined(__APPLE__)
            CHECK(file.find("moov") < file.find("mdat")); // the index first (AVFoundation; Media Foundation keeps it at the end)
#endif
            CHECK(std::abs(mp4Seconds(file) - 2.0) < 0.05);
            CHECK(!fs::exists(dir / "spin-frames"));
        } else {
            CHECK(d.frames && d.ffmpegMissing && !d.command.empty());
        }
    }
    { // A GIF: ffmpeg or the frames, on every system
        ai::TurntableOutput out;
        std::string error;
        const TurntablePlan gif = planOf(TurntableFormat::Gif, 2.0, 240, 10);
        CHECK(out.begin(gif, (dir / "spin.gif").string(), error) && out.toFrames());
        for (int k = 0; k < gif.frames; ++k) out.write(picture(gif.width, gif.height, k).data());
        const ai::TurntableDone d = out.finish();
        CHECK(d.ok && d.frames && d.ffmpegMissing);
    }
    { // No system encoder either (SF_VIDEO_ENCODER=ffmpeg, as on Linux): the MP4's frames and the command
        setEnv("SF_VIDEO_ENCODER", "ffmpeg");
        CHECK(ai::TurntableOutput::needsFfmpeg(mp4));
        ai::TurntableOutput out;
        std::string error;
        CHECK(out.begin(mp4, (dir / "n.mp4").string(), error) && out.toFrames());
        out.write(picture(mp4.width, mp4.height, 0).data());
        out.cancel();
        CHECK(!fs::exists(dir / "n-frames"));
        setEnv("SF_VIDEO_ENCODER", "");
    }
    setEnv("SCULPTFORGE_FFMPEG", "");
    fs::remove_all(dir, ec);
}

// The command to paste survives a quote in a path (it never ends the string early).
TEST(turntable_command_quotes_paths) {
    const TurntablePlan p = planOf(TurntableFormat::Mp4, 2.0);
    const std::string c = ai::TurntableOutput::commandFor(p, "/tmp/a\"b-frames", "/tmp/a\"b.mp4");
#if defined(_WIN32)
    CHECK(c.find("a`\"b") != std::string::npos);
#else
    CHECK(c.find("a\\\"b-frames") != std::string::npos && c.find("a\\\"b.mp4\"") != std::string::npos);
#endif
    CHECK(c.find("frame_%04d.png") != std::string::npos);
}

#endif
