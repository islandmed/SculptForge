// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// A mesh's connected pieces (connectedShells, core/SculptBatch.cpp), worked out on every core: the numbers a plain walk on one thread gives,
// on one piece, on many, on a torn mesh, with vertices no triangle uses, with the triangles in any order, every time. SF_THREADS sets the pool.
#include "TestHarness.h"

#include "GeomInvariants.h"

#include "core/Primitives.h"
#include "core/Sculpt.h"
#include "core/ThreadPool.h"

#include <algorithm>
#include <chrono>
#include <cstring>
#include <random>

using namespace sf;

namespace {

// One thread, a triangle at a time.
uint32_t plainShells(const Mesh& m, std::vector<uint32_t>& id) {
    const size_t nv = m.vertexCount();
    std::vector<uint32_t> parent(nv), label(nv, ~0u);
    std::vector<char> used(nv, 0);
    for (size_t v = 0; v < nv; ++v) parent[v] = uint32_t(v);
    const auto find = [&](uint32_t v) {
        while (parent[v] != v) v = parent[v] = parent[parent[v]];
        return v;
    };
    for (const glm::uvec3& t : m.triangles) {
        used[t.x] = used[t.y] = used[t.z] = 1;
        parent[find(t.y)] = find(t.x);
        parent[find(t.z)] = find(t.x);
    }
    id.assign(nv, ~0u);
    uint32_t count = 0;
    for (size_t v = 0; v < nv; ++v) {
        if (!used[v]) continue;
        uint32_t& l = label[find(uint32_t(v))];
        if (l == ~0u) l = count++;
        id[v] = l;
    }
    return count;
}

void add(Mesh& to, const Mesh& part) {
    const uint32_t first = uint32_t(to.positions.size());
    to.positions.insert(to.positions.end(), part.positions.begin(), part.positions.end());
    for (const glm::uvec3& t : part.triangles) to.triangles.push_back(t + first);
}

} // namespace

TEST(connected_shells_on_every_core_are_the_plain_walks) {
    std::mt19937 random(5);
    Mesh one = makeIcosphere(7), many, strip;
    for (int i = 0; i < 300; ++i) {
        add(many, makeIcosphere(i % 5));
        if (i % 3 == 0) many.positions.push_back(glm::vec3(float(i))); // (no triangle uses it)
    }
    add(many, one);
    // One long strip whose vertices are numbered at random: the longest ways up, and roots that change under other threads.
    std::vector<uint32_t> order(200000);
    for (uint32_t i = 0; i < uint32_t(order.size()); ++i) order[i] = i;
    std::shuffle(order.begin(), order.end(), random);
    strip.positions.resize(order.size(), glm::vec3(0.0f));
    for (size_t i = 0; i + 2 < order.size(); ++i)
        if (i % 50000 < 49998) strip.triangles.push_back({order[i], order[i + 1], order[i + 2]}); // (four pieces)
    // Torn: a sphere with triangles missing here and there and every fifth one cut loose (corners of its own).
    Mesh torn = makeIcosphere(6);
    for (size_t i = 0; i < torn.triangles.size(); ++i) {
        if (random() % 3 == 0) torn.triangles[i] = torn.triangles.back(), torn.triangles.pop_back();
        else if (i % 5 == 0) {
            const uint32_t v = uint32_t(torn.positions.size());
            for (int k = 0; k < 3; ++k) torn.positions.push_back(glm::vec3(torn.positions[torn.triangles[i][k]]));
            torn.triangles[i] = {v, v + 1, v + 2};
        }
    }
    std::vector<uint32_t> tornIds;
    const uint32_t tornCount = plainShells(torn, tornIds);
    CHECK(tornCount > 1000);
    CHECK(std::count(tornIds.begin(), tornIds.end(), ~0u) > 0);
    std::printf("  %d threads\n", ThreadPool::shared().threads());
    struct Case { const char* name; Mesh* mesh; uint32_t count; };
    for (const Case& c : {Case{"one sphere", &one, 1}, Case{"301 pieces", &many, 301}, Case{"shuffled strip", &strip, 4}, Case{"torn sphere", &torn, tornCount}})
        for (int round = 0; round < 6; ++round) {
            std::vector<uint32_t> want, got(7, 3u); // (what stood in it before doesn't matter)
            const uint32_t wanted = plainShells(*c.mesh, want);
            const auto start = std::chrono::steady_clock::now();
            const uint32_t count = connectedShells(*c.mesh, got);
            const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
            if (round == 0) std::printf("  %s: %zu triangles, %u pieces, %.1f ms\n", c.name, c.mesh->triangles.size(), count, ms);
            CHECK(count == c.count && wanted == c.count);
            CHECK(got == want);
            ThreadPool::shared().setSerial(true);
            CHECK(connectedShells(*c.mesh, got) == wanted && got == want);
            ThreadPool::shared().setSerial(false);
            std::shuffle(c.mesh->triangles.begin(), c.mesh->triangles.end(), random);
        }
    std::vector<uint32_t> none(3, 1u);
    CHECK(connectedShells(Mesh{}, none) == 0 && none.empty());
}

