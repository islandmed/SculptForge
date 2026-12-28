// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Inflate laid from the picture (ScreenSculpt::Rule): each point out along its own normal, as the brush on the mesh
// (Sculpt.cpp). On the picture a pixel takes its own normal too (as before the stroke), and shows the part of the move along the dab's.
#include "core/ScreenSculpt.h"
#include "core/Sculpt.h"

#include <limits>
#include <vector>

namespace sf {

namespace {

struct Inflate : ScreenSculpt::Rule {
    Inflate() { normals = edges = true; }

    glm::vec3 offset(const ScreenSculpt::OnMesh& d, const ScreenSculpt::Point& p) const override {
        const PlaneKernel& k = d.kernel;
        const float f = brushFalloff(glm::distance(p.x, k.center), k.r, k.focal);
        const glm::vec3 way = d.own.x > 0.0f ? k.areaNormal : p.normal;
        return way * (k.sign * k.s * k.r * 0.05f * f * d.share);
    }

    // Where the grid under the dab is packed (a groove), the whole dab goes along one normal: own.x.
    void onPlane(ScreenSculpt::OnMesh& d, const Sample& s) const override {
        if (s.edges.empty()) return;
        std::vector<uint32_t> under;
        for (size_t i = 0; i < s.points.size(); ++i)
            if (glm::distance(s.places[i], d.kernel.center) < d.kernel.r) under.push_back(uint32_t(i));
        d.own.x = inflatePacked(
                      under.size(), [&](size_t i) { return s.edges[under[i]] > 0.0f ? s.edges[under[i]] : std::numeric_limits<float>::max(); },
                      [&](size_t i) { return s.stands(under[i]); })
                      ? 1.0f
                      : 0.0f;
    }
};

} // namespace

const ScreenSculpt::Rule* inflateRule() {
    static const Inflate rule;
    return &rule;
}

} // namespace sf
