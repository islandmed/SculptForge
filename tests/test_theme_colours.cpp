// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The theme sets every ImGui colour. A colour it misses keeps ImGui's dark default, which can be unreadable in a light
// look (a ticked box was one after a library update). Only built with the app (the imgui library).
#include "TestHarness.h"

#ifdef SF_TEST_IMGUI

#include <imgui.h>

#include <fstream>
#include <sstream>
#include <string>

TEST(theme_sets_every_imgui_colour) {
    std::ifstream in(std::string(SF_TEST_DATA_DIR) + "/../../src/app/Theme.cpp");
    std::stringstream read;
    read << in.rdbuf();
    const std::string source = read.str();
    const size_t from = source.find("void applyStyle()"), to = source.find("\nnamespace {", from);
    CHECK(from != std::string::npos && to != std::string::npos);
    if (from == std::string::npos || to == std::string::npos) return;
    const std::string style = source.substr(from, to - from);
    std::string missing; // (names them all, so one run shows the whole list)
    for (int i = 0; i < ImGuiCol_COUNT; ++i) {
        const std::string name = ImGui::GetStyleColorName(i);
        if (style.find("c[ImGuiCol_" + name + "] = ") == std::string::npos) missing += name + " ";
    }
    CHECK(missing == std::string());
}

#endif
