// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// What a remeshed piece must not be, counted on the result itself against the piece it was made from (qr::PieceCheck): a
// result can be "manifold" and still be torn into loose pieces, full of poles, or far off the sculpt (the 2M head at a
// Target of 200k without Symmetry: 70 pieces, a torn neck). The caller hands such a piece to the other method and keeps
// the better of the two by the same count.
#include "core/QRemeshInternal.h"

#include "core/SurfaceQuery.h"
#include "core/ThreadPool.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <numeric>

namespace sf::qr {

namespace {

using glm::vec3;

struct Half {
    uint64_t key;
    uint32_t tri;
    uint8_t forward;
};

std::vector<Half> halves(const std::vector<glm::uvec3>& tris) {
    std::vector<Half> he(3 * tris.size());
    for (uint32_t t = 0; t < tris.size(); ++t)
        for (int k = 0; k < 3; ++k) {
            const uint32_t a = tris[t][k], b = tris[t][(k + 1) % 3];
            he[3 * size_t(t) + size_t(k)] = {a < b ? (uint64_t(a) << 32) | b : (uint64_t(b) << 32) | a, t, uint8_t(a < b)};
        }
    std::sort(he.begin(), he.end(), [](const Half& x, const Half& y) { return x.key < y.key; });
    return he;
}

// Connected pieces of a triangle list (vertices no triangle uses don't count).
size_t shells(size_t nv, const std::vector<glm::uvec3>& tris) {
    std::vector<uint32_t> root(nv);
    std::iota(root.begin(), root.end(), 0u);
    auto find = [&](uint32_t v) {
        while (root[v] != v) v = root[v] = root[root[v]];
        return v;
    };
    std::vector<uint8_t> used(nv, 0);
    for (const glm::uvec3& t : tris) {
        used[t.x] = used[t.y] = used[t.z] = 1;
        const uint32_t a = find(t.x), b = find(t.y), c = find(t.z), m = std::min({a, b, c});
        root[a] = root[b] = root[c] = m;
    }
    size_t n = 0;
    for (uint32_t v = 0; v < nv; ++v) n += used[v] && find(v) == v;
    return n;
}

} // namespace

std::function<void(QuadMesh&)> g_damageForTests;

PieceCheck checkPiece(const QuadMesh& m, const WorkMesh& piece, float h, bool quick) {
    PieceCheck c;
    std::vector<glm::uvec3> T;
    T.reserve(2 * m.quads.size() + m.tris.size());
    for (const glm::uvec4& q : m.quads) T.push_back({q.x, q.y, q.z}), T.push_back({q.x, q.z, q.w});
    T.insert(T.end(), m.tris.begin(), m.tris.end());
    const size_t nt = T.size(), nv = m.P.size();
    if (nt == 0 || !(h > 0.0f)) return c;
    c.faces = m.quads.size() + m.tris.size();
    std::vector<vec3> n(nt, vec3(0.0f));
    poolFor(nt, [&](size_t b, size_t e) {
        for (size_t t = b; t < e; ++t) {
            const vec3 a = m.P[T[t].x], u = m.P[T[t].y] - a, v = m.P[T[t].z] - a, w = v - u, x = glm::cross(u, v);
            const float l = glm::length(x);
            if (l > 1e-4f * std::max({glm::dot(u, u), glm::dot(v, v), glm::dot(w, w)})) n[t] = x / l; // (else 0: no area)
        }
    }, 16384);
    for (size_t t = 0; t < nt; ++t) c.zeroArea += glm::dot(n[t], n[t]) == 0.0f;
    // Edges: open, shared by more than two faces or by two facing the same way round, folded right over.
    const std::vector<Half> he = halves(T);
    std::vector<uint32_t> openAt(nv, 0), corners(nv, 0), edgesAt(nv, 0);
    std::vector<std::pair<uint32_t, uint32_t>> open;
    for (size_t i = 0; i < he.size();) {
        size_t j = i, fw = 0;
        while (j < he.size() && he[j].key == he[i].key) fw += he[j++].forward;
        const uint32_t a = uint32_t(he[i].key >> 32), b = uint32_t(he[i].key & 0xffffffffu);
        ++edgesAt[a], ++edgesAt[b];
        if (j - i == 1) ++openAt[a], ++openAt[b], open.push_back({a, b});
        else if (j - i > 2 || fw != 1) ++c.nonManifold;
        else if (glm::dot(n[he[i].tri], n[he[i + 1].tri]) < -0.5f) ++c.folded; // (two faces back to back: over 120 degrees)
        i = j;
    }
    // Vertices whose faces form more than one fan: the walk round the vertex must pass every corner.
    for (const glm::uvec3& t : T) ++corners[t.x], ++corners[t.y], ++corners[t.z];
    std::vector<uint32_t> off(nv + 1, 0), at(3 * nt);
    for (size_t v = 0; v < nv; ++v) off[v + 1] = off[v] + corners[v];
    {
        std::vector<uint32_t> fill(off.begin(), off.end() - 1);
        for (uint32_t t = 0; t < nt; ++t)
            for (int k = 0; k < 3; ++k) at[fill[T[t][k]]++] = t;
    }
    std::atomic<size_t> fans{0};
    if (!quick) poolFor(nv, [&](size_t b, size_t e) {
        std::vector<std::pair<uint32_t, uint32_t>> ring;
        size_t bad = 0;
        for (size_t v = b; v < e; ++v) {
            if (corners[v] == 0) continue;
            ring.clear(); // (next, prev) round v
            for (uint32_t i = off[v]; i < off[v + 1]; ++i) {
                const glm::uvec3 t = T[at[i]];
                const int k = t.x == v ? 0 : t.y == v ? 1 : 2;
                ring.push_back({t[(k + 1) % 3], t[(k + 2) % 3]});
            }
            size_t start = 0;
            if (openAt[v])
                for (size_t i = 0; i < ring.size(); ++i)
                    if (std::none_of(ring.begin(), ring.end(), [&](const auto& r) { return r.second == ring[i].first; })) start = i;
            size_t walked = 1;
            for (uint32_t to = ring[start].second; walked <= ring.size(); ++walked) {
                const auto it = std::find_if(ring.begin(), ring.end(), [&](const auto& r) { return r.first == to; });
                if (it == ring.end() || size_t(it - ring.begin()) == start) break;
                to = it->second;
            }
            bad += walked != ring.size();
        }
        fans += bad;
    }, 16384);
    c.nonManifold += fans.load();
    // Poles: quad-mesh vertices off the open border with other than four quads (counted on the quads' own edges).
    if (!quick) {
        std::vector<uint32_t> valence(nv, 0);
        std::vector<uint8_t> border(nv, 0);
        for (const auto& [a, b] : open) border[a] = border[b] = 1;
        for (const glm::uvec4& q : m.quads)
            for (int k = 0; k < 4; ++k) ++valence[q[k]];
        for (size_t v = 0; v < nv; ++v) c.poles += valence[v] != 0 && valence[v] != 4 && !border[v];
    }
    // Loose pieces the piece itself doesn't have (a piece is one shell unless the symmetry cut split it).
    const size_t made = shells(nv, T);
    if (made > 1) {
        const size_t own = shells(piece.P.size(), piece.T);
        c.extraShells = made > own ? made - own : 0;
    }
    // Open edges away from the piece's own (its openings, the symmetry cut).
    if (!open.empty()) {
        std::vector<vec3> oa, ob;
        const std::vector<Half> pe = halves(piece.T);
        for (size_t i = 0; i < pe.size();) {
            size_t j = i;
            while (j < pe.size() && pe[j].key == pe[i].key) ++j;
            if (j - i == 1) oa.push_back(piece.P[uint32_t(pe[i].key >> 32)]), ob.push_back(piece.P[uint32_t(pe[i].key & 0xffffffffu)]);
            i = j;
        }
        SegmentBVH own;
        if (!oa.empty()) own.build(std::move(oa), std::move(ob));
        for (const auto& [a, b] : open) {
            SurfaceHit hit;
            if (own.empty() || !own.closestPoint(0.5f * (m.P[a] + m.P[b]), 3.0f * h, hit)) ++c.strayOpen;
        }
    }
    if (quick) return c;
    // The sculpt against the result: the middles of up to ~100k of the piece's triangles, evenly through it (not its
    // points: the list can hold other pieces' too).
    TriangleBVH result;
    result.build(m.P, std::move(T));
    const size_t stride = std::max<size_t>(1, piece.T.size() / 100000), count = piece.T.size() / stride;
    std::vector<float> d(count, 0.0f);
    poolFor(count, [&](size_t b, size_t e) {
        for (size_t i = b; i < e; ++i) {
            SurfaceHit hit;
            const glm::uvec3 t = piece.T[i * stride];
            const vec3 p = (piece.P[t.x] + piece.P[t.y] + piece.P[t.z]) / 3.0f;
            d[i] = result.closestPoint(p, 1e30f, hit) ? glm::distance(p, hit.position) : 1e30f;
        }
    }, 4096);
    if (count) {
        const size_t k = count - 1 - count / 1000;
        std::nth_element(d.begin(), d.begin() + std::ptrdiff_t(k), d.end());
        c.most = d[k] / h;
        c.farthest = *std::max_element(d.begin() + std::ptrdiff_t(k), d.end()) / h;
    }
    return c;
}

} // namespace sf::qr