// What the pieces are for: a big dab (past the size where the brush looks for them within its own region) on two dense spheres that cross.
// The part of one sphere hidden inside the other stays where it is, the build only rises, without a spike, mirrored; and the same to the bit on one core.
TEST(connected_shells_invariant_big_dab_leaves_the_hidden_shell_alone) {
    constexpr float kHalf = 0.45f; // (half the way between the centres, along X)
    Mesh two = makeIcosphere(8);
    const uint32_t each = uint32_t(two.vertexCount());
    add(two, makeIcosphere(8));
    for (uint32_t v = 0; v < uint32_t(two.vertexCount()); ++v) two.positions[v].x += v < each ? -kHalf : kHalf;
    two.normals.clear(), two.uvs.clear();
    two.rebuildTopology();
    two.recomputeAllNormals();
    const auto dab = [&](bool serial) {
        Document d;
        d.setMesh(two);
        ThreadPool::shared().setSerial(serial);
        DabParams p;
        p.center = glm::vec3(0.0f, 0.0f, std::sqrt(1.0f - kHalf * kHalf)), p.viewDir = glm::vec3(0.0f, 0.0f, -1.0f), p.radius = 0.8f, p.strength = 0.5f;
        CHECK(d.sculptor.beginStroke(d.mesh, "dab"));
        d.sculptor.dab(d.mesh, d.bvh, BrushType::Standard, p, {false, false, false});
        d.undo.push(d.sculptor.endStroke());
        ThreadPool::shared().setSerial(false);
        return d.mesh;
    };
    const Mesh after = dab(false), alone = dab(true);
    CHECK(std::memcmp(after.positions.data(), alone.positions.data(), after.positions.size() * sizeof(glm::vec3)) == 0);
    size_t moved = 0, hidden = 0;
    float most = 0.0f, hiddenMost = 0.0f, sink = 0.0f;
    for (uint32_t v = 0; v < uint32_t(two.vertexCount()); ++v) {
        const glm::vec3 was = two.positions[v], by = after.positions[v] - was;
        const float far = glm::length(by);
        moved += far > 0.0f, most = std::max(most, far), sink = std::max(sink, -by.z);
        // (well inside the other sphere, turned to the viewer, within the brush)
        if (glm::distance(was, glm::vec3(v < each ? kHalf : -kHalf, 0.0f, 0.0f)) < 0.9f && was.z > 0.3f) ++hidden, hiddenMost = std::max(hiddenMost, far);
    }
    const float mirror = geom::symmetryError(after, geom::mirrorMapX(two));
    std::printf("  %zu vertices moved, at most %.4f; hidden %zu, at most %.6f; sink %.6f, mirror %.6f, folds %zu\n", moved, most, hidden, hiddenMost, sink, mirror,
                geom::foldedFaces(two.positions, after));
    CHECK(moved > 60000 && most > 0.0f);
    CHECK(hidden > 1000 && hiddenMost == 0.0f);
    CHECK(sink <= 1e-6f);
    CHECK(mirror < 0.01f * most);
    CHECK(geom::nonFinite(after) == 0 && geom::foldedFaces(two.positions, after) == 0);
}
