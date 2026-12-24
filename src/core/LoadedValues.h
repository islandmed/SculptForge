// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// What every loader does to the numbers it read, once, so nothing later has to think about them: a position, UV,
// delta or mask that isn't finite becomes 0, a colour 1, a weight or opacity its default; a crease as the project
// reader reads it.

#include "core/Mesh.h"

namespace sf {

struct SplatCloud;

void repairValues(std::vector<float>& values, float by);
void repairValues(std::vector<glm::vec2>& values, float by);
void repairValues(std::vector<glm::vec3>& values, float by);
// Everything a mesh holds per vertex or corner, its sculpt and paint layers and its spheres; the normals are made
// anew when a position or a normal was put right.
void repairMesh(Mesh& m);
// Only the paint base, layers and coverage (for a reader that has been through repairMesh already).
void repairPaint(Mesh& m);
void repairSplats(SplatCloud& s);

} // namespace sf
