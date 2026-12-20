// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Two items with one ID in a frame (tpqz.draw, 0.14.5: Dear ImGui's "conflicting ID" popup over the brush panel): the check UI tests
// run on every frame (ItemNotes checkIds, Demo::reportIdConflicts), and the popups a release build never shows.
#include "TestHarness.h"

#ifdef SF_TEST_IMGUI

#include "HooksOff.h"
#include "app/ItemNotes.h"

#include <string>
#include <vector>

// (the hook functions ImGui calls with TestEngineHookItems on: this file's frames never turn it on)
using namespace sf;

namespace {
std::vector<std::string> conflictsOf(const std::function<void()>& draw) {
    test::HooksOffContext context;
    ui::InstallItemNotes();
    ui::ResetItemNotes();
    ui::itemNotes().checkIds = true;
    ImGui::NewFrame();
    ImGui::SetNextWindowPos(ImVec2(10, 10));
    ImGui::SetNextWindowSize(ImVec2(400, 300));
    ImGui::Begin("id probe");
    draw();
    ImGui::End();
    ImGui::EndFrame();
    std::vector<std::string> found = ui::TakeIdConflicts();
    ui::itemNotes().checkIds = false;
    ui::UninstallItemNotes();
    return found;
}
} // namespace

TEST(id_conflicts_two_checkboxes_with_one_label_are_found_and_named) {
    bool a = false, b = false;
    const std::vector<std::string> found = conflictsOf([&] {
        ImGui::Checkbox("Front faces only", &a);
        ImGui::Checkbox("Front faces only", &b);
    });
    CHECK(found.size() == 1);
    if (!found.empty()) CHECK(found[0].find("Front faces only") != std::string::npos);
}

TEST(id_conflicts_a_suffix_a_scope_and_a_duplicate_flag_each_clear_it) {
    bool a = false, b = false;
    CHECK(conflictsOf([&] {
              ImGui::Checkbox("Front faces only##panel", &a);
              ImGui::Checkbox("Front faces only##recipe", &b);
          }).empty());
    CHECK(conflictsOf([&] {
              ImGui::Checkbox("Front faces only", &a);
              ImGui::PushID("recipe");
              ImGui::Checkbox("Front faces only", &b);
              ImGui::PopID();
          }).empty());
    CHECK(conflictsOf([&] {
              ImGui::Checkbox("Front faces only", &a);
              ImGui::PushItemFlag(ImGuiItemFlags_AllowDuplicateId, true);
              ImGui::Checkbox("Front faces only", &b);
              ImGui::PopItemFlag();
          }).empty());
}

TEST(id_conflicts_text_and_spacing_are_no_items_with_an_id) {
    CHECK(conflictsOf([] {
              ImGui::TextUnformatted("same");
              ImGui::TextUnformatted("same");
              ImGui::Dummy(ImVec2(4, 4));
              ImGui::Dummy(ImVec2(4, 4));
          }).empty());
}

TEST(id_conflicts_a_multiline_text_box_is_one_item_not_two) {
    static char text[64] = "abc";
    CHECK(conflictsOf([&] { ImGui::InputTextMultiline("##notes", text, sizeof text, ImVec2(-1, 60)); }).empty());
}

TEST(id_conflicts_a_release_build_shows_none_of_imguis_debug_popups) {
    test::HooksOffContext context;
    ImGuiIO& io = ImGui::GetIO();
    ui::ConfigureDebugPopups(io, false);
    CHECK(!io.ConfigDebugHighlightIdConflicts);
    CHECK(!io.ConfigErrorRecoveryEnableTooltip);
    CHECK(io.ConfigErrorRecovery); // (the recovery stays: a mismatched End() must not crash a user's session)
    ui::ConfigureDebugPopups(io, true);
    CHECK(io.ConfigDebugHighlightIdConflicts);
    CHECK(io.ConfigErrorRecoveryEnableTooltip);
}

#endif // SF_TEST_IMGUI
