// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Inflate laid from the picture (ScreenSculpt::Rule): each point out along its own normal, as the brush on the mesh
// (Sculpt.cpp). On the picture itself a pixel has the dab's one normal.
#include "core/ScreenSculpt.h"
#include "core/Sculpt.h"

#include <vector>

namespace sf {

namespace {

struct Inflate : ScreenSculpt::Rule {
    Inflate() { normals = true; }

    glm::vec3 offset(const ScreenSculpt::OnMesh& d, const ScreenSculpt::Point& p) const override {
        const PlaneKernel& k = d.kernel;
        const float f = brushFalloff(glm::distance(p.x, k.center), k.r, k.focal);
        const glm::vec3 way = d.own.x > 0.0f ? k.areaNormal : p.normal;
        return way * (k.sign * k.s * k.r * 0.05f * f * d.share);
    }

    // Where the grid under the dab is packed (a groove), the whole dab goes along one normal: own.x.
    void onPlane(ScreenSculpt::OnMesh& d, const Sample& s) const override {
        std::vector<uint32_t> under;
        for (size_t i = 0; i < s.points.size(); ++i)
            if (glm::distance(s.places[i], d.kernel.center) < d.kernel.r) under.push_back(s.points[i]);
        d.own.x = inflatePacked(under.size(), s.each, [&](size_t i) { return shortestEdge(s.mesh, under[i]); }) ? 1.0f : 0.0f;
    }
};

} // namespace

const ScreenSculpt::Rule* inflateRule() {
    static const Inflate rule;
    return &rule;
}

} // namespace sf
