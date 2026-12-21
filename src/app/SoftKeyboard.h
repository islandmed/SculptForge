// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The on-screen keyboard (iPad; owner 12-12 TestFlight: "in brush lab I can't paste a prompt, also the screen starts
// glitching, panels just open and close on themselves").
// - SDL_StartTextInput on iPadOS rebuilds SDL's hidden text field each call (the keyboard hides and shows), and ImGui's SDL
//   backend calls it whenever the caret moves, so every letter did. With a text area set, SDL also slid the whole view up
//   to clear the keyboard (our pixels read as points), which changed the safe area, so the shell laid itself out again and
//   panels flipped. Here text input starts and stops only when a field takes or gives up the keyboard, the view never moves,
//   and a floating window whose field the keyboard covers is lifted above it instead (App::liftFieldOverKeyboard).
// - SDL's text field refuses the system's Paste (its canPerformAction), so prompt fields get their own Paste button on
//   finger layouts (ui::PasteButton).
// - An Apple Pencil tap brought no keyboard: iPadOS waits for handwriting (Scribble), which SDL's hidden field can't take.
//   Scribble is turned off on that field (IosKeyboard.mm), so the keyboard comes up as for a finger.
#pragma once

#include <algorithm>
#include <cstddef>
#include <string>

struct SDL_Window;
struct ImGuiPlatformIO;

namespace sf::softkb {

enum class ImeStep { None, Start, Stop };

// What the platform's text input does when ImGui's wish changes: only a change of focus starts or stops it, never a caret move.
inline ImeStep imeStep(bool active, bool wantVisible) {
    if (wantVisible == active) return ImeStep::None;
    return wantVisible ? ImeStep::Start : ImeStep::Stop;
}

// How far up (px, >= 0) a floating window goes so the field whose bottom is at `fieldBottom` sits `margin` above a keyboard
// whose top is at `keyboardTop` (0: no keyboard), its top staying at `minTop` or below.
inline float liftFor(float fieldBottom, float keyboardTop, float margin, float windowTop, float minTop) {
    if (keyboardTop <= 0.0f) return 0.0f;
    const float over = fieldBottom + margin - keyboardTop;
    if (over <= 0.0f) return 0.0f;
    return std::max(0.0f, std::min(over, windowTop - minTop));
}

// The height a screen holding a focused field may take from `top` down so all of it stays clear of a keyboard whose top is
// at `keyboardTop` (0: none): at most `height`, and never under `least` (or `height`, when that is less).
inline float roomAbove(float top, float height, float keyboardTop, float least) {
    if (keyboardTop <= 0.0f) return height;
    return std::max(std::min(keyboardTop - top, height), std::min(least, height));
}

// `text` with `clip` added at its end, kept under `capacity` bytes (with the terminator) and cut on a whole UTF-8 character;
// on a one-line field line breaks and tabs become spaces.
inline std::string withPasted(const std::string& text, const std::string& clip, size_t capacity, bool multiline) {
    std::string add;
    add.reserve(clip.size());
    for (size_t i = 0; i < clip.size(); ++i) {
        char c = clip[i];
        if (c == '\r') {
            if (i + 1 < clip.size() && clip[i + 1] == '\n') continue; // (\r\n: one break)
            c = '\n';
        }
        if (!multiline && (c == '\n' || c == '\t')) c = ' ';
        add += c;
    }
    std::string out = text;
    if (!multiline && !out.empty() && out.back() != ' ' && !add.empty() && add.front() != ' ') out += ' ';
    out += add;
    if (capacity == 0) return {};
    if (out.size() > capacity - 1) {
        size_t cut = capacity - 1;
        while (cut > 0 && (static_cast<unsigned char>(out[cut]) & 0xC0) == 0x80) --cut; // (not inside a character)
        out.resize(cut);
    }
    return out;
}

// iPadOS: ImGui's IME hook is ours (imeStep; no text area, so SDL never slides the view). Elsewhere ImGui's backend keeps it.
void install(ImGuiPlatformIO& platformIo);
// The keyboard's top in ImGui's coordinates (iPadOS: points; Android: pixels), 0 when none covers the window (iPadOS and Android 11+ report it; UI tests set it).
float keyboardTop(SDL_Window* window);
void setTestKeyboardTop(float px); // (UI tests: soft_keyboard; 0 = none)

#ifdef SF_IOS
float iosKeyboardTopPoints(SDL_Window* window); // IosKeyboard.mm
void iosTextFieldNoScribble(SDL_Window* window); // IosKeyboard.mm
#endif

} // namespace sf::softkb
