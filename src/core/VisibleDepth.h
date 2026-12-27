// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Visible only on big brushes: which points of a brush's region are surely not covered along the view, from one map of the nearest surface
// over the region, instead of a ray for each (5.5 s at the press on 28 million triangles). A cell holds a depth no farther than anything of
// the mesh that touches it, so a point the map calls clear is clear; about the rest (points under something, near an edge) it says how far
// their rays need to look, and they get them (visibleAlong). The set is the rays' own.
#pragma once

#include <glm/glm.hpp>

#include <cstdint>
#include <span>
#include <vector>

namespace sf {

struct Mesh;

class VisibleDepth {
public:
    // The map over the points `verts`, seen along `view` (away from the camera, unit) from `eye`, or in parallel (eye null).
    // False: something of the mesh lies too near the eye's own plane to be sure of anything.
    bool build(const Mesh& mesh, std::span<const uint32_t> verts, const glm::vec3& view, const glm::vec3* eye);
    // Nothing of the mesh lies farther than `lift` in front of `x` on its way to the camera.
    bool surelyClear(const glm::vec3& x, float lift) const;
    // How far along its ray (visibleAlong's: from `lift` in front of `x` to the camera and on) anything can lie: no farther than the nearest of its cell.
    float reach(const glm::vec3& x, float lift) const;

private:
    static constexpr int kSize = 1024;
    glm::vec3 place(const glm::vec3& p) const; // x, y on the view plane, the depth along the view
    // Calls cell(index, nearest depth) for each cell the face touches. False: it passes through the camera's plane beside the region.
    template <typename Cell> bool cells(const Mesh& mesh, uint32_t t, const Cell& cell) const;
    std::vector<float> near_;                  // kSize x kSize
    glm::vec3 eye_{0.0f}, view_{0.0f}, right_{0.0f}, up_{0.0f};
    glm::vec2 lo_{0.0f}, scale_{1.0f};
    float farOut_ = 0.0f, finest_ = 0.0f; // (the region's largest coordinate on the view plane; cells a unit)
    float off_ = 0.0f;                     // (what the floats of a ray from the region can be off by, sideways, in the mesh's own units)
    bool perspective_ = false;
};

} // namespace sf
