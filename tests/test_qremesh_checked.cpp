// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Quad Remesh counts a piece's result against the piece (qr::PieceCheck, core/QRemeshCheck.cpp) before it is kept: a result
// can be manifold and still be torn (a member's 2M head at a Target of 200k without Symmetry: 70 loose pieces and a torn
// neck, handed over as if all were well). What the count must say on any mesh: loose pieces, holes and a fold are torn;
// the piece's own openings and its own separate shells are not.
#include "TestHarness.h"

#include "core/CloseHoles.h"
#include "core/MeshCheck.h"
#include "core/Primitives.h"
#include "core/QRemesh.h"
#include "core/QRemeshInternal.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <string>
#include <utility>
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

namespace {

// Both methods' results for a piece are damaged the same way while one of these lives (qr::g_damageForTests).
struct Damage {
    explicit Damage(std::function<void(qr::QuadMesh&)> f) { qr::g_damageForTests = std::move(f); }
    ~Damage() { qr::g_damageForTests = nullptr; }
};

// The quad lowest on the model is taken out: one small hole, four open edges the model does not have.
void punchLowestQuad(qr::QuadMesh& m) {
    if (m.quads.empty()) return;
    size_t at = 0;
    float low = 1e30f;
    for (size_t i = 0; i < m.quads.size(); ++i) {
        const glm::uvec4 q = m.quads[i];
        const float y = m.P[q.x].y + m.P[q.y].y + m.P[q.z].y + m.P[q.w].y;
        if (y < low) low = y, at = i;
    }
    m.quads.erase(m.quads.begin() + std::ptrdiff_t(at));
}

Mesh openAtTheTop(Mesh m, float above) {
    std::vector<glm::uvec3> kept;
    for (const glm::uvec3& t : m.triangles)
        if ((m.positions[t.x].y + m.positions[t.y].y + m.positions[t.z].y) / 3.0f < above) kept.push_back(t);
    m.triangles = kept;
    m.quadPartners.clear();
    m.rebuildTopology();
    m.recomputeAllNormals();
    return m;
}

} // namespace

// A small hole in both methods' results is no reason to refuse: the capping step after the pieces are joined closes it, as it
// did before results were counted (cto, 12-23). Closed model: handed over closed. Open model: only its own opening is left.
TEST(qremesh_checked_invariant_a_small_hole_in_both_results_is_capped_not_refused) {
    const Damage damage(punchLowestQuad);
    QRemeshOptions o;
    o.targetQuads = 52000; // (counted: 50,000 and more a piece)
    {
        const Mesh ball = makeIcosphere(6);
        Mesh out;
        std::string error;
        QRemeshStats st;
        const bool ok = qremesh(ball, o, out, error, {}, &st);
        std::printf("  closed: %s, %zu open edges, %zu capped, %zu refused pieces %s\n", ok ? "handed over" : "REFUSED",
                    ok ? topologyReport(out).boundaryEdges : size_t(0), st.holesClosed, st.badPieces, error.c_str());
        CHECK(ok);
        if (ok) {
            CHECK(topologyReport(out).boundaryEdges == size_t(0));
            CHECK(st.holesClosed > 0);
            CHECK(st.badPieces == size_t(0));
        }
    }
}

TEST(qremesh_checked_invariant_a_small_hole_in_both_results_of_an_open_model_is_capped) {
    const Damage damage(punchLowestQuad);
    QRemeshOptions o;
    o.targetQuads = 52000;
    {
        const Mesh cup = openAtTheTop(makeIcosphere(6), 0.6f);
        const size_t ownLoops = boundaryLoops(cup).size();
        Mesh out;
        std::string error;
        QRemeshStats st;
        const bool ok = qremesh(cup, o, out, error, {}, &st);
        std::printf("  open: %s, %zu loops (the model has %zu), %zu edges on new holes, %zu capped %s\n", ok ? "handed over" : "REFUSED",
                    ok ? boundaryLoops(out).size() : size_t(0), ownLoops, ok ? newRemeshHoleEdges(cup, out) : size_t(0), st.newHolesClosed,
                    error.c_str());
        CHECK(ok);
        if (ok) {
            CHECK(newRemeshHoleEdges(cup, out) == size_t(0));
            // Promised: the punched hole is capped (above and below), and along the model's own opening there is one rim, or the
            // remark: never more rims without a word. (Which of the two hangs on the last digit of the arithmetic: one rim on
            // Linux, two thin gaps along it on Windows.)
            CHECK(boundaryLoops(out).size() == ownLoops || st.keptNick > 0);
            CHECK(st.newHolesClosed > 0);
        }
    }
}

