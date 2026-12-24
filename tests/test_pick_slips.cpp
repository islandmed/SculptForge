// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// A ray never goes through a closed surface: not between two faces, not at a corner, not where the surface is seen from the side, not from far away
// (core/RayTriangle.h). A brush whose pick slipped through landed on whatever faces the pen behind the outline, 190 px away on a dense scan. How often it
// happened, with sizes: test_ray_slip.cpp (nightly).
#include "TestHarness.h"

#include "core/BVH.h"
#include "core/Mesh.h"
#include "core/Primitives.h"
#include "core/RayBvh.h"
#include "core/RayTriangle.h"
#include "core/SurfaceQuery.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <limits>
#include <random>
#include <utility>
#include <vector>

using namespace sf;

namespace {

// The first face the ray meets in doubles, of those near it (each box grown by far more than any rounding). Negative: none.
double firstInDoubles(const BVH& tree, const Mesh& m, const std::vector<float>& pad, const glm::vec3& eye, const glm::vec3& dir, uint32_t* face = nullptr) {
    std::vector<uint32_t> near;
    tree.rayTrianglesPadded(m, eye, dir, pad, 1e-5f * glm::length(eye), near);
    double best = -1.0;
    for (const uint32_t i : near) {
        const glm::dvec3 a(m.positions[m.triangles[i].x]), e1 = glm::dvec3(m.positions[m.triangles[i].y]) - a, e2 = glm::dvec3(m.positions[m.triangles[i].z]) - a, d(dir), p = glm::cross(d, e2), s = glm::dvec3(eye) - a, q = glm::cross(s, e1);
        const double det = glm::dot(e1, p), u = glm::dot(s, p) / det, v = glm::dot(d, q) / det, t = glm::dot(e2, q) / det;
        if (det != 0.0 && u >= 0.0 && v >= 0.0 && u + v <= 1.0 && t > 0.0 && (best < 0.0 || t < best)) {
            best = t;
            if (face) *face = i;
        }
    }
    return best;
}

// A ball of small faces where a scan in millimetres has them.
Mesh farBall(int levels) {
    Mesh m = makeIcosphere(levels, 400.0f);
    for (glm::vec3& p : m.positions) p += glm::vec3(357.5f, -321.0f, 789.7f);
    m.recomputeAllNormals();
    return m;
}

// The triangle test as it was, in floats throughout.
bool plainFloats(const glm::vec3& o, const glm::vec3& d, const glm::vec3& a, const glm::vec3& b, const glm::vec3& c, float& t) {
    const glm::vec3 e1 = b - a, e2 = c - a, p = glm::cross(d, e2);
    const float det = glm::dot(e1, p);
    if (std::abs(det) < 1e-12f) return false;
    const float inv = 1.0f / det;
    const glm::vec3 s = o - a;
    const float u = glm::dot(s, p) * inv;
    if (u < 0.0f || u > 1.0f) return false;
    const glm::vec3 q = glm::cross(s, e1);
    const float v = glm::dot(d, q) * inv;
    if (v < 0.0f || u + v > 1.0f) return false;
    t = glm::dot(e2, q) * inv;
    return t > 0.0f;
}

} // namespace

