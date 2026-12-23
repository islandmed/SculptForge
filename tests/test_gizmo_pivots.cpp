// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The Transform gizmo's pivot menu (thanks tpqz.draw on Discord), as promises on a dense curved mesh: Centre of mass is where the
// surface balances whatever the mask, Masked centre is the middle of the masked zone, Mask border centre the middle of the
// ring where masked meets free. With no mask the last two have nothing to go by (the gizmo falls back and says so). Asking
// where the pivot goes never edits the mesh.
#include "GeomInvariants.h"

#include "core/MeshTransform.h"

#include <cmath>
#include <cstring>

using namespace sf;

namespace {

bool near(const glm::vec3& a, const glm::vec3& b, float eps) { return glm::length(a - b) <= eps; }

// The sphere with the cap above y = cut masked.
void maskAbove(Mesh& m, float cut) {
    m.mask.assign(m.vertexCount(), 0.0f);
    for (size_t v = 0; v < m.vertexCount(); ++v)
        if (m.positions[v].y > cut) m.mask[v] = 1.0f;
}

} // namespace

TEST(pivot_mass_is_where_the_surface_balances) {
    Document d = geom::denseSphere();
    Mesh& m = d.partMesh(0);
    const AABB none = pivotBounds(m, PivotKind::Mass, {});
    CHECK(none.valid());
    CHECK(near(none.center(), glm::vec3(0.0f), 0.01f)); // (a unit sphere balances at its middle)
    maskAbove(m, 0.3f);
    const AABB masked = pivotBounds(m, PivotKind::Mass, transformWeights(m, true, 0.0f));
    CHECK(near(masked.center(), none.center(), 1e-4f)); // (the mask changes nothing)
    // Pull one side out: the balance point follows the extra surface, which the bounds' middle would not.
    for (glm::vec3& p : m.positions)
        if (p.x > 0.9f) p.x += 0.4f;
    const AABB bent = pivotBounds(m, PivotKind::Mass, {});
    CHECK(bent.center().x > 0.01f);
    CHECK(bent.center().x < m.bounds().center().x + 0.2f);
}

TEST(pivot_masked_and_border_centres_sit_in_the_zone_and_on_its_edge) {
    Document d = geom::denseSphere();
    Mesh& m = d.partMesh(0);
    CHECK(!pivotBounds(m, PivotKind::Masked, {}).valid()); // (no mask: nothing to go by)
    CHECK(!pivotBounds(m, PivotKind::MaskBorder, {}).valid());
    maskAbove(m, 0.3f);
    const std::vector<float> w = transformWeights(m, true, 0.0f);
    const glm::vec3 masked = pivotBounds(m, PivotKind::Masked, w).center();
    const glm::vec3 border = pivotBounds(m, PivotKind::MaskBorder, w).center();
    const glm::vec3 free = pivotBounds(m, PivotKind::Unmasked, w).center();
    CHECK(masked.y > 0.55f && masked.y < 0.75f); // (the cap spans y 0.3 .. 1)
    CHECK(std::abs(masked.x) < 0.02f && std::abs(masked.z) < 0.02f);
    CHECK(std::abs(border.y - 0.3f) < 0.04f); // (the ring where the cap meets the rest)
    CHECK(std::abs(border.x) < 0.02f && std::abs(border.z) < 0.02f);
    CHECK(free.y < 0.0f); // (the default: the free part's middle, below the cap)
    CHECK(!near(masked, border, 0.1f) && !near(border, free, 0.1f));
    // The border is a ring: every border vertex is masked and borders a free one.
    const AABB box = pivotBounds(m, PivotKind::MaskBorder, w);
    CHECK(box.extent().y < 0.1f); // (flat: one ring, not the whole cap)
    CHECK(box.extent().x > 1.2f);
}

TEST(pivot_choices_never_edit_the_mesh) {
    Document d = geom::denseSphere();
    Mesh& m = d.partMesh(0);
    maskAbove(m, 0.0f);
    const std::vector<glm::vec3> before = m.positions;
    const std::vector<float> maskBefore = m.mask;
    const std::vector<float> w = transformWeights(m, true, 0.0f);
    for (PivotKind k : {PivotKind::Unmasked, PivotKind::Mass, PivotKind::Masked, PivotKind::MaskBorder}) (void)pivotBounds(m, k, w);
    CHECK(m.positions.size() == before.size() &&
          std::memcmp(m.positions.data(), before.data(), before.size() * sizeof(glm::vec3)) == 0);
    CHECK(m.mask == maskBefore);
}
