// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Mesh::bounds(): on every core above kBoundsPoolVertices, the same box to the bit as one point after the other.
#include "TestHarness.h"

#include "core/Mesh.h"
#include "core/ThreadPool.h"

#include <atomic>
#include <cstring>
#include <limits>
#include <random>
#include <thread>

using namespace sf;

namespace {

AABB oneByOne(const Mesh& m) {
    AABB b;
    for (const glm::vec3& p : m.positions) b.expand(p);
    return b;
}

// To the bit: 0 and -0 are not the same box here.
bool sameBits(const AABB& a, const AABB& b) {
    return std::memcmp(&a.min, &b.min, sizeof a.min) == 0 && std::memcmp(&a.max, &b.max, sizeof a.max) == 0;
}

Mesh randomPoints(size_t n, uint32_t seed) {
    std::mt19937 rng(seed);
    std::uniform_real_distribution<float> at(-3.0f, 5.0f);
    Mesh m;
    m.positions.resize(n);
    for (glm::vec3& p : m.positions) p = {at(rng), at(rng), at(rng)};
    return m;
}

constexpr size_t kLimit = Mesh::kBoundsPoolVertices, kBlock = size_t(1) << 16;

} // namespace

TEST(mesh_bounds_random_points_and_sizes) {
    for (const size_t n : {size_t(0), size_t(1), size_t(2), kLimit - 1, kLimit, kLimit + 1, 4 * kBlock - 1, 4 * kBlock, 4 * kBlock + 1, size_t(1000003)}) {
        const Mesh m = randomPoints(n, uint32_t(n) + 7);
        CHECK(sameBits(m.bounds(), oneByOne(m)));
        CHECK(m.bounds().valid() == (n > 0));
    }
}

TEST(mesh_bounds_farthest_point_in_any_block) {
    Mesh m = randomPoints(5 * kBlock + 11, 3);
    for (const size_t v : {size_t(0), kBlock - 1, kBlock, 3 * kBlock + 5, m.positions.size() - 1}) {
        const glm::vec3 was = m.positions[v];
        m.positions[v] = {-100.0f, 200.0f, 300.0f};
        const AABB b = m.bounds();
        CHECK(b.min.x == -100.0f && b.max.y == 200.0f && b.max.z == 300.0f);
        CHECK(sameBits(b, oneByOne(m)));
        m.positions[v] = was;
    }
}

TEST(mesh_bounds_nan_infinity_signed_zero) {
    const float nan = std::numeric_limits<float>::quiet_NaN(), inf = std::numeric_limits<float>::infinity();
    for (const size_t n : {size_t(9), 4 * kBlock + 100}) {
        Mesh m = randomPoints(n, 11);
        m.positions[0] = {nan, 0.5f, nan};
        m.positions[n / 2] = {nan, nan, nan};
        m.positions[n - 1] = {1.0f, nan, 2.0f};
        CHECK(sameBits(m.bounds(), oneByOne(m)));
        m.positions[n / 3] = {inf, -inf, 1.0f};
        CHECK(sameBits(m.bounds(), oneByOne(m)));
        for (glm::vec3& p : m.positions) p = glm::vec3(nan); // (whole blocks without one number)
        CHECK(!m.bounds().valid());
        CHECK(sameBits(m.bounds(), oneByOne(m)));
        // Ties between 0 and -0: which came first decides, in a block and between blocks.
        for (const uint32_t seed : {1u, 2u, 3u, 4u}) {
            std::mt19937 rng(seed);
            for (glm::vec3& p : m.positions) p = {rng() % 2 ? 0.0f : -0.0f, rng() % 2 ? 0.0f : -0.0f, rng() % 2 ? 0.0f : -0.0f};
            CHECK(sameBits(m.bounds(), oneByOne(m)));
        }
        for (size_t v = 0; v < n; ++v) m.positions[v] = glm::vec3(v < n / 2 ? -0.0f : 0.0f);
        CHECK(sameBits(m.bounds(), oneByOne(m)));
    }
}

TEST(mesh_bounds_pool_busy_goes_alone) {
    const Mesh m = randomPoints(6 * kBlock + 1, 5);
    const AABB want = oneByOne(m);
    std::atomic<int> wrong{0};
    poolFor(64, [&](size_t, size_t) { wrong += !sameBits(m.bounds(), want); }, 1, 2);
    CHECK(wrong == 0);

    // Another thread holds the pool until the box is there: were bounds() to wait for the pool, this test would never end.
    std::atomic<bool> held{false}, done{false};
    std::thread other([&] {
        ThreadPool::shared().run(2, [&](size_t) {
            held = true;
            while (!done) std::this_thread::yield();
        });
    });
    while (!held) std::this_thread::yield();
    const AABB got = m.bounds();
    done = true;
    other.join();
    CHECK(sameBits(got, want));

    ThreadPool::shared().setSerial(true);
    CHECK(sameBits(m.bounds(), want));
    ThreadPool::shared().setSerial(false);
}
