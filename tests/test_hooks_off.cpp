// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Guards that read what an item is must hold with the item hook off (tests/HooksOff.h). Only built with the
// app (the imgui library). Add a case per guard that depends on item info.
#include "TestHarness.h"

#ifdef SF_TEST_IMGUI

#include "HooksOff.h"
#include "app/ItemInfo.h"
#include "app/ItemNotes.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <string>

// The hook functions ImGui calls when TestEngineHookItems is on (src/app/Demo.cpp has the app's). Here they count: with the hook off
// they are never called, so a pass cannot come from them.
void ImGuiTestEngineHook_ItemAdd(ImGuiContext*, ImGuiID, const ImRect&, const ImGuiLastItemData*) { ++sf::test::g_hookCalls; }
void ImGuiTestEngineHook_ItemInfo(ImGuiContext*, ImGuiID, const char*, ImGuiItemStatusFlags) { ++sf::test::g_hookCalls; }
void ImGuiTestEngineHook_Log(ImGuiContext*, const char*, ...) { ++sf::test::g_hookCalls; }
const char* ImGuiTestEngine_FindItemDebugLabel(ImGuiContext*, ImGuiID) { return nullptr; }

using namespace sf;
using sf::test::guardAfter;

namespace {
bool isValueBox() { return ui::ItemIsValueBox(); }
} // namespace

TEST(hooks_off_value_box_is_true_on_a_slider_a_drag_box_and_a_text_box) {
    float v = 0.5f;
    int n = 3;
    char text[32] = "abc";
    CHECK(guardAfter([&] { ImGui::SliderFloat("##slider", &v, 0.0f, 1.0f); }, isValueBox));
    CHECK(guardAfter([&] { ImGui::SliderInt("##sliderint", &n, 0, 10); }, isValueBox));
    CHECK(guardAfter([&] { ImGui::DragFloat("##drag", &v, 0.01f); }, isValueBox));
    CHECK(guardAfter([&] { ImGui::InputText("##text", text, sizeof text); }, isValueBox));
}

TEST(hooks_off_a_custom_drag_widget_marked_as_one_is_a_value_box) {
    CHECK(guardAfter([] { ImGui::InvisibleButton("##pad", ImVec2(60, 60)); ui::MarkDragWidget(); }, isValueBox));
    CHECK(!guardAfter([] { ImGui::InvisibleButton("##pad", ImVec2(60, 60)); }, isValueBox)); // (not marked: a button)
}

TEST(hooks_off_value_box_is_false_on_a_button_a_checkbox_and_a_label) {
    bool on = false;
    CHECK(!guardAfter([] { ImGui::Button("Go"); }, isValueBox));
    CHECK(!guardAfter([&] { ImGui::Checkbox("Check", &on); }, isValueBox));
    CHECK(!guardAfter([] { ImGui::TextUnformatted("label"); }, isValueBox));
    CHECK(!guardAfter([] { ImGui::Selectable("Row"); }, isValueBox));
}

TEST(hooks_off_the_context_really_runs_without_the_hook) {
    float v = 0.0f;
    CHECK(!guardAfter([&] { ImGui::SliderFloat("##s", &v, 0.0f, 1.0f); }, [] { return GImGui->TestEngineHookItems; }));
}

// What the item notes collect (hover and focus rings, My Panel's neighbour test) comes from ImGui's own always-on callbacks
// (cmake/Dependencies.cmake), not from the hook.
namespace {
struct NotesOn {
    NotesOn() {
        ui::ResetItemNotes();
        ui::InstallItemNotes();
    }
    ~NotesOn() {
        ui::UninstallItemNotes();
        ui::ResetItemNotes();
    }
};

// One frame of a hook-off context with the mouse at `mouse` (off the window when negative): a window with `draw` in it.
void frame(const ImVec2& mouse, const std::function<void()>& draw) {
    ImGui::GetIO().AddMousePosEvent(mouse.x, mouse.y);
    ImGui::NewFrame();
    ImGui::SetNextWindowPos(ImVec2(10, 10));
    ImGui::SetNextWindowSize(ImVec2(400, 300));
    ImGui::Begin("hooks-off probe");
    draw();
}
void endFrame() {
    ImGui::End();
    ImGui::EndFrame();
}
} // namespace

TEST(hooks_off_a_hovered_button_is_noted_for_its_ring_with_its_label) {
    NotesOn on;
    test::HooksOffContext context;
    ImVec2 centre(-1, -1);
    ImGuiID button = 0;
    auto draw = [&] {
        ImGui::Button("Go");
        button = ImGui::GetItemID();
        centre = ImVec2((ImGui::GetItemRectMin().x + ImGui::GetItemRectMax().x) * 0.5f, (ImGui::GetItemRectMin().y + ImGui::GetItemRectMax().y) * 0.5f);
    };
    frame(ImVec2(-1, -1), draw);
    endFrame();
    CHECK(centre.x > 0.0f);
    for (int i = 0; i < 2; ++i) { // the pointer arrives; the next frame knows it was hovering
        frame(centre, draw);
        if (i == 0) endFrame();
    }
    const auto& seen = ui::itemNotes().seen;
    const auto at = std::find_if(seen.begin(), seen.end(), [&](const ui::SeenItem& s) { return s.id == button; });
    CHECK(at != seen.end());
    CHECK(at != seen.end() && at->labelled);
    endFrame();
    CHECK(test::g_hookCalls == 0);
}