// Rays at corners, at places along edges and inside faces, 0.05 to 60 degrees off the face, from near and far. Doubles say what the ray meets first (at the
// ball's very outline the direction's own rounding can take it past). All three searches: the brushes' (BVH), the surface queries' and the baker's.
TEST(pick_slips_never_through_a_closed_surface) {
    const Mesh ball = farBall(7);
    BVH tree;
    tree.build(ball);
    TriangleBVH query;
    query.build(ball.positions, ball.triangles);
    RayBvh baker;
    baker.build(ball.positions, ball.triangles);
    const std::vector<float> pad(tree.nodeCount(), 0.0f);
    std::mt19937 dice(5);
    std::uniform_real_distribution<float> unit(0.0f, 1.0f);
    for (const float distance : {900.0f, 3535.0f, 10000.0f}) {
        int rays = 0, past = 0, lost[3] = {0, 0, 0}, beside[3] = {0, 0, 0};
        for (int r = 0; r < 60000; ++r) {
            const glm::uvec3 t = ball.triangles[size_t(unit(dice) * float(ball.triangles.size() - 1))];
            const glm::vec3 a = ball.positions[t.x], b = ball.positions[t.y], c = ball.positions[t.z], n = glm::normalize(glm::cross(b - a, c - a));
            const float slope = glm::radians(0.05f * std::pow(1200.0f, unit(dice))), turn = r % 2 ? 0.0f : 6.2831853f * unit(dice); // (half run along the edge itself)
            const glm::vec3 e = glm::normalize(b - a), along = e * std::cos(turn) + glm::cross(n, e) * std::sin(turn);
            const float s = unit(dice), u = unit(dice) * 0.5f, v = unit(dice) * 0.5f;
            const glm::vec3 at = r % 3 == 0 ? a : r % 3 == 1 ? a + (b - a) * s : a + (b - a) * u + (c - a) * v;
            const glm::vec3 eye = at - (along * std::cos(slope) - n * std::sin(slope)) * distance, dir = glm::normalize(at - eye);
            const double first = firstInDoubles(tree, ball, pad, eye, dir);
            ++rays, past += first < 0.0;
            RayHit hit;
            const float t0 = tree.raycast(ball, eye, dir, hit) ? hit.t : std::numeric_limits<float>::max();
            SurfaceHit found;
            const float t1 = query.raycast(eye, dir, std::numeric_limits<float>::max(), found) ? found.distance : std::numeric_limits<float>::max();
            RayHitInfo info;
            const float t2 = baker.nearest(eye, dir, 0.0f, 1e30f, 0.0f, info) ? info.t : std::numeric_limits<float>::max();
            const float got[3] = {t0, t1, t2};
            for (int k = 0; k < 3; ++k) {
                const bool met = got[k] < std::numeric_limits<float>::max();
                beside[k] += met && (first < 0.0 || double(got[k]) < first - 0.05); // (an edge is 3.46)
                lost[k] += first >= 0.0 && (!met || double(got[k]) > first + 0.05);
            }
        }
        std::printf("SLIPS from %.0f away: %d rays at a closed ball, %d pass it at the outline: gone through or met too far %d (brushes), %d (surface queries), %d (baker); met too near or beside it %d, %d, %d\n", double(distance), rays, past, lost[0],
                    lost[1], lost[2], beside[0], beside[1], beside[2]);
        CHECK(rays - past > 50000);
        for (int k = 0; k < 3; ++k) CHECK(lost[k] == 0 && beside[k] == 0);
    }
}

// One face by itself, the ray aimed inside it and just beside it: met where doubles say so, and not met where they say it passes by (by more than a
// millionth of the face). Floats alone err both ways: a face seen from the side is lost well inside, another is met that the ray never touches.
TEST(pick_slips_one_face_neither_lost_nor_met_beside) {
    std::mt19937 dice(12);
    std::uniform_real_distribution<double> unit(-1.0, 1.0);
    const auto way = [&] { return glm::normalize(glm::dvec3(unit(dice), unit(dice), unit(dice)) + glm::dvec3(1e-3)); };
    int cases = 0, met = 0, lost = 0, beside = 0, lostWide = 0;
    double worst = 0.0;
    for (int r = 0; r < 40000; ++r) {
        const glm::dvec3 at(357.526, -321.067, 789.718), d = way(), side = glm::normalize(glm::cross(d, way()));
        const double slope = 0.001 * std::pow(700.0, 0.5 + 0.5 * unit(dice)), distance = 10.0 * std::pow(1000.0, 0.5 + 0.5 * unit(dice));
        const glm::dvec3 n = d * -slope + side * std::sqrt(1.0 - slope * slope), t1 = glm::normalize(glm::cross(n, way())), t2 = glm::cross(n, t1);
        Mesh face;
        face.positions = {glm::vec3(at), glm::vec3(at + t1 * 0.4), glm::vec3(at + t1 * (0.2 + 0.1 * unit(dice)) + t2 * 0.35)};
        face.triangles = {glm::uvec3(0, 1, 2)};
        face.rebuildTopology();
        BVH tree;
        tree.build(face);
        const glm::dvec3 a(face.positions[0]), e1 = glm::dvec3(face.positions[1]) - a, e2 = glm::dvec3(face.positions[2]) - a;
        const glm::vec3 eye(at - d * distance), dir(glm::normalize(a + e1 * (0.5 + 0.7 * unit(dice)) + e2 * (0.5 + 0.7 * unit(dice)) - glm::dvec3(eye)));
        const glm::dvec3 nn = glm::cross(e1, e2);
        const double t = glm::dot(a - glm::dvec3(eye), nn) / glm::dot(glm::dvec3(dir), nn), len = glm::dot(nn, nn);
        const glm::dvec3 x = glm::dvec3(eye) + glm::dvec3(dir) * t - a;
        const double u = glm::dot(glm::cross(x, e2), nn) / len, v = glm::dot(glm::cross(e1, x), nn) / len, inside = std::min({u, v, 1.0 - u - v});
        if (std::abs(inside) < 1e-6) continue;
        ++cases, met += inside > 0.0;
        RayHit hit;
        const bool now = tree.raycast(face, eye, dir, hit);
        lost += inside > 0.0 && !now, lostWide += inside > 0.05 && !now, beside += inside < 0.0 && now;
        if (now && inside > 0.0) worst = std::max(worst, std::abs(double(hit.t) - t));
    }
    std::printf("SLIPS one face: %d rays, %d meet it: %d of these lost (%d well inside), %d of the others met; the distance at most %.5f units off\n", cases, met, lost, lostWide, beside, worst);
    CHECK(met > 8000 && cases - met > 8000);
    CHECK(lost == 0);
    CHECK(beside == 0);
    CHECK(worst < 0.05); // (an eighth of an edge)
}

