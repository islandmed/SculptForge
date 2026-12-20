// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The first-load pop-ups' rules (app/FirstLoad.h): the order of the notes, what holds them back, how wide and how big they read.
#include "TestHarness.h"

#include "app/FirstLoad.h"

using namespace sf;

TEST(first_load_notes_come_one_at_a_time_in_order) {
    FirstLoadState s;
    CHECK(firstLoadNextNote(s) == FirstLoadNote::None);
    CHECK(!firstLoadNotesPending(s));
    s.pendingBigMesh = s.pendingNewLook = s.pendingTierCard = s.pendingTourOffer = s.pendingPerfRollback = s.pendingLanguage = true;
    CHECK(firstLoadNotesPending(s));
    CHECK(firstLoadNextNote(s) == FirstLoadNote::Language);
    s.pendingLanguage = false;
    CHECK(firstLoadNextNote(s) == FirstLoadNote::PerfRollback); // a crash note outranks the offers
    s.pendingPerfRollback = false;
    CHECK(firstLoadNextNote(s) == FirstLoadNote::TourOffer);
    s.pendingTourOffer = false;
    CHECK(firstLoadNextNote(s) == FirstLoadNote::TierCard);
    s.pendingTierCard = false;
    CHECK(firstLoadNextNote(s) == FirstLoadNote::NewLook);
    s.pendingNewLook = false;
    CHECK(firstLoadNextNote(s) == FirstLoadNote::BigMesh);
    s.pendingBigMesh = false;
    CHECK(firstLoadNextNote(s) == FirstLoadNote::None);
}

TEST(first_load_a_blocker_holds_every_note_back) {
    FirstLoadState s;
    s.pendingLanguage = s.pendingTierCard = true;
    s.blocked = true; // the welcome, a modal card, a stroke
    CHECK(firstLoadNextNote(s) == FirstLoadNote::None);
    CHECK(firstLoadNotesPending(s)); // (they still wait: the membership cards come after them)
    s.blocked = false;
    CHECK(firstLoadNextNote(s) == FirstLoadNote::Language);
}

TEST(first_load_note_width_on_a_desktop_and_on_fingers) {
    // Desktop: the painted width times the scale, never past the room less its margins.
    CHECK(firstLoadNoteWidth(false, 500.0f, 1.0f, 1000.0f, 800.0f, 12.0f) == 500.0f);
    CHECK(firstLoadNoteWidth(false, 500.0f, 1.0f, 400.0f, 800.0f, 12.0f) == 376.0f);
    // An iPad held upright (1024 wide): at least 60 % of the short side, inside the room.
    CHECK(firstLoadNoteWidth(true, 460.0f, 1.0f, 1000.0f, 1024.0f, 16.0f) >= 0.6f * 1024.0f - 0.5f);
    CHECK(firstLoadNoteWidth(true, 460.0f, 1.0f, 1000.0f, 1024.0f, 16.0f) <= 1000.0f - 32.0f);
    // A phone upright: the room less the margins.
    CHECK(firstLoadNoteWidth(true, 500.0f, 3.0f, 390.0f, 390.0f, 16.0f) == 358.0f);
}

TEST(first_load_text_boost_reads_at_arm_length) {
    CHECK(firstLoadTextBoost(false, 1.5f) == 1.0f);          // a mouse: untouched
    CHECK(firstLoadTextBoost(true, 1.5f) > 1.2f);            // an iPad at 150 %: about a quarter more
    CHECK(firstLoadTextBoost(true, 1.5f) <= 1.3f);
    CHECK(firstLoadTextBoost(true, 3.0f) == 1.0f);           // a phone at 300 %: already big
    CHECK(firstLoadTextBoost(true, 1.0f) == 1.3f);           // never more than 30 %
}
