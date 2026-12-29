// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The formula of a small stroke on a Micro level, for the lay (MicroStroke::lay) and for whoever shows the stroke before it is laid: one, so the two can't part.
#pragma once

#include "core/Micro.h"
#include "core/Sculpt.h"
#include "core/SculptKernel.h"

#include <algorithm>
#include <cmath>

namespace sf {

// What one dab adds to a grid point's height: dab()'s formulas, for a round tip.
struct LayKernel {
    BrushType type;
    glm::vec3 center, normal{0.0f}, middle{0.0f}, plane{0.0f}; // plane: a point of the one it fills up to or cuts down to
    float r, r2, s, sign, focal, share, gain = 1.0f;
    bool invert;
    LayKernel(BrushType t, const MicroStroke::LayDab& d)
        : type(t), center(d.center), r(d.radius), r2(d.radius * d.radius), s(std::clamp(d.strength, 0.0f, 1.0f)), sign(d.invert ? -1.0f : 1.0f), focal(d.focal),
          share(d.share), invert(d.invert) {}
    void settle(const glm::vec3& areaNormal, const glm::vec3& areaCenter) {
        normal = areaNormal, middle = plane = areaCenter;
        if (type == BrushType::Clay) plane = PlaneKernel::clayPlaneAt(areaCenter, areaNormal, center, sign, r * 0.05f * s, gain), gain *= clayPull(s);
        if (type == BrushType::Trim) plane = areaCenter - areaNormal * (sign * r * 0.02f * s);
        plane += areaNormal * MicroStroke::tryPlaneOff;
    }
    // `free`: what a mask lets it move, 0..1.
    float add(const glm::vec3& p, const glm::vec3& nn, float free) const {
        const glm::vec3 o = p - center;
        const float awayBy = glm::dot(o, o);
        if (!(awayBy < r2)) return 0.0f;
        const float f = brushFalloff(std::sqrt(awayBy), r, focal) * free;
        if (f <= 0.0f) return 0.0f;
        if (type == BrushType::Standard) return share * sign * s * r * 0.06f * f * glm::dot(normal, nn);
        if (type == BrushType::Inflate) return share * sign * s * r * 0.05f * f;
        const float toward = glm::dot(nn, normal), h = glm::dot(p - plane, normal), cap = r * 0.25f * f;
        if (!(toward > 0.1f)) return 0.0f; // (edge-on to the plane: it can't get there along its normal)
        float by = 0.0f;
        if (type == BrushType::Flatten) by = -h * s * f * (invert ? -0.5f : 1.0f);
        else if (type == BrushType::Clay) by = sign * h < 0.0f ? -h * f * gain : 0.0f;
        else by = sign * h > 0.0f ? -h * std::min(1.0f, std::sqrt(f) * trimGain(s)) : 0.0f;
        return share * std::clamp(by / std::max(toward, 0.3f), -cap, cap);
    }
};

} // namespace sf