// Where floats can tell, the pick is the one it was, to the bit; and where it isn't, it's the nearer to the truth of the two.
TEST(pick_slips_clear_picks_keep_their_bits) {
    const Mesh ball = makeIcosphere(4, 1.0f);
    BVH tree;
    tree.build(ball);
    const std::vector<float> pad(tree.nodeCount(), 0.0f);
    const glm::vec3 eye(0.3f, 0.2f, 4.0f);
    int met = 0, same = 0, clear = 0, clearSame = 0, worse = 0, through = 0, throughCured = 0;
    std::vector<uint32_t> near;
    for (int k = 0; k < 40; ++k) { // (20 seeds, each with its two numbers in both orders)
        std::mt19937 dice(k / 2);
        // (The same rays on every machine: the generator is fixed by the standard, its distributions aren't, nor is the order of one call's arguments.)
        const auto unit = [&dice] { return float(double(dice()) * 0x1p-31 - 1.0); };
        for (int r = 0; r < 20000; ++r) {
            const float one = unit(), two = unit();
            const glm::vec3 dir = glm::normalize((k % 2 ? glm::vec3(two, one, 0.0f) : glm::vec3(one, two, 0.0f)) * 0.99f - eye);
            float best = std::numeric_limits<float>::max(), t;
            size_t which = 0;
            tree.rayTrianglesPadded(ball, eye, dir, pad, 1e-4f, near); // (every face the ray comes near, by far more than any rounding)
            for (const uint32_t i : near) {
                const glm::uvec3& f = ball.triangles[i];
                if (plainFloats(eye, dir, ball.positions[f.x], ball.positions[f.y], ball.positions[f.z], t) && t < best) best = t, which = i;
            }
            RayHit hit;
            const bool now = tree.raycast(ball, eye, dir, hit), before = best < std::numeric_limits<float>::max();
            if (!now && !before) continue;
            ++met;
            const bool equal = now && before && hit.t == best;
            same += equal;
            uint32_t first = 0;
            const double right = firstInDoubles(tree, ball, pad, eye, dir, &first);
            const auto off = [&](bool meets, float at) { return meets && right >= 0.0 ? std::abs(double(at) - right) : meets == (right >= 0.0) ? 0.0 : 1e9; };
            worse += off(now, hit.t) > off(before, best);
            if (right < 0.0) continue; // (past the outline)
            if (off(before, best) > 0.01) ++through, throughCured += now && hit.triangle == first; // (as it was, it went through the first face)
            const glm::uvec3& f = ball.triangles[first];
            const glm::dvec3 a(ball.positions[f.x]), e1 = glm::dvec3(ball.positions[f.y]) - a, e2 = glm::dvec3(ball.positions[f.z]) - a, n = glm::cross(e1, e2), x = glm::dvec3(eye) + glm::dvec3(dir) * right - a;
            const double nn = glm::dot(n, n), u = glm::dot(glm::cross(x, e2), n) / nn, v = glm::dot(glm::cross(e1, x), n) / nn, slant = std::abs(glm::dot(glm::normalize(n), glm::dvec3(dir)));
            // The more slanted a face lies to the ray, the wider the rounding on it: so the room to its edges is measured as the ray sees it. (Floats
            // can't tell up to 0.00035 here, on 5 million rays.)
            if (std::min({u, v, 1.0 - u - v}) * slant < 0.001 || slant < 0.05) continue;
            ++clear, clearSame += equal && which == first && hit.triangle == first;
        }
    }
    std::printf("SLIPS picks on a ball: %d met, %d to the bit as before; of the %d away from an edge and not seen from the side %d; %d farther from doubles than before; before, %d went through the first face, %d of these meet it now\n", met, same, clear, clearSame, worse,
                through, throughCured);
    CHECK(clear > 40 * 16000);
    CHECK(clearSame == clear);
    CHECK(worse == 0);
    CHECK(throughCured == through);
    CHECK(double(same) > 0.995 * met);
}

