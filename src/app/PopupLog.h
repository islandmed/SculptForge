// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <SDL3/SDL.h>

#include <string>

namespace sf::popuplog {

// An opt-in log of what the pen, keys, focus and mouse do while a pop-up is open (the S / U / I / O slider, Quick Menu, stroke
// popup, radial menus), and what closed it. For a pop-up that closes by itself on one tablet and not on another: the log says
// whether a key-up, a focus blip, a pen touch or a click did it. Off unless SF_POPUP_LOG is set or a file named popup-log.txt
// exists in the user data folder; it is written there too (appended, one line per event, seconds since launch).
bool enabled();
// (UI tests) Log to this file from now on, emptied first; an empty path stops the log.
void startAt(const std::string& path);
void note(const char* fmt, ...) SDL_PRINTF_VARARG_FUNC(1);
// One raw SDL event, as it arrives (pen proximity, tip, buttons, pressure, motion; keys; focus; mouse buttons and leaving).
void event(const SDL_Event& e);

} // namespace sf::popuplog
