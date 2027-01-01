// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// A SpaceMouse read through Windows Raw Input. SDL's joystick API reads it through DirectInput, which asks for the
// device exclusively and fails or stays silent beside 3Dconnexion's driver (3DxWare), and it numbers the buttons in an
// order of its own. Raw Input is shared: the reports arrive with the driver running or not, and carry the device's own
// button numbers (core/SpaceMouse.h kSpaceMousePro).
//
// What arrives is fed to an SDL virtual joystick with the device's USB ids, so everything behind it (hot-plug, the
// axes, the buttons, Preferences) is the same code as for a device SDL reads itself (SpaceMouse.cpp).
// On other systems every function here does nothing. Main thread only. Read only: nothing is sent to the device.
#pragma once

#include <SDL3/SDL.h>

#include <cstdint>

namespace sf::rawspacemouse {

bool start(); // after SDL's joysticks are up; true when Raw Input is listening
void stop();
SDL_JoystickID joystick(); // the virtual joystick of the SpaceMouse plugged in, 0 for none
uint32_t reports();        // how many reports of the cap or buttons have arrived (for the device report)

// Presses or lets go of a keyboard key for one of the kSmKey... buttons, as the driver does. False when it isn't one
// or the system has no way to. Escape is left to the driver while that runs: twice would cancel two things.
bool key(const char* id, bool down);

} // namespace sf::rawspacemouse
