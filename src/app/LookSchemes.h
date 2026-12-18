// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The interface looks (Preferences > Interface > Look) and their colour schemes, as plain data: no ImGui, so the
// scheme table and the Omarchy theme reader can be unit tested. Theme.cpp turns a Palette into the shell's colour
// tokens. The colour values of the open-source schemes are credited in THIRD_PARTY_NOTICES.md.
#pragma once

#include "core/Json.h"

#include <string>
#include <string_view>

namespace sf::looks {

// Ember is the 2027 preview's look (Preferences > Experimental > 2027 preview): graphite glass panels, ember for state, steel blue for
// the machine. It is reached through that switch (and the ui_2027 command), not the Look cards.
enum class LookId { Classic = 0, ForgeTerminal, Phosphor, Blueprint, Ember, Count };

const char* lookKey(LookId look);  // "classic", "forge", "phosphor", "blueprint", "ember" (ui.json, the ui_look command)
const char* lookName(LookId look); // "Classic", "Forge Terminal", ...
LookId lookFromKey(std::string_view key); // Classic when unknown

// A colour scheme as twelve-odd 0xRRGGBB values, darkest to brightest, plus the accents. The names follow
// Catppuccin's roles, which most terminal themes map onto.
struct Palette {
    unsigned crust = 0, mantle = 0, base = 0;          // gaps / wallpaper, bars and shelves, panels
    unsigned surface0 = 0, surface1 = 0, surface2 = 0; // headers and buttons, hover and selection, pressed / borders
    unsigned overlay = 0;                              // dim text, rules
    unsigned subtext = 0, text = 0, bright = 0;        // secondary text, text, emphasised text
    unsigned accent = 0, accent2 = 0;                  // the current tool or mode, a second highlight
    unsigned red = 0, green = 0, yellow = 0;
    bool light = false;
};

struct SchemeInfo {
    const char* key;     // "neutral", "tokyo_night"
    const char* name;    // "Tokyo Night"
    const char* source;  // where the colours come from
    const char* license; // its licence (THIRD_PARTY_NOTICES.md)
    Palette palette;
};

// Forge Terminal's schemes, Neutral first (the default since 0.10.9; Tokyo Night was before).
const SchemeInfo* schemes(int& count);
const SchemeInfo* findScheme(std::string_view key); // nullptr when unknown

// Phosphor's two screens and Blueprint's paper.
Palette phosphorPalette(bool amber);
Palette blueprintPalette();
// Ember Glass (2027 preview): graphite and ember by default, the light variant a plaster studio with a bronze accent.
Palette emberPalette(bool light);

// "#7aa2f7" or "7aa2f7" -> 0x7aa2f7.
bool parseHex(std::string_view text, unsigned& out);
std::string toHex(unsigned rgb); // 0x7aa2f7 -> "#7aa2f7"

// Preferences > Interface > Look > Custom colours: three colours of the person's own, whatever the look.
struct CustomColours {
    unsigned accent = 0xf0882e; // the current tool or mode, grabs, focus
    unsigned panel = 0x202020;  // panel background: the shelves, gaps and surfaces step from it
    unsigned text = 0xd7d7d7;
};
// ui.json's look.custom: {"enabled": bool, "accent": "#rrggbb", "panel": ..., "text": ...}. Read leaves what is
// missing or not a colour as it was; the colours are kept while Custom colours is off.
Json customToJson(bool enabled, const CustomColours& c);
void customFromJson(const Json& j, bool& enabled, CustomColours& c);
// WCAG 2.x contrast ratio of two 0xRRGGBB colours, 1 to 21.
double contrastRatio(unsigned a, unsigned b);
// The whole Palette from the three colours: shelves and gaps step away from the panel, surfaces towards the text, a
// light panel (WCAG luminance above 0.3) gets the light-scheme tints, shelves and gaps lighter than it. Red, green and yellow keep Neutral's.
Palette customPalette(const CustomColours& c);
// WCAG AA: text on the panel 4.5:1, the accent (a graphical object) 3:1.
struct ContrastReport {
    double text = 21.0, accent = 21.0;
    bool textOk = true, accentOk = true;
    bool ok() const { return textOk && accentOk; }
};
ContrastReport checkContrast(const CustomColours& c);

// An Omarchy theme's colours. `colorsToml` is its colors.toml (accent, background, foreground, ... = "#rrggbb");
// `alacrittyToml` its alacritty.toml, used for what colors.toml lacks (older themes have only that). Either may
// be empty. False when neither gives at least a background and a foreground.
bool paletteFromOmarchy(const std::string& colorsToml, const std::string& alacrittyToml, Palette& out);

// The current Omarchy theme folder: ~/.config/omarchy/current/theme or, on newer Omarchy, ~/.local/state/omarchy/
// current/theme; "" when neither exists (or not on Linux). Only ever read.
std::string omarchyThemeDir();
// Reads the current Omarchy theme (never writes anything). `name` gets its name when known.
bool readOmarchyTheme(Palette& out, std::string& name, std::string& error);

} // namespace sf::looks
