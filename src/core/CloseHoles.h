// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Fill Holes (#103): caps the open boundaries of a Part with new polygon patches, so an extracted shell, a cut
// scan or an imported open mesh becomes closed without remeshing. Each boundary loop is triangulated (the best
// ear first, in the loop's best-fit plane; a fan around its centre when the loop folds over itself in that
// plane), then the patch is refined towards the boundary's edge length (long edges split, edges flipped to
// better-shaped triangles) and its inside vertices faired so the patch continues the curvature around it (a
// sphere's hole closes round, not flat). The rest of the Part is not touched: its vertices, triangles and
// attributes keep their order and values. Patches get a face group of their own.
#pragma once

#include "core/Mesh.h"

#include <cstddef>
#include <functional>
#include <string>
#include <vector>

namespace sf {

class CommandRegistry;

struct CloseHolesOptions {
    size_t maxEdges = 0;  // only holes with at most this many boundary edges (0 = every hole)
    bool refine = true;   // split and fair the patch to the density and shape around it (off: the plain triangulation)
    bool newGroup = true; // the patches get a new face group
    // Only the loops this says yes to (empty: every loop); the rest count as skipped. Quad Remesh caps the holes it made in an open
    // model and leaves the model's own openings.
    std::function<bool(const Mesh& mesh, const std::vector<uint32_t>& loop)> only;
};

struct CloseHolesStats {
    size_t holes = 0;     // boundary loops found
    size_t filled = 0;    // loops capped
    size_t loose = 0;     // loops left alone: a cap would repeat a triangle the Part has (a loose triangle)
    size_t skipped = 0;   // loops over maxEdges, or through a vertex shared by two loops in a way that can't be capped
    size_t triangles = 0; // triangles added
    size_t openEdges = 0;        // open edges no loop could be walked through (a non-manifold edge cuts the walk)
    size_t nonManifoldEdges = 0; // edges of more than two triangles (never part of a loop)
};

struct BoundaryInfo {
    size_t openEdges = 0;        // open edges left out of the loops
    size_t nonManifoldEdges = 0; // edges of more than two triangles
};

// The boundary loops of `mesh`: each a closed list of vertices v0 v1 ... of edges that have one triangle, walked the way
// most of those triangles run (a Part with some triangles wound the other way still finds every loop). Edges used by more
// than two triangles are left out; `info` counts what that leaves.
std::vector<std::vector<uint32_t>> boundaryLoops(const Mesh& mesh, BoundaryInfo* info = nullptr);

// Caps the holes of `mesh` in place. Returns false with `error` when the mesh can't be changed (empty).
bool closeHoles(Mesh& mesh, const CloseHolesOptions& options, CloseHolesStats& stats, std::string& error);

// Registers "close_holes".
void registerCloseHolesCommands(CommandRegistry& registry);

} // namespace sf
