// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Mesh booleans (see MeshBoolean.h).
//
// Exact path. Mesh 0 is `a`, mesh 1 is `b` (nudged for the decisions). Intersection points come in one kind, keyed
// so every triangle that meets one finds the same id: an edge (u, v) of one mesh crossing triangle t of the other.
// Each decision is an orientation test on the input coordinates, computed one way only (the edge-against-edge test
// with both edges in ascending vertex order), so the two triangles beside an edge, and the two beside the edge it
// crosses, always agree. A test within its rounding error of zero is a degenerate configuration: the run stops and
// starts again with `b` nudged (a little more each time). Where two triangles cross, the crossing segment joins the
// two points that bound it; each triangle with segments is split along them (Arrangement.h) and each region is kept
// or dropped by which side of the other mesh's triangle it lies on, read off at one of its segments. Triangles with
// no segment take the side of their vertices, which spreads along the edges no segment crosses; a piece the other
// mesh never touches is inside or outside by its winding number.
//
// Touching input. Where a vertex of one mesh lies on the other's surface, or an edge runs through a vertex or another
// edge, the nudge puts the crossings a hair from the vertex or the crossing they really are, and the pieces between
// are zero-area triangles. So the run classifies those first (snapPoints): a crossing
// next to a vertex the inputs have on the other surface, or at the same place as another crossing, takes that one's id
// (`alias`; a vertex of b on one of a's takes a's, `vAlias`), so no sliver is made; the segments that ran around it
// vanish, a triangle split only along its edges takes the side of its other corners, and so does one that touches the
// other surface at that vertex only (`touch`). Its closed result stands; only where it fails does a run without the
// snapping follow (a wall that runs along the other mesh's edges with vertices of its own on them still leaves the
// sliver clean-up all the help).

#include "core/MeshBoolean.h"

#include "core/Arrangement.h"
#include "core/BooleanBlend.h"
#include "core/CloseHoles.h"
#include "core/ThreadPool.h"
#include "core/Voxel.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <cmath>
#include <map>
#include <memory>
#include <mutex>
#include <numeric>
#include <random>
#include <unordered_map>
#include <unordered_set>

namespace sf {

const char* booleanOpName(BooleanOp op) {
    switch (op) {
    case BooleanOp::Union: return "union";
    case BooleanOp::Subtract: return "subtract";
    case BooleanOp::Intersect: return "intersect";
    }
    return "union";
}

bool parseBooleanOp(const std::string& name, BooleanOp& out) {
    if (name == "union" || name == "add") out = BooleanOp::Union;
    else if (name == "subtract" || name == "difference") out = BooleanOp::Subtract;
    else if (name == "intersect" || name == "intersection") out = BooleanOp::Intersect;
    else return false;
    return true;
}

double meshVolume(const Mesh& mesh) {
    double v = 0.0;
    for (const glm::uvec3& t : mesh.triangles)
        v += glm::dot(glm::dvec3(mesh.positions[t.x]), glm::cross(glm::dvec3(mesh.positions[t.y]), glm::dvec3(mesh.positions[t.z])));
    return v / 6.0;
}

namespace {

using glm::dvec2;
using glm::dvec3;
using namespace arrange;

double orient3(const dvec3& a, const dvec3& b, const dvec3& c, const dvec3& d) {
    return glm::dot(glm::cross(b - a, c - a), d - a);
}

// Rounding bound of orient3 on these points (a generous multiple of the textbook one).
double orientBound(const dvec3& a, const dvec3& b, const dvec3& c, const dvec3& d) {
    const dvec3 x = glm::abs(b - a), y = glm::abs(c - a), z = glm::abs(d - a);
    const double perm = x.x * (y.y * z.z + y.z * z.y) + x.y * (y.x * z.z + y.z * z.x) + x.z * (y.x * z.y + y.y * z.x);
    return 1e-13 * perm;
}

struct Box {
    dvec3 lo{1e300}, hi{-1e300};
    void add(const dvec3& p) {
        lo = glm::min(lo, p);
        hi = glm::max(hi, p);
    }
    bool overlaps(const Box& o) const {
        return lo.x <= o.hi.x && hi.x >= o.lo.x && lo.y <= o.hi.y && hi.y >= o.lo.y && lo.z <= o.hi.z && hi.z >= o.lo.z;
    }
};

// A bounding volume tree over triangle boxes (median splits, four triangles a leaf).
struct TriTree {
    struct Node {
        Box box;
        uint32_t first = 0, count = 0; // leaf: idx[first, first + count); inner (count 0): children first, first + 1
    };
    std::vector<Node> nodes;
    std::vector<uint32_t> idx;

    struct Job {
        uint32_t node, begin, end;
    };
    // Splits job j's triangles in `out` (its node is out[j.node]); the halves go on `stack`.
    void splitJob(const Job& j, const std::vector<Box>& boxes, const std::vector<dvec3>& centre, std::vector<Node>& out,
                  std::vector<Job>& stack) {
        Box b, cb;
        for (uint32_t i = j.begin; i < j.end; ++i) {
            b.add(boxes[idx[i]].lo);
            b.add(boxes[idx[i]].hi);
            cb.add(centre[idx[i]]);
        }
        out[j.node].box = b;
        if (j.end - j.begin <= 4) {
            out[j.node].first = j.begin;
            out[j.node].count = j.end - j.begin;
            return;
        }
        const dvec3 ext = cb.hi - cb.lo;
        const int axis = ext.x >= ext.y && ext.x >= ext.z ? 0 : ext.y >= ext.z ? 1 : 2;
        const uint32_t mid = (j.begin + j.end) / 2;
        std::nth_element(idx.begin() + j.begin, idx.begin() + mid, idx.begin() + j.end,
                         [&](uint32_t p, uint32_t q) { return centre[p][axis] < centre[q][axis]; });
        const uint32_t left = uint32_t(out.size());
        out.push_back({});
        out.push_back({});
        out[j.node].first = left;
        out[j.node].count = 0;
        stack.push_back({left, j.begin, mid});
        stack.push_back({left + 1, mid, j.end});
    }
    void build(const std::vector<Box>& boxes) {
        nodes.clear();
        idx.clear();
        if (boxes.empty()) return;
        std::vector<dvec3> centre(boxes.size());
        Box cb;
        for (size_t i = 0; i < boxes.size(); ++i) {
            centre[i] = (boxes[i].lo + boxes[i].hi) * 0.5;
            cb.add(centre[i]);
        }
        // Triangles into an 8 x 8 x 8 grid of cells by centre (a counting sort); a subtree per cell, built in parallel;
        // then a small tree over the cells on top.
        constexpr int G = 8;
        const dvec3 span = glm::max(cb.hi - cb.lo, dvec3(1e-300));
        auto cellOf = [&](size_t i) {
            const dvec3 f = (centre[i] - cb.lo) / span * double(G);
            const glm::ivec3 c = glm::clamp(glm::ivec3(f), glm::ivec3(0), glm::ivec3(G - 1));
            return uint32_t(c.x + G * (c.y + G * c.z));
        };
        std::vector<uint32_t> cell(boxes.size()), start(G * G * G + 1, 0);
        for (size_t i = 0; i < boxes.size(); ++i) ++start[(cell[i] = cellOf(i)) + 1];
        for (size_t c = 0; c < size_t(G * G * G); ++c) start[c + 1] += start[c];
        idx.resize(boxes.size());
        {
            std::vector<uint32_t> fill(start.begin(), start.end() - 1);
            for (size_t i = 0; i < boxes.size(); ++i) idx[fill[cell[i]]++] = uint32_t(i);
        }
        std::vector<Job> cells;
        for (uint32_t c = 0; c < uint32_t(G * G * G); ++c)
            if (start[c + 1] > start[c]) cells.push_back({0, start[c], start[c + 1]});
        std::vector<std::vector<Node>> sub(cells.size());
        poolFor(cells.size(), [&](size_t b, size_t e) {
            for (size_t k = b; k < e; ++k) {
                std::vector<Node>& out = sub[k];
                out.push_back({});
                std::vector<Job> stack{{0, cells[k].begin, cells[k].end}};
                while (!stack.empty()) {
                    const Job j = stack.back();
                    stack.pop_back();
                    splitJob(j, boxes, centre, out, stack);
                }
            }
        }, 1, 2);
        // The top tree: cells split at the median of their box centres; a lone cell's slot takes its subtree's root.
        std::vector<uint32_t> order(cells.size());
        std::iota(order.begin(), order.end(), 0u);
        nodes.reserve(2 * boxes.size() / 4 + 2 * cells.size() + 2);
        nodes.push_back({});
        auto place = [&](uint32_t slot, uint32_t k) {
            const uint32_t offset = uint32_t(nodes.size()) - 1;
            for (Node& n : sub[k])
                if (n.count == 0) n.first += offset;
            nodes[slot] = sub[k][0];
            nodes.insert(nodes.end(), sub[k].begin() + 1, sub[k].end());
        };
        struct Top {
            uint32_t slot, begin, end; // cells order[begin, end)
        };
        std::vector<Top> stack{{0, 0, uint32_t(cells.size())}};
        while (!stack.empty()) {
            const Top t = stack.back();
            stack.pop_back();
            if (t.end - t.begin == 1) {
                place(t.slot, order[t.begin]);
                continue;
            }
            Box b, cc;
            for (uint32_t i = t.begin; i < t.end; ++i) {
                const Box& kb = sub[order[i]][0].box;
                b.add(kb.lo);
                b.add(kb.hi);
                cc.add((kb.lo + kb.hi) * 0.5);
            }
            const dvec3 ext = cc.hi - cc.lo;
            const int axis = ext.x >= ext.y && ext.x >= ext.z ? 0 : ext.y >= ext.z ? 1 : 2;
            const uint32_t mid = (t.begin + t.end) / 2;
            std::nth_element(order.begin() + t.begin, order.begin() + mid, order.begin() + t.end, [&](uint32_t p, uint32_t q) {
                return sub[p][0].box.lo[axis] + sub[p][0].box.hi[axis] < sub[q][0].box.lo[axis] + sub[q][0].box.hi[axis];
            });
            const uint32_t left = uint32_t(nodes.size());
            nodes.push_back({});
            nodes.push_back({});
            nodes[t.slot].box = b;
            nodes[t.slot].first = left;
            nodes[t.slot].count = 0;
            stack.push_back({left, t.begin, mid});
            stack.push_back({left + 1, mid, t.end});
        }
    }
    template <class F>
    void query(const Box& q, F&& f) const {
        if (nodes.empty()) return;
        uint32_t stack[128];
        int top = 0;
        stack[top++] = 0;
        while (top > 0) {
            const Node& n = nodes[stack[--top]];
            if (!n.box.overlaps(q)) continue;
            if (n.count > 0) {
                for (uint32_t i = n.first; i < n.first + n.count; ++i) f(idx[i]);
            } else if (top + 2 <= 128) {
                stack[top++] = n.first;
                stack[top++] = n.first + 1;
            }
        }
    }
};

// An intersection point: edge (u, v) (u < v) of mesh `side` crossing triangle t of the other mesh.
struct XKey {
    uint32_t u, v, t;
    uint8_t side;
    bool operator==(const XKey& o) const { return u == o.u && v == o.v && t == o.t && side == o.side; }
};
struct XKeyHash {
    size_t operator()(const XKey& k) const {
        uint64_t h = (uint64_t(k.u) << 32 | k.v) * 0x9E3779B97F4A7C15ull;
        h ^= (uint64_t(k.t) << 1 | k.side) + 0x632BE59BD9B4E019ull + (h << 6) + (h >> 2);
        return size_t(h);
    }
};
struct XPt {
    XKey key{};
    double lam = 0.0; // along u -> v
    dvec3 bary{0.0};  // in triangle t of the other mesh, by its corners in order
};
struct Seg {
    uint32_t p, q;  // point ids (global)
    uint32_t other; // the other mesh's triangle
};

constexpr int8_t kUnknown = -1, kIn = 0, kOut = 1;

// SF_BOOLEAN_TRACE=1: each phase's time on stderr (tests/test_mesh_boolean.cpp's bench).
struct Trace {
    bool on = std::getenv("SF_BOOLEAN_TRACE") != nullptr;
    std::chrono::steady_clock::time_point t = std::chrono::steady_clock::now();
    void operator()(const char* what) {
        if (!on) return;
        const auto now = std::chrono::steady_clock::now();
        std::fprintf(stderr, "  boolean %-12s %7.1f ms\n", what, std::chrono::duration<double, std::milli>(now - t).count());
        t = now;
    }
};
inline Trace& trace() {
    static thread_local Trace t;
    return t;
}

struct Solver {
    const Mesh* M[2];
    std::vector<dvec3> P[2]; // decision coordinates (mesh 1 nudged)
    std::vector<dvec3> W[2]; // output coordinates (the input's)
    uint32_t nv[2] = {0, 0}, nt[2] = {0, 0};
    BooleanOp op = BooleanOp::Union;
    std::atomic<bool> degenerate{false};
    std::atomic<bool> selfCross{false};
    double snapTol = 0.0;          // crossings are looked at for snapping this close to an edge of the other mesh
    double sameTol = 0.0;          // an input crossing this close to a vertex or another crossing is the same place
    bool snapping = false;         // the crossings that are one really are (else snapPoints only looks)
    bool coincident = false;       // the last snapPoints found some
    bool merged = false;           // the last snapPoints merged a crossing or a vertex (a snapping run that didn't is a plain one)
    std::vector<uint32_t> alias;   // per point: the vertex id it snaps to, or ~0u
    std::vector<uint32_t> vAlias;  // per vertex of b: itself, or the vertex of a it lies on exactly
    std::vector<uint8_t> touch[2]; // per vertex: some crossing snapped to it (it lies on the other surface)
    // Per triangle: out of the other mesh's box, so outside the other mesh, uncut and on the outside (`region`; else
    // none). The passes over every triangle (sides, needles, the closed check) look only at the others.
    bool region = true;
    std::vector<uint8_t> far[2];
    // Per triangle of b with op Union: 1 where that piece of b cuts (Subtract) instead of adding; empty: op as it is.
    const std::vector<uint8_t>* cutsB = nullptr;
    bool cutsTri(uint32_t tb) const { return op == BooleanOp::Subtract || (cutsB && (*cutsB)[tb]); }

