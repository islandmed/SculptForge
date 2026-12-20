// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai/TurntableOutput.h"

#include "ai/Process.h"
#include "core/Image.h"

#include <cmath>
#include <cstdio>
#include <filesystem>
#include <system_error>

namespace sf::ai {

namespace fs = std::filesystem;

namespace {
fs::path u8path(const std::string& s) { return fs::path(std::u8string(s.begin(), s.end())); }
std::string u8string(const fs::path& p) {
    const auto s = p.u8string();
    return std::string(s.begin(), s.end());
}
std::string framePath(const std::string& folder, int index) { // 1-based names, the order ffmpeg's %04d reads
    char name[32];
    std::snprintf(name, sizeof name, "frame_%04d.png", index);
    return u8string(u8path(folder) / name);
}
const char* kGifFilter = "split[a][b];[a]palettegen=stats_mode=diff%s[p];[b][p]paletteuse=dither=bayer:bayer_scale=5%s";
std::string gifFilter(bool transparent, bool input0) {
    char text[256];
    std::snprintf(text, sizeof text, kGifFilter, transparent ? ":reserve_transparent=1" : "", transparent ? ":alpha_threshold=128:diff_mode=rectangle" : ":diff_mode=rectangle");
    return std::string(input0 ? "[0:v]" : "") + text;
}
} // namespace

std::string turntableSizeText(uint64_t bytes) {
    char text[32];
    if (bytes >= 1000000) std::snprintf(text, sizeof text, "%.1f MB", double(bytes) / 1e6);
    else std::snprintf(text, sizeof text, "%llu KB", (unsigned long long)((bytes + 999) / 1000));
    return text;
}

std::string TurntableOutput::framesFolderFor(const std::string& path) {
    fs::path p = u8path(path);
    p.replace_extension();
    return u8string(p) + "-frames";
}

std::vector<std::string> TurntableOutput::encoderArgs(const TurntablePlan& plan) {
    if (plan.options.format == TurntableFormat::Gif)
        return {"-filter_complex", gifFilter(plan.transparent(), true), "-loop", "0", "-r", std::to_string(plan.fps)};
    return {"-c:v", "libx264", "-preset", "medium", "-crf", "18", "-pix_fmt", "yuv420p", "-vf", "scale=out_color_matrix=bt709",
            "-colorspace", "bt709", "-color_primaries", "bt709", "-color_trc", "bt709", "-r", std::to_string(plan.fps),
            "-movflags", "+faststart"};
}

// A path in double quotes for a terminal: a quote inside is escaped (\" for sh; PowerShell takes `" and `$ ), so pasting it never
// ends the string early.
static std::string quoted(const std::string& path) {
    std::string q = "\"";
    for (char c : path) {
#if defined(_WIN32)
        if (c == '"' || c == '`' || c == '$') q += '`';
#else
        if (c == '"' || c == '\\' || c == '$' || c == '`') q += '\\';
#endif
        q += c;
    }
    return q + "\"";
}

std::string TurntableOutput::commandFor(const TurntablePlan& plan, const std::string& folder, const std::string& out) {
    const std::string first = framePath(folder, 1);
    const std::string in = quoted(first.substr(0, first.size() - std::string("0001.png").size()) + "%04d.png");
    std::string c = "ffmpeg -framerate " + std::to_string(plan.fps) + " -i " + in + " ";
    if (plan.options.format == TurntableFormat::Gif)
        c += "-filter_complex \"" + gifFilter(plan.transparent(), false) + "\" -loop 0 ";
    else
        c += "-c:v libx264 -crf 18 -pix_fmt yuv420p -movflags +faststart ";
    return c + quoted(out);
}

bool TurntableOutput::begin(const TurntablePlan& plan, const std::string& path, std::string& error,
                            std::function<void(const std::string&)> log) {
    plan_ = plan;
    path_ = path;
    written_ = 0;
    failed_ = false;
    error_.clear();
    frameBytes_ = 0;
    if (path.empty()) {
        error = "The turntable has no file name to write to";
        return false;
    }
    // An MP4 goes to the system's own H.264 encoder where there is one (Windows 10/11, macOS, iPad): nothing to install. A GIF,
    // and an MP4 on Linux or a Windows "N" edition, need ffmpeg; without it the frames go to a folder with the command.
    ffmpegMissing_ = needsFfmpeg(plan) && findFfmpegExe().empty();
    frames_ = plan.options.framesOnly || ffmpegMissing_;
    if (!frames_ && !startEncoder(plan, path, error, log)) {
        // The system's encoder couldn't start (a size the hardware refuses ...) and there is no ffmpeg: the frames, as above.
        // Anything else (a folder that can't be written, ffmpeg failing) is said as it is.
        if (error.rfind(VideoEncoder::notFoundMessage("turntable video"), 0) != 0) return false;
        ffmpegMissing_ = frames_ = true;
        error.clear();
    }
    if (frames_) {
        folder_ = framesFolderFor(path);
        std::error_code ec;
        fs::create_directories(u8path(folder_), ec);
        if (ec || !fs::is_directory(u8path(folder_), ec)) {
            error = "The turntable's frames can't be written to " + folder_ + (ec ? ": " + ec.message() : std::string());
            return false;
        }
        begun_ = true;
        return true;
    }
    begun_ = true;
    return true;
}

bool TurntableOutput::needsFfmpeg(const TurntablePlan& plan) {
    if (plan.options.framesOnly) return false;
    return plan.options.format == TurntableFormat::Gif || !osVideoEncoderAvailable();
}

bool TurntableOutput::startEncoder(const TurntablePlan& plan, const std::string& path, std::string& error,
                                   std::function<void(const std::string&)> log) {
    VideoEncoderSpec spec;
    // A relative name starting with "-" would reach ffmpeg as an option: "./-name.mp4" (ffmpeg is started by argv, no shell)
    spec.output = !path.empty() && path[0] == '-' ? "./" + path : path;
    spec.width = plan.width;
    spec.height = plan.height;
    spec.fps = plan.fps;
    spec.what = plan.options.format == TurntableFormat::Gif ? "turntable GIF" : "turntable video";
    spec.outputArgs = encoderArgs(plan);
    spec.osEncoder = plan.options.format == TurntableFormat::Mp4; // (the system's H.264 first; ffmpeg's flags above otherwise)
    spec.log = log ? log : [](const std::string& m) { std::fprintf(stderr, "%s\n", m.c_str()); };
    encoder_ = std::make_unique<VideoEncoder>();
    if (!encoder_->start(spec, error)) {
        encoder_.reset();
        return false;
    }
    spec.log("Turntable: " + spec.what + " through " + encoder_->backend());
    return true;
}

bool TurntableOutput::write(const uint8_t* rgba) {
    if (!begun_ || failed_) return false;
    if (frames_) {
        Image img;
        img.width = plan_.width;
        img.height = plan_.height;
        img.rgba.assign(rgba, rgba + size_t(plan_.width) * size_t(plan_.height) * 4);
        std::string err;
        const std::string file = framePath(folder_, written_ + 1);
        if (!img.savePng(file, err)) {
            failed_ = true;
            error_ = "A frame couldn't be written to " + file + (err.empty() ? std::string() : ": " + err);
            return false;
        }
        std::error_code ec;
        const auto size = fs::file_size(u8path(file), ec);
        if (!ec) frameBytes_ += size;
        ++written_;
        return true;
    }
    if (!encoder_->write(rgba, size_t(plan_.width) * size_t(plan_.height) * 4)) {
        failed_ = true;
        return false;
    }
    ++written_;
    return true;
}

void TurntableOutput::cancel() {
    if (!begun_) return;
    begun_ = false;
    if (frames_) {
        std::error_code ec;
        for (int i = 1; i <= written_ + 1; ++i) fs::remove(u8path(framePath(folder_, i)), ec);
        fs::remove(u8path(folder_), ec); // (only when empty: a folder with anything else in it stays)
    } else {
        encoder_->cancel();
    }
}

TurntableDone TurntableOutput::finish() {
    TurntableDone d;
    d.frames = frames_;
    d.ffmpegMissing = ffmpegMissing_;
    const std::string shape = std::to_string(plan_.width) + " x " + std::to_string(plan_.height);
    const std::string what = std::to_string(plan_.frames) + " frames, " + std::to_string(int(std::lround(plan_.options.seconds))) + " s, " +
                             std::to_string(plan_.fps) + " fps, " + shape;
    begun_ = false;
    if (frames_) {
        d.path = folder_;
        d.bytes = frameBytes_;
        if (failed_) {
            d.message = error_;
            return d;
        }
        d.ok = true;
        d.command = commandFor(plan_, folder_, path_);
        d.message = ffmpegMissing_
                        ? "ffmpeg isn't installed, so " + std::to_string(written_) + " PNG frames are in " + folder_ +
                              ". Install ffmpeg, then run the command below to make the " +
                              (plan_.options.format == TurntableFormat::Gif ? "GIF" : "video") + "."
                        : "Saved " + std::to_string(written_) + " PNG frames in " + folder_ + " (" + turntableSizeText(frameBytes_) + ", " + what + ")";
        return d;
    }
    std::string failure;
    if (!encoder_->finish(failure)) {
        d.message = failure;
        return d;
    }
    std::error_code ec;
    d.path = path_;
    if (!u8path(path_).has_extension()) d.path += ".mp4"; // (the encoder adds it)
    d.bytes = fs::file_size(u8path(d.path), ec);
    d.ok = true;
    d.message = "Saved " + d.path + " (" + turntableSizeText(d.bytes) + ", " + what + ")";
    if (d.bytes > 20000000)
        d.warning = "That file is big (" + turntableSizeText(d.bytes) + "): most sites and chats stop at about 20 MB. For a smaller one, use a smaller size or a shorter length.";
    return d;
}

} // namespace sf::ai
