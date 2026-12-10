// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Helpers for Polygon mode ops that remove triangles or vertices (Dissolve, Merge, Collapse; core/PolyOps.h): they shrink
// a Mesh in place and keep every per-vertex, per-triangle and per-corner attribute lined up (mask, vertex paint and paint
// layers, face groups, hidden flags, UVs, UV flags, creases, quad pairs). Neither rebuilds topology or normals: the ops
// registry does that when it lands the result.
#pragma once

#include "core/Mesh.h"

#include <cstdint>
#include <vector>

namespace sf {

// Removes the triangles with keep[t] == 0 (a quad loses its pairing when only one half stays).
void polyFilterTriangles(Mesh& m, const std::vector<uint8_t>& keep);
// Removes the vertices with drop[v] != 0, which no triangle may use any more; the others are renumbered in order.
void polyDropVertices(Mesh& m, const std::vector<uint8_t>& drop);

} // namespace sf