// The faces round one ray of a dense scan, to the bit, seen from 3535 units away. The first is met well inside (doubles: u 0.0842, v 0.6722), and floats
// put the ray beside it (u -0.0471): the brush landed 188 px on. The fifth is passed by a hair, and floats meet it.
TEST(pick_slips_the_ray_that_went_through_a_scan) {
    const glm::vec3 eye(-0x1.c18c74p+10f, -0x1.85403ap+11f, 0x1.81ecfcp+9f), dir(0x1.38d56p-1f, 0x1.954e3p-1f, 0x1.4bdf68p-8f);
    const glm::vec3 corners[7][3] = {
        {{0x1.68de94p+8f, -0x1.3c8bcap+8f, 0x1.8a53c2p+9f}, {0x1.6984cp+8f, -0x1.3bbcdp+8f, 0x1.8a6a6cp+9f}, {0x1.6a39bep+8f, -0x1.3b10fcp+8f, 0x1.8b224p+9f}},
        {{0x1.689c7ap+8f, -0x1.3cdb4p+8f, 0x1.8a4adap+9f}, {0x1.68de94p+8f, -0x1.3c8bcap+8f, 0x1.8a53c2p+9f}, {0x1.6a39bep+8f, -0x1.3b10fcp+8f, 0x1.8b224p+9f}},
        {{0x1.6984cp+8f, -0x1.3bbcdp+8f, 0x1.8a6a6cp+9f}, {0x1.6a5a3cp+8f, -0x1.3aeaa2p+8f, 0x1.8b262ap+9f}, {0x1.6a39bep+8f, -0x1.3b10fcp+8f, 0x1.8b224p+9f}},
        {{0x1.845c44p+8f, -0x1.19569p+8f, 0x1.8b313cp+9f}, {0x1.839d12p+8f, -0x1.19fb16p+8f, 0x1.8ab8ccp+9f}, {0x1.84bfe8p+8f, -0x1.189252p+8f, 0x1.8b3e62p+9f}},
        {{0x1.f2c524p+8f, -0x1.15c864p+7f, 0x1.8b7c74p+9f}, {0x1.f1fdbp+8f, -0x1.156b9ep+7f, 0x1.8b8e8p+9f}, {0x1.f2b7bcp+8f, -0x1.149e94p+7f, 0x1.8b6426p+9f}},
        {{0x1.f1e3acp+8f, -0x1.1461p+7f, 0x1.8b74ccp+9f}, {0x1.f2b7bcp+8f, -0x1.149e94p+7f, 0x1.8b6426p+9f}, {0x1.f1fdbp+8f, -0x1.156b9ep+7f, 0x1.8b8e8p+9f}},
        {{0x1.6866eap+8f, -0x1.3cefcp+8f, 0x1.89a226p+9f}, {0x1.6984cp+8f, -0x1.3bbcdp+8f, 0x1.8a6a6cp+9f}, {0x1.68de94p+8f, -0x1.3c8bcap+8f, 0x1.8a53c2p+9f}}
    };
    const bool met[7] = {true, false, false, true, false, true, false};
    Mesh all;
    for (int i = 0; i < 7; ++i) {
        Mesh one;
        one.positions = {corners[i][0], corners[i][1], corners[i][2]}, one.triangles = {glm::uvec3(0, 1, 2)};
        one.rebuildTopology();
        BVH tree;
        tree.build(one);
        RayHit hit;
        CHECK(tree.raycast(one, eye, dir, hit) == met[i]);
        const uint32_t v = uint32_t(all.positions.size());
        for (const glm::vec3& c : corners[i]) all.positions.push_back(c);
        all.triangles.push_back(glm::uvec3(v, v + 1, v + 2));
    }
    all.rebuildTopology();
    BVH tree;
    tree.build(all);
    RayHit hit;
    CHECK(tree.raycast(all, eye, dir, hit) && hit.triangle == 0 && std::abs(hit.t - 3535.2209f) < 0.01f);
}

