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
#include "core/StarterMeshes.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <unordered_map>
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

TEST(smooth_invariant_full_strength_does_not_tear_the_heads_ears) {
    // The starting head is solid on average and thin at its ears. Full strength along an ear with a big brush, stroke after stroke,
    // must not fold it over (the wider step once shredded the rim: the two layers there shared its cells).
    const StarterMesh* head = findStarterMesh("human-head");
    CHECK(head != nullptr);
    Document d;
    std::string error;
    CHECK(loadStarterMesh(*head, d, -1, error));
    d.bvh.build(d.mesh);
    const auto folded = [&] {
        std::vector<glm::vec3> face(d.mesh.triangles.size());
        for (size_t t = 0; t < face.size(); ++t) {
            const auto& f = d.mesh.triangles[t];
            const glm::vec3 n = glm::cross(d.mesh.positions[f[1]] - d.mesh.positions[f[0]], d.mesh.positions[f[2]] - d.mesh.positions[f[0]]);
            face[t] = glm::length(n) > 0.0f ? glm::normalize(n) : glm::vec3(0.0f);
        }
        std::unordered_map<uint64_t, uint32_t> open;
        size_t count = 0;
        for (uint32_t t = 0; t < face.size(); ++t)
            for (int e = 0; e < 3; ++e) {
                const uint32_t a = d.mesh.triangles[t][e], b = d.mesh.triangles[t][(e + 1) % 3];
                const auto [it, first] = open.try_emplace(uint64_t(std::min(a, b)) << 32 | std::max(a, b), t);
                if (!first) count += glm::dot(face[t], face[it->second]) < -0.5f;
            }
        return count;
    };
    // The ear: the outermost point to +x at the head's middle height.
    const auto box = d.mesh.bounds();
    const glm::vec3 size = box.extent();
    glm::vec3 ear(-1e9f);
    for (const glm::vec3& v : d.mesh.positions)
        if (std::abs(v.y - box.center().y) < 0.12f * size.y && v.x > ear.x) ear = v;
    const size_t was = folded();
    for (float radius : {0.05f, 0.08f}) // (of the head's diagonal)
        for (int stroke = 0; stroke < 4; ++stroke) {
            CHECK(d.sculptor.beginStroke(d.mesh, "Smooth"));
            const float across = stroke % 2 ? 0.03f : -0.03f;
            for (int i = 0; i <= 10; ++i) {
                const float u = float(i) / 10.0f - 0.5f;
                DabParams p;
                p.center = ear + glm::vec3(0.0f, -u * 0.14f * size.y, across * u * size.z);
                p.viewDir = glm::vec3(-1, 0, 0);
                p.radius = radius * glm::length(size);
                p.strength = 1.0f;
                d.sculptor.dab(d.mesh, d.bvh, BrushType::Smooth, p, kNoSym);
            }
            d.undo.push(d.sculptor.endStroke());
            std::printf("  head ear radius %.2f stroke %d: folded edges %zu (was %zu)\n", radius, stroke + 1, folded(), was);
            std::fflush(stdout);
            CHECK(folded() <= was + 16); // (the fine step alone folds 11 here; the wider step without its fade, over 40)
        }
}

// Edges where the two faces turn more than 120 degrees from each other.
size_t foldedEdges(const Mesh& m) {
    std::unordered_map<uint64_t, glm::vec3> open;
    size_t count = 0;
    for (const glm::uvec3& f : m.triangles) {
        glm::vec3 n = glm::cross(m.positions[f[1]] - m.positions[f[0]], m.positions[f[2]] - m.positions[f[0]]);
        n = glm::length(n) > 0.0f ? glm::normalize(n) : glm::vec3(0.0f);
        for (int e = 0; e < 3; ++e) {
            const uint32_t a = f[e], b = f[(e + 1) % 3];
            const auto [it, first] = open.try_emplace(uint64_t(std::min(a, b)) << 32 | std::max(a, b), n);
            if (!first) count += glm::dot(n, it->second) < -0.5f;
        }
    }
    return count;
}

TEST(smooth_invariant_full_strength_does_not_fold_a_thin_plate) {
    // A dense square plate with a tight rim, thinner than the wider step's reach: strokes over its face and across the rim.
    for (float thick : {0.03f, 0.08f})
        for (float radius : {0.2f, 0.4f}) {
            Mesh m = makeIcosphere(7);
            for (glm::vec3& v : m.positions)
                v = {std::copysign(std::sqrt(std::abs(v.x)), v.x), std::copysign(std::sqrt(std::abs(v.y)), v.y), v.z * 0.5f * thick};
            Document d = makeDoc(std::move(m));
            d.mesh.recomputeAllNormals();
            const size_t was = foldedEdges(d.mesh);
            for (int stroke = 0; stroke < 3; ++stroke) {
                CHECK(d.sculptor.beginStroke(d.mesh, "Smooth"));
                for (int i = 0; i <= 12; ++i) {
                    DabParams p;
                    p.center = {0.4f + 0.06f * float(i), 0.1f * float(stroke), 0.5f * thick};
                    p.viewDir = {0, 0, -1};
                    p.radius = radius;
                    p.strength = 1.0f;
                    d.sculptor.dab(d.mesh, d.bvh, BrushType::Smooth, p, kNoSym);
                }
                d.undo.push(d.sculptor.endStroke());
            }
            std::printf("  plate %.2f thick r %.2f: folded edges %zu (was %zu)\n", thick, radius, foldedEdges(d.mesh), was);
            std::fflush(stdout);
            CHECK(foldedEdges(d.mesh) <= was + 2);
        }
}

TEST(smooth_invariant_full_strength_reaches_a_solid_form_that_shares_its_part_with_thin_sheets) {
    // A figure's cloth makes its Part thin on average; the bumps on its solid forms must still go.
    Mesh m = bumpy(7, 0.15f);
    Mesh sheet = makeIcosphere(6);
    const uint32_t base = uint32_t(m.positions.size());
    for (const glm::vec3& v : sheet.positions) m.positions.push_back({2.0f * v.x, 2.0f * v.y, 0.01f * v.z - 1.6f});
    for (const glm::uvec3& t : sheet.triangles) m.triangles.push_back(t + glm::uvec3(base));
    Document d = makeDoc(std::move(m));
    d.mesh.recomputeAllNormals();
    const double was = detail(d.mesh, kCentre, 0.45f * 0.35f);
    CHECK(d.sculptor.beginStroke(d.mesh, "Smooth"));
    for (int i = 0; i < 3; ++i) d.sculptor.dab(d.mesh, d.bvh, BrushType::Smooth, dabAt(0.35f, 1.0f), kNoSym);
    d.undo.push(d.sculptor.endStroke());
    const double left = detail(d.mesh, kCentre, 0.45f * 0.35f) / was;
    std::printf("  solid form beside thin sheets: detail left %.2f\n", left);
    std::fflush(stdout);
    CHECK(left < 0.3);
}
