// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The on-screen keyboard (app/SoftKeyboard.h; owner 12-12, iPad Brush Lab: no paste, panels opening and closing while typing):
// text input starts and stops with a field's focus only, never per caret move; a covered field's window goes up just enough;
// Paste adds the clipboard within the field's size. tests/ui/brush_lab_touch_keyboard.sfui checks the same live.
#include "TestHarness.h"

#include "app/SoftKeyboard.h"

#include <string>

using namespace sf;
using softkb::ImeStep;

TEST(soft_keyboard_starts_and_stops_with_focus_only) {
    CHECK(softkb::imeStep(false, true) == ImeStep::Start);
    CHECK(softkb::imeStep(true, false) == ImeStep::Stop);
    // Typing: the caret moves every letter and ImGui calls again with the field still focused: nothing is restarted.
    CHECK(softkb::imeStep(true, true) == ImeStep::None);
    CHECK(softkb::imeStep(false, false) == ImeStep::None);
}

TEST(soft_keyboard_lifts_a_covered_field_just_clear) {
    CHECK(softkb::liftFor(900.0f, 0.0f, 12.0f, 500.0f, 40.0f) == 0.0f);    // no keyboard
    CHECK(softkb::liftFor(600.0f, 1000.0f, 12.0f, 500.0f, 40.0f) == 0.0f); // above it already
    CHECK(softkb::liftFor(1100.0f, 1000.0f, 12.0f, 500.0f, 40.0f) == 112.0f);
    // Never above the safe top: the window stops there even if the field stays partly covered.
    CHECK(softkb::liftFor(1800.0f, 1000.0f, 12.0f, 500.0f, 40.0f) == 460.0f);
    // Once lifted the field is clear: the next frame lifts nothing (no loop).
    CHECK(softkb::liftFor(1100.0f - 112.0f, 1000.0f, 12.0f, 500.0f - 112.0f, 40.0f) == 0.0f);
}

TEST(soft_keyboard_leaves_a_screen_the_room_above_it) {
    CHECK(softkb::roomAbove(48.0f, 1984.0f, 0.0f, 200.0f) == 1984.0f);    // no keyboard: all of it
    CHECK(softkb::roomAbove(48.0f, 1984.0f, 1032.0f, 200.0f) == 984.0f);  // down to the keyboard's top
    CHECK(softkb::roomAbove(48.0f, 1984.0f, 2060.0f, 200.0f) == 1984.0f); // a bar below the screen's room takes none
    CHECK(softkb::roomAbove(48.0f, 1984.0f, 100.0f, 200.0f) == 200.0f);   // never under `least`
    CHECK(softkb::roomAbove(0.0f, 150.0f, 50.0f, 200.0f) == 150.0f);      // ...nor over what there is
}

TEST(soft_keyboard_paste_adds_within_the_field) {
    CHECK(softkb::withPasted("", "bark of an old oak", 64, false) == "bark of an old oak");
    CHECK(softkb::withPasted("rough", "bark", 64, false) == "rough bark");
    CHECK(softkb::withPasted("a ", "line one\r\nline two\tend", 64, false) == "a line one line two end");
    CHECK(softkb::withPasted("", "one\r\ntwo", 64, true) == "one\ntwo");
    CHECK(softkb::withPasted("", "abcdef", 4, false) == "abc");
    // Cut on a whole character: "é" is two bytes and doesn't fit after "ab" in 4 bytes with the terminator.
    CHECK(softkb::withPasted("ab", "\xC3\xA9", 4, true) == "ab");
    CHECK(softkb::withPasted("x", "", 64, false) == "x");
}
