// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Polygon mode's Dissolve op; see core/PolyDissolve.h.
#include "core/PolyDissolve.h"

#include "core/PolyRebuild.h"
#include "core/Uv.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <numeric>
#include <unordered_map>
#include <unordered_set>

namespace sf {

namespace {

constexpr float kPi = 3.14159265f;

uint64_t key(uint32_t a, uint32_t b) { return uint64_t(a) << 32 | b; }
uint64_t undirected(uint32_t a, uint32_t b) { return a < b ? key(a, b) : key(b, a); }

// A polygon as the user sees it: three or four corners from the triangles (a quad is two), or more after a merge. Per corner:
// its UV and flags (the seam on the edge to the next corner, the pin of the corner); per edge (corner to next): its crease.
struct Poly {
    std::vector<uint32_t> v;
    std::vector<glm::vec2> uv;
    std::vector<uint8_t> flag;
    std::vector<float> crease;
    uint32_t group = 0;
    uint8_t hidden = 0;
    uint32_t t0 = 0, t1 = Mesh::kNoQuad; // the triangles it was read from
    bool merged = false;
    uint32_t hintA = ~0u, hintB = ~0u; // two triangles merged into a quad: the edge they shared, the diagonal that keeps the surface
    size_t size() const { return v.size(); }
};

Poly readPoly(const Mesh& m, uint32_t t) {
    Poly p;
    p.t0 = t;
    p.group = m.facegroupAt(t);
    p.hidden = m.triangleHidden(t) ? 1 : 0;
    const uint32_t u = m.quadPartnerAt(t);
    const int e = u == Mesh::kNoQuad ? -1 : m.quadDiagonal(t, u);
    // Where each corner's UV and each edge's flags live: (triangle, corner of it).
    std::array<std::pair<uint32_t, int>, 4> uvSrc{}, edgeSrc{};
    const glm::uvec3& a = m.triangles[t];
    if (e < 0) {
        p.v = {a.x, a.y, a.z};
        for (int i = 0; i < 3; ++i) uvSrc[size_t(i)] = edgeSrc[size_t(i)] = {t, i};
    } else {
        const glm::uvec3& b = m.triangles[u];
        int k = 0;
        while (k < 3 && !(b[k] == a[(e + 1) % 3] && b[(k + 1) % 3] == a[e])) ++k;
        p.t1 = u;
        p.v = {a[(e + 1) % 3], a[(e + 2) % 3], a[e], b[(k + 2) % 3]};
        uvSrc = {{{t, (e + 1) % 3}, {t, (e + 2) % 3}, {t, e}, {u, (k + 2) % 3}}};
        edgeSrc = {{{t, (e + 1) % 3}, {t, (e + 2) % 3}, {u, (k + 1) % 3}, {u, (k + 2) % 3}}};
        p.t1 = u;
    }
    const size_t n = p.v.size();
    for (size_t i = 0; i < n; ++i) {
        if (m.hasUvs()) p.uv.push_back(m.uvs[uvSrc[i].first * 3 + uint32_t(uvSrc[i].second)]);
        if (m.hasUvFlags())
            p.flag.push_back(uint8_t((m.uvFlags[edgeSrc[i].first * 3 + uint32_t(edgeSrc[i].second)] & kUvSeam) |
                                     (m.uvFlags[uvSrc[i].first * 3 + uint32_t(uvSrc[i].second)] & kUvPin)));
        if (m.hasCreases()) p.crease.push_back(m.creases[edgeSrc[i].first * 3 + uint32_t(edgeSrc[i].second)]);
    }
    return p;
}

// The new triangle lists, with the attributes the mesh has.
struct Out {
    bool uv = false, flags = false, creases = false, groups = false, hidden = false;
    std::vector<glm::uvec3> tri;
    std::vector<glm::vec2> uvs;
    std::vector<uint8_t> uvFlags;
    std::vector<float> creaseV;
    std::vector<uint32_t> group, partner;
    std::vector<uint8_t> hide;
    bool anyQuad = false;

