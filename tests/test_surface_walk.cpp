// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The walks along a mesh's edges on every core (core/SurfaceWalk.h) against the one-thread walks they replaced, written out here:
// Front faces only, Surface distance and Connected only give the same bits, on an even mesh, a rough one and one in two pieces.
#include "TestHarness.h"
#include "core/Micro.h"
#include "core/Primitives.h"
#include "core/Sculpt.h"
#include "core/SurfaceQuery.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <functional>
#include <queue>
#include <unordered_map>

using namespace sf;

namespace {

using Item = std::pair<float, uint32_t>;
using Queue = std::priority_queue<Item, std::vector<Item>, std::greater<Item>>;

std::vector<float> frontOneThread(const Mesh& mesh, const std::vector<uint32_t>& region, const glm::vec3& view, float reach) {
    std::unordered_map<uint32_t, float> keep, dist;
    const float len = std::max(glm::length(view), 1e-12f);
    Queue open;
    for (uint32_t v : region) {
        const float facing = -glm::dot(mesh.normals[v], view) / len, k = grabFrontWeight(facing);
        if (k < 1.0f) keep[v] = k;
        if (facing <= 0.0f) dist[v] = 0.0f, open.push({0.0f, v});
    }
    while (!open.empty()) {
        const auto [d, v] = open.top();
        open.pop();
        if (d > dist[v]) continue;
        for (uint32_t w : mesh.neighbors(v)) {
            const float nd = d + glm::distance(mesh.positions[v], mesh.positions[w]);
            if (!(nd < reach)) continue;
            auto [it, fresh] = dist.try_emplace(w, nd);
            if (!fresh && it->second <= nd) continue;
            it->second = nd;
            open.push({nd, w});
        }
    }
    std::vector<float> out;
    for (uint32_t v : region) {
        const auto k = keep.find(v);
        const auto d = dist.find(v);
        float r = k == keep.end() ? 1.0f : k->second;
        if (d != dist.end()) {
            const float t = std::clamp(d->second / reach, 0.0f, 1.0f);
            r = std::min(r, t * t * (3.0f - 2.0f * t));
        }
        out.push_back(r);
    }
    return out;
}

// (as it stood)
void withinOneThread(const Mesh& mesh, const glm::vec3& seed, float limit, std::vector<uint32_t>& verts, ConnectedScratch& sc,
                     std::vector<float>& dist, float bend, glm::vec3* seedNormal) {
    dist.clear();
    if (seedNormal) *seedNormal = glm::vec3(0.0f);
    if (verts.empty()) return;
    const size_t n = mesh.vertexCount();
    if (sc.stamp.size() < n) sc.stamp.resize(n, 0);
    if (sc.dist.size() < n) sc.dist.resize(n, 0.0f);
    const bool turns = bend > 0.0f && mesh.normals.size() == n;
    if (turns && sc.turn.size() < n) sc.turn.resize(n, 0.0f);
    if (sc.epoch >= 0xfffffff0u) {
        std::fill(sc.stamp.begin(), sc.stamp.end(), 0u);
        sc.epoch = 0;
    }
    const uint32_t inside = ++sc.epoch, settled = ++sc.epoch;
    uint32_t nearest = verts[0];
    float best = std::numeric_limits<float>::max();
    for (uint32_t v : verts) {
        sc.stamp[v] = inside;
        sc.dist[v] = std::numeric_limits<float>::max();
        const float d = glm::distance(mesh.positions[v], seed);
        if (d < best) best = d, nearest = v;
    }
    // The start: the triangle the grab point lies on (the nearest of those round the vertices about as near as the nearest
    // vertex), its corners each at their own distance from the point. The nearest vertex alone could lie on the other lip
    // of a slit narrower than an edge, and flipped between neighbours as the point moved over a corner.
    uint32_t start[3] = {nearest, nearest, nearest};
    glm::vec3 bary(1.0f, 0.0f, 0.0f);
    {
        float reach = 0.0f; // (the longest edge at the nearest vertex: the grab point's triangle has a corner within it)
        for (uint32_t w : mesh.neighbors(nearest)) reach = std::max(reach, glm::distance(mesh.positions[nearest], mesh.positions[w]));
        float bestTri = std::numeric_limits<float>::max();
        for (uint32_t v : verts) {
            if (glm::distance(mesh.positions[v], seed) > best + reach) continue;
            for (uint32_t t : mesh.vertexTriangles(v)) {
                const glm::uvec3& tri = mesh.triangles[t];
                if (sc.stamp[tri.x] != inside || sc.stamp[tri.y] != inside || sc.stamp[tri.z] != inside) continue;
                glm::vec3 b;
                const glm::vec3 q = closestPointOnTriangle(seed, mesh.positions[tri.x], mesh.positions[tri.y], mesh.positions[tri.z], b);
                const float d = glm::distance(q, seed);
                if (d >= bestTri) continue;
                bestTri = d, bary = b;
                start[0] = tri.x, start[1] = tri.y, start[2] = tri.z;
            }
        }
    }
    glm::vec3 normal(0.0f);
    if (mesh.normals.size() == n)
        for (int i = 0; i < 3; ++i) normal += mesh.normals[start[i]] * bary[i];
    normal = glm::length(normal) > 1e-12f ? glm::normalize(normal) : glm::vec3(0.0f);
    using Item = std::pair<float, uint32_t>;
    std::priority_queue<Item, std::vector<Item>, std::greater<Item>> open;
    const float cap = limit * kSurfaceEdgeBias; // (the path may run longer than the distance it stands for)
    // (a path's cost: its length, more where the surface has turned from the grab point's facing: see Sculpt.h)
    const bool turning = turns && normal != glm::vec3(0.0f);
    if (seedNormal && turning) *seedNormal = normal; // (and each kept vertex's turn in sc.turn)
    const auto turnShare = [](float t) { // (how far into the turned way: 0 up to the slack, 1 from kSurfaceTurnSpan radians on)
        t = std::clamp(t / kSurfaceTurnSpan, 0.0f, 1.0f);
        return t * t * (3.0f - 2.0f * t);
    };
    const auto turnOf = [&](uint32_t v) {
        const float a = std::acos(std::clamp(glm::dot(mesh.normals[v], normal), -1.0f, 1.0f));
        const float s = std::min(1.0f, glm::distance(mesh.positions[v], seed) / (2.0f * bend)); // (a sphere of radius `bend`'s turn)
        return std::max(0.0f, a - kSurfaceFold - 2.0f * std::asin(s));
    };
    for (int i = 0; i < 3; ++i) {
        const uint32_t v = start[i];
        const float d0 = glm::distance(mesh.positions[v], seed);
        if (d0 >= sc.dist[v]) continue;
        sc.dist[v] = d0;
        if (turning) sc.turn[v] = turnOf(v);
        open.push({d0, v});
    }
    // (a budget no sane mesh reaches: a vertex improves a few times at most; a distance that can't settle, from a position
    // that isn't finite, must end the search rather than run until the memory is gone)
    for (size_t budget = 64 * n + 1024; !open.empty() && budget; --budget) {
        const auto [d, u] = open.top();
        open.pop();
        if (d > sc.dist[u]) continue;
        sc.stamp[u] = settled;
        for (uint32_t w : mesh.neighbors(u)) {
            if (sc.stamp[w] != inside) continue;
            float nd = d + glm::distance(mesh.positions[u], mesh.positions[w]), turn = 0.0f;
            if (turning) {
                turn = turnOf(w);
                nd += kSurfaceTurnSlope * 0.5f * (turnShare(turn) + turnShare(sc.turn[u])) * glm::distance(mesh.positions[u], mesh.positions[w]);
            }
            if (!(nd <= cap) || !(nd < sc.dist[w])) continue; // (also NaN: it compares lower than nothing)
            sc.dist[w] = nd;
            if (turning) sc.turn[w] = turn;
            open.push({nd, w});
        }
    }
    size_t kept = 0;
    dist.reserve(verts.size());
    for (uint32_t v : verts) {
        if (sc.stamp[v] != settled) continue;
        const float d = std::max(sc.dist[v] / kSurfaceEdgeBias, glm::distance(mesh.positions[v], seed));
        if (d > limit) continue;
        verts[kept++] = v;
        dist.push_back(d);
        sc.dist[v] = d; // (what the caller reads per vertex after other filters have thinned `verts`)
    }
    verts.resize(kept);
}

std::vector<uint32_t> connectedOneThread(const Mesh& mesh, uint32_t start, const std::vector<uint32_t>& verts) {
    std::vector<uint8_t> state(mesh.vertexCount(), 0);
    for (uint32_t v : verts) state[v] = 1;
    std::vector<uint32_t> queue{start}, kept;
    state[start] = 2;
    for (size_t h = 0; h < queue.size(); ++h)
        for (uint32_t w : mesh.neighbors(queue[h]))
            if (state[w] == 1) state[w] = 2, queue.push_back(w);
    for (uint32_t v : verts)
        if (state[v] == 2) kept.push_back(v);
    return kept;
}

Mesh rough(int level, float height) {
    Mesh m = makeDoc(makeIcosphere(level, 1.0f)).mesh; // (with its adjacency)
    for (glm::vec3& p : m.positions) p *= 1.0f + height * std::sin(23.0f * p.x) * std::cos(19.0f * p.y + 7.0f * p.z);
    m.recomputeAllNormals();
    return m;
}

double ms(const std::function<void()>& f) {
    const auto t0 = std::chrono::steady_clock::now();
    f();
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
}

} // namespace

