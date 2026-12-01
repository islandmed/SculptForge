// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Screencast keys (Draw > Camera > Screencast keys): the key combos and the mouse and pen buttons as they are pressed,
// in a small stack at the bottom right of the canvas, each fading a moment after it is let go. Off by default. While
// a text field has the keyboard no key is shown: what is typed there never reaches the screen. The logic is
// ScreencastKeys.h.
#include "app/App.h"
#include "app/I18n.h"
#include "app/ScreencastKeys.h"
#include "app/Theme.h"
#include "app/Ui.h"

#include <algorithm>
#include <string>

namespace sf {

void App::screencastEvent(const SDL_Event& e) {
    if (!uiPrefs_.screencastKeys) {
        if (!screencast_.empty()) screencast_.clear();
        return;
    }
    const double now = ImGui::GetTime();
    const SDL_Keymod mods = SDL_GetModState();
    using SK = ScreencastKeys;
    switch (e.type) {
    case SDL_EVENT_KEY_DOWN:
        // (Not a key's repeat: it is the same press. Not while a field has the keyboard: ui::TextFieldFocused also
        // covers the field that took it in the last frame, whose ImGui flag is a frame behind.)
        if (e.key.repeat || ui::TextFieldFocused() || ImGui::GetIO().WantTextInput) break;
        screencast_.press(SK::keyId(e.key.key), screencastKeyText(e.key.key, e.key.mod), now);
        break;
    case SDL_EVENT_KEY_UP:
        screencast_.release(SK::keyId(e.key.key), now);
        break;
    case SDL_EVENT_MOUSE_BUTTON_DOWN: {
        if (e.button.which == SDL_PEN_MOUSEID || e.button.which == SDL_TOUCH_MOUSEID) break; // (the pen's own events say it)
        const int b = e.button.button;
        const std::string name = b == SDL_BUTTON_LEFT     ? tr("Left click")
                                 : b == SDL_BUTTON_MIDDLE ? tr("Middle click")
                                 : b == SDL_BUTTON_RIGHT  ? tr("Right click")
                                                          : std::string(tr("Mouse button")) + " " + std::to_string(b);
        screencast_.press(SK::buttonId(b), screencastModText(mods) + name, now);
        break;
    }
    case SDL_EVENT_MOUSE_BUTTON_UP:
        if (e.button.which == SDL_PEN_MOUSEID || e.button.which == SDL_TOUCH_MOUSEID) break;
        screencast_.release(SK::buttonId(e.button.button), now);
        break;
    case SDL_EVENT_PEN_DOWN:
        screencast_.press(SK::penId(0), screencastModText(mods) + tr("Pen tip"), now);
        break;
    case SDL_EVENT_PEN_UP:
        screencast_.release(SK::penId(0), now);
        break;
    case SDL_EVENT_PEN_BUTTON_DOWN:
        screencast_.press(SK::penId(e.pbutton.button), screencastModText(mods) + tr("Pen button") + " " + std::to_string(e.pbutton.button), now);
        break;
    case SDL_EVENT_PEN_BUTTON_UP:
        screencast_.release(SK::penId(e.pbutton.button), now);
        break;
    case SDL_EVENT_MOUSE_WHEEL:
        if (e.wheel.y != 0.0f && e.wheel.which != SDL_TOUCH_MOUSEID)
            screencast_.tap(SK::kWheelId, screencastModText(mods) + (e.wheel.y > 0.0f ? tr("Scroll up") : tr("Scroll down")), now);
        break;
    case SDL_EVENT_WINDOW_FOCUS_LOST: // (a key let go in another window never says so)
        screencast_.clear();
        break;
    default:
        break;
    }
}

void App::drawScreencastKeys() {
    if (!uiPrefs_.screencastKeys) return;
    const double now = ImGui::GetTime();
    const auto shown = screencast_.shown(now);
    if (shown.empty()) return;
    if (const double next = screencast_.nextChange(now); next >= 0.0) redrawIn(next);
    const CanvasRect c = wholeCanvasRect();
    const float s = uiScale_;
    ImDrawList* dl = ImGui::GetForegroundDrawList();
    const float size = ImGui::GetFontSize() * 1.25f;
    const float padX = 12.0f * s, padY = 6.0f * s, gap = 6.0f * s;
    float bottom = c.y + c.h - 16.0f * s;
    for (auto it = shown.rbegin(); it != shown.rend(); ++it) { // newest at the bottom
        const ImVec2 ts = ImGui::GetFont()->CalcTextSizeA(size, FLT_MAX, 0.0f, it->text.c_str());
        const ImVec2 max(c.x + c.w - 16.0f * s, bottom);
        const ImVec2 min(max.x - ts.x - 2.0f * padX, max.y - ts.y - 2.0f * padY);
        const auto a = [&](float v) { return ImU32(std::clamp(v * it->alpha, 0.0f, 1.0f) * 255.0f + 0.5f); };
        dl->AddRectFilled(min, max, IM_COL32(24, 24, 28, 0) | (a(0.88f) << IM_COL32_A_SHIFT), theme::rounding(6.0f * s));
        dl->AddRect(min, max, IM_COL32(255, 255, 255, 0) | (a(0.18f) << IM_COL32_A_SHIFT), theme::rounding(6.0f * s), 0, std::max(1.0f, s));
        dl->AddText(ImGui::GetFont(), size, ImVec2(min.x + padX, min.y + padY), IM_COL32(242, 242, 242, 0) | (a(1.0f) << IM_COL32_A_SHIFT),
                    it->text.c_str());
        bottom = min.y - gap;
    }
}

} // namespace sf
