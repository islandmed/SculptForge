// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The Mask Pen (Ctrl paint) with Front faces only, on by default in the app (UiPrefs::maskPenFrontFaces, tests/ui/
// mask_pen_front_faces.sfui): a stroke over a thin part masks what faces the camera and leaves the far side; with the
// flag off the same dab reaches both sides (the gate: a zero on the far side is only a result when this is not zero).
#include "GeomInvariants.h"
#include "TestHarness.h"

#include "core/Benchmark.h"
#include "core/StarterMeshes.h"

using namespace sf;

namespace {

struct Counts {
    size_t front = 0, back = 0;
};

Counts maskDab(bool frontOnly, bool mirrored) {
    const glm::vec3 view(0.0f, 0.0f, -1.0f); // looking down -Z at the +Z face
    Document d = makeDoc(makeIcosphere(6, 1.0f));
    DabParams p;
    p.center = glm::vec3(0.0f, 0.0f, 1.0f);
    p.viewDir = view;
    p.radius = 2.5f; // wider than the ball: the far side is within reach, as behind an ear
    p.strength = 1.0f;
    p.frontFacesOnly = frontOnly;
    CHECK(d.sculptor.beginStroke(d.mesh, "Mask", -1));
    d.sculptor.dabMask(d.mesh, d.bvh, p, Symmetry{mirrored, false, false});
    d.undo.push(d.sculptor.endStroke());
    Counts c;
    for (uint32_t v = 0; v < d.mesh.vertexCount(); ++v)
        if (d.mesh.mask.size() > v && d.mesh.mask[v] > 0.0f) (glm::dot(d.mesh.normals[v], view) > 0.0f ? c.back : c.front)++;
    return c;
}

} // namespace

TEST(mask_pen_front_faces_only_leaves_the_far_side_unmasked) {
    for (bool mirrored : {false, true}) {
        const Counts on = maskDab(true, mirrored), off = maskDab(false, mirrored);
        CHECK(off.back > 0);  // the gate: unrestricted, the dab reaches the far side
        CHECK(on.back == 0);  // restricted, nothing facing away is masked
        CHECK(on.front > 0);  // and the near side still is
        CHECK(on.front == off.front); // the near side is the stroke it was
    }
}
