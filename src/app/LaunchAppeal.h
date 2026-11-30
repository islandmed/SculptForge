// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The launch appeal's look, in one place (Support.h has its rules, links and words; PanelLaunchAppeal.cpp draws it with
// this): the split layout's sizes in logical pixels, the blocks it shows, and the hero picture. Dropping a block is one
// line here. No ImGui, so the tests check it without drawing.
#pragma once

#include <cstddef>

namespace sf {

enum class AppealBlock { Hero, Title, Body, Facts, Buttons, Share, Links };

// The hero: an embedded PNG filling the left column (none: the words take the whole panel). At most
// kAppealHeroMaxBytes, decoded by the app's image decoder (core/Image.h) once.
inline constexpr size_t kAppealHeroMaxBytes = 300 * 1024;
inline bool appealHeroUsable(const unsigned char* bytes, size_t size) {
    static constexpr unsigned char kPng[8] = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n'};
    if (!bytes || size < sizeof kPng || size > kAppealHeroMaxBytes) return false;
    for (size_t i = 0; i < sizeof kPng; ++i)
        if (bytes[i] != kPng[i]) return false;
    return true;
}

struct AppealLayout {
    // The split layout (owner's pick, 11-28): the picture fills a column on the left, the words stack on the right.
    // Logical pixels (x the UI scale, fitted to the window with 20 px margins).
    float width = 1080.0f;
    float height = 640.0f;
    float heroWidth = 476.0f;    // the picture column (its right edge fades into the panel over heroFade px)
    float heroFade = 44.0f;
    float heroCreditSize = 13.0f;   // the artist's credit on a picture (AppealLayout::Hero::caption)
    float heroCreditShade = 90.0f;  // the soft shade under it, from the picture's bottom
    float radius = 18.0f;
    float columnGap = 52.0f;     // picture to words
    float padRight = 48.0f;
    float padTop = 36.0f;
    float padBottom = 30.0f;
    float eyebrowHeight = 22.0f; // the wordmark lockup
    float titleSize = 46.0f;
    float bodySize = 19.0f;      // the sentence
    float chipSize = 16.5f;      // the perks' labels
    float chipIcon = 18.0f;
    float chipRow = 34.0f;
    float buttonSize = 23.0f;    // Become a member (owner: clearly bigger button text)
    float buttonHeight = 64.0f;
    float secondarySize = 18.0f; // Visit the shop, Maybe later
    float secondaryHeight = 48.0f;
    float priceSize = 15.5f;     // under the button
    float captionSize = 15.0f;   // the share line
    float shareButton = 34.0f;   // the round share buttons
    float linkSize = 14.0f;      // I'm already a member, Terms & refunds
    float closeSize = 32.0f;
    float backdrop = 0.80f;      // the app dimmed behind it
    float fadeSeconds = 0.12f;   // opening only: one click closes it at once
    // Top to bottom in the words column (Hero is the picture column; it shows only with a usable picture).
    AppealBlock blocks[8] = {AppealBlock::Hero, AppealBlock::Title, AppealBlock::Body, AppealBlock::Facts,
                             AppealBlock::Buttons, AppealBlock::Share, AppealBlock::Links};
    int blockCount = 7;
    // The pictures, one per launch in turn (Support.h nextAppealHero): the app sets the embedded ones; tests see none.
    struct Hero {
        const unsigned char* bytes = nullptr;
        size_t size = 0;
        float focusX = 0.5f, focusY = 0.45f; // where the subject is (0-1), kept in view when it is cropped to the column
        const char* caption = nullptr;       // an English tr() key drawn on the picture (the artist's credit), or none
    };
    Hero heroes[2];
};

inline const AppealLayout& appealLayout() {
    static const AppealLayout layout;
    return layout;
}

// Whether block `b` shows; the Hero block with picture `hero` (0 or 1) only when that picture is usable.
inline bool appealShows(const AppealLayout& l, AppealBlock b, int hero = 0) {
    for (int i = 0; i < l.blockCount && i < 8; ++i)
        if (l.blocks[i] == b) {
            if (b != AppealBlock::Hero) return true;
            const AppealLayout::Hero& h = l.heroes[hero == 1 ? 1 : 0];
            return appealHeroUsable(h.bytes, h.size);
        }
    return false;
}

} // namespace sf
