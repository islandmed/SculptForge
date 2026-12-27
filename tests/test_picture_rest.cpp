// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "TestHarness.h"

#include "app/PictureRest.h"

using namespace sf;

TEST(picture_rest_the_redraw_waits_for_a_frame_of_its_own) {
    PictureRest r; // the frame that finished the stroke
    CHECK(r.stays());
    r.frames = 1, r.owed = true, r.syncMs = 4.0; // the next one makes the levels,
    CHECK(r.stays());
    r.frames = 2, r.owed = false, r.syncMs = 130.0; // that took long, and there may be more
    CHECK(r.stays());
    r.frames = 3, r.syncMs = 26.0;
    CHECK(r.stays());
    r.frames = 4, r.syncMs = 4.5;
    CHECK(!r.stays());
}

TEST(picture_rest_a_turn_an_undo_or_another_part_ends_it_at_once) {
    for (const bool busy : {false, true})
        for (int frames = 0; frames < 5; ++frames) {
            PictureRest r;
            r.busy = busy, r.owed = true, r.syncMs = 130.0, r.frames = frames;
            CHECK(r.stays());
            r.sameView = false;
            CHECK(!r.stays());
            r.sameView = true, r.sameMesh = false;
            CHECK(!r.stays());
        }
}

TEST(picture_rest_never_waits_for_levels_that_do_not_come) {
    PictureRest r;
    r.owed = true, r.syncMs = 100.0, r.frames = PictureRest::kMost;
    CHECK(!r.stays());
    r.busy = true; // (work that is under way and says when it is through)
    CHECK(r.stays());
}

TEST(picture_rest_three_strokes_on_one_picture_are_enough) {
    for (int frames = 0; frames < 3; ++frames) {
        PictureRest r;
        r.owed = true, r.syncMs = 130.0, r.frames = frames;
        r.strokes = 2;
        CHECK(r.stays());
        r.strokes = 3;
        CHECK(!r.stays()); // whatever else this frame has to do,
        r.busy = true;
        CHECK(r.stays()); // but not before the card has the stroke: the scene would show the model without it
    }
}