// The same at a face seen 2.5 degrees from the side, farther in from its edge's end (exactly: u 0.2497, v 0.0336), with the three beside it and all others the ray meets.
TEST(pick_slips_a_second_ray_that_went_through_a_scan) {
    const glm::vec3 eye(-0x1.9c10aap+10f, -0x1.6d2528p+11f, 0x1.4d9b6p+9f), dir(0x1.38b83p-1f, 0x1.954388p-1f, 0x1.5241fep-6f);
    const glm::vec3 corners[7][3] = {
        {{0x1.5efee4p+8f, -0x1.4a2e68p+8f, 0x1.6f248ep+9f}, {0x1.5ff63ep+8f, -0x1.493a0cp+8f, 0x1.70260ep+9f}, {0x1.5f21aep+8f, -0x1.4a0ebep+8f, 0x1.6f56ccp+9f}},
        {{0x1.5e1fap+8f, -0x1.4b1c1cp+8f, 0x1.6edab2p+9f}, {0x1.5ee53ep+8f, -0x1.4a4a6cp+8f, 0x1.6f1bf6p+9f}, {0x1.5f3cp+8f, -0x1.4a0f34p+8f, 0x1.6fe64cp+9f}},
        {{0x1.5f21aep+8f, -0x1.4a0ebep+8f, 0x1.6f56ccp+9f}, {0x1.5fa508p+8f, -0x1.49993ap+8f, 0x1.700a1p+9f}, {0x1.5f3cp+8f, -0x1.4a0f34p+8f, 0x1.6fe64cp+9f}},
        {{0x1.5efee4p+8f, -0x1.4a2e68p+8f, 0x1.6f248ep+9f}, {0x1.5fa784p+8f, -0x1.4976e4p+8f, 0x1.6f5c56p+9f}, {0x1.5ff63ep+8f, -0x1.493a0cp+8f, 0x1.70260ep+9f}},
        {{0x1.6d3faap+8f, -0x1.381744p+8f, 0x1.707bf2p+9f}, {0x1.6c5e2p+8f, -0x1.38e614p+8f, 0x1.6f8a6cp+9f}, {0x1.6cbbbcp+8f, -0x1.388746p+8f, 0x1.6fdd4ep+9f}},
        {{0x1.d2285cp+8f, -0x1.6b6af8p+7f, 0x1.719f56p+9f}, {0x1.cf9158p+8f, -0x1.6eb6ep+7f, 0x1.712666p+9f}, {0x1.cfdc08p+8f, -0x1.6f96ep+7f, 0x1.7134c6p+9f}},
        {{0x1.055bc6p+9f, -0x1.ac72c4p+6f, 0x1.7240e2p+9f}, {0x1.05a6f8p+9f, -0x1.ad7304p+6f, 0x1.726122p+9f}, {0x1.061deep+9f, -0x1.a9505p+6f, 0x1.71ec4ep+9f}}
    };
    const bool met[7] = {true, false, false, false, true, true, true};
    Mesh all;
    for (int i = 0; i < 7; ++i) {
        const uint32_t v = uint32_t(all.positions.size());
        for (const glm::vec3& c : corners[i]) all.positions.push_back(c);
        all.triangles.push_back(glm::uvec3(v, v + 1, v + 2));
        Mesh one;
        one.positions = {corners[i][0], corners[i][1], corners[i][2]}, one.triangles = {glm::uvec3(0, 1, 2)};
        one.rebuildTopology();
        BVH tree;
        tree.build(one);
        RayHit hit;
        CHECK(tree.raycast(one, eye, dir, hit) == met[i]);
    }
    all.rebuildTopology();
    BVH tree;
    tree.build(all);
    RayHit hit;
    CHECK(tree.raycast(all, eye, dir, hit) && hit.triangle == 0 && std::abs(hit.t - 3273.6846f) < 0.01f);
}

