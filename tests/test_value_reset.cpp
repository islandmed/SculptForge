// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Right-click any slider > Reset to default (src/app/ValueReset.h): where a control's default comes from. The menu itself is driven by
// tests/ui/slider_reset.sfui; here the lookup: the bytes of an object at the start (its in-class initialisers), a default given just before a
// SliderInside, and what has none.
#include "TestHarness.h"

#ifdef SF_TEST_IMGUI

#include "app/ValueReset.h"

#include <imgui.h>

using namespace sf;

namespace {
struct Settings {
    float size = 60.0f;
    int level = 3;
    double ratio = 0.25;
    unsigned count = 7;
};
} // namespace

TEST(value_reset_default_is_the_member_at_the_start) {
    Settings s;
    ui::CapturePristine(&s, sizeof s);
    s.size = 200.0f; // (what the user did since)
    s.level = 9;
    s.ratio = 0.9;
    s.count = 1;
    double d = -1.0;
    CHECK(ui::DefaultFor(&s.size, ImGuiDataType_Float, nullptr, nullptr, d));
    CHECK(d == 60.0);
    CHECK(ui::DefaultFor(&s.level, ImGuiDataType_S32, nullptr, nullptr, d));
    CHECK(d == 3.0);
    CHECK(ui::DefaultFor(&s.ratio, ImGuiDataType_Double, nullptr, nullptr, d));
    CHECK(d == 0.25);
    CHECK(ui::DefaultFor(&s.count, ImGuiDataType_U32, nullptr, nullptr, d));
    CHECK(d == 7.0);
    // Outside the object, or a type that does not fit the room left: none.
    float other = 1.0f;
    CHECK(!ui::DefaultFor(&other, ImGuiDataType_Float, nullptr, nullptr, d));
    CHECK(!ui::DefaultFor(reinterpret_cast<const char*>(&s) + sizeof s - 2, ImGuiDataType_Float, nullptr, nullptr, d));
    CHECK(!ui::DefaultFor(&s.size, ImGuiDataType_S64, nullptr, nullptr, d));
}

TEST(value_reset_a_default_outside_the_range_is_none) {
    Settings s;
    ui::CapturePristine(&s, sizeof s);
    double d = -1.0;
    const float lo = 1.0f, hi = 50.0f; // 60 is not a value this slider can show
    CHECK(!ui::DefaultFor(&s.size, ImGuiDataType_Float, &lo, &hi, d));
    const float hi2 = 100.0f;
    CHECK(ui::DefaultFor(&s.size, ImGuiDataType_Float, &lo, &hi2, d));
    CHECK(d == 60.0);
    const float zero = 0.0f; // (a drag box with no ends: min == max)
    CHECK(ui::DefaultFor(&s.size, ImGuiDataType_Float, &zero, &zero, d));
}

TEST(value_reset_default_next_belongs_to_the_slider_that_follows_it_only) {
    Settings s;
    ui::CapturePristine(&s, sizeof s);
    float shown = 40.0f; // a copy of a setting (a percent of a 0-1 value), not in the object
    double d = -1.0;
    CHECK(!ui::DefaultFor(&shown, ImGuiDataType_Float, nullptr, nullptr, d));
    ui::DefaultNext(50.0);
    ui::BeginSliderDefault(&shown);
    CHECK(ui::DefaultFor(&shown, ImGuiDataType_Float, nullptr, nullptr, d));
    CHECK(d == 50.0);
    float neighbour = 1.0f; // another slider inside the same call keeps none
    CHECK(!ui::DefaultFor(&neighbour, ImGuiDataType_Float, nullptr, nullptr, d));
    ui::EndSliderDefault();
    CHECK(!ui::DefaultFor(&shown, ImGuiDataType_Float, nullptr, nullptr, d)); // (the slot may belong to something else next)
    // A default asked for and never used (the slider skipped) does not reach the next one.
    ui::DefaultNext(5.0);
    ui::BeginSliderDefault(&shown);
    ui::EndSliderDefault();
    ui::BeginSliderDefault(&shown);
    CHECK(!ui::DefaultFor(&shown, ImGuiDataType_Float, nullptr, nullptr, d));
    ui::EndSliderDefault();
}

TEST(value_reset_default_next_of_reads_a_member_at_the_start) {
    Settings s;
    ui::CapturePristine(&s, sizeof s);
    s.size = 100.0f;
    float shown = s.size * 2.0f;
    ui::DefaultNextOf(s.size, 2.0f);
    ui::BeginSliderDefault(&shown);
    double d = -1.0;
    CHECK(ui::DefaultFor(&shown, ImGuiDataType_Float, nullptr, nullptr, d));
    CHECK(d == 120.0); // 60 at the start, shown times 2
    ui::EndSliderDefault();
    float elsewhere = 3.0f; // not in the object: no default, and none is bound
    ui::DefaultNextOf(elsewhere);
    ui::BeginSliderDefault(&shown);
    CHECK(!ui::DefaultFor(&shown, ImGuiDataType_Float, nullptr, nullptr, d));
    ui::EndSliderDefault();
}

#endif // SF_TEST_IMGUI
