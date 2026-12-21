// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Smooth at full strength (member report: "at max strength it still won't smooth out detail"). The step on a dense mesh reaches
// about a fiftieth of the model's size whatever the brush and the strength, so detail a little wider barely moved: one dab took
// a sixth of a ripple 0.15 of a radius long, and three dabs under half. The promises: at full strength, detail under the brush
// is flattened in two or three dabs, at every density, with Dynamic topology on and off; the form under it stays; and at half
// strength (the default) and under, a dab does what it did.
#include "TestHarness.h"

#include "core/Primitives.h"
#include "core/Sculpt.h"

#include <array>
#include <cmath>
#include <cstdio>
#include <vector>

using namespace sf;

namespace {

constexpr Symmetry kNoSym{false, false, false};

// RMS of the radius about its best quadratic (the form) over the vertices within `reach` of `centre`: the detail left.
double detail(const Mesh& m, const glm::vec3& centre, float reach) {
    const glm::vec3 n = glm::normalize(centre);
    const glm::vec3 t = glm::normalize(glm::cross(n, glm::vec3(0, 1, 0))), b = glm::cross(n, t);
    double A[6][7] = {};
    std::vector<std::array<double, 3>> points;
    for (const glm::vec3& v : m.positions) {
        if (glm::distance(v, centre) > reach) continue;
        const double x = glm::dot(v - centre, t) / reach, y = glm::dot(v - centre, b) / reach, h = glm::length(v) - 1.0;
        points.push_back({x, y, h});
        const double f[6] = {1, x, y, x * x, x * y, y * y};
        for (int i = 0; i < 6; ++i) {
            for (int j = 0; j < 6; ++j) A[i][j] += f[i] * f[j];
            A[i][6] += f[i] * h;
        }
    }
    if (points.size() < 12) return 0.0;
    for (int i = 0; i < 6; ++i)
        for (int k = i + 1; k < 6; ++k) {
            const double q = A[k][i] / A[i][i];
            for (int j = i; j < 7; ++j) A[k][j] -= q * A[i][j];
        }
    double c[6];
    for (int i = 5; i >= 0; --i) {
        double s = A[i][6];
        for (int j = i + 1; j < 6; ++j) s -= A[i][j] * c[j];
        c[i] = s / A[i][i];
    }
    double sum = 0.0;
    for (const auto& p : points) {
        const double x = p[0], y = p[1];
        const double e = p[2] - (c[0] + c[1] * x + c[2] * y + c[3] * x * x + c[4] * x * y + c[5] * y * y);
        sum += e * e;
    }
    return std::sqrt(sum / double(points.size()));
}

// A unit sphere with bumps of this wavelength, 0.08 of it high.
Mesh bumpy(int subdivisions, float wave) {
    Mesh m = makeIcosphere(subdivisions);
    const float k = 6.2831853f / wave;
    for (glm::vec3& v : m.positions) v *= 1.0f + 0.128f * wave * std::sin(k * v.x) * std::sin(k * v.y + 0.7f);
    return m;
}

const glm::vec3 kCentre = glm::normalize(glm::vec3(0.1f, 0.05f, 1.0f));

DabParams dabAt(float radius, float strength) {
    DabParams p;
    p.center = kCentre;
    p.viewDir = -kCentre;
    p.radius = radius;
    p.strength = strength;
    return p;
}

// The share of the detail left in the middle of the brush after each of three dabs.
std::array<double, 3> left(int subdivisions, float wave, float radius, float strength, bool dynamic) {
    Document d = makeDoc(bumpy(subdivisions, wave));
    d.mesh.recomputeAllNormals();
    d.sculptor.dyntopo.enabled = dynamic;
    const float reach = 0.45f * radius;
    const double was = detail(d.mesh, kCentre, reach);
    CHECK(was > 0.0);
    std::array<double, 3> out{};
    CHECK(d.sculptor.beginStroke(d.mesh, "Smooth"));
    for (int i = 0; i < 3; ++i) {
        d.sculptor.dab(d.mesh, d.bvh, BrushType::Smooth, dabAt(radius, strength), kNoSym);
        out[size_t(i)] = detail(d.mesh, kCentre, reach) / was;
    }
    d.undo.push(d.sculptor.endStroke());
    std::printf("  ico%d %s r %.2f wave %.2f strength %.2f: detail left %.2f %.2f %.2f\n", subdivisions,
                dynamic ? "Dynamic" : "plain", radius, wave, strength, out[0], out[1], out[2]);
    std::fflush(stdout);
    return out;
}

} // namespace

TEST(smooth_invariant_full_strength_flattens_detail_in_three_dabs) {
    for (bool dynamic : {false, true})
        for (int sub : {6, 7, 8})
            for (float radius : {0.2f, 0.35f})
                for (float wave : {0.04f, 0.1f, 0.15f}) {
                    if (radius < 0.3f && wave > 0.12f) continue; // (bumps as wide as that small brush are form, not detail)
                    const std::array<double, 3> r = left(sub, wave, radius, 1.0f, dynamic);
                    CHECK(r[1] < 0.45);
                    CHECK(r[2] < 0.3);
                }
}

TEST(smooth_invariant_half_strength_leaves_wider_detail_as_before) {
    // At the default Intensity the wider step does not run: the ripple full strength takes out in three dabs mostly stays.
    for (int sub : {7, 8}) CHECK(left(sub, 0.15f, 0.35f, 0.5f, false)[2] > 0.6);
}

TEST(smooth_invariant_full_strength_keeps_the_form_under_the_detail) {
    // A clean sphere and a broad swell (wider than the brush) under three full dabs: they stay.
    for (int sub : {6, 8}) {
        Mesh m = makeIcosphere(sub);
        for (glm::vec3& v : m.positions) {
            const float u = glm::distance(v, kCentre) / 0.6f;
            if (u < 1.0f) v *= 1.0f + 0.05f * (1.0f - u * u) * (1.0f - u * u);
        }
        Document d = makeDoc(std::move(m));
        d.mesh.recomputeAllNormals();
        const std::vector<glm::vec3> before = d.mesh.positions;
        CHECK(d.sculptor.beginStroke(d.mesh, "Smooth"));
        for (int i = 0; i < 3; ++i) d.sculptor.dab(d.mesh, d.bvh, BrushType::Smooth, dabAt(0.25f, 1.0f), kNoSym);
        d.undo.push(d.sculptor.endStroke());
        float most = 0.0f;
        for (uint32_t v = 0; v < d.mesh.vertexCount(); ++v) most = std::max(most, glm::distance(before[v], d.mesh.positions[v]));
        std::printf("  ico%d broad swell: most a vertex moved %.5f of the radius\n", sub, most);
        std::fflush(stdout);
        CHECK(most < 0.006f); // (the swell is 0.05 high)
        // ...and one undo puts every vertex back, the two steps of a dab being one change.
        d.undo.undo(d.mesh, d.bvh);
        bool back = true;
        for (uint32_t v = 0; v < d.mesh.vertexCount(); ++v) back = back && d.mesh.positions[v] == before[v];
        CHECK(back);
    }
}