// A notch both methods cut into the model's own open rim is no hole of its own: nothing to cap. The result is handed over
// and the notch is counted, for the remark under the Quad Remesh button; a clean rim counts none (the test above).
TEST(qremesh_checked_invariant_a_nick_in_the_open_rim_is_handed_over_and_named) {
    const Damage damage([](qr::QuadMesh& m) { // the quads of a narrow strip down from the rim are gone in both results
        std::vector<glm::uvec4> kept;
        for (const glm::uvec4& q : m.quads) {
            const glm::vec3 c = 0.25f * (m.P[q.x] + m.P[q.y] + m.P[q.z] + m.P[q.w]);
            if (!(c.y > 0.5f && c.x > 0.0f && std::abs(c.z) < 0.05f)) kept.push_back(q);
        }
        m.quads = kept;
    });
    QRemeshOptions o;
    o.targetQuads = 52000;
    const Mesh cup = openAtTheTop(makeIcosphere(6), 0.6f);
    Mesh out;
    std::string error;
    QRemeshStats st;
    const bool ok = qremesh(cup, o, out, error, {}, &st);
    std::printf("  nicked rim: %s, %zu loops (the model has %zu), %zu edges of the nick, %zu refused pieces %s\n", ok ? "handed over" : "REFUSED",
                ok ? boundaryLoops(out).size() : size_t(0), boundaryLoops(cup).size(), st.keptNick, st.badPieces, error.c_str());
    CHECK(ok);
    CHECK(st.badPieces == size_t(0));
    CHECK(st.keptNick >= size_t(4));
    if (ok) {
        CHECK(nickedRimEdges(cup, out) == st.keptNick);
        CHECK(boundaryLoops(out).size() == boundaryLoops(cup).size());
        CHECK(nickedRimEdges(cup, cup) == size_t(0));
    }
}

// The same through the whole remesh, on every system: both results lose one quad that touches the rim with a single corner.
// And the open model turned a little, the way Windows made such a gap by itself: one rim, or the remark.
TEST(qremesh_checked_invariant_a_gap_along_the_open_rim_is_named) {
    const Mesh cup = openAtTheTop(makeIcosphere(6), 0.6f);
    QRemeshOptions o;
    o.targetQuads = 52000;
    const Damage damage([](qr::QuadMesh& m) {
        std::map<std::pair<uint32_t, uint32_t>, int> uses;
        const auto edge = [](uint32_t a, uint32_t b) { return std::make_pair(std::min(a, b), std::max(a, b)); };
        for (const glm::uvec4& q : m.quads)
            for (int k = 0; k < 4; ++k) ++uses[edge(q[k], q[(k + 1) % 4])];
        for (const glm::uvec3& t : m.tris)
            for (int k = 0; k < 3; ++k) ++uses[edge(t[k], t[(k + 1) % 3])];
        std::vector<uint8_t> onRim(m.P.size(), 0);
        for (const auto& [e, n] : uses)
            if (n == 1) onRim[e.first] = onRim[e.second] = 1;
        for (size_t i = 0; i < m.quads.size(); ++i) {
            const glm::uvec4 q = m.quads[i];
            if (onRim[q.x] + onRim[q.y] + onRim[q.z] + onRim[q.w] != 1) continue;
            m.quads.erase(m.quads.begin() + std::ptrdiff_t(i));
            break;
        }
    });
    Mesh out;
    std::string error;
    QRemeshStats st;
    const bool ok = qremesh(cup, o, out, error, {}, &st);
    std::printf("  gap at the rim: %s, %zu rims, %zu edges named %s\n", ok ? "handed over" : "REFUSED", ok ? boundaryLoops(out).size() : size_t(0),
                st.keptNick, error.c_str());
    CHECK(ok);
    CHECK(st.keptNick >= size_t(4));
    if (ok) CHECK(boundaryLoops(out).size() > boundaryLoops(cup).size());
}

TEST(qremesh_checked_invariant_a_turned_open_model_has_one_rim_or_the_remark) {
    Mesh cup = openAtTheTop(makeIcosphere(6), 0.6f);
    const float c = std::cos(0.0063f), s = std::sin(0.0063f);
    for (glm::vec3& p : cup.positions) p = {c * p.x + s * p.z, p.y, c * p.z - s * p.x};
    cup.recomputeAllNormals();
    QRemeshOptions o;
    o.targetQuads = 52000;
    const Damage damage(punchLowestQuad); // (as in the run that showed it; the hole itself is capped)
    Mesh out;
    std::string error;
    QRemeshStats st;
    const bool ok = qremesh(cup, o, out, error, {}, &st);
    std::printf("  turned: %s, %zu rims, %zu edges named, %zu capped %s\n", ok ? "handed over" : "REFUSED", ok ? boundaryLoops(out).size() : size_t(0),
                st.keptNick, st.newHolesClosed, error.c_str());
    CHECK(ok);
    if (ok) {
        CHECK(newRemeshHoleEdges(cup, out) == size_t(0));
        CHECK(st.newHolesClosed > 0);
        CHECK(boundaryLoops(out).size() == boundaryLoops(cup).size() || st.keptNick > 0);
    }
}