TEST(surface_walk_same_bits_as_one_thread) {
    for (const float height : {0.0f, 0.12f}) {
        const Mesh m = rough(8, height); // (655,362 vertices)
        const glm::vec3 view(0.0f, 0.0f, -1.0f), c = glm::normalize(glm::vec3(0.5f, 0.1f, 0.8f));
        uint32_t seed = 0;
        for (uint32_t v = 0; v < m.vertexCount(); ++v)
            if (glm::distance(m.positions[v], c) < glm::distance(m.positions[seed], c)) seed = v;
        for (const float radius : {0.05f, 0.4f, 1.2f}) {
            const glm::vec3 at = m.positions[seed];
            std::vector<uint32_t> region;
            for (uint32_t v = 0; v < m.vertexCount(); ++v)
                if (glm::distance(m.positions[v], at) <= radius) region.push_back(v);
            std::vector<float> front, frontWas;
            const double was = ms([&] { frontWas = frontOneThread(m, region, view, kGrabFrontReach * radius); });
            const double now = ms([&] { grabFrontField(m, region, view, kGrabFrontReach * radius, front); });
            CHECK(front == frontWas);
            ConnectedScratch sc;
            double withinNow = 0.0, withinWas = 0.0;
            for (const float bend : {0.0f, radius}) {
                std::vector<uint32_t> a = region, b = region;
                std::vector<float> da, db;
                ConnectedScratch old;
                withinWas = ms([&] { withinOneThread(m, at, radius, a, old, da, bend, nullptr); });
                withinNow = ms([&] { keepWithinSurface(m, at, radius, b, sc, db, bend); });
                CHECK(a == b);
                CHECK(da == db);
                CHECK(a.size() > 10);
            }
            std::printf("  bumps %.2f, radius %.2f, %zu vertices: front faces %.1f -> %.1f ms, surface distance %.1f -> %.1f ms\n", double(height),
                        double(radius), region.size(), was, now, withinWas, withinNow);
        }
    }
}

// Connected only: a region in two pieces, large enough for every core, keeps the piece under the seed; the stamps of what was reached stand.
TEST(surface_walk_connected_same_vertices_as_one_thread) {
    const Mesh m = rough(8, 0.0f);
    std::vector<uint32_t> region;
    uint32_t seed = 0;
    for (uint32_t v = 0; v < m.vertexCount(); ++v) {
        if (std::abs(m.positions[v].x) > 0.1f) region.push_back(v); // (a band between two caps is left out)
        if (m.positions[v].x > m.positions[seed].x) seed = v;
    }
    const std::vector<uint32_t> was = connectedOneThread(m, seed, region);
    std::vector<uint32_t> now = region;
    ConnectedScratch sc;
    keepConnected(m, m.positions[seed], now, sc);
    CHECK(now == was);
    CHECK(now.size() > 65536 && now.size() < region.size());
    for (uint32_t v : now) CHECK(sc.stamp[v] == sc.epoch);
}
