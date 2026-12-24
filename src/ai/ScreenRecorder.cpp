// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai/ScreenRecorder.h"

#include "core/Utf8Path.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>

namespace sf::ai {

namespace fs = std::filesystem;

namespace {
constexpr size_t kMaxQueued = 4; // frames waiting for the encoder (a 1080p frame is 8 MB)
}

void recordSize(int width, int height, int maxSide, int& outWidth, int& outHeight) {
    const int side = std::max({width, height, 1});
    const double k = side > maxSide ? double(maxSide) / double(side) : 1.0;
    outWidth = std::max(2, int(std::lround(width * k)) & ~1);
    outHeight = std::max(2, int(std::lround(height * k)) & ~1);
}

void recordFit(const uint8_t* src, int sw, int sh, std::vector<uint8_t>& dst, int dw, int dh) {
    // The video's own size (an odd one that only lost its last row or column to "even" is cropped, not squeezed: text
    // stays sharp): copied row by row. Averaging pixel by pixel here took too long for 60 frames a second.
    if (dw > 0 && dh > 0 && sw >= dw && sh >= dh && sw - dw <= 1 && sh - dh <= 1) {
        dst.resize(size_t(dw) * size_t(dh) * 4);
        for (int y = 0; y < dh; ++y)
            std::memcpy(dst.data() + size_t(y) * size_t(dw) * 4, src + size_t(y) * size_t(sw) * 4, size_t(dw) * 4);
        for (size_t i = 3; i < dst.size(); i += 4) dst[i] = 255;
        return;
    }
    dst.assign(size_t(dw) * size_t(dh) * 4, 0);
    for (size_t i = 3; i < dst.size(); i += 4) dst[i] = 255;
    if (sw <= 0 || sh <= 0) return;
    const double k = std::min(double(dw) / sw, double(dh) / sh);
    const int fw = std::clamp(int(std::lround(sw * k)), 1, dw), fh = std::clamp(int(std::lround(sh * k)), 1, dh);
    const int ox = (dw - fw) / 2, oy = (dh - fh) / 2;
    for (int y = 0; y < fh; ++y) {
        const int y0 = int(int64_t(y) * sh / fh), y1 = std::max(y0 + 1, int(int64_t(y + 1) * sh / fh));
        uint8_t* out = dst.data() + (size_t(oy + y) * size_t(dw) + size_t(ox)) * 4;
        for (int x = 0; x < fw; ++x, out += 4) {
            const int x0 = int(int64_t(x) * sw / fw), x1 = std::max(x0 + 1, int(int64_t(x + 1) * sw / fw));
            unsigned r = 0, g = 0, b = 0;
            for (int v = y0; v < y1; ++v) {
                const uint8_t* p = src + (size_t(v) * size_t(sw) + size_t(x0)) * 4;
                for (int u = x0; u < x1; ++u, p += 4) r += p[0], g += p[1], b += p[2];
            }
            const unsigned n = unsigned((x1 - x0) * (y1 - y0));
            out[0] = uint8_t(r / n), out[1] = uint8_t(g / n), out[2] = uint8_t(b / n);
        }
    }
}

LogoRect recordLogoRect(int width, int height, int logoWidth, int logoHeight, LogoCorner corner) {
    LogoRect r;
    if (width <= 0 || height <= 0 || logoWidth <= 0 || logoHeight <= 0) return r;
    const int shorter = std::min(width, height);
    const double k = double(std::max(8, shorter / 10)) / double(std::max(logoWidth, logoHeight));
    r.w = std::clamp(int(std::lround(logoWidth * k)), 1, width);
    r.h = std::clamp(int(std::lround(logoHeight * k)), 1, height);
    const int m = shorter / 50;
    const bool right = corner == LogoCorner::TopRight || corner == LogoCorner::BottomRight;
    const bool bottom = corner == LogoCorner::BottomLeft || corner == LogoCorner::BottomRight;
    r.x = std::max(0, right ? width - r.w - m : m);
    r.y = std::max(0, bottom ? height - r.h - m : m);
    return r;
}

void recordDrawLogo(std::vector<uint8_t>& rgba, int width, int height, const Image& logo, LogoCorner corner) {
    if (logo.empty()) return;
    const LogoRect r = recordLogoRect(width, height, logo.width, logo.height, corner);
    for (int y = 0; y < r.h && r.y + y < height; ++y) {
        const int ly = std::min(logo.height - 1, int((y + 0.5) * logo.height / r.h));
        for (int x = 0; x < r.w && r.x + x < width; ++x) {
            const int lx = std::min(logo.width - 1, int((x + 0.5) * logo.width / r.w));
            const uint8_t* s = logo.rgba.data() + (size_t(ly) * size_t(logo.width) + size_t(lx)) * 4;
            uint8_t* d = rgba.data() + (size_t(r.y + y) * size_t(width) + size_t(r.x + x)) * 4;
            for (int c = 0; c < 3; ++c) d[c] = uint8_t((s[c] * s[3] + d[c] * (255 - s[3]) + 127) / 255);
        }
    }
}

void recordDrawPointer(std::vector<uint8_t>& rgba, int width, int height, float x, float y, float radius, bool pressed) {
    if (x < 0.0f || y < 0.0f || x >= float(width) || y >= float(height) || radius <= 0.0f) return;
    const float outer = radius + 1.5f;
    for (int py = std::max(0, int(y - outer)); py <= std::min(height - 1, int(y + outer) + 1); ++py)
        for (int px = std::max(0, int(x - outer)); px <= std::min(width - 1, int(x + outer) + 1); ++px) {
            const float d = std::hypot(float(px) + 0.5f - x, float(py) + 0.5f - y);
            uint8_t* p = rgba.data() + (size_t(py) * size_t(width) + size_t(px)) * 4;
            if (d > outer) continue;
            if (d > radius) p[0] = p[1] = p[2] = 20;                      // dark edge: seen on a light background
            else if (d > radius - 2.0f) p[0] = p[1] = p[2] = 245;         // light ring: seen on a dark one
            else if (pressed) p[0] = 240, p[1] = 140, p[2] = 40;          // the button is down
        }
}

std::string recordPath(const std::string& folder, const std::tm& when) {
    char stamp[64];
    std::snprintf(stamp, sizeof stamp, "sculptforge-%04d-%02d-%02d-%02d%02d%02d", when.tm_year + 1900, when.tm_mon + 1,
                  when.tm_mday, when.tm_hour, when.tm_min, when.tm_sec);
    const fs::path dir = pathFromUtf8(folder);
    std::error_code ec;
    fs::path p = dir / (std::string(stamp) + ".mp4");
    for (int n = 2; fs::exists(p, ec); ++n) p = dir / (std::string(stamp) + "-" + std::to_string(n) + ".mp4");
    return pathToUtf8(p);
}

ScreenRecorder::~ScreenRecorder() {
    std::string ignored;
    if (running()) stop(double(slots_) / std::max(1, spec_.fps), ignored);
}

bool ScreenRecorder::start(const VideoEncoderSpec& spec, Image logo, LogoCorner corner, std::string& error) {
    if (running()) {
        error = "A recording is already running";
        return false;
    }
    spec_ = spec;
    logo_ = std::move(logo);
    corner_ = corner;
    jobs_.clear();
    spare_.clear();
    error_.clear();
    slots_ = tailHold_ = 0;
    asked_ = -1;
    held_ = 0;
    workMs_.clear();
    startState_ = 0;
    stopping_ = ok_ = false;
    failed_ = false;
    thread_ = std::thread([this] { work(); }); // (the encoder is started, fed and finished on one thread: Media Foundation)
    std::unique_lock lock(mutex_);
    wake_.wait(lock, [this] { return startState_ != 0; });
    if (startState_ > 0) return true;
    error = error_;
    lock.unlock();
    thread_.join();
    return false;
}

bool ScreenRecorder::wants(double seconds) const {
    if (const long slot = slotAt(seconds); !running() || failed_ || slot < slots_ || slot <= asked_) return false;
    std::lock_guard lock(mutex_);
    return jobs_.size() < kMaxQueued;
}

std::vector<uint8_t> ScreenRecorder::buffer(size_t bytes) {
    std::vector<uint8_t> out;
    {
        std::lock_guard lock(mutex_);
        if (!spare_.empty()) out = std::move(spare_.back()), spare_.pop_back();
    }
    out.resize(bytes);
    return out;
}

void ScreenRecorder::push(RecordFrame frame, double seconds) {
    const long slot = slotAt(seconds);
    if (!running() || slot < slots_) return;
    {
        std::lock_guard lock(mutex_);
        jobs_.push_back({std::move(frame), std::min(slot - slots_, maxHold())});
        if (slots_ > 0) held_ += jobs_.back().hold;
    }
    slots_ = slot + 1;
    wake_.notify_all();
}

bool ScreenRecorder::stop(double seconds, std::string& error) {
    if (!running()) {
        error = error_;
        return false;
    }
    {
        std::lock_guard lock(mutex_);
        tailHold_ = std::clamp(slotAt(seconds) - slots_, 0l, maxHold());
        stopping_ = true;
    }
    wake_.notify_all();
    thread_.join();
    error = error_;
    return ok_;
}

float ScreenRecorder::workMs(double quantile) const {
    if (running() || workMs_.empty()) return 0.0f;
    std::vector<float> ms = workMs_;
    std::sort(ms.begin(), ms.end());
    return ms[std::min(ms.size() - 1, size_t(quantile * double(ms.size())))];
}

void ScreenRecorder::work() {
    VideoEncoder encoder;
    std::string error;
    const bool started = encoder.start(spec_, error);
    {
        std::lock_guard lock(mutex_);
        startState_ = started ? 1 : -1;
        error_ = error;
        if (started && !spec_.output.empty() && !pathFromUtf8(spec_.output).has_extension()) spec_.output += ".mp4";
    }
    wake_.notify_all();
    if (!started) return;
    std::vector<uint8_t> flipped, shown, next; // (kept: a new 8 MB buffer a frame costs milliseconds)
    auto write = [&](long times) {
        for (long i = 0; i < times && !shown.empty() && !failed_; ++i)
            if (!encoder.write(shown.data(), shown.size())) failed_ = true;
    };
    for (;;) {
        Job job;
        {
            std::unique_lock lock(mutex_);
            wake_.wait(lock, [this] { return stopping_ || !jobs_.empty(); });
            if (jobs_.empty()) break;
            job = std::move(jobs_.front());
            jobs_.pop_front();
        }
        const RecordFrame& f = job.frame;
        if (failed_ || f.rgba.size() != size_t(f.width) * size_t(f.height) * 4) continue;
        const auto start = std::chrono::steady_clock::now();
        const size_t row = size_t(f.width) * 4;
        flipped.resize(f.rgba.size());
        for (int y = 0; y < f.height; ++y)
            std::copy_n(f.rgba.data() + size_t(f.height - 1 - y) * row, row, flipped.data() + size_t(y) * row);
        recordFit(flipped.data(), f.width, f.height, next, spec_.width, spec_.height);
        const float k = std::min(float(spec_.width) / float(f.width), float(spec_.height) / float(f.height));
        const float ox = (float(spec_.width) - float(f.width) * k) * 0.5f, oy = (float(spec_.height) - float(f.height) * k) * 0.5f;
        recordDrawLogo(next, spec_.width, spec_.height, logo_, corner_);
        if (f.pointerX >= 0.0f && f.pointerY >= 0.0f && f.pointerX < float(f.width) && f.pointerY < float(f.height))
            recordDrawPointer(next, spec_.width, spec_.height, ox + f.pointerX * k, oy + f.pointerY * k, f.pointerRadius * k, f.pressed);
        write(shown.empty() ? 0 : job.hold);
        const long first = shown.empty() ? job.hold + 1 : 1; // (nothing before the first frame: it covers its own gap)
        shown.swap(next);
        write(first);
        workMs_.push_back(std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - start).count());
        std::lock_guard lock(mutex_);
        spare_.push_back(std::move(job.frame.rgba));
    }
    write(tailHold_);
    ok_ = encoder.finish(error_); // (a failed write is reported here, with its cause)
}

} // namespace sf::ai
