// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// When the main window may be drawn into (the iPad). iPadOS 27 runs apps in windows: the first swipe up minimises the
// window (the card shrinks to the app switcher) without WILL_ENTER_BACKGROUND, and an app that still draws OpenGL frames
// at that moment (the log showed ~60 of them at a 0x0 display) is what the system ends or blacks out. A minimised or
// hidden window, or one with no pixels, gets no frames and no GL calls until it is shown again. No window system in here.
#pragma once

#include <SDL3/SDL_events.h>

namespace sf::visibility {

enum class Change { None, Hidden, Shown };

// What a window event says about drawing. The window's size in pixels is read when the event is handled.
inline Change afterWindowEvent(Uint32 type, int pixelW, int pixelH) {
    const bool pixels = pixelW > 0 && pixelH > 0;
    switch (type) {
    case SDL_EVENT_WINDOW_MINIMIZED:
    case SDL_EVENT_WINDOW_HIDDEN:
        return Change::Hidden;
    case SDL_EVENT_WINDOW_FOCUS_LOST: // (a lost focus alone, a keyboard or a popover, still draws: only with no pixels)
        return pixels ? Change::None : Change::Hidden;
    case SDL_EVENT_WINDOW_RESIZED:
    case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
        return pixels ? Change::Shown : Change::Hidden; // (the caller keeps a minimised window hidden)
    case SDL_EVENT_WINDOW_RESTORED:
    case SDL_EVENT_WINDOW_SHOWN:
    case SDL_EVENT_WINDOW_FOCUS_GAINED:
        return pixels ? Change::Shown : Change::None;
    default:
        return Change::None;
    }
}

} // namespace sf::visibility
