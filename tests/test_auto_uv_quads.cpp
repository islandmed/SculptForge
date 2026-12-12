// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Auto UV keeps quads whole (follow-up of #256, @infinder: a Boolean result with Auto UVs showed some quads as
// triangles in Blender). xatlas cuts the triangles it is given, so an island border could run along a quad's
// diagonal: the two halves then got different corner UVs and the OBJ / FBX / Bridge writers split the pair. Both
// halves of every quad now share one island, so every quad keeps one UV per corner and exports as a quad.
#include "TestHarness.h"

#include "core/AutoUv.h"
#include "core/Primitives.h"
#include "core/Uv.h"
#include "io/ObjIO.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <glm/glm.hpp>

using namespace sf;

namespace {

// Quad pairs whose halves have the same UV at both ends of the diagonal (what the exporters need to write a quad).
size_t quadsWithOneUvPerCorner(const Mesh& m) {
    size_t whole = 0;
    for (uint32_t t = 0; t < m.triangleCount(); ++t) {
        const uint32_t u = m.quadPartnerAt(t);
        if (u == Mesh::kNoQuad || u < t) continue;
        bool same = true;
        for (int j = 0; j < 3; ++j)
            for (int k = 0; k < 3; ++k)
                if (m.triangles[t][j] == m.triangles[u][k] &&
                    glm::distance(m.uvs[size_t(t) * 3 + j], m.uvs[size_t(u) * 3 + k]) > 1e-6f)
                    same = false;
        whole += same;
    }
    return whole;
}

// The share of the 0..1 square the triangles cover (packing quality: the same islands should cover about the same).
double uvCoverage(const Mesh& m) {
    double area = 0.0;
    for (size_t t = 0; t < m.triangleCount(); ++t) {
        const glm::vec2 a = m.uvs[t * 3], b = m.uvs[t * 3 + 1], c = m.uvs[t * 3 + 2];
        area += 0.5 * std::abs(double(b.x - a.x) * double(c.y - a.y) - double(c.x - a.x) * double(b.y - a.y));
    }
    return area;
}

// Faces the OBJ writer wrote as quads and read back.
size_t objQuads(const Mesh& m) {
    const std::string path = (std::filesystem::temp_directory_path() / "sf_auto_uv_quads.obj").string();
    std::string error;
    CHECK(saveObj(path, m, error));
    Mesh back;
    CHECK(loadObj(path, back, error));
    std::remove(path.c_str());
    return back.quadCount();
}

Mesh unwrapped(Mesh m, AutoUvResult& r) {
    std::string error;
    CHECK(computeAutoUv(m, r, error));
    CHECK(r.uvs.size() == m.triangles.size() * 3);
    m.uvs = r.uvs;
    return m;
}

// A quad mesh with the lumpy surface of a sculpt (a plain sphere is almost planar per quad).
Mesh lumpy(Mesh m) {
    for (glm::vec3& p : m.positions) {
        const float f = 1.0f + 0.12f * std::sin(5.0f * p.x + 1.3f) * std::sin(4.0f * p.y) * std::sin(6.0f * p.z + 0.4f);
        p *= f;
    }
    m.recomputeAllNormals();
    return m;
}

} // namespace

TEST(auto_uv_keeps_quad_sphere_quads_whole) {
    // 40 cells a side (9600 quads, about a quarter of the 82-cell sphere of the first version: that one cut 218 of its
    // 40344 quads along their diagonals and took 21 s on the PC under load; the unwrap's cost grows faster than its size).
    AutoUvResult plain, r;
    std::string error;
    Mesh sphere = makeQuadSphere(40, 2.0f);
    const size_t pairs = sphere.quadCount();
    CHECK(pairs > 9000);
    // Without the pairs the unwrap is xatlas' own, as before (and cuts some quads).
    CHECK(computeAutoUv(sphere.positions, sphere.triangles, 1024, plain, error));
    CHECK(plain.splitQuads == 0);
    Mesh before = sphere;
    before.uvs = plain.uvs;
    const size_t plainWhole = quadsWithOneUvPerCorner(before);
    std::printf("  quad sphere: %zu quads, plain xatlas keeps %zu whole, %d islands\n", pairs, plainWhole, plain.charts);
    CHECK(plainWhole < pairs); // (the control: plain xatlas cuts a few, 2 at 40 cells, so the pairs below fix something)

    const Mesh m = unwrapped(sphere, r);
    const size_t whole = quadsWithOneUvPerCorner(m), written = objQuads(m);
    std::printf("  with the pairs: %zu whole, OBJ writes %zu quads, %d islands (plain %d), %d pairs left split\n", whole, written,
                r.charts, plain.charts, r.splitQuads);
    CHECK(m.quadCount() == pairs);
    CHECK(whole == pairs - size_t(r.splitQuads));
    CHECK(written == whole);
    CHECK(r.splitQuads * 1000 <= int(pairs)); // all but a stray one in a thousand
    CHECK(r.charts <= plain.charts * 2 + 4);
    // Packing: the islands cover about what they did (the repack may scale them a little).
    const double coverBefore = uvCoverage(before), coverAfter = uvCoverage(m);
    std::printf("  UV coverage of the square: %.4f plain, %.4f with the pairs\n", coverBefore, coverAfter);
    CHECK(coverAfter > coverBefore * 0.97);
    // UVs inside the square, one per corner.
    for (const glm::vec2& uv : r.uvs) CHECK(uv.x >= 0.0f && uv.x <= 1.0f && uv.y >= 0.0f && uv.y <= 1.0f);
}

