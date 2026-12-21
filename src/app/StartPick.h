// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The first start's interface choice (PanelStartPick.cpp): "Classic" or the "2027 preview", each with a real capture, one click or tap
// picks, nothing else is blocked. The pure rules: when it is asked, what is highlighted, how the two cards lie in the room.
//
//  * Asked once, on a new install's calm first start (never an existing user, a test that did not ask, a demo or a benchmark).
//  * The 2027 preview is the highlighted default (Suggested; Esc, the close and a long wait keep it, phones too); Classic is one click away. The look
//    behind the card changes when a card is picked, not before, so the 2027 panels never crowd the card.
//  * The answer is kept in ui.json (UiPrefs::startLook: -1 not asked, 0 Classic, 1 2027 preview); Preferences > Interface changes it.
#pragma once

#include <algorithm>

namespace sf {

inline constexpr int kStartLookClassic = 0;
inline constexpr int kStartLookPreview = 1;

// Whether the choice is on screen now: a real new install (or a test that asked), not answered, and nothing else holding the start.
inline bool startPickWanted(bool allowed, int startLook, bool blocked) { return allowed && startLook < 0 && !blocked; }

// THE switch for the 2027 preview's phone layout (Ui2027Phone.cpp). false: a phone gets the preview as it was before that layout and is
// suggested Classic. CMakeLists.txt reads this line to choose the phone tests.
inline constexpr bool kPhoneLayout2027 = true;

// The look the card highlights (Suggested) before any answer: the 2027 preview at every size (on a phone its own layout, which keeps clear
// of the first start's question and hint line).
inline int startPickDefault(bool phoneSized = false) { return phoneSized && !kPhoneLayout2027 ? kStartLookClassic : kStartLookPreview; }

// One card's size and the window's, in px. Two cards side by side at every width (a phone held upright: each about 40 % of the width);
// the capture keeps 16:10; never wider than `maxImg`.
struct StartPickLayout {
    float imgW = 0.0f, imgH = 0.0f; // each capture
    float gap = 0.0f;               // between the two cards
};

// `maxImgH` (px, default no limit; zero or less: no room at all) is the height left for a picture: a short window (a phone on its side) gets smaller pictures, and below
// kStartPickMinImgH no pictures at all (imgH 0: two labelled buttons side by side, the choice still on screen and one tap).
inline constexpr float kStartPickMinImgH = 48.0f;

inline StartPickLayout startPickLayout(float room, float uiScale, float maxImgH = 1.0e9f, float maxImgLogical = 190.0f) {
    StartPickLayout l;
    l.gap = 10.0f * uiScale;
    l.imgW = std::min((std::max(room, 120.0f) - l.gap) * 0.5f, maxImgLogical * uiScale);
    l.imgW = std::min(l.imgW, std::max(maxImgH, 0.0f) / 0.625f);
    l.imgW = std::max(l.imgW, 60.0f);
    l.imgH = l.imgW * 0.625f;
    if (maxImgH < kStartPickMinImgH) { // no room for a picture: buttons
        l.imgW = std::max((std::max(room, 120.0f) - l.gap) * 0.5f, 60.0f);
        l.imgH = 0.0f;
    }
    return l;
}

} // namespace sf
