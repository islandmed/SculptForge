// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The first-load pop-ups: one at a time, in one order, in one place (owner 12-08, the iPad TestFlight build: "the placements of
// the pop ups on first load", "kinda small"). The pure rules; App::firstLoadNote / beginNote (PanelFirstLoad.cpp) apply them.
//
//  * Order: the welcome (it carries the language row), then the notes along the bottom (the language note, the crash note about settings turned back off, the quick tour offer, the
//    tier card, the new look note, the big mesh tip), then the full cards and the small membership cards. A modal card (the
//    membership card, What's New, the launch appeal) or a stroke in hand holds every note back; a note waits a beat after the one
//    before it went away, so a second tap can't land on the next one.
//  * Place: a note sits at the bottom centre of the 3D view inside the safe area (never behind the home indicator, a notch, a
//    shelf or the tray), so the middle of the view stays free.
//  * Size: on a finger layout the width is at least 60 % of the screen's short side (never past the room) and the text is a
//    tenth or more above the UI scale's, so it reads at arm's length; every button is at least 44 px (ui::TouchHit).
#pragma once

#include <algorithm>

namespace sf {

enum class FirstLoadNote { None, Language, TourOffer, TierCard, NewLook, BigMesh, PerfRollback }; // numbers are used by the UI tests: new notes go last

// What is on screen and what is waiting, as the frame sees it.
struct FirstLoadState {
    bool blocked = false;       // the welcome, a modal card, the tour itself, a stroke in hand, a dialog: no note now
    bool pendingLanguage = false;
    bool pendingPerfRollback = false; // the last start crashed: settings turned back off (PerfSafety.h)
    bool pendingTourOffer = false;
    bool pendingTierCard = false;
    bool pendingNewLook = false;
    bool pendingBigMesh = false;
};

// The note whose turn it is (None while something blocks, or nothing waits).
inline FirstLoadNote firstLoadNextNote(const FirstLoadState& s) {
    if (s.blocked) return FirstLoadNote::None;
    if (s.pendingLanguage) return FirstLoadNote::Language;
    if (s.pendingPerfRollback) return FirstLoadNote::PerfRollback;
    if (s.pendingTourOffer) return FirstLoadNote::TourOffer;
    if (s.pendingTierCard) return FirstLoadNote::TierCard;
    if (s.pendingNewLook) return FirstLoadNote::NewLook;
    if (s.pendingBigMesh) return FirstLoadNote::BigMesh;
    return FirstLoadNote::None;
}

// Whether any note is still to come (the full and small membership cards wait for all of them).
inline bool firstLoadNotesPending(const FirstLoadState& s) {
    return s.pendingLanguage || s.pendingPerfRollback || s.pendingTourOffer || s.pendingTierCard || s.pendingNewLook || s.pendingBigMesh;
}

// The seconds a note waits after the one before it went away.
inline constexpr double kFirstLoadBeat = 0.5;

// A note's width in px. Desktop: the painted logical width times the UI scale. A finger layout: the same width, raised to 60 % of the
// screen's short side (a phone held upright: nearly the whole width); never wider than the room less its margins.
inline float firstLoadNoteWidth(bool touch, float desiredLogical, float uiScale, float roomW, float screenShort, float margin) {
    float w = desiredLogical * uiScale;
    if (touch) w = std::max(w, 0.6f * screenShort);
    return std::max(std::min(w, roomW - 2.0f * margin), std::min(roomW, 120.0f));
}

// The text boost of a note on a finger layout: UI scale 1.5 (an iPad) gets about +25 %, 2 and more (a phone's 3 x) little or none, so
// the body is about 24 px either way. A desktop is 1.
inline float firstLoadTextBoost(bool touch, float uiScale) {
    if (!touch) return 1.0f;
    return std::clamp(24.0f / (13.0f * std::max(uiScale, 0.5f)), 1.0f, 1.3f);
}

} // namespace sf
