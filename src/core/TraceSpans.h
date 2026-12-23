#pragma once
// MEASURING ONLY (SF_SPANS=file): every step of a dab with its thread, start, end, the thread's own CPU time and the
// whole process's (process / length = how many cores were busy meanwhile). Linux.
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <mutex>
#include <string>
#ifdef _WIN32 // (no windows.h in a header: the two calls, declared as it does)
struct _FILETIME;
extern "C" {
__declspec(dllimport) void* __stdcall GetCurrentThread(void);
__declspec(dllimport) void* __stdcall GetCurrentProcess(void);
__declspec(dllimport) int __stdcall GetThreadTimes(void*, _FILETIME*, _FILETIME*, _FILETIME*, _FILETIME*);
__declspec(dllimport) int __stdcall GetProcessTimes(void*, _FILETIME*, _FILETIME*, _FILETIME*, _FILETIME*);
}
#else
#include <time.h>
#endif
namespace sf::spans {
inline FILE* file() {
    static FILE* f = [] { const char* p = std::getenv("SF_SPANS"); return p && *p ? std::fopen(p, "w") : nullptr; }();
    return f;
}
inline double now() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
#ifdef _WIN32 // (steps of about 16 ms: enough to tell waiting from working in a frame of 900)
inline double cpu(bool process) {
    unsigned long long t[4] = {}; // (each a FILETIME: 100 ns)
    const auto at = [&](int i) { return reinterpret_cast<_FILETIME*>(&t[i]); };
    process ? GetProcessTimes(GetCurrentProcess(), at(0), at(1), at(2), at(3)) : GetThreadTimes(GetCurrentThread(), at(0), at(1), at(2), at(3));
    return double(t[2] + t[3]) * 1e-7;
}
#else
inline double cpu(bool process) {
    timespec t{};
    clock_gettime(process ? CLOCK_PROCESS_CPUTIME_ID : CLOCK_THREAD_CPUTIME_ID, &t);
    return double(t.tv_sec) + double(t.tv_nsec) * 1e-9;
}
#endif
struct Span { // closed by the end of its block, or by end()
    const char* name; double t0 = 0, c0 = 0, p0 = 0, value = 0;
    explicit Span(const char* n, double v = 0) : name(file() ? n : nullptr), value(v) {
        if (name) t0 = now(), c0 = cpu(false), p0 = cpu(true);
    }
    void end() {
        if (!name) return;
        const double t1 = now();
        std::fprintf(file(), "%s %.6f %.6f %.3f %.3f %.3f\n", name, t0, t1, (cpu(false) - c0) * 1e3,
                     (cpu(true) - p0) * 1e3, value);
        if (std::string(name) == "E.finish") std::fflush(file()); // (the stroke is done: on disk whatever way the program ends)
        name = nullptr;
    }
    void next(const char* n) { end(); *this = Span(n); }
    ~Span() { end(); }
    Span(const Span&) = delete;
    Span& operator=(const Span&) = delete;
    Span& operator=(Span&& o) { name = o.name, t0 = o.t0, c0 = o.c0, p0 = o.p0, value = o.value; o.name = nullptr; return *this; }
};
inline void point(const char* n, double at, double value) { if (file()) std::fprintf(file(), "%s %.6f %.6f 0 0 %.6f\n", n, at, at, value); }
} // namespace sf::spans
