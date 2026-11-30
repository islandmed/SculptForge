// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Driver settings the app sets for itself before any OpenGL context. One so far: Mesa's OpenGL over D3D12 (WSL; Windows
// on ARM laptops, whose OpenGL is Microsoft's compatibility pack: the same Mesa layer, GL_RENDERER "D3D12 (...)") runs
// with Mesa's driver thread off (GALLIUM_THREAD=0). Its threaded buffer path removes the device ("D3D12: Removing
// Device") on the first big orbit frames of a 1M-triangle mesh and then segfaults inside the driver's own draw (Mesa
// 25.2.8, 11-29), and did the same after micro strokes (11-17, render/BufferUpload.h). Mesa reads the variable when it
// makes the context, so it is set first thing in main(). Only where that layer can run (Linux with /dev/dxg, the WSL GPU;
// Windows on an ARM64 CPU, x64 builds under emulation too) and only if the user hasn't set GALLIUM_THREAD: GALLIUM_THREAD=1
// turns the thread back on. Everywhere else nothing is read or set beyond that one check.
#pragma once

#include <string>

namespace sf::driverenv {

// Where the D3D12 layer can be the OpenGL driver.
struct Host {
    bool wslGpu = false;     // Linux with /dev/dxg (WSL 2's GPU)
    bool windowsArm = false; // Windows on an ARM64 CPU
};

// What to set, as "GALLIUM_THREAD=0", or "" for nothing. `userValue`: GALLIUM_THREAD as the user set it (nullptr = unset).
std::string decide(const Host& host, const char* userValue);

// This machine (one stat or one Windows call).
Host detectHost();

// Sets what decide() says for this machine; call before SDL loads the OpenGL driver. Once.
void applyBeforeGl();

// What applyBeforeGl set, for the log and the hardware profile: "GALLIUM_THREAD=0 (for Mesa over D3D12)"; "" if nothing.
const std::string& applied();

} // namespace sf::driverenv
