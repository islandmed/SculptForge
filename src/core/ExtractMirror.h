// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Two classic mesh tools:
//  - Extract (Tool > Part > Extract): the masked part of a Part becomes a new Part, a shell with a
//    thickness (a helmet, a strap, a piece of clothing). Extract shows it as a preview; Accept keeps it as an
//    undoable step. Thickness is a fraction of the Part's size (negative = inward), Edge Smooth smooths the jagged edge
//    the mask's triangles leave, Both Sides grows the shell both ways; Thickness 0 gives a single-sided surface. The rim
//    is quads, except at sharp corners with Corners and all along it with Border.
//  - Make Symmetric (Tool > Geometry > Symmetry): the half on the + side of a plane through the origin
//    is kept and mirrored onto the - side, and the seam welded into one watertight mesh. Triangles crossing the
//    plane are cut on it; face groups, vertex paint, mask, UVs and sculpt layers are carried over.
//  - Mirror (Tool > Reshape): flips the Part across a plane (normals stay outward); with parts = visible or all, every
//    Part flips about the same plane in one undo step (the Eyes follow the head).
#pragma once

#include "core/Mesh.h"

#include <string>
#include <utility>
#include <vector>

namespace sf {

class CommandRegistry;
struct Document;

struct ExtractOptions {
    float thickness = 0.015f; // fraction of the Part's largest side; < 0 grows inward, 0 = a single surface
    int smooth = 5;           // Edge Smooth: smoothing passes along the edge of the extracted part (0-50)
    bool doubleSided = false; // Both Sides: the shell grows both ways from the surface by the thickness
    bool triangleCorners = false; // Corners: the rim keeps triangles (not quads) where the edge turns sharply
    bool triangleBorder = false;  // Border: the whole rim is triangles
    float threshold = 0.5f;   // a triangle is extracted when its corners' mean mask reaches this
};

// The shell made from the masked, visible triangles of `mesh`: the outer surface (face group 1), the inner one
// (face group 2) and the rim joining them (face group 3, quads), with the vertex paint of the source. A single
// surface (face group 1) when the thickness is 0. Empty (with `error`) when nothing is masked.
Mesh extractShell(const Mesh& mesh, const ExtractOptions& options, std::string& error);

// The directed edges (a, b) of `tris` that no other triangle shares: the open boundary, wound as in the triangles
// (empty for a closed mesh). Solidify (core/Solidify.h) and Extract build their rims along it.
std::vector<std::pair<uint32_t, uint32_t>> boundaryEdges(const std::vector<glm::uvec3>& tris);

// Make Symmetric across the plane `axis` = 0 (X), 1 (Y) or 2 (Z) through the origin, keeping the + side (or
// the - side when !keepPositive). Empty (with `error`) when nothing is on the kept side.
Mesh mirrorAndWeld(const Mesh& mesh, int axis, bool keepPositive, std::string& error);

// The mesh with both sides of the plane `axis` through the origin averaged: each vertex moves halfway to the spot on the
// other side that mirrors it (nearest point of the reflected opposite side), so the two sides meet in the middle and
// mirrorAndWeld then copies the result across. Make Symmetric's "Both sides (average)". Vertices on the plane stay.
Mesh averageAcrossPlane(const Mesh& mesh, int axis);

// The mesh flipped across the plane `axis` through `pivot` (winding reversed, so it stays outward-facing).
Mesh mirrorFlip(const Mesh& mesh, int axis, float pivot);

// Whether Mirror should point out Visible Parts for the active Part (Tool > Geometry > Symmetry > Mirror shows a hint, the
// default stays This Part): it has linked copies, shares a folder with another Part, or another visible Part sits inside
// its bounds (the Eyes in a head, a helmet on it): flipping the head alone would leave those behind. False for a Part on its own.
bool mirrorSuggestsVisibleParts(const Document& doc);

// extract, extract_accept, extract_cancel, mirror_and_weld, mirror.
void registerExtractMirrorCommands(CommandRegistry& registry);

} // namespace sf
