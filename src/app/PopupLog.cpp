// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "app/PopupLog.h"

#include "app/Ui.h"
#include "app/UserData.h"

#include <imgui.h>

#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>

namespace sf::popuplog {
namespace {

struct Sink {
    bool on = false;
    std::FILE* file = nullptr;
    Sink() {
        const std::string dir = userDataDir();
        const std::string path = dir + "popup-log.txt";
        std::error_code ec;
        on = std::getenv("SF_POPUP_LOG") != nullptr || (!dir.empty() && std::filesystem::exists(path, ec));
        if (on && !dir.empty()) {
            file = std::fopen(path.c_str(), "a");
            if (file) SDL_Log("pop-up log: %s", path.c_str());
        }
    }
    ~Sink() {
        if (file) std::fclose(file);
    }
};

Sink& sink() {
    static Sink s;
    return s;
}

// What a key's line may say. The file is one testers are asked to send, so never typed text: no name while a text field has
// the keyboard (as ScreencastKeys.cpp), and otherwise only the modifiers, Esc, Enter and the keys of our own pop-ups.
const char* keyText(SDL_Keycode key) {
    if (ImGui::GetCurrentContext() && (ui::TextFieldFocused() || ImGui::GetIO().WantTextInput)) return "(typing)";
    switch (key) {
    case SDLK_LSHIFT:
    case SDLK_RSHIFT:
    case SDLK_LCTRL:
    case SDLK_RCTRL:
    case SDLK_LALT:
    case SDLK_RALT:
    case SDLK_LGUI:
    case SDLK_RGUI:
    case SDLK_MODE:
    case SDLK_ESCAPE:
    case SDLK_RETURN:
    case SDLK_KP_ENTER:
    case SDLK_SPACE:
    case SDLK_S:
    case SDLK_U:
    case SDLK_I:
    case SDLK_O:
    case SDLK_G:
    case SDLK_B: return SDL_GetKeyName(key);
    default: return "other key";
    }
}

} // namespace

void startAt(const std::string& path) {
    Sink& s = sink();
    if (s.file) std::fclose(s.file);
    s.file = path.empty() ? nullptr : std::fopen(path.c_str(), "w");
    s.on = s.file != nullptr;
}

bool enabled() { return sink().on; }

void note(const char* fmt, ...) {
    Sink& s = sink();
    if (!s.on) return;
    char text[256];
    va_list ap;
    va_start(ap, fmt);
    std::vsnprintf(text, sizeof text, fmt, ap);
    va_end(ap);
    const double t = double(SDL_GetTicksNS()) * 1e-9;
    if (s.file) {
        std::fprintf(s.file, "%9.3f %s\n", t, text);
        std::fflush(s.file);
    }
    SDL_Log("popup %9.3f %s", t, text);
}

void event(const SDL_Event& e) {
    if (!enabled()) return;
    static double lastMotion = 0.0, lastPressure = -1.0;
    const double now = double(SDL_GetTicksNS()) * 1e-9;
    switch (e.type) {
    case SDL_EVENT_PEN_PROXIMITY_IN: note("pen proximity in"); break;
    case SDL_EVENT_PEN_PROXIMITY_OUT: note("pen proximity out"); break;
    case SDL_EVENT_PEN_DOWN: note("pen tip down at %.0f,%.0f state=%x", double(e.ptouch.x), double(e.ptouch.y), unsigned(e.ptouch.pen_state)); break;
    case SDL_EVENT_PEN_UP: note("pen tip up at %.0f,%.0f state=%x", double(e.ptouch.x), double(e.ptouch.y), unsigned(e.ptouch.pen_state)); break;
    case SDL_EVENT_PEN_BUTTON_DOWN: note("pen button %d down", int(e.pbutton.button)); break;
    case SDL_EVENT_PEN_BUTTON_UP: note("pen button %d up", int(e.pbutton.button)); break;
    case SDL_EVENT_PEN_AXIS:
        if (e.paxis.axis == SDL_PEN_AXIS_PRESSURE && (e.paxis.value == 0.0f || std::fabs(double(e.paxis.value) - lastPressure) > 0.1)) {
            lastPressure = double(e.paxis.value);
            note("pen pressure %.2f", double(e.paxis.value));
        }
        break;
    case SDL_EVENT_PEN_MOTION:
        if (now - lastMotion > 0.25) {
            lastMotion = now;
            note("pen motion %.0f,%.0f state=%x", double(e.pmotion.x), double(e.pmotion.y), unsigned(e.pmotion.pen_state));
        }
        break;
    case SDL_EVENT_KEY_DOWN:
        if (!e.key.repeat) note("key down %s", keyText(e.key.key));
        break;
    case SDL_EVENT_KEY_UP: note("key up %s", keyText(e.key.key)); break;
    case SDL_EVENT_WINDOW_FOCUS_GAINED: note("window focus gained"); break;
    case SDL_EVENT_WINDOW_FOCUS_LOST: note("window focus lost"); break;
    case SDL_EVENT_WINDOW_MOUSE_ENTER: note("pointer entered window"); break;
    case SDL_EVENT_WINDOW_MOUSE_LEAVE: note("pointer left window"); break;
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
    case SDL_EVENT_MOUSE_BUTTON_UP:
        note("mouse button %d %s (%s) at %.0f,%.0f", int(e.button.button), e.type == SDL_EVENT_MOUSE_BUTTON_DOWN ? "down" : "up",
             e.button.which == SDL_PEN_MOUSEID ? "from pen" : "device", double(e.button.x), double(e.button.y));
        break;
    default: break;
    }
}

} // namespace sf::popuplog
