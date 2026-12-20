// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The interface looks (app/LookSchemes.h): the scheme table, reading an Omarchy theme's colours, and the SculptForge
// layout's tiled geometry (app/ShellGeometry.h: gaps between every region, dividers in the gaps beside the trays).
#include "TestHarness.h"

#include "app/LookSchemes.h"
#include "app/ShellGeometry.h"

#include <algorithm>
#include <cmath>
#include <set>
#include <string>
#include <vector>

using namespace sf;

namespace {

Json parsed(const std::string& text) {
    Json j;
    std::string err;
    Json::parse(text, j, err);
    return j;
}

bool near(float a, float b) { return std::abs(a - b) < 0.01f; }

bool overlaps(const CanvasRect& a, const CanvasRect& b) {
    return a.w > 0 && a.h > 0 && b.w > 0 && b.h > 0 && a.x < b.x + b.w - 0.01f && b.x < a.x + a.w - 0.01f && a.y < b.y + b.h - 0.01f &&
           b.y < a.y + a.h - 0.01f;
}

} // namespace

TEST(looks_keys_round_trip) {
    for (int i = 0; i < int(looks::LookId::Count); ++i) CHECK(looks::lookFromKey(looks::lookKey(looks::LookId(i))) == looks::LookId(i));
    CHECK(looks::lookFromKey("nonsense") == looks::LookId::Classic);
    CHECK(std::string(looks::lookName(looks::LookId::ForgeTerminal)) == "Forge Terminal");
}

TEST(looks_schemes_complete_and_readable) {
    int count = 0;
    const looks::SchemeInfo* list = looks::schemes(count);
    CHECK(count == 9);
    CHECK(std::string(list[0].key) == "neutral"); // the default comes first (0.10.9)
    std::set<std::string> keys;
    auto lum = [](unsigned c) { return 0.2126f * float((c >> 16) & 0xff) + 0.7152f * float((c >> 8) & 0xff) + 0.0722f * float(c & 0xff); };
    for (int i = 0; i < count; ++i) {
        keys.insert(list[i].key);
        CHECK(looks::findScheme(list[i].key) == &list[i]);
        CHECK(list[i].license && *list[i].license);
        const looks::Palette& p = list[i].palette;
        // Darkest to brightest, and text well above the panels.
        CHECK(lum(p.crust) <= lum(p.mantle) + 0.5f);
        CHECK(lum(p.mantle) <= lum(p.base) + 0.5f);
        CHECK(lum(p.base) < lum(p.surface0));
        CHECK(lum(p.text) - lum(p.base) > 120.0f);
        CHECK(lum(p.accent) - lum(p.base) > 70.0f);
    }
    CHECK(keys.size() == size_t(count));
    CHECK(looks::findScheme("solarized") == nullptr);
}

// Monochrome (a member's ask): brightness only, no hue, and every state still reads by lightness alone.
TEST(looks_monochrome_has_no_hue_and_stays_readable) {
    const looks::SchemeInfo* mono = looks::findScheme("monochrome");
    CHECK(mono != nullptr);
    if (!mono) return;
    CHECK(std::string(mono->name) == "Monochrome");
    const looks::Palette& p = mono->palette;
    auto grey = [](unsigned c) { return ((c >> 16) & 0xff) == ((c >> 8) & 0xff) && ((c >> 8) & 0xff) == (c & 0xff); };
    for (unsigned c : {p.crust, p.mantle, p.base, p.surface0, p.surface1, p.surface2, p.overlay, p.subtext, p.text, p.bright,
                       p.accent, p.accent2, p.green, p.yellow})
        CHECK(grey(c));
    CHECK(!grey(p.red)); // the one colour left: deletes and errors
    // WCAG contrast ratio of two 0xRRGGBB colours.
    auto lin = [](unsigned v) { const float c = float(v & 0xff) / 255.0f; return c <= 0.04045f ? c / 12.92f : std::pow((c + 0.055f) / 1.055f, 2.4f); };
    auto lum = [&](unsigned c) { return 0.2126f * lin(c >> 16) + 0.7152f * lin(c >> 8) + 0.0722f * lin(c); };
    auto ratio = [&](unsigned a, unsigned b) { const float x = lum(a), y = lum(b); return (std::max(x, y) + 0.05f) / (std::min(x, y) + 0.05f); };
    CHECK(ratio(p.text, p.base) >= 7.0f);
    CHECK(ratio(p.subtext, p.base) >= 4.5f);
    CHECK(ratio(p.overlay, p.base) >= 3.0f);           // dim text and rules
    CHECK(ratio(p.accent, p.base) >= 7.0f);             // the current tool, on switches and focus against the panels
    CHECK(ratio(p.crust, p.accent) >= 7.0f);            // dark label on the accent fill (textOnAccent)
    CHECK(ratio(p.accent, p.surface0) >= 7.0f);         // active against an idle button
    CHECK(ratio(p.accent, p.text) >= 1.3f);             // an active label is brighter than plain text
    CHECK(ratio(p.surface2, p.base) >= 1.5f);           // borders and pressed buttons against the panels
    CHECK(ratio(p.surface1, p.base) >= 1.25f);          // hover and selection against the panels
    CHECK(ratio(p.text, p.surface1) >= 4.5f);           // text on a hovered or selected row
}

