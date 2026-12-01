// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Screencast keys (Draw > Camera): a small overlay in a corner of the canvas that shows the key combos and the mouse
// and pen buttons as they are pressed, for talks and tutorials. Off by default. Privacy: while a text field has the
// keyboard no key is shown at all (what is typed there never reaches the screen); buttons still are. This file is the
// logic (what a press is called, how long it stays, how it fades), independent of ImGui and the App so it unit tests;
// App::screencastEvent feeds it and App::drawScreencastKeys draws it (ScreencastKeys.cpp).
#pragma once

#include "app/Actions.h"

#include <SDL3/SDL_events.h>
#include <SDL3/SDL_keyboard.h>

#include <algorithm>
#include <string>
#include <utility>
#include <vector>

namespace sf {

// Modifier prefix for a mouse or pen button ("Ctrl+Alt+"), the same spelling as a key chord. The button's own name
// ("Left click", "Pen tip", "Scroll up") is the app's, translated (ScreencastKeys.cpp).
inline std::string screencastModText(SDL_Keymod mods) {
    std::string s;
    if (mods & (SDL_KMOD_CTRL | SDL_KMOD_GUI)) s += "Ctrl+";
    if (mods & SDL_KMOD_ALT) s += "Alt+";
    if (mods & SDL_KMOD_SHIFT) s += "Shift+";
    return s;
}

// A key press as the overlay names it ("Ctrl+Shift+Z"), or "" for a key that shows nothing on its own (a modifier:
// it shows with the key or button it goes with).
inline std::string screencastKeyText(SDL_Keycode key, SDL_Keymod mods) {
    if (key == SDLK_UNKNOWN || isModifierKey(key)) return {};
    return chordText(chordFromEvent(key, mods));
}

// The entries on screen. A press is held (full strength) until it is released, then stays a moment and fades; a
// press of the same thing again (a key's repeat, a wheel turning on) refreshes its entry instead of adding one.
class ScreencastKeys {
public:
    static constexpr double kHoldSeconds = 1.2; // after release, at full strength
    static constexpr double kFadeSeconds = 0.5; // then to nothing
    static constexpr size_t kMaxEntries = 4;

    struct Shown {
        std::string text;
        float alpha = 1.0f;
    };

    // `id` ties a release to its press: a key code or a button's own id (keyId / buttonId / penId below).
    void press(int id, std::string text, double now) {
        if (text.empty()) return;
        ++presses_;
        for (Entry& e : entries_)
            if (e.id == id) {
                e.text = std::move(text);
                e.at = now;
                e.held = true;
                return;
            }
        entries_.push_back({id, std::move(text), now, true});
        if (entries_.size() > kMaxEntries) entries_.erase(entries_.begin());
    }
    // A press with no release (the wheel): stays for the hold time from now.
    void tap(int id, std::string text, double now) {
        press(id, std::move(text), now);
        release(id, now);
    }
    void release(int id, double now) {
        for (Entry& e : entries_)
            if (e.id == id && e.held) {
                e.held = false;
                e.at = now;
            }
    }
    void clear() { entries_.clear(); }

    // What to draw at `now`, oldest first; entries that have faded are dropped.
    std::vector<Shown> shown(double now) {
        std::erase_if(entries_, [&](const Entry& e) { return !e.held && now - e.at >= kHoldSeconds + kFadeSeconds; });
        std::vector<Shown> out;
        for (const Entry& e : entries_) {
            float a = 1.0f;
            if (!e.held) a = float(std::clamp(1.0 - (now - e.at - kHoldSeconds) / kFadeSeconds, 0.0, 1.0));
            out.push_back({e.text, a});
        }
        return out;
    }
    // Seconds until the picture changes by itself (a fade running or about to), or -1 for never (nothing, or only held).
    double nextChange(double now) const {
        double best = -1.0;
        for (const Entry& e : entries_) {
            if (e.held) continue;
            const double t = now - e.at < kHoldSeconds ? e.at + kHoldSeconds - now : 1.0 / 60.0;
            best = best < 0.0 ? t : std::min(best, t);
        }
        return best;
    }
    bool empty() const { return entries_.empty(); }
    int presses() const { return presses_; } // shown presses so far (UI tests: a hidden key does not count)

    // (Key codes are positive; the buttons' ids are negative so they never meet one.)
    static int keyId(SDL_Keycode key) { return int(key); }
    static int buttonId(int button) { return -1000 - button; }
    static int penId(int button) { return -2000 - button; }
    static constexpr int kWheelId = -3000;

private:
    struct Entry {
        int id = 0;
        std::string text;
        double at = 0.0; // pressed, or released once not held
        bool held = true;
    };
    std::vector<Entry> entries_;
    int presses_ = 0;
};

} // namespace sf
