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
    std::string why;             // why the piece fell back to the legacy method
};

// False with `cancelled` set when the progress callback asked to stop, false with `why` when the method could not
// build a good result (the caller then uses the legacy method on that piece).
bool remeshPieceV2(const WorkMesh& piece, int axis, double wantQuads, const QRemeshOptions& opt, float diag,
                   const std::vector<QRemeshGuide>& guides, const std::function<bool(float)>& report,
                   FieldPieceResult& out, bool& cancelled);

// What a piece's result must not be, counted on the result against the piece it was made from (core/QRemeshCheck.cpp).
// Distances in quad edges of the size asked (h).
struct PieceCheck {
    size_t faces = 0;
    size_t nonManifold = 0; // edges with more than two faces or two facing the same way round, vertices with more than one fan
    size_t folded = 0;      // edges whose two faces lie back to back
    size_t zeroArea = 0;
    size_t strayOpen = 0;   // open edges away from the piece's own (its openings, the symmetry cut)
    size_t extraShells = 0; // loose pieces the piece doesn't have
    size_t poles = 0;       // vertices off the border with other than four quads
    float farthest = 0.0f;  // the sculpt point farthest from the result
    float most = 0.0f;      // 99.9 % of the sculpt points lie within this
    size_t defects() const { return nonManifold + folded + zeroArea + strayOpen + extraShells; }
    // Torn: not what anyone asked for. Kept wide on purpose, so an ordinary result is never sent round twice; measured on
    // the first run of this check over the test suite and the 2M head and bust:
    //  - a thin blade's edge and a horn's tip fold right over by design, and sound results of either method carry a few
    //    vertices with two fans and a few specks of their own (the legacy method on the head with Symmetry at 850k: 5 specks, 6
    //    such vertices), so those count only in numbers no sound result had;
    //  - torn ones are far beyond that: the head without Symmetry at 200k has 74 loose pieces, 418-644 stray open edges and
    //    78,000 poles (a sound layout: a few hundred), at 400k 11,000 loose pieces.
    // Broken: never handed over as if all were well (one loose piece or one new hole is enough). Pole-heavy alone (a tenth of the
    // vertices: the map lost its grid) is worth a second try with the legacy method, and the one with fewer poles stays, but it
    // is a whole mesh and is never refused.
    bool broken() const {
        return extraShells > faces / 50000 || nonManifold > 16 + faces / 5000 || strayOpen > 0 || folded + zeroArea > 64 + faces / 50 ||
               farthest > 6.0f;
    }
    bool torn() const { return broken() || poles > 64 + faces / 25; }
    // Refused: nothing is handed over when both methods' results have it. Narrower than broken(), which only asks for the
    // second method: a stray hole is left to the capping step after the pieces are joined (qremesh() caps it, and refuses what
    // it can't cap), and ONE far sample is a thin tip or strand both methods lost, not a tear: the distance refuses only when
    // the sculpt is off broadly (`most`). Such a result is handed over and the status line names what it lacks.
    bool refused() const {
        return extraShells > faces / 50000 || nonManifold > 16 + faces / 5000 || folded + zeroArea > 64 + faces / 50 || most > 6.0f;
    }
    bool lostThinPart() const { return farthest > 6.0f && most <= 6.0f; }
    bool betterThan(const PieceCheck& o) const {
        if (broken() != o.broken()) return !broken();
        if (!broken() && poles != o.poles) return poles < o.poles;
        if (defects() != o.defects()) return defects() < o.defects();
        return farthest < o.farthest;
    }
};
// `quick`: only loose pieces, open and non-manifold edges and folds (no poles, fans or distances: those stay 0), for the
// small Targets where a result is checked on every run.
PieceCheck checkPiece(const QuadMesh& result, const WorkMesh& piece, float h, bool quick = false);
// Tests only: called on each method's result for a piece before it is counted (to punch a hole, to flatten a tip). Empty otherwise.
extern std::function<void(QuadMesh&)> g_damageForTests;

// Symmetry: closes the bites of a half's open boundary (paths of open edges that leave the plane, within `onPlaneWithin` of
// it, and come back) with quads, so the mirror image leaves no slit across the middle; a path that mostly runs within
// `openReach` of `modelOpen` (the model's own open edges off the plane) is kept. Returns the bites closed. Both methods.
inline constexpr size_t kMaxBitePoints = 512;
size_t closeSymmetryBites(std::vector<glm::vec3>& P, std::vector<glm::uvec4>& quads, const std::vector<glm::uvec3>& tris, int axis,
                          float onPlaneWithin, const SegmentBVH* modelOpen, float openReach);

// Legacy method: the most triangles a piece's graph is refined to, from the memory free now (0: unknown). A pass that would
// cross it is left out whole, and a graph left about half as fine as asked tears the extraction, so it is high (a 2.2M-triangle
// head with Symmetry at 2M quads needs 13.8M and about 3.3 GB); with little free or unknown it stays at 4M, where such a
// Target is refused.
inline constexpr size_t kRefineLimitMost = 16'000'000;
size_t refineLimit(size_t availableBytes);

} // namespace sf::qr
