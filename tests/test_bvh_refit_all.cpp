// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// BVH::refitAll(): the leaves on every core, every box of the tree the same to the bit as one node after the other.
#include "TestHarness.h"

#include "core/BVH.h"
#include "core/Mesh.h"
#include "core/ThreadPool.h"

#include <atomic>
#include <cmath>
#include <cstring>
#include <random>
#include <thread>
#include <vector>

using namespace sf;

namespace {

// To the bit: 0 and -0 are not the same box here.
bool sameBits(const AABB& a, const AABB& b) {
    return std::memcmp(&a.min, &b.min, sizeof a.min) == 0 && std::memcmp(&a.max, &b.max, sizeof a.max) == 0;
}

// Every box worked out here, one node after the other, from the tree's own leaves: how many differ from the tree's.
size_t boxesOff(const BVH& tree, const Mesh& m) {
    std::vector<AABB> want(tree.nodeCount());
    size_t off = 0;
    for (size_t i = want.size(); i-- > 0;) { // (children have larger indices than their parent)
        const uint32_t n = uint32_t(i);
        if (tree.isInner(n)) {
            want[i] = want[tree.leftChild(n)];
            want[i].expand(want[tree.leftChild(n) + 1]);
        } else {
            for (const uint32_t t : tree.leafTriangles(n))
                for (int c = 0; c < 3; ++c) want[i].expand(m.positions[m.triangles[t][c]]);
        }
        off += !sameBits(tree.nodeBox(n), want[i]);
    }
    return off;
}

size_t leavesOff(const BVH& tree) { // triangles whose entry doesn't name the leaf that holds them
    size_t off = 0;
    for (uint32_t n = 0; n < uint32_t(tree.nodeCount()); ++n)
        for (const uint32_t t : tree.leafTriangles(n)) off += tree.leafOf(t) != n;
    return off;
}

Mesh sheet(int n) { // 2 n n triangles
    Mesh m;
    for (int y = 0; y <= n; ++y)
        for (int x = 0; x <= n; ++x) m.positions.push_back({float(x) / float(n) - 0.5f, float(y) / float(n) - 0.5f, 0.0f});
    for (int y = 0; y < n; ++y)
        for (int x = 0; x < n; ++x) {
            const uint32_t a = uint32_t(y * (n + 1) + x), b = a + 1, c = a + uint32_t(n) + 1, d = c + 1;
            m.triangles.push_back({a, b, d});
            m.triangles.push_back({a, d, c});
        }
    return m;
}

void moveAll(Mesh& m, uint32_t seed) { // (some points on 0 and -0: ties)
    std::mt19937 rng(seed);
    std::uniform_real_distribution<float> by(-0.05f, 0.05f);
    for (glm::vec3& p : m.positions) p = rng() % 5 ? p + glm::vec3(by(rng), by(rng), by(rng)) : glm::vec3(rng() % 2 ? 0.0f : -0.0f, p.y, rng() % 2 ? 0.0f : -0.0f);
}

struct Serial { // the pool as on one core
    Serial() { ThreadPool::shared().setSerial(true); }
    ~Serial() { ThreadPool::shared().setSerial(false); }
};

} // namespace

TEST(bvh_refit_all_every_box_the_same) {
    for (const int n : {1, 3, 40, 180, 420}) { // 2 to 352,800 triangles: one leaf, a few nodes on one core, many blocks
        Mesh m = sheet(n);
        BVH tree;
        tree.build(m);
        for (const uint32_t seed : {1u, 2u}) {
            moveAll(m, seed + uint32_t(n));
            if (n > 1) CHECK(boxesOff(tree, m) > 0); // (the check sees boxes that are out of date)
            tree.refitAll(m);
            CHECK(boxesOff(tree, m) == 0);
            CHECK(leavesOff(tree) == 0);
            moveAll(m, seed + 100u);
            {
                Serial one;
                tree.refitAll(m);
            }
            CHECK(boxesOff(tree, m) == 0);
        }
    }
}

