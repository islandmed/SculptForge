// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// mirrorPairs() and mirrorPairsAmong(): which points are each other's mirror image as a stroke starts, how surely, and how one moves with the other.
#include "TestHarness.h"

#include "core/MirrorPairs.h"
#include "core/Primitives.h"

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>
#include <numeric>
#include <vector>

using namespace sf;

namespace {

using Kind = MirrorPair::Kind;

struct Ball {
    Mesh mesh;
    SymCopy copy;
    float edge = 0.0f; // the shortest
};

Ball ball(glm::vec3 pivot, float turned) {
    Ball b;
    const glm::mat3 turn(glm::rotate(glm::mat4(1.0f), glm::radians(turned), glm::normalize(glm::vec3(0.3f, 1.0f, 0.5f))));
    Symmetry sym{true, false, false};
    sym.local = true, sym.pivot = pivot, sym.frame = turn;
    b.copy = symmetryCopies(sym).at(1);
    b.mesh = makeQuadSphere(24, 2.0f);
    for (glm::vec3& p : b.mesh.positions) p = turn * p + pivot;
    b.mesh.recomputeAllNormals();
    b.edge = 1e30f;
    for (uint32_t v = 0; v < b.mesh.vertexCount(); ++v)
        for (uint32_t o : b.mesh.neighbors(v)) b.edge = std::min(b.edge, glm::distance(b.mesh.positions[v], b.mesh.positions[o]));
    return b;
}

std::vector<uint32_t> all(const Mesh& m) {
    std::vector<uint32_t> v(m.vertexCount());
    std::iota(v.begin(), v.end(), 0u);
    return v;
}
bool same(const std::vector<MirrorPair>& a, const std::vector<MirrorPair>& b) {
    return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), [](const MirrorPair& x, const MirrorPair& y) { return x.twin == y.twin && x.kind == y.kind; });
}

struct Place {
    glm::vec3 pivot;
    float turned;
};
const Place kPlaces[] = {{{0.0f, 0.0f, 0.0f}, 0.0f}, {{0.37f, 0.21f, -0.11f}, 0.0f}, {{0.37f, 0.21f, -0.11f}, 30.0f}};

} // namespace

TEST(mirror_pairs_strict_wide_and_none) {
    for (const Place& place : kPlaces) {
        Ball b = ball(place.pivot, place.turned);
        Mesh& m = b.mesh;
        const std::vector<uint32_t> points = all(m);
        const auto now = [&](uint32_t v) { return m.positions[v]; };
        const auto lay = mirrorTwins(m, b.copy);
        std::vector<MirrorPair> as, few;
        mirrorPairs(m, *lay, now, points, as);
        // As it came: all but those on the plane, and just the ones the lay takes.
        size_t strict = 0, alone = 0;
        for (uint32_t v : points) {
            strict += as[v].kind == Kind::Strict, alone += as[v].kind == Kind::None;
            CHECK(as[v].kind != Kind::Wide && as[v].twin == lay->at(m, v));
        }
        CHECK(strict > 3000 && alone > 50 && alone < 200);
        // One of every seventh pair a fiftieth of an edge aside, of every eleventh three tenths of one.
        const float tolerance = 0.05f * b.edge;
        std::vector<Kind> want(m.vertexCount(), Kind::None);
        for (uint32_t v : points) want[v] = as[v].kind;
        for (uint32_t v : points) {
            const uint32_t t = as[v].twin;
            if (t <= v) continue;
            if (v % 7 == 0) m.positions[v] += glm::vec3(0.0f, 0.02f * b.edge, 0.0f), want[v] = want[t] = Kind::Wide;
            else if (v % 11 == 0) m.positions[v] += glm::vec3(0.0f, 0.3f * b.edge, 0.0f), want[v] = want[t] = Kind::None;
        }
        const std::vector<MirrorPair> before = as;
        const auto list = mirrorTwins(m, b.copy, tolerance);
        CHECK(!list->fits(m, b.copy)); // (never the lay's)
        mirrorPairs(m, *list, now, points, as);
        size_t wrong = 0, wide = 0;
        for (uint32_t v : points) {
            wide += as[v].kind == Kind::Wide;
            wrong += as[v].kind != want[v] || as[v].twin != (want[v] == Kind::None ? v : before[v].twin);
        }
        CHECK(wrong == 0 && wide > 300);
        // Without a tolerance those aside are none.
        mirrorPairs(m, *mirrorTwins(m, b.copy), now, points, few);
        for (uint32_t v : points) CHECK(few[v].kind == (want[v] == Kind::Strict ? Kind::Strict : Kind::None));
        // Looked for among the points alone: the same, in whatever order they are named.
        mirrorPairsAmong(m, b.copy, tolerance, now, points, few);
        CHECK(same(as, few));
        const std::vector<uint32_t> back(points.rbegin(), points.rend());
        mirrorPairsAmong(m, b.copy, tolerance, now, back, few);
        std::reverse(few.begin(), few.end());
        CHECK(same(as, few));
    }
}

