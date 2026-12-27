// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Where a point of the mesh is shown: the one place that says so for strokes worked out on the picture (ScreenSculpt, MeshRay). On a Micro level the
// base's points stand at their heights. (A level that doesn't fit the mesh counts for nothing, as for surfaceRaycast: asked once, not per point.)
#pragma once

#include "core/Mesh.h"
#include "core/Micro.h"

namespace sf {

struct Shown {
    const Mesh& mesh;
    bool micro;
    explicit Shown(const Mesh& m) : mesh(m), micro(microMatches(m) && m.normals.size() == m.vertexCount()) {}
    glm::vec3 operator()(uint32_t v) const { return micro ? microShownCorner(mesh, v) : mesh.positions[v]; }
};

} // namespace sf
