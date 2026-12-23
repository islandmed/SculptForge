// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "app/PopupLog.h"

#include "app/UserData.h"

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

} // namespace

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
        if (!e.key.repeat) note("key down %s", SDL_GetKeyName(e.key.key));
        break;
    case SDL_EVENT_KEY_UP: note("key up %s", SDL_GetKeyName(e.key.key)); break;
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
