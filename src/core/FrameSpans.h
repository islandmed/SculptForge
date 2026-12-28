// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// What a long frame spent its time on, by name: SF_FRAME_SPANS=ms with SF_FRAME_LOG prints, under a slow frame's line, every span of the main
// thread that took at least that long, indented by nesting. Off (the default) a span is one test of a bool.
#pragma once

#include <chrono>
#include <cstdlib>
#include <thread>
#include <vector>

namespace sf::framespans {

struct Entry {
    const char* name;
    int depth;
    double ms;
};
inline const double kLeast = [] {
    const char* v = std::getenv("SF_FRAME_SPANS");
    return v && *v ? std::atof(v) : -1.0;
}();
inline const std::thread::id kMain = std::this_thread::get_id(); // (set before main() runs, on its thread)
inline std::vector<Entry> frame;
inline int depth = 0;
inline bool on() { return kLeast >= 0.0 && std::this_thread::get_id() == kMain; }

// A step's time, from here to the end of its block. `name` is a literal.
class Span {
public:
    explicit Span(const char* name) {
        if (!on()) return;
        at_ = frame.size(), on_ = true;
        frame.push_back({name, depth++, 0.0});
        start_ = std::chrono::steady_clock::now();
    }
    ~Span() { end(); }
    void end() {
        if (!on_) return;
        on_ = false, --depth;
        if (at_ < frame.size()) frame[at_].ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start_).count();
    }
    Span(const Span&) = delete;
    Span& operator=(const Span&) = delete;

private:
    std::chrono::steady_clock::time_point start_;
    size_t at_ = 0;
    bool on_ = false;
};

} // namespace sf::framespans

#define SF_SPAN_JOIN2(a, b) a##b
#define SF_SPAN_JOIN(a, b) SF_SPAN_JOIN2(a, b)
#define SF_SPAN(name) const ::sf::framespans::Span SF_SPAN_JOIN(spanAt, __LINE__)(name)