    // Results of a run.
    std::vector<XPt> pts;                        // id = nv[0] + nv[1] + i
    std::vector<std::array<uint32_t, 3>> outTris; // global ids
    std::vector<int64_t> outParent;               // triangle of mesh 0, or nt[0] + triangle of mesh 1
    std::vector<std::array<uint32_t, 2>> seam;    // the crossing segments (point ids): the seam the blend rounds
    size_t cutTriangles = 0;
    std::string error; // a run that fails for a reason a nudge can't fix

    uint32_t base(int s) const { return s == 0 ? 0 : nv[0]; }
    uint32_t firstPoint() const { return nv[0] + nv[1]; }
    uint32_t canon(uint32_t g) const {
        if (alias.empty()) return g;
        if (g < nv[0]) return g;
        if (g < firstPoint()) return vAlias[g - nv[0]];
        const uint32_t a = alias[g - firstPoint()];
        return a == ~0u ? g : a;
    }
    const dvec3& vertexPos(uint32_t g) const { return g < nv[0] ? W[0][g] : W[1][g - nv[0]]; }

    // Where crossing x falls on the inputs as they are (no nudge): the edge's end that lies on the other triangle's
    // plane, or where the edge meets the plane; (1e300) for an edge that lies in the plane (it meets it nowhere in
    // particular).
    dvec3 inputCrossing(const XPt& x) const {
        const int s = x.key.side;
        const glm::uvec3 t = M[1 - s]->triangles[x.key.t];
        const dvec3 &a = W[1 - s][t.x], &b = W[1 - s][t.y], &c = W[1 - s][t.z];
        const dvec3 &p = W[s][x.key.u], &q = W[s][x.key.v];
        const double so = orient3(a, b, c, p), sv = orient3(a, b, c, q);
        if (std::abs(so) <= orientBound(a, b, c, p) && std::abs(sv) <= orientBound(a, b, c, q)) return dvec3(1e300);
        return p + (q - p) * std::clamp(so / (so - sv), 0.0, 1.0);
    }
    static double distToSegment(const dvec3& p, const dvec3& a, const dvec3& b) {
        const dvec3 ab = b - a;
        const double l2 = glm::dot(ab, ab);
        const double t = l2 > 0.0 ? std::clamp(glm::dot(p - a, ab) / l2, 0.0, 1.0) : 0.0;
        return glm::length(p - (a + ab * t));
    }
    static double distToPlane(const dvec3& p, const dvec3& a, const dvec3& b, const dvec3& c) {
        const dvec3 n = glm::cross(b - a, c - a);
        const double l = glm::length(n);
        return l > 0.0 ? std::abs(glm::dot(p - a, n)) / l : 1e300;
    }

    // Where the surfaces touch, the nudge leaves crossings a hair from the vertex, or the crossing, they really are.
    // A crossing near (snapTol) a vertex that the inputs have on its edge or its triangle (to sameTol), or at the same
    // place as another crossing on the inputs, is one with it and takes one id: a vertex of a, else one of b, else the
    // first crossing. Marks the vertices crossings merged into. (Only a crossing near an edge of the triangle it lies
    // in can meet another one.)
    void snapPoints() {
        const size_t np = pts.size();
        alias.assign(np, ~0u);
        vAlias.resize(nv[1]);
        std::iota(vAlias.begin(), vAlias.end(), nv[0]);
        touch[0].assign(nv[0], 0);
        touch[1].assign(nv[1], 0);
        coincident = merged = false;
        if (!(snapTol > 0.0)) return;
        const double tol2 = sameTol * sameTol;
        // Union-find over crossings [0, np) and the vertices met, which get ids from np on.
        std::vector<uint32_t> up(np);
        std::iota(up.begin(), up.end(), 0u);
        std::unordered_map<uint32_t, uint32_t> vertexNode;
        std::vector<uint32_t> nodeVertex;
        auto find = [&](uint32_t x) {
            while (up[x] != x) x = up[x] = up[up[x]];
            return x;
        };
        auto unite = [&](uint32_t x, uint32_t y) {
            x = find(x);
            y = find(y);
            if (x != y) up[std::max(x, y)] = std::min(x, y); // (vertex nodes come last: the lowest node is the root)
        };
        auto nodeOf = [&](uint32_t vertex) {
            auto [it, fresh] = vertexNode.emplace(vertex, uint32_t(np + nodeVertex.size()));
            if (fresh) {
                nodeVertex.push_back(vertex);
                up.push_back(it->second);
            }
            return it->second;
        };
        std::vector<dvec3> q(np);
        std::vector<uint32_t> nearEdge;
        // The vertices a crossing could be one with: the corners of its triangle, the ends of its edge.
        auto candidates = [&](const XPt& x, uint32_t (&cand)[5]) {
            int n = 0;
            if (x.key.side == 0) { // a's edge through a triangle of b
                cand[n++] = x.key.u;
                cand[n++] = x.key.v;
                const glm::uvec3 t = M[1]->triangles[x.key.t];
                for (uint32_t c : {t.x, t.y, t.z}) cand[n++] = nv[0] + c;
            } else { // b's edge through a triangle of a
                const glm::uvec3 t = M[0]->triangles[x.key.t];
                for (uint32_t c : {t.x, t.y, t.z}) cand[n++] = c;
                cand[n++] = nv[0] + x.key.u;
                cand[n++] = nv[0] + x.key.v;
            }
            return n;
        };
        // Pass 1: the vertices the inputs have on the other surface (to sameTol), seen from the crossings next to them.
        for (size_t i = 0; i < np; ++i) {
            const XPt& x = pts[i];
            q[i] = inputCrossing(x);
            const dvec3 qn = outPos(firstPoint() + uint32_t(i)); // (where the nudge put it)
            uint32_t cand[5];
            const int n = candidates(x, cand);
            const int sd = x.key.side;
            const glm::uvec3 ot = M[1 - sd]->triangles[x.key.t]; // the triangle it lies in (of the other mesh)
            const dvec3 &oa = W[1 - sd][ot.x], &ob = W[1 - sd][ot.y], &oc = W[1 - sd][ot.z];
            const dvec3 &eu = W[sd][x.key.u], &ev = W[sd][x.key.v]; // the edge it lies on
            for (int k = 0; k < n; ++k) {
                const dvec3 d = vertexPos(cand[k]) - qn;
                if (glm::dot(d, d) > snapTol * snapTol) continue;
                // The inputs have this vertex on the edge (a corner of the triangle), or on the triangle (an end of
                // the edge).
                const bool endOfEdge = cand[k] == base(sd) + x.key.u || cand[k] == base(sd) + x.key.v;
                const dvec3& vp = vertexPos(cand[k]);
                const double off = endOfEdge ? distToPlane(vp, oa, ob, oc) : distToSegment(vp, eu, ev);
                if (off > sameTol) continue;
                // (every vertex it is on: two may sit at one place, and then it is one vertex)
                if (cand[k] < nv[0]) touch[0][cand[k]] = 1;
                else touch[1][cand[k] - nv[0]] = 1;
                unite(uint32_t(i), nodeOf(cand[k]));
            }
            // Within snapTol of an edge of the triangle it lies in (of the other mesh)? A crossing of an edge lying in
            // that plane has no place of its own (inputCrossing's mark), so it is never compared with others by place.
            if (q[i] == dvec3(1e300)) continue;
            const glm::uvec3 t = M[1 - x.key.side]->triangles[x.key.t];
            const dvec3 &pa = W[1 - x.key.side][t.x], &pb = W[1 - x.key.side][t.y], &pc = W[1 - x.key.side][t.z];
            const double twice = glm::length(glm::cross(pb - pa, pc - pa));
            const double lenOpp[3] = {glm::length(pc - pb), glm::length(pa - pc), glm::length(pb - pa)};
            const double w[3] = {x.bary.x, x.bary.y, x.bary.z};
            for (int k = 0; k < 3; ++k)
                if (std::abs(w[k]) * twice <= snapTol * lenOpp[k]) {
                    nearEdge.push_back(uint32_t(i));
                    break;
                }
        }
        // Pass 2: every crossing a hair from such a vertex is one with it, whether or not its own edge and triangle
        // show it (a wall running along the other mesh's edges has crossings both ways).
        for (size_t i = 0; i < np; ++i) {
            uint32_t cand[5];
            const int n = candidates(pts[i], cand);
            const dvec3 qn = outPos(firstPoint() + uint32_t(i));
            for (int k = 0; k < n; ++k) {
                const bool seed = cand[k] < nv[0] ? touch[0][cand[k]] : touch[1][cand[k] - nv[0]];
                if (!seed) continue;
                const dvec3 d = vertexPos(cand[k]) - qn;
                if (glm::dot(d, d) <= snapTol * snapTol) unite(uint32_t(i), nodeOf(cand[k]));
            }
        }
        // Crossings near an edge of the other mesh that sit within snapTol of each other: one id.
        if (nearEdge.size() > 1) {
            std::unordered_map<uint64_t, std::vector<uint32_t>> grid;
            const double cell = std::max(sameTol, 1e-300);
            auto cellOf = [&](const dvec3& p, int dx, int dy, int dz) {
                const auto c = [&](double v, int d) { return uint64_t(int64_t(std::floor(v / cell)) + d) & 0x1FFFFF; };
                return c(p.x, dx) << 42 | c(p.y, dy) << 21 | c(p.z, dz);
            };
            for (uint32_t i : nearEdge) grid[cellOf(q[i], 0, 0, 0)].push_back(i);
            for (uint32_t i : nearEdge)
                for (int dx = -1; dx <= 1; ++dx)
                    for (int dy = -1; dy <= 1; ++dy)
                        for (int dz = -1; dz <= 1; ++dz) {
                            const auto it = grid.find(cellOf(q[i], dx, dy, dz));
                            if (it == grid.end()) continue;
                            for (uint32_t j : it->second) {
                                if (j <= i) continue;
                                const dvec3 d = q[j] - q[i];
                                if (glm::dot(d, d) <= tol2) unite(i, j);
                            }
                        }
        }
        // The root of each cluster: a vertex of a, else of b, else its first crossing.
        std::unordered_map<uint32_t, uint32_t> rep; // root -> the id
        for (uint32_t k = 0; k < nodeVertex.size(); ++k) {
            const uint32_t r = find(uint32_t(np) + k);
            auto [it, fresh] = rep.emplace(r, nodeVertex[k]);
            if (!fresh && nodeVertex[k] < it->second) it->second = nodeVertex[k];
        }
        for (size_t i = 0; i < np; ++i) {
            const uint32_t r = find(uint32_t(i));
            const auto it = rep.find(r);
            if (it != rep.end()) alias[i] = it->second;
            else if (r != i) alias[i] = firstPoint() + r;
        }
        for (uint32_t k = 0; k < nodeVertex.size(); ++k) {
            const uint32_t v = nodeVertex[k];
            if (v < nv[0]) continue;
            const auto it = rep.find(find(uint32_t(np) + k));
            if (it != rep.end() && it->second != v) vAlias[v - nv[0]] = it->second;
        }
        for (uint32_t a : alias) coincident = coincident || a != ~0u;
        merged = coincident;
        for (uint32_t i = 0; i < nv[1] && !merged; ++i) merged = vAlias[i] != nv[0] + i;
        if (!snapping) { // only looked: nothing is merged
            alias.assign(np, ~0u);
            std::iota(vAlias.begin(), vAlias.end(), nv[0]);
            touch[0].assign(nv[0], 0);
            touch[1].assign(nv[1], 0);
        }
    }

