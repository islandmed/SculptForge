// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// A whole drag of Elastic Grab (core/Kelvinlet.h) as one list of steps for the graphics card and the mesh alike (core/CardSteps.h). The steps are
// cut by the pen's way, not by frames, so a drag's shape does not depend on the frame rate.
#pragma once

#include "core/CardSteps.h"
#include "core/Kelvinlet.h"

#include <glm/glm.hpp>

#include <vector>

namespace sf {

const CardKind& elasticGrabCard();
extern const char* const kElasticGrabSH;

class ElasticPath {
public:
    static constexpr float kWay = 0.1f; // a step's length on the pen's way, in radii

    void begin(const glm::vec3& center, float radius, const KelvinletSettings& settings);
    // The load goes on to `to`, the surface under it by `share` of that (Intensity, pressure).
    void dragTo(const glm::vec3& to, float share);

    // The whole pieces so far and, last, the part of one the pen has begun (none when it stands at a piece's end).
    CardRun run() const;
    size_t wholePieces() const { return whole_.size() / 2; }
    bool moves() const { return !whole_.empty() || glm::dot(moved_, moved_) > 0.0f; }

private:
    KelvinletKernel kernel_;
    std::vector<glm::vec4> whole_; // per piece: where the load stands when it begins | how far the surface there moves
    glm::vec3 from_{0.0f}, to_{0.0f}, moved_{0.0f};
    float radius_ = 1.0f, cut_ = 1.0f;
};

} // namespace sf
