// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Each leaf's distinct corners, kept beside the owner list (core/BVH.h): a refit that reads them leaves the boxes the triangles give, and
// whatever happens to the mesh between and within strokes, a tree with the list and one that never had it leave the same model.
#include "TestHarness.h"

#include "core/BVH.h"
#include "core/Document.h"
#include "core/Primitives.h"

#include <algorithm>
#include <cstring>
#include <functional>
#include <random>
#include <vector>

using namespace sf;

namespace {

bool sameBoxes(const BVH& a, const BVH& b) {
    if (a.nodeCount() != b.nodeCount()) return false;
    for (uint32_t i = 0; i < a.nodeCount(); ++i)
        if (a.nodeBox(i).min != b.nodeBox(i).min || a.nodeBox(i).max != b.nodeBox(i).max) return false;
    return true;
}

// Brushes push the surface about; the tree with the corners and the plain one are refitted after each.
void pushAndCompare(Mesh& m, bool wantCorners) {
    BVH corners, plain;
    corners.build(m);
    corners.addVertexOwners(m);
    plain.build(m);
    CHECK(corners.hasVertexOwners());
    CHECK(corners.hasLeafCorners() == wantCorners);
    CHECK(!plain.hasLeafCorners());
    std::mt19937 rng(3);
    std::uniform_real_distribution<float> u(-0.2f, 0.2f);
    std::vector<uint32_t> a, b;
    size_t moved = 0;
    for (int k = 0; k < 12; ++k) {
        const glm::vec3 c = m.positions[rng() % m.vertexCount()];
        const float r = k % 3 == 0 ? 0.08f : k % 3 == 1 ? 0.4f : 1.3f;
        corners.queryVertices(m, c, r, a);
        plain.queryVertices(m, c, r, b);
        CHECK(a == b);
        for (uint32_t v : a) m.positions[v] += glm::vec3(u(rng), u(rng), u(rng));
        moved += a.size();
        corners.refitQueried(m);
        plain.refitQueried(m);
        CHECK(corners.tight(m));
        CHECK(sameBoxes(corners, plain));
    }
    CHECK(moved > m.vertexCount());
}

uint64_t bits(const std::vector<glm::vec3>& a) {
    uint64_t h = 1469598103934665603ull;
    const auto* b = reinterpret_cast<const unsigned char*>(a.data());
    for (size_t i = 0, n = a.size() * sizeof(glm::vec3); i < n; ++i) h = (h ^ b[i]) * 1099511628211ull;
    return h;
}

// Two documents that go through the same steps: one gets the list again whenever the app would have had time for it, the other never.
struct Pair {
    Document with, without;
    int strokes = 0, withCorners = 0;

    explicit Pair(const Mesh& m) {
        for (Document* d : {&with, &without}) {
            d->mesh = m;
            d->mesh.rebuildTopology();
            d->mesh.recomputeAllNormals();
            d->bvh.build(d->mesh);
        }
    }
    void each(const std::function<void(Document&)>& f) { f(with), f(without); }
    void idle() { with.bvh.addVertexOwners(with.mesh); }

    // A stroke of overlapping dabs along +X. `during`: what happens between its fourth and fifth dab.
    void stroke(BrushType type, float radius, glm::vec3 from, const std::function<void(Document&)>& during = {}, const std::function<void(DabParams&, int)>& change = {},
                bool batched = false, Symmetry sym = {false, false, false}) {
        withCorners += with.bvh.hasLeafCorners() ? 1 : 0;
        ++strokes;
        each([&](Document& d) {
            Sculptor& s = d.sculptor;
            s.adaptiveDabs = s.analyticNormals = batched;
            s.beginStroke(d.mesh, brushName(type));
            for (int i = 0; i < 9; ++i) {
                if (i == 4 && during) {
                    s.flushDraft(d.mesh, d.bvh);
                    during(d);
                }
                DabParams p;
                RayHit hit;
                const int along = i < 6 ? i : 11 - i; // (there and a little back)
                if (!d.bvh.raycast(d.mesh, from + glm::vec3(0.12f * radius * float(along), 0.0f, 3.0f), glm::vec3(0, 0, -1), hit)) continue;
                p.center = hit.position, p.pickNormal = hit.normal, p.pickDir = p.viewDir = glm::vec3(0, 0, -1);
                p.radius = radius, p.strength = 0.6f;
                p.strokeDelta = i ? glm::vec3(0.12f * radius, 0.0f, 0.0f) : glm::vec3(0.0f);
                if (change) change(p, i);
                s.dab(d.mesh, d.bvh, type, p, sym);
                CHECK(d.bvh.tight(d.mesh));
            }
            s.flushDraft(d.mesh, d.bvh);
            d.undo.push(s.endStroke());
        });
        compare();
    }
    void compare() {
        CHECK(with.mesh.triangles == without.mesh.triangles);
        CHECK(bits(with.mesh.positions) == bits(without.mesh.positions));
        CHECK(bits(with.mesh.normals) == bits(without.mesh.normals));
        CHECK(with.undo.undoCount() == without.undo.undoCount());
        CHECK(with.bvh.tight(with.mesh));
        CHECK(sameBoxes(with.bvh, without.bvh));
    }
};

} // namespace

