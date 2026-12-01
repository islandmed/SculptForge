// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Fly navigation (the Fly action; maths in FlyNav.h). One action: pressed it starts the flight, pressed again (or Esc, Enter,
// a click, another window) it ends it; a key held longer than a tap (Hold to fly) ends it on its release. While flying the
// keys W A S D Q E are the flight's (by position on the keyboard, so any layout), the mouse turns the view and the wheel
// sets the speed. Nothing is taken while not flying: the keys keep their own actions.
#include "app/App.h"
#include "app/FlyNav.h"
#include "app/I18n.h"
#include "app/OrbitSpeed.h"

#include <algorithm>
#include <cstdio>
#include <string>

namespace sf {

namespace {

constexpr Uint64 kFlyHoldNs = 350000000ull; // a key held this long is Hold to fly: its release ends the flight

enum FlyKey : unsigned { kForward = 1, kBack = 2, kLeft = 4, kRight = 8, kDown = 16, kUp = 32 };

unsigned flyBit(SDL_Scancode s) {
    switch (s) {
    case SDL_SCANCODE_W: return kForward;
    case SDL_SCANCODE_S: return kBack;
    case SDL_SCANCODE_A: return kLeft;
    case SDL_SCANCODE_D: return kRight;
    case SDL_SCANCODE_Q: return kDown;
    case SDL_SCANCODE_E: return kUp;
    default: return 0;
    }
}

} // namespace

void App::setFly(bool on) {
    if (on == flying_) return;
    if (!on) {
        flying_ = false;
        flyKeys_ = 0;
        SDL_SetWindowRelativeMouseMode(window_, false);
        // The orbit turns about what the view looks at now: the surface in the middle of the view, else where the flight
        // left the target (the same distance ahead of the eye).
        const CanvasRect r = canvasRect();
        if (r.w > 0.0f && r.h > 0.0f && !solverBusy() && previewLod_ < 0) {
            doc_.syncBvh();
            RayHit hit;
            if (pick(r.x + (camera_.shift.x * 0.5f + 0.5f) * r.w, r.y + (0.5f - camera_.shift.y * 0.5f) * r.h, hit))
                camera_.targetDepthOf(glm::vec3(doc_.activePartInfo().transform * glm::vec4(hit.position, 1.0f)));
        }
        orbitStarted_ = false;
        status_ = tr("Fly off: orbiting turns about the middle of the view");
        return;
    }
    if (camera_.ortho) {
        status_ = tr("Fly needs the perspective view: turn Orthographic off first");
        return;
    }
    if (drag_ != Drag::None) return; // (a stroke or a view drag is under way)
    cancelCameraMove();
    flying_ = true;
    flyKeys_ = 0;
    flyStartNs_ = SDL_GetTicksNS();
    SDL_SetWindowRelativeMouseMode(window_, true); // (where the system has no relative mode the motion still turns the view)
    activeUntil_ = std::max(activeUntil_, double(SDL_GetTicksNS()) * 1e-9 + 0.5);
    status_ = tr("Flying: W A S D move, Q / E down and up. Esc lands");
}

// Once a frame (the app's loop and the UI test runner's).
void App::updateFly(float dt) {
    if (!flying_) return;
    if (camera_.ortho) { // (turned on mid-flight: by the Numpad 5 key or a script)
        setFly(false);
        return;
    }
    dt = std::min(dt, 0.1f);
    FlyAxes in;
    in.forward = float(!!(flyKeys_ & kForward)) - float(!!(flyKeys_ & kBack));
    in.right = float(!!(flyKeys_ & kRight)) - float(!!(flyKeys_ & kLeft));
    in.up = float(!!(flyKeys_ & kUp)) - float(!!(flyKeys_ & kDown));
    if (!in.any()) return;
    flyMove(camera_, in, dt, flySpeed_, (SDL_GetModState() & SDL_KMOD_SHIFT) != 0);
    regrabAfterViewMove();
}

bool App::flyKeyEvent(const SDL_KeyboardEvent& k) {
    if (k.down) {
        const Action* a = actions_.actionForKey(k.key, k.mod);
        const bool flyChord = a && a->id == "view.fly"; // (its own press runs the action, in onKey)
        if (!k.repeat) flyChordKey_ = flyChord ? k.key : SDLK_UNKNOWN;
        if (!flying_ || flyChord) return false;
        if (k.key == SDLK_ESCAPE || k.key == SDLK_RETURN) {
            setFly(false);
            return true;
        }
        if (isModifierKey(k.key)) return false;
        if (k.mod & (SDL_KMOD_CTRL | SDL_KMOD_ALT | SDL_KMOD_GUI)) { // a shortcut (Ctrl+S, Ctrl+Z...): it lands the flight and runs
            setFly(false);
            return false;
        }
        if (const unsigned bit = flyBit(k.scancode)) {
            flyKeys_ |= bit;
            return true;
        }
        return false;
    }
    flyKeys_ &= ~flyBit(k.scancode);
    if (flying_ && k.key == flyChordKey_ && SDL_GetTicksNS() - flyStartNs_ >= kFlyHoldNs) setFly(false);
    if (k.key == flyChordKey_) flyChordKey_ = SDLK_UNKNOWN;
    return false;
}

bool App::flyWheel(float steps) {
    if (!flying_) return false;
    flySpeed_ = flySpeedAfterWheel(flySpeed_, steps);
    char line[96];
    std::snprintf(line, sizeof line, tr("Fly speed %.2f view lengths a second"), double(flySpeed_));
    status_ = line;
    return true;
}

} // namespace sf
