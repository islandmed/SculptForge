// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/DriverEnv.h"

#include <cstdlib>

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#elif defined(__linux__) && !defined(__ANDROID__)
#include <sys/stat.h>
#endif

namespace sf::driverenv {

namespace {
std::string g_applied;
}

std::string decide(const Host& host, const char* userValue) {
    if (userValue) return {}; // the user's choice, whatever it is (GALLIUM_THREAD=1: the thread back on)
    return host.wslGpu || host.windowsArm ? "GALLIUM_THREAD=0" : std::string();
}

Host detectHost() {
    Host host;
#if defined(_WIN32)
#if defined(_M_ARM64)
    host.windowsArm = true;
#else
    // An x64 build under emulation on an ARM64 CPU: IsWow64Process2 names the real CPU (GetNativeSystemInfo says x64 there).
    // Windows 10 1709 and later; older ones have no ARM64 emulation of x64 anyway.
    using Fn = BOOL(WINAPI*)(HANDLE, USHORT*, USHORT*);
    if (HMODULE k = GetModuleHandleW(L"kernel32.dll"))
        if (auto f = reinterpret_cast<Fn>(reinterpret_cast<void*>(GetProcAddress(k, "IsWow64Process2")))) {
            USHORT process = 0, native = 0;
            if (f(GetCurrentProcess(), &process, &native)) host.windowsArm = native == 0xAA64; // IMAGE_FILE_MACHINE_ARM64
        }
#endif
#elif defined(__linux__) && !defined(__ANDROID__)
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
    const std::string value = set.substr(set.find('=') + 1);
#if defined(_WIN32)
    _putenv_s("GALLIUM_THREAD", value.c_str()); // (also the process block: the driver DLL loads later and reads that)
#else
    setenv("GALLIUM_THREAD", value.c_str(), 0);
#endif
    g_applied = set + " (for Mesa over D3D12)";
}

const std::string& applied() { return g_applied; }

} // namespace sf::driverenv
