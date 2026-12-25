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
#include <cassert>
#include <cmath>
#include <limits>

namespace sf {

struct RayTriangleHit {
    float t = 0.0f, u = 0.0f, v = 0.0f; // (the distance in lengths of `dir`; the place is a + u * (b - a) + v * (c - a))
};

// The same in doubles (BVH.cpp). A ray on the edge itself, to the rounding of doubles, meets both faces: never neither.
bool rayTriangleExact(const glm::vec3& origin, const glm::vec3& dir, const glm::vec3& a, const glm::vec3& b, const glm::vec3& c, RayTriangleHit& hit);

// The most the test's sums can be off in floats for any face within a box, so once a leaf: each product and sum rounds by at most 2^-24 of the lengths'
// product, sixteen for all of them. A face's edges are no longer than the box's diagonal, a corner no farther from the eye than the box's farthest one.
struct RayRounding {
    float side, along; // (of u, v and the determinant; of the distance)

    RayRounding(const glm::vec3& origin, float dirLength, const glm::vec3& min, const glm::vec3& max) {
        const glm::vec3 size = max - min, corner = glm::max(glm::abs(min - origin), glm::abs(max - origin));
        const float n = glm::dot(size, size), edge = std::sqrt(n), reach = 0x1p-20f * std::sqrt(glm::dot(corner, corner) + 2.0f * n) * edge;
        side = dirLength * reach + std::numeric_limits<float>::min(); // (never 0: lengths too small for floats are worked out in doubles)
        along = reach * edge + std::numeric_limits<float>::min();
    }
};

enum class RayAnswer { Beside, Met, Unsure };

inline RayAnswer rayTriangleFloats(const glm::vec3& origin, const glm::vec3& dir, const RayRounding& off, const glm::vec3& a, const glm::vec3& b, const glm::vec3& c, RayTriangleHit& hit) {
    const glm::vec3 e1 = b - a, e2 = c - a;
    const glm::vec3 p = glm::cross(dir, e2), s = origin - a;
    const float det = glm::dot(e1, p), us = glm::dot(s, p);
    const float size = std::abs(det), un = det < 0.0f ? -us : us; // (un / size = u)
    if (un < -off.side || un > size + 2.0f * off.side) return RayAnswer::Beside;
    const glm::vec3 q = glm::cross(s, e1);
    const float vs = glm::dot(dir, q), vn = det < 0.0f ? -vs : vs, rest = size - un - vn;
    if (vn < -off.side || rest < -3.5f * off.side) return RayAnswer::Beside;
    const float ts = glm::dot(e2, q);
    // Clearly inside, and the distance within an eighth of an edge (a face seen from the side stretches its error), and clearly before or behind the eye.
    if (un > off.side && vn > off.side && rest > 3.5f * off.side && size > 16.0f * off.side && std::abs(ts) > off.along) {
        const float inv = 1.0f / det;
        hit.u = us * inv, hit.v = vs * inv, hit.t = ts * inv;
        return RayAnswer::Met;
    }
    return RayAnswer::Unsure;
}
inline bool rayTriangle(const glm::vec3& origin, const glm::vec3& dir, const glm::vec3& a, const glm::vec3& b, const glm::vec3& c, RayTriangleHit& hit) {
    const RayAnswer floats = rayTriangleFloats(origin, dir, RayRounding(origin, glm::length(dir), glm::min(a, glm::min(b, c)), glm::max(a, glm::max(b, c))), a, b, c, hit);
    return floats == RayAnswer::Unsure ? rayTriangleExact(origin, dir, a, b, c, hit) : floats == RayAnswer::Met;
}
// For the faces of a leaf, `off` from its box: that only sieves. What it leaves open the face's own bound decides, no wider in any part: so the answer, to the
// bit, is the ray's and the face's alone, whatever else lies in the leaf.
inline bool rayTriangle(const glm::vec3& origin, const glm::vec3& dir, const RayRounding& off, const glm::vec3& a, const glm::vec3& b, const glm::vec3& c, RayTriangleHit& hit) {
    const RayAnswer floats = rayTriangleFloats(origin, dir, off, a, b, c, hit);
    return floats == RayAnswer::Unsure ? rayTriangle(origin, dir, a, b, c, hit) : floats == RayAnswer::Met;
}

// Whether a face shows its back to a ray, by the normal a RayHit gives; one without area doesn't.
inline bool looksAway(const glm::vec3& a, const glm::vec3& b, const glm::vec3& c, const glm::vec3& dir) { return glm::dot(glm::cross(b - a, c - a), dir) > 0.0f; }

// The same ray against boxes. The crossings round too: the far one is taken a hair farther, so that a box touched at its very corner is not passed over.
// Which side of a box is the near one is the ray's own matter, so all of that is settled once a ray.
struct RaySlabs {
    glm::vec3 nearOrigin, farOrigin, nearInv, farInv;
    glm::bvec3 back; // (it runs towards min there)

    RaySlabs(const glm::vec3& from, const glm::vec3& dir) : nearOrigin(from), farOrigin(from) {
        for (int i = 0; i < 3; ++i) {
            const bool zero = std::abs(dir[i]) < 1e-20f; // (no 0 * inf = NaN)
            back[i] = std::signbit(dir[i]);
            nearInv[i] = 1.0f / (zero ? std::copysign(1e-20f, dir[i]) : dir[i]);
            farInv[i] = nearInv[i] * (1.0f + 5.0f * 0x1p-23f);
            // Such a ray runs along the box's sides there: in one of them (the origin exactly at its min or max) it is inside, and never leaves.
            if (zero) {
                const float hair = std::copysign(std::max(1e-10f, std::abs(from[i]) * 0x1p-22f), dir[i]);
                nearOrigin[i] += hair, farOrigin[i] -= hair;
            }
        }
    }
    // The same hair on the end of a search, for `to` and `tMax` below: a box that begins just at the best face so far may hold another at the same distance.
    static float farther(float t) { return t * (1.0f + 5.0f * 0x1p-23f); }
    // Where the ray enters and leaves the box within [from, to], from >= 0: enter > leave where it passes by.
    void cross(const glm::vec3& min, const glm::vec3& max, float from, float to, float& enter, float& leave) const {
        assert(from >= 0.0f);
        const glm::vec3 in(back.x ? max.x : min.x, back.y ? max.y : min.y, back.z ? max.z : min.z), out(back.x ? min.x : max.x, back.y ? min.y : max.y, back.z ? min.z : max.z);
        const glm::vec3 lo = (in - nearOrigin) * nearInv, hi = (out - farOrigin) * farInv;
        enter = std::max(std::max(lo.x, lo.y), std::max(lo.z, from));
        leave = std::min(std::min(hi.x, hi.y), std::min(hi.z, to));
    }
    bool meets(const glm::vec3& min, const glm::vec3& max, float tMax) const {
        float enter, leave;
        cross(min, max, 0.0f, tMax, enter, leave);
        return enter <= leave;
    }
    // Where it enters, from the origin up to tMax; negative: not at all.
    float enters(const glm::vec3& min, const glm::vec3& max, float tMax) const {
        float enter, leave;
        cross(min, max, 0.0f, tMax, enter, leave);
        return enter <= leave ? enter : -1.0f;
    }
};

} // namespace sf