TEST(looks_parse_hex) {
    unsigned v = 0;
    CHECK(looks::parseHex("#7aa2f7", v) && v == 0x7aa2f7);
    CHECK(looks::parseHex("1A1B26", v) && v == 0x1a1b26);
    CHECK(looks::parseHex("#1a1b26ff", v) && v == 0x1a1b26);
    CHECK(!looks::parseHex("#12345", v));
    CHECK(!looks::parseHex("#zzzzzz", v));
}

// Custom colours: the WCAG ratio, the AA check, and the palette made from three colours.
TEST(looks_contrast_ratio_matches_wcag) {
    CHECK(std::abs(looks::contrastRatio(0x000000, 0xffffff) - 21.0) < 0.001);
    CHECK(std::abs(looks::contrastRatio(0xffffff, 0xffffff) - 1.0) < 0.001);
    CHECK(std::abs(looks::contrastRatio(0xffffff, 0x000000) - 21.0) < 0.001); // either order
    CHECK(std::abs(looks::contrastRatio(0x777777, 0xffffff) - 4.48) < 0.01);  // the textbook #777 on white: just under AA
    CHECK(std::abs(looks::contrastRatio(0x767676, 0xffffff) - 4.54) < 0.01);  // #767676: the lightest grey that passes
}

TEST(looks_custom_contrast_warns_below_aa) {
    looks::CustomColours c; // the defaults are Neutral's: orange on 202020, d7d7d7 text
    CHECK(looks::checkContrast(c).ok());
    c.text = 0x777777; // grey on near-black: 4.0:1 is below 4.5
    looks::ContrastReport r = looks::checkContrast(c);
    CHECK(!r.textOk && r.accentOk && !r.ok());
    c = looks::CustomColours{};
    c.accent = 0x303030; // an accent that vanishes into the panel
    r = looks::checkContrast(c);
    CHECK(r.textOk && !r.accentOk);
    c.accent = 0x7a7a7a; // 3.7:1 on 202020: passes the 3:1 for graphics
    CHECK(looks::checkContrast(c).accentOk);
    // The edge: text exactly at 4.5:1 passes, a step below does not.
    looks::CustomColours edge{0xf0882e, 0xffffff, 0x767676};
    CHECK(looks::checkContrast(edge).textOk);
    edge.text = 0x777777;
    CHECK(!looks::checkContrast(edge).textOk);
}

TEST(looks_custom_palette_follows_the_three_colours) {
    auto lum = [](unsigned c) { return 0.2126f * float((c >> 16) & 0xff) + 0.7152f * float((c >> 8) & 0xff) + 0.0722f * float(c & 0xff); };
    const looks::CustomColours dark{0x4d9de0, 0x1a1b26, 0xc0caf5};
    const looks::Palette p = looks::customPalette(dark);
    CHECK(p.base == 0x1a1b26 && p.text == 0xc0caf5 && p.accent == 0x4d9de0);
    CHECK(!p.light);
    CHECK(lum(p.crust) < lum(p.mantle) && lum(p.mantle) < lum(p.base) && lum(p.base) < lum(p.surface0)); // the same order as the schemes
    CHECK(lum(p.surface0) < lum(p.surface1) && lum(p.surface1) < lum(p.surface2) && lum(p.surface2) < lum(p.overlay));
    CHECK(looks::contrastRatio(p.text, p.base) >= 4.5 && looks::contrastRatio(p.bright, p.base) >= looks::contrastRatio(p.text, p.base));
    // A light panel flips the steps (as for a light Omarchy theme): the shelves and gaps get lighter than the panel,
    // surfaces step towards the dark text.
    const looks::Palette l = looks::customPalette({0x0b5fff, 0xf4f1ea, 0x222222});
    CHECK(l.light);
    CHECK(lum(l.crust) > lum(l.mantle) && lum(l.mantle) > lum(l.base));
    CHECK(lum(l.surface0) < lum(l.base) && lum(l.surface2) < lum(l.surface0));
    // The same input always gives the same palette (it is saved as three colours, not the palette).
    const looks::Palette again = looks::customPalette(dark);
    CHECK(again.crust == p.crust && again.surface1 == p.surface1 && again.subtext == p.subtext && again.bright == p.bright);
    // Neutral's three colours give back Neutral's own surfaces to within a step: the defaults look like the default.
    const looks::Palette n = looks::customPalette(looks::CustomColours{});
    const looks::Palette& ref = looks::findScheme("neutral")->palette;
    CHECK(std::abs(lum(n.mantle) - lum(ref.mantle)) < 4.0f);
    CHECK(std::abs(lum(n.surface0) - lum(ref.surface0)) < 6.0f);
}

