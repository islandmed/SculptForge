// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai/MfLoad.h"

#include <atomic>

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

namespace sf::ai {

namespace {
std::atomic<bool> g_missingForTest{false};
}

bool mediaFoundationPresent() {
    if (g_missingForTest) return false;
#if defined(_WIN32)
    static const bool loaded = [] { // (the delay loader then finds these modules already loaded)
        const HMODULE plat = LoadLibraryExW(L"mfplat.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
        const HMODULE readwrite = LoadLibraryExW(L"mfreadwrite.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
        return plat != nullptr && readwrite != nullptr;
    }();
    return loaded;
#else
    return false;
#endif
}

void setMediaFoundationMissingForTest(bool missing) { g_missingForTest = missing; }

} // namespace sf::ai