TEST(leaf_corners_invariant_a_refit_leaves_the_boxes_the_triangles_give) {
    Mesh ball = makeIcosphere(6);
    pushAndCompare(ball, true);
    Mesh plane = makePlane(90);
    pushAndCompare(plane, true);
    // Every triangle with corners of its own: nothing is borrowed.
    Mesh loose, from = makeIcosphere(5);
    for (const glm::uvec3& t : from.triangles) {
        const uint32_t at = static_cast<uint32_t>(loose.positions.size());
        for (int c = 0; c < 3; ++c) loose.positions.push_back(from.positions[t[c]]);
        loose.triangles.push_back({at, at + 1, at + 2});
    }
    pushAndCompare(loose, true);
}

// A few hundred triangles with one centre stay in one leaf, far over the usual sixteen.
TEST(leaf_corners_invariant_a_leaf_of_many_triangles_with_one_centre) {
    Mesh m = makeIcosphere(5);
    const uint32_t at = static_cast<uint32_t>(m.positions.size());
    for (int k = 0; k < 400; ++k) {
        const float a = 0.013f * float(k);
        const glm::vec3 x(std::cos(a), std::sin(a), 0.0f), y(-std::sin(a), std::cos(a), 0.0f);
        const glm::vec3 p = 0.5f * x, q = -0.25f * x + 0.4f * y;
        m.positions.push_back(p), m.positions.push_back(q), m.positions.push_back(-p - q);
        m.triangles.push_back({at + 3 * uint32_t(k), at + 3 * uint32_t(k) + 1, at + 3 * uint32_t(k) + 2});
    }
    pushAndCompare(m, true);
}

// A Part scaled to a point: its 327,680 triangles, which share their corners, have one centre and stay in one leaf. Finding that leaf's distinct
// corners one by one would take many seconds in a single idle step: the list is made without the corners. Beside a ball, the point's triangles
// are divided over a few leaves (the tree is cut at the middle triangle), each still far too large.
TEST(leaf_corners_invariant_a_part_scaled_to_a_point_takes_no_time) {
    Mesh point = makeIcosphere(7);
    std::fill(point.positions.begin(), point.positions.end(), glm::vec3(0.1f, 0.2f, 0.3f));
    Mesh both = makeIcosphere(5);
    const uint32_t at = static_cast<uint32_t>(both.positions.size());
    both.positions.insert(both.positions.end(), point.positions.begin(), point.positions.end());
    for (const glm::uvec3& t : point.triangles) both.triangles.push_back(t + at);
    const auto largestLeaf = [](const BVH& t) {
        size_t n = 0;
        for (uint32_t i = 0; i < t.nodeCount(); ++i) n = std::max(n, t.leafTriangles(i).size());
        return n;
    };
    for (const Mesh* m : {&point, &both}) {
        BVH t;
        t.build(*m);
        CHECK(m == &point ? largestLeaf(t) == point.triangles.size() : largestLeaf(t) > 20000);
        t.addVertexOwners(*m);
        CHECK(t.hasVertexOwners());
        CHECK(!t.hasLeafCorners());
        CHECK(t.vertexOwnersBuildMs() < timeLimit(2000.0)); // (about 20 ms; with the corners found one by one, many seconds)
    }
    pushAndCompare(both, false);
}

// Triangles between corners picked at random: a leaf borrows nearly all of its 48, more than the room set aside. The list stands without
// the corners, and the boxes come from the triangles.
TEST(leaf_corners_invariant_more_borrowed_corners_than_room_leaves_the_boxes_to_the_triangles) {
    Mesh m = makeIcosphere(4);
    std::mt19937 rng(1);
    const uint32_t nv = static_cast<uint32_t>(m.vertexCount());
    m.triangles.clear();
    for (int k = 0; k < 20000; ++k) m.triangles.push_back({rng() % nv, rng() % nv, rng() % nv});
    pushAndCompare(m, false);
}