TEST(looks_hex_round_trip) {
    CHECK(looks::toHex(0x7aa2f7) == "#7aa2f7");
    CHECK(looks::toHex(0x000a0b) == "#000a0b");
    unsigned v = 0;
    for (unsigned c : {0x000000u, 0xffffffu, 0x123456u, 0xf0882eu}) CHECK(looks::parseHex(looks::toHex(c), v) && v == c);
}

// ui.json's look.custom survives a save and a load, ignores what is not a colour, and keeps the colours while off.
TEST(looks_custom_json_round_trip) {
    bool on = true;
    looks::CustomColours c{0x4d9de0, 0x1a1b26, 0xc0caf5};
    const std::string text = looks::customToJson(on, c).dump();
    CHECK(text.find("#4d9de0") != std::string::npos && text.find("#1a1b26") != std::string::npos);
    bool on2 = false;
    looks::CustomColours c2;
    looks::customFromJson(parsed(text), on2, c2);
    CHECK(on2 && c2.accent == c.accent && c2.panel == c.panel && c2.text == c.text);
    // Off keeps the colours.
    on = false;
    looks::customFromJson(parsed(looks::customToJson(on, c).dump()), on2, c2);
    CHECK(!on2 && c2.accent == 0x4d9de0);
    // Garbage leaves the defaults; one bad colour does not take the others with it.
    looks::CustomColours d;
    bool on3 = false;
    looks::customFromJson(parsed(R"({"enabled":true,"accent":"nope","panel":"#102030","text":5})"), on3, d);
    CHECK(on3 && d.accent == looks::CustomColours{}.accent && d.panel == 0x102030 && d.text == looks::CustomColours{}.text);
    looks::customFromJson(parsed("[1,2]"), on3, d);
    CHECK(on3 && d.panel == 0x102030);
}

TEST(looks_omarchy_colors_toml) {
    // An Omarchy theme's colors.toml (Tokyo Night), as Omarchy writes it.
    const std::string colors = "mode = \"dark\"\n\naccent = \"#7aa2f7\"\nselection = \"#292e42\"\nmuted = \"#414868\"\n\n"
                               "background = \"#1a1b26\"\ndark_background = \"#13141c\"\ndarker_background = \"#0e0e14\"\n"
                               "lighter_background = \"#24283b\"\n\nforeground = \"#a9b1d6\"\ndark_foreground = \"#565f89\"\n"
                               "bright_foreground = \"#c0caf5\"\n\nred = \"#f7768e\"\ngreen = \"#9ece6a\"\nyellow = \"#e0af68\"\n"
                               "magenta = \"#ad8ee6\"\n";
    looks::Palette p;
    CHECK(looks::paletteFromOmarchy(colors, "", p));
    CHECK(p.base == 0x1a1b26);
    CHECK(p.mantle == 0x13141c);
    CHECK(p.crust == 0x0e0e14);
    CHECK(p.surface0 == 0x24283b);
    CHECK(p.surface1 == 0x292e42);
    CHECK(p.accent == 0x7aa2f7);
    CHECK(p.text == 0xa9b1d6);
    CHECK(p.bright == 0xc0caf5);
    CHECK(p.red == 0xf7768e);
    CHECK(!p.light);
}

TEST(looks_omarchy_alacritty_fallback) {
    // An older theme with only alacritty.toml: the rest is derived from its background and foreground.
    const std::string alacritty = "[colors.primary]\nbackground = \"#faf4ed\"\nforeground = \"#575279\"\n\n"
                                  "[colors.normal]\nblack = '#f2e9e1'\nred = \"#b4637a\"\nblue = \"#56949f\"\n";
    looks::Palette p;
    CHECK(looks::paletteFromOmarchy("", alacritty, p));
    CHECK(p.base == 0xfaf4ed);
    CHECK(p.text == 0x575279);
    CHECK(p.accent == 0x56949f);
    CHECK(p.red == 0xb4637a);
    CHECK(p.light); // a light theme: its "darker" backgrounds get lighter, not darker
    looks::Palette none;
    CHECK(!looks::paletteFromOmarchy("accent = \"#ffffff\"\n", "", none));
}

TEST(looks_tiled_geometry_has_gaps) {
    const float gap = 6.0f;
    const ShellGeometry g = computeShell(standardLayout(1), 1600, 960, 1.0f, 0.0f, sculptForgeMetrics(gap));
    // The status bar holds the menus: no palette bar; the tool shelf is one row.
    CHECK(near(g.paletteBar.h, 0));
    CHECK(near(g.title.y, gap));
    CHECK(near(g.title.h, 30)); // the bars and shelves grow by the gap: what is inside keeps its size
    CHECK(near(g.topShelf.h, 36));
    CHECK(near(g.leftShelf.w, 88));
    CHECK(near(g.bottomShelf.h, 78));
    const std::vector<const CanvasRect*> tiles = {&g.title, &g.topShelf, &g.leftShelf, &g.rightShelf, &g.bottomShelf, &g.rightTray, &g.canvas};
    for (size_t i = 0; i < tiles.size(); ++i) {
        const CanvasRect& r = *tiles[i];
        CHECK(r.x >= gap - 0.01f && r.y >= gap - 0.01f && r.x + r.w <= 1600 - gap + 0.01f && r.y + r.h <= 960 - gap + 0.01f);
        for (size_t k = i + 1; k < tiles.size(); ++k) CHECK(!overlaps(r, *tiles[k]));
    }
    // Exactly one gap between neighbours.
    CHECK(near(g.canvas.x - (g.leftShelf.x + g.leftShelf.w), gap));
    CHECK(near(g.rightShelf.x - (g.canvas.x + g.canvas.w), gap));
    CHECK(near(g.canvas.y - (g.topShelf.y + g.topShelf.h), gap));
    CHECK(near(g.bottomShelf.y - (g.canvas.y + g.canvas.h), gap));
    CHECK(near(g.rightTray.x - (g.rightShelf.x + g.rightShelf.w), gap));
    // The right divider is that gap, the full height of the shelves.
    CHECK(near(g.rightDivider.x, g.rightShelf.x + g.rightShelf.w));
    CHECK(near(g.rightDivider.w, gap));
    CHECK(near(g.rightDivider.y, g.topShelf.y));
}

TEST(looks_tiled_geometry_left_handed) {
    UiLayout l = standardLayout(1);
    l.leftHanded = true;
    const ShellGeometry g = computeShell(l, 1600, 960, 1.0f, 0.0f, sculptForgeMetrics(6.0f));
    CHECK(near(g.rightTray.x, 6)); // the tray moved to the left edge
    CHECK(g.canvas.x > g.rightTray.x + g.rightTray.w);
    CHECK(!overlaps(g.canvas, g.rightTray));
    CHECK(near(g.rightDivider.x + g.rightDivider.w, g.rightShelf.x)); // after the mirror, still the gap beside the tray
}

TEST(looks_standard_layouts) {
    const UiLayout zb = standardLayout(0), sf = standardLayout(1);
    CHECK(zb.topShelf == standardLayout().topShelf); // the Classic layout is the old standard one
    CHECK(sf.topShelf != zb.topShelf);
    for (const std::string& id : sf.topShelf) CHECK(id != "row"); // one row
    CHECK(sf.bottomShelf == zb.bottomShelf);
}

TEST(looks_stored_layout_without_shelves) {
    // A SculptForge-layout ui.json that stored no shelves gets the SculptForge layout's shelves, not the classic ones.
    Json j = Json::object();
    j.set("version", 3.0);
    j.set("rightTrayOpen", false);
    std::string err;
    UiLayout sf, zb;
    CHECK(fromJson(j, sf, err, 1));
    CHECK(sf.topShelf == standardLayout(1).topShelf);
    CHECK(!sf.rightTrayOpen);
    CHECK(fromJson(j, zb, err, 0));
    CHECK(zb.topShelf == standardLayout(0).topShelf);
    CHECK(fromJson(j, zb, err)); // the Classic layout's when the layout isn't named
    CHECK(zb.topShelf == standardLayout(0).topShelf);
}
