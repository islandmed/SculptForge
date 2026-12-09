// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// What a crash leaves for a person, as plain functions (no window system, no SDL): the last session's log read as a short
// summary (the recovery card's Details, app/PanelRecovery.cpp), and the small pieces of the card's words: how long ago, what
// time, the project name the autosave carries. Nothing here reads or sends anything beyond the strings it is given.
#pragma once

#include <cstdint>
#include <ctime>
#include <string>
#include <string_view>

namespace sf {

namespace crashlog {

// The log's last line when the session ended normally (CrashLog.cpp writes it; its absence marks a crash).
inline constexpr const char* kClosedLine = "SculptForge closed normally.";

// What the last session's log says, in plain terms: the crash note's fields, or, when it ended from outside and left no note
// (Force Quit, the out-of-memory killer, a power cut), what its header and last line say. Empty strings = not known.
struct PreviousSession {
    bool crashed = false;
    bool leftNote = false;
    std::string what;      // "segmentation fault (SIGSEGV)"
    std::string lastThing; // the last command it ran (from a crash note)
    std::string lastLine;  // the log's last line (any message: what a session that left no note was doing)
    std::string version;   // "0.16.3"
    std::string platform;  // "Linux"
    std::string graphics;  // "NVIDIA GeForce RTX 3060, OpenGL 4.6"
    std::string memory;    // "3120 MB in use of 16000 MB"
};

// A log line without its "2026-12-08 21:04:11  " time.
inline std::string_view withoutTime(std::string_view line) {
    if (line.size() > 21 && line[4] == '-' && line[7] == '-' && line[10] == ' ' && line[13] == ':') return line.substr(21);
    return line;
}

inline bool startsWith(std::string_view s, std::string_view prefix) { return s.substr(0, prefix.size()) == prefix; }


inline PreviousSession parsePreviousLog(const std::string& text) {
    PreviousSession r;
    r.crashed = text.find(kClosedLine) == std::string::npos;
    std::string_view rest(text);
    std::string lastLine;
    bool header = true;
    while (!rest.empty()) {
        const size_t nl = rest.find('\n');
        std::string_view line = rest.substr(0, nl);
        rest = nl == std::string_view::npos ? std::string_view() : rest.substr(nl + 1);
        while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.remove_suffix(1);
        if (line.empty()) continue;
        const std::string_view body = withoutTime(line);
        if (startsWith(body, "CRASH: ")) {
            r.leftNote = true;
            const std::string_view note = body.substr(7);
            if (startsWith(note, "SculptForge ")) { // "SculptForge 0.16.3 crashed: what"
                const size_t at = note.find(" crashed: ");
                if (at != std::string_view::npos) r.what = std::string(note.substr(at + 10));
            } else if (startsWith(note, "last thing done: ")) r.lastThing = std::string(note.substr(17));
            else if (startsWith(note, "graphics: ")) r.graphics = std::string(note.substr(10));
            else if (startsWith(note, "memory: ")) r.memory = std::string(note.substr(8));
            continue;
        }
        if (header && startsWith(body, "SculptForge ")) { // "SculptForge 0.16.3 on Linux, 8 CPU threads, 16000 MB RAM, SDL ..."
            header = false;
            const size_t on = body.find(" on ");
            if (on != std::string_view::npos) {
                r.version = std::string(body.substr(12, on - 12));
                const size_t comma = body.find(',', on);
                r.platform = std::string(body.substr(on + 4, comma == std::string_view::npos ? std::string_view::npos : comma - on - 4));
            }
            continue;
        }
        if (r.graphics.empty() && startsWith(body, "OpenGL ")) { // SDL_Log: "OpenGL 4.6 ... on NVIDIA GeForce RTX 3060"
            const size_t on = body.find(" on ");
            if (on != std::string_view::npos)
                r.graphics = std::string(body.substr(on + 4)) + ", " + std::string(body.substr(0, on));
        }
        lastLine = std::string(body);
    }
    r.lastLine = lastLine.substr(0, 200);
    return r;
}

} // namespace crashlog

namespace recovery {

// How long ago, for "Saved 14:32 (12 min ago)": the card words it with tr().
struct Ago {
    enum class Kind { Moment, Minutes, Hours, Days } kind = Kind::Moment;
    int n = 0; // minutes, hours or days
    int m = 0; // Hours: the minutes after them
};
inline Ago agoOf(int64_t seconds) {
    Ago a;
    if (seconds < 60) return a;
    const int64_t minutes = seconds / 60;
    if (minutes < 60) return {Ago::Kind::Minutes, int(minutes), 0};
    if (minutes < 24 * 60) return {Ago::Kind::Hours, int(minutes / 60), int(minutes % 60)};
    return {Ago::Kind::Days, int(minutes / (24 * 60)), 0};
}

// "14:32" for a time today, "2026-12-07 14:32" for another day (local time).
inline std::string clockText(int64_t epoch, int64_t now) {
    auto local = [](int64_t t) {
        const std::time_t tt = std::time_t(t);
        std::tm tm{};
#if defined(_WIN32)
        localtime_s(&tm, &tt);
#else
        localtime_r(&tt, &tm);
#endif
        return tm;
    };
    const std::tm a = local(epoch), b = local(now);
    char buf[32];
    const bool today = a.tm_year == b.tm_year && a.tm_yday == b.tm_yday;
    std::strftime(buf, sizeof buf, today ? "%H:%M" : "%Y-%m-%d %H:%M", &a);
    return buf;
}

// The project's name rides beside its autosave (autosave.sfproj.info: one line, the name), so the card can say what is saved.
inline std::string infoPath(const std::string& autosavePath) { return autosavePath + ".info"; }
inline std::string infoText(const std::string& name) {
    std::string one;
    for (char c : name) one += (c == '\n' || c == '\r') ? ' ' : c;
    return one.substr(0, 120) + "\n";
}
inline std::string infoName(const std::string& text) {
    std::string name = text.substr(0, text.find('\n'));
    while (!name.empty() && (name.back() == '\r' || name.back() == ' ')) name.pop_back();
    return name.substr(0, 120);
}

} // namespace recovery

} // namespace sf
