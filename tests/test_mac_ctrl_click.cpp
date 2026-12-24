// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Fenix (0.16.1, macOS): Ctrl+click on the shelf's mask tile opened no picker and Ctrl+drag zoomed. Dear ImGui's macOS
// behaviours alias a physical Ctrl+Left click into a Right click; src/app/MacCtrlClick.h keeps it a left click. The
// behaviours are a runtime flag, so this runs on every OS. Only built with the app (the imgui library).
#include "TestHarness.h"

#ifdef SF_TEST_IMGUI

#include "HooksOff.h"
#include "app/MacCtrlClick.h"

namespace {

SDL_Event buttonEvent(Uint32 type) {
    SDL_Event e{};
    e.type = type;
    e.button.button = SDL_BUTTON_LEFT;
    return e;
}

// A physical Ctrl (ImGui's Super on the Mac swap), then a left press: what the backend would feed it.
void pressWithCtrl(bool guarded, bool macBehaviours) {
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigMacOSXBehaviors = macBehaviours;
    io.AddKeyEvent(ImGuiMod_Ctrl, true); // (SDL's Ctrl; the Mac swap turns it into ImGui's Super)
    SDL_Event e = buttonEvent(SDL_EVENT_MOUSE_BUTTON_DOWN);
    if (guarded) {
        const sf::MacCtrlClickGuard g(e);
        io.AddMouseButtonEvent(0, true);
    } else {
        io.AddMouseButtonEvent(0, true);
    }
    ImGui::NewFrame();
    ImGui::EndFrame();
}

} // namespace

// The premise: unguarded, the Mac behaviours turn Ctrl+Left into Right (so the guard is what keeps the picker working).
TEST(mac_ctrl_left_click_is_aliased_to_right_by_imgui_without_the_guard) {
    sf::test::HooksOffContext context;
    pressWithCtrl(false, true);
    CHECK(!ImGui::GetIO().MouseDown[0]);
    CHECK(ImGui::GetIO().MouseDown[1]);
}

// With the guard: still the left button, with Ctrl held, and no right button (picker, rectangle, Ctrl+click on the background).
TEST(mac_ctrl_left_click_stays_a_left_click_with_the_guard) {
    sf::test::HooksOffContext context;
    pressWithCtrl(true, true);
    const ImGuiIO& io = ImGui::GetIO();
    CHECK(io.MouseDown[0]);
    CHECK(!io.MouseDown[1]);
    CHECK(io.ConfigMacOSXBehaviors); // restored: the Cmd/Ctrl swap for text editing stays
}

// Cmd (ImGui's Ctrl after the swap) and a real right button are untouched; other events do not drop the Mac behaviours.
TEST(mac_guard_leaves_cmd_click_and_the_real_right_button_alone) {
    sf::test::HooksOffContext context;
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigMacOSXBehaviors = true;
    io.AddKeyEvent(ImGuiMod_Super, true); // Cmd
    SDL_Event down = buttonEvent(SDL_EVENT_MOUSE_BUTTON_DOWN);
    {
        const sf::MacCtrlClickGuard g(down);
        io.AddMouseButtonEvent(0, true);
        io.AddMouseButtonEvent(1, true); // two-finger click / right button
    }
    ImGui::NewFrame();
    ImGui::EndFrame();
    CHECK(io.MouseDown[0]);
    CHECK(io.MouseDown[1]);
    CHECK(io.KeyCtrl); // Cmd is Ctrl for the app's own shortcuts
    SDL_Event key{};
    key.type = SDL_EVENT_KEY_DOWN;
    {
        const sf::MacCtrlClickGuard g(key);
        CHECK(io.ConfigMacOSXBehaviors); // a key event keeps the swap
    }
}

#endif