// Rays exactly on corners and edges of a grid, straight down: doubles hit zero there, and zero is inside.
TEST(pick_slips_straight_at_a_grid) {
    Mesh m;
    for (int y = 0; y <= 8; ++y)
        for (int x = 0; x <= 8; ++x) m.positions.push_back(glm::vec3(float(x), float(y), 0.0f));
    for (uint32_t y = 0; y < 8; ++y)
        for (uint32_t x = 0; x < 8; ++x) {
            const uint32_t a = y * 9 + x;
            m.triangles.push_back({a, a + 1, a + 10}), m.triangles.push_back({a, a + 10, a + 9});
        }
    m.rebuildTopology();
    BVH tree;
    tree.build(m);
    for (int y = 0; y <= 32; ++y)
        for (int x = 0; x <= 32; ++x) {
            RayHit hit;
            const glm::vec3 at(float(x) * 0.25f, float(y) * 0.25f, 0.0f);
            CHECK(tree.raycast(m, at + glm::vec3(0.0f, 0.0f, 1000.0f), glm::vec3(0.0f, 0.0f, -1.0f), hit) && hit.t == 1000.0f);
        }
}

// A ray exactly along the sides of the boxes the faces are kept in: a cube and a plate of many faces seen straight on, along each axis both ways, with the
// eye exactly before every corner, the outermost too, and a direction of 0 and of -0 beside it. (0 times the inverse of 0 took the ray out of the box.)
TEST(pick_slips_along_the_side_of_a_box) {
    int asked = 0, lost[3] = {0, 0, 0}, inner[3] = {0, 0, 0};
    for (const int n : {1, 8})
        for (int axis = 0; axis < 3; ++axis)
            for (const float way : {-1.0f, 1.0f})
                for (const float zero : {0.0f, -0.0f}) {
                    Mesh m;
                    const auto turned = [&](float x, float y, float z) { return axis == 0 ? glm::vec3(z, x, y) : axis == 1 ? glm::vec3(y, z, x) : glm::vec3(x, y, z); };
                    for (const float z : n == 1 ? std::vector<float>{-1.0f, 1.0f} : std::vector<float>{0.0f}) // (the two ends of a cube, or one plate)
                        for (int y = 0; y < n; ++y)
                            for (int x = 0; x < n; ++x) {
                                const float s = 2.0f / float(n), x0 = -1.0f + s * float(x), y0 = -1.0f + s * float(y);
                                const uint32_t v = uint32_t(m.positions.size());
                                for (const glm::vec2& c : {glm::vec2(0, 0), glm::vec2(1, 0), glm::vec2(1, 1), glm::vec2(0, 1)}) m.positions.push_back(turned(x0 + s * c.x, y0 + s * c.y, z));
                                m.triangles.push_back({v, v + 1, v + 2}), m.triangles.push_back({v, v + 2, v + 3});
                            }
                    if (n == 1) // (and its four sides)
                        for (const glm::uvec4& q : {glm::uvec4(0, 1, 5, 4), glm::uvec4(1, 2, 6, 5), glm::uvec4(2, 3, 7, 6), glm::uvec4(3, 0, 4, 7)})
                            m.triangles.push_back({q.x, q.y, q.z}), m.triangles.push_back({q.x, q.z, q.w});
                    m.rebuildTopology();
                    BVH tree;
                    tree.build(m);
                    TriangleBVH query;
                    query.build(m.positions, m.triangles);
                    RayBvh baker;
                    baker.build(m.positions, m.triangles);
                    const float want = n == 1 ? 3.0f : 4.0f;
                    for (int y = 0; y <= n; ++y)
                        for (int x = 0; x <= n; ++x) {
                            const float px = -1.0f + 2.0f * float(x) / float(n), py = -1.0f + 2.0f * float(y) / float(n);
                            const glm::vec3 eye = turned(px, py, -4.0f * way), dir = turned(zero, zero, way);
                            const bool inside = x > 0 && y > 0 && x < n && y < n;
                            RayHit hit;
                            SurfaceHit found;
                            RayHitInfo info;
                            const bool met[3] = {tree.raycast(m, eye, dir, hit) && hit.t == want, query.raycast(eye, dir, 100.0f, found) && found.distance == want, baker.nearest(eye, dir, 0.0f, 100.0f, 0.0f, info) && info.t == want};
                            ++asked;
                            for (int k = 0; k < 3; ++k) lost[k] += !met[k], inner[k] += !met[k] && inside;
                        }
                }
    std::printf("SLIPS along a box's side: %d rays straight at a cube's and a plate's corners: not met %d (brushes), %d (surface queries), %d (baker), of these inside the outline %d, %d, %d\n", asked, lost[0], lost[1], lost[2], inner[0], inner[1], inner[2]);
    for (const int l : lost) CHECK(l == 0);
}

