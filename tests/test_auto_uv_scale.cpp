// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Auto UV does not depend on the size of the mesh in scene units. xatlas judges its input by absolute tolerances, so
// a clean closed sphere of radius 0.01 returned "Auto UV produced no charts" (members' dense meshes, 843k and 4.5M
// triangles, in small scene units did too) and one of radius 0.03 came out in a thousand slivers. The positions go
// to xatlas at a fixed size (core/AutoUv.cpp), by a power of two, so every size unwraps alike.
#include "TestHarness.h"

#include "core/AutoUv.h"
#include "core/Primitives.h"

#include <cmath>
#include <glm/glm.hpp>

using namespace sf;

namespace {

Mesh sphereOfRadius(int subdivisions, float radius) { return makeIcosphere(subdivisions, radius); }

} // namespace

TEST(auto_uv_unwraps_clean_spheres_at_any_size) {
    // 20 * 4^4 = 5120 triangles: small enough for a unit test, enough that the sizes below failed before.
    AutoUvResult reference;
    std::string error;
    Mesh unit = sphereOfRadius(4, 1.0f);
    CHECK(computeAutoUv(unit, reference, error));
    CHECK(reference.charts >= 1);
    for (float radius : {1e-5f, 1e-3f, 0.01f, 0.03f, 0.1f, 10.0f, 1000.0f, 1e5f}) {
        Mesh m = sphereOfRadius(4, radius);
        AutoUvResult r;
        error.clear();
        CHECK(computeAutoUv(m, r, error));
        if (!error.empty()) std::printf("  radius %g: %s\n", radius, error.c_str());
        CHECK(r.uvs.size() == m.triangles.size() * 3);
        std::printf("  radius %g: %d islands (unit sphere %d)\n", radius, r.charts, reference.charts);
        // About the same islands whatever its size (the rounding of a scaled copy moves a few), not a thousand slivers.
        CHECK(r.charts >= 1 && r.charts <= reference.charts * 2 + 4);
        for (const glm::vec2& uv : r.uvs) CHECK(uv.x >= 0.0f && uv.x <= 1.0f && uv.y >= 0.0f && uv.y <= 1.0f);
    }
}

TEST(auto_uv_dense_sphere_in_small_units_has_charts) {
    // The member's case at a size a unit test can afford: about 20k triangles at radius 0.01 (82k took 9 s alone, 20 s on the
    // loaded PC; the small sizes already failed at 5k triangles, see the case above).
    Mesh m = sphereOfRadius(5, 0.01f);
    AutoUvResult r;
    std::string error;
    CHECK(computeAutoUv(m, r, error));
    CHECK(r.charts >= 1);
    CHECK(r.charts < 2000); // a few hundred at most for a smooth sphere cut into charts of about 4000 triangles
}

TEST(auto_charts_do_not_depend_on_the_size_either) {
    Mesh small = sphereOfRadius(4, 0.01f), big = sphereOfRadius(4, 1.0f);
    std::vector<uint32_t> a, b;
    int chartsSmall = 0, chartsBig = 0;
    std::string error;
    CHECK(computeAutoCharts(small.positions, small.triangles, a, chartsSmall, error));
    CHECK(computeAutoCharts(big.positions, big.triangles, b, chartsBig, error));
    std::printf("  charts: %d at radius 0.01, %d at 1\n", chartsSmall, chartsBig);
    CHECK(chartsSmall >= 1 && chartsSmall <= chartsBig * 2 + 4);
}