TEST(hooks_off_the_item_with_keyboard_focus_is_noted_for_its_ring) {
    NotesOn on;
    test::HooksOffContext context;
    ImGuiID button = 0;
    frame(ImVec2(-1, -1), [&] {
        ImGui::Button("Go");
        button = ImGui::GetItemID();
    });
    endFrame();
    frame(ImVec2(-1, -1), [&] {
        GImGui->NavId = button; // (the desktop app turns ImGui's keyboard navigation off, so DrawHover's focus ring waits for the pad/Android case)
        ImGui::Button("Go");
    });
    const auto& seen = ui::itemNotes().seen;
    CHECK(std::any_of(seen.begin(), seen.end(), [&](const ui::SeenItem& s) { return s.id == button && s.labelled; }));
    endFrame();
}

TEST(hooks_off_a_button_not_hovered_or_focused_is_not_noted_for_a_ring) {
    NotesOn on;
    test::HooksOffContext context;
    frame(ImVec2(-1, -1), [] { ImGui::Button("Go"); });
    CHECK(ui::itemNotes().seen.empty());
    endFrame();
}

TEST(hooks_off_the_item_before_the_last_is_known_to_my_panel) {
    NotesOn on;
    test::HooksOffContext context;
    ImRect first, second;
    frame(ImVec2(-1, -1), [&] {
        ImGui::Button("One");
        first = ImRect(ImGui::GetItemRectMin(), ImGui::GetItemRectMax());
        ImGui::SameLine();
        ImGui::Button("Two");
        second = ImRect(ImGui::GetItemRectMin(), ImGui::GetItemRectMax());
        const ui::ItemNotes& n = ui::itemNotes();
        CHECK(n.last.window == ImGui::GetCurrentWindow() && n.prev.window == ImGui::GetCurrentWindow());
        CHECK(n.last.rect.Min.x == second.Min.x && n.last.rect.Max.x == second.Max.x);
        CHECK(n.prev.rect.Min.x == first.Min.x && n.prev.rect.Max.x == first.Max.x); // pinLastItem's leftNeighbour reads this
        CHECK(n.prev.rect.Max.x <= n.last.rect.Min.x);
    });
    endFrame();
    CHECK(test::g_hookCalls == 0);
}

TEST(hooks_off_without_the_notes_installed_imgui_notes_nothing) {
    test::HooksOffContext context;
    ui::ResetItemNotes();
    frame(ImVec2(-1, -1), [] { ImGui::Button("Go"); });
    CHECK(ui::itemNotes().last.window == nullptr);
    endFrame();
}

// The cost of the always-on callbacks: a UI-heavy frame (2400 items: buttons, sliders, checkboxes), hook off, with the notes installed and
// not, interleaved; the per-item difference is what every item of every frame pays. Logged (tests/ui-shots-free: the numbers go to REPORT.md).
TEST(hooks_off_the_item_callbacks_cost_next_to_nothing_per_item) {
    test::HooksOffContext context;
    float v = 0.5f;
    bool on = false;
    auto frames = [&](int n) {
        const auto t0 = std::chrono::steady_clock::now();
        for (int f = 0; f < n; ++f) {
            frame(ImVec2(-1, -1), [&] {
                ImGui::SetNextWindowContentSize(ImVec2(300, 40000));
                for (int i = 0; i < 800; ++i) {
                    ImGui::PushID(i);
                    ImGui::Button("Go");
                    ImGui::SliderFloat("##s", &v, 0.0f, 1.0f);
                    ImGui::Checkbox("c", &on);
                    ImGui::PopID();
                }
            });
            endFrame();
        }
        return std::chrono::duration<double, std::nano>(std::chrono::steady_clock::now() - t0).count();
    };
    constexpr int kFrames = 40, kItems = 2400;
    frames(5); // (warm up: the window's first frames size it)
    double with = 1e30, without = 1e30;
    for (int round = 0; round < 5; ++round) {
        ui::UninstallItemNotes();
        without = std::min(without, frames(kFrames));
        ui::ResetItemNotes();
        ui::InstallItemNotes();
        with = std::min(with, frames(kFrames));
    }
    ui::UninstallItemNotes();
    ui::ResetItemNotes();
    const double perItem = (with - without) / double(kFrames * kItems);
    std::printf("item notes: %.1f ns per item (%.0f ns/item drawn without them, %.0f with; %d items x %d frames, best of 5)\n", perItem,
                without / double(kFrames * kItems), with / double(kFrames * kItems), kItems, kFrames);
    CHECK(perItem < 2000.0); // a loose bound: the real number is tens of ns; a callback that allocates or scans would show here
}

#endif // SF_TEST_IMGUI
