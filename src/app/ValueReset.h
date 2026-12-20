// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Right-click any slider or drag box: Reset to default (a member request, both layouts). The patched ImGui (cmake/Dependencies.cmake) calls
// g_SfValueItem from every slider and drag box just before it reads its value; that is where the menu opens, draws and writes the default.
//
// A control's default is, in this order:
//   1. what the code said just before the control (DefaultNext): for a slider on a copy of a value (a percent shown for a 0-1 setting);
//   2. the value the same member had when the app started: App::init hands over the bytes of the freshly built App (CapturePristine), whose
//      in-class initialisers are the factory settings, so a slider on any App member (uiPrefs_ and the panels' own state included) knows its
//      default without a table that could go stale.
// A control with neither has no menu (a slider on a Part's own setting has no one default).
#pragma once

#include <imgui.h>

#include <cstddef>

namespace sf::ui {

// The patched ImGui's hook; null until installed (a test with no UI: sliders then do nothing extra).
void InstallValueReset(void (*wake)() = nullptr); // (wake: gets the main loop to draw a frame, for a reset chosen in a host's menu)
void UninstallValueReset();

// The bytes of an object whose members hold their in-class initial values (App, at the start of init): a pointer inside it has the value
// at the same offset as its default. Replaces an earlier capture of the same object.
void CapturePristine(const void* base, size_t size);

// The SliderInside called next has `def` as its default: it edits a copy of what it shows (a percent for a 0-1 setting).
void DefaultNext(double def);
// The same, from a member of the App that the slider shows times `scale` (a 0-1 setting shown as a percent): its in-class initial value,
// or no default when `member` is not inside the App.
void DefaultNextOf(const float& member, float scale = 1.0f);

// SliderInside (Ui.cpp) binds the DefaultNext given just before it to the value it edits, for the length of its call: another slider that
// reuses the stack slot of a local never takes it, and one that is skipped (a closed section) leaves nothing behind.
void BeginSliderDefault(const void* shown);
void EndSliderDefault();

// The right-click menu of the slider that edits the value at `shown` also offers a check item `label` (a string literal, translated here)
// for `*flag`: the Size slider's "Show brush size in mm". Call it each frame before the slider, as for DefaultNext.
void MenuToggleFor(const void* shown, const char* label, bool* flag);
// The same item in a host's own menu (a shelf slot), for the control with ImGui item id `item`: true when it was toggled.
bool MenuToggleItem(const char* label, bool* flag);

// The default of the control that edits the value at `p` of ImGui data type `dataType` (ImGuiDataType_Float, _S32, _U32, _Double), or false
// when it has none, or one outside its range [lo, hi] (null: unbounded). What the right-click menu uses; public for the tests.
bool DefaultFor(const void* p, int dataType, const void* lo, const void* hi, double& out);

// A control on a shelf or in My Panel already has a right-click menu there (Remove from shelf): the hook opens none of its own while a
// HostedMenus is alive (drawShelfItem, drawPinnedControl), and the host's menu offers the reset with ResetMenuItem(item), `item` being the
// control's ImGui item id (ImGui::GetItemID() right after it). Returns true when it was chosen: the control takes its default on its next draw.
struct HostedMenus {
    HostedMenus();
    ~HostedMenus();
    HostedMenus(const HostedMenus&) = delete;
    HostedMenus& operator=(const HostedMenus&) = delete;
};
bool ResetMenuItem(ImGuiID item);

// What the last menu did, for the UI tests: resets applied so far.
int ValueResetsApplied();

} // namespace sf::ui
