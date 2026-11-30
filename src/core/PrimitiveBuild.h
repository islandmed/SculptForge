// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The mesh builder the parametric primitives share (core/PrimitiveKit.cpp, core/PrimitivePack.cpp): points, rings
// around +Y, triangles and quads wound to face a given outward direction, caps. Internal to those two files.
#pragma once

#include "core/Mesh.h"
#include "core/PrimitiveKit.h"

#include <glm/glm.hpp>

#include <algorithm>
#include <cmath>
#include <numbers>
#include <string>
#include <vector>

namespace sf::primitive_detail {

inline constexpr float kTau = 2.0f * std::numbers::pi_v<float>;

// Builds a mesh of rings around +Y: shared indices, quads as pairs, every face wound to face `outward`.
struct Lathe {
    Mesh m;

    uint32_t point(const glm::vec3& p) {
        m.positions.push_back(p);
        return uint32_t(m.positions.size() - 1);
    }
    // n vertices on the circle of `radius` at height y; returns the first index.
    uint32_t ring(int n, float radius, float y) {
        const uint32_t first = uint32_t(m.positions.size());
        for (int i = 0; i < n; ++i) {
            const float a = kTau * float(i) / float(n);
            m.positions.push_back({radius * std::cos(a), y, -radius * std::sin(a)});
        }
        return first;
    }
    void tri(uint32_t a, uint32_t b, uint32_t c, uint32_t group, const glm::vec3& outward) {
        const glm::vec3 n = glm::cross(m.positions[b] - m.positions[a], m.positions[c] - m.positions[a]);
        if (glm::dot(n, outward) < 0.0f) std::swap(b, c);
        m.triangles.push_back({a, b, c});
        m.facegroups.push_back(group);
    }
    // The quad a b c d (around its edge), split on a-c, wound to face `outward`.
    void quad(uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t group, const glm::vec3& outward) {
        const glm::vec3 n = glm::cross(m.positions[c] - m.positions[a], m.positions[d] - m.positions[b]);
        if (glm::dot(n, outward) < 0.0f) std::swap(b, d);
        const uint32_t t = uint32_t(m.triangles.size());
        m.triangles.push_back({a, b, c});
        m.triangles.push_back({a, c, d});
        m.facegroups.push_back(group);
        m.facegroups.push_back(group);
        m.pairQuad(t, t + 1);
    }
    // The quad a b c d as given (its winding already known: a tube's, from its frames), split on a-c.
    void quadAsIs(uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t group) {
        const uint32_t t = uint32_t(m.triangles.size());
        m.triangles.push_back({a, b, c});
        m.triangles.push_back({a, c, d});
        m.facegroups.push_back(group);
        m.facegroups.push_back(group);
        m.pairQuad(t, t + 1);
    }
    glm::vec3 radial(uint32_t v) const { return glm::normalize(glm::vec3(m.positions[v].x, 0.0f, m.positions[v].z) + glm::vec3(1e-9f, 0.0f, 0.0f)); }
    // Quads between two rings of n (the side of a shape), facing out from the axis (or in, for a pipe's inside).
    void join(uint32_t ra, uint32_t rb, int n, uint32_t group, bool inward = false) {
        for (int i = 0; i < n; ++i) {
            const uint32_t i1 = uint32_t((i + 1) % n);
            const glm::vec3 out = (inward ? -1.0f : 1.0f) * radial(ra + uint32_t(i));
            quad(ra + uint32_t(i), ra + i1, rb + i1, rb + uint32_t(i), group, out);
        }
    }
    // A fan from ring `r` to the point `c`, facing `outward` (a pole, or the centre of a cap).
    void fan(uint32_t r, int n, uint32_t c, uint32_t group, const glm::vec3& outward) {
        for (int i = 0; i < n; ++i) tri(c, r + uint32_t(i), r + uint32_t((i + 1) % n), group, outward);
    }
    // A flat cap on ring `rim` (n vertices at `radius`, height y) facing `up` (+Y or -Y): `caps` rings (1 = a fan
    // only), or an all-quad grid (n a multiple of 4).
    void cap(uint32_t rim, int n, float radius, float y, int caps, bool grid, uint32_t group, const glm::vec3& up) {
        if (caps <= 0) return;
        if (grid && n % 4 == 0 && n >= 4) {
            gridCap(rim, n, radius, y, group, up);
            return;
        }
        uint32_t outer = rim;
        for (int k = caps - 1; k >= 1; --k) {
            const uint32_t inner = ring(n, radius * float(k) / float(caps), y);
            for (int i = 0; i < n; ++i) {
                const uint32_t i1 = uint32_t((i + 1) % n);
                quad(outer + uint32_t(i), outer + i1, inner + i1, inner + uint32_t(i), group, up);
            }
            outer = inner;
        }
        fan(outer, n, point({0.0f, y, 0.0f}), group, up);
    }
    // The grid cap: a (k+1)^2 grid on the square, its boundary the rim's n = 4k vertices (shared, so the cap is
    // welded to the side), every inner point on the circle of its square's "radius", at the angle of its place
    // along that square's perimeter. All quads, no pole.
    void gridCap(uint32_t rim, int n, float radius, float y, uint32_t group, const glm::vec3& up) {
        const int k = n / 4;
        // Perimeter index (0..n) of the boundary point (u, v) in grid steps, counter to the rim's order where needed
        // (the rim runs with increasing angle; the perimeter does too: side u=+1 up, v=+1 leftwards, u=-1 down, v=-1 right).
        auto perimeter = [k](float u, float v) -> float { // (u, v) on the square's boundary, by its biggest coordinate
            const float au = std::abs(u), av = std::abs(v);
            if (u >= av) return (std::clamp(v, -1.0f, 1.0f) + 1.0f) * 0.5f * float(k);
            if (v >= au) return float(k) + (1.0f - std::clamp(u, -1.0f, 1.0f)) * 0.5f * float(k);
            if (-u >= av) return 2.0f * float(k) + (1.0f - std::clamp(v, -1.0f, 1.0f)) * 0.5f * float(k);
            return 3.0f * float(k) + (std::clamp(u, -1.0f, 1.0f) + 1.0f) * 0.5f * float(k);
        };
        // The rim's vertex i sits at angle i / n of a turn (the ring's x = cos, z = -sin): the perimeter angle
        // places inner points the same way, so the boundary matches the ring exactly.
        auto at = [&](float s, float t) {
            const float a = kTau * t / float(n);
            return glm::vec3(s * radius * std::cos(a), y, -s * radius * std::sin(a));
        };
        std::vector<uint32_t> idx(size_t((k + 1) * (k + 1)));
        for (int j = 0; j <= k; ++j)
            for (int i = 0; i <= k; ++i) {
                const float u = 2.0f * float(i) / float(k) - 1.0f, v = 2.0f * float(j) / float(k) - 1.0f;
                const float s = std::max(std::abs(u), std::abs(v));
                uint32_t id;
                if (s >= 1.0f - 1e-6f) id = rim + uint32_t(std::lround(perimeter(u, v))) % uint32_t(n);
                else if (s < 1e-6f) id = point({0.0f, y, 0.0f});
                else id = point(at(s, perimeter(u / s, v / s)));
                idx[size_t(j * (k + 1) + i)] = id;
            }
        for (int j = 0; j < k; ++j)
            for (int i = 0; i < k; ++i) {
                const uint32_t a = idx[size_t(j * (k + 1) + i)], b = idx[size_t(j * (k + 1) + i + 1)];
                const uint32_t c = idx[size_t((j + 1) * (k + 1) + i + 1)], d = idx[size_t((j + 1) * (k + 1) + i)];
                quad(a, b, c, d, group, up);
            }
    }
    Mesh finish() {
        if (m.hasQuads()) m.quadPartners.resize(m.triangles.size(), Mesh::kNoQuad);
        m.rebuildTopology();
        m.recomputeAllNormals();
        return std::move(m);
    }
};

inline const glm::vec3 kUp(0.0f, 1.0f, 0.0f), kDown(0.0f, -1.0f, 0.0f);

// The pack's kinds (core/PrimitivePack.cpp): whether `type` is one, its settings, ranges and mesh (around the origin,
// axis +Y, topology and normals built; makePrimitive turns and places it).
bool isPackType(const std::string& type);
const char* packLabel(const std::string& type);
std::vector<PrimitiveGroup> packGroups(); // the Append menu's sections for the pack, in menu order
void packDefaults(PrimitiveSpec& s, bool lowPoly);
PrimitiveControls packControls(const std::string& type);
void clampPack(PrimitiveSpec& s);
Mesh makePack(const PrimitiveSpec& s);

} // namespace sf::primitive_detail
