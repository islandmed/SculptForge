// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// What every loader does to the numbers it read, once, so nothing later has to think about them: a position, UV,
// delta or mask that isn't finite becomes 0, a colour 1, a weight or opacity its default; a crease as the project
// reader reads it.

#include "core/Mesh.h"

namespace sf {

struct SplatCloud;

// Said once when opening a project had to put numbers right (translated where it is shown).
inline constexpr const char* kRepairedProjectNote =
    "Parts of this file were damaged and were repaired: some points may be back on the base shape. Keep a copy of the file before you save.";

// Each returns how many numbers it put right (0: all were sound).
size_t repairValues(std::vector<float>& values, float by);
size_t repairValues(std::vector<glm::vec2>& values, float by);
size_t repairValues(std::vector<glm::vec3>& values, float by);
// Everything a mesh holds per vertex or corner, its sculpt and paint layers and its spheres; the normals are made
// anew when a position or a normal was put right.
size_t repairMesh(Mesh& m);
// Only the paint base, layers and coverage (for a reader that has been through repairMesh already).
size_t repairPaint(Mesh& m);
size_t repairSplats(SplatCloud& s);

} // namespace sf