TEST(mirror_pairs_among_a_patch) {
    for (const Place& place : kPlaces) {
        const Ball b = ball(place.pivot, place.turned);
        const Mesh& m = b.mesh;
        const float tolerance = 0.05f * b.edge;
        const auto start = [&](uint32_t v) { return m.positions[v]; };
        std::vector<MirrorPair> whole, got;
        mirrorPairs(m, *mirrorTwins(m, b.copy, tolerance), start, all(m), whole);
        // A patch with both sides, one point of it without its twin: that one is alone until the twin comes along.
        std::vector<uint32_t> patch;
        uint32_t late = ~0u;
        for (uint32_t v = 0; v < m.vertexCount(); ++v) {
            const auto near = [&](uint32_t p) { return glm::distance(m.positions[p], place.pivot + glm::vec3(0.0f, 1.0f, 0.0f)) < 0.6f; };
            if (!near(v) && !near(whole[v].twin)) continue;
            if (late == ~0u && whole[v].kind == Kind::Strict) late = v;
            else patch.push_back(v);
        }
        CHECK(late != ~0u && patch.size() > 200 && patch.size() < m.vertexCount() / 2);
        mirrorPairsAmong(m, b.copy, tolerance, start, patch, got);
        size_t wrong = 0;
        for (size_t i = 0; i < patch.size(); ++i) {
            const MirrorPair w = patch[i] == whole[late].twin ? MirrorPair{patch[i], Kind::None} : whole[patch[i]];
            wrong += got[i].twin != w.twin || got[i].kind != w.kind;
        }
        CHECK(wrong == 0);
        mirrorPairsAmong(m, b.copy, tolerance, start, std::vector<uint32_t>{whole[late].twin, late}, got);
        CHECK(got.size() == 2 && got[0].twin == late && got[1].twin == whole[late].twin && got[0].kind == Kind::Strict && got[1].kind == Kind::Strict);
        mirrorPairsAmong(m, b.copy, tolerance, start, {}, got);
        CHECK(got.empty());
        // The places as the stroke began count, not where the points are by now.
        Mesh moved = m;
        for (uint32_t v : patch) moved.positions[v] += glm::vec3(0.3f, 0.1f * float(v % 3), 0.0f);
        std::vector<MirrorPair> later;
        mirrorPairsAmong(m, b.copy, tolerance, start, patch, got), mirrorPairsAmong(moved, b.copy, tolerance, start, patch, later);
        CHECK(same(got, later));
    }
}

TEST(mirror_pairs_moves) {
    for (const Place& place : kPlaces) {
        const Ball b = ball(place.pivot, place.turned);
        std::vector<MirrorPair> as;
        mirrorPairs(b.mesh, *mirrorTwins(b.mesh, b.copy), [&](uint32_t v) { return b.mesh.positions[v]; }, all(b.mesh), as);
        size_t beside = 0;
        for (uint32_t v = 0; v < b.mesh.vertexCount(); ++v) {
            if (as[v].kind != Kind::Strict) continue;
            const glm::vec3 from = b.mesh.positions[v], twin = b.mesh.positions[as[v].twin], move(0.013f, -0.021f * float(v % 5), 0.017f);
            const glm::vec3 to = b.copy.point(twin + move), got = from + twinsImage(b.copy, from, twin + move);
            const glm::vec3 off = glm::abs(got - to);
            beside += got != to;
            CHECK(std::max({off.x, off.y, off.z}) <= MirrorTwins::within(from, to, b.copy.pivot) / MirrorTwins::kBits);
            CHECK(glm::distance(from + twinsMove(b.copy, move), to) < 1.0e-6f);
        }
        CHECK(beside < 40); // (where a coordinate passes 0)
    }
}