// The same surface in trees of another build (its faces in another order, so other neighbours in every leaf): the same pick, to the bit. On a flat plate looked at
// square on, two faces beside an edge are met at one distance: the lower number, whichever leaf comes first.
TEST(pick_slips_the_tree_does_not_matter) {
    std::mt19937 dice(5);
    std::uniform_real_distribution<float> unit(-1.0f, 1.0f);
    Mesh plate;
    for (int y = 0; y <= 16; ++y)
        for (int x = 0; x <= 16; ++x) plate.positions.push_back(glm::vec3(0.37f * float(x), 0.37f * float(y), 0.1f));
    for (uint32_t y = 0; y < 16; ++y)
        for (uint32_t x = 0; x < 16; ++x) {
            const uint32_t a = y * 17 + x;
            plate.triangles.push_back({a, a + 1, a + 18}), plate.triangles.push_back({a, a + 18, a + 17});
        }
    const Mesh ball = makeIcosphere(4, 1.0f);
    int asked = 0, otherPlace = 0, otherFace = 0;
    for (const Mesh* from : {&static_cast<const Mesh&>(plate), &ball}) {
        std::vector<std::pair<glm::vec3, glm::vec3>> rays;
        if (from == &plate) {
            for (const glm::uvec3& t : plate.triangles)
                for (int k = 0; k < 3; ++k) // (corners and places along the edges)
                    for (const float s : {0.0f, 0.3f, 0.5f}) rays.push_back({glm::mix(plate.positions[t[k]], plate.positions[t[(k + 1) % 3]], s) + glm::vec3(0.0f, 0.0f, 7.3f), glm::vec3(0.0f, 0.0f, -1.0f)});
        } else {
            for (int i = 0; i < 4000; ++i) {
                const glm::vec3 eye(0.3f, 0.2f, 40.0f);
                rays.push_back({eye, glm::normalize(glm::vec3(unit(dice), unit(dice), 0.0f) - eye)});
            }
        }
        std::vector<float> first;
        std::vector<uint32_t> order(from->triangles.size());
        for (size_t i = 0; i < order.size(); ++i) order[i] = uint32_t(i);
        for (int build = 0; build < 6; ++build) {
            Mesh m;
            m.positions = from->positions;
            for (const uint32_t i : order) m.triangles.push_back(from->triangles[i]);
            m.rebuildTopology();
            BVH tree;
            tree.build(m);
            for (size_t r = 0; r < rays.size(); ++r) {
                RayHit hit;
                const bool met = tree.raycast(m, rays[r].first, rays[r].second, hit);
                // Of the faces met at this very distance, the lowest number (by asking each alone).
                if (met && from == &plate)
                    for (uint32_t i = 0; i < hit.triangle; ++i) {
                        const glm::uvec3& t = m.triangles[i];
                        RayTriangleHit at;
                        otherFace += rayTriangle(rays[r].first, rays[r].second, m.positions[t.x], m.positions[t.y], m.positions[t.z], at) && at.t == hit.t;
                    }
                const float t = met ? hit.t : -1.0f;
                if (build == 0) first.push_back(t);
                ++asked, otherPlace += first[r] != t;
            }
            std::shuffle(order.begin(), order.end(), dice);
        }
    }
    std::printf("SLIPS other trees of one surface: %d picks, %d at another distance, %d not the lowest number\n", asked, otherPlace, otherFace);
    CHECK(otherPlace == 0);
    CHECK(otherFace == 0);
}