TEST(leaf_corners_invariant_strokes_leave_the_same_model_with_and_without) {
    for (const bool batched : {false, true})
        for (const BrushType type : {BrushType::Standard, BrushType::Clay, BrushType::Flatten, BrushType::Crease, BrushType::Pinch, BrushType::Inflate, BrushType::Smooth, BrushType::Move}) {
            Pair p(makeIcosphere(6));
            p.idle();
            p.stroke(type, 0.5f, {-0.3f, 0.1f, 0.0f}, {}, {}, batched);
            p.stroke(type, 0.07f, {0.2f, 0.3f, 0.0f}, {}, {}, batched);
            p.stroke(type, 0.6f, {-0.1f, -0.2f, 0.0f}, {}, {}, batched, {true, false, false}); // (mirrored, the copies overlap)
            CHECK(p.withCorners == p.strokes);
        }
}

// What happens between two strokes: the corners name vertices, not places, so moving them all changes nothing; every change of the
// triangles goes through the tree and drops them.
TEST(leaf_corners_invariant_whatever_happens_between_two_strokes) {
    Pair p(makeIcosphere(6));
    const auto lay = [&] { p.idle(), p.stroke(BrushType::Clay, 0.4f, {-0.2f, 0.0f, 0.0f}), p.stroke(BrushType::Standard, 0.4f, {0.1f, 0.2f, 0.0f}); };
    lay();
    p.each([](Document& d) { CHECK(d.undo.undo(d.mesh, d.bvh)); });
    p.compare(), lay();
    p.each([](Document& d) { CHECK(d.undo.undo(d.mesh, d.bvh)); CHECK(d.undo.undo(d.mesh, d.bvh)); CHECK(d.undo.redo(d.mesh, d.bvh)); });
    p.compare(), lay();
    p.each([](Document& d) { // (the gizmo, a pose: every vertex moves, the tree stays)
        for (glm::vec3& v : d.mesh.positions) v = glm::vec3(v.y * 0.9f, -v.x, v.z * 1.1f + 0.05f * v.x);
        d.mesh.recomputeAllNormals();
        d.bvh.refitAll(d.mesh);
    });
    p.compare(), lay();
    p.each([](Document& d) { // (half of it masked)
        d.mesh.mask.assign(d.mesh.vertexCount(), 0.0f);
        for (size_t v = 0; v < d.mesh.vertexCount(); v += 2) d.mesh.mask[v] = 1.0f;
    });
    lay();
    p.each([](Document& d) { // (another mesh with the same counts takes its place: other corners under the same numbers)
        const uint32_t nv = static_cast<uint32_t>(d.mesh.vertexCount());
        d.mesh.mask.clear();
        std::reverse(d.mesh.positions.begin(), d.mesh.positions.end());
        for (glm::uvec3& t : d.mesh.triangles) t = glm::uvec3(nv - 1 - t.x, nv - 1 - t.y, nv - 1 - t.z);
        d.undo.clear();
        d.mesh.rebuildTopology();
        d.mesh.recomputeAllNormals();
        d.bvh.build(d.mesh);
    });
    CHECK(!p.with.bvh.hasLeafCorners());
    p.compare(), lay();
    CHECK(p.withCorners == p.strokes);
}

// Two Parts of equal counts, there and back: a swapped tree takes its own corners along.
TEST(leaf_corners_invariant_swapped_trees_keep_their_own_corners) {
    Mesh a = makeIcosphere(5), b = a;
    const uint32_t nv = static_cast<uint32_t>(b.vertexCount());
    std::reverse(b.positions.begin(), b.positions.end());
    for (glm::uvec3& t : b.triangles) t = glm::uvec3(nv - 1 - t.x, nv - 1 - t.y, nv - 1 - t.z);
    for (glm::vec3& v : b.positions) v = glm::vec3(v.x * 1.7f, v.y * 0.6f, v.z + 0.3f * v.x);
    BVH ta, tb;
    ta.build(a), tb.build(b);
    ta.addVertexOwners(a), tb.addVertexOwners(b);
    std::vector<uint32_t> found;
    const auto push = [&](BVH& t, Mesh& m) {
        t.queryVertices(m, m.positions[40], 0.8f, found);
        for (uint32_t v : found) m.positions[v] *= 1.13f;
        t.refitQueried(m);
        CHECK(t.hasLeafCorners());
        CHECK(t.tight(m));
        CHECK(!found.empty());
    };
    ta.swapTree(tb);
    push(ta, b), push(tb, a);
    ta.swapTree(tb);
    push(ta, a), push(tb, b);
}

