// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The one list of what a stroke on the picture may move (core/ScreenSculptWeights.h).
#include "TestHarness.h"

#include "core/Primitives.h"
#include "core/ScreenSculptWeights.h"

using namespace sf;

TEST(screen_sculpt_weights_from_mask_and_hidden_faces) {
    Mesh m = makePlane(20, 2.0f);
    PictureWeights w;
    w.begin(m);
    CHECK(w.list().empty());
    m.ensureMask();
    w.begin(m);
    CHECK(w.list().empty()); // (a mask that holds nothing)
    m.mask[7] = 0.25f, m.mask[8] = 1.0f, m.mask[100] = 0.5f;
    m.hidden.assign(m.triangleCount(), 0);
    for (uint32_t t : m.vertexTriangles(100)) m.hidden[t] = 1;
    w.begin(m);
    CHECK(w.list().size() == m.vertexCount());
    CHECK(w.list()[7] == 0.75f && w.list()[8] == 0.0f && w.list()[100] < 0.0f && w.list()[0] == 1.0f);
    for (uint32_t v = 0; v < m.vertexCount(); ++v) CHECK(w.list()[v] == PictureWeights::of(m, v));
    for (uint32_t n : m.neighbors(100)) CHECK(w.list()[n] == 1.0f); // (at the border: a face beside it shows)

    w.take(m, [](uint32_t v) { return v == 0 ? -1.0f : 0.5f; });
    CHECK(w.list()[0] < 0.0f && w.list()[7] == 0.375f && w.list()[8] == 0.0f && w.list()[100] < 0.0f && w.list()[1] == 0.5f);
    w.take(m, [](uint32_t) { return -1.0f; });
    CHECK(w.list()[8] == 0.0f && w.list()[1] < 0.0f); // (a held point isn't asked about)
    w.take(m, [](uint32_t) { return -1.0f; }, true);
    CHECK(w.list()[8] < 0.0f);

    m.clearMask(), m.clearHidden();
    w.begin(m);
    CHECK(w.list().empty());
    w.take(m, [](uint32_t v) { return v == 3 ? 0.0f : 1.0f; }); // (an option alone)
    CHECK(w.list().size() == m.vertexCount() && w.list()[3] == 0.0f && w.list()[4] == 1.0f);
}
