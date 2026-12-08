// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// app/BackgroundRestore.h: the iPad restores a sculpt saved on the way to the background without the crash prompt.
#include "TestHarness.h"

#include "app/BackgroundRestore.h"

using namespace sf::background;
using Time = std::filesystem::file_time_type;
using std::chrono::seconds;

TEST(saved_on_the_way_to_the_background_restores_quietly) {
    const Time t = Time::clock::now();
    CHECK(restoresQuietly(true, true, t, t));                 // the marker is written right after the autosave
    CHECK(restoresQuietly(true, true, t, t + seconds(2)));
}

TEST(an_autosave_after_the_marker_still_asks) { // a timer's autosave, then a kill or a crash: newer work than the background save
    const Time t = Time::clock::now();
    CHECK(!restoresQuietly(true, true, t + seconds(60), t));
}

TEST(no_marker_means_a_crash_and_the_prompt) {
    const Time t = Time::clock::now();
    CHECK(!restoresQuietly(true, false, t, t));
}

TEST(nothing_offered_nothing_restored) {
    const Time t = Time::clock::now();
    CHECK(!restoresQuietly(false, true, t, t));
}
