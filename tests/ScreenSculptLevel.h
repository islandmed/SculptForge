// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// For the tests of strokes on a Micro level: the yardstick a dab is held against, and levels made by a formula.
#pragma once

#include "TestHarness.h"

#include "core/Micro.h"
#include "core/ScreenSculpt.h"
#include "core/Sculpt.h"
#include "core/ShownPoint.h"
#include "core/ThreadPool.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace sf {

// A dab on the level itself: each base point asked where it is seen, then the base's normals as the mesh makes them.
// `keeps`: Clay's memory, a point's own through a stroke.
inline void dabbed(Mesh& m, std::vector<glm::vec3>& keeps, const ScreenSculpt::OnMesh& d, const ScreenSculpt::Weight& weight = {}) {
    const Shown now(m);
    std::vector<glm::vec3> moves(m.vertexCount(), glm::vec3(0.0f));
    poolFor(m.vertexCount(), [&](size_t b, size_t e) {
        for (uint32_t v = uint32_t(b); v < e; ++v) {
            ScreenSculpt::Point p{now(v), keeps[v], m.normals[v], weight ? weight(v) : 1.0f, v, 0.0f};
            d.remember(p), keeps[v] = p.from;
            d.offset(p, moves[v]);
        }
    }, 4096);
    for (uint32_t v = 0; v < m.vertexCount(); ++v) m.positions[v] += moves[v];
    m.recomputeAllNormals();
}

// Micro level 2 on this base, each fine point `high`(its place on the base) off it; none is farther than `most`.
template <class Fn> void raised(Mesh& m, float most, const Fn& high) {
    std::string error;
    CHECK(microDivide(m, 2, error));
    MicroMesh& mm = mutableMicro(m);
    mm.ensureTopology(m);
    mm.widen(1.5f * most);
    MicroTriangle T;
    for (uint32_t t = 0; t < mm.baseTriangles; ++t) {
        T.set(m, t, mm.n);
        int top = 0;
        for (uint32_t j = 0, k = 0; j <= mm.n; ++j)
            for (uint32_t i = 0; i + j <= mm.n; ++i, ++k) {
                glm::vec3 at, normal;
                T.eval(i, j, at, normal);
                const int q = int(std::lround(high(at) / mm.step));
                mm.disp[size_t(t) * mm.samples + k] = int16_t(q), top = std::max(top, std::abs(q));
            }
        mm.triRange[t] = uint16_t(top), mm.rangeMax = std::max(mm.rangeMax, uint16_t(top));
    }
    mm.markAllDirty(), mm.changed();
}

} // namespace sf