TEST(auto_uv_keeps_lumpy_quads_whole) {
    for (const Mesh& base : {lumpy(makeQuadSphere(48, 2.0f)), lumpy(makeCube(20, 2.0f)), makeTorus(32)}) {
        if (!base.hasQuads()) continue;
        AutoUvResult r;
        const Mesh m = unwrapped(base, r);
        const size_t pairs = m.quadCount();
        const size_t whole = quadsWithOneUvPerCorner(m);
        std::printf("  %zu quads: %zu whole, OBJ writes %zu, %d islands, %d left split\n", pairs, whole, objQuads(m), r.charts, r.splitQuads);
        CHECK(pairs > 0);
        CHECK(whole == pairs - size_t(r.splitQuads));
        CHECK(objQuads(m) == whole);
        CHECK(r.splitQuads * 500 <= int(pairs) + 1);
    }
}

TEST(auto_uv_without_quads_is_unchanged) {
    // Triangle meshes go through exactly the unwrap they always did.
    Mesh ico = makeIcosphere(4, 1.0f);
    AutoUvResult a, b;
    std::string error;
    CHECK(computeAutoUv(ico, a, error));
    CHECK(computeAutoUv(ico.positions, ico.triangles, 2048, b, error));
    CHECK(a.charts == b.charts);
    CHECK(a.uvs.size() == b.uvs.size());
    CHECK(a.splitQuads == 0);
}

TEST(auto_uv_seams_unwrap_of_a_selection_keeps_its_quads_whole) {
    // UV Editor > Unwrap > Auto Seams on part of a quad mesh: pairs inside the selection stay whole.
    Mesh m = lumpy(makeQuadSphere(40, 2.0f));
    std::vector<uint8_t> faces(m.triangleCount(), 0);
    for (uint32_t t = 0; t < m.triangleCount(); ++t) {
        const glm::vec3 c = (m.positions[m.triangles[t].x] + m.positions[m.triangles[t].y] + m.positions[m.triangles[t].z]) / 3.0f;
        faces[t] = c.y > -0.2f;
    }
    UvUnwrapOptions o;
    o.method = UvUnwrapMethod::Auto;
    o.faces = &faces;
    UvUnwrapResult r;
    std::string error;
    CHECK(uvUnwrap(m, o, r, error));
    CHECK(r.uvs.size() == m.triangles.size() * 3);
    m.uvs = r.uvs;
    size_t inside = 0, whole = 0;
    for (uint32_t t = 0; t < m.triangleCount(); ++t) {
        const uint32_t u = m.quadPartnerAt(t);
        if (u == Mesh::kNoQuad || u < t || !faces[t] || !faces[u]) continue;
        ++inside;
        bool same = true;
        for (int j = 0; j < 3; ++j)
            for (int k = 0; k < 3; ++k)
                if (m.triangles[t][j] == m.triangles[u][k] &&
                    glm::distance(m.uvs[size_t(t) * 3 + j], m.uvs[size_t(u) * 3 + k]) > 1e-6f)
                    same = false;
        whole += same;
    }
    std::printf("  selection: %zu of %zu quads whole\n", whole, inside);
    CHECK(inside > 1000);
    CHECK(whole + inside / 500 >= inside);
}
