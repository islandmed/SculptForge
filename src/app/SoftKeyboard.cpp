// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "app/SoftKeyboard.h"

#include <SDL3/SDL.h>
#include <imgui.h>

#include <atomic>
#include <cstdint>

namespace sf::softkb {

namespace {
std::atomic<float> gTestTop{-1.0f}; // < 0: no test value

#ifdef SF_IOS
void setImeData(ImGuiContext*, ImGuiViewport* viewport, ImGuiPlatformImeData* data) {
    SDL_Window* window = SDL_GetWindowFromID(SDL_WindowID(intptr_t(viewport->PlatformHandle)));
    if (!window) return;
    switch (imeStep(SDL_TextInputActive(window), data->WantVisible)) {
    case ImeStep::Start:
        SDL_SetTextInputArea(window, nullptr, 0); // no area: SDL leaves the view where it is
        iosTextFieldNoScribble(window);           // (before the field takes focus: a Pencil tap brings the keyboard too)
        SDL_StartTextInput(window);
        break;
    case ImeStep::Stop:
        SDL_StopTextInput(window);
        break;
    case ImeStep::None:
        break;
    }
}
#endif
} // namespace

void install(ImGuiPlatformIO& platformIo) {
#ifdef SF_IOS
    platformIo.Platform_SetImeDataFn = setImeData;
#else
    (void)platformIo;
#endif
}

float keyboardTop(SDL_Window* window) {
    if (const float t = gTestTop; t >= 0.0f) return t;
#ifdef SF_IOS
    const float points = window ? iosKeyboardTopPoints(window) : 0.0f;
    return points > 0.0f ? points * SDL_GetWindowPixelDensity(window) : 0.0f;
#else
    (void)window;
    return 0.0f;
#endif
}

void setTestKeyboardTop(float px) { gTestTop = px > 0.0f ? px : -1.0f; }

} // namespace sf::softkb
