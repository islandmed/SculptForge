// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The View Figure's shapes (Draw > Camera > View Figure): the small shaded model in the canvas corner that turns with
// the view. The head, the skull and the anvil are made here, from our own formulas, with features bold enough to read
// in a corner about seventy pixels wide; any other model is decimated to a few thousand triangles and fitted to the
// same size (a Part or an OBJ the user picks). The look (viewFigureLight, makeViewFigureLook) is shared by all of them.
#pragma once

#include "core/Mesh.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace sf {

// Triangles a figure keeps at most: the corner draws them on the CPU every frame, so this is also its cost.
constexpr size_t kViewFigureTriangles = 4000;
// Radius of the unit every figure fits (the head with its neck is about 2.5 tall: drawViewFigure scales by 1/this).
constexpr float kViewFigureRadius = 1.25f;

enum class ViewFigureKind { Head, Skull, Model, Anvil }; // (stored as numbers in the preferences: only ever add at the end)

// The head: a face with a strong brow, deep eye sockets, a long nose, lips and a chin, +z the face and y up, within
// kViewFigureRadius of the origin; normals built, no more than kViewFigureTriangles triangles.
Mesh makeViewFigureHead();

// Turn of the anvil about y, in degrees: the horn is the anvil's front (as the nose is the head's), pointing at the viewer
// of the front view and a little to the left, so that view shows the horn, the flat face and the waist at once.
constexpr float kViewFigureAnvilYawDeg = -125.0f; // (from the horn on +x as it is built)

// An anvil (horn = front, a flat face on top, a waist and a foot), within kViewFigureRadius of the origin;
// normals built, no more than kViewFigureTriangles triangles.
Mesh makeViewFigureAnvil();

// A skull, +z the face and y up, within kViewFigureRadius of the origin; normals built, no more than
// kViewFigureTriangles triangles.
Mesh makeViewFigureSkull();

// `src` as a figure: clustered first when it is huge (millions of triangles never reach the decimator whole),
// decimated to at most kViewFigureTriangles, centred and scaled to fit kViewFigureRadius, normals built.
// Positions and triangles only (UVs, colours and levels are dropped). An empty or degenerate source gives an empty mesh.
Mesh makeViewFigureFromMesh(const Mesh& src);

// The look. Brightness 0..1 of a surface whose unit normal in view space is `n` (+z toward the viewer): a key light
// from the upper left, a weak fill from the lower right and a rim at the edges, so the form turns away from the eye
// instead of fading into the background. Never fully black or white: the darkest part still has a tone.
float viewFigureLight(const glm::vec3& n);

// What a figure needs beside its triangles, computed once when it is built (not per frame).
struct ViewFigureLook {
    std::vector<float> cavity;                    // per vertex 0..1: how far it sits in a hollow (eye sockets, nostrils, the mouth)
    std::vector<std::array<int32_t, 3>> across;   // per triangle: the triangle across its edge a->b, b->c, c->a (-1: none)
};
// `m` needs normals (positions and triangles). Corners that are the same point (an unwelded model) count as one.
ViewFigureLook makeViewFigureLook(const Mesh& m);

} // namespace sf
