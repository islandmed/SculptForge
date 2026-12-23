// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The brush's vertex search with one owner leaf per vertex (core/BVH.h) against the search that reads every triangle:
// the same vertices, the same leaves, in the same order, before and after the surface moves, on one thread and on all.
#include "TestHarness.h"

#include "core/BVH.h"
#include "core/Primitives.h"
#include "core/ThreadPool.h"

#include <algorithm>
#include <random>
#include <vector>

using namespace sf;

namespace {

// How many of `spheres` queries differ between the two trees (vertex list or leaf list).
int differing(const Mesh& m, BVH& owners, BVH& plain, std::mt19937& rng, int spheres, size_t& found) {
    std::uniform_real_distribution<float> u(-1.0f, 1.0f), r(0.02f, 1.6f);
    std::vector<uint32_t> a, b;
    int bad = 0;
    for (int k = 0; k < spheres; ++k) {
        glm::vec3 c(u(rng), u(rng), u(rng));
        if (k % 3 == 0) c = m.positions[rng() % m.vertexCount()]; // (on the surface, as a brush is)
        const float radius = r(rng);
        owners.queryVertices(m, c, radius, a);
        plain.queryVertices(m, c, radius, b);
        found += a.size();
        const auto la = owners.queriedLeaves(), lb = plain.queriedLeaves();
        if (a != b || la.size() != lb.size() || !std::equal(la.begin(), la.end(), lb.begin())) ++bad;
    }
    return bad;
}

} // namespace

TEST(bvh_owners_invariant_same_vertices_and_leaves_as_reading_the_triangles) {
    Mesh m = makeIcosphere(7); // 327,680 triangles: large enough for the parallel walk
    BVH owners, plain;
    owners.build(m);
    plain.build(m);
    CHECK(owners.hasVertexOwners());
    plain.dropVertexOwners();
    CHECK(!plain.hasVertexOwners());
    std::mt19937 rng(7);
    size_t found = 0;
    CHECK(differing(m, owners, plain, rng, 60, found) == 0);
    CHECK(found > 1000000); // (the spheres do reach the mesh, whole subtrees of it)

    // The surface moves under a few brushes and the trees are refitted: boxes change, owners stay.
    std::vector<uint32_t> moved;
    for (int k = 0; k < 6; ++k) {
        const glm::vec3 c = m.positions[rng() % m.vertexCount()];
        owners.queryVertices(m, c, 0.5f, moved);
        plain.queryVertices(m, c, 0.5f, moved);
        for (uint32_t v : moved) m.positions[v] += 0.07f * (m.positions[v] - 0.5f * c);
        owners.refitQueried(m);
        plain.refitQueried(m);
        CHECK(differing(m, owners, plain, rng, 20, found) == 0);
    }
    CHECK(owners.hasVertexOwners());

    ThreadPool::shared().setSerial(true); // one thread: the same lists
    const int serialBad = differing(m, owners, plain, rng, 30, found);
    ThreadPool::shared().setSerial(false);
    CHECK(serialBad == 0);

    // The whole mesh inside one sphere: every vertex once, every leaf.
    std::vector<uint32_t> all, allPlain;
    owners.queryVertices(m, glm::vec3(0.0f), 100.0f, all);
    plain.queryVertices(m, glm::vec3(0.0f), 100.0f, allPlain);
    CHECK(all.size() == m.vertexCount());
    CHECK(all == allPlain);
}

TEST(bvh_owners_invariant_small_mesh_and_dynamic_edit) {
    Mesh m = makeIcosphere(2); // 320 triangles: the serial walk
    BVH owners, plain;
    owners.build(m);
    plain.build(m);
    plain.dropVertexOwners();
    std::mt19937 rng(3);
    size_t found = 0;
    CHECK(differing(m, owners, plain, rng, 200, found) == 0);
    CHECK(found > 0);
    owners.touchTriangle(0); // a dynamic edit: the owners go, the search reads the triangles again
    CHECK(!owners.hasVertexOwners());
    CHECK(differing(m, owners, plain, rng, 50, found) == 0);
}
