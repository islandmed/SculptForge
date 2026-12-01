// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The View Figure's shapes (Draw > Camera > View Figure): the small shaded model in the canvas corner that turns with
// the view. The default head is makeBenchHead; the skull is made here, from our own formula; any other model is
// decimated to a few thousand triangles and fitted to the same size (a Part or an OBJ the user picks).
#pragma once

#include "core/Mesh.h"

#include <cstddef>

namespace sf {

// Triangles a figure keeps at most: the corner draws them on the CPU every frame, so this is also its cost.
constexpr size_t kViewFigureTriangles = 4000;
// Radius of the unit every figure fits (the head with its neck is about 2.5 tall: drawViewFigure scales by 1/this).
constexpr float kViewFigureRadius = 1.25f;

enum class ViewFigureKind { Head, Skull, Model };

// A skull, +z the face and y up, within kViewFigureRadius of the origin; normals built, no more than
// kViewFigureTriangles triangles.
Mesh makeViewFigureSkull();

// `src` as a figure: clustered first when it is huge (millions of triangles never reach the decimator whole),
// decimated to at most kViewFigureTriangles, centred and scaled to fit kViewFigureRadius, normals built.
// Positions and triangles only (UVs, colours and levels are dropped). An empty or degenerate source gives an empty mesh.
Mesh makeViewFigureFromMesh(const Mesh& src);

} // namespace sf
