// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Transfer Shape: brings the shape of one Part onto another Part of the same mesh (a duplicate, a morph, a before/after:
// same vertices, same triangles) and keeps what the mask protects. The unmasked area takes the source's shape, blended
// smoothly into the protected surface; a soft mask is a soft blend, with no ridge at its edge.
//
// Method (differential coordinates, the standard Laplacian surface editing: Sorkine et al. 2004, with soft constraints):
// the shape of a surface is its umbrella Laplacian d_i = sum over neighbours j of (p_i - p_j), the detail and curvature
// at each vertex. The unmasked vertices are solved from  L x = d'  with the protected vertices held at their own
// positions, where d' is the source's d (scaled to the target's size by Auto-scale) blended with the target's own d by
// the mask. Only the unmasked region is solved (a sparse, symmetric positive definite system, Jacobi-preconditioned
// conjugate gradients on the shared pool), so a dense mesh with a small free area stays fast. The protected vertices are
// copied, never solved: they stay bit for bit.
#pragma once

#include "core/Commands.h"
#include "core/Mesh.h"

#include <atomic>
#include <cstdint>
#include <string>
#include <vector>

namespace sf {

struct Document;

// What the solve reads, gathered from the two Parts (so a worker needs no copy of the whole meshes).
struct ShapeTransferInput {
    std::vector<glm::vec3> target, source;  // positions, one per vertex
    std::vector<float> protect;             // per vertex: 1 stays where it is, 0 takes the source's shape (the mask; hidden = 1)
    std::vector<uint32_t> freeVerts;        // the vertices that can move (protect < kFixedMask), ascending
    std::vector<uint32_t> rowStart, cols;   // the neighbours of freeVerts[k]: cols[rowStart[k] .. rowStart[k + 1])
};

// A mask at or above this holds its vertex exactly where it is.
constexpr float kShapeTransferFixed = 0.999f;

struct ShapeTransferOptions {
    bool autoScale = true;             // scale the source's detail by the target's size / the source's, measured around the unmasked area
    int maxIterations = 4000;
    double tolerance = 1e-6;           // relative residual
    std::atomic<float>* progress = nullptr;        // 0..1, written as it goes (optional)
    const std::atomic<bool>* cancel = nullptr;     // set from another thread: the solve stops at its next step (optional)
};

struct ShapeTransferStats {
    size_t vertices = 0;   // in the Part
    size_t solved = 0;     // unknowns (unmasked or partly masked vertices)
    size_t moved = 0;      // vertices whose position changed
    int iterations = 0;
    bool converged = true;
    double scale = 1.0;    // the factor Auto-scale applied to the source's detail (1: off, or no change)
    double ms = 0.0;       // the solve
};

// Why `source` can't be transferred onto `target`: "" when they have the same vertices and triangles.
std::string shapeTransferMismatch(const Mesh& target, const Mesh& source);

// Gathers the solve's input from the two Parts. False + `error` when nothing can move (all masked or hidden).
bool buildShapeTransferInput(const Mesh& target, const Mesh& source, ShapeTransferInput& in, std::string& error);

// The new positions for every vertex (the target's, with the free ones solved). False + `error` when cancelled.
bool solveShapeTransfer(const ShapeTransferInput& in, const ShapeTransferOptions& options, std::vector<glm::vec3>& out,
                        ShapeTransferStats& stats, std::string& error);

// The active Part's "source" Part (name, or `source_index`): the Part to take shape from; `error` says why not.
int shapeTransferSource(const Document& doc, const Args& a, std::string& error);

// Puts the solved positions on the active Part as one undo step (through the Sculptor, so layers follow); the command's result text.
CommandResult commitShapeTransfer(Document& doc, const std::vector<glm::vec3>& began, const std::vector<glm::vec3>& positions, const ShapeTransferStats& stats,
                                  const std::string& sourceName);

// Registers "part_transfer_shape".
void registerShapeTransferCommands(CommandRegistry& registry);

} // namespace sf
