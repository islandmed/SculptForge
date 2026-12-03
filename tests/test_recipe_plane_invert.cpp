// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// A Brush Lab recipe with a Scrape or Fill plane under Invert (Alt, the pen's eraser end). Invert swaps them: an inverted
// Scrape fills (the dip rises to the plane, the bump stays) and an inverted Fill scrapes (the bump comes down, the dip
// stays). It was ignored: an inverted Scrape kept cutting the high spots (a member's report, 0.15.3).

#include "TestHarness.h"

#include "core/BrushRecipe.h"
#include "core/Primitives.h"
#include "core/Sculpt.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

using namespace sf;

namespace {

constexpr Symmetry kNone{false, false, false};
constexpr float kDip = -0.04f, kBump = 0.04f;

struct Moves {
    float dip = 0.0f;  // the deepest dip's rise
    float bump = 0.0f; // the bump's fall
    bool finite = true;
};

// A flat sheet (normal +y) with a dip at x = -0.3 and a bump at x = +0.3, dabbed at its centre.
Moves dabOnDipAndBump(BrushRecipe::Plane plane, bool invert, bool crisp) {
    Mesh m = makePlane(80, 2.0f);
    for (glm::vec3& v : m.positions) {
        const float a = std::exp(-((v.x + 0.3f) * (v.x + 0.3f) + v.z * v.z) / 0.01f);
        const float b = std::exp(-((v.x - 0.3f) * (v.x - 0.3f) + v.z * v.z) / 0.01f);
        v.y = kDip * a + kBump * b;
    }
    Document d = makeDoc(std::move(m));
    const std::vector<glm::vec3> start = d.mesh.positions;
    BrushRecipe r;
    r.name = "Plane";
    r.plane = plane;
    r.planeAmount = 1.0f;
    r.depth = 0.0f;
    r.crispEdge = crisp;
    r.planeLock = crisp;
    d.sculptor.beginStroke(d.mesh, "Test");
    for (int i = 0; i < 6; ++i) {
        DabParams p;
        p.center = glm::vec3(0.0f);
        p.pickNormal = glm::vec3(0.0f, 1.0f, 0.0f);
        p.viewDir = glm::vec3(0.0f, -1.0f, 0.0f);
        p.radius = 0.6f;
        p.strength = 1.0f;
        p.invert = invert;
        d.sculptor.dabRecipe(d.mesh, d.bvh, r, p, kNone);
    }
    d.undo.push(d.sculptor.endStroke());
    Moves out;
    for (size_t v = 0; v < start.size(); ++v) {
        const glm::vec3& q = d.mesh.positions[v];
        out.finite = out.finite && std::isfinite(q.x) && std::isfinite(q.y) && std::isfinite(q.z);
        const float dy = q.y - start[v].y;
        if (start[v].y < kDip * 0.9f) out.dip = std::max(out.dip, dy);
        if (start[v].y > kBump * 0.9f) out.bump = std::max(out.bump, -dy);
    }
    std::printf("  plane %d invert %d crisp %d: dip rises %.4f, bump falls %.4f\n", int(plane), int(invert), int(crisp),
                double(out.dip), double(out.bump));
    return out;
}

} // namespace

TEST(recipe_plane_invert_invariant_scrape_and_fill_swap) {
    using P = BrushRecipe::Plane;
    for (bool crisp : {false, true}) {
        const Moves scrape = dabOnDipAndBump(P::Scrape, false, crisp);
        const Moves scrapeInv = dabOnDipAndBump(P::Scrape, true, crisp);
        const Moves fill = dabOnDipAndBump(P::Fill, false, crisp);
        const Moves fillInv = dabOnDipAndBump(P::Fill, true, crisp);
        CHECK(scrape.finite && scrapeInv.finite && fill.finite && fillInv.finite);
        // Scrape cuts the bump and leaves the dip; inverted it fills the dip and leaves the bump.
        CHECK(scrape.bump > 0.01f);
        CHECK(scrape.dip < 0.002f);
        CHECK(scrapeInv.dip > 0.01f);
        CHECK(scrapeInv.bump < 0.002f);
        // Fill is the other way round.
        CHECK(fill.dip > 0.01f);
        CHECK(fill.bump < 0.002f);
        CHECK(fillInv.bump > 0.01f);
        CHECK(fillInv.dip < 0.002f);
    }
}