    // Orientation of vertex v of mesh 1 - s against triangle t of mesh s (> 0: on its outward side).
    double side(int s, uint32_t t, uint32_t v) {
        const glm::uvec3 tri = M[s]->triangles[t];
        const dvec3 &a = P[s][tri.x], &b = P[s][tri.y], &c = P[s][tri.z], &d = P[1 - s][v];
        const double o = orient3(a, b, c, d);
        if (std::abs(o) <= orientBound(a, b, c, d)) degenerate = true;
        return o;
    }
    // Edge (au, av) of mesh 0 against edge (bk, bl) of mesh 1, both ascending: orient3 of the four points.
    double edgeEdge(uint32_t au, uint32_t av, uint32_t bk, uint32_t bl) {
        const dvec3 &a = P[0][au], &b = P[0][av], &c = P[1][bk], &d = P[1][bl];
        const double o = orient3(a, b, c, d);
        if (std::abs(o) <= orientBound(a, b, c, d)) degenerate = true;
        return o;
    }
    // The signed edge-edge value of edge (u, v) of mesh s (any order) against directed edge (k -> l) of the other mesh,
    // with the first edge taken ascending.
    double crossing(int s, uint32_t u, uint32_t v, uint32_t k, uint32_t l) {
        const uint32_t lo = std::min(u, v), hi = std::max(u, v);
        const double sign = k < l ? 1.0 : -1.0;
        const uint32_t klo = std::min(k, l), khi = std::max(k, l);
        // orient3(p, q, r, s) = orient3(r, s, p, q): the value is symmetric in which edge is mesh 0's.
        return sign * (s == 0 ? edgeEdge(lo, hi, klo, khi) : edgeEdge(klo, khi, lo, hi));
    }

    // Edge (u, v) of mesh s through triangle t of the other mesh: the point, or false.
    bool edgeThrough(int s, uint32_t u, uint32_t v, double su, double sv, uint32_t t, XPt& out) {
        if ((su > 0) == (sv > 0)) return false;
        const glm::uvec3 tri = M[1 - s]->triangles[t];
        const uint32_t c[3] = {tri.x, tri.y, tri.z};
        double w[3];
        for (int j = 0; j < 3; ++j) w[j] = crossing(s, u, v, c[j], c[(j + 1) % 3]);
        if (!((w[0] > 0 && w[1] > 0 && w[2] > 0) || (w[0] < 0 && w[1] < 0 && w[2] < 0))) return false;
        out.key = {std::min(u, v), std::max(u, v), t, uint8_t(s)};
        const double a = u < v ? su : sv, b = u < v ? sv : su;
        out.lam = a / (a - b);
        // A line through a triangle: the barycentric weight of each corner goes with the edge-edge value of the opposite side.
        const double sum = w[0] + w[1] + w[2];
        out.bary = dvec3(w[1], w[2], w[0]) / sum;
        return true;
    }

    // Where triangle ta of mesh 0 and tb of mesh 1 cross: the two points bounding the segment, or none.
    int pairPoints(uint32_t ta, uint32_t tb, XPt out[2]) {
        const glm::uvec3 A = M[0]->triangles[ta], B = M[1]->triangles[tb];
        const uint32_t ai[3] = {A.x, A.y, A.z}, bi[3] = {B.x, B.y, B.z};
        double sa[3], sb[3]; // B's corners against ta, A's corners against tb
        for (int i = 0; i < 3; ++i) sa[i] = side(0, ta, bi[i]);
        if ((sa[0] > 0) == (sa[1] > 0) && (sa[1] > 0) == (sa[2] > 0)) return 0;
        for (int i = 0; i < 3; ++i) sb[i] = side(1, tb, ai[i]);
        if ((sb[0] > 0) == (sb[1] > 0) && (sb[1] > 0) == (sb[2] > 0)) return 0;
        int n = 0;
        XPt x;
        for (int i = 0; i < 3; ++i) {
            if (edgeThrough(0, ai[i], ai[(i + 1) % 3], sb[i], sb[(i + 1) % 3], tb, x)) {
                if (n < 2) out[n] = x;
                ++n;
            }
            if (edgeThrough(1, bi[i], bi[(i + 1) % 3], sa[i], sa[(i + 1) % 3], ta, x)) {
                if (n < 2) out[n] = x;
                ++n;
            }
        }
        if (n != 0 && n != 2) degenerate = true;
        return n == 2 ? 2 : 0;
    }

    dvec3 outPos(uint32_t g) const {
        if (g < nv[0]) return W[0][g];
        if (g < firstPoint()) return W[1][g - nv[0]];
        // Every point of the cut lies on mesh 0's surface: on its edge, or where mesh 1's edge meets its triangle.
        // Where the surfaces coincide (the nudge was all that told them apart) mesh 1's pieces between the cut and its
        // own vertices then have no width, and the clean-up takes them away.
        const XPt& p = pts[g - firstPoint()];
        if (p.key.side == 0) return W[0][p.key.u] + (W[0][p.key.v] - W[0][p.key.u]) * p.lam;
        const glm::uvec3 t = M[0]->triangles[p.key.t];
        return W[0][t.x] * p.bary.x + W[0][t.y] * p.bary.y + W[0][t.z] * p.bary.z;
    }

    struct Piece { // a triangle of the result from a split triangle, and its side
        std::array<uint32_t, 3> tri;
        int64_t parent;
        int8_t status;
    };
    struct CornerStatus {
        uint32_t vertex; // global id
        int8_t status;
    };

