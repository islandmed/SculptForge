// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Polygon mode follows the active symmetry (X / Y / Z mirror planes, Radial copies, Local axes): the mirrored
// partners of what is selected. Pure functions of the mesh and the Symmetry, testable on their own.
//
//   PolyMirrorIndex index(mesh, sym);          // positions in a sorted grid (no per-copy tables: only what is asked)
//   uint32_t w = index.partner(copy, v);       // the vertex at copy `copy`'s image of v, or kNone
//   PolyMirrorStats s = mirrorPolySelection(mesh, topo, index, element, sel);   // sel grows by the partners
//
// A vertex's partner is the nearest vertex within `tolerance` (1e-4 of the Part's diagonal) of the copy's image of
// it; a polygon's partner is the polygon whose corners are the partners of its corners (a quad is matched as a
// quad, whichever way its diagonal runs); an edge's, the edge between the partner vertices. Elements with no
// partner stay as they are and are counted (PolyMirrorStats::unmatched).
#pragma once

#include "core/EdgeSelect.h"
#include "core/Mesh.h"
#include "core/PolyMode.h"
#include "core/PolyOps.h"
#include "core/Symmetry.h"

#include <cstdint>
#include <utility>
#include <vector>

namespace sf {

class PolyMirrorIndex {
public:
    static constexpr uint32_t kNone = ~0u;
    PolyMirrorIndex() = default;
    // `sym` as the commands build it (symmetryArg: Local's pivot and frame already filled in).
    PolyMirrorIndex(const Mesh& mesh, const Symmetry& sym);

    // Copies other than the identity (the mirror images and radial turns); empty = no symmetry to follow.
    size_t copyCount() const { return copies_.size(); }
    const SymCopy& copy(size_t c) const { return copies_[c]; }
    float tolerance() const { return tol_; }
    // The vertex of the mesh at copy c's image of vertex v (v itself when it lies on the plane), kNone when nothing is there.
    uint32_t partner(size_t c, uint32_t v) const;

private:
    const Mesh* mesh_ = nullptr;
    std::vector<SymCopy> copies_;
    float tol_ = 0.0f, cell_ = 1.0f;
    glm::vec3 origin_{0.0f};
    std::vector<std::pair<uint64_t, uint32_t>> grid_; // (cell key, vertex), sorted
    bool cellOf(const glm::vec3& p, int c[3]) const;
};

// What expanding a selection found, in the picked element (faces: polygons, a quad counts once).
struct PolyMirrorStats {
    size_t selected = 0;  // elements the user had selected
    size_t added = 0;     // partners added that were not selected
    size_t unmatched = 0; // (element, copy) pairs with no partner: the mesh isn't symmetric there
    std::string text() const; // "" when nothing is unmatched, else the status-line note ("2 mirror partners not found")
};

// `sel` (as polyOpSelection builds it) plus every partner of its points, edges and triangles under every copy of
// `index`: vertices, edges, triangles, triangleFlags and edgePairs all stay in step. `element` is what the user
// picked (it decides what the stats count). The user's PolySelection itself is never touched.
PolyMirrorStats mirrorPolySelection(const Mesh& mesh, const EdgeTopology& topo, const PolyMirrorIndex& index, PolyElement element,
                                    PolyOpSelection& sel);

// "1 mirror partner not found" / "N mirror partners not found": the note that leads a status line (it is cut at the end).
std::string polyMirrorLostText(size_t lost);

// Per-vertex transform weights (PolySelection::weights: 1 on the selected points, 0 elsewhere; empty = nothing) plus
// the partners of every weighted vertex under every copy of `index`, so a Gizmo move of the selection has its mirror
// image in it. A partner that is hidden stays still, as a hidden selected point does. `unmatched` (optional) counts
// the (point, copy) pairs with no partner.
std::vector<float> mirrorPolyWeights(const Mesh& mesh, std::vector<float> weights, const PolyMirrorIndex& index, size_t* unmatched = nullptr);

// The mirror partners of the selected `items` that are not selected themselves, for drawing the mirrored selection:
// `items` are the overlay's (points: vertices; edges: edges of `topo`; faces: the lower triangle of each polygon),
// the result is in the same numbering and kind.
std::vector<uint32_t> mirrorPolyItems(const Mesh& mesh, const EdgeTopology& topo, const PolyMirrorIndex& index, PolyElement element,
                                      const std::vector<uint32_t>& items);

} // namespace sf
