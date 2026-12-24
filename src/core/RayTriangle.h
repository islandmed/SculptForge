// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// A ray against one triangle, two-sided (Moller-Trumbore): the one test of every search along a ray (core/BVH, core/RayBvh, core/SurfaceQuery,
// core/Micro). In floats, wherever floats can tell. Two faces beside an edge are each asked for themselves, and with the eye far away the rounding
// is as wide as a face seen from the side: near the shared edge both said no, and the ray went through a closed surface to whatever lies behind it.
// So each answer comes with the most its rounding can be (from the numbers themselves: the distance to the eye, the edges, the determinant), and
// where that could turn it, or put the distance off by more than a small part of the face, it is worked out in doubles.
#pragma once

#include <glm/glm.hpp>

#include <algorithm>
#include <cmath>

namespace sf {

struct RayTriangleHit {
    float t = 0.0f, u = 0.0f, v = 0.0f; // (the distance in lengths of `dir`; the place is a + u * (b - a) + v * (c - a))
};

// The same in doubles (BVH.cpp). A ray on the edge itself, to the rounding of doubles, meets both faces: never neither.
bool rayTriangleExact(const glm::vec3& origin, const glm::vec3& dir, const glm::vec3& a, const glm::vec3& b, const glm::vec3& c, RayTriangleHit& hit);

inline bool rayTriangle(const glm::vec3& origin, const glm::vec3& dir, const glm::vec3& a, const glm::vec3& b, const glm::vec3& c, RayTriangleHit& hit) {
    const glm::vec3 e1 = b - a, e2 = c - a;
    const glm::vec3 p = glm::cross(dir, e2), s = origin - a;
    const float det = glm::dot(e1, p), us = glm::dot(s, p);
    const float size = std::abs(det), un = det < 0.0f ? -us : us; // (un / size = u)
    // The most `un` can be off, squared: each of the products and sums rounds by at most 2^-24 of the lengths' product, sixteen for all of them.
    constexpr float kRound = 16.0f * 16.0f * 0x1p-48f;
    const float n1 = glm::dot(e1, e1), n2 = glm::dot(e2, e2), k = kRound * glm::dot(dir, dir) * (glm::dot(s, s) + n1 + n2);
    const float offU = k * n2;
    if (un < 0.0f) {
        if (un * un > offU) return false;
    } else if (un > size && (un - size) * (un - size) > 4.0f * offU) {
        return false;
    }
    const glm::vec3 q = glm::cross(s, e1);
    const float vs = glm::dot(dir, q), vn = det < 0.0f ? -vs : vs, rest = size - un - vn, offV = k * n1;
    if (vn < 0.0f && vn * vn > offV) return false;
    const float offRest = 6.0f * (offU + offV);
    if (rest < 0.0f && rest * rest > offRest) return false;
    const float ts = glm::dot(e2, q);
    // Clearly inside, and the distance within an eighth of the shorter edge (a face seen from the side stretches its error), and clearly before or behind the eye.
    if (un > 0.0f && un * un > offU && vn > 0.0f && vn * vn > offV && rest > 0.0f && rest * rest > offRest && size * size > 256.0f * k * std::max(n1, n2) &&
        ts * ts > kRound * (glm::dot(s, s) + n1 + n2) * n1 * n2) {
        const float inv = 1.0f / det;
        hit.u = us * inv, hit.v = vs * inv, hit.t = ts * inv;
        return true;
    }
    return rayTriangleExact(origin, dir, a, b, c, hit);
}

// The same ray against boxes. The crossings round too: the far one is taken a hair farther, so that a box touched at its very corner is not passed over.
struct RaySlabs {
    glm::vec3 origin, inv, along{0.0f};
    bool flat = false; // (some part of the direction is 0)

    RaySlabs(const glm::vec3& from, const glm::vec3& dir) : origin(from) {
        for (int i = 0; i < 3; ++i) {
            const bool zero = std::abs(dir[i]) < 1e-20f; // (no 0 * inf = NaN)
            inv[i] = 1.0f / (zero ? std::copysign(1e-20f, dir[i]) : dir[i]);
            // Such a ray runs along the box's sides there: in one of them (the origin exactly at its min or max) it is inside, and never leaves.
            if (zero) along[i] = 1e10f, flat = true;
        }
    }
    // Where the ray enters and leaves the box within [from, to]: enter > leave where it passes by.
    void cross(const glm::vec3& min, const glm::vec3& max, float from, float to, float& enter, float& leave) const {
        const glm::vec3 t0 = (min - origin) * inv, t1 = (max - origin) * inv;
        glm::vec3 lo = glm::min(t0, t1), hi = glm::max(t0, t1);
        if (flat) lo -= along, hi += along;
        enter = std::max(std::max(lo.x, lo.y), std::max(lo.z, from));
        leave = std::min(std::min(hi.x, hi.y), std::min(hi.z, to));
        leave += std::abs(leave) * 5e-7f;
    }
    // Where it enters, from the origin up to tMax; negative: not at all.
    float enters(const glm::vec3& min, const glm::vec3& max, float tMax) const {
        float enter, leave;
        cross(min, max, 0.0f, tMax, enter, leave);
        return enter <= leave ? enter : -1.0f;
    }
};

} // namespace sf