    // Splits triangle t of mesh s along its segments: its pieces and the status of its corners.
    void splitTriangle(int s, uint32_t t, const Seg* segs, size_t count, std::vector<Piece>& pieces,
                       std::vector<CornerStatus>& corners) {
        const glm::uvec3 tri = M[s]->triangles[t];
        const uint32_t vi[3] = {tri.x, tri.y, tri.z};
        const uint32_t gi[3] = {base(s) + tri.x, base(s) + tri.y, base(s) + tri.z};
        const uint32_t gc[3] = {canon(gi[0]), canon(gi[1]), canon(gi[2])}; // (b's vertex on one of a's: that one)
        const dvec3 rn = glm::cross(W[s][vi[1]] - W[s][vi[0]], W[s][vi[2]] - W[s][vi[0]]);
        int axis = 0;
        if (std::abs(rn.y) > std::abs(rn[axis])) axis = 1;
        if (std::abs(rn.z) > std::abs(rn[axis])) axis = 2;
        int ia = (axis + 1) % 3, ib = (axis + 2) % 3;
        if (rn[axis] < 0) std::swap(ia, ib);
        dvec2 c2[3];
        for (int i = 0; i < 3; ++i) c2[i] = {W[s][vi[i]][ia], W[s][vi[i]][ib]};
        std::vector<uint32_t> ids;
        std::vector<dvec2> p2;
        std::unordered_map<uint32_t, uint32_t> local;
        // Where crossing g0 lies in this triangle's plane.
        auto crossingAt = [&](uint32_t g0) {
            const XPt& x = pts[g0 - firstPoint()];
            if (x.key.side == s) { // on one of this triangle's edges
                int ku = 0, kv = 0;
                for (int k = 0; k < 3; ++k) {
                    if (vi[k] == x.key.u) ku = k;
                    if (vi[k] == x.key.v) kv = k;
                }
                return c2[ku] + (c2[kv] - c2[ku]) * x.lam;
            }
            return c2[0] * x.bary.x + c2[1] * x.bary.y + c2[2] * x.bary.z; // inside it
        };
        // `g0` is a corner or a crossing; a crossing that snapped to a vertex is that vertex (at this triangle's corner
        // when it is one of ours, else where the crossing is).
        auto loc = [&](uint32_t g0) {
            const uint32_t g = canon(g0);
            auto [it, fresh] = local.emplace(g, uint32_t(ids.size()));
            if (fresh) {
                ids.push_back(g);
                dvec2 q;
                if (g == gc[0] || g == gc[1] || g == gc[2]) {
                    int k = 0;
                    while (k < 2 && gc[k] != g) ++k;
                    q = c2[k];
                } else if (g < firstPoint()) { // a vertex of either mesh: where it is, seen along this triangle's axis
                    q = {vertexPos(g)[ia], vertexPos(g)[ib]};
                } else {
                    q = crossingAt(g0); // (the first of the crossings that are one: g may belong to another triangle)
                }
                p2.push_back(q);
            }
            return it->second;
        };
        for (uint32_t g : gi) loc(g);
        std::vector<PEdge> edges;
        for (int i = 0; i < 3; ++i) {
            const uint32_t u = vi[i], w = vi[(i + 1) % 3];
            std::vector<std::pair<double, uint32_t>> on;
            for (size_t k = 0; k < count; ++k)
                for (uint32_t g : {segs[k].p, segs[k].q}) {
                    const XPt& x = pts[g - firstPoint()];
                    if (x.key.side == s && x.key.u == std::min(u, w) && x.key.v == std::max(u, w))
                        on.push_back({u < w ? x.lam : 1.0 - x.lam, g});
                }
            std::sort(on.begin(), on.end());
            on.erase(std::unique(on.begin(), on.end()), on.end());
            for (size_t k = 1; k < on.size(); ++k)
                if (on[k].first == on[k - 1].first) degenerate = true;
            uint32_t prev = loc(gi[i]);
            for (const auto& [param, g] : on) {
                const uint32_t l = loc(g);
                edges.push_back({prev, l, -1});
                prev = l;
            }
            edges.push_back({prev, loc(gi[(i + 1) % 3]), -1});
        }
        const size_t firstSeg = edges.size();
        // Each segment's ends as the crossings are (a snapped end moved a little: a short segment's direction then
        // can't tell which side its region is on).
        std::vector<uint32_t> segFrom(count), segTo(count);
        std::vector<dvec2> segFrom2(count), segTo2(count);
        for (size_t k = 0; k < count; ++k) {
            segFrom[k] = loc(segs[k].p);
            segTo[k] = loc(segs[k].q);
            segFrom2[k] = crossingAt(segs[k].p);
            segTo2[k] = crossingAt(segs[k].q);
            edges.push_back({segFrom[k], segTo[k], int32_t(segs[k].other)});
        }
        // Segments that cross without sharing a point: the other mesh runs through itself here. (Judged where the
        // crossings are: a snapped end sits up to a hair off, and may not be what the segments were cut at.)
        if (count >= 2 && count <= 256)
            for (size_t i = 0; i < count && !selfCross; ++i)
                for (size_t j = i + 1; j < count; ++j) {
                    if (segFrom[i] == segFrom[j] || segFrom[i] == segTo[j] || segTo[i] == segFrom[j] ||
                        segTo[i] == segTo[j])
                        continue;
                    const dvec2 &ea = segFrom2[i], &eb = segTo2[i], &fa = segFrom2[j], &fb = segTo2[j];
                    const double o1 = orient2(ea, eb, fa), o2 = orient2(ea, eb, fb);
                    const double o3 = orient2(fa, fb, ea), o4 = orient2(fa, fb, eb);
                    if (((o1 > 0 && o2 < 0) || (o1 < 0 && o2 > 0)) && ((o3 > 0 && o4 < 0) || (o3 < 0 && o4 > 0))) {
                        selfCross = true;
                        break;
                    }
                }
        if (selfCross) return;
        bool anyReal = false; // a segment left that isn't a point (the crossings may all have run around one vertex)
        for (size_t i = firstSeg; i < edges.size(); ++i) anyReal = anyReal || edges[i].a != edges[i].b;
        std::vector<PRegion> regions;
        if (!planarRegions(p2, edges, regions)) {
            degenerate = true;
            return;
        }
        std::vector<dvec3> w(ids.size());
        for (size_t i = 0; i < ids.size(); ++i) w[i] = outPos(ids[i]);
        std::vector<std::array<uint32_t, 3>> tris;
        const int64_t parent = s == 0 ? int64_t(t) : int64_t(nt[0]) + t;
        for (const PRegion& reg : regions) {
            int which = -1;
            for (size_t k = 0; k < reg.tags.size() && which < 0; ++k)
                if (reg.tags[k] >= 0) which = int(k);
            if (which < 0 && !anyReal) { // only its edges are split: it takes the side of its corners
                tris.clear();
                earClip(p2, reg.cycle, tris);
                for (const auto& tr : tris) pieces.push_back({{ids[tr[0]], ids[tr[1]], ids[tr[2]]}, parent, kUnknown});
                continue;
            }
            if (which < 0) {
                degenerate = true;
                return;
            }
            // The region lies left of P -> Q, which runs along triangle `o` of the other mesh. The corner of this
            // triangle farthest from o's plane tells which side of it the left is.
            const uint32_t o = uint32_t(reg.tags[size_t(which)]);
            const uint32_t fromId = reg.cycle[size_t(which)], toId = reg.cycle[(size_t(which) + 1) % reg.cycle.size()];
            dvec2 from = p2[fromId], to = p2[toId];
            for (size_t k = 0; k < count; ++k) {
                if (segs[k].other != o) continue;
                if (segFrom[k] == fromId && segTo[k] == toId) {
                    from = segFrom2[k];
                    to = segTo2[k];
                    break;
                }
                if (segFrom[k] == toId && segTo[k] == fromId) {
                    from = segTo2[k];
                    to = segFrom2[k];
                    break;
                }
            }
            int best = 0;
            double bestSide = 0.0, bestAbs = -1.0;
            const glm::uvec3 ot = M[1 - s]->triangles[o];
            for (int k = 0; k < 3; ++k) {
                const dvec3 &a = P[1 - s][ot.x], &b = P[1 - s][ot.y], &c = P[1 - s][ot.z];
                const double d = orient3(a, b, c, P[s][vi[k]]) / std::max(glm::length(glm::cross(b - a, c - a)), 1e-300);
                if (std::abs(d) > bestAbs) {
                    bestAbs = std::abs(d);
                    bestSide = d;
                    best = k;
                }
            }
            const double left = orient2(from, to, c2[best]);
            if (left == 0.0 || bestSide == 0.0) {
                degenerate = true;
                return;
            }
            const int8_t status = (left > 0) == (bestSide > 0) ? kOut : kIn;
            for (uint32_t l : reg.cycle)
                for (int k = 0; k < 3; ++k)
                    if (ids[l] == gc[k]) corners.push_back({gi[k], status});
            tris.clear();
            earClip(p2, reg.cycle, tris);
            if (tris.size() >= 2) {
                RegionTris rt(p2, w, tris, reg.cycle);
                rt.improve();
            }
            for (const auto& tr : tris) pieces.push_back({{ids[tr[0]], ids[tr[1]], ids[tr[2]]}, parent, status});
        }
    }

    // Winding number of mesh s around point x (1 inside a closed mesh, 0 outside).
    double winding(int s, const dvec3& x) const {
        const Mesh& m = *M[s];
        std::mutex lock;
        double total = 0.0;
        poolFor(m.triangleCount(), [&](size_t b, size_t e) {
            double sum = 0.0;
            for (size_t i = b; i < e; ++i) {
                const glm::uvec3 tri = m.triangles[i];
                const dvec3 A = P[s][tri.x] - x, B = P[s][tri.y] - x, C = P[s][tri.z] - x;
                const double la = glm::length(A), lb = glm::length(B), lc = glm::length(C);
                const double num = glm::dot(A, glm::cross(B, C));
                const double den = la * lb * lc + glm::dot(A, B) * lc + glm::dot(B, C) * la + glm::dot(C, A) * lb;
                sum += 2.0 * std::atan2(num, den);
            }
            std::lock_guard<std::mutex> g(lock);
            total += sum;
        }, 65536);
        return total / (4.0 * 3.14159265358979323846);
    }

    // An output triangle that is a far triangle as it was (no clean-up changed it).
    bool keptFar(size_t t) const {
        const int s = outParent[t] < int64_t(nt[0]) ? 0 : 1;
        const uint32_t pt = uint32_t(s == 0 ? outParent[t] : outParent[t] - int64_t(nt[0]));
        if (far[s].empty() || !far[s][pt]) return false;
        const glm::uvec3 o = M[s]->triangles[pt];
        std::array<uint32_t, 3> c = {canon(base(s) + o.x), canon(base(s) + o.y), canon(base(s) + o.z)};
        if (s == 1 && cutsTri(pt)) std::swap(c[1], c[2]);
        return outTris[t] == c;
    }

    // The result is closed and manifold: every directed side once, with its twin once. With far triangles (both inputs
    // closed), only around the rest: a far triangle kept as it was has its twins as the input had them, except where
    // it meets the rest (both ends on a triangle of the rest), and those sides are counted with the rest.
    bool closedResult() const {
        if (far[0].empty() && far[1].empty())
            return closedTriangles(outTris.size(), [&](size_t t) { return outTris[t]; });
        std::vector<uint8_t> kept(outTris.size());
        std::atomic<size_t> restCount{0};
        poolFor(outTris.size(), [&](size_t b, size_t e) {
            size_t mine = 0;
            for (size_t t = b; t < e; ++t) mine += (kept[t] = keptFar(t)) ? 0 : 1;
            restCount += mine;
        }, 1 << 15);
        const size_t rest = restCount;
        if (rest == 0) return !outTris.empty();
        if (rest * 4 > outTris.size()) // (most of it: the linear check is quicker than tables)
            return closedTriangles(outTris.size(), [&](size_t t) { return outTris[t]; });
        std::vector<uint8_t> restId(size_t(firstPoint()) + pts.size(), 0);
        for (size_t t = 0; t < outTris.size(); ++t)
            if (!kept[t])
                for (uint32_t g : outTris[t]) restId[g] = 1;
        std::vector<uint64_t> sides;
        std::mutex sidesLock;
        poolFor(outTris.size(), [&](size_t b, size_t e) {
            std::vector<uint64_t> mine;
            for (size_t t = b; t < e; ++t)
                for (int i = 0; i < 3; ++i) {
                    const uint32_t a = outTris[t][size_t(i)], c = outTris[t][size_t(i + 1) % 3];
                    if (!kept[t] || (restId[a] && restId[c])) mine.push_back((uint64_t(a) << 32) | c);
                }
            std::lock_guard<std::mutex> g(sidesLock);
            sides.insert(sides.end(), mine.begin(), mine.end());
        }, 1 << 15);
        std::sort(sides.begin(), sides.end());
        for (size_t i = 0; i < sides.size(); ++i) {
            if (i + 1 < sides.size() && sides[i + 1] == sides[i]) return false; // (a side twice)
            if (!std::binary_search(sides.begin(), sides.end(), (sides[i] << 32) | (sides[i] >> 32))) return false;
        }
        return true;
    }

