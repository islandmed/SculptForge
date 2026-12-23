// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Smooth and Draft Strokes (member report: Smooth at 100 turned grooves into long strips with Predictive Strokes on).
// A draft leaves the normals under a dab as they were; Smooth moves vertices along them and reads them again the next
// dab, so it never takes the shortcut: a Smooth stroke asked for as a draft gives the same vertices as one that isn't.
#include "TestHarness.h"

#include "core/Primitives.h"
#include "core/Sculpt.h"

#include <cmath>

using namespace sf;

namespace {

Mesh stroked(bool draft, BrushType type) {
    Mesh m = makeIcosphere(7);
    for (glm::vec3& v : m.positions) // (narrow grooves along y)
        v *= 1.0f - 0.08f * std::pow(std::max(0.0f, std::cos(28.0f * v.x)), 6.0f);
    Document d = makeDoc(std::move(m));
    d.mesh.recomputeAllNormals();
    d.sculptor.draftStrokes = draft;
    CHECK(d.sculptor.beginStroke(d.mesh, "Smooth"));
    for (int pass = 0; pass < 4; ++pass)
        for (int i = 0; i <= 20; ++i) {
            DabParams p;
            p.center = glm::normalize(glm::vec3(-0.4f + 0.04f * float(i), 0.1f * float(pass), 1.0f));
            p.viewDir = {0, 0, -1};
            p.radius = 0.3f;
            p.strength = 1.0f;
            p.focal = -1.0f;
            d.sculptor.dab(d.mesh, d.bvh, type, p, {true, false, false});
        }
    d.undo.push(d.sculptor.endStroke());
    return d.mesh;
}

} // namespace

TEST(smooth_invariant_a_draft_stroke_smooths_like_any_other) {
    for (BrushType type : {BrushType::Smooth, BrushType::SmoothPeaks}) {
        const Mesh plain = stroked(false, type), draft = stroked(true, type);
        size_t differ = 0;
        for (size_t v = 0; v < plain.vertexCount(); ++v) differ += plain.positions[v] != draft.positions[v];
        CHECK(differ == 0);
    }
}
