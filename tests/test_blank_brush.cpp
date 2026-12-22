// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Brush > New blank brush (a member's request): every effect off, so it is safe to stroke before any value is set.

#include "TestHarness.h"
#include "GeomInvariants.h"

#include "core/BrushRecipe.h"
#include "core/Sculpt.h"

using namespace sf;

TEST(blank_brush_invariant_stroke_moves_no_vertex) {
    Document d = geom::denseSphere();
    const std::vector<glm::vec3> start = d.mesh.positions;
    const std::vector<glm::uvec3> tris = d.mesh.triangles;
    const BrushRecipe blank = BrushRecipe::blank("New brush");
    // Saved to the library and read back, it is still blank.
    BrushRecipe back;
    back.applyJson(blank.toJson());
    for (const BrushRecipe* r : {&blank, static_cast<const BrushRecipe*>(&back)})
        for (const bool invert : {false, true}) {
            d.sculptor.beginStroke(d.mesh, "Test");
            for (const auto& stroke : geom::overlapStrokes(glm::vec3(0.0f, 0.0f, 1.0f), 0.3f, 1.0f))
                for (DabParams p : stroke) {
                    p.invert = invert;
                    d.sculptor.dabRecipe(d.mesh, d.bvh, *r, p, Symmetry{true, false, false});
                }
            d.undo.push(d.sculptor.endStroke());
            CHECK(geom::maxMove(start, d.mesh) == 0.0f);
            CHECK(d.mesh.triangles == tris);
        }
}
