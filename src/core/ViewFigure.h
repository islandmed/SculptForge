// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The View Figure's shapes (Draw > Camera > View Figure): the small shaded model in the canvas corner that turns with
// the view. The skull is made here from a formula. The heads, the bust and the anvil are small meshes baked by
// tools/view_figure/bake.cpp (core/ViewFigureData.cpp) from our own starter heads (CC0) and from boxes: big calm forms
// that read in a corner. Any other model is decimated to a few thousand triangles and fitted to the same size (a Part
// or an OBJ the user picks). renderViewFigure shades them all the same way, per pixel, supersampled.
#pragma once

#include "core/Mesh.h"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace sf {

// Triangles a figure keeps at most: the corner draws them on the CPU every frame, so this is also its cost.
constexpr size_t kViewFigureTriangles = 4000;
// Radius of the unit every figure fits (the head with its neck is about 2.5 tall: drawViewFigure scales by 1/this).
constexpr float kViewFigureRadius = 1.25f;

enum class ViewFigureKind { Head, Skull, Model, Anvil, Planar }; // (stored as numbers in the preferences: only ever add at the end)

// The head: a calm clay head with big forms (a tall brow, a long nose wedge, a defined jaw and chin, ears) and no eye or
// lip detail, +z the face and y up, within kViewFigureRadius of the origin; normals built, no more than
// kViewFigureTriangles triangles.
Mesh makeViewFigureHead();
// The planar head: a hand-modelled head of about three hundred flat planes (brow, nose wedge, cheeks, jaw, chin, ears),
// flat-shaded, for those who read a head by its planes. +z the face, y up; baked like the others.
Mesh makeViewFigurePlanar();

// An anvil (horn = front: it points at the viewer of the front view and a little to the right, so that view shows the
// horn, the flat face and the waist at once), within kViewFigureRadius of the origin; normals built, no more than
// kViewFigureTriangles triangles.
Mesh makeViewFigureAnvil();

// A skull, +z the face and y up, made of a few hundred flat planes (flat-shaded); normals built, within kViewFigureRadius.
Mesh makeViewFigureSkull();

// `src` as a figure: clustered first when it is huge (millions of triangles never reach the decimator whole),
// decimated to at most kViewFigureTriangles, centred and scaled to fit kViewFigureRadius, normals built.
// Positions and triangles only (UVs, colours and levels are dropped). An empty or degenerate source gives an empty mesh.
Mesh makeViewFigureFromMesh(const Mesh& src);

// The look. Brightness 0..1 of a surface whose unit normal in view space is `n` (+z toward the viewer): a bright key from
// the upper left with a deep terminator, a soft ambient from below right so the shadow side still reads, and a thin
// bright rim at the edges so the form turns away from the eye instead of fading into the background. Never fully black:
// the darkest part still has a tone.
float viewFigureLight(const glm::vec3& n);

// What a figure needs beside its triangles, computed once when it is built (not per frame).
struct ViewFigureLook {
    std::vector<float> cavity; // per vertex 0..1: how far it sits in a hollow (eye sockets, nostrils, the mouth)
};
// `m` needs normals (positions and triangles).
ViewFigureLook makeViewFigureLook(const Mesh& m);

// Shades `m` turned by `rot` (the camera's view rotation) into a `size` x `size` straight-alpha RGBA image: depth-tested
// triangles, normals interpolated per pixel, the light above, a thin dark outline round the silhouette, supersampled 3x.
// The figure fills about 94% of the image; the rest is transparent. `rgba` is resized to size*size*4.
// `supersample` (1..4) is the samples per output pixel along each side: 3 is the crisp look; 2 is the cheap one for a figure that is
// turning (about 0.45 of the work), refined with 3 once it rests.
void renderViewFigure(const Mesh& m, const ViewFigureLook& look, const glm::mat3& rot, int size, std::vector<uint8_t>& rgba,
                      int supersample = 3);

// The preferences' one-time move to "the View Figure is on for everyone" (0.16.18). Older profiles always wrote showViewFigure, and
// wrote false while it was off by default, so a saved false cannot tell "never touched" from "hidden by hand". A profile without
// the marker key (kViewFigureMarkerKey, written from now on) is read as never touched: on. With the marker the saved choice stands,
// so Hide View Figure (or the checkbox turned off) stays off.
constexpr const char* kViewFigureMarkerKey = "viewFigureDefaultOn";
inline bool viewFigureShownAfterLoad(bool hasMarker, bool hasSavedChoice, bool savedChoice, bool fallback) {
    if (!hasMarker) return true;
    return hasSavedChoice ? savedChoice : fallback;
}

} // namespace sf
