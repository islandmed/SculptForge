// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/DriverEnv.h"

#include <cstdlib>

#if defined(__linux__) && !defined(__ANDROID__)
#include <sys/stat.h>
#endif

namespace sf::driverenv {

namespace {
std::string g_applied;
}

std::string decide(const Host& host, const char* userValue) {
    if (userValue) return {}; // the user's choice, whatever it is (GALLIUM_THREAD=1: the thread back on)
    return host.wslGpu ? "GALLIUM_THREAD=0" : std::string();
}

Host detectHost() {
    Host host;
#if defined(__linux__) && !defined(__ANDROID__)
    struct stat st{};
    host.wslGpu = stat("/dev/dxg", &st) == 0; // the device Mesa's D3D12 driver opens on WSL 2
#endif
    return host;
}

void applyBeforeGl() {
    static bool done = false;
    if (done) return;
    done = true;
    const std::string set = decide(detectHost(), std::getenv("GALLIUM_THREAD"));
    if (set.empty()) return;
#if !defined(_WIN32) // (only WSL so far: detectHost)
    setenv("GALLIUM_THREAD", set.substr(set.find('=') + 1).c_str(), 0);
#endif
    g_applied = set + " (for Mesa over D3D12)";
}

const std::string& applied() { return g_applied; }

} // namespace sf::driverenv
