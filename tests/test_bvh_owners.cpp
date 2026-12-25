// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The brush's vertex search with one owner leaf per vertex (core/BVH.h) against the search that reads every triangle:
// the same vertices, the same leaves, in the same order, before and after the surface moves, on one thread and on all.
#include "TestHarness.h"

#include "core/BVH.h"
#include "core/MemoryGuard.h"
#include "core/Primitives.h"
#include "core/ThreadPool.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <ctime>
#include <random>
#include <vector>

using namespace sf;

namespace {

// How many of `spheres` queries differ between the two trees (vertex list or leaf list). Every other one is a capsule
// (a group of waiting dabs searches by one), from a point to a second one a short or a long way off.
int differing(const Mesh& m, BVH& owners, BVH& plain, std::mt19937& rng, int spheres, size_t& found) {
    std::uniform_real_distribution<float> u(-1.0f, 1.0f), r(0.02f, 1.6f);
    std::vector<uint32_t> a, b;
    int bad = 0;
    for (int k = 0; k < spheres; ++k) {
        glm::vec3 c(u(rng), u(rng), u(rng));
        if (k % 3 == 0) c = m.positions[rng() % m.vertexCount()]; // (on the surface, as a brush is)
        const float radius = r(rng);
        if (k % 2 == 1) {
            const glm::vec3 to = c + (k % 4 == 1 ? 0.3f : 2.5f) * radius * glm::vec3(u(rng), u(rng), u(rng));
            owners.queryVerticesCapsule(m, c, to, radius, a);
            plain.queryVerticesCapsule(m, c, to, radius, b);
        } else {
            owners.queryVertices(m, c, radius, a);
            plain.queryVertices(m, c, radius, b);
        }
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
    owners.addVertexOwners(m);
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
    owners.queryVerticesCapsule(m, glm::vec3(-0.5f, 0.0f, 0.0f), glm::vec3(0.5f, 0.0f, 0.0f), 100.0f, all);
    plain.queryVerticesCapsule(m, glm::vec3(-0.5f, 0.0f, 0.0f), glm::vec3(0.5f, 0.0f, 0.0f), 100.0f, allPlain);
    CHECK(all.size() == m.vertexCount());
    CHECK(all == allPlain);
    // The capsule's corner test keeps room for rounding: a mesh far from the origin, where rounding is coarse.
    Mesh far = makeIcosphere(6);
    for (auto& p : far.positions) p = p * 0.01f + glm::vec3(900.0f, -700.0f, 300.0f);
    BVH farOwners, farPlain;
    farOwners.build(far);
    farOwners.addVertexOwners(far);
    farPlain.build(far);
    farPlain.dropVertexOwners();
    std::uniform_real_distribution<float> u(-0.01f, 0.01f), r(0.0005f, 0.012f);
    int farBad = 0;
    size_t farFound = 0;
    for (int k = 0; k < 300; ++k) {
        const glm::vec3 c0 = far.positions[rng() % far.vertexCount()], c1 = c0 + glm::vec3(u(rng), u(rng), u(rng));
        const float radius = r(rng);
        farOwners.queryVerticesCapsule(far, c0, c1, radius, all);
        farPlain.queryVerticesCapsule(far, c0, c1, radius, allPlain);
        farFound += all.size();
        const auto la = farOwners.queriedLeaves(), lb = farPlain.queriedLeaves();
        if (all != allPlain || la.size() != lb.size() || !std::equal(la.begin(), la.end(), lb.begin())) ++farBad;
    }
    CHECK(farBad == 0);
    CHECK(farFound > 100000);
}

// The capsule's box test must never miss a box that holds an inside point. Built on the corner case: the vertex v is the
// corner of a far leaf's box (its owner), in line with that box's middle and the capsule, at coordinates so large that the
// middle is rounded by half a step; a second leaf holding v lies wholly inside. Reading the triangles finds v through
// the inside leaf; the list must find it through the far one.
TEST(bvh_owners_invariant_capsule_reaches_an_owner_leaf_whose_box_middle_is_rounded) {
    const float X = 4194304.0f; // 2^22: steps of 0.5 above, 0.25 below
    const glm::vec3 v(X, X, X);
    for (int side = 0; side < 2; ++side) { // (the far leaf on either side of v: one of them is first in the walk)
        const float s = side ? -1.0f : 1.0f;
        Mesh m;
        m.positions.push_back(v);
        // The far leaf: 16 triangles from v into the box [v, v + 3.5 s]: (min + max) / 2 rounds half a step away from v.
        for (int i = 0; i <= 16; ++i)
            m.positions.push_back(v + s * glm::vec3(i % 3 == 0 ? 3.5f : 1.5f + 0.5f * float(i % 4), i % 3 == 1 ? 3.5f : 1.5f + 0.5f * float((i / 4) % 4),
                                                    i % 3 == 2 ? 3.5f : 2.0f + 0.5f * float(i % 2)));
        for (uint32_t i = 0; i < 16; ++i) m.triangles.push_back(glm::uvec3(0, 1 + i, 2 + i));
        // The inside leaf: 16 triangles from v into the box [v - 2 s, v].
        for (int i = 0; i <= 16; ++i)
            m.positions.push_back(v - s * glm::vec3(0.5f + 0.5f * float(i % 4), 0.5f + 0.5f * float((i / 4) % 4), i % 2 ? 2.0f : 1.0f));
        for (uint32_t i = 0; i < 16; ++i) m.triangles.push_back(glm::uvec3(0, 18 + i, 19 + i));
        BVH owners, plain;
        owners.build(m);
        owners.addVertexOwners(m);
        plain.build(m);
        CHECK(owners.hasVertexOwners() && !plain.hasVertexOwners());
        // The capsule's end sits 2 * sqrt(3) from v inside the second box; its other end points away. Radius 4.
        const glm::vec3 c0 = v - s * glm::vec3(2.0f), c1 = v - s * glm::vec3(4.0f);
        std::vector<uint32_t> a, b;
        owners.queryVerticesCapsule(m, c0, c1, 4.0f, a);
        plain.queryVerticesCapsule(m, c0, c1, 4.0f, b);
        CHECK(a == b);
        CHECK(!a.empty() && a.front() == 0); // v itself (index 0) is inside and found
        const auto la = owners.queriedLeaves(), lb = plain.queriedLeaves();
        CHECK(la.size() == lb.size() && std::equal(la.begin(), la.end(), lb.begin()));
    }
}

TEST(bvh_owners_invariant_small_mesh_and_dynamic_edit) {
    Mesh m = makeIcosphere(2); // 320 triangles: the serial walk
    BVH owners, plain;
    owners.build(m);
    owners.addVertexOwners(m);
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

// An undo between two meshes of equal counts exchanges their trees: each tree keeps its own list, so the counts
// alone (which is all a query checks) never pair a list with the other mesh.
TEST(bvh_owners_invariant_swapped_trees_of_equal_counts_keep_their_own_lists) {
    Mesh a = makeIcosphere(5);
    Mesh b = a; // the same counts, another numbering of the vertices and another shape
    const uint32_t nv = static_cast<uint32_t>(b.vertexCount());
    std::reverse(b.positions.begin(), b.positions.end());
    for (auto& t : b.triangles) t = glm::uvec3(nv - 1 - t.x, nv - 1 - t.y, nv - 1 - t.z);
    for (auto& p : b.positions) p = glm::vec3(p.x * 1.7f, p.y * 0.6f, p.z + 0.3f * p.x);
    BVH ta, tb, plainA, plainB;
    ta.build(a);
    ta.addVertexOwners(a);
    tb.build(b);
    tb.addVertexOwners(b);
    plainA.build(a);
    plainB.build(b);
    plainA.dropVertexOwners();
    plainB.dropVertexOwners();
    ta.swapTree(tb); // ta is now b's tree
    CHECK(ta.hasVertexOwners());
    CHECK(tb.hasVertexOwners());
    std::mt19937 rng(11);
    size_t found = 0;
    CHECK(differing(b, ta, plainB, rng, 80, found) == 0);
    CHECK(differing(a, tb, plainA, rng, 80, found) == 0);
    CHECK(found > 10000);
    ta.swapTree(tb); // and back
    CHECK(differing(a, ta, plainA, rng, 40, found) == 0);
    CHECK(differing(b, tb, plainB, rng, 40, found) == 0);
}

// The undo of a dynamic-topology stroke brings the tree up to date in place, which drops the list (triangles are
// touched one by one): the search then finds what the triangle-reading search finds, and the next build brings the list back.
TEST(bvh_owners_invariant_topology_sync_keeps_the_search_right) {
    Mesh m = makeIcosphere(5);
    m.rebuildTopology();
    BVH owners, plain;
    owners.build(m);
    owners.addVertexOwners(m);
    plain.build(m);
    plain.dropVertexOwners();
    std::mt19937 rng(5);
    size_t found = 0;
    std::vector<uint32_t> moved;
    owners.queryVertices(m, m.positions[17], 0.4f, moved);
    for (uint32_t v : moved) m.positions[v] *= 1.2f;
    owners.syncTopologyChange(m, {}, moved);
    plain.syncTopologyChange(m, {}, moved);
    CHECK(differing(m, owners, plain, rng, 80, found) == 0);
    // Two triangles change their corners (one edge flipped), as an undo would bring back.
    const glm::uvec3 t0 = m.triangles[0];
    uint32_t other = ~0u;
    int e = 0;
    for (; e < 3 && other == ~0u; ++e)
        for (uint32_t u : m.vertexTriangles(t0[e]))
            if (u != 0 && (m.triangles[u].x == t0[(e + 1) % 3] || m.triangles[u].y == t0[(e + 1) % 3] || m.triangles[u].z == t0[(e + 1) % 3])) {
                other = u;
                break;
            }
    CHECK(other != ~0u);
    if (other != ~0u) {
        --e; // the shared edge is t0[e] -> t0[e + 1]
        const uint32_t p = t0[e], q = t0[(e + 1) % 3], r = t0[(e + 2) % 3];
        const glm::uvec3 t1 = m.triangles[other];
        const uint32_t s = t1.x != p && t1.x != q ? t1.x : (t1.y != p && t1.y != q ? t1.y : t1.z);
        m.triangles[0] = glm::uvec3(p, s, r);
        m.triangles[other] = glm::uvec3(s, q, r);
        m.rebuildTopology();
        const std::vector<uint32_t> changed = {0u, other};
        owners.syncTopologyChange(m, changed, {});
        plain.syncTopologyChange(m, changed, {});
        CHECK(!owners.hasVertexOwners());
        CHECK(differing(m, owners, plain, rng, 80, found) == 0);
        owners.build(m);
        owners.addVertexOwners(m); // the next full build brings the list back
        CHECK(owners.hasVertexOwners());
        plain.build(m);
        plain.dropVertexOwners();
        CHECK(differing(m, owners, plain, rng, 80, found) == 0);
    }
    CHECK(found > 10000);
}

// build() leaves the list alone (it would add a third to every build); made in short steps it is the list made at
// once, byte for byte, and until the last step a search reads the triangles, with the same result.
TEST(bvh_owners_invariant_made_in_steps_is_the_list_made_at_once) {
    Mesh m = makeIcosphere(7);
    BVH whole, steps, plain;
    whole.build(m);
    steps.build(m);
    plain.build(m);
    CHECK(!whole.vertexOwnersStarted()); // (build() does none of it)
    CHECK(whole.vertexOwnersBuildMs() == 0.0);
    whole.addVertexOwners(m);
    CHECK(whole.hasVertexOwners());
    std::mt19937 rng(21);
    size_t found = 0;
    int calls = 0, midBad = 0;
    while (!steps.advanceVertexOwners(m, 0.02)) { // (about 64 nodes a call)
        ++calls;
        CHECK(!steps.hasVertexOwners());
        if (calls % 97 == 0) midBad += differing(m, steps, plain, rng, 2, found); // a dab arriving mid-way
        if (calls > 2000000) break;
    }
    CHECK(calls > 20);
    CHECK(midBad == 0);
    CHECK(steps.hasVertexOwners());
    const auto a = whole.vertexOwnerList(), b = steps.vertexOwnerList();
    CHECK(a.size() == m.vertexCount());
    CHECK(a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin()));
    CHECK(differing(m, steps, whole, rng, 40, found) == 0);
    CHECK(differing(m, steps, plain, rng, 40, found) == 0);
    CHECK(steps.advanceVertexOwners(m, 0.02)); // (ready: nothing left)
}

// An edit, a rebuild or an undo's tree swap between two steps throws the half-made list away; the search stays right
// and the list can be made again from the start.
TEST(bvh_owners_invariant_a_change_between_two_steps_drops_the_half_made_list) {
    Mesh m = makeIcosphere(7);
    m.rebuildTopology();
    BVH t, plain, other;
    t.build(m);
    plain.build(m);
    other.build(m);
    std::mt19937 rng(23);
    size_t found = 0;
    auto half = [&] {
        for (int k = 0; k < 8; ++k) t.advanceVertexOwners(m, 0.02); // (0.2 ms of a list that takes 3.5 ms on an Apple M1)
        CHECK(t.vertexOwnersStarted());
        CHECK(!t.hasVertexOwners());
    };
    half();
    t.touchTriangle(5); // a dynamic edit
    CHECK(!t.vertexOwnersStarted());
    CHECK(differing(m, t, plain, rng, 30, found) == 0);
    half();
    t.swapTree(other); // an undo between two meshes
    CHECK(!t.vertexOwnersStarted());
    CHECK(!other.vertexOwnersStarted());
    CHECK(differing(m, t, plain, rng, 30, found) == 0);
    half();
    const std::vector<uint32_t> moved = {1u, 2u, 3u};
    t.syncTopologyChange(m, {}, moved); // the undo of a dynamic stroke
    CHECK(!t.vertexOwnersStarted());
    half();
    t.build(m); // a remesh lands: a new tree
    CHECK(!t.vertexOwnersStarted());
    CHECK(differing(m, t, plain, rng, 30, found) == 0);
    half();
    Mesh smaller = makeIcosphere(5); // the tree is handed another mesh: nothing is made from the wrong one
    CHECK(t.advanceVertexOwners(smaller, 0.0));
    CHECK(!t.hasVertexOwners());
    CHECK(!t.vertexOwnersStarted());
    t.addVertexOwners(m);
    CHECK(t.hasVertexOwners());
    CHECK(differing(m, t, plain, rng, 30, found) == 0);
    CHECK(found > 10000);
}

// The app's step, once a frame: frames are wanted only while the list can still be worked on. Ready, a small mesh,
// Dynamic Topology on, or no room in memory: no frame is asked for, so an idle app stops drawing.
TEST(bvh_owners_invariant_the_idle_step_asks_for_frames_only_while_work_is_left) {
    Mesh small = makeIcosphere(6); // 81,920 triangles
    BVH st;
    st.build(small);
    CHECK(small.triangleCount() < kBrushListMinTriangles);
    CHECK(!brushListWanted(st, small, false));
    CHECK(!advanceBrushList(st, small, false, false));
    CHECK(!st.vertexOwnersStarted());

    Mesh m = makeIcosphere(8); // 1,310,720 triangles
    CHECK(m.triangleCount() >= kBrushListMinTriangles);
    BVH t;
    t.build(m);
    CHECK(!advanceBrushList(t, m, false, true)); // Dynamic Topology on (or a stale tree)
    CHECK(!t.vertexOwnersStarted());
    setAvailableMemoryOverride(size_t(64) << 20); // no room: 64 MB free
    CHECK(!brushListWanted(t, m, false));
    CHECK(!advanceBrushList(t, m, false, false));
    CHECK(!t.vertexOwnersStarted());
    setAvailableMemoryOverride(size_t(8) << 30);
    CHECK(brushListWanted(t, m, false));
    CHECK(advanceBrushList(t, m, true, false)); // busy (a stroke): wanted, but not a step of it now
    CHECK(!t.vertexOwnersStarted());
    // Each step's elapsed time beside this thread's own CPU time: a step far over its 4 ms with little CPU was put aside
    // by the system (a busy machine), not long by itself.
    auto cpuMs = [] {
#if defined(CLOCK_THREAD_CPUTIME_ID)
        timespec ts{};
        clock_gettime(CLOCK_THREAD_CPUTIME_ID, &ts);
        return double(ts.tv_sec) * 1e3 + double(ts.tv_nsec) * 1e-6;
#else
        return -1.0; // (not measured here)
#endif
    };
    int frames = 0;
    double worst = 0.0, worstCpu = 0.0, worstStepCpu = 0.0;
    for (bool more = true; more && frames <= 100000; ++frames) {
        const auto w0 = std::chrono::steady_clock::now();
        const double c0 = cpuMs();
        more = advanceBrushList(t, m, false, false, 4.0);
        const double wall = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - w0).count(), cpu = cpuMs() - c0;
        if (wall > worst) worst = wall, worstCpu = cpu;
        worstStepCpu = std::max(worstStepCpu, cpu);
    }
    setAvailableMemoryOverride(size_t(64) << 20); // (begun before the room went: it was finished)
    CHECK(t.hasVertexOwners());
    CHECK(!brushListWanted(t, m, false)); // ready: the frames stop
    CHECK(!advanceBrushList(t, m, false, false));
    setAvailableMemoryOverride(0);
    std::printf("  owner list of %zu triangles: %d steps of 4 ms, the longest %.2f ms elapsed (%.2f ms of this thread's CPU in it), the most CPU in one step %.2f ms, %.1f ms in all\n",
                m.triangleCount(), frames, worst, worstCpu, worstStepCpu, t.vertexOwnersBuildMs());
    Mesh other = makeIcosphere(8);
    BVH wrong;
    wrong.build(small);
    CHECK(!brushListWanted(wrong, other, false)); // a tree that is not this mesh's
}
