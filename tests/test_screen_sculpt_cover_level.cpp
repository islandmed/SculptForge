// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// On a Micro level a shell covers another where their heights stand, not where the bare bases lie: two flat sheets whose ripples are higher than the gap
// between them, so either one is in front in places. What covers what is known from the formula.
#include "ScreenSculptLevel.h"

#include "core/BVH.h"
#include "core/Parts.h"
#include "core/Primitives.h"
#include "core/ScreenSculptCover.h"

#include <glm/gtc/matrix_transform.hpp>

#include <cmath>
#include <cstdio>
#include <memory>

using namespace sf;

namespace {

constexpr float kBrush = 0.2f, kGap = 0.02f, kHigh = 0.3f * kBrush; // (ripples of .3 r)

struct Sheets {
    Mesh mesh;
    glm::vec3 n, a, b;
    size_t lower = 0; // the first point of the lower sheet
    float height(const glm::vec3& p) const { return kHigh * std::sin(9.0f * glm::dot(p, a)) * std::cos(7.0f * glm::dot(p, b)) * (glm::dot(p, n) < -0.5f * kGap ? -1.0f : 1.0f); }
};

Sheets sheets() {
    Sheets s;
    const Mesh upper = makePlane(60, 1.2f);
    s.n = upper.normals[0];
    s.a = glm::normalize(glm::cross(std::abs(s.n.y) > 0.9f ? glm::vec3(1, 0, 0) : glm::vec3(0, 1, 0), s.n)), s.b = glm::cross(s.n, s.a);
    Mesh under = upper;
    for (glm::vec3& p : under.positions) p -= s.n * kGap;
    under.recomputeAllNormals();
    s.mesh = mergeMeshes({&upper, &under}), s.lower = upper.vertexCount();
    raised(s.mesh, kHigh, [&s](const glm::vec3& p) { return s.height(p); });
    return s;
}

void covers(bool ortho) {
    const Sheets s = sheets();
    const Mesh& m = s.mesh;
    BVH tree;
    tree.build(m);
    const std::shared_ptr<const Shells> shells = shellsIn(m);
    CHECK(shells->count == 2);
    ScreenSculpt::View v;
    v.view = glm::lookAt(s.n * 40.0f, glm::vec3(0.0f), s.b); // (so far away that every line of sight is the sheets' normal, near enough)
    v.proj = ortho ? glm::ortho(-0.7f, 0.7f, -0.7f, 0.7f, 1.0f, 60.0f) : glm::perspective(0.035f, 1.0f, 30.0f, 50.0f);
    v.width = v.height = 512;
    const auto depth = std::make_shared<const std::vector<float>>(ScreenSculpt::castDepth(v, {0, 0, v.width, v.height}, [&](const glm::vec3& from, const glm::vec3& way, glm::vec3& at) {
        RayHit hit;
        if (!surfaceRaycast(m, tree, from, way, hit)) return false;
        at = hit.position;
        return true;
    }));
    const CoveredShells rays(m, tree, v, nullptr, shells, kBrush), picture(m, tree, v, depth, shells, kBrush), laid(m, tree, v, nullptr, shells, kBrush);
    laid.layBegins();
    const Shown shownAt(m);
    size_t asked = 0, yes[2] = {}, wrong[3] = {};
    for (uint32_t i = 0; i < m.vertexCount(); ++i) {
        const glm::vec3 x = shownAt(i), on = m.positions[i];
        if (std::max(std::abs(glm::dot(on, s.a)), std::abs(glm::dot(on, s.b))) > 0.5f) continue; // (the rim)
        const bool low = i >= s.lower;
        const glm::vec3 other = low ? on + s.n * kGap : on - s.n * kGap;
        const float over = glm::dot(other, s.n) + s.height(other) - glm::dot(x, s.n); // (how far the other sheet stands in front)
        if (std::abs(over) < 0.012f) continue; // (as near as a ray's own start)
        const bool truth = over > 0.0f;
        ++asked, yes[low] += truth;
        wrong[0] += rays(i) != truth, wrong[1] += picture(i) != truth, wrong[2] += laid(i) != truth;
    }
    std::printf("  %s: %zu points, covered %zu of the upper sheet and %zu of the lower; wrong by rays %zu, with the picture %zu, at the lay %zu\n", ortho ? "flat view" : "perspective", asked, yes[0], yes[1],
                wrong[0], wrong[1], wrong[2]);
    CHECK(asked > 2000);
    CHECK(yes[0] > 300);
    CHECK(yes[1] > 300);
    for (const size_t w : wrong) CHECK(w == 0);
}

} // namespace

TEST(screen_sculpt_covered_where_the_heights_stand) {
    covers(true);
    covers(false);
}
