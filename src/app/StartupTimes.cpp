#include "app/StartupTimes.h"

#include <chrono>
#include <cstdio>
#include <cstdlib>

namespace sf::startup {

namespace {
using Clock = std::chrono::steady_clock;
Clock::time_point g_began = Clock::now(), g_last = g_began;
double ms(Clock::duration d) { return std::chrono::duration<double, std::milli>(d).count(); }
} // namespace

void begin() {
    g_began = g_last = Clock::now();
    reached("main");
}

void reached(const char* step) {
    if (!std::getenv("SF_STARTUP_TIMES")) return;
    const auto now = Clock::now();
    std::fprintf(stderr, "startup %8.1f ms (+%.1f): %s\n", ms(now - g_began), ms(now - g_last), step);
    std::fflush(stderr);
    g_last = now;
}

} // namespace sf::startup
