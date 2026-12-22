// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The grab brushes that are more than a drag (Bend, Rigid Carry), the Drift slide every sculpt brush can add, and
// Edge reach (a press just outside the outline still grabs the edge). Bend and Carry run through the Move grab
// (Sculptor::beginGrab / grab): every vertex is placed from where it stood at the press by the whole drag so far, so
// the result does not depend on how many pointer samples there were.
#pragma once

#include "core/BVH.h"

#include <glm/glm.hpp>

#include <array>
#include <functional>

namespace sf {

// Drift: the extra slide of a vertex the brush moved by `d`: `amount` times |d| along `dir` (unit), laid on the
// tangent plane of its normal `n`, so it slides over the surface, never through it.
inline glm::vec3 driftSlide(const glm::vec3& d, const glm::vec3& n, const glm::vec3& dir, float amount) {
    return (dir - n * glm::dot(dir, n)) * (amount * glm::length(d));
}

// Bend's deformer: the straight line through `pivot` along `axisDir` (unit, towards the part that moves) is turned by
// `angle` about `turnAxis`, the turn spread smoothly over `length` centred on the pivot. Behind the spread nothing
// moves; past it everything moves rigidly. With keepThickness the line keeps its length and every cross-section its
// size (an arc), else each point just swings about the pivot.
struct BendCurve {
    glm::vec3 pivot{0.0f}, along{1.0f, 0.0f, 0.0f}, turnAxis{0.0f, 0.0f, 1.0f};
    float angle = 0.0f, length = 0.1f;
    bool keepThickness = true;
    static constexpr int kSteps = 64;
    std::array<glm::vec3, kSteps + 1> line{}; // the bent centre line over the spread (build)
    void build();
    glm::vec3 apply(const glm::vec3& x) const; // where `x` goes
};

// Edge reach: the surface point a press at the screen offset (0, 0) that missed the model takes: the nearest one within
// `reachPx` pixels. `cast(offset)` casts the ray through the pointer moved by `offset` pixels. Sets `offset` (just
// inside the outline) and `hit`; false when nothing is within reach.
bool edgeReachSearch(const std::function<bool(glm::vec2, RayHit&)>& cast, float reachPx, glm::vec2& offset, RayHit& hit);

} // namespace sf
