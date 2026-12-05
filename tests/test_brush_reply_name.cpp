// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// A Brush Lab reply never replaces a brush the artist has (0.15.3: "Refine the selected brush" ticked, a prompt for a NEW brush,
// and the reply came back under the Scraper's own name: Document::addBrush replaced it).
#include "TestHarness.h"

#include "ai/BrushAssistant.h"
#include "core/Document.h"

using namespace sf;

namespace {
BrushRecipe named(const std::string& n, float depth) {
    BrushRecipe r;
    r.name = n;
    r.depth = depth;
    return r;
}
} // namespace

TEST(brush_lab_reply_keeps_the_original_brush) {
    Document d;
    d.brushes = {named("Scraper", 0.3f), named("Clay Block", 0.5f)};
    CHECK(ai::nameForReply(d.brushes, "Move Masses", "Scraper") == "Move Masses"); // (a free name stays)
    // a refine that answers under the refined brush's own name makes a copy
    const std::string copy = ai::nameForReply(d.brushes, "Scraper", "Scraper");
    CHECK(copy == "Scraper (refined)");
    d.activeBrush = d.addBrush(named(copy, 0.9f));
    CHECK(d.brushes.size() == 3);
    CHECK(d.brushes[0].name == "Scraper" && d.brushes[0].depth == 0.3f); // (the original is untouched)
    // refining the copy again keeps updating the copy
    CHECK(ai::nameForReply(d.brushes, "Scraper (refined)", "Scraper (refined)") == "Scraper (refined)");
    // a NEW brush that borrows another brush's name, refine ticked or not
    CHECK(ai::nameForReply(d.brushes, "Clay Block", "Scraper") == "Clay Block (2)");
    d.addBrush(named("Clay Block (2)", 0.1f));
    CHECK(ai::nameForReply(d.brushes, "Clay Block", "") == "Clay Block (3)");
    d.addBrush(named(ai::nameForReply(d.brushes, "Clay Block", ""), 0.2f));
    CHECK(d.brushes[1].name == "Clay Block" && d.brushes[1].depth == 0.5f);
}
