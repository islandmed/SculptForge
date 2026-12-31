// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
// Start strokes off the model (#62): which left presses on the background wait to become a stroke.
#include "TestHarness.h"

#include "app/AirStroke.h"
#include "app/PolyPress.h"

using namespace sf;

TEST(air_stroke_starts) {
    CHECK(airStrokeStarts(true, false, false, false));
    CHECK(!airStrokeStarts(false, false, false, false)); // off by default: a drag on the background turns the view
    CHECK(airStrokeStarts(true, false, false, false));   // Alt (subtract) waits for the surface as well, it doesn't pan
    CHECK(airStrokeStarts(false, true, false, false));   // over another Part, or just off the active one: always
    CHECK(!airStrokeStarts(true, false, true, false));   // Ctrl+Shift: the hide / show shapes
    CHECK(!airStrokeStarts(true, true, false, true));    // a LOD preview or a pending Insert
}

TEST(air_stroke_near_press_looks_all_round) {
    int asked = 0;
    const auto beyond = [&](float x, float) { return ++asked, x >= 108.0f; }; // a model that begins at x = 108
    CHECK(nearPress(100.0f, 50.0f, 8.0f, beyond));
    CHECK(asked == 1);
    asked = 0;
    CHECK(!nearPress(99.9f, 50.0f, 8.0f, beyond));
    CHECK(asked == 8);
    CHECK(nearPress(100.0f, 50.0f, 8.0f, [](float x, float y) { return x < 95.0f && y < 45.0f; })); // on a slant too
}

TEST(poly_press_orbits_from_empty_space) {
    CHECK(polyPressOrbits(false, false, false, false, false));  // empty space: the view turns, as in sculpt mode
    CHECK(!polyPressOrbits(true, false, false, false, false));  // on the model: selects
    CHECK(!polyPressOrbits(false, true, false, false, false));  // Shift: add by box
    CHECK(!polyPressOrbits(false, false, true, false, false));  // Ctrl: remove by box
    CHECK(!polyPressOrbits(false, false, false, true, false));  // Box select from empty space
    CHECK(!polyPressOrbits(false, false, false, false, true));  // Lock camera: the camera stays put
}
