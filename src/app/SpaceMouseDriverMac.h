// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The 3Dconnexion driver channel on macOS (17b, build studio): when the
// 3Dconnexion client framework is installed, SculptForge registers with the
// running driver the way Blender does and receives the cap's axes and buttons
// from it, instead of reading the device as a plain joystick that the driver
// keeps to itself (#110). Without the framework nothing starts and the SDL
// joystick reading in SpaceMouse.cpp stays in charge.
#pragma once

#include "core/SpaceMouse.h"

#include <array>
#include <cstdint>

namespace sf {

// The driver's last word on the cap: axes already normalised to -1 .. 1 in
// the device's own order (X Y Z Rx Ry Rz), buttons as a bitmask, and how many
// reports have arrived since registration (0 = registered, nothing yet).
struct SpaceMouseDriverState {
    std::array<float, kSmAxes> axes{};
    uint32_t buttons = 0;
    uint64_t reports = 0;
};

// Load the framework and register as a TakeOver client. False when the
// framework or the driver is absent (the caller keeps the SDL reading).
bool spaceMouseDriverStart();
void spaceMouseDriverStop();
bool spaceMouseDriverActive();
// Copy the last reported state; false when the driver channel is not active.
bool spaceMouseDriverPoll(SpaceMouseDriverState& out);

} // namespace sf
