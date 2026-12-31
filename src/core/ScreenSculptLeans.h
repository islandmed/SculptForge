// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/Mesh.h"
#include "core/ScreenSculptWeights.h"
#include "core/ShownPoint.h"
#include "core/SculptKernel.h"

#include <algorithm>

namespace sf {

// How fast the points' weights grow around v, and which way: the steepest plane through its neighbours'. (A covered neighbour says nothing; a hidden one stays, as a held one.)
template <class Of> glm::vec3 weightLeans(const Mesh& mesh, const Of& weight, uint32_t v) {
    const Shown shownAt(mesh);
    const glm::vec3 x = shownAt(v);
    const float here = std::max(float(weight(v)), 0.0f);
    glm::vec3 t1, t2;
    PlaneKernel::tangents(mesh.normals[v], t1, t2);
    float aa = 0.0f, ab = 0.0f, bb = 0.0f, ga = 0.0f, gb = 0.0f;
    bool any = false;
    for (uint32_t n : mesh.neighbors(v)) {
        const float there = float(weight(n)), dw = there <= PictureWeights::kCovered ? 0.0f : std::max(there, 0.0f) - here;
        const glm::vec3 to = shownAt(n) - x;
        const float a = glm::dot(to, t1), b = glm::dot(to, t2);
        aa += a * a, ab += a * b, bb += b * b, ga += a * dw, gb += b * dw, any = any || dw != 0.0f;
    }
    const float det = aa * bb - ab * ab;
    if (!any || !(det > 1e-4f * aa * bb)) return glm::vec3(0.0f);
    return t1 * ((ga * bb - gb * ab) / det) + t2 * ((gb * aa - ga * ab) / det);
}

} // namespace sf
