// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// ScreenSculpt::twins(): each point of a mesh and the one at its mirror image, from one list that a press only looks into. An older list may miss a pair,
// never name a wrong one.
#include "TestHarness.h"

#include "core/Primitives.h"
#include "core/ScreenSculpt.h"
#include "core/Symmetry.h"

using namespace sf;

TEST(screen_sculpt_twins_are_the_points_at_each_others_image) {
    Mesh m = makePlane(60, 1.0f); // one sheet beside the mirror's plane, and its image: v and v + n
    const uint32_t n = uint32_t(m.positions.size());
    const size_t faces = m.triangles.size();
    for (glm::vec3& p : m.positions) p = {p.x + 0.7f, p.z, 0.1f * (p.x + 0.7f) * p.z}; // (each at a place of its own)
    for (uint32_t v = 0; v < n; ++v) m.positions.push_back({-m.positions[v].x, m.positions[v].y, m.positions[v].z});
    for (size_t t = 0; t < faces; ++t) m.triangles.push_back(glm::uvec3(m.triangles[t].x, m.triangles[t].z, m.triangles[t].y) + n);
    m.positions.push_back({0.5f, 2.0f, 0.0f}), m.positions.push_back({-0.5f, 2.0f, 0.0f}); // (of no triangle)
    m.rebuildTopology();
    m.recomputeAllNormals();
    Symmetry sym;
    sym.x = true;
    const SymCopy copy = symmetryCopies(sym)[1];
    CHECK(!ScreenSculpt::twins(m, copy)->fits(m, copy)); // (changes to the triangles wait)
    m.clearDirty();
    const auto list = ScreenSculpt::twins(m, copy);
    CHECK(list->fits(m, copy) && !list->fits(m, SymCopy{}));
    size_t wrong = 0;
    for (uint32_t v = 0; v < n; ++v) wrong += list->at(m, v) != v + n || list->at(m, v + n) != v;
    CHECK(wrong == 0);
    CHECK(list->at(m, 2 * n) == 2 * n && list->at(m, 2 * n + 1) == 2 * n + 1);

    // From a copy of the mesh taken aside: the same list.
    std::vector<uint8_t> used(m.vertexCount());
    for (uint32_t v = 0; v < m.vertexCount(); ++v) used[v] = m.neighbors(v).begin() != m.neighbors(v).end();
    const auto aside = ScreenSculpt::twins(std::vector<glm::vec3>(m.positions), used, copy, m.triangleStamp);
    CHECK(aside->fits(m, copy) && aside->of == list->of);

    // What mirror() takes, asked beforehand (a mirror it can't take must never be a one-sided stroke): a turn and a copy elsewhere are none.
    SymCopy turned = copy, elsewhere = copy;
    turned.m = glm::mat3(glm::vec3(0, 1, 0), glm::vec3(-1, 0, 0), glm::vec3(0, 0, -1));
    elsewhere.offset = glm::vec3(1.0f, 0.0f, 0.0f);
    CHECK(ScreenSculpt::mirrors(copy) && !ScreenSculpt::mirrors(SymCopy{}) && !ScreenSculpt::mirrors(turned) && !ScreenSculpt::mirrors(elsewhere));

    // One side moved: no twins, though the list still holds; put back: they are again.
    const glm::vec3 was = m.positions[7];
    m.positions[7].y += 1.0e-6f;
    CHECK(m.positions[7] != was);
    m.markDirtyRange(7, 8);
    CHECK(list->fits(m, copy));
    m.clearDirty();
    CHECK(list->fits(m, copy) && list->at(m, 7) == 7 && list->at(m, 7 + n) == 7 + n);
    m.positions[7] = was;
    CHECK(list->at(m, 7) == 7 + n);

    // Its triangles cut away: nobody's twin, and the list holds no longer, with as many points as before.
    std::erase_if(m.triangles, [&](const glm::uvec3& t) { return t.x == 7 + n || t.y == 7 + n || t.z == 7 + n; });
    m.rebuildTopology();
    CHECK(list->at(m, 7) == 7 && !list->fits(m, copy));
    m.clearDirty();
    CHECK(m.vertexCount() == list->of.size() && !list->fits(m, copy));
    const auto anew = ScreenSculpt::twins(m, copy);
    CHECK(anew->fits(m, copy) && anew->at(m, 7) == 7 && anew->at(m, 7 + n) == 7 + n);
}
