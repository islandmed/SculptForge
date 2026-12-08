// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The first-run cards (membership, What's New, the launch appeal) are painted for 920 px and wider; a phone's window (390 x 844,
// 360 x 780, 844 x 390) can't hold them, and their buttons ended up off screen. On such a window they become a sheet: one column of
// wrapped words that scrolls with a finger, the X at the top right and the buttons pinned along the bottom, all inside the
// window and finger sized. App::phoneCards() says when; App::drawPhoneSheet (PanelPhoneSheet.cpp) draws it.
#pragma once

#include <functional>
#include <string>
#include <vector>

namespace sf {

struct PhoneSheet {
    const char* popup = "##phone_sheet"; // the ImGui modal's id (the card's own, so ImGui's pop-up bookkeeping is unchanged)
    std::string eyebrow;                 // a small line in the accent above the title
    std::string title;
    std::function<void()> body;          // ImGui widgets for the scrolling part (wrap text: TextWrapped)
    struct Button {
        std::string label; // with its ImGui id (the "##" part)
        bool primary = false;
    };
    std::vector<Button> buttons; // pinned at the bottom: in a row when they fit, else stacked
};

inline constexpr int kPhoneSheetNone = -1;
inline constexpr int kPhoneSheetClose = -2; // the X, or Esc

} // namespace sf
