// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Quad Remesh 2 at scale: a layout of a few ten thousand quads, each refined into a grid of n x n.
//
// One integer-grid map for the whole result needs several proxy triangles per quad, and the proxy stops at ~400k
// triangles (its solve grows faster than its size), so past ~40k quads a proxy triangle holds several lattice points and
// the extraction leaves folds and pinched edges, more of them the finer the Target. Here the map is only solved for the
// layout, at a size it does well (kQRemeshLayoutQuads); its quads are the patches, and the result is made from them:
//
//  - Manifold by construction: a regular n x n refinement of a manifold quad mesh is a manifold quad mesh, whatever
//    the positions; the layout itself is checked, and solved again with another n when it isn't one.
//  - Parallel with no stitching: a patch only shares its border points, which are numbered per layout edge, so the
//    patches are filled, relaxed and put on the sculpt on all cores.
//  - The cost of the solve doesn't grow with the input or the Target; what does (one search tree over the sculpt, one
//    decimation in blocks, closest points) is linear and parallel.
//
// Poles stay the layout's (so there are far fewer than one map at the full Target makes) and edge loops run through whole
// patches. The last resort, for a surface no layout comes out clean on, pairs an even triangulation of it into quads:
// more poles, but quads on a manifold all the same.
//
// The idea of a coarse quad layout refined regularly is old (e.g. "Mixed-Integer Quadrangulation", Bommes, Zimmer &
// Kobbelt 2009, and "Quad Layout Embedding via Aligned Parameterization", Campen & Kobbelt 2014); the refinement and
// the relaxation here are our own.
#include "core/QRemesh2.h"

#include "core/Parallel.h"
#include "core/ThreadPool.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <iterator>
#include <numeric>

