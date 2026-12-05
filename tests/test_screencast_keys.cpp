// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Screencast keys (Draw > Camera): what a press is called, that a modifier alone shows nothing, how entries are held,
// faded and dropped. (That a text field hides its keys is the UI test screencast_keys.sfui: it needs the live app.)
#include "TestHarness.h"

#ifdef SF_TEST_ACTIONS
#include "app/ScreencastKeys.h"

using namespace sf;
using SK = ScreencastKeys;

TEST(screencast_key_text_names_combos) {
    CHECK(screencastKeyText(SDLK_Z, SDL_KMOD_LCTRL | SDL_KMOD_LSHIFT) == "Ctrl+Shift+Z");
    CHECK(screencastKeyText(SDLK_B, SDL_KMOD_NONE) == "B");
    CHECK(screencastKeyText(SDLK_F5, SDL_KMOD_LALT) == "Alt+F5");
    CHECK(screencastKeyText(SDLK_ESCAPE, SDL_KMOD_NONE) == "Esc");
    CHECK(screencastModText(SDL_KMOD_RCTRL | SDL_KMOD_LALT) == "Ctrl+Alt+");
    CHECK(screencastModText(SDL_KMOD_NONE).empty());
}

TEST(screencast_modifier_alone_shows_nothing) {
    CHECK(screencastKeyText(SDLK_LCTRL, SDL_KMOD_LCTRL).empty());
    CHECK(screencastKeyText(SDLK_LSHIFT, SDL_KMOD_LSHIFT).empty());
    CHECK(screencastKeyText(SDLK_UNKNOWN, SDL_KMOD_NONE).empty());
    SK sc;
    sc.press(SK::keyId(SDLK_LCTRL), screencastKeyText(SDLK_LCTRL, SDL_KMOD_LCTRL), 0.0);
    CHECK(sc.empty() && sc.presses() == 0); // (and a modifier alone is not a press)
}

TEST(screencast_entry_is_held_then_fades_then_goes) {
    SK sc;
    sc.press(SK::keyId(SDLK_B), "B", 10.0);
    auto s = sc.shown(100.0); // held for as long as the key is down
    CHECK(s.size() == 1 && s[0].text == "B" && s[0].alpha == 1.0f);
    CHECK(sc.nextChange(100.0) < 0.0);
    sc.release(SK::keyId(SDLK_B), 100.0);
    CHECK(sc.shown(100.0 + SK::kHoldSeconds - 0.01)[0].alpha == 1.0f);
    const float mid = sc.shown(100.0 + SK::kHoldSeconds + SK::kFadeSeconds * 0.5)[0].alpha;
    CHECK(mid > 0.4f && mid < 0.6f);
    CHECK(sc.nextChange(100.0 + SK::kHoldSeconds + 0.1) > 0.0);
    CHECK(sc.shown(100.0 + SK::kHoldSeconds + SK::kFadeSeconds + 0.01).empty());
    CHECK(sc.empty());
}

TEST(screencast_same_press_refreshes_instead_of_stacking) {
    SK sc;
    sc.press(SK::keyId(SDLK_Z), "Ctrl+Z", 0.0);
    sc.release(SK::keyId(SDLK_Z), 0.1);
    sc.press(SK::keyId(SDLK_Z), "Ctrl+Z", 1.0);
    CHECK(sc.shown(1.0).size() == 1);
    sc.tap(SK::kWheelId, "Scroll up", 1.0);
    sc.tap(SK::kWheelId, "Scroll up", 1.1);
    CHECK(sc.shown(1.1).size() == 2);
    CHECK(sc.shown(1.1)[1].alpha == 1.0f);
}

TEST(screencast_keeps_the_newest_few) {
    SK sc;
    for (int i = 0; i < 7; ++i) sc.press(SK::buttonId(i), "k" + std::to_string(i), double(i));
    const auto s = sc.shown(7.0);
    CHECK(s.size() == SK::kMaxEntries);
    CHECK(s.back().text == "k6" && s.front().text == "k3"); // oldest first, the oldest dropped
    sc.clear();
    CHECK(sc.empty());
}

TEST(screencast_ids_of_keys_buttons_and_pens_do_not_meet) {
    CHECK(SK::keyId(SDLK_F5) != SK::buttonId(1));
    CHECK(SK::buttonId(1) != SK::penId(1));
    CHECK(SK::penId(0) != SK::kWheelId);
}
#endif
