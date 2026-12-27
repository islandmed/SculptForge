// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// A whole drag of an elastic brush (Elastic Grab, Twist, Scale: core/Kelvinlet.h) as one list of steps, for the graphics card and the
// mesh alike. The steps are cut by the pen's way, not by frames, so a drag's shape does not depend on the frame rate. A point goes through
// the list from where it stood at the press, by its own fixed weight (mask, hidden faces, the falloff options), and carries the derivative
// of its way along, which turns its normal (elasticNormal). The card draws that while the pen is down; the mesh takes the same list once,
// when it lifts. Renderer.cpp's vertex shader has the same arithmetic: keep the two in step.
#pragma once

#include "core/Kelvinlet.h"

#include <glm/glm.hpp>

#include <vector>

namespace sf {

struct ElasticPiece {
    glm::vec3 center{0.0f}; // where the load stands when the piece begins
    glm::vec3 delta{0.0f};  // Grab: how far the surface at the centre moves
    float amount = 0.0f;    // Twist: radians; Scale: ln(size)
};

class ElasticPath {
public:
    static constexpr float kWay = 0.1f;   // Grab: a piece's length on the pen's way, in radii
    static constexpr float kTurn = 0.1f;  // Twist: radians a piece
    static constexpr float kSwell = 0.05f; // Scale: ln(size) a piece

    void begin(KelvinletKind kind, const glm::vec3& center, float radius, const glm::vec3& axis, const KelvinletSettings& settings);
    // Grab: the load goes on to `to`, the surface under it by `share` of that (Intensity, pressure).
    void dragTo(const glm::vec3& to, float share);
    // Twist / Scale: this much more.
    void turnBy(float amount);

    // The whole pieces so far and, last, the part of one the pen has begun (none when it stands at a piece's end).
    std::vector<ElasticPiece> pieces() const;
    size_t wholePieces() const { return whole_.size(); }
    const KelvinletKernel& kernel() const { return kernel_; }
    float cut() const { return cut_; }
    float radius() const { return radius_; }
    const glm::vec3& axis() const { return axis_; }
    KelvinletKind kind() const { return kernel_.kind; }

private:
    KelvinletKernel kernel_;
    std::vector<ElasticPiece> whole_;
    glm::vec3 center_{0.0f}, from_{0.0f}, to_{0.0f}, axis_{0.0f, 0.0f, 1.0f}, moved_{0.0f};
    float radius_ = 1.0f, cut_ = 1.0f, rest_ = 0.0f;
};

// One piece: moves x by `weight` of the field and takes `way` (d x / d start; null: not wanted) through it. `slope`: the weight's
// gradient at the start. The mirrored copies' pieces come with their centres, deltas and axis already mirrored.
void elasticStep(const KelvinletKernel& k, float cut, const glm::vec3& axis, const ElasticPiece& piece, float weight, const glm::vec3& slope, glm::vec3& x,
                 glm::mat3* way);
// A normal taken along: by the cofactors of `way`.
glm::vec3 elasticNormal(const glm::mat3& way, const glm::vec3& n);

} // namespace sf
