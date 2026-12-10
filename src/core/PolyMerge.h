// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Polygon mode's Merge and Collapse ops (core/PolyOps.h), for points, edges and faces alike: the selected points are
// welded into one point at their centre.
//   Merge     all the selected points become ONE point (two points to close a gap, a whole face or edge to a single corner).
//   Collapse  each connected group of selected points becomes one point at its own centre (every selected edge, or every
//             run of selected faces, shrinks to a point; points joined by no selected edge or face stay as they are).
// Faces that end up with fewer than three different corners go (a quad collapses to a triangle, a triangle to nothing); the
// others keep their face group, UVs, seams, creases, paint and mask (a merged point takes the average mask and paint of the
// points it replaces). A weld that would double an edge or pinch the surface at a point inside it is refused, with the reason.
#pragma once

#include "core/PolyOps.h"

#include <string>

namespace sf {

bool polyMerge(const PolyOpInput& in, PolyOpOutput& out, std::string& error);
bool polyCollapse(const PolyOpInput& in, PolyOpOutput& out, std::string& error);
void registerPolyMergeOps(PolyOpRegistry& reg);

} // namespace sf
