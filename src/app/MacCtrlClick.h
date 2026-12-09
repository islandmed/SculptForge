// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Dear ImGui's macOS behaviours (io.ConfigMacOSXBehaviors, on by default in an Apple build) swap Cmd and Ctrl and also turn
// a physical Ctrl+Left click into a Right click, inside io.AddMouseButtonEvent. Here Ctrl+click is a gesture of its own
// (the mask picker on the shelf tile, Ctrl+drag for the mask rectangle, Ctrl+click on the background), so on a Mac the
// shelf and panels saw a right click with no left one: no picker, and a Ctrl+drag that went on as a view zoom (Fenix,
// 0.16.1). SDL itself sends a left click there (SDL_HINT_MAC_CTRL_CLICK_EMULATE_RIGHT_CLICK is off), and a real right
// button or the trackpad's two-finger click stays a right click. This keeps the Cmd/Ctrl swap (Cmd+C, Cmd+V, Cmd+A in
// text fields) and only drops the click alias for the one call that feeds ImGui a mouse button. Windows and Linux: no
// change (the behaviours are off there). Independent of the App, so it unit tests (tests/test_mac_ctrl_click.cpp).
#pragma once

#include <SDL3/SDL_events.h>
#include <imgui.h>

namespace sf {

// Around ImGui_ImplSDL3_ProcessEvent: a mouse button or pen press or release reaches ImGui as the button SDL says it is.
class MacCtrlClickGuard {
public:
    explicit MacCtrlClickGuard(const SDL_Event& e) : io_(ImGui::GetIO()), was_(io_.ConfigMacOSXBehaviors) {
        if (e.type == SDL_EVENT_MOUSE_BUTTON_DOWN || e.type == SDL_EVENT_MOUSE_BUTTON_UP || e.type == SDL_EVENT_PEN_DOWN ||
            e.type == SDL_EVENT_PEN_UP)
            io_.ConfigMacOSXBehaviors = false;
    }
    ~MacCtrlClickGuard() { io_.ConfigMacOSXBehaviors = was_; }
    MacCtrlClickGuard(const MacCtrlClickGuard&) = delete;
    MacCtrlClickGuard& operator=(const MacCtrlClickGuard&) = delete;

private:
    ImGuiIO& io_;
    bool was_;
};

} // namespace sf