namespace sf::qr {

using namespace qr2;

namespace {

// What the refinement works on: quads, and which of their vertices lie on a feature line.
struct Layout {
    std::vector<vec3> P;
    std::vector<glm::uvec4> quads;
    std::vector<uint8_t> feature;
};

// Vertex -> quad corners (4 * quad + corner), ascending.
struct Corners {
    std::vector<uint32_t> off, at;
    void build(size_t nv, const std::vector<glm::uvec4>& quads) {
        off.assign(nv + 1, 0);
        for (const glm::uvec4& q : quads)
            for (int k = 0; k < 4; ++k) ++off[q[k] + 1];
        for (size_t v = 0; v < nv; ++v) off[v + 1] += off[v];
        at.resize(quads.size() * 4);
        std::vector<uint32_t> fill(off.begin(), off.end() - 1);
        for (uint32_t f = 0; f < quads.size(); ++f)
            for (uint32_t k = 0; k < 4; ++k) at[fill[quads[f][int(k)]]++] = 4 * f + k;
    }
};

// The edges of a quad mesh once each: ends (a < b), how many quads use it, and per quad side its edge.
struct Edges {
    struct Edge {
        uint32_t a, b, uses;
    };
    std::vector<Edge> list;
    std::vector<uint32_t> side; // 4 * quad + k (corner k -> k + 1)
    void build(const std::vector<glm::uvec4>& quads) {
        std::vector<std::pair<uint64_t, uint32_t>> he;
        he.reserve(quads.size() * 4);
        for (uint32_t f = 0; f < quads.size(); ++f)
            for (uint32_t k = 0; k < 4; ++k) he.push_back({edgeKey(quads[f][int(k)], quads[f][int((k + 1) % 4)]), 4 * f + k});
        std::sort(he.begin(), he.end());
        side.resize(he.size());
        for (size_t i = 0; i < he.size(); ++i) {
            if (i == 0 || he[i].first != he[i - 1].first)
                list.push_back({uint32_t(he[i].first >> 32), uint32_t(he[i].first & 0xffffffffu), 0});
            ++list.back().uses;
            side[he[i].second] = uint32_t(list.size() - 1);
        }
    }
};

vec3 quadNormal(const std::vector<vec3>& P, const glm::uvec4& q) { return glm::cross(P[q.z] - P[q.x], P[q.w] - P[q.y]); }

// The closest point of the sculpt on a side that faces along `n` (a thin wall's other side is nearer than its own when
// a patch's chord cuts through it); without one in reach, the closest point.
vec3 ontoSurface(const TriangleBVH& surface, const vec3& p, const vec3& n, float reach) {
    SurfaceHit hit;
    const FacingFilter along{n, 0.0f};
    if (surface.closestPoint(p, reach, hit, &along)) return hit.position;
    return surface.closestPoint(p, reach, hit) ? hit.position : p;
}

// How far the quads' corners are from right angles, in degrees (SF_QREMESH_TIMING).
double angleDeviation(const std::vector<vec3>& P, const std::vector<glm::uvec4>& quads) {
    double sum = 0.0;
    for (const glm::uvec4& q : quads)
        for (int k = 0; k < 4; ++k) {
            const vec3 a = safeNormalize(P[q[(k + 1) % 4]] - P[q[k]]), b = safeNormalize(P[q[(k + 3) % 4]] - P[q[k]]);
            sum += std::abs(90.0 - glm::degrees(std::acos(std::clamp(double(glm::dot(a, b)), -1.0, 1.0))));
        }
    return quads.empty() ? 0.0 : sum / double(quads.size() * 4);
}

// Closes the holes a layout has where the piece has none: a loop of open edges away from the piece's own lines gets a point
// in its middle and a star of quads round it (with one triangle when it is odd). Returns the loops closed.
size_t closeLayoutHoles(QuadMesh& m, const SegmentBVH& lines, const TriangleBVH& surface, float h) {
    struct Side {
        uint64_t key;
        uint32_t from, to;
    };
    std::vector<Side> sides;
    for (const glm::uvec4& q : m.quads)
        for (int k = 0; k < 4; ++k) sides.push_back({edgeKey(q[k], q[(k + 1) % 4]), q[k], q[(k + 1) % 4]});
    for (const glm::uvec3& t : m.tris)
        for (int k = 0; k < 3; ++k) sides.push_back({edgeKey(t[k], t[(k + 1) % 3]), t[k], t[(k + 1) % 3]});
    std::sort(sides.begin(), sides.end(), [](const Side& x, const Side& y) { return x.key < y.key; });
    std::vector<uint32_t> next(m.P.size(), kNone); // along the hole, against the faces' winding
    for (size_t i = 0; i < sides.size(); ++i)
        if ((i == 0 || sides[i].key != sides[i - 1].key) && (i + 1 == sides.size() || sides[i].key != sides[i + 1].key))
            next[sides[i].to] = sides[i].from;
    std::vector<uint8_t> seen(m.P.size(), 0);
    size_t closed = 0;
    std::vector<uint32_t> loop;
    for (uint32_t v0 = 0; v0 < next.size(); ++v0) {
        if (next[v0] == kNone || seen[v0]) continue;
        loop.clear();
        size_t own = 0;
        uint32_t v = v0;
        for (; v != kNone && !seen[v]; v = next[v]) {
            seen[v] = 1;
            loop.push_back(v);
            SurfaceHit hit;
            own += next[v] != kNone && !lines.empty() && lines.closestPoint(0.5f * (m.P[v] + m.P[next[v]]), h, hit);
        }
        if (v != v0 || loop.size() < 3 || loop.size() > 16 || own * 2 >= loop.size()) continue; // (a big one: solved again)
        ++closed;
        if (loop.size() == 4) {
            m.quads.push_back({loop[0], loop[1], loop[2], loop[3]});
            continue;
        }
        vec3 c(0.0f);
        for (uint32_t u : loop) c += m.P[u];
        c /= float(loop.size());
        SurfaceHit hit;
        if (surface.closestPoint(c, 4.0f * h, hit)) c = hit.position;
        const uint32_t mid = uint32_t(m.P.size());
        m.P.push_back(c);
        if (!m.feature.empty()) m.feature.push_back(0);
        size_t i = 0;
        for (; i + 2 <= loop.size(); i += 2) m.quads.push_back({mid, loop[i], loop[i + 1], loop[(i + 2) % loop.size()]});
        if (i < loop.size()) m.tris.push_back({mid, loop[i], loop[0]});
    }
    return closed;
}

// A layout that can be refined: every open edge on an open edge of the piece (or the symmetry cut), no quad stretched
// far past the others (a tear).
bool layoutHolds(const FieldPieceResult& r, const SegmentBVH& lines, float h, const char*& why) {
    Edges e;
    e.build(r.mesh.quads);
    std::vector<float> len;
    len.reserve(e.list.size());
    size_t holes = 0;
    for (const Edges::Edge& x : e.list) {
        const vec3 a = r.mesh.P[x.a], b = r.mesh.P[x.b];
        len.push_back(glm::length(a - b));
        if (x.uses != 1 || !r.mesh.tris.empty()) continue;
        SurfaceHit hit;
        if (lines.empty() || !lines.closestPoint(0.5f * (a + b), h, hit)) {
            if (++holes <= 6 && std::getenv("SF_QREMESH_TIMING"))
                std::fprintf(stderr, "  layered: open at %.3f %.3f %.3f, edge %.3f, reach %.3f\n", a.x, a.y, a.z, glm::length(a - b), h);
        }
    }
    if (len.empty()) {
        why = "empty layout";
        return false;
    }
    const float longest = *std::max_element(len.begin(), len.end());
    std::nth_element(len.begin(), len.begin() + long(len.size() / 2), len.end());
    if (longest > 12.0f * len[len.size() / 2]) {
        why = "torn layout";
        return false;
    }
    if (holes > 0) why = "hole in the layout";
    return holes == 0;
}

// The layout lies on the sculpt and all of the sculpt lies under it: a map folded over at an opening can leave a whole
// part out, or span it, with every open edge still on the piece's own.
bool layoutCovers(const QuadMesh& m, const WorkMesh& piece, const TriangleBVH& surface, float H, const char*& why) {
    std::vector<glm::uvec3> tris = m.tris;
    for (const glm::uvec4& q : m.quads) tris.push_back({q.x, q.y, q.z}), tris.push_back({q.x, q.z, q.w});
    TriangleBVH layout;
    if (!layout.build(m.P, tris)) return false;
    std::atomic<size_t> off{0}, missed{0};
    poolFor(tris.size(), [&](size_t b, size_t e) {
        for (size_t t = b; t < e; ++t) {
            SurfaceHit hit;
            if (!surface.closestPoint((m.P[tris[t].x] + m.P[tris[t].y] + m.P[tris[t].z]) / 3.0f, 0.75f * H, hit)) ++off;
        }
    }, 1024);
    const size_t stride = std::max<size_t>(1, piece.T.size() / 40000);
    poolFor(piece.T.size() / stride, [&](size_t b, size_t e) {
        for (size_t i = b; i < e; ++i) {
            SurfaceHit hit;
            if (!layout.closestPoint(piece.P[piece.T[i * stride].x], 1.5f * H, hit)) ++missed;
        }
    }, 1024);
    if (missed) why = "part of the sculpt missing";
    else if (off) why = "layout off the sculpt";
    return !missed && !off;
}

// Quads and triangles to quads only, by a middle point on each edge and in each face (a triangle makes three).
Layout splitFaces(const std::vector<vec3>& P, const std::vector<glm::uvec4>& quads, const std::vector<glm::uvec3>& tris,
                  const std::vector<uint8_t>& feature, const std::unordered_set<uint64_t>& featureEdges) {
    Layout out;
    out.P = P;
    out.feature = feature;
    out.feature.resize(P.size(), 0);
    std::vector<uint64_t> keys;
    for (const glm::uvec4& q : quads)
        for (int k = 0; k < 4; ++k) keys.push_back(edgeKey(q[k], q[(k + 1) % 4]));
    for (const glm::uvec3& t : tris)
        for (int k = 0; k < 3; ++k) keys.push_back(edgeKey(t[k], t[(k + 1) % 3]));
    std::sort(keys.begin(), keys.end());
    keys.erase(std::unique(keys.begin(), keys.end()), keys.end());
    const uint32_t mid0 = uint32_t(P.size());
    for (uint64_t key : keys) {
        const uint32_t a = uint32_t(key >> 32), b = uint32_t(key & 0xffffffffu);
        out.P.push_back(0.5f * (P[a] + P[b]));
        out.feature.push_back(featureEdges.empty() ? uint8_t(out.feature[a] && out.feature[b]) : uint8_t(featureEdges.count(key)));
    }
    auto mid = [&](uint32_t a, uint32_t b) {
        return mid0 + uint32_t(std::lower_bound(keys.begin(), keys.end(), edgeKey(a, b)) - keys.begin());
    };
    auto face = [&](const uint32_t* v, int n) {
        vec3 c(0.0f);
        for (int k = 0; k < n; ++k) c += P[v[k]];
        const uint32_t m = uint32_t(out.P.size());
        out.P.push_back(c / float(n));
        out.feature.push_back(0);
        for (int k = 0; k < n; ++k) out.quads.push_back({v[k], mid(v[k], v[(k + 1) % n]), m, mid(v[(k + n - 1) % n], v[k])});
    };
    for (const glm::uvec4& q : quads) {
        const uint32_t v[4] = {q.x, q.y, q.z, q.w};
        face(v, 4);
    }
    for (const glm::uvec3& t : tris) {
        const uint32_t v[3] = {t.x, t.y, t.z};
        face(v, 3);
    }
    return out;
}

// The last resort: an even triangulation of the piece, its triangles paired into the squarest quads, every face split
// into quads. A piece that isn't a manifold itself is cut apart where it isn't (each fan gets its own vertex).
Layout pairedLayout(const WorkMesh& piece, const TriangleBVH& surface, const SegmentBVH& lines, const QRemeshOptions& opt, double area,
                    double wantQuads, const std::function<bool()>& cancelled) {
    const float edge = float(std::sqrt(area / (0.433 * std::max(wantQuads / 2.1, 16.0)))); // (two triangles in a pair make four quads)
    ProxySource ps;
    ps.mesh = &piece;
    ps.surface = &surface;
    ps.features = lines.empty() ? nullptr : &lines;
    ps.keepGroups = opt.keepGroups;
    ps.blocksFromSurface = true;
    ps.cancelled = cancelled;
    WorkMesh pre;
    if (piece.T.size() > 300000) {
        std::unordered_set<uint64_t> none;
        pre = preDecimate(ps, edge, none);
        if (cancelled()) return {};
        ps.mesh = &pre;
    }
    ProxyBuilder pb(ps);
    pb.decimate(edge);
    pb.remesh(edge, {}, 3);
    if (cancelled()) return {};
    Proxy p = pb.result();
    // One vertex per fan (opp only joins triangles that share an edge properly).
    {
        const uint32_t nc = uint32_t(p.T.size() * 3);
        std::vector<uint32_t> parent(nc);
        std::iota(parent.begin(), parent.end(), 0u);
        auto find = [&](uint32_t x) {
            while (parent[x] != x) x = parent[x] = parent[parent[x]];
            return x;
        };
        auto next = [](uint32_t c) { return c % 3 == 2 ? c - 2 : c + 1; };
        for (uint32_t c = 0; c < nc; ++c)
            if (const uint32_t o = p.opp[c]; o != kNone) parent[find(c)] = find(next(o)), parent[find(next(c))] = find(o);
        std::vector<uint32_t> id(nc, kNone);
        std::vector<vec3> P;
        for (uint32_t c = 0; c < nc; ++c) {
            const uint32_t r = find(c);
            if (id[r] == kNone) id[r] = uint32_t(P.size()), P.push_back(p.P[p.T[c / 3][int(c % 3)]]);
        }
        for (uint32_t c = 0; c < nc; ++c) p.T[c / 3][int(c % 3)] = id[find(c)];
        p.P = std::move(P);
    }
    struct Pair {
        float cost;
        uint32_t corner;
    };
    std::vector<Pair> pairs;
    auto quadOf = [&](uint32_t c) { // the two triangles across corner c's edge, wound like them
        const uint32_t o = p.opp[c], t = c / 3, k = c % 3;
        return glm::uvec4(p.T[t][int(k)], p.T[o / 3][int((o % 3 + 2) % 3)], p.T[t][int((k + 1) % 3)], p.T[t][int((k + 2) % 3)]);
    };
    for (uint32_t c = 0; c < p.opp.size(); ++c) {
        if (p.opp[c] == kNone || p.opp[c] < c || p.feature[c]) continue;
        const glm::uvec4 q = quadOf(c);
        if (q.y == q.w) continue;
        float worst = 0.0f;
        for (int k = 0; k < 4; ++k) {
            const vec3 a = safeNormalize(p.P[q[(k + 1) % 4]] - p.P[q[k]]), b = safeNormalize(p.P[q[(k + 3) % 4]] - p.P[q[k]]);
            worst = std::max(worst, std::abs(glm::dot(a, b)));
        }
        if (worst < 0.9f) pairs.push_back({worst, c});
    }
    std::sort(pairs.begin(), pairs.end(), [](const Pair& x, const Pair& y) { return x.cost < y.cost || (x.cost == y.cost && x.corner < y.corner); });
    std::vector<uint8_t> used(p.T.size(), 0);
    std::vector<glm::uvec4> quads;
    std::vector<glm::uvec3> tris;
    for (const Pair& x : pairs) {
        const uint32_t s = x.corner / 3, t = p.opp[x.corner] / 3;
        if (used[s] || used[t]) continue;
        used[s] = used[t] = 1;
        quads.push_back(quadOf(x.corner));
    }
    for (uint32_t t = 0; t < p.T.size(); ++t)
        if (!used[t]) tris.push_back(p.T[t]);
    std::vector<uint8_t> feature(p.P.size(), 0);
    std::unordered_set<uint64_t> featureEdges;
    for (uint32_t c = 0; c < p.feature.size(); ++c)
        if (p.feature[c]) {
            const uint32_t a = p.T[c / 3][int(c % 3)], b = p.T[c / 3][int((c % 3 + 1) % 3)];
            feature[a] = feature[b] = 1;
            featureEdges.insert(edgeKey(a, b));
        }
    return splitFaces(p.P, quads, tris, feature, featureEdges);
}

// A pit narrower than a layout quad: no point of a patch starts over it, and the closest point from its flat start is on the
// rim, so the grid bridges it though its own quads are fine enough to go in. Here the sculpt asks instead (fitting in both
// directions, e.g. Kobbelt, Vorsatz, Labsik & Seidel, "A shrink wrapping approach to remeshing polygonal surfaces", 1999):
// each of its points left farther than `tau` from the result pulls the corners of the nearest triangle to it, the farther the
// harder, and the grid round them is evened out again on the sculpt. Returns the points left far after the last round.
template <class Even>
size_t reachIn(std::vector<vec3>& P, const std::vector<glm::uvec4>& quads, const Corners& at, const std::vector<vec3>& source,
               const TriangleBVH& surface, float h, const std::function<bool(uint32_t)>& mayMove, const Even& even) {
    const float tau = 0.6f * h;
    const size_t stride = std::max<size_t>(1, source.size() / 2000000);
    std::vector<glm::uvec3> tris(quads.size() * 2);
    size_t far = 0;
    std::vector<uint8_t> mark(P.size(), 0);
    for (int round = 0; round < 10; ++round) {
        for (size_t f = 0; f < quads.size(); ++f) {
            const glm::uvec4 q = quads[f];
            tris[2 * f] = {q.x, q.y, q.z}, tris[2 * f + 1] = {q.x, q.z, q.w};
        }
        TriangleBVH result;
        if (!result.build(P, tris)) return far;
        std::vector<SurfaceHit> hits(source.size() / stride);
        std::vector<float> off(hits.size(), 0.0f);
        poolFor(hits.size(), [&](size_t b, size_t e) {
            for (size_t i = b; i < e; ++i) {
                const vec3 p = source[i * stride];
                SurfaceHit near;
                if (result.closestPoint(p, tau, near)) continue;
                if (result.closestPoint(p, 40.0f * h, hits[i])) off[i] = glm::length(p - hits[i].position);
            }
        }, 1024);
        std::vector<glm::vec4> pull(P.size(), glm::vec4(0.0f));
        far = 0;
        for (size_t i = 0; i < hits.size(); ++i) {
            if (off[i] == 0.0f) continue;
            ++far;
            const glm::uvec3 t = tris[hits[i].prim];
            const vec3 d = source[i * stride] - hits[i].position;
            for (int k = 0; k < 3; ++k) {
                const float w = hits[i].bary[k] * off[i] * off[i];
                pull[t[k]] += glm::vec4(w * d, w);
            }
        }
        if (!far) break;
        std::vector<uint32_t> move;
        for (uint32_t v = 0; v < P.size(); ++v) {
            if (!(pull[v].w > 0.0f) || !mayMove(v)) continue;
            const vec3 to = P[v] + vec3(pull[v]) / pull[v].w;
            SurfaceHit hit;
            P[v] = surface.closestPoint(to, 4.0f * h, hit) ? hit.position : to;
            move.push_back(v), mark[v] = 1;
        }
        // The pulled points and three rings round them, so that the quads follow into the pit instead of one point alone.
        const size_t pulled = move.size();
        for (int ring = 0; ring < 3; ++ring)
            for (size_t i = 0, was = move.size(); i < was; ++i)
                for (uint32_t c = at.off[move[i]]; c < at.off[move[i] + 1]; ++c)
                    for (uint32_t u : {quads[at.at[c] / 4].x, quads[at.at[c] / 4].y, quads[at.at[c] / 4].z, quads[at.at[c] / 4].w})
                        if (!mark[u] && mayMove(u)) mark[u] = 1, move.push_back(u);
        even(move, pulled);
        for (uint32_t v : move) mark[v] = 0;
    }
    return far;
}

// Refines every quad of the layout into n x n on the sculpt.
bool refineLayout(const Layout& base, int n, int axis, const std::vector<vec3>& source, const TriangleBVH& surface, const SegmentBVH& lines, float h, int smooth,
                  const std::function<bool(float)>& step, FieldPieceResult& out) {
    StageClock clock("layered");
    const std::vector<vec3>& B = base.P;
    const uint32_t nb = uint32_t(B.size()), nf = uint32_t(base.quads.size()), inner = uint32_t(n - 1);
    Edges edges;
    edges.build(base.quads);
    const uint32_t ne = uint32_t(edges.list.size());
    const uint32_t firstFace = nb + ne * inner;
    const size_t nv = size_t(firstFace) + size_t(nf) * inner * inner;
    const float H = h * float(n); // a patch's edge
    // The point (i, j) of quad f's grid: x at (0, 0), y at (n, 0), z at (n, n), w at (0, n).
    auto onEdge = [&](uint32_t f, uint32_t side, uint32_t i) { // i from corner `side` towards the next one
        const uint32_t a = base.quads[f][int(side)], b = base.quads[f][int((side + 1) % 4)];
        return i == 0 ? a : i == uint32_t(n) ? b : nb + edges.side[4 * f + side] * inner + (a < b ? i : uint32_t(n) - i) - 1;
    };
    auto grid = [&](uint32_t f, uint32_t i, uint32_t j) {
        const uint32_t N = uint32_t(n);
        if (j == 0) return onEdge(f, 0, i);
        if (i == N) return onEdge(f, 1, j);
        if (j == N) return onEdge(f, 2, N - i);
        if (i == 0) return onEdge(f, 3, N - j);
        return firstFace + f * inner * inner + (j - 1) * inner + i - 1;
    };
    std::vector<vec3> nrm(nb, vec3(0.0f));
    for (const glm::uvec4& q : base.quads) {
        const vec3 m = quadNormal(B, q);
        for (int k = 0; k < 4; ++k) nrm[q[k]] += m;
    }
    for (vec3& m : nrm) m = safeNormalize(m);
    // Feature lines: layout edges along one, their points slide on it; layout vertices where lines meet, end or turn stay.
    enum : uint8_t { Free = 0, Line = 1, Pinned = 2 };
    std::vector<uint8_t> kind(nv, Free);
    std::vector<uint8_t> lineEdge(ne, 0); // 1: on a feature line, 2: an open edge off any
    std::vector<glm::uvec2> along;
    along.assign(firstFace, glm::uvec2(kNone));
    for (uint32_t e = 0; e < ne; ++e) {
        const Edges::Edge& x = edges.list[e];
        SurfaceHit hit;
        bool near = !lines.empty() && lines.closestPoint(0.5f * (B[x.a] + B[x.b]), (x.uses == 1 ? 0.5f : 0.1f) * H, hit);
        // The line has to run the edge's whole length: past its end, or across to another line, the points would pile up.
        if (near && x.uses != 1) {
            const vec3 way = (B[x.b] - B[x.a]) / float(n);
            vec3 last = B[x.a];
            for (int i = 1; i <= n && near; ++i) {
                vec3 p = B[x.b];
                if (i < n) near = lines.closestPoint(B[x.a] + float(i) * way, 0.5f * H, hit), p = hit.position;
                near = near && glm::dot(p - last, way) > 0.3f * glm::dot(way, way);
                last = p;
            }
        }
        if (near && (x.uses == 1 || (base.feature[x.a] && base.feature[x.b]))) lineEdge[e] = 1;
        else if (x.uses == 1) lineEdge[e] = 2;
        if (!lineEdge[e]) continue;
        auto join = [&](uint32_t v, uint32_t u) {
            glm::uvec2& s = along[v];
            if (s.x == kNone) s.x = u, kind[v] = Line;
            else if (s.y == kNone) s.y = u;
            else kind[v] = Pinned;
        };
        const uint32_t first = nb + e * inner;
        join(x.a, inner ? first : x.b);
        join(x.b, inner ? first + inner - 1 : x.a);
        for (uint32_t i = 0; i < inner; ++i) {
            kind[first + i] = Line;
            along[first + i] = {i == 0 ? x.a : first + i - 1, i + 1 == inner ? x.b : first + i + 1};
        }
    }
    std::vector<uint8_t> rim(nv, 0);
    for (uint32_t e = 0; e < ne; ++e) {
        if (edges.list[e].uses != 1) continue;
        rim[edges.list[e].a] = rim[edges.list[e].b] = 1;
        for (uint32_t i = 0; i < inner; ++i) rim[nb + e * inner + i] = 1;
    }
    std::vector<vec3>& P = out.mesh.P;
    P.assign(nv, vec3(0.0f));
    std::copy(B.begin(), B.end(), P.begin());
    std::vector<uint8_t> onPlane(axis >= 0 ? nv : 0, 0);
    if (axis >= 0)
        for (uint32_t e = 0; e < ne; ++e) {
            const Edges::Edge& x = edges.list[e];
            if (x.uses != 1 || std::abs(B[x.a][axis]) > 0.05f * H || std::abs(B[x.b][axis]) > 0.05f * H) continue;
            onPlane[x.a] = onPlane[x.b] = 1;
            for (uint32_t i = 0; i < inner; ++i) onPlane[nb + e * inner + i] = 1;
        }
    auto ontoLine = [&](uint32_t v, vec3 q) {
        SurfaceHit hit;
        if (!lines.empty() && lines.closestPoint(q, H, hit)) q = hit.position;
        if (axis >= 0 && onPlane[v]) q[axis] = 0.0f;
        return q;
    };
    for (uint32_t v = 0; v < nb; ++v)
        if (kind[v] == Line && along[v].y == kNone) kind[v] = Pinned; // a line's end
    // The patches' borders, then their insides from the four borders (a Coons patch), each point onto the sculpt.
    poolFor(ne, [&](size_t b, size_t e) {
        for (size_t k = b; k < e; ++k) {
            const Edges::Edge& x = edges.list[k];
            for (uint32_t i = 0; i < inner; ++i) {
                const float t = float(i + 1) / float(n);
                const uint32_t v = nb + uint32_t(k) * inner + i;
                const vec3 q = glm::mix(B[x.a], B[x.b], t);
                P[v] = lineEdge[k] == 1 ? ontoLine(v, q) : ontoSurface(surface, q, safeNormalize(glm::mix(nrm[x.a], nrm[x.b], t)), 2.0f * H);
                if (axis >= 0 && onPlane[v]) P[v][axis] = 0.0f;
            }
        }
    }, 256);
    if (!step(0.1f)) return false;
    poolFor(nf, [&](size_t b, size_t e) {
        for (size_t k = b; k < e; ++k) {
            const uint32_t f = uint32_t(k), N = uint32_t(n);
            const glm::uvec4 c = base.quads[f];
            for (uint32_t j = 1; j < N; ++j)
                for (uint32_t i = 1; i < N; ++i) {
                    const float u = float(i) / float(n), v = float(j) / float(n);
                    const vec3 flat = glm::mix(glm::mix(B[c.x], B[c.y], u), glm::mix(B[c.w], B[c.z], u), v);
                    const vec3 q = glm::mix(P[grid(f, i, 0)], P[grid(f, i, N)], v) + glm::mix(P[grid(f, 0, j)], P[grid(f, N, j)], u) - flat;
                    const vec3 m = safeNormalize(glm::mix(glm::mix(nrm[c.x], nrm[c.y], u), glm::mix(nrm[c.w], nrm[c.z], u), v));
                    P[grid(f, i, j)] = ontoSurface(surface, q, m, 2.0f * H);
                }
        }
    }, 64);
    clock.lap("patches");
    if (!step(0.25f)) return false;
    std::vector<glm::uvec4>& quads = out.mesh.quads;
    quads.resize(size_t(nf) * size_t(n) * size_t(n));
    poolFor(nf, [&](size_t b, size_t e) {
        for (size_t f = b; f < e; ++f)
            for (uint32_t j = 0; j < uint32_t(n); ++j)
                for (uint32_t i = 0; i < uint32_t(n); ++i)
                    quads[f * size_t(n) * size_t(n) + j * uint32_t(n) + i] = {grid(uint32_t(f), i, j), grid(uint32_t(f), i + 1, j),
                                                                             grid(uint32_t(f), i + 1, j + 1), grid(uint32_t(f), i, j + 1)};
    }, 256);
    Corners at;
    at.build(nv, quads);
    clock.lap("quads");
    // Relaxation: each point towards the middle of its neighbours, along the surface and back onto the sculpt.
    std::vector<vec3> fn(quads.size()), N(nv), next(nv);
    auto normals = [&] {
        poolFor(quads.size(), [&](size_t b, size_t e) {
            for (size_t f = b; f < e; ++f) fn[f] = quadNormal(P, quads[f]);
        }, 16384);
        poolFor(nv, [&](size_t b, size_t e) {
            for (size_t v = b; v < e; ++v) {
                vec3 m(0.0f);
                for (uint32_t i = at.off[v]; i < at.off[v + 1]; ++i) m += fn[at.at[i] / 4];
                N[v] = safeNormalize(m);
            }
        }, 16384);
    };
    auto middle = [&](size_t v) {
        vec3 c(0.0f);
        for (uint32_t i = at.off[v]; i < at.off[v + 1]; ++i) {
            const glm::uvec4 q = quads[at.at[i] / 4];
            const uint32_t k = at.at[i] % 4;
            c += P[q[int((k + 1) % 4)]] + P[q[int((k + 3) % 4)]];
        }
        return c / float(2 * (at.off[v + 1] - at.off[v]));
    };
    auto moved = [&](size_t v, float amount, bool project = true) {
        if (kind[v] == Pinned) return P[v];
        if (kind[v] == Line) return ontoLine(uint32_t(v), glm::mix(P[v], 0.5f * (P[along[v].x] + P[along[v].y]), amount));
        vec3 d = middle(v) - P[v];
        d -= N[v] * glm::dot(N[v], d);
        return project ? ontoSurface(surface, P[v] + amount * d, N[v], 2.0f * h) : P[v] + amount * d;
    };
    for (int it = 0; it < smooth; ++it) {
        normals();
        // The moves run along the surface, so every third one back onto it is enough (the closest points are most of the cost).
        const bool project = it % 3 == 2 || it + 1 == smooth;
        poolFor(nv, [&](size_t b, size_t e) {
            for (size_t v = b; v < e; ++v) next[v] = moved(v, 0.6f, project);
        }, 4096);
        P.swap(next);
        if (!step(0.25f + 0.6f * float(it + 1) / float(smooth))) return false;
    }
    clock.lap("relax");
    if (clock.on) std::fprintf(stderr, "  layered: relaxed corners %.2f degrees off square\n", angleDeviation(P, quads));
    auto mayReach = [&](uint32_t v) { return kind[v] == Free && !rim[v] && !(axis >= 0 && onPlane[v]); };
    auto even = [&](const std::vector<uint32_t>& move, size_t pulled) {
        for (int it = 0; it < 3; ++it) {
            normals();
            // (the pulled points keep their place in the first pass: their neighbours come down to them)
            for (size_t i = it == 0 ? pulled : 0; i < move.size(); ++i) next[move[i]] = moved(move[i], 0.6f);
            for (size_t i = it == 0 ? pulled : 0; i < move.size(); ++i) P[move[i]] = next[move[i]];
        }
    };
    {
        std::vector<vec3> to;
        const size_t far = reachIn(P, quads, at, source, surface, h, mayReach, even);
        if (clock.on) std::fprintf(stderr, "  layered: %zu sculpt points still out of reach\n", far);
        clock.lap("reach");
    }
    // Untangle: a quad one of whose corners turns against the surface round it (a tight crease, a fold of the layout), or
    // that faces against both the sculpt under it and a quad next to it: its points go to the middle of their neighbours, on
    // the sculpt first, then (a pit narrower than a quad) free of it. The best round's points are kept.
    size_t folded = 0;
    std::vector<uint8_t> bent(quads.size(), 0), mark(nv, 0), queued(quads.size(), 0);
    auto corner = [&](const glm::uvec4& q, int k) { return glm::cross(P[q[(k + 1) % 4]] - P[q[k]], P[q[(k + 3) % 4]] - P[q[k]]); };
    auto refresh = [&](size_t f) { // bent: a corner over 20 degrees off the quad's own plane
        fn[f] = quadNormal(P, quads[f]);
        bent[f] = 0;
        for (int k = 0; k < 4; ++k) {
            const vec3 m = corner(quads[f], k);
            if (!(glm::dot(m, fn[f]) > 0.94f * glm::length(m) * glm::length(fn[f]))) bent[f] = 1;
        }
    };
    auto isFolded = [&](size_t f) {
        const glm::uvec4 q = quads[f];
        vec3 around(0.0f);
        for (int k = 0; k < 4; ++k) around += N[q[k]];
        for (int k = 0; k < 4; ++k) {
            const vec3 a = P[q[(k + 1) % 4]] - P[q[k]], c = P[q[(k + 3) % 4]] - P[q[k]];
            if (!(glm::dot(glm::cross(a, c), around) > 0.02f * glm::length(around) * glm::length(a) * glm::length(c))) return true;
        }
        // Two triangles only face apart (90 degrees) where a quad is bent or two quads are 50 degrees apart.
        bool sharp = bent[f] != 0;
        for (int k = 0; k < 4 && !sharp; ++k)
            for (uint32_t i = at.off[q[k]]; i < at.off[q[k] + 1] && !sharp; ++i) {
                const uint32_t g = at.at[i] / 4;
                sharp = bent[g] || glm::dot(fn[f], fn[g]) < 0.64f * glm::length(fn[f]) * glm::length(fn[g]);
            }
        if (!sharp) return false;
        for (int k = 0; k < 4; ++k) { // the triangles of either diagonal against the sculpt under them
            const vec3 mid = (P[q[k]] + P[q[(k + 1) % 4]] + P[q[(k + 3) % 4]]) / 3.0f;
            SurfaceHit hit;
            if (surface.closestPoint(mid, 4.0f * h, hit) && glm::dot(corner(q, k), surface.faceNormal(hit.prim)) < 0.0f) return true;
        }
        return false;
    };
    normals();
    poolFor(quads.size(), [&](size_t b, size_t e) {
        for (size_t f = b; f < e; ++f) refresh(f);
    }, 16384);
    if (!step(0.87f)) return false;
    std::vector<uint8_t> isBad(quads.size(), 0);
    poolFor(quads.size(), [&](size_t b, size_t e) {
        for (size_t f = b; f < e; ++f) isBad[f] = isFolded(f);
    }, 16384);
    std::vector<uint32_t> badQuads, move, look;
    for (uint32_t f = 0; f < quads.size(); ++f)
        if (isBad[f]) badQuads.push_back(f);
    folded = badQuads.size();
    // Only the quads round the points a round moves are looked at again.
    auto quadsRound = [&](const std::vector<uint32_t>& verts) {
        look.clear();
        for (uint32_t v : verts)
            for (uint32_t i = at.off[v]; i < at.off[v + 1]; ++i)
                if (const uint32_t f = at.at[i] / 4; !queued[f]) queued[f] = 1, look.push_back(f);
        for (uint32_t f : look) queued[f] = 0;
    };
    auto normalAt = [&](uint32_t v) {
        vec3 m(0.0f);
        for (uint32_t i = at.off[v]; i < at.off[v + 1]; ++i) m += fn[at.at[i] / 4];
        N[v] = safeNormalize(m);
    };
    int rounds = 0;
    size_t best = badQuads.size();
    const std::vector<uint32_t> atStart = badQuads;
    // tight: free points stay near the sculpt and go back onto it afterwards. Not tight: they may sink two quads, which
    // squares a corner off but always unfolds smoothly (what the tight way turns over takes its points from that run).
    // False: cancelled.
    auto untangle = [&](bool tight) -> bool {
    badQuads = atStart;
    rounds = 0;
    best = badQuads.size();
    std::vector<vec3> bestP;
    if (best) bestP = P;
    for (; rounds < 60 && !badQuads.empty(); ++rounds) {
        if (!step(0.88f + 0.1f * float(rounds) / 60.0f)) return false; // (Cancel: a round over many folds takes a while)
        move.clear();
        auto add = [&](uint32_t f) {
            for (int k = 0; k < 4; ++k)
                if (!mark[quads[f][k]]) mark[quads[f][k]] = 1, move.push_back(quads[f][k]);
        };
        for (uint32_t f : badQuads) add(f);
        for (int ring = rounds / 6; ring > 0; --ring) { // it doesn't settle: a wider ring every few rounds
            const size_t was = move.size();
            for (size_t i = 0; i < was; ++i)
                for (uint32_t c = at.off[move[i]]; c < at.off[move[i] + 1]; ++c) add(at.at[c] / 4);
        }
        for (uint32_t v : move) mark[v] = 0;
        // Crease lines closer together than a layout quad can't all be kept: where the fold stays, their points let go (an
        // opening's rim and the mirror plane never do).
        if (rounds >= 20)
            for (uint32_t v : move)
                if (kind[v] != Free && !rim[v]) kind[v] = Free;
        const bool free = rounds >= 12 && (rounds % 2 == 0 || rounds >= 30);
        const float reach = (!tight ? 2.0f : rounds < 30 ? 0.5f : rounds < 45 ? 1.0f : 2.0f) * h;
        for (int it = 0; it < 3; ++it) {
            for (uint32_t v : move) {
                next[v] = moved(v, 1.0f);
                if (!free || kind[v] == Pinned) continue;
                // Free, but never far: round after round it would sink into the model. (A rim of saw teeth as large as a
                // quad folds the quads in its notches, so a line's points may leave it too, by less.)
                vec3 q = kind[v] == Line ? 0.5f * (P[along[v].x] + P[along[v].y]) : middle(v);
                if (axis >= 0 && onPlane[v]) q[axis] = 0.0f;
                SurfaceHit hit;
                if (kind[v] == Line ? !lines.empty() && lines.closestPoint(q, h, hit) : surface.closestPoint(q, reach, hit)) next[v] = q;
            }
            for (uint32_t v : move) P[v] = next[v];
        }
        quadsRound(move);
        for (uint32_t f : look) refresh(f);
        std::vector<uint32_t> near = look, verts;
        for (uint32_t f : near)
            for (int k = 0; k < 4; ++k)
                if (!mark[quads[f][k]]) mark[quads[f][k]] = 1, verts.push_back(quads[f][k]);
        for (uint32_t v : verts) mark[v] = 0, normalAt(v);
        quadsRound(verts);
        std::sort(look.begin(), look.end());
        std::vector<uint32_t> left;
        for (uint32_t f : look)
            if (isFolded(f)) left.push_back(f);
        badQuads.swap(left);
        if (badQuads.size() < best) best = badQuads.size(), bestP = P;
    }
    if (best < badQuads.size()) P = bestP;
    // The free moves above leave points off the sculpt (up to two quads: a lid or a mouth corner squared off). Each goes
    // back onto it, on the side it faces, wherever no quad round it folds by that; only the ones a fold needs stay off.
    if (tight && folded) {
        normals();
        poolFor(quads.size(), [&](size_t b, size_t e) {
            for (size_t f = b; f < e; ++f) refresh(f);
        }, 16384);
        std::vector<vec3> home(nv);
        std::vector<uint8_t> away(nv, 0);
        poolFor(nv, [&](size_t b, size_t e) {
            for (size_t v = b; v < e; ++v) {
                if (kind[v] == Pinned) continue;
                home[v] = ontoSurface(surface, P[v], N[v], 4.0f * h);
                if (axis >= 0 && onPlane[v]) home[v][axis] = 0.0f;
                away[v] = glm::length(home[v] - P[v]) > 0.1f * h;
            }
        }, 4096);
        size_t pass = 0;
        auto put = [&](uint32_t v, const vec3& to) {
            P[v] = to;
            for (uint32_t i = at.off[v]; i < at.off[v + 1]; ++i) refresh(at.at[i] / 4);
        };
        auto tryMove = [&](uint32_t v, const vec3& to) { // kept only where no more quads round it fold than before
            size_t before = 0, after = 0;
            for (uint32_t i = at.off[v]; i < at.off[v + 1]; ++i) before += isFolded(at.at[i] / 4);
            const vec3 was = P[v];
            put(v, to);
            for (uint32_t i = at.off[v]; i < at.off[v + 1]; ++i) after += isFolded(at.at[i] / 4);
            if (after <= before) return true;
            put(v, was);
            return false;
        };
        auto goHome = [&] {
        pass = 0;
        // In passes: a point that cannot go all the way goes half, and the points round one still off even out on the
        // sculpt, which makes room for it in the next pass.
        for (bool moving = true; moving && pass < 12; ++pass) {
            moving = false;
            std::vector<uint32_t> stuck;
            for (uint32_t v = 0; v < nv; ++v) {
                if (!away[v]) continue;
                if (tryMove(v, home[v])) away[v] = 0, moving = true;
                else {
                    moving |= tryMove(v, glm::mix(P[v], home[v], 0.5f));
                    stuck.push_back(v);
                }
            }
            for (uint32_t v : stuck)
                for (uint32_t i = at.off[v]; i < at.off[v + 1]; ++i)
                    for (int k = 0; k < 4; ++k) {
                        const uint32_t u = quads[at.at[i] / 4][k];
                        if (u == v || kind[u] != Free || away[u]) continue;
                        vec3 to = ontoSurface(surface, glm::mix(P[u], middle(u), 0.5f), N[u], 2.0f * h);
                        if (axis >= 0 && onPlane[u]) to[axis] = 0.0f;
                        tryMove(u, to);
                    }
        }
        };
        size_t first = 0, stay = 0;
        for (uint32_t v = 0; v < nv; ++v) first += away[v];
        goHome();
        for (uint32_t v = 0; v < nv; ++v) stay += away[v];
        if (clock.on) std::fprintf(stderr, "  layered: %zu freed points back on the sculpt, %zu stay off (%zu passes)\n", first - stay, stay, pass);
        // The untangle can pull a narrow corner's points out of it again: the reach once more, taken only where nothing folds.
        {
            const std::vector<vec3> settled = P;
            reachIn(P, quads, at, source, surface, h, mayReach, even);
            home = P;
            P = settled;
            normals();
            poolFor(quads.size(), [&](size_t b, size_t e) {
                for (size_t f = b; f < e; ++f) refresh(f);
            }, 16384);
            size_t wanted = 0, left = 0;
            for (uint32_t v = 0; v < nv; ++v) wanted += away[v] = mayReach(v) && glm::length(home[v] - P[v]) > 0.1f * h;
            goHome();
            for (uint32_t v = 0; v < nv; ++v) left += away[v];
            if (clock.on) std::fprintf(stderr, "  layered: reach again: %zu points moved, %zu not allowed\n", wanted - left, left);
        }
    }
    return true;
    };
    // Turned over: a corner facing against both the sculpt under it and a quad beside it.
    auto turnedQuads = [&] {
        normals();
        poolFor(quads.size(), [&](size_t b, size_t e) {
            for (size_t f = b; f < e; ++f) refresh(f);
        }, 16384);
        std::vector<uint8_t> turned(quads.size(), 0);
        poolFor(quads.size(), [&](size_t b, size_t e) {
            for (size_t f = b; f < e; ++f) {
                const glm::uvec4 q = quads[f];
                for (int k = 0; k < 4 && !turned[f]; ++k) {
                    const vec3 m = corner(q, k);
                    SurfaceHit hit;
                    if (!surface.closestPoint((P[q[k]] + P[q[(k + 1) % 4]] + P[q[(k + 3) % 4]]) / 3.0f, 4.0f * h, hit) || glm::dot(m, surface.faceNormal(hit.prim)) >= 0.0f)
                        continue;
                    for (int j = 0; j < 4 && !turned[f]; ++j)
                        for (uint32_t i = at.off[q[j]]; i < at.off[q[j] + 1] && !turned[f]; ++i) turned[f] = glm::dot(m, fn[at.at[i] / 4]) < 0.0f;
                }
            }
        }, 4096);
        std::vector<uint32_t> out;
        for (uint32_t f = 0; f < quads.size(); ++f)
            if (turned[f]) out.push_back(f);
        return out;
    };
    if (folded) {
        const std::vector<vec3> start = P;
        const auto startKind = kind;
        if (!untangle(false)) return false;
        const std::vector<vec3> loose = P;
        const size_t looseTurned = turnedQuads().size();
        P = start, kind = startKind;
        normals();
        if (!untangle(true)) return false;
        // Where the tight way turned quads over, their points and a few rings round them come from the loose run.
        std::vector<uint32_t> bad = turnedQuads();
        const size_t before = bad.size();
        std::vector<uint8_t> taken(nv, 0);
        for (int pass = 0; pass < 6 && bad.size() > looseTurned; ++pass) {
            std::vector<uint32_t> verts;
            std::vector<uint8_t> seen(nv, 0);
            for (uint32_t f : bad)
                for (int k = 0; k < 4; ++k)
                    if (!seen[quads[f][k]]) seen[quads[f][k]] = 1, verts.push_back(quads[f][k]);
            for (int ring = 1 << std::max(0, pass - 1); ring > 0; --ring)
                for (size_t i = 0, was = verts.size(); i < was; ++i)
                    for (uint32_t c = at.off[verts[i]]; c < at.off[verts[i] + 1]; ++c)
                        for (int k = 0; k < 4; ++k)
                            if (const uint32_t u = quads[at.at[c] / 4][k]; !seen[u]) seen[u] = 1, verts.push_back(u);
            for (uint32_t v : verts) P[v] = loose[v], taken[v] = 1;
            bad = turnedQuads();
        }
        if (bad.size() > looseTurned) P = loose;
        if (clock.on)
            std::fprintf(stderr, "  layered: gate: turned %zu tight, %zu loose, %zu left; %zu points from the loose run%s\n", before, looseTurned,
                         std::min(bad.size(), looseTurned), size_t(std::count(taken.begin(), taken.end(), 1)), bad.size() > looseTurned ? " (all of it)" : "");
        normals();
    }
    if (clock.on) std::fprintf(stderr, "  layered: %zu folded quads, %zu left after %d rounds\n", folded, best, rounds);
    if (clock.on && best) {
        size_t on[3] = {0, 0, 0};
        for (uint32_t f = 0; f < quads.size(); ++f) {
            refresh(f);
            if (!isFolded(f)) continue;
            uint8_t k = 0;
            for (int c = 0; c < 4; ++c) k = std::max(k, kind[quads[f][c]]);
            if (++on[k] <= 3) std::fprintf(stderr, "    folded, kind %d, at %.4f %.4f %.4f\n", int(k), double(P[quads[f].x].x), double(P[quads[f].x].y), double(P[quads[f].x].z));
        }
        std::fprintf(stderr, "  layered: folded quads left: %zu free, %zu on a line, %zu on a line's end\n", on[0], on[1], on[2]);
    }
    clock.lap("untangle");
    out.flippedTriangles = best;
    out.seam.assign(nv, 0);
    if (axis >= 0) out.seam = onPlane;
    out.mesh.feature.assign(nv, 0);
    for (size_t v = 0; v < nv; ++v) out.mesh.feature[v] = kind[v];
    out.mesh.tris.clear();
    return step(1.0f);
}

} // namespace

PieceCheck checkPiece(const QuadMesh& m, const WorkMesh& piece, const TriangleBVH& surface, float h, const std::function<bool(float)>& step) {
    PieceCheck c;
    float reached = 0.0f;
    const auto go = [&](float f) { return reached = f, !step || step(f); };
    const auto part = [&](float from, float to) { return [&go, from, to](float f) { return go(from + (to - from) * f); }; };
    std::vector<glm::uvec3> T;
    T.reserve(2 * m.quads.size() + m.tris.size());
    for (const glm::uvec4& q : m.quads) T.push_back({q.x, q.y, q.z}), T.push_back({q.x, q.z, q.w});
    T.insert(T.end(), m.tris.begin(), m.tris.end());
    const size_t nt = T.size(), nv = m.P.size();
    if (nt == 0) return c;
    std::vector<vec3> n(nt, vec3(0.0f));
    std::vector<uint8_t> against(nt, 0);
    if (!parallelForPolled(nt, [&](size_t b, size_t e) {
        for (size_t t = b; t < e; ++t) {
            const vec3 a = m.P[T[t].x], u = m.P[T[t].y] - a, v = m.P[T[t].z] - a, w = v - u, x = glm::cross(u, v);
            const float l = glm::length(x);
            if (!(l > 1e-4f * std::max({glm::dot(u, u), glm::dot(v, v), glm::dot(w, w)}))) continue; // (n stays 0: no area)
            n[t] = x / l;
            SurfaceHit hit;
            if (surface.closestPoint(a + (u + v) / 3.0f, 1e30f, hit)) against[t] = glm::dot(n[t], surface.faceNormal(hit.prim)) < 0.0f;
        }
    }, part(0.0f, 0.3f))) return c;
    struct Half {
        uint64_t key;
        uint32_t tri;
        uint8_t forward;
    };
    // By key: put in place by the lower vertex, then each vertex's own few sorted, in parallel (one sort of a 10M piece's 30M edges
    // is seconds on one thread). False: stopped.
    auto halves = [](const std::vector<glm::uvec3>& tris, size_t vertices, std::vector<Half>& he, auto&& polled) {
        std::vector<uint32_t> start(vertices + 1, 0);
        for (const glm::uvec3& t : tris)
            for (int k = 0; k < 3; ++k) ++start[std::min(t[k], t[(k + 1) % 3]) + 1];
        for (size_t v = 0; v < vertices; ++v) start[v + 1] += start[v];
        if (!polled(0.0f)) return false;
        he.resize(3 * tris.size());
        std::vector<uint32_t> fill(start.begin(), start.end() - 1);
        for (uint32_t t = 0; t < tris.size(); ++t)
            for (int k = 0; k < 3; ++k) {
                const uint32_t a = tris[t][k], b = tris[t][(k + 1) % 3];
                he[fill[std::min(a, b)]++] = {a < b ? (uint64_t(a) << 32) | b : (uint64_t(b) << 32) | a, t, uint8_t(a < b)};
            }
        if (!polled(0.5f)) return false;
        return parallelForPolled(vertices, [&](size_t b, size_t e) {
            for (size_t v = b; v < e; ++v)
                std::sort(he.begin() + start[v], he.begin() + start[v + 1], [](const Half& x, const Half& y) { return x.key != y.key ? x.key < y.key : x.tri < y.tri; });
        }, [&](float f) { return polled(0.5f + 0.5f * f); }, 1000000);
    };
    // The piece's own open edges: a result's open edge belongs next to one.
    std::vector<vec3> oa, ob;
    {
        std::vector<Half> he;
        if (!halves(piece.T, piece.P.size(), he, part(0.3f, 0.45f))) return c;
        for (size_t i = 0; i < he.size();) {
            size_t j = i;
            while (j < he.size() && he[j].key == he[i].key) ++j;
            if (j - i == 1) oa.push_back(piece.P[uint32_t(he[i].key >> 32)]), ob.push_back(piece.P[uint32_t(he[i].key & 0xffffffffu)]);
            i = j;
        }
    }
    SegmentBVH own;
    if (!oa.empty()) own.build(std::move(oa), std::move(ob));
    std::vector<Half> he;
    if (!halves(T, nv, he, part(0.45f, 0.55f))) return c;
    std::vector<uint8_t> flip(nt, 0);
    std::vector<uint32_t> openAt(nv, 0), corners(nv, 0);
    for (size_t i = 0; i < he.size();) {
        size_t j = i, fw = 0;
        while (j < he.size() && he[j].key == he[i].key) fw += he[j++].forward;
        const uint32_t a = uint32_t(he[i].key >> 32), b = uint32_t(he[i].key & 0xffffffffu);
        if (j - i == 1) {
            ++openAt[a], ++openAt[b];
            SurfaceHit hit;
            if (own.empty() || !own.closestPoint(0.5f * (m.P[a] + m.P[b]), 2.0f * h, hit)) ++c.strayOpen;
        } else if (j - i > 2 || fw != 1) ++c.nonManifold;
        else if (glm::dot(n[he[i].tri], n[he[i + 1].tri]) < 0.0f) flip[he[i].tri] = flip[he[i + 1].tri] = 1;
        i = j;
    }
    for (size_t t = 0; t < nt; ++t) c.zeroArea += glm::dot(n[t], n[t]) == 0.0f, c.turned += against[t] && flip[t];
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
    if (!go(0.6f)) return c;
    if (!parallelForPolled(nv, [&](size_t b, size_t e) {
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
    }, part(0.6f, 0.65f))) return c;
    c.nonManifold += fans.load();
    // The sculpt's points against the result (up to ~400k of them, evenly through the piece).
    TriangleBVH result;
    if (!result.build(m.P, std::move(T), [&] { return go(reached); })) return c;
    const size_t stride = std::max<size_t>(1, piece.P.size() / 400000), count = piece.P.size() / stride;
    std::vector<float> d(count, 0.0f);
    if (!parallelForPolled(count, [&](size_t b, size_t e) {
        for (size_t i = b; i < e; ++i) {
            SurfaceHit hit;
            const vec3 p = piece.P[i * stride];
            d[i] = result.closestPoint(p, 1e30f, hit) ? glm::distance(p, hit.position) : 1e30f;
        }
    }, part(0.75f, 1.0f), 100000)) return c;
    if (count) {
        const size_t k = count - 1 - count / 1000;
        std::nth_element(d.begin(), d.begin() + std::ptrdiff_t(k), d.end());
        c.most = d[k] / h;
        c.farthest = *std::max_element(d.begin() + std::ptrdiff_t(k), d.end()) / h;
    }
    return c;
}

bool layeredTaken(double wantQuads, const QRemeshOptions& opt) {
    return opt.method == QRemeshMethod::V2 && (opt.layoutQuads > 0 || (opt.layoutQuads == 0 && wantQuads > double(kQRemeshLayeredFrom)));
}

int layeredSide(double wantQuads, const QRemeshOptions& opt) {
    const double layoutQuads = double(opt.layoutQuads > 0 ? opt.layoutQuads : kQRemeshLayoutQuads);
    return wantQuads <= 1.5 * layoutQuads ? 1 : std::max(2, int(std::ceil(std::sqrt(wantQuads / layoutQuads))));
}

bool remeshPieceLayered(const WorkMesh& piece, int axis, double wantQuads, const QRemeshOptions& opt, float diag,
                        const std::vector<QRemeshGuide>& guides, const std::function<bool(float)>& report, FieldPieceResult& out,
                        bool& cancelled, PieceCheck* check) {
    static const bool timing = std::getenv("SF_QREMESH_TIMING") != nullptr;
    const int first = layeredSide(wantQuads, opt);
    if (first == 1) return remeshPieceV2(piece, axis, wantQuads, opt, diag, guides, report, out, cancelled);
    // A closed guide, or one whose two ends lie on the symmetry plane (half of a loop): remeshPieceV2 refuses it at any size, so no
    // layout has it; the caller's next method holds it.
    for (const QRemeshGuide& g : guides) {
        const auto onPlane = [&](const vec3& p) { return std::abs(p[axis]) < 1e-5f * diag; };
        if (g.closed || (axis >= 0 && g.points.size() >= 2 && onPlane(g.points.front()) && onPlane(g.points.back()))) {
            out.why = "closed guide loop";
            return false;
        }
    }
    double area = 0.0;
    for (const glm::uvec3& t : piece.T) area += 0.5 * double(glm::length(glm::cross(piece.P[t.y] - piece.P[t.x], piece.P[t.z] - piece.P[t.x])));
    if (!(area > 0.0)) return false;
    float at = 0.0f;
    auto step = [&](float f) {
        at = f;
        if (!cancelled && report && !report(f)) cancelled = true;
        return !cancelled;
    };
    StageClock clock("layered");
    TriangleBVH surface;
    if (!surface.build(piece.P, piece.T, [&] { return step(at); })) return false;
    const float h = float(std::sqrt(area / wantQuads));
    const int smooth = std::getenv("SF_QR_RELAX") ? std::atoi(std::getenv("SF_QR_RELAX")) : 0;
    Layout base;
    SegmentBVH lines, openLines;
    int n = first, attempts = 0;
    size_t singularities = 0;
    // A layout can tear where the map stretches (thin parts: an ear), which another size often cures and less Size
    // Variation nearly always does (the map has less to stretch).
    // The layout is most of the time (a grid map of ten thousand poles' worth, whatever the Target), and most of that is its map,
    // which remeshPieceV2 gives 0.55 to 0.7 of its bar: spread by the time measured (2M and 10M sculpts). A try that starts
    // over (another size here, another density inside remeshPieceV2) goes on from where the bar is, over half of what is left.
    constexpr float kLayout = 0.85f;
    float from = 0.0f, upTo = 0.9f * kLayout, before = 0.0f;
    auto layoutStep = [&](float f) {
        static constexpr std::pair<float, float> kTime[] = {{0.0f, 0.0f}, {0.08f, 0.03f}, {0.25f, 0.18f}, {0.35f, 0.24f}, {0.45f, 0.29f}, {0.55f, 0.31f}, {0.7f, 0.95f}, {1.0f, 1.0f}};
        if (f < before - 0.05f) from = std::max(from, at), upTo = from + 0.5f * (kLayout - from);
        before = f;
        float share = 1.0f;
        for (size_t i = 1; i < std::size(kTime); ++i)
            if (f <= kTime[i].first) {
                share = glm::mix(kTime[i - 1].second, kTime[i].second, (f - kTime[i - 1].first) / (kTime[i].first - kTime[i - 1].first));
                break;
            }
        return step(std::max(at, from + (upTo - from) * std::max(share, 0.0f)));
    };
    const std::pair<int, float> tries[] = {{0, 1.0f}, {1, 1.0f}, {0, 0.5f}, {0, 0.0f}, {1, 0.0f}};
    for (const auto& [more, variation] : tries) {
        if (variation < 1.0f && opt.adaptive <= 0.01f) break;
        n = first + more;
        QRemeshOptions o = opt;
        o.adaptive *= variation;
        FieldPieceResult r;
        const bool ok = remeshPieceV2(piece, axis, wantQuads / double(n) / double(n), o, diag, guides,
                                      layoutStep, r, cancelled, &surface);
        if (cancelled) return false;
        attempts += r.attempts;
        lines = SegmentBVH();
        if (!r.lineA.empty()) lines.build(std::move(r.lineA), std::move(r.lineB));
        openLines = SegmentBVH();
        if (!r.openA.empty()) openLines.build(std::move(r.openA), std::move(r.openB));
        const char* why = r.why.c_str();
        if (ok) {
            const size_t closed = closeLayoutHoles(r.mesh, openLines, surface, 0.5f * h * float(n));
            if (timing && closed) std::fprintf(stderr, "  layered: %zu holes in the layout closed\n", closed);
        }
        const bool holds = ok && (r.mesh.tris.empty() || n % 2 == 0) && layoutHolds(r, openLines, 0.5f * h * float(n), why) &&
                           layoutCovers(r.mesh, piece, surface, h * float(n), why);
        if (timing) std::fprintf(stderr, "  layered: %d x %d on %zu quads, %zu triangles%s%s\n", n, n, r.mesh.quads.size(), r.mesh.tris.size(), holds ? "" : ": ", holds ? "" : why);
        if (!holds) continue;
        singularities = r.singularities;
        if (r.mesh.tris.empty()) {
            base.P = std::move(r.mesh.P), base.quads = std::move(r.mesh.quads), base.feature = std::move(r.mesh.feature);
            base.feature.resize(base.P.size(), 0);
        } else {
            base = splitFaces(r.mesh.P, r.mesh.quads, r.mesh.tris, r.mesh.feature, {});
            n /= 2;
        }
        break;
    }
    if (base.quads.empty() && !guides.empty()) {
        out.why = "no layout holds the guides"; // (paired triangles know nothing of them)
        return false;
    }
    if (base.quads.empty()) {
        n = std::max(1, first / 2);
        base = pairedLayout(piece, surface, lines, opt, area, wantQuads / double(n) / double(n), [&] { return !step(at); });
        if (cancelled || base.quads.empty()) return false;
        if (timing) std::fprintf(stderr, "  layered: paired triangles, %zu quads, %d x %d\n", base.quads.size(), n, n);
    }
    clock.lap("layout");
    if (timing) std::fprintf(stderr, "  layered: layout's corners %.2f degrees off square\n", angleDeviation(base.P, base.quads));
    out = FieldPieceResult{};
    out.attempts = attempts;
    out.singularities = singularities;
    const float kRefined = check ? 0.93f : 1.0f;
    if (!refineLayout(base, n, axis, piece.P, surface, lines, h, smooth > 0 ? smooth : 2 * n + 4, [&](float f) { return step(kLayout + (kRefined - kLayout) * f); }, out)) return false;
    if (check) {
        *check = checkPiece(out.mesh, piece, surface, h, [&](float f) { return step(kRefined + (1.0f - kRefined) * f); });
        if (cancelled) return false;
        clock.lap("check");
    }
    return true;
}

} // namespace sf::qr
