// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Quad Remesh counts a piece's result against the piece (qr::PieceCheck, core/QRemeshCheck.cpp) before it is kept: a result
// can be manifold and still be torn (a member's 2M head at a Target of 200k without Symmetry: 70 loose pieces and a torn
// neck, handed over as if all were well). What the count must say on any mesh: loose pieces, holes and a fold are torn;
// the piece's own openings and its own separate shells are not.
#include "TestHarness.h"

#include "core/Primitives.h"
#include "core/QRemeshInternal.h"

#include <cmath>
#include <vector>

using namespace sf;

namespace {

qr::WorkMesh pieceOf(const Mesh& m) {
    qr::WorkMesh w;
    w.P = m.positions;
    w.T = m.triangles;
    return w;
}

qr::QuadMesh resultOf(const qr::WorkMesh& w) { // (triangles: the count splits quads into them anyway)
    qr::QuadMesh q;
    q.P = w.P;
    q.tris = w.T;
    return q;
}

float edgeOf(const qr::WorkMesh& w) { return glm::distance(w.P[w.T[0].x], w.P[w.T[0].y]); }

// The sphere without the triangles below y = cut (an opening), only the vertices in use.
qr::WorkMesh openSphere(float cut) {
    const Mesh whole = makeQuadSphere(24, 2.0f);
    qr::WorkMesh w;
    std::vector<uint32_t> id(whole.vertexCount(), 0xffffffffu);
    for (glm::uvec3 t : whole.triangles) {
        if (whole.positions[t.x].y < cut || whole.positions[t.y].y < cut || whole.positions[t.z].y < cut) continue;
        for (int k = 0; k < 3; ++k) {
            uint32_t& to = id[t[k]];
            if (to == 0xffffffffu) to = uint32_t(w.P.size()), w.P.push_back(whole.positions[t[k]]);
            t[k] = to;
        }
        w.T.push_back(t);
    }
    return w;
}

} // namespace

TEST(qremesh_checked_invariant_a_sound_result_is_never_called_torn) {
    for (float cut : {-10.0f, -0.5f, 0.3f}) { // closed, a small opening, a large one
        const qr::WorkMesh piece = openSphere(cut);
        const qr::PieceCheck c = qr::checkPiece(resultOf(piece), piece, edgeOf(piece));
        CHECK(!c.torn());
        CHECK(c.defects() == 0);
        CHECK(c.farthest < 0.01f);
    }
    // A piece that is two shells itself (the symmetry cut can leave that): two shells in the result are its own.
    qr::WorkMesh two = openSphere(-10.0f);
    const uint32_t n = uint32_t(two.P.size());
    const size_t nt = two.T.size();
    for (uint32_t v = 0; v < n; ++v) two.P.push_back(two.P[v] + glm::vec3(5.0f, 0.0f, 0.0f));
    for (size_t t = 0; t < nt; ++t) two.T.push_back(two.T[t] + glm::uvec3(n));
    const qr::PieceCheck c = qr::checkPiece(resultOf(two), two, edgeOf(two));
    CHECK(c.extraShells == 0);
    CHECK(!c.torn());
}

TEST(qremesh_checked_invariant_loose_pieces_holes_and_folds_are_torn) {
    for (float cut : {-10.0f, -0.5f}) {
        const qr::WorkMesh piece = openSphere(cut);
        const float h = edgeOf(piece);
        { // a loose piece: one triangle of its own
            qr::QuadMesh r = resultOf(piece);
            const uint32_t n = uint32_t(r.P.size());
            r.P.push_back(r.P[r.tris[0].x] * 1.001f), r.P.push_back(r.P[r.tris[0].y] * 1.001f), r.P.push_back(r.P[r.tris[0].z] * 1.001f);
            r.tris.push_back({n, n + 1, n + 2});
            const qr::PieceCheck c = qr::checkPiece(r, piece, h);
            CHECK(c.extraShells == 1);
            CHECK(c.torn());
        }
        { // a hole where the piece has none
            qr::QuadMesh r = resultOf(piece);
            size_t top = 0;
            for (size_t t = 0; t < r.tris.size(); ++t)
                if (r.P[r.tris[t].x].y > r.P[r.tris[top].x].y) top = t;
            r.tris.erase(r.tris.begin() + std::ptrdiff_t(top));
            const qr::PieceCheck c = qr::checkPiece(r, piece, 0.2f * h); // (quads a fifth of the hole's size: it is no rim wobble)
            CHECK(c.strayOpen == 3);
            CHECK(c.torn());
        }
        { // an edge used by three faces
            qr::QuadMesh r = resultOf(piece);
            const uint32_t n = uint32_t(r.P.size());
            r.P.push_back(r.P[r.tris[0].z] * 1.2f);
            r.tris.push_back({r.tris[0].x, r.tris[0].y, n});
            const qr::PieceCheck c = qr::checkPiece(r, piece, h);
            CHECK(c.nonManifold > 0); // (counted; one alone is not called torn: sound results of both methods carry a few)
        }
    }
}

// Far off the sculpt: a result half the piece's size is whole, closed, and wrong.
TEST(qremesh_checked_invariant_a_result_far_off_the_sculpt_is_torn) {
    const qr::WorkMesh piece = openSphere(-10.0f);
    qr::QuadMesh r = resultOf(piece);
    for (glm::vec3& p : r.P) p *= 0.5f;
    const qr::PieceCheck c = qr::checkPiece(r, piece, 0.05f);
    CHECK(c.farthest > 6.0f);
    CHECK(c.torn());
    CHECK(qr::checkPiece(resultOf(piece), piece, 0.05f).betterThan(c));
}