// A gap in the outermost row that touches the rim in one point lies too near the model's opening to be a new hole: it is
// counted as a nick, all its edges; the model against itself counts nothing, with one opening or two.
TEST(qremesh_checked_a_gap_along_the_open_rim_counts_as_a_nick) {
    Mesh cup = openAtTheTop(makeIcosphere(5), 0.6f);
    CHECK(nickedRimEdges(cup, cup) == size_t(0));
    std::vector<uint8_t> onRim(cup.positions.size(), 0);
    for (const std::vector<uint32_t>& loop : boundaryLoops(cup))
        for (uint32_t v : loop) onRim[v] = 1;
    Mesh gap = cup;
    for (size_t t = 0; t < gap.triangles.size(); ++t) { // the first triangle with just one corner on the rim
        const glm::uvec3 c = gap.triangles[t];
        if (onRim[c.x] + onRim[c.y] + onRim[c.z] != 1) continue;
        gap.triangles.erase(gap.triangles.begin() + std::ptrdiff_t(t));
        break;
    }
    gap.quadPartners.clear();
    gap.rebuildTopology();
    CHECK(gap.triangles.size() + 1 == cup.triangles.size());
    CHECK(boundaryLoops(gap).size() == size_t(2));
    CHECK(newRemeshHoleEdges(cup, gap) == size_t(0));
    CHECK(nickedRimEdges(cup, gap) == size_t(3));

    std::vector<glm::uvec3> band; // open at both ends: two openings, a rim each
    for (const glm::uvec3& t : cup.triangles)
        if ((cup.positions[t.x].y + cup.positions[t.y].y + cup.positions[t.z].y) / 3.0f > -0.6f) band.push_back(t);
    Mesh tube = cup;
    tube.triangles = band;
    tube.quadPartners.clear();
    tube.rebuildTopology();
    CHECK(nickedRimEdges(tube, tube) == size_t(0));
}

// One thin tip both methods lose is not a tear: one far spot, the rest close. The result is handed over and the flaw is
// counted for the status line; a result off the sculpt broadly is still refused.
TEST(qremesh_checked_invariant_a_lost_thin_tip_is_handed_over_and_named) {
    Mesh ball = makeIcosphere(6);
    for (glm::vec3& p : ball.positions) { // a thin tip at the top: under 0.1 % of the surface, about ten quad edges high
        const float angle = std::acos(std::clamp(glm::normalize(p).y, -1.0f, 1.0f));
        if (angle < 0.035f) p *= 1.0f + 0.22f * (1.0f - angle / 0.035f);
    }
    ball.recomputeAllNormals();
    const Damage damage([](qr::QuadMesh& m) { // the tip is gone in both results: pressed back onto the ball
        for (glm::vec3& p : m.P)
            if (glm::length(p) > 1.003f) p = glm::normalize(p);
    });
    QRemeshOptions o;
    o.targetQuads = 52000;
    Mesh out;
    std::string error;
    QRemeshStats st;
    const bool ok = qremesh(ball, o, out, error, {}, &st);
    std::printf("  lost tip: %s, %zu pieces with a far spot, %zu refused %s\n", ok ? "handed over" : "REFUSED", st.keptFar, st.badPieces, error.c_str());
    CHECK(ok);
    CHECK(st.keptFar > 0);
    CHECK(st.badPieces == size_t(0));

    // The count itself: a far spot alone asks for the second method but is not refused; broadly off is refused.
    qr::PieceCheck tip;
    tip.faces = 50000, tip.farthest = 40.0f, tip.most = 0.4f;
    CHECK(tip.broken());
    CHECK(!tip.refused());
    CHECK(tip.lostThinPart());
    qr::PieceCheck off = tip;
    off.most = 9.0f;
    CHECK(off.refused());
    CHECK(!off.lostThinPart());
    qr::PieceCheck hole;
    hole.faces = 50000, hole.strayOpen = 4;
    CHECK(hole.broken());
    CHECK(!hole.refused());
    qr::PieceCheck loose;
    loose.faces = 50000, loose.extraShells = 3;
    CHECK(loose.refused());
}
