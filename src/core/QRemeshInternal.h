// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// What QRemesh's two methods share (core/QRemesh.cpp runs the common steps: symmetry, guides, pieces, attributes;
// each method remeshes one piece). Not a public header.
//
//  - Legacy (core/QRemesh.cpp): the Instant Meshes style position field, extracted at twice the spacing and
//    split into quads.
//  - QRemesh 2 (core/QRemesh2*.cpp): a feature-preserving proxy surface, a curvature-aligned cross field, an
//    integer-grid map (seamless parametrization with singularities on lattice points) and extraction of its
//    lattice at the target resolution. See QRemesh2.cpp for the outline.
#pragma once

#include "core/QRemesh.h"

#include <glm/glm.hpp>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace sf {
class SegmentBVH;
class TriangleBVH;
}

namespace sf::qr {

// A piece of the sculpt being remeshed (triangles), in the working frame (with symmetry: the half on the + side of
// the plane, which sits at 0).
struct WorkMesh {
    std::vector<glm::vec3> P;
    std::vector<glm::uvec3> T;
    std::vector<uint32_t> group;  // per triangle
    std::vector<glm::vec3> color; // per vertex (only with useVertex paint)
    std::vector<uint8_t> cutEdge; // filled later: per boundary segment, 1 = made by the symmetry cut
};

// A remeshed piece: quads (counter-clockwise) and, for pieces kept as they were, triangles.
struct QuadMesh {
    std::vector<glm::vec3> P;
    std::vector<uint8_t> feature; // per vertex: lies on a hard edge / border line
    std::vector<glm::uvec4> quads;
    std::vector<glm::uvec3> tris;
};

// QRemesh 2 on one piece.
struct FieldPieceResult {
    QuadMesh mesh;
    std::vector<uint8_t> seam;   // per vertex: on the symmetry plane (welded to its mirror image)
    int attempts = 0;            // parametrizations solved (the count is corrected once when far off)
    size_t singularities = 0;    // cross-field singularities (the poles the layout needs)
    size_t proxyTriangles = 0;
    size_t flippedTriangles = 0; // proxy triangles the map turned over (should be ~0)
    std::vector<glm::vec3> lineA, lineB; // the piece's feature lines (segments): open edges, group borders, hard edges, guides
    std::vector<glm::vec3> openA, openB; // ... the open edges among them (the symmetry cut's included)
    std::string why;             // why the piece fell back to the legacy method
};

// False with `cancelled` set when the progress callback asked to stop, false with `why` when the method could not
// build a good result (the caller then uses the legacy method on that piece). `surface`: the piece's own tree, when the
// caller has it already.
bool remeshPieceV2(const WorkMesh& piece, int axis, double wantQuads, const QRemeshOptions& opt, float diag,
                   const std::vector<QRemeshGuide>& guides, const std::function<bool(float)>& report,
                   FieldPieceResult& out, bool& cancelled, const TriangleBVH* surface = nullptr);

// What a piece's result must not have, counted on the result itself against the piece it was made from. Distances are in
// quad edges of the size asked (h).
struct PieceCheck {
    size_t nonManifold = 0; // edges with more than two faces or two facing the same way, vertices with more than one fan
    size_t turned = 0;      // triangles facing against both the sculpt under them and a neighbour across an edge
    size_t zeroArea = 0;
    size_t strayOpen = 0;   // open edges away from the piece's own (its openings, the symmetry cut)
    float farthest = 0.0f;  // the sculpt point farthest from the result
    float most = 0.0f;      // 99.9 % of the sculpt points lie within this
    size_t defects() const { return nonManifold + turned + zeroArea + strayOpen; }
    // On the sculpt: a pit bridged by a quad (the head's: 2.8 edges, 99.9 % at 1.4) erases what was sculpted.
    bool passes() const { return defects() == 0 && farthest <= 2.0f && most <= 1.0f; }
    // Not passing, yet whole: no tear (nothing non-manifold, no opening the piece doesn't have), a handful of folds at most
    // and no point far off. Such a refined layout is kept as it is: the legacy method never did better there (PC rows 12-22:
    // 2 to 425 turned-over quads on the same models, and 2-3x the time for running both).
    bool whole(size_t quads) const {
        return nonManifold == 0 && strayOpen == 0 && turned + zeroArea <= 8 + quads / 50000 && farthest <= 6.0f;
    }
    bool betterThan(const PieceCheck& o) const { return defects() != o.defects() ? defects() < o.defects() : farthest < o.farthest; }
};
// `step` (optional) gets the fraction done, on the calling thread only; once it returned false the check stops, unfinished: the caller
// knows it was cancelled and must not use it.
PieceCheck checkPiece(const QuadMesh& result, const WorkMesh& piece, const TriangleBVH& surface, float h,
                      const std::function<bool(float)>& step = {});

// The same at a high Target (QRemeshOptions::layoutQuads, core/QRemeshLayered.cpp): a layout of some ten thousand quads from
// remeshPieceV2, each refined into n x n on the sculpt. A low Target goes to remeshPieceV2 as it is. False only when
// cancelled or when the piece has no area: a layout that doesn't come out clean is replaced by one that can't fail.
// Whether a piece asked for this many quads goes to it, and the n it starts from (1: so few that it is the one map after all).
bool layeredTaken(double wantQuads, const QRemeshOptions& opt);
int layeredSide(double wantQuads, const QRemeshOptions& opt);
bool remeshPieceLayered(const WorkMesh& piece, int axis, double wantQuads, const QRemeshOptions& opt, float diag,
                        const std::vector<QRemeshGuide>& guides, const std::function<bool(float)>& report,
                        FieldPieceResult& out, bool& cancelled, PieceCheck* check = nullptr);

// Symmetry: closes the bites of a half's open boundary (paths of open edges that leave the plane, within `onPlaneWithin` of
// it, and come back) with quads, so the mirror image leaves no slit across the middle; a path that mostly runs within
// `openReach` of `modelOpen` (the model's own open edges off the plane) is kept. Returns the bites closed. Both methods.
inline constexpr size_t kMaxBitePoints = 512;
size_t closeSymmetryBites(std::vector<glm::vec3>& P, std::vector<glm::uvec4>& quads, const std::vector<glm::uvec3>& tris, int axis,
                          float onPlaneWithin, const SegmentBVH* modelOpen, float openReach);

} // namespace sf::qr