    uint32_t add(const glm::uvec3& t, const glm::vec2* u, const uint8_t* f, const float* c, uint32_t g, uint8_t h) {
        const uint32_t id = uint32_t(tri.size());
        tri.push_back(t);
        partner.push_back(Mesh::kNoQuad);
        if (uv)
            for (int k = 0; k < 3; ++k) uvs.push_back(u[k]);
        if (flags)
            for (int k = 0; k < 3; ++k) uvFlags.push_back(f[k]);
        if (creases)
            for (int k = 0; k < 3; ++k) creaseV.push_back(c[k]);
        if (groups) group.push_back(g);
        if (hidden) hide.push_back(h);
        return id;
    }
    void pair(uint32_t a, uint32_t b) {
        partner[a] = b;
        partner[b] = a;
        anyQuad = true;
    }
};

// An untouched polygon: its triangles as they were.
void copyPoly(const Mesh& m, const Poly& p, Out& o) {
    uint32_t id[2] = {Mesh::kNoQuad, Mesh::kNoQuad};
    const uint32_t src[2] = {p.t0, p.t1};
    for (int k = 0; k < (p.t1 == Mesh::kNoQuad ? 1 : 2); ++k) {
        const uint32_t t = src[k];
        glm::vec2 u[3];
        uint8_t f[3];
        float c[3];
        for (int i = 0; i < 3; ++i) {
            if (o.uv) u[i] = m.uvs[t * 3 + uint32_t(i)];
            if (o.flags) f[i] = m.uvFlags[t * 3 + uint32_t(i)];
            if (o.creases) c[i] = m.creases[t * 3 + uint32_t(i)];
        }
        id[k] = o.add(m.triangles[t], u, f, c, m.facegroupAt(t), m.triangleHidden(t) ? 1 : 0);
    }
    if (id[1] != Mesh::kNoQuad) o.pair(id[0], id[1]);
}

glm::dvec3 newell(const std::vector<glm::vec3>& pos, const std::vector<uint32_t>& v) {
    glm::dvec3 n(0.0);
    for (size_t i = 0; i < v.size(); ++i) {
        const glm::dvec3 a(pos[v[i]]), b(pos[v[(i + 1) % v.size()]]);
        n += glm::cross(a, b);
    }
    return n;
}

// Cuts a polygon of more than four corners into quads (and one triangle when the count is odd): a quad from four
// consecutive corners of what is left, the squarest one that is convex and holds no other corner, until four or three
// remain; a triangle (an ear) when no quad fits. Faces name corner indices of the polygon; the fourth is -1 for a triangle.
using Face = std::array<int, 4>;

std::vector<Face> splitPolygon(const std::vector<glm::vec3>& pos, const std::vector<uint32_t>& v) {
    const int n = int(v.size());
    std::vector<Face> faces;
    if (n <= 4) {
        faces.push_back({0, 1, 2, n == 4 ? 3 : -1});
        return faces;
    }
    const glm::dvec3 N = newell(pos, v);
    const double nl = glm::length(N);
    std::vector<glm::dvec2> P(static_cast<size_t>(n), glm::dvec2(0.0));
    if (nl > 1e-30) {
        const glm::dvec3 z = N / nl;
        const glm::dvec3 x = glm::normalize(glm::cross(z, std::abs(z.z) < 0.9 ? glm::dvec3(0, 0, 1) : glm::dvec3(1, 0, 0)));
        const glm::dvec3 y = glm::cross(z, x);
        for (int i = 0; i < n; ++i) P[size_t(i)] = {glm::dot(glm::dvec3(pos[v[size_t(i)]]), x), glm::dot(glm::dvec3(pos[v[size_t(i)]]), y)};
    }
    double extent = 1e-12;
    for (const glm::dvec2& p : P) extent = std::max({extent, std::abs(p.x), std::abs(p.y)});
    const double eps = 1e-9 * extent * extent;
    auto cross2 = [](glm::dvec2 a, glm::dvec2 b) { return a.x * b.y - a.y * b.x; };
    auto turn = [&](int a, int b, int c) { return cross2(P[size_t(b)] - P[size_t(a)], P[size_t(c)] - P[size_t(b)]); };
    auto inside = [&](const int* q, int count, int p) { // on or inside the convex q
        for (int i = 0; i < count; ++i)
            if (cross2(P[size_t(q[(i + 1) % count])] - P[size_t(q[i])], P[size_t(p)] - P[size_t(q[i])]) < -eps) return false;
        return true;
    };
    auto angleAt = [&](int a, int b, int c) { // the corner at b
        const glm::dvec2 u = P[size_t(a)] - P[size_t(b)], w = P[size_t(c)] - P[size_t(b)];
        return std::atan2(std::abs(cross2(u, w)), glm::dot(u, w));
    };
    std::vector<int> rem(static_cast<size_t>(n));
    std::iota(rem.begin(), rem.end(), 0);
    while (rem.size() > 4 && nl > 1e-30) {
        const int m = int(rem.size());
        int best = -1;
        double bestCost = 1e300;
        for (int i = 0; i < m; ++i) {
            const int q[4] = {rem[size_t(i)], rem[size_t((i + 1) % m)], rem[size_t((i + 2) % m)], rem[size_t((i + 3) % m)]};
            if (turn(q[0], q[1], q[2]) < -eps || turn(q[1], q[2], q[3]) < -eps || turn(q[2], q[3], q[0]) < -eps ||
                turn(q[3], q[0], q[1]) < -eps)
                continue;
            bool clear = true;
            for (int j = 0; j < m && clear; ++j) {
                const int c = rem[size_t(j)];
                if (c == q[0] || c == q[1] || c == q[2] || c == q[3]) continue;
                clear = !inside(q, 4, c);
            }
            if (!clear) continue;
            double dev = 0.0;
            for (int k = 0; k < 4; ++k) dev += std::abs(angleAt(q[(k + 3) % 4], q[k], q[(k + 1) % 4]) - 0.5 * double(kPi));
            const double side = (glm::length(P[size_t(q[1])] - P[size_t(q[0])]) + glm::length(P[size_t(q[2])] - P[size_t(q[1])]) +
                                 glm::length(P[size_t(q[3])] - P[size_t(q[2])])) / 3.0;
            const double chord = glm::length(P[size_t(q[3])] - P[size_t(q[0])]);
            const double cost = dev + (side > 0.0 ? chord / side : 0.0);
            if (cost < bestCost) bestCost = cost, best = i;
        }
        if (best >= 0) {
            const int i = best;
            faces.push_back({rem[size_t(i)], rem[size_t((i + 1) % m)], rem[size_t((i + 2) % m)], rem[size_t((i + 3) % m)]});
            // The two middle corners go (the later index first, so the earlier one stays valid).
            std::vector<int> drop = {(i + 1) % m, (i + 2) % m};
            std::sort(drop.rbegin(), drop.rend());
            for (int d : drop) rem.erase(rem.begin() + d);
            continue;
        }
        double bestEar = -1.0;
        int ear = -1;
        for (int i = 0; i < m; ++i) {
            const int q[3] = {rem[size_t(i)], rem[size_t((i + 1) % m)], rem[size_t((i + 2) % m)]};
            if (turn(q[0], q[1], q[2]) <= eps) continue;
            bool clear = true;
            for (int j = 0; j < m && clear; ++j) {
                const int c = rem[size_t(j)];
                if (c == q[0] || c == q[1] || c == q[2]) continue;
                clear = !inside(q, 3, c);
            }
            if (!clear) continue;
            const double score = std::min({angleAt(q[2], q[0], q[1]), angleAt(q[0], q[1], q[2]), angleAt(q[1], q[2], q[0])});
            if (score > bestEar) bestEar = score, ear = i;
        }
        if (ear < 0) break;
        faces.push_back({rem[size_t(ear)], rem[size_t((ear + 1) % m)], rem[size_t((ear + 2) % m)], -1});
        rem.erase(rem.begin() + (ear + 1) % m);
    }
    if (rem.size() > 4) { // nothing fits (a degenerate polygon): a fan from the first corner
        for (size_t k = 1; k + 1 < rem.size(); ++k) faces.push_back({rem[0], rem[k], rem[k + 1], -1});
    } else if (rem.size() == 4) {
        faces.push_back({rem[0], rem[1], rem[2], rem[3]});
    } else if (rem.size() == 3) {
        faces.push_back({rem[0], rem[1], rem[2], -1});
    }
    return faces;
}

// Writes polygon `p` as triangles (quads as a pair), cutting a polygon of more than four corners first. Returns the
// triangles' ids in `ids` and how many faces a polygon of more than four corners became.
void emitPoly(const Mesh& m, const Poly& p, Out& o, std::vector<uint32_t>& ids, size_t& cutFaces, size_t& cutTriangles) {
    const int n = int(p.size());
    const glm::dvec3 N = newell(m.positions, p.v);
    auto edgeFlag = [&](int a, int b) -> uint8_t { return o.flags && b == (a + 1) % n ? uint8_t(p.flag[size_t(a)] & kUvSeam) : uint8_t(0); };
    auto edgeCrease = [&](int a, int b) -> float { return o.creases && b == (a + 1) % n ? p.crease[size_t(a)] : 0.0f; };
    // One triangle of corners (a, b, c) of the polygon.
    auto tri = [&](int a, int b, int c) {
        const int q[3] = {a, b, c};
        glm::vec2 u[3] = {};
        uint8_t f[3] = {};
        float cr[3] = {};
        for (int k = 0; k < 3; ++k) {
            const int x = q[k], y = q[(k + 1) % 3];
            if (o.uv) u[k] = p.uv[size_t(x)];
            if (o.flags) f[k] = uint8_t((p.flag[size_t(x)] & kUvPin) | edgeFlag(x, y));
            if (o.creases) cr[k] = edgeCrease(x, y);
        }
        const uint32_t id = o.add({p.v[size_t(a)], p.v[size_t(b)], p.v[size_t(c)]}, u, f, cr, p.group, p.hidden);
        ids.push_back(id);
        return id;
    };
    auto area = [&](int a, int b, int c) { // twice the area along the polygon's normal
        const glm::dvec3 pa(m.positions[p.v[size_t(a)]]), pb(m.positions[p.v[size_t(b)]]), pc(m.positions[p.v[size_t(c)]]);
        return glm::dot(glm::cross(pb - pa, pc - pa), N);
    };
    const std::vector<Face> faces = splitPolygon(m.positions, p.v);
    if (n > 4) {
        cutFaces += faces.size();
        for (const Face& f : faces) cutTriangles += f[3] < 0;
    }
    for (const Face& f : faces) {
        if (f[3] < 0) {
            tri(f[0], f[1], f[2]);
            continue;
        }
        // A quad: the diagonal that keeps both triangles facing the way the polygon does, the shorter of the two.
        const double d02 = glm::length(m.positions[p.v[size_t(f[0])]] - m.positions[p.v[size_t(f[2])]]);
        const double d13 = glm::length(m.positions[p.v[size_t(f[1])]] - m.positions[p.v[size_t(f[3])]]);
        const bool okA = area(f[0], f[1], f[2]) > 0.0 && area(f[0], f[2], f[3]) > 0.0;
        const bool okB = area(f[1], f[2], f[3]) > 0.0 && area(f[1], f[3], f[0]) > 0.0;
        bool useA = okA != okB ? okA : d02 <= d13;
        if (n == 4 && p.hintA != ~0u) { // two triangles made one quad: the edge between them stays the diagonal
            const auto at = [&](uint32_t vert) { return int(std::find(p.v.begin(), p.v.end(), vert) - p.v.begin()); };
            const int ha = at(p.hintA), hb = at(p.hintB);
            const auto isDiag = [&](int x, int y) { return (ha == x && hb == y) || (ha == y && hb == x); };
            if (isDiag(f[0], f[2]) && okA) useA = true;
            else if (isDiag(f[1], f[3]) && okB) useA = false;
        }
        uint32_t t0, t1;
        if (useA) t0 = tri(f[0], f[1], f[2]), t1 = tri(f[0], f[2], f[3]);
        else t0 = tri(f[1], f[2], f[3]), t1 = tri(f[1], f[3], f[0]);
        o.pair(t0, t1);
    }
}

struct Finder {
    std::vector<uint32_t> parent;
    explicit Finder(size_t n) : parent(n) { std::iota(parent.begin(), parent.end(), 0u); }
    uint32_t find(uint32_t x) {
        while (parent[x] != x) x = parent[x] = parent[parent[x]];
        return x;
    }
    void unite(uint32_t a, uint32_t b) { // the lower index stays the root
        a = find(a), b = find(b);
        if (a != b) parent[std::max(a, b)] = std::min(a, b);
    }
};

// The edge of `topo` between a and b, or kNoEdge.
uint32_t edgeBetween(const EdgeTopology& topo, uint32_t a, uint32_t b) {
    for (uint32_t i = topo.vertexOffsets[a]; i < topo.vertexOffsets[a + 1]; ++i) {
        const glm::uvec2 ends = topo.ends[topo.vertexEdges[i]];
        if (ends.x == b || ends.y == b) return topo.vertexEdges[i];
    }
    return kNoEdge;
}

std::string count(size_t n, const char* what) { return std::to_string(n) + " " + what + (n == 1 ? "" : "s"); }

// The merged polygon of `members` (readPoly of each), or false when its outline is not one simple loop (it would have a hole
// or touch itself).
bool mergeMembers(const std::vector<const Poly*>& members, Poly& out) {
    struct HalfEdge {
        uint32_t a, b;
        const Poly* poly;
        size_t corner;
    };
    std::vector<HalfEdge> all;
    std::unordered_map<uint64_t, uint32_t> seen;
    for (const Poly* p : members)
        for (size_t i = 0; i < p->size(); ++i) {
            const uint32_t a = p->v[i], b = p->v[(i + 1) % p->size()];
            if (!seen.emplace(key(a, b), uint32_t(all.size())).second) return false; // an edge walked twice the same way
            all.push_back({a, b, p, i});
        }
    std::vector<const HalfEdge*> boundary;
    for (const HalfEdge& h : all)
        if (!seen.count(key(h.b, h.a))) boundary.push_back(&h);
    if (boundary.size() < 3) return false;
    std::unordered_map<uint32_t, const HalfEdge*> from;
    for (const HalfEdge* h : boundary)
        if (!from.emplace(h->a, h).second) return false; // two outlines meet at a point: a pinch
    out = Poly{};
    const HalfEdge* h = boundary[0];
    size_t steps = 0;
    do {
        const Poly& p = *h->poly;
        out.v.push_back(h->a);
        if (!p.uv.empty()) out.uv.push_back(p.uv[h->corner]);
        if (!p.flag.empty()) out.flag.push_back(p.flag[h->corner]);
        if (!p.crease.empty()) out.crease.push_back(p.crease[h->corner]);
        const auto it = from.find(h->b);
        if (it == from.end()) return false;
        h = it->second;
    } while (h != boundary[0] && ++steps < boundary.size());
    if (h != boundary[0] || out.v.size() != boundary.size()) return false; // more than one outline: a hole
    if (members.size() == 2 && members[0]->size() == 3 && members[1]->size() == 3)
        for (const HalfEdge& h : all)
            if (seen.count(key(h.b, h.a))) {
                out.hintA = h.a, out.hintB = h.b;
                break;
            }
    out.group = members[0]->group;
    out.hidden = members[0]->hidden;
    out.t0 = members[0]->t0;
    out.merged = true;
    return true;
}

} // namespace

bool polyDissolve(const PolyOpInput& in, PolyOpOutput& out, std::string& error) {
    if (in.element != PolyElement::Edges || in.edges.empty()) {
        error = "Dissolve needs edges: switch to Edges and click one (Loop selects the whole loop it is on)";
        return false;
    }
    const Mesh& m = in.mesh;
    const EdgeTopology& topo = in.topo;
    const bool cleanup = argBool(in.args, "cleanup", true);
    const size_t nt = m.triangleCount();

    // The polygons and which one each triangle is in.
    std::vector<uint32_t> polyOf(nt, ~0u), reps;
    for (uint32_t t = 0; t < nt; ++t)
        if (edgePolygon(m, t) == t) polyOf[t] = uint32_t(reps.size()), reps.push_back(t);
    for (uint32_t t = 0; t < nt; ++t)
        if (polyOf[t] == ~0u) polyOf[t] = polyOf[edgePolygon(m, t)];
    const size_t np = reps.size();

    // Which selected edges can go: two different faces, no seam, both shown or both hidden.
    Finder uf(np);
    struct Candidate {
        uint32_t edge, a, b;
    };
    std::vector<Candidate> candidates;
    size_t openEdges = 0, seams = 0, hiddenEdges = 0;
    auto nextCorner = [](uint32_t c) { return (c / 3) * 3 + (c % 3 + 1) % 3; };
    for (uint32_t e : in.edges) {
        if (e >= topo.edgeCount()) continue;
        const uint32_t c = topo.edgeCorner[e], tc = topo.twin[c];
        if (tc == ~0u || polyOf[c / 3] == polyOf[tc / 3]) {
            ++openEdges;
            continue;
        }
        if (m.triangleHidden(c / 3) != m.triangleHidden(tc / 3)) {
            ++hiddenEdges;
            continue;
        }
        bool seam = m.hasUvFlags() && ((m.uvFlags[c] | m.uvFlags[tc]) & kUvSeam);
        if (!seam && m.hasUvs()) { // the same texture point on both sides of the edge
            const auto same = [&](uint32_t x, uint32_t y) { return glm::distance(m.uvs[x], m.uvs[y]) < 1e-5f; };
            seam = !same(c, nextCorner(tc)) || !same(nextCorner(c), tc);
        }
        if (seam) {
            ++seams;
            continue;
        }
        uf.unite(polyOf[c / 3], polyOf[tc / 3]);
        candidates.push_back({e, topo.ends[e].x, topo.ends[e].y});
    }

    // The merged faces: each group of faces joined by edges, as one outline.
    std::map<uint32_t, std::vector<uint32_t>> groups; // root -> members (ascending, the root first)
    for (uint32_t p = 0; p < np; ++p) {
        const uint32_t r = uf.find(p);
        if (r == p) continue;
        std::vector<uint32_t>& g = groups[r];
        if (g.empty()) g.push_back(r);
        g.push_back(p);
    }
    std::vector<uint32_t> rootOf(np);
    std::iota(rootOf.begin(), rootOf.end(), 0u);
    std::vector<Poly> cur;         // polygons that changed
    std::vector<int> slot(np, -1); // per polygon (root): its place in `cur`, -1 = as it was
    size_t rejected = 0;
    std::vector<uint32_t> lostCandidates; // the points of the merged faces (some may be inside the merge)
    std::map<uint32_t, std::vector<std::vector<uint32_t>>> memberSets; // per merged root: each member face's points (sorted)
    for (const auto& [root, members] : groups) {
        std::vector<Poly> read;
        read.reserve(members.size());
        for (uint32_t p : members) read.push_back(readPoly(m, reps[p]));
        std::vector<const Poly*> ptrs;
        for (const Poly& p : read) ptrs.push_back(&p);
        Poly merged;
        if (!mergeMembers(ptrs, merged)) {
            ++rejected;
            continue;
        }
        for (uint32_t p : members) rootOf[p] = root;
        for (const Poly& p : read) {
            lostCandidates.insert(lostCandidates.end(), p.v.begin(), p.v.end());
            std::vector<uint32_t> set = p.v;
            std::sort(set.begin(), set.end());
            memberSets[root].push_back(std::move(set));
        }
        slot[root] = int(cur.size());
        cur.push_back(std::move(merged));
    }
    // Only edges of groups that merged count.
    size_t dissolved = 0;
    std::vector<uint32_t> touched;
    for (const Candidate& c : candidates) {
        const uint32_t r = rootOf[polyOf[topo.edgeCorner[c.edge] / 3]];
        if (slot[r] < 0) continue;
        ++dissolved;
        touched.push_back(c.a);
        touched.push_back(c.b);
    }
    if (dissolved == 0) {
        std::string why;
        if (openEdges) why += ", " + count(openEdges, "edge") + " on a border or shared by more than two faces";
        if (seams) why += ", " + count(seams, "UV seam");
        if (hiddenEdges) why += ", " + count(hiddenEdges, "edge") + " between a hidden and a shown face";
        if (rejected) why += ", " + count(rejected, "group") + " of faces that would merge into a face with a hole";
        error = "Dissolve: nothing to dissolve" + (why.empty() ? std::string() : " (" + why.substr(2) + ")");
        return false;
    }
    std::sort(touched.begin(), touched.end());
    touched.erase(std::unique(touched.begin(), touched.end()), touched.end());

    auto polyAt = [&](uint32_t p) -> Poly& { // the polygon of (the root of) p to change: read when it was untouched so far
        const uint32_t r = rootOf[p];
        if (slot[r] < 0) {
            slot[r] = int(cur.size());
            cur.push_back(readPoly(m, reps[r]));
        }
        return cur[size_t(slot[r])];
    };
    std::unordered_map<uint32_t, Poly> viewed;
    auto view = [&](uint32_t r) -> const Poly& { // the same, only to look at (an untouched polygon stays untouched)
        if (slot[r] >= 0) return cur[size_t(slot[r])];
        return viewed.try_emplace(r, readPoly(m, reps[r])).first->second;
    };
    auto hasEdge = [&](uint32_t a, uint32_t b) {
        for (uint32_t i = topo.vertexOffsets[a]; i < topo.vertexOffsets[a + 1]; ++i) {
            const glm::uvec2 ends = topo.ends[topo.vertexEdges[i]];
            if (ends.x == b || ends.y == b) return true;
        }
        return false;
    };

    // The points left with two edges: the two faces around each lose that corner.
    std::vector<uint8_t> drop(m.vertexCount(), 0);
    size_t removedPoints = 0;
    std::unordered_set<uint64_t> created;
    if (cleanup) {
        for (uint32_t v : touched) {
            std::vector<uint32_t> roots;
            for (uint32_t t : m.vertexTriangles(v)) {
                const uint32_t r = rootOf[polyOf[t]];
                if (std::find(roots.begin(), roots.end(), r) == roots.end()) roots.push_back(r);
            }
            std::vector<uint32_t> holding;
            for (uint32_t r : roots) {
                const Poly& p = view(r);
                if (std::find(p.v.begin(), p.v.end(), v) != p.v.end()) holding.push_back(r);
            }
            if (holding.size() == 1) { // a point on a border the dissolve left with its two border edges, in a line
                const Poly& p = view(holding[0]);
                if (p.size() < 4) continue;
                const size_t i = size_t(std::find(p.v.begin(), p.v.end(), v) - p.v.begin());
                const uint32_t a = p.v[(i + p.size() - 1) % p.size()], b = p.v[(i + 1) % p.size()];
                const uint32_t ea = edgeBetween(topo, a, v), eb = edgeBetween(topo, v, b);
                if (ea == kNoEdge || eb == kNoEdge || !topo.open(ea) || !topo.open(eb)) continue;
                const glm::vec3 d0 = glm::normalize(m.positions[v] - m.positions[a]), d1 = glm::normalize(m.positions[b] - m.positions[v]);
                if (!(glm::dot(d0, d1) > 0.985f) || hasEdge(a, b) || created.count(undirected(a, b))) continue;
                Poly& P = polyAt(holding[0]);
                const size_t n = P.size(), prev = (i + n - 1) % n;
                if (!P.flag.empty()) P.flag[prev] = uint8_t(P.flag[prev] | (P.flag[i] & kUvSeam));
                if (!P.crease.empty()) P.crease[prev] = std::max(P.crease[prev], P.crease[i]);
                P.v.erase(P.v.begin() + std::ptrdiff_t(i));
                if (!P.uv.empty()) P.uv.erase(P.uv.begin() + std::ptrdiff_t(i));
                if (!P.flag.empty()) P.flag.erase(P.flag.begin() + std::ptrdiff_t(i));
                if (!P.crease.empty()) P.crease.erase(P.crease.begin() + std::ptrdiff_t(i));
                created.insert(undirected(a, b));
                drop[v] = 1;
                ++removedPoints;
                continue;
            }
            if (holding.size() != 2) continue;
            const Poly &vp = view(holding[0]), &vq = view(holding[1]);
            if (vp.size() < 4 || vq.size() < 4) continue;
            const size_t iP = size_t(std::find(vp.v.begin(), vp.v.end(), v) - vp.v.begin());
            const size_t iQ = size_t(std::find(vq.v.begin(), vq.v.end(), v) - vq.v.begin());
            const uint32_t pPrev = vp.v[(iP + vp.size() - 1) % vp.size()], pNext = vp.v[(iP + 1) % vp.size()];
            const uint32_t qPrev = vq.v[(iQ + vq.size() - 1) % vq.size()], qNext = vq.v[(iQ + 1) % vq.size()];
            if (pPrev != qNext || pNext != qPrev || pPrev == pNext) continue; // not the same two edges on both sides
            if (hasEdge(pPrev, pNext) || created.count(undirected(pPrev, pNext))) continue; // that edge exists: it would double up
            polyAt(holding[0]);
            polyAt(holding[1]);
            Poly& P = cur[size_t(slot[holding[0]])];
            Poly& Q = cur[size_t(slot[holding[1]])];
            for (Poly* p : {&P, &Q}) {
                const size_t i = p == &P ? iP : iQ, n = p->size(), prev = (i + n - 1) % n;
                if (!p->flag.empty()) p->flag[prev] = uint8_t(p->flag[prev] | (p->flag[i] & kUvSeam));
                if (!p->crease.empty()) p->crease[prev] = std::max(p->crease[prev], p->crease[i]);
                p->v.erase(p->v.begin() + std::ptrdiff_t(i));
                if (!p->uv.empty()) p->uv.erase(p->uv.begin() + std::ptrdiff_t(i));
                if (!p->flag.empty()) p->flag.erase(p->flag.begin() + std::ptrdiff_t(i));
                if (!p->crease.empty()) p->crease.erase(p->crease.begin() + std::ptrdiff_t(i));
            }
            created.insert(undirected(pPrev, pNext));
            drop[v] = 1;
            ++removedPoints;
        }
    }

    // A group whose merged face is cut straight back into the faces it was made from (one edge between two regular quads: the
    // six-sided face has no better cut than the one just dissolved) changed nothing: it is left as it was.
    size_t unchangedGroups = 0, unchangedEdges = 0;
    for (const auto& [root, sets] : memberSets) {
        if (slot[root] < 0 || cur[size_t(slot[root])].size() <= 4) continue;
        Poly& merged = cur[size_t(slot[root])];
        std::vector<std::vector<uint32_t>> cutSets;
        for (const Face& f : splitPolygon(m.positions, merged.v)) {
            std::vector<uint32_t> set;
            for (int k = 0; k < 4; ++k)
                if (f[k] >= 0) set.push_back(merged.v[size_t(f[k])]);
            std::sort(set.begin(), set.end());
            cutSets.push_back(std::move(set));
        }
        std::vector<std::vector<uint32_t>> orig = sets;
        std::sort(orig.begin(), orig.end());
        std::sort(cutSets.begin(), cutSets.end());
        if (orig != cutSets) continue;
        for (uint32_t p : groups.at(root)) rootOf[p] = p;
        merged.v.clear(); // (an empty entry in `cur` is skipped)
        slot[root] = -1;
        ++unchangedGroups;
        for (const Candidate& c : candidates)
            if (uf.find(polyOf[topo.edgeCorner[c.edge] / 3]) == root) ++unchangedEdges;
    }
    dissolved -= unchangedEdges;
    if (dissolved == 0) {
        error = "Dissolve: nothing would change: the faces on both sides of " + std::string(unchangedGroups == 1 ? "that edge" : "those edges") +
                " would only be cut back along the same edge (faces here have three or four sides). Select the whole edge loop, "
                "so the leftover points can go and the faces merge into quads";
        return false;
    }

    // The check: no edge of the new faces may be walked twice the same way (a doubled or flipped edge), counting the faces
    // around them that stayed as they were.
    {
        std::unordered_set<uint64_t> walked;
        std::unordered_set<uint32_t> neighbours;
        for (const Poly& p : cur)
            for (size_t i = 0; i < p.size(); ++i) {
                if (!walked.insert(key(p.v[i], p.v[(i + 1) % p.size()])).second) {
                    error = "Dissolve would make a doubled edge (a non-manifold surface): select fewer edges";
                    return false;
                }
                for (uint32_t t : m.vertexTriangles(p.v[i])) neighbours.insert(rootOf[polyOf[t]]);
            }
        for (uint32_t r : neighbours) {
            if (slot[r] >= 0) continue;
            const Poly p = readPoly(m, reps[r]);
            for (size_t i = 0; i < p.size(); ++i)
                if (!walked.insert(key(p.v[i], p.v[(i + 1) % p.size()])).second) {
                    error = "Dissolve would make a doubled edge (a non-manifold surface): select fewer edges";
                    return false;
                }
        }
    }

    // The new triangle lists.
    Out o;
    o.uv = m.hasUvs();
    o.flags = m.hasUvFlags();
    o.creases = m.hasCreases();
    o.groups = m.hasFaceGroups();
    o.hidden = m.hasHidden();
    o.tri.reserve(nt);
    std::vector<uint32_t> resultTriangles;
    size_t cutFaces = 0, cutPolygons = 0, cutTriangles = 0;
    for (uint32_t p = 0; p < np; ++p) {
        if (rootOf[p] != p) continue; // merged into an earlier face
        if (slot[p] < 0) {
            copyPoly(m, readPoly(m, reps[p]), o);
            continue;
        }
        const Poly& poly = cur[size_t(slot[p])];
        cutPolygons += poly.size() > 4;
        std::vector<uint32_t> ids;
        emitPoly(m, poly, o, ids, cutFaces, cutTriangles);
        if (poly.merged) resultTriangles.insert(resultTriangles.end(), ids.begin(), ids.end());
    }

    // Points no face uses any more (inside a merged group) go too.
    std::unordered_set<uint32_t> inCurrent;
    for (const Poly& p : cur) inCurrent.insert(p.v.begin(), p.v.end());
    size_t lostInside = 0;
    std::sort(lostCandidates.begin(), lostCandidates.end());
    lostCandidates.erase(std::unique(lostCandidates.begin(), lostCandidates.end()), lostCandidates.end());
    for (uint32_t v : lostCandidates) {
        if (drop[v] || inCurrent.count(v)) continue;
        bool used = false;
        for (uint32_t t : m.vertexTriangles(v)) used |= slot[rootOf[polyOf[t]]] < 0;
        if (!used) drop[v] = 1, ++lostInside;
    }

    out.mesh = m;
    Mesh& r = out.mesh;
    r.triangles = std::move(o.tri);
    r.uvs = std::move(o.uvs);
    r.uvFlags = std::move(o.uvFlags);
    r.creases = std::move(o.creaseV);
    r.facegroups = std::move(o.group);
    r.hidden = std::move(o.hide);
    if (o.anyQuad) r.quadPartners = std::move(o.partner);
    else r.clearQuads();
    polyDropVertices(r, drop);
    // The selection: the merged faces, in the new numbering (triangles keep their order, so the ids are as emitted).
    out.element = PolyElement::Faces;
    out.triangles = std::move(resultTriangles);
    out.message = "Dissolved " + count(dissolved, "edge");
    if (removedPoints + lostInside) out.message += ", removed " + count(removedPoints + lostInside, "point");
    if (cutPolygons)
        out.message += "; " + count(cutPolygons, "face") + " with more than four sides cut into " + count(cutFaces - cutTriangles, "quad") +
                       (cutTriangles ? " and " + count(cutTriangles, "triangle") : std::string());
    if (unchangedGroups) out.message += "; " + count(unchangedEdges, "edge") + " left (they would only be cut back along the same edge)";
    const size_t skipped = openEdges + seams + hiddenEdges;
    if (skipped + rejected) {
        out.message += " (left " + count(skipped, "edge") + ": borders, seams or hidden faces";
        if (rejected) out.message += "; " + count(rejected, "group") + " would leave a hole";
        out.message += ")";
    }
    return true;
}

void registerPolyDissolveOp(PolyOpRegistry& reg) {
    PolyOp op;
    op.id = "dissolve";
    op.label = "Dissolve";
    op.description = "Remove the selected edges and keep the surface: the faces on both sides of each edge become one face, and "
                     "a whole edge loop merges the strip it ran through. Points left with only two edges go too, so a quad "
                     "mesh stays quads. Borders, UV seams and edges that would leave a hole are left alone and counted. One "
                     "undo step; the merged faces stay selected.";
    op.credit = "a member (rows 400, 401)";
    op.needs = PolyElement::Edges;
    op.params = {{"cleanup", "Remove leftover points", 0.0, 1.0, 1.0,
                  "Also remove the points the dissolve leaves with only two edges (the straight-through points of a loop). Off: "
                  "they stay as extra corners of the merged faces.",
                  true}};
    op.run = polyDissolve;
    reg.add(std::move(op));
}

} // namespace sf
