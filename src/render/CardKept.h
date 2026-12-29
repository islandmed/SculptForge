// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// A drag of steps on the graphics card (core/CardSteps.h), each step worked out once: where every point the drag reaches stands after the drag's whole
// steps, and its normal there, 16 bytes a point. The vertex shader begins from that and adds only the step the pen is in, so a frame costs the same however
// long the drag is. It outlives a lay under way: the places are the drag's, not the mesh's. No compute shader: points are drawn into the texture once, as
// they stand on the mesh, and the steps are fragment passes over the rows of the clusters reached, by way of a strip that is copied back.
#pragma once

#include "core/UploadOrder.h"
#include "render/GL.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <functional>
#include <span>
#include <vector>

namespace sf {

class CardKept {
public:
    static constexpr int kUnit = 20;     // the places' texture unit
    static constexpr int kWide = 4096;   // points a row
    static constexpr int kStrip = 256;   // rows worked out at once

    // Room for so many points. False: the card has none (nothing is kept).
    bool room(size_t slots);
    size_t bytes() const { return places_ ? (size_t(high_) + kStrip) * size_t(kWide) * 16 : 0; }
    void release();

    // A drag begins, on a mesh of so many clusters.
    void begin(size_t clusters) { kept_.assign(clusters, 0), to_ = 0, on_ = true; }
    void end() { on_ = false; }
    bool on() const { return on_; }
    size_t to() const { return to_; } // the drag's steps that are in the places, counted from its first

    struct Points { // where they stand on the mesh
        GLuint vao;
        glm::vec3 gridOrigin;
        float gridStep;
    };
    // Takes in the clusters the drag now reaches (from the mesh: no step up to here has moved them), then the steps of the numbers on cardUnit, `steps` of them.
    bool take(const UploadOrder& order, const std::function<bool(uint32_t)>& reaches, const Points& points, int cardUnit, size_t steps);
    void bind() const; // (its unit)

private:
    bool programs();
    GLuint places_ = 0, strip_ = 0, placesFbo_ = 0, stripFbo_ = 0, vao_ = 0, first_ = 0, step_ = 0;
    int high_ = 0;
    size_t slots_ = 0, to_ = 0;
    bool on_ = false, failed_ = false;
    std::vector<uint8_t> kept_; // per cluster
};

} // namespace sf