    // One attempt with the current decision coordinates; false when degenerate (or `error` is set).
    bool run() {
        degenerate = false;
        merged = false;
        alias.clear();
        pts.clear();
        outTris.clear();
        outParent.clear();
        seam.clear();
        cutTriangles = 0;
        // Candidate pairs: triangle boxes that touch.
        // (Only b's triangles in a's box go into the tree: where the operands are apart, nothing is looked up.)
        Box allB, allA;
        {
            std::mutex boxLock;
            poolFor(P[0].size(), [&](size_t b, size_t e) {
                Box mine;
                for (size_t v = b; v < e; ++v) mine.add(P[0][v]);
                std::lock_guard<std::mutex> g(boxLock);
                allA.add(mine.lo);
                allA.add(mine.hi);
            }, 1 << 16);
        }
        for (const dvec3& p : P[1]) allB.add(p);
        const double size = std::max({allA.hi.x - allA.lo.x, allA.hi.y - allA.lo.y, allA.hi.z - allA.lo.z,
                                      allB.hi.x - allB.lo.x, allB.hi.y - allB.lo.y, allB.hi.z - allB.lo.z, 1e-30});
        const double pad = 1e-9 * size;
        for (int s = 0; s < 2; ++s) {
            far[s].assign(region ? nt[s] : 0, 0);
            if (!region) continue;
            // The other mesh's pieces' boxes (a set of cutters side by side is a piece each; out of every box = outside).
            const int o = 1 - s;
            std::vector<Box> pieces;
            if (o == 1) {
                std::vector<uint32_t> up(nv[1]);
                std::iota(up.begin(), up.end(), 0u);
                auto root = [&](uint32_t x) {
                    while (up[x] != x) x = up[x] = up[up[x]];
                    return x;
                };
                for (const glm::uvec3& tri : M[1]->triangles) {
                    up[root(tri.x)] = root(tri.y);
                    up[root(tri.y)] = root(tri.z);
                }
                std::unordered_map<uint32_t, size_t> slot;
                for (uint32_t v = 0; v < nv[1]; ++v) {
                    const auto [it, fresh] = slot.emplace(root(v), pieces.size());
                    if (fresh) pieces.push_back(Box());
                    pieces[it->second].add(P[1][v]);
                }
            } else {
                pieces.push_back(allA);
            }
            for (Box& b : pieces) {
                b.lo -= dvec3(1e-6 * size);
                b.hi += dvec3(1e-6 * size);
            }
            TriTree near;
            near.build(pieces);
            poolFor(nt[s], [&](size_t b, size_t e) {
                for (size_t t = b; t < e; ++t) {
                    const glm::uvec3 tri = M[s]->triangles[t];
                    Box q;
                    for (uint32_t v : {tri.x, tri.y, tri.z}) q.add(P[s][v]);
                    bool hit = false;
                    near.query(q, [&](uint32_t) { hit = true; });
                    far[s][t] = !hit;
                }
            }, 16384);
        }
        Box nearA = allA;
        nearA.lo -= dvec3(2.0 * pad);
        nearA.hi += dvec3(2.0 * pad);
        std::vector<Box> boxesB;
        std::vector<uint32_t> treeTri;
        for (uint32_t t = 0; t < nt[1]; ++t) {
            const glm::uvec3 tri = M[1]->triangles[t];
            Box b;
            for (uint32_t v : {tri.x, tri.y, tri.z}) b.add(P[1][v]);
            b.lo -= dvec3(pad);
            b.hi += dvec3(pad);
            if (!b.overlaps(nearA)) continue;
            boxesB.push_back(b);
            treeTri.push_back(t);
        }
        allB = Box();
        for (const Box& b : boxesB) {
            allB.add(b.lo);
            allB.add(b.hi);
        }
        trace()("setup");
        TriTree tree;
        tree.build(boxesB);
        trace()("tree");
        struct PairOut {
            uint32_t ta, tb;
            XPt x[2];
        };
        std::mutex lock;
        std::vector<PairOut> pairs;
        poolFor(nt[0], [&](size_t b, size_t e) {
            std::vector<PairOut> mine;
            for (size_t t = b; t < e && !degenerate; ++t) {
                if (!far[0].empty() && far[0][t]) continue; // (out of every piece's box: crosses nothing)
                const glm::uvec3 tri = M[0]->triangles[t];
                Box q;
                for (uint32_t v : {tri.x, tri.y, tri.z}) q.add(P[0][v]);
                if (!q.overlaps(allB)) continue;
                tree.query(q, [&](uint32_t leaf) {
                    const uint32_t tb = treeTri[leaf];
                    PairOut po;
                    if (pairPoints(uint32_t(t), tb, po.x) == 2) {
                        po.ta = uint32_t(t);
                        po.tb = tb;
                        mine.push_back(po);
                    }
                });
            }
            std::lock_guard<std::mutex> g(lock);
            pairs.insert(pairs.end(), mine.begin(), mine.end());
        }, 8192);
        trace()("pairs");
        if (degenerate) return false;
        // Point ids, then each triangle's segments (sorted by triangle: deterministic whatever the threads did).
        std::sort(pairs.begin(), pairs.end(), [](const PairOut& p, const PairOut& q) {
            return p.ta != q.ta ? p.ta < q.ta : p.tb < q.tb;
        });
        std::unordered_map<XKey, uint32_t, XKeyHash> ids;
        ids.reserve(pairs.size() * 2);
        auto idOf = [&](const XPt& x) {
            auto [it, fresh] = ids.emplace(x.key, firstPoint() + uint32_t(pts.size()));
            if (fresh) pts.push_back(x);
            return it->second;
        };
        std::vector<std::pair<uint32_t, Seg>> segA, segB;
        segA.reserve(pairs.size());
        segB.reserve(pairs.size());
        std::vector<std::array<uint32_t, 2>> ends(pairs.size());
        for (size_t i = 0; i < pairs.size(); ++i) {
            ends[i] = {idOf(pairs[i].x[0]), idOf(pairs[i].x[1])};
            if (ends[i][0] == ends[i][1]) {
                degenerate = true;
                return false;
            }
        }
        snapPoints();
        // (A segment whose two ends are one vertex has vanished, but its triangle still splits its edges at the ends.)
        for (size_t i = 0; i < pairs.size(); ++i) {
            segA.push_back({pairs[i].ta, {ends[i][0], ends[i][1], pairs[i].tb}});
            segB.push_back({pairs[i].tb, {ends[i][0], ends[i][1], pairs[i].ta}});
            if (ends[i][0] != ends[i][1]) seam.push_back({ends[i][0], ends[i][1]});
        }
        std::vector<std::pair<uint32_t, Seg>>* segsOf[2] = {&segA, &segB};
        trace()("points");
        std::stable_sort(segB.begin(), segB.end(), [](const auto& x, const auto& y) { return x.first < y.first; });
        // Split every triangle with segments (in parallel: each on its own).
        std::vector<int8_t> vstatus[2] = {std::vector<int8_t>(nv[0], kUnknown), std::vector<int8_t>(nv[1], kUnknown)};
        std::vector<uint8_t> split[2] = {std::vector<uint8_t>(nt[0], 0), std::vector<uint8_t>(nt[1], 0)};
        std::vector<Piece> pieces;
        bool conflict = false;
        for (int s = 0; s < 2; ++s) {
            const auto& list = *segsOf[s];
            std::vector<std::pair<size_t, size_t>> ranges; // [begin, end) per split triangle
            for (size_t i = 0; i < list.size();) {
                size_t j = i;
                while (j < list.size() && list[j].first == list[i].first) ++j;
                ranges.push_back({i, j});
                split[s][list[i].first] = 1;
                i = j;
            }
            cutTriangles += ranges.size();
            std::vector<Seg> flat(list.size());
            for (size_t i = 0; i < list.size(); ++i) flat[i] = list[i].second;
            std::vector<CornerStatus> corners;
            poolFor(ranges.size(), [&](size_t b, size_t e) {
                std::vector<Piece> myPieces;
                std::vector<CornerStatus> myCorners;
                for (size_t r = b; r < e && !degenerate && !selfCross; ++r)
                    splitTriangle(s, list[ranges[r].first].first, flat.data() + ranges[r].first,
                                  ranges[r].second - ranges[r].first, myPieces, myCorners);
                std::lock_guard<std::mutex> g(lock);
                pieces.insert(pieces.end(), myPieces.begin(), myPieces.end());
                corners.insert(corners.end(), myCorners.begin(), myCorners.end());
            }, 32);
            if (degenerate || selfCross) break;
            for (const CornerStatus& c : corners) {
                if (touch[s][c.vertex - base(s)]) continue; // (on the other surface: no side of its own)
                int8_t& st = vstatus[s][c.vertex - base(s)];
                if (st != kUnknown && st != c.status) conflict = true;
                st = c.status;
            }
        }
        if (selfCross) {
            error = "Boolean: one of the Parts runs through itself where they meet, so its inside isn't clear";
            return false;
        }
        if (degenerate) return false;
        if (conflict) return false; // (a nudge may settle it; if not, the caller reports it)
        trace()("split");
        // The side of every other vertex: spread along the edges no segment crosses, else the winding number.
        for (int s = 0; s < 2; ++s) {
            std::unordered_set<uint64_t> cutEdges;
            std::vector<uint8_t> onCut(nv[s], 0); // (only edges between two of these can be cut: no lookup elsewhere)
            for (const XPt& p : pts)
                if (p.key.side == s) {
                    cutEdges.insert(uint64_t(p.key.u) << 32 | p.key.v);
                    onCut[p.key.u] = onCut[p.key.v] = 1;
                }
            std::vector<uint32_t> parent(nv[s]);
            std::iota(parent.begin(), parent.end(), 0u);
            auto find = [&](uint32_t x) {
                while (parent[x] != x) x = parent[x] = parent[parent[x]];
                return x;
            };
            // (a far triangle's corners are out of the other mesh's box: outside it; its sides join nothing new)
            if (!far[s].empty())
                for (uint32_t t = 0; t < nt[s]; ++t)
                    if (far[s][t])
                        for (uint32_t v : {M[s]->triangles[t].x, M[s]->triangles[t].y, M[s]->triangles[t].z})
                            if (vstatus[s][v] == kUnknown) vstatus[s][v] = kOut;
            for (uint32_t t = 0; t < nt[s]; ++t)
                for (int i = 0; i < 3 && (far[s].empty() || !far[s][t]); ++i) {
                    const glm::uvec3 tri = M[s]->triangles[t];
                    const uint32_t u = std::min(tri[i], tri[(i + 1) % 3]), v = std::max(tri[i], tri[(i + 1) % 3]);
                    if (touch[s][u] || touch[s][v]) continue; // (a vertex on the other surface joins no side)
                    if (!(onCut[u] && onCut[v] && cutEdges.count(uint64_t(u) << 32 | v))) parent[find(u)] = find(v);
                }
            std::vector<int8_t> rootStatus(nv[s], kUnknown);
            for (uint32_t v = 0; v < nv[s]; ++v) {
                if (vstatus[s][v] == kUnknown) continue;
                int8_t& st = rootStatus[find(v)];
                if (st != kUnknown && st != vstatus[s][v]) return false;
                st = vstatus[s][v];
            }
            for (uint32_t v = 0; v < nv[s]; ++v) {
                // (a vertex on the other surface is a side of its own, read only by a triangle with every corner there:
                // its winding number, a pass over the other mesh, waits until one asks, sideOf)
                if (vstatus[s][v] != kUnknown || touch[s][v]) continue;
                int8_t& st = rootStatus[find(v)];
                if (st == kUnknown) st = winding(1 - s, P[s][v]) > 0.5 ? kIn : kOut;
                vstatus[s][v] = st;
            }
        }
        trace()("sides");
        auto sideOf = [&](int s, uint32_t v) {
            int8_t& st = vstatus[s][v];
            if (st == kUnknown) st = winding(1 - s, P[s][v]) > 0.5 ? kIn : kOut;
            return st;
        };
        // Keep what the operation wants: a outside b (Union, Subtract) or inside (Intersect); b outside a (Union) or
        // inside (Subtract, turned inside out; Intersect).
        const int8_t keepA = op == BooleanOp::Intersect ? kIn : kOut;
        // (a piece of b that cuts, cutsB, is kept inside a and turned inside out, as a Subtract's)
        auto keepB = [&](int64_t parent) {
            const uint32_t tb = uint32_t(parent - int64_t(nt[0]));
            return op == BooleanOp::Intersect || cutsTri(tb) ? kIn : kOut;
        };
        auto emit = [&](std::array<uint32_t, 3> tr, int64_t parent) {
            if (parent >= int64_t(nt[0]) && cutsTri(uint32_t(parent - int64_t(nt[0])))) std::swap(tr[1], tr[2]);
            outTris.push_back(tr);
            outParent.push_back(parent);
        };
        // (the side of its first corner that isn't on the other surface: a cone touching it at its tip is the cone's
        // side). Whole triangles in order, decided in parallel: a side still to be worked out (sideOf) first, here.
        for (int s = 0; s < 2; ++s) {
            auto corner = [&](uint32_t t) {
                const glm::uvec3 tri = M[s]->triangles[t];
                for (uint32_t c : {tri.x, tri.y, tri.z})
                    if (!touch[s][c]) return c;
                return tri.x;
            };
            for (uint32_t t = 0; t < nt[s]; ++t)
                if (!split[s][t] && (far[s].empty() || !far[s][t]) && vstatus[s][corner(t)] == kUnknown) sideOf(s, corner(t));
            std::vector<uint8_t> keep(nt[s]);
            poolFor(nt[s], [&](size_t b, size_t e) {
                for (size_t t = b; t < e; ++t)
                    keep[t] = !split[s][t] && vstatus[s][corner(uint32_t(t))] ==
                                                  (s == 0 ? keepA : keepB(int64_t(nt[0]) + int64_t(t)));
            }, 1 << 15);
            const size_t at = outTris.size();
            size_t count = 0;
            for (uint8_t k : keep) count += k;
            outTris.resize(at + count);
            outParent.resize(at + count);
            constexpr size_t kChunk = 1 << 15;
            std::vector<size_t> start((nt[s] + kChunk - 1) / kChunk + 1, at);
            for (size_t c = 0; c + 1 < start.size(); ++c) {
                size_t n = 0;
                for (size_t t = c * kChunk; t < std::min(size_t(nt[s]), (c + 1) * kChunk); ++t) n += keep[t];
                start[c + 1] = start[c] + n;
            }
            poolFor(start.size() - 1, [&](size_t b, size_t e) {
                for (size_t c = b; c < e; ++c) {
                    size_t o = start[c];
                    for (size_t t = c * kChunk; t < std::min(size_t(nt[s]), (c + 1) * kChunk); ++t) {
                        if (!keep[t]) continue;
                        const glm::uvec3 tri = M[s]->triangles[t];
                        std::array<uint32_t, 3> tr = {canon(base(s) + tri.x), canon(base(s) + tri.y), canon(base(s) + tri.z)};
                        const int64_t parent = s == 0 ? int64_t(t) : int64_t(nt[0]) + int64_t(t);
                        if (s == 1 && cutsTri(uint32_t(t))) std::swap(tr[1], tr[2]);
                        outTris[o] = tr;
                        outParent[o] = parent;
                        ++o;
                    }
                }
            }, 1);
        }
        std::sort(pieces.begin(), pieces.end(), [](const Piece& a, const Piece& b) {
            return a.parent != b.parent ? a.parent < b.parent : a.tri < b.tri;
        });
        for (const Piece& p : pieces) {
            const int ps = p.parent < int64_t(nt[0]) ? 0 : 1;
            int8_t status = p.status;
            if (status == kUnknown) { // split only along its edges: the side of its first corner off the other surface
                const glm::uvec3 tri = M[ps]->triangles[uint32_t(ps == 0 ? p.parent : p.parent - int64_t(nt[0]))];
                uint32_t sv = tri.x;
                for (uint32_t c : {tri.x, tri.y, tri.z})
                    if (!touch[ps][c]) {
                        sv = c;
                        break;
                    }
                status = sideOf(ps, sv);
            }
            if (status == (ps == 0 ? keepA : keepB(p.parent))) emit(p.tri, p.parent);
        }
        trace()("emit");
        return true;
    }
};

// The way each vertex is nudged (`way`, unit: the mean of its faces) can point against one of those faces: at a cone's rim the
// tall sides outweigh the base, so the rim went into the face the base lies on, and the base was decided the wrong way there
// (a skin without thickness was left of an Intersect). Such a vertex gets a way that goes forward for every face around it:
// each face's half-space in turn, until all hold. Where there is none (faces back to back), the mean stays.
void forwardForAll(const std::vector<glm::uvec3>& tris, const std::vector<dvec3>& at, std::vector<dvec3>& way) {
    constexpr double kLeast = 0.25, kWanted = 0.5, kLongest = 4.0;
    auto normalOf = [&](const glm::uvec3& t) {
        const dvec3 n = glm::cross(at[t.y] - at[t.x], at[t.z] - at[t.x]);
        const double l = glm::length(n);
        return l > 0 ? n / l : dvec3(0.0);
    };
    // The triangles `pick` takes, in their own order (the order decides the result's last digits).
    auto collect = [&](auto&& pick) {
        std::vector<uint32_t> all;
        std::mutex lock;
        poolFor(tris.size(), [&](size_t b, size_t e) {
            std::vector<uint32_t> mine;
            for (size_t t = b; t < e; ++t)
                if (pick(tris[t])) mine.push_back(uint32_t(t));
            std::lock_guard<std::mutex> g(lock);
            all.insert(all.end(), mine.begin(), mine.end());
        }, 1 << 15);
        std::sort(all.begin(), all.end());
        return all;
    };
    auto against = [&](const dvec3& n, uint32_t v) { return n != dvec3(0.0) && glm::dot(n, way[v]) < kLeast; };
    const std::vector<uint32_t> wrong = collect([&](const glm::uvec3& t) {
        const dvec3 n = normalOf(t);
        return against(n, t.x) || against(n, t.y) || against(n, t.z);
    });
    if (wrong.empty()) return;
    std::vector<uint8_t> marked(at.size(), 0);
    for (uint32_t t : wrong)
        for (int k = 0; k < 3; ++k)
            if (against(normalOf(tris[t]), tris[t][k])) marked[tris[t][k]] = 1;
    std::map<uint32_t, std::vector<dvec3>> around;
    for (uint32_t t : collect([&](const glm::uvec3& c) { return marked[c.x] || marked[c.y] || marked[c.z]; })) {
        const dvec3 n = normalOf(tris[t]);
        for (int k = 0; k < 3; ++k)
            if (marked[tris[t][k]] && n != dvec3(0.0)) around[tris[t][k]].push_back(n);
    }
    for (const auto& [v, normals] : around) {
        dvec3 d = way[v];
        bool all = false;
        for (int round = 0; round < 64 && !all; ++round) {
            all = true;
            for (const dvec3& n : normals)
                if (const double w = glm::dot(n, d); w < kWanted * 0.98) d += n * (kWanted - w), all = false;
        }
        if (all && glm::length(d) <= kLongest) way[v] = d;
    }
}

// Barycentric coordinates of x in triangle (a, b, c), in its plane.
dvec3 baryIn(const dvec3& x, const dvec3& a, const dvec3& b, const dvec3& c) {
    const dvec3 n = glm::cross(b - a, c - a);
    const double nn = glm::dot(n, n);
    if (!(nn > 0)) return {1.0 / 3, 1.0 / 3, 1.0 / 3};
    const double l0 = glm::dot(glm::cross(c - b, x - b), n) / nn, l1 = glm::dot(glm::cross(a - c, x - c), n) / nn;
    return {l0, l1, 1.0 - l0 - l1};
}

} // namespace

namespace {
bool exactBoolean(const Mesh& a, const Mesh& b, BooleanOp op, const std::vector<uint8_t>* cutsB, Mesh& out,
                  std::string& error, const BooleanOptions& options, BooleanInfo* info);
}

bool booleanExact(const Mesh& a, const Mesh& b, BooleanOp op, Mesh& out, std::string& error, const BooleanOptions& options,
                  BooleanInfo* info) {
    return exactBoolean(a, b, op, nullptr, out, error, options, info);
}

bool booleanAddCut(const Mesh& a, const Mesh& b, const std::vector<uint8_t>& cuts, Mesh& out, std::string& error,
                   const BooleanOptions& options, BooleanInfo* info) {
    if (cuts.size() != b.triangleCount()) {
        error = "Boolean: one mark per triangle of the second Part";
        return false;
    }
    return exactBoolean(a, b, BooleanOp::Union, &cuts, out, error, options, info);
}

namespace {
// A hash of a triangle's three corner positions (their float bits), the same whatever order the corners come in.
uint64_t cornersHash(const Mesh& m, size_t t) {
    uint64_t sum = 0;
    for (int k = 0; k < 3; ++k) {
        const glm::vec3& p = m.positions[m.triangles[t][k]];
        uint32_t bits[3];
        std::memcpy(bits, &p, 12);
        uint64_t x = (uint64_t(bits[0]) << 32 | bits[1]) * 0x9E3779B97F4A7C15ull ^ (uint64_t(bits[2]) + 0x632BE59BD9B4E019ull);
        x ^= x >> 30;
        x *= 0xBF58476D1CE4E5B9ull;
        x ^= x >> 27;
        x *= 0x94D049BB133111EBull;
        x ^= x >> 31;
        sum += x;
    }
    return sum | 1; // (never 0: that marks an unpaired triangle)
}

// After the blend rebuilt the triangles: the pairs (`before`: partners by the old triangle index) whose two triangles
// are both still there with the corners they had (`hashes`, by the old index, set for the paired ones) pair again. A
// triangle whose corners moved or changed has another hash and is a plain triangle.
void carryQuads(Mesh& m, const std::vector<uint32_t>& before, const std::vector<uint64_t>& hashes) {
    std::vector<std::pair<uint64_t, uint32_t>> sorted;
    for (size_t t = 0; t < before.size(); ++t)
        if (hashes[t] != 0) sorted.emplace_back(hashes[t], uint32_t(t));
    std::sort(sorted.begin(), sorted.end());
    std::vector<uint32_t> now(before.size(), Mesh::kNoQuad); // (old index -> the triangle now)
    poolFor(m.triangles.size(), [&](size_t b0, size_t e0) {
        for (size_t t = b0; t < e0; ++t) {
            const uint64_t h = cornersHash(m, t);
            auto it = std::lower_bound(sorted.begin(), sorted.end(), std::make_pair(h, uint32_t(0)));
            if (it == sorted.end() || it->first != h) continue;
            if (it + 1 != sorted.end() && (it + 1)->first == h) continue; // (two old triangles alike: no telling which)
            now[it->second] = uint32_t(t);
        }
    }, 1 << 14);
    std::vector<uint32_t> partners(m.triangles.size(), Mesh::kNoQuad);
    bool any = false;
    for (size_t t = 0; t < before.size(); ++t) {
        const uint32_t u = before[t];
        if (u == Mesh::kNoQuad || now[t] == Mesh::kNoQuad || now[u] == Mesh::kNoQuad) continue;
        partners[now[t]] = now[u];
        any = true;
    }
    if (any) m.quadPartners = std::move(partners);
}

bool exactBoolean(const Mesh& a, const Mesh& b, BooleanOp op, const std::vector<uint8_t>* cutsB, Mesh& out,
                  std::string& error, const BooleanOptions& options, BooleanInfo* info) {
    if (a.triangleCount() == 0 || b.triangleCount() == 0) {
        error = "Boolean: a Part is empty";
        return false;
    }
    trace() = Trace();
    const bool aClosed = options.firstClosed || closedMesh(a);
    if (!aClosed || !closedMesh(b)) {
        error = std::string("Boolean: ") + (!aClosed ? "the first" : "the second") +
                " Part isn't closed (it has open borders or edges shared by more than two faces). Close its holes or remesh it first";
        return false;
    }
    Solver s;
    s.M[0] = &a;
    s.M[1] = &b;
    s.op = op;
    s.region = options.region;
    s.cutsB = op == BooleanOp::Union ? cutsB : nullptr;
    for (int k = 0; k < 2; ++k) {
        const Mesh& m = k == 0 ? a : b;
        s.nv[k] = uint32_t(m.vertexCount());
        s.nt[k] = uint32_t(m.triangleCount());
        s.W[k].resize(m.vertexCount());
        poolFor(m.vertexCount(), [&](size_t b, size_t e) {
            for (size_t v = b; v < e; ++v) s.W[k][v] = dvec3(m.positions[v]);
        }, 1 << 16);
    }
    s.P[0].resize(s.W[0].size());
    poolFor(s.W[0].size(), [&](size_t b, size_t e) { std::copy(s.W[0].begin() + std::ptrdiff_t(b), s.W[0].begin() + std::ptrdiff_t(e), s.P[0].begin() + std::ptrdiff_t(b)); }, 1 << 16);
    trace()("closed+copy");
    AABB box = a.bounds();
    box.expand(b.bounds());
    const double extent = std::max(double(glm::length(box.extent())), 1e-12);
    std::mt19937 rng(20261111);
    bool ok = false, empty = false;
    int attempt = 0;
    // The nudge: `b` grown along its normals (Union, Subtract) or shrunk (Intersect) by a hair, so a face of `b` lying on
    // a face of `a` is decided the way the operation wants: a face on a face, facing the same way, ends up once (Union,
    // Intersect) or opens (a flush cutter's Subtract), facing each other the two merge (Union) or a Subtract keeps `a`'s.
    // Then, from the second try, a random translation (and from the fourth a tiny turn) for any coincidence left.
    std::vector<dvec3> grow(b.vertexCount(), dvec3(0.0));
    for (const glm::uvec3& t : b.triangles) {
        const dvec3 n = glm::cross(s.W[1][t.y] - s.W[1][t.x], s.W[1][t.z] - s.W[1][t.x]);
        grow[t.x] += n;
        grow[t.y] += n;
        grow[t.z] += n;
    }
    const double hair = (op == BooleanOp::Intersect ? -4e-7 : 4e-7) * extent;
    for (dvec3& g : grow) {
        const double l = glm::length(g);
        g = l > 0 ? g / l : dvec3(0.0);
    }
    forwardForAll(b.triangles, s.W[1], grow);
    for (dvec3& g : grow) g *= hair;
    // Runs as it always did (snap false) or with the touching crossings snapped (snapPoints). A hard error (an operand
    // that runs through itself) ends the run.
    std::string hardError;
    auto runPass = [&](bool snap) {
        s.snapTol = 1e-5 * extent;
        s.sameTol = 3e-7 * extent;
        s.snapping = snap;
        rng.seed(20261111);
        ok = false;
        for (attempt = 0; attempt < 8 && !ok; ++attempt) {
            s.P[1] = s.W[1];
            for (size_t v = 0; v < grow.size(); ++v) s.P[1][v] += grow[v];
            if (attempt > 0) {
                const double amp = 1e-9 * extent * std::pow(4.0, attempt);
                std::uniform_real_distribution<double> jitter(-1.0, 1.0);
                const dvec3 d(jitter(rng) * amp, jitter(rng) * amp, jitter(rng) * amp);
                const dvec3 axis = glm::normalize(dvec3(jitter(rng), jitter(rng), jitter(rng)) + dvec3(1e-9));
                const double angle = attempt >= 3 ? jitter(rng) * amp / extent : 0.0;
                const dvec3 c = dvec3(box.center());
                for (dvec3& p : s.P[1]) {
                    const dvec3 r = p - c;
                    p = c + r * std::cos(angle) + glm::cross(axis, r) * std::sin(angle) +
                        axis * glm::dot(axis, r) * (1.0 - std::cos(angle)) + d;
                }
            }
            s.error.clear();
            s.selfCross = false;
            if (!s.run()) {
                if (!s.error.empty()) {
                    hardError = s.error;
                    return;
                }
                continue;
            }
            if (s.outTris.empty()) {
                empty = true;
                return;
            }
            std::vector<uint8_t> touched;
            cleanSlivers(s.outTris, s.outParent, touched, [&](uint32_t g) { return s.outPos(g); },
                         [&](uint32_t t) { return !s.keptFar(t); });
            trace()("slivers");
            // A closed result is the check that the run held together; else try again with another nudge.
            if (s.closedResult()) ok = true;
            trace()("check");
        }
    };
    // Where inputs touch, the nudge leaves zero-area triangles (or fails); snapping the crossings that lie on a vertex or
    // on each other leaves none, or far fewer (kitbash bench: 1-6 where the plain run left 10-92, never more). So the
    // snapping run goes first and its closed result stands; where nothing touches it merges nothing and is the plain
    // run itself. Only when it fails (or snapping took a part away) does the plain run follow, and its answer stands.
    // One run where it used to take two or three: each reads both meshes whole, however small the place they touch.
    if (!options.cleanTouching) { // (the preview: the plain run, and the snapping one only where that fails)
        runPass(false);
        if (!ok && hardError.empty() && !empty) runPass(true);
    } else {
        runPass(true);
        if (s.merged && !(ok && hardError.empty() && !empty)) {
            hardError.clear();
            empty = false;
            runPass(false);
        }
    }
    if (!hardError.empty()) {
        error = hardError;
        return false;
    }
    if (info) {
        info->attempts = attempt;
        info->cutTriangles = s.cutTriangles;
        info->voxel = false;
    }
    if (empty) {
        error = op == BooleanOp::Intersect ? "Boolean: the Parts don't overlap, so Intersect leaves nothing"
                                           : "Boolean: that would leave nothing";
        return false;
    }
    if (!ok) {
        error = "Boolean: the Parts' surfaces meet too closely to cut cleanly (or one of them runs through itself)";
        return false;
    }

    // The mesh: every id the triangles use. Unwelded, mesh 1's triangles get their own copies of the seam points.
    const uint32_t first = s.firstPoint(), total = first + uint32_t(s.pts.size());
    // (vertices in the order the triangles first use them, each with the mesh of that triangle, as a serial scan would
    // number them: the result's order is part of what later steps, such as Quad Remesh, see. In parallel: each vertex's
    // first corner, then the first corners counted per block of triangles and numbered from those counts.)
    const size_t slots = size_t(total) * (options.weld ? 1 : 2);
    auto slotOf = [&](size_t t, int k) {
        const uint32_t g = s.outTris[t][size_t(k)];
        return !options.weld && s.outParent[t] >= int64_t(s.nt[0]) && g >= first ? size_t(total) + g : size_t(g);
    };
    const size_t nOut = s.outTris.size();
    std::unique_ptr<std::atomic<uint64_t>[]> firstUse(new std::atomic<uint64_t>[slots]);
    poolFor(slots, [&](size_t b, size_t e) {
        for (size_t i = b; i < e; ++i) firstUse[i].store(~uint64_t(0), std::memory_order_relaxed);
    }, 1 << 16);
    poolFor(nOut, [&](size_t b, size_t e) {
        for (size_t t = b; t < e; ++t)
            for (int k = 0; k < 3; ++k) {
                const uint64_t corner = uint64_t(t) * 3 + uint64_t(k);
                std::atomic<uint64_t>& f = firstUse[slotOf(t, k)];
                uint64_t seen = f.load(std::memory_order_relaxed);
                while (corner < seen && !f.compare_exchange_weak(seen, corner, std::memory_order_relaxed)) {}
            }
    }, 1 << 15);
    constexpr size_t kBlock = 1 << 14;
    const size_t blocks = (nOut + kBlock - 1) / kBlock;
    std::vector<size_t> startOf(blocks + 1, 0);
    poolFor(blocks, [&](size_t b, size_t e) {
        for (size_t c = b; c < e; ++c) {
            size_t n = 0;
            for (size_t t = c * kBlock; t < std::min(nOut, (c + 1) * kBlock); ++t)
                for (int k = 0; k < 3; ++k) n += firstUse[slotOf(t, k)].load(std::memory_order_relaxed) == uint64_t(t) * 3 + uint64_t(k);
            startOf[c + 1] = n;
        }
    }, 1);
    for (size_t c = 0; c < blocks; ++c) startOf[c + 1] += startOf[c];
    std::vector<uint32_t> remap(slots, ~0u);
    std::vector<std::pair<uint32_t, int>> used(startOf[blocks]); // (global id, the mesh whose triangle used it first)
    poolFor(blocks, [&](size_t b, size_t e) {
        for (size_t c = b; c < e; ++c) {
            size_t next = startOf[c];
            for (size_t t = c * kBlock; t < std::min(nOut, (c + 1) * kBlock); ++t)
                for (int k = 0; k < 3; ++k) {
                    const size_t slot = slotOf(t, k);
                    if (firstUse[slot].load(std::memory_order_relaxed) != uint64_t(t) * 3 + uint64_t(k)) continue;
                    remap[slot] = uint32_t(next);
                    used[next++] = {s.outTris[t][size_t(k)], s.outParent[t] < int64_t(s.nt[0]) ? 0 : 1};
                }
        }
    }, 1);
    firstUse.reset();
    Mesh m;
    m.triangles.resize(s.outTris.size());
    poolFor(s.outTris.size(), [&](size_t b, size_t e) {
        for (size_t t = b; t < e; ++t)
            for (int k = 0; k < 3; ++k) m.triangles[t][k] = remap[slotOf(t, k)];
    }, 1 << 15);
    const size_t nvOut = used.size();
    m.positions.resize(nvOut);
    poolFor(nvOut, [&](size_t b, size_t e) {
        for (size_t i = b; i < e; ++i) m.positions[i] = glm::vec3(s.outPos(used[i].first));
    }, 1 << 15);
    // Vertex paint: from the mesh the vertex lies on (a seam point: along the edge it is on).
    const bool colors = a.hasColors() || b.hasColors();
    if (colors) {
        m.colors.resize(nvOut);
        for (size_t i = 0; i < nvOut; ++i) {
            const uint32_t g = used[i].first;
            if (g < first) {
                const int side = g < s.nv[0] ? 0 : 1;
                m.colors[i] = s.M[side]->colorAt(g - s.base(side));
            } else {
                const XPt& x = s.pts[g - first];
                const Mesh& src = *s.M[x.key.side];
                m.colors[i] = glm::mix(src.colorAt(x.key.u), src.colorAt(x.key.v), float(x.lam));
            }
        }
    }
    const bool groups = a.hasFaceGroups() || b.hasFaceGroups();
    const bool uvs = a.hasUvs() || b.hasUvs();
    if (groups) m.facegroups.resize(m.triangles.size());
    if (uvs) m.uvs.assign(m.triangles.size() * 3, glm::vec2(0.0f));
    for (size_t t = 0; t < s.outTris.size(); ++t) {
        const int side = s.outParent[t] < int64_t(s.nt[0]) ? 0 : 1;
        const uint32_t pt = uint32_t(side == 0 ? s.outParent[t] : s.outParent[t] - int64_t(s.nt[0]));
        const Mesh& src = *s.M[side];
        if (groups) m.facegroups[t] = src.facegroupAt(pt);
        if (!uvs || !src.hasUvs()) continue;
        const glm::uvec3 st = src.triangles[pt];
        for (int k = 0; k < 3; ++k) {
            const uint32_t g = s.outTris[t][size_t(k)];
            dvec3 w(0.0);
            int corner = -1;
            for (int j = 0; j < 3; ++j)
                if (g == s.base(side) + st[j]) corner = j;
            if (corner >= 0) {
                w[corner] = 1.0;
            } else if (g >= first && s.pts[g - first].key.side == side) {
                const XPt& x = s.pts[g - first];
                for (int j = 0; j < 3; ++j) {
                    if (st[j] == x.key.u) w[j] += 1.0 - x.lam;
                    if (st[j] == x.key.v) w[j] += x.lam;
                }
            } else if (g >= first && s.pts[g - first].key.t == pt) {
                w = s.pts[g - first].bary;
            } else { // (a corner moved by the sliver clean-up)
                w = baryIn(s.outPos(g), s.W[side][st.x], s.W[side][st.y], s.W[side][st.z]);
            }
            glm::vec2 uv(0.0f);
            for (int j = 0; j < 3; ++j) uv += src.uvs[pt * 3 + size_t(j)] * float(w[j]);
            m.uvs[t * 3 + size_t(k)] = uv;
        }
    }
    trace()("attributes");
    // Quads: a triangle of an operand that came through whole (its own three corners) stays paired with its partner when
    // that came through whole too; the pieces of a cut triangle are plain triangles. (The exporters read these pairs.)
    if ((a.quadPartners.size() == s.nt[0] && !a.quadPartners.empty()) || (b.quadPartners.size() == s.nt[1] && !b.quadPartners.empty())) {
        constexpr uint32_t kNone = ~0u;
        std::vector<uint32_t> whole(size_t(s.nt[0]) + s.nt[1], kNone); // (per operand triangle: the output triangle that is it)
        poolFor(s.outTris.size(), [&](size_t b0, size_t e0) {
            for (size_t t = b0; t < e0; ++t) {
                const int side = s.outParent[t] < int64_t(s.nt[0]) ? 0 : 1;
                const Mesh& src = *s.M[side];
                if (src.quadPartners.size() != s.nt[side]) continue;
                const uint32_t pt = uint32_t(side == 0 ? s.outParent[t] : s.outParent[t] - int64_t(s.nt[0]));
                if (src.quadPartners[pt] == Mesh::kNoQuad) continue;
                const glm::uvec3 st = src.triangles[pt];
                const uint32_t o0 = s.base(side) + st.x, o1 = s.base(side) + st.y, o2 = s.base(side) + st.z;
                const std::array<uint32_t, 3>& g = s.outTris[t];
                auto own = [&](uint32_t v) { return v == o0 || v == o1 || v == o2; };
                if (own(g[0]) && own(g[1]) && own(g[2]) && g[0] != g[1] && g[1] != g[2] && g[0] != g[2])
                    whole[size_t(s.outParent[t])] = uint32_t(t);
            }
        }, 1 << 15);
        std::vector<uint32_t> partners(m.triangles.size(), Mesh::kNoQuad);
        std::atomic<bool> anyPair{false};
        poolFor(s.outTris.size(), [&](size_t b0, size_t e0) {
            bool mine = false;
            for (size_t t = b0; t < e0; ++t) {
                if (whole[size_t(s.outParent[t])] != uint32_t(t)) continue;
                const int side = s.outParent[t] < int64_t(s.nt[0]) ? 0 : 1;
                const uint32_t pt = uint32_t(side == 0 ? s.outParent[t] : s.outParent[t] - int64_t(s.nt[0]));
                const uint32_t u = s.M[side]->quadPartnerAt(pt);
                if (u == Mesh::kNoQuad) continue;
                const uint32_t o = whole[size_t(side == 0 ? u : size_t(s.nt[0]) + u)];
                if (o == kNone) continue;
                partners[t] = o;
                mine = true;
            }
            if (mine) anyPair.store(true, std::memory_order_relaxed);
        }, 1 << 15);
        const bool any = anyPair.load();
        if (any) m.quadPartners = std::move(partners);
        trace()("quads");
    }
    // A blend rebuilds the triangles near the seam; the quads away from it keep their corners where they were.
    std::vector<uint32_t> quadsBeforeBlend;
    std::vector<uint64_t> cornersBeforeBlend; // (per paired triangle: a hash of its corner positions)
    if (options.blend > 0.0 && m.hasQuads()) {
        quadsBeforeBlend = std::move(m.quadPartners);
        m.clearQuads();
        cornersBeforeBlend.assign(m.triangles.size(), 0);
        poolFor(m.triangles.size(), [&](size_t b0, size_t e0) {
            for (size_t t = b0; t < e0; ++t)
                if (quadsBeforeBlend[t] != Mesh::kNoQuad) cornersBeforeBlend[t] = cornersHash(m, t);
        }, 1 << 15);
    }
    if (options.blend > 0.0) {
        std::vector<std::array<glm::vec3, 2>> seam;
        seam.reserve(s.seam.size());
        for (const auto& sg : s.seam) seam.push_back({glm::vec3(s.outPos(sg[0])), glm::vec3(s.outPos(sg[1]))});
        std::vector<uint8_t> side(m.triangles.size());
        std::vector<uint32_t> parent(m.triangles.size());
        for (size_t t = 0; t < m.triangles.size(); ++t) {
            side[t] = s.outParent[t] < int64_t(s.nt[0]) ? 0 : 1;
            parent[t] = uint32_t(side[t] ? s.outParent[t] - int64_t(s.nt[0]) : s.outParent[t]);
        }
        BooleanBlendOptions bo;
        // (never more than the operands' bounding diagonal: a larger radius feels nothing more, and an inf or 1e30 from a
        // damaged project must not set the reach of every query)
        AABB both = a.bounds();
        both.expand(b.bounds());
        bo.radius = std::min(options.blend, double(glm::length(both.extent())));
        bo.segments = options.blendSegments;
        bo.relax = options.weld;
        bo.progress = options.progress;
        bo.cancel = options.cancel;
        BooleanBlendStats bs;
        if (!blendBooleanSeam(m, side, parent, a, b, op, seam, bo, &bs)) {
            if (info) info->cancelled = true;
            error = "Boolean cancelled";
            return false;
        }
        if (info) info->blendMoved = bs.moved;
        trace()("blend");
        if (!quadsBeforeBlend.empty()) carryQuads(m, quadsBeforeBlend, cornersBeforeBlend);
    }
    if (options.finish) {
        m.rebuildTopology();
        m.recomputeAllNormals();
        m.sanitizeAttributes();
    }
    trace()("topology");
    out = std::move(m);
    return true;
}

} // namespace

namespace {

// `grid` grown by whole cells (same cell size, lattice and origin offset) until it holds `box` with `padding` empty cells
// around it. Returns false when `box` already fits (`wide` untouched); a grown grid that would be too big (or `box` not a
// number) comes back empty. `shift`: the cells `grid`'s sample (0,0,0) lies from `wide`'s. (The counts are worked out in
// double before any cast to int: a damaged or huge box must not overflow them.)
bool widenedGrid(const VoxelGrid& grid, const AABB& box, int padding, VoxelGrid& wide, glm::ivec3& shift) {
    const glm::dvec3 hiEnd = glm::dvec3(grid.origin) + glm::dvec3(grid.dims - 1) * double(grid.cell);
    const double pad = (double(padding) + 1e-3) * double(grid.cell);
    glm::dvec3 lo, hi;
    for (int i = 0; i < 3; ++i) {
        lo[i] = std::ceil((double(grid.origin[i]) - (double(box.min[i]) - pad)) / double(grid.cell));
        hi[i] = std::ceil(((double(box.max[i]) + pad) - hiEnd[i]) / double(grid.cell));
        if (!(lo[i] < 1e8) || !(hi[i] < 1e8)) { // (too many cells, or a NaN)
            wide.dims = glm::ivec3(0);
            return true;
        }
        lo[i] = std::max(lo[i], 0.0);
        hi[i] = std::max(hi[i], 0.0);
    }
    if (lo == glm::dvec3(0.0) && hi == glm::dvec3(0.0)) return false;
    const glm::dvec3 dims = glm::dvec3(grid.dims) + lo + hi;
    if (dims.x * dims.y * dims.z > 400'000'000.0) {
        wide.dims = glm::ivec3(0);
        return true;
    }
    shift = glm::ivec3(lo);
    wide.dims = glm::ivec3(dims);
    wide.cell = grid.cell;
    wide.origin = grid.origin - glm::vec3(shift) * grid.cell;
    wide.values.clear();
    return true;
}

// The part of `field` (on `wide`) that lies on `grid`.
std::vector<float> cropField(const std::vector<float>& field, const VoxelGrid& wide, const VoxelGrid& grid, const glm::ivec3& shift) {
    std::vector<float> out(grid.size());
    for (int z = 0; z < grid.dims.z; ++z)
        for (int y = 0; y < grid.dims.y; ++y) {
            const float* src = &field[wide.index(shift.x, y + shift.y, z + shift.z)];
            std::copy(src, src + grid.dims.x, out.begin() + std::ptrdiff_t(grid.index(0, y, z)));
        }
    return out;
}

} // namespace

bool booleanVoxel(const Mesh& a, const Mesh& b, BooleanOp op, int resolution, Mesh& out, std::string& error, double blend) {
    if (a.triangleCount() == 0 || b.triangleCount() == 0) {
        error = "Boolean: a Part is empty";
        return false;
    }
    resolution = std::clamp(resolution, kVoxelResolutionMin, kVoxelDenseMax);
    AABB box = a.bounds();
    if (op == BooleanOp::Union) box.expand(b.bounds());
    VoxelGrid grid;
    if (!makeVoxelGrid(box, resolution, 4, grid)) {
        error = "Boolean: the voxel grid would be too big";
        return false;
    }
    // The blend in cells: the fields must be exact that far from the surfaces (capped at 8 cells: every triangle visits
    // the samples within the band, so a wide band costs time; the voxel path is the fallback, not the fillet's home).
    const float blendCells = blend > 0.0 ? std::min(float(blend / grid.cell), 8.0f) : 0.0f;
    std::vector<float> field[2];
    for (int k = 0; k < 2; ++k) {
        // An open operand (a neck, a cut) gets its borders capped first, as Voxel Remesh does.
        Mesh capped;
        const bool open = !closedMesh(k == 0 ? a : b);
        if (open) {
            capped.positions = (k == 0 ? a : b).positions;
            capped.triangles = (k == 0 ? a : b).triangles;
            CloseHolesOptions co;
            co.refine = false;
            co.newGroup = false;
            CloseHolesStats stats;
            std::string ignored;
            closeHoles(capped, co, stats, ignored);
        }
        const Mesh& m = open ? capped : (k == 0 ? a : b);
        // A Part that sticks out of the result grid (operand b of a Subtract or Intersect, which the grid fits to a) is
        // voxelized on a grid that holds it whole (same cells, shifted by whole cells), then cropped: on the result grid
        // its shell would be cut at the border, the outside would flood in through the cut and only a skin would stay solid.
        VoxelGrid wide;
        glm::ivec3 shift(0);
        const bool outside = widenedGrid(grid, m.bounds(), 4, wide, shift);
        if (outside && !wide.size()) {
            error = "Boolean: the voxel grid would be too big";
            return false;
        }
        const VoxelGrid& g = outside ? wide : grid;
        VoxelGrid shell = outside ? VoxelGrid{g.dims, g.origin, g.cell, {}} : g;
        if (outside) shell.values.assign(shell.size(), 0.0f);
        rasterizeMeshShell(m, shell);
        std::vector<uint8_t> solid = solidifyShell(shell, 0.5f, 1, true);
        // No inside (a sheet), or holes too big to close: the outside floods in and leaves little more than the shell.
        const double cells = std::abs(meshVolume(m)) / (double(grid.cell) * grid.cell * grid.cell);
        const size_t inside = size_t(std::count(solid.begin(), solid.end(), uint8_t(1)));
        if (open && (cells <= 64.0 || double(inside) < 0.5 * std::min(cells, double(solid.size())))) {
            error = std::string("Boolean: the ") + (k == 0 ? "first" : "second") +
                    " Part is open (a sheet, or holes too big to close), so it has no inside to combine. Close its holes first";
            return false;
        }
        field[k] = insideDistanceField(m, g, solid, 3.0f + blendCells);
        if (outside) field[k] = cropField(field[k], g, grid, shift);
    }
    std::vector<float>& f = field[0];
    for (size_t i = 0; i < f.size(); ++i) {
        const float x = f[i], y = field[1][i];
        // (positive inside: a Union is the smooth maximum, a cut or an overlap the smooth minimum)
        f[i] = op == BooleanOp::Union      ? -float(smoothMin(-x, -y, blendCells))
               : op == BooleanOp::Subtract ? float(smoothMin(x, -y, blendCells))
                                           : float(smoothMin(x, y, blendCells));
    }
    Mesh m = meshFromField(grid, f, 0.0f, 2);
    if (m.triangleCount() == 0) {
        error = op == BooleanOp::Intersect ? "Boolean: the Parts don't overlap, so Intersect leaves nothing"
                                           : "Boolean: that would leave nothing";
        return false;
    }
    out = std::move(m);
    return true;
}

bool booleanMeshes(const Mesh& a, const Mesh& b, BooleanOp op, Mesh& out, std::string& error, const BooleanOptions& options,
                   BooleanInfo* info) {
    BooleanInfo local;
    BooleanInfo& in = info ? *info : local;
    in = {};
    std::string why;
    if (booleanExact(a, b, op, out, why, options, &in)) return true;
    if (in.cancelled) { // (not a failure of the exact path: no voxel fallback)
        error = why;
        return false;
    }
    // Nothing left is an answer, not a failure of the exact path.
    if (!options.voxelFallback || why.find("leave") != std::string::npos) {
        error = why;
        return false;
    }
    if (!booleanVoxel(a, b, op, options.voxelResolution, out, error, options.blend)) {
        error += " (" + why + ")";
        return false;
    }
    in.voxel = true;
    in.exactError = why;
    return true;
}

} // namespace sf