// What happens within a stroke, between two of its dabs.
TEST(leaf_corners_invariant_whatever_happens_within_a_stroke) {
    Pair p(makeIcosphere(6));
    const glm::vec3 at(-0.2f, 0.0f, 0.0f);
    p.idle();
    p.stroke(BrushType::Standard, 0.4f, at, [](Document& d) { d.bvh.build(d.mesh); }); // (the tree built anew: the corners are gone)
    CHECK(!p.with.bvh.hasLeafCorners());
    p.idle();
    p.stroke(BrushType::Standard, 0.4f, at, [](Document& d) { // (a layer's weight: every vertex moves)
        for (glm::vec3& v : d.mesh.positions) v *= 1.02f;
        d.bvh.refitAll(d.mesh);
    });
    p.stroke(BrushType::Clay, 0.4f, at, [&](Document& d) { // (the list becomes ready while the stroke runs)
        if (&d == &p.with) d.bvh.dropVertexOwners(), d.bvh.addVertexOwners(d.mesh);
    });
    p.stroke(BrushType::Clay, 0.4f, at, [&](Document& d) { // (or stands half made)
        if (&d == &p.with) d.bvh.dropVertexOwners(), d.bvh.advanceVertexOwners(d.mesh, 0.01);
    });
    p.idle();
    p.stroke(BrushType::Clay, 0.4f, at, {}, [](DabParams& d, int i) { d.radius *= i % 2 ? 0.5f : 1.4f; });
    p.stroke(BrushType::Standard, 0.3f, at, {}, [](DabParams& d, int i) { d.viewFalloff = i >= 4; });
    p.stroke(BrushType::Standard, 0.3f, at, {}, [](DabParams& d, int i) { d.visibleOnly = i >= 4; });
    p.stroke(BrushType::Standard, 0.3f, at, {}, [](DabParams& d, int i) { d.connectedOnly = i >= 4; });
}

// Dynamic Topology splits and joins triangles under the brush: the first edit drops the corners, and a tree with edited leaves gets new ones.
TEST(leaf_corners_invariant_dynamic_topology_drops_them) {
    Pair p(makeIcosphere(5));
    p.idle();
    p.each([](Document& d) { d.sculptor.dyntopo.enabled = true, d.sculptor.dyntopo.detail = 0.9f; });
    p.stroke(BrushType::Clay, 0.3f, {-0.2f, 0.0f, 0.0f});
    CHECK(p.with.mesh.triangles.size() != makeIcosphere(5).triangles.size());
    CHECK(!p.with.bvh.hasLeafCorners());
    p.each([](Document& d) { d.sculptor.dyntopo.enabled = false; });
    p.idle();
    p.stroke(BrushType::Standard, 0.4f, {0.0f, 0.1f, 0.0f});
    p.each([](Document& d) { CHECK(d.undo.undo(d.mesh, d.bvh)); CHECK(d.undo.undo(d.mesh, d.bvh)); });
    p.compare(), p.idle();
    p.stroke(BrushType::Standard, 0.4f, {0.0f, 0.1f, 0.0f});
}

// Edits that leave the number of triangles as it was: only the tree's own edits can tell the corners are old.
TEST(leaf_corners_invariant_an_edit_that_keeps_the_count_drops_them) {
    for (const bool flip : {true, false}) {
        Mesh m = makeIcosphere(5);
        m.rebuildTopology();
        BVH t;
        t.build(m);
        t.addVertexOwners(m);
        CHECK(t.hasLeafCorners());
        const size_t count = m.triangles.size();
        // A corner on the far side of the ball.
        const glm::vec3 at = m.positions[m.triangles[0].x];
        uint32_t far = 0;
        for (uint32_t i = 0; i < count; ++i)
            if (glm::dot(m.positions[m.triangles[i].x], at) < glm::dot(m.positions[m.triangles[far].x], at)) far = i;
        if (flip) { // (a triangle takes another corner, in its place)
            m.triangles[0].z = m.triangles[far].x;
            t.touchTriangle(0);
        } else { // (a triangle leaves its leaf and joins another)
            t.removeTriangle(0);
            t.insertTriangle(m, 0, far);
        }
        t.refitChanged(m);
        CHECK(m.triangles.size() == count);
        CHECK(t.triangleCount() == count);
        CHECK(!t.hasVertexOwners());
        std::vector<uint32_t> found;
        for (int k = 0; k < 2; ++k) { // (at once, and with a new list over the edited leaves)
            t.queryVertices(m, glm::vec3(0.0f), 9.0f, found);
            CHECK(found.size() == m.vertexCount());
            for (glm::vec3& v : m.positions) v *= 1.21f;
            t.refitQueried(m);
            CHECK(t.tight(m));
            t.addVertexOwners(m);
            CHECK(t.hasLeafCorners());
        }
    }
}
