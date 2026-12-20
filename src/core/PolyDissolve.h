// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Polygon mode's Dissolve op (core/PolyOps.h): takes the selected edges out and keeps the surface around them. The faces on
// both sides of each edge become one face (a whole selected edge loop merges the strip of faces it ran through), and the
// points the dissolve leaves with only two edges (the straight-through points of a loop) go with it, so a quad ring on a
// quad mesh comes out as quads again. Faces here have three or four sides: a merged face with more is cut into quads (and
// one triangle for an odd count) along the best chords, and the status line says so.
//
// Left alone, and counted in the status line: open border edges and edges shared by more than two faces (nothing to merge),
// UV seams (dissolving them would stretch the texture; clear the seam first), edges between a hidden and a shown face, and
// any group of edges whose faces would merge into a face with a hole or a pinch. The result is checked: it never leaves a
// hole or a non-manifold edge the mesh did not have.
#pragma once

#include "core/PolyOps.h"

#include <string>

namespace sf {

bool polyDissolve(const PolyOpInput& in, PolyOpOutput& out, std::string& error);
void registerPolyDissolveOp(PolyOpRegistry& reg);

} // namespace sf
