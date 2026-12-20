// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The 2027 preview, slice 1 (app/ToolFamilies.h, app/LookSchemes.h): the Tool Shelf's families hold every brush that exists, once,
// and name no new brush; the Falloff curve the Stroke Dock draws is the brush's own function and its handle round-trips; the
// Ember look's text and accent are readable on its panels, dark and light.
#include "TestHarness.h"

#include "app/LookSchemes.h"
#include "app/ToolFamilies.h"

#include <cmath>
#include <set>
#include <string>

using namespace sf;

TEST(ui2027_every_brush_is_in_exactly_one_family) {
    std::set<int> seen;
    int total = 0;
    for (int f = 0; f < ui2027::kFamilyCount; ++f) {
        const ui2027::FamilyBrushes list = ui2027::familyBrushes(ui2027::Family(f));
        CHECK(list.count >= 1);
        for (BrushType b : list) {
            CHECK(seen.insert(int(b)).second); // not in two families
            CHECK(ui2027::familyOf(b) == ui2027::Family(f));
            ++total;
        }
    }
    CHECK(total == int(BrushType::Count)); // none left out: the shelf hides no brush behind a family
    for (int b = 0; b < int(BrushType::Count); ++b) CHECK(seen.count(b) == 1);
}

TEST(ui2027_families_use_existing_names_only) {
    // A family tile is named for what it does; the flyout rows use the brushes' own labels, so a brush keeps its name everywhere.
    std::set<std::string> keys;
    for (int f = 0; f < ui2027::kFamilyCount; ++f) {
        const ui2027::Family fam = ui2027::Family(f);
        CHECK(keys.insert(ui2027::familyKey(fam)).second);
        const std::string name = ui2027::familyName(fam);
        CHECK(!name.empty() && name.size() <= 9); // shelf labels: 9 Latin letters at most
        for (BrushType b : ui2027::familyBrushes(fam)) {
            CHECK(std::string(brushLabel(b)) != "?");
            BrushType back{};
            CHECK(brushFromName(brushLabel(b), back) && back == b); // a label that still finds its brush (keys, scripts, search)
        }
    }
    // The Move family carries the elastic and drag brushes; Smooth keeps both smoothing brushes together.
    CHECK(ui2027::familyOf(BrushType::KelvinGrab) == ui2027::Family::Move);
    CHECK(ui2027::familyOf(BrushType::SmoothPeaks) == ui2027::Family::Smooth);
    CHECK(ui2027::familyOf(BrushType::Clay) == ui2027::Family::Build);
    CHECK(!ui2027::familyHasVariants(ui2027::Family::Inflate));
    CHECK(ui2027::familyHasVariants(ui2027::Family::Build));
}

TEST(ui2027_falloff_curve_is_the_brush_function) {
    for (float focal = -1.0f; focal <= 1.001f; focal += 0.25f) {
        CHECK(std::abs(ui2027::falloffAt(0.0f, focal) - 1.0f) < 1e-5f); // full strength at the centre
        CHECK(std::abs(ui2027::falloffAt(1.0f, focal)) < 1e-5f);        // nothing at the edge
        float prev = 2.0f;
        for (int i = 0; i <= 40; ++i) {
            const float v = ui2027::falloffAt(float(i) / 40.0f, focal);
            CHECK(v <= prev + 1e-6f); // never rises outward
            CHECK(v >= 0.0f && v <= 1.0f);
            prev = v;
        }
        // The same numbers the brush uses on the mesh.
        CHECK(ui2027::falloffAt(0.37f, focal) == brushFalloff(0.37f, 1.0f, focal));
        // The handle sits where the curve is at half strength: the brush cursor's inner ring.
        CHECK(std::abs(ui2027::falloffAt(ui2027::halfStrengthAt(focal), focal) - 0.5f) < 1e-3f);
    }
    // A softer point (Falloff above 0) gives up strength sooner than a broad hard tip (below 0).
    CHECK(ui2027::falloffAt(0.3f, 1.0f) < ui2027::falloffAt(0.3f, 0.0f));
    CHECK(ui2027::falloffAt(0.3f, -1.0f) > ui2027::falloffAt(0.3f, 0.0f));
}

TEST(ui2027_falloff_handle_round_trips) {
    for (float focal = -1.0f; focal <= 1.001f; focal += 0.1f)
        CHECK(std::abs(ui2027::focalForHalfStrength(ui2027::halfStrengthAt(focal)) - focal) < 1e-3f);
    // Dragged past either end the handle stops at what Falloff reaches, never beyond -1..1.
    CHECK(std::abs(ui2027::focalForHalfStrength(-5.0f) - 1.0f) < 1e-3f);
    CHECK(std::abs(ui2027::focalForHalfStrength(5.0f) + 1.0f) < 1e-3f);
    CHECK(std::abs(ui2027::focalForHalfStrength(ui2027::halfStrengthAt(0.0f))) < 1e-3f); // the middle is 0
    // Monotone: dragging the handle outward only ever makes the tip harder.
    float prev = 2.0f;
    for (float d = 0.17f; d <= 0.93f; d += 0.02f) {
        const float v = ui2027::focalForHalfStrength(d);
        CHECK(v <= prev + 1e-6f);
        prev = v;
    }
}

TEST(ui2027_ember_look_is_readable) {
    CHECK(looks::lookFromKey("ember") == looks::LookId::Ember);
    CHECK(std::string(looks::lookKey(looks::LookId::Ember)) == "ember");
    for (bool light : {false, true}) {
        const looks::Palette p = looks::emberPalette(light);
        CHECK(p.light == light);
        // Text 4.5:1 on every panel step (the accessibility floor, REPORT §8), the accent (a graphical object) 3:1.
        for (unsigned panel : {p.crust, p.mantle, p.base, p.surface0}) {
            CHECK(looks::contrastRatio(p.text, panel) >= 4.5);
            CHECK(looks::contrastRatio(p.subtext, panel) >= 4.5);
        }
        CHECK(looks::contrastRatio(p.accent, p.base) >= 3.0);
        CHECK(looks::contrastRatio(p.accent2, p.base) >= 3.0);
        CHECK(looks::contrastRatio(p.red, p.base) >= 3.0);
    }
    // Ember dark is the graphite of the design: the deepest step is #06070A.
    CHECK(looks::emberPalette(false).crust == 0x06070a);
    CHECK(looks::emberPalette(false).accent == 0xff6b1f);
}