TEST(bvh_refit_all_after_edits_with_empty_leaves) {
    Mesh m = sheet(300);
    BVH tree;
    tree.build(m);
    // Whole leaves emptied, others thinned out, then some triangles put back beside a neighbour.
    std::vector<uint32_t> out;
    for (uint32_t n = 0, leaf = 0; n < uint32_t(tree.nodeCount()); ++n) {
        const auto tris = tree.leafTriangles(n);
        if (tris.empty()) continue;
        if (++leaf % 3 == 0) out.insert(out.end(), tris.begin(), tris.end());
        else if (leaf % 3 == 1) out.push_back(tris.front());
    }
    for (const uint32_t t : out) tree.removeTriangle(t);
    for (size_t i = 0; i < out.size(); i += 7) tree.insertTriangle(m, out[i], out[i] ^ 1u);
    tree.refitChanged(m);
    size_t empty = 0;
    for (uint32_t n = 0; n < uint32_t(tree.nodeCount()); ++n) empty += !tree.isInner(n) && tree.leafTriangles(n).empty();
    CHECK(empty > 100);
    moveAll(m, 9);
    tree.refitAll(m);
    CHECK(boxesOff(tree, m) == 0);
    CHECK(leavesOff(tree) == 0);
}

TEST(bvh_refit_all_the_same_on_any_number_of_threads) {
    // Leaves and inner nodes: one tree built once, moved and refitted by pools of any size, also with a leaf so often split that its branch is deep.
    for (const bool edited : {false, true}) {
        Mesh m = sheet(300);
        BVH tree;
        tree.build(m);
        if (edited) {
            const uint32_t held = tree.leafOf(7);
            std::vector<uint32_t> others;
            for (uint32_t t = 0; t < uint32_t(m.triangles.size()) && others.size() < 6000; ++t)
                if (tree.leafOf(t) != held) others.push_back(t);
            for (size_t i = 0; i < others.size(); i += 40) { // (a few at a time beside one triangle, each time refitted: the leaf splits again and again)
                for (size_t k = i; k < std::min(i + 40, others.size()); ++k) tree.removeTriangle(others[k]), tree.insertTriangle(m, others[k], 7);
                tree.refitChanged(m);
            }
        }
        std::vector<uint32_t> leaf(m.triangles.size());
        for (uint32_t t = 0; t < uint32_t(leaf.size()); ++t) leaf[t] = tree.leafOf(t);
        uint32_t seed = 20;
        for (const int threads : {1, 2, 4, 12}) {
            ThreadPool pool(threads);
            const PoolInstead instead(pool);
            moveAll(m, ++seed);
            CHECK(boxesOff(tree, m) > 0);
            tree.refitAll(m);
            CHECK(boxesOff(tree, m) == 0);
            CHECK(tree.tight(m));
        }
        size_t other = 0;
        for (uint32_t t = 0; t < uint32_t(leaf.size()); ++t) other += tree.leafOf(t) != leaf[t];
        CHECK(other == 0);
        CHECK(leavesOff(tree) == 0);
    }
}

TEST(bvh_refit_all_empty_tree) {
    BVH tree;
    tree.refitAll(Mesh{});
    CHECK(tree.nodeCount() == 0);
}

TEST(bvh_refit_all_pool_busy_goes_alone) {
    Mesh m = sheet(200);
    std::vector<BVH> trees(8);
    for (BVH& t : trees) t.build(m);
    moveAll(m, 4);
    poolFor(trees.size(), [&](size_t b, size_t e) { // from inside the pool's jobs
        for (size_t i = b; i < e; ++i) trees[i].refitAll(m);
    }, 1, 2);
    for (const BVH& t : trees) CHECK(boxesOff(t, m) == 0);
    moveAll(m, 5);
    std::atomic<bool> stop{false};
    std::thread other([&] { // another thread has the pool, again and again
        while (!stop) poolFor(64, [](size_t, size_t) { std::this_thread::yield(); }, 1, 2);
    });
    for (BVH& t : trees) t.refitAll(m);
    stop = true;
    other.join();
    for (const BVH& t : trees) CHECK(boxesOff(t, m) == 0);
}
