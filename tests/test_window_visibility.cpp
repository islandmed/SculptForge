// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// app/WindowVisibility.h: when the iPad's window gets no frames (minimised, hidden, no pixels) and when it draws again.
#include "TestHarness.h"

#include "app/WindowVisibility.h"

using namespace sf::visibility;

TEST(minimised_or_hidden_window_stops_drawing) {
    CHECK(afterWindowEvent(SDL_EVENT_WINDOW_MINIMIZED, 2732, 2048) == Change::Hidden);
    CHECK(afterWindowEvent(SDL_EVENT_WINDOW_HIDDEN, 2732, 2048) == Change::Hidden);
}

TEST(a_window_with_no_pixels_stops_drawing_on_focus_loss_or_resize) {
    CHECK(afterWindowEvent(SDL_EVENT_WINDOW_FOCUS_LOST, 0, 0) == Change::Hidden); // the log: 0x20f at a 0x0 display
    CHECK(afterWindowEvent(SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED, 0, 2048) == Change::Hidden);
    CHECK(afterWindowEvent(SDL_EVENT_WINDOW_RESIZED, 0, 0) == Change::Hidden);
}

TEST(focus_lost_alone_keeps_drawing) { // a keyboard, a popover, Stage Manager's other window
    CHECK(afterWindowEvent(SDL_EVENT_WINDOW_FOCUS_LOST, 2732, 2048) == Change::None);
}

TEST(restored_shown_or_focused_with_pixels_draws_again) {
    CHECK(afterWindowEvent(SDL_EVENT_WINDOW_RESTORED, 2732, 2048) == Change::Shown);
    CHECK(afterWindowEvent(SDL_EVENT_WINDOW_SHOWN, 2732, 2048) == Change::Shown);
    CHECK(afterWindowEvent(SDL_EVENT_WINDOW_FOCUS_GAINED, 2732, 2048) == Change::Shown);
    CHECK(afterWindowEvent(SDL_EVENT_WINDOW_RESIZED, 2048, 2732) == Change::Shown); // a turned window, or pixels again
    CHECK(afterWindowEvent(SDL_EVENT_WINDOW_RESTORED, 0, 0) == Change::None); // no pixels yet: the resize that follows decides
}

TEST(other_events_change_nothing) {
    CHECK(afterWindowEvent(SDL_EVENT_WINDOW_MOUSE_ENTER, 2732, 2048) == Change::None);
    CHECK(afterWindowEvent(SDL_EVENT_KEY_DOWN, 2732, 2048) == Change::None);
}
