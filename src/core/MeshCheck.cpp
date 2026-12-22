// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/MeshCheck.h"

#include "core/CloseHoles.h"
#include "core/Commands.h"
#include "core/FaceGroups.h"
#include "core/Parallel.h"
#include "core/Uv.h"

#include <algorithm>
#include <cstring>
#include <atomic>
#include <cmath>
#include <mutex>
#include <numeric>
#include <sstream>
#include <unordered_map>
#include <unordered_set>

namespace sf {

namespace {

constexpr uint32_t kNone = ~0u;

bool degenerate(const glm::uvec3& t) { return t.x == t.y || t.y == t.z || t.x == t.z; }

// Does triangle t run a -> b (rather than b -> a)? (t has both.)
bool runs(const glm::uvec3& t, uint32_t a, uint32_t b) {
    return (t.x == a && t.y == b) || (t.y == a && t.z == b) || (t.z == a && t.x == b);
}

bool has(const glm::uvec3& t, uint32_t v) { return t.x == v || t.y == v || t.z == v; }

// The non-degenerate triangles around `a` that also use `b`, ascending, into `out`.
void edgeTriangles(const Mesh& mesh, uint32_t a, uint32_t b, std::vector<uint32_t>& out) {
    out.clear();
    for (uint32_t t : mesh.vertexTriangles(a))
        if (has(mesh.triangles[t], b) && !degenerate(mesh.triangles[t])) out.push_back(t);
    std::sort(out.begin(), out.end());
}

// Zero area: three distinct points (all but) in one line, the triangle's height under a millionth of its longest edge.
bool zeroArea(const Mesh& mesh, const glm::uvec3& t) {
    const glm::vec3 a = mesh.positions[t.x], b = mesh.positions[t.y], c = mesh.positions[t.z];
    const float longest = std::max({glm::dot(b - a, b - a), glm::dot(c - b, c - b), glm::dot(a - c, a - c)});
    const float cross = glm::length(glm::cross(b - a, c - a));
    return cross <= 1e-6f * longest;
}

// The triangle earlier than t on the same three points, either winding.
bool duplicateOfEarlier(const Mesh& mesh, uint32_t t) {
    const glm::uvec3 a = mesh.triangles[t];
    for (uint32_t u : mesh.vertexTriangles(a.x)) {
        if (u >= t) continue;
        const glm::uvec3 b = mesh.triangles[u];
        if (has(b, a.y) && has(b, a.z) && !degenerate(b)) return true;
    }
    return false;
}

struct UnionFind {
    std::vector<uint32_t> parent;
    explicit UnionFind(size_t n) : parent(n) { std::iota(parent.begin(), parent.end(), 0u); }
    uint32_t find(uint32_t v) {
        while (parent[v] != v) v = parent[v] = parent[parent[v]];
        return v;
    }
    void unite(uint32_t a, uint32_t b) { // the lower index is the root
        a = find(a), b = find(b);
        if (a != b) parent[std::max(a, b)] = std::min(a, b);
    }
};

// Does the ray from o along +x (tilted off the axes, so it misses edges and points) cross triangle tri?
bool crossesX(const Mesh& mesh, const glm::uvec3& tri, const glm::dvec3& o) {
    static const glm::dvec3 dir = glm::normalize(glm::dvec3(1.0, 0.0031415926, 0.0027182818));
    const glm::dvec3 a(mesh.positions[tri.x]), e1 = glm::dvec3(mesh.positions[tri.y]) - a,
        e2 = glm::dvec3(mesh.positions[tri.z]) - a;
    const glm::dvec3 p = glm::cross(dir, e2);
    const double det = glm::dot(e1, p);
    if (std::abs(det) < 1e-300) return false;
    const glm::dvec3 s = o - a;
    const double u = glm::dot(s, p) / det;
    if (u < 0.0 || u > 1.0) return false;
    const glm::dvec3 q = glm::cross(s, e1);
    const double v = glm::dot(dir, q) / det;
    return v >= 0.0 && u + v <= 1.0 && glm::dot(e2, q) / det > 0.0;
}

// Which triangles to flip so each piece is wound one way (its majority), and closed pieces face outward. A closed
// piece inside another keeps its majority either way: a hollow's wall faces into the hollow, an eye in a head out.
// `nestWork` (null: unlimited): a budget of box checks and ray tests for the containment step below; past it the
// remaining closed pieces keep their majority winding (not turned by their volume) and `nestSkipped` says so.
struct NestBudget {
    size_t work = SIZE_MAX;
    bool skipped = false;
};
std::vector<uint8_t> flipsNeeded(const Mesh& mesh, size_t& count, NestBudget* budget = nullptr) {
    const size_t nt = mesh.triangleCount();
    std::vector<uint8_t> flip(nt, 0), seen(nt, 0);
    std::vector<uint32_t> around;
    const glm::vec3 origin = mesh.bounds().valid() ? mesh.bounds().center() : glm::vec3(0.0f);
    struct Piece {
        std::vector<uint32_t> tris;
        bool closed = true, invert = false;
        double volume = 0.0; // as wound after the majority rule
        AABB box;
    };
    std::vector<Piece> pieces;
    count = 0;
    for (uint32_t seed = 0; seed < nt; ++seed) {
        if (seen[seed] || degenerate(mesh.triangles[seed]) || duplicateOfEarlier(mesh, seed)) continue;
        Piece pc;
        std::vector<uint32_t>& piece = pc.tris;
        piece.assign(1, seed);
        seen[seed] = 1;
        for (size_t i = 0; i < piece.size(); ++i) {
            const uint32_t t = piece[i];
            const glm::uvec3 tri = mesh.triangles[t];
            for (int k = 0; k < 3; ++k) {
                const uint32_t a = tri[k], b = tri[(k + 1) % 3];
                edgeTriangles(mesh, a, b, around);
                if (around.size() != 2) { // an open or non-manifold edge: no neighbour to agree with
                    pc.closed = false;
                    continue;
                }
                const uint32_t u = around[0] == t ? around[1] : around[0];
                if (seen[u]) continue;
                seen[u] = 1;
                // Consistent neighbours run the shared edge the other way: the same way means one of them is flipped.
                const bool sameWay = runs(mesh.triangles[u], a, b);
                flip[u] = uint8_t(flip[t] ^ (sameWay ? 1 : 0));
                piece.push_back(u);
            }
        }
        size_t ones = 0;
        for (uint32_t t : piece) ones += flip[t];
        pc.invert = ones * 2 > piece.size();
        if (pc.closed)
            for (uint32_t t : piece) {
                const glm::uvec3 tri = mesh.triangles[t];
                const glm::dvec3 a(mesh.positions[tri.x] - origin), b(mesh.positions[tri.y] - origin),
                    c(mesh.positions[tri.z] - origin);
                const double v = glm::dot(a, glm::cross(b, c));
                pc.volume += (flip[t] != 0) != pc.invert ? -v : v;
                for (int k = 0; k < 3; ++k) pc.box.expand(mesh.positions[tri[k]]);
            }
        pieces.push_back(std::move(pc));
    }
    // A closed piece is turned the right way out only when it isn't inside another (an even number of closed pieces
    // round it: a solid inside a hollow counts as outside). Only a piece wound inward (volume < 0) can change by it, so
    // the others never pay for the test; only pieces whose box holds it can be round it.
    size_t work = 0;
    const size_t limit = budget ? budget->work : SIZE_MAX;
    for (Piece& pc : pieces) {
        if (!pc.closed || pc.volume >= 0.0) continue;
        if (work > limit) {
            budget->skipped = true;
            break;
        }
        const glm::uvec3 tri = mesh.triangles[pc.tris[0]];
        const glm::dvec3 at = (glm::dvec3(mesh.positions[tri.x]) + glm::dvec3(mesh.positions[tri.y]) +
                               glm::dvec3(mesh.positions[tri.z])) / 3.0;
        const glm::vec3 p(at);
        size_t depth = 0;
        work += pieces.size();
        for (const Piece& other : pieces) {
            if (&other == &pc || !other.closed || glm::any(glm::lessThan(p, other.box.min)) ||
                glm::any(glm::greaterThan(p, other.box.max)))
                continue;
            size_t crossings = 0;
            for (uint32_t t : other.tris) crossings += crossesX(mesh, mesh.triangles[t], at);
            work += other.tris.size();
            depth += crossings % 2;
        }
        if (depth % 2 == 0) pc.invert = !pc.invert;
    }
    for (const Piece& pc : pieces)
        for (uint32_t t : pc.tris) {
            if (pc.invert) flip[t] ^= 1;
            count += flip[t];
        }
    return flip;
}

// The first two triangles of a non-manifold edge stay joined across it: the first and the first one after it wound
// the other way (a consistent pair), else the second.
std::pair<uint32_t, uint32_t> keptPair(const Mesh& mesh, uint32_t a, uint32_t b, const std::vector<uint32_t>& around) {
    const bool first = runs(mesh.triangles[around[0]], a, b);
    for (size_t i = 1; i < around.size(); ++i)
        if (runs(mesh.triangles[around[i]], a, b) != first) return {around[0], around[i]};
    return {around[0], around[1]};
}

// The triangles of a non-manifold edge a b in the pairs that stay joined across it, the kept pair first. Taken in
// order round the edge, each triangle wound b -> a pairs with the next one, which closes the solid between them
// (two solids touching along an edge come apart whole, neither opened). When the edge's triangles don't
// alternate that way (an odd count, a wall inside a solid, mixed windings), only the kept pair.
void edgePairs(const Mesh& mesh, uint32_t a, uint32_t b, const std::vector<uint32_t>& around,
               std::vector<std::pair<uint32_t, uint32_t>>& pairs) {
    pairs.clear();
    const glm::dvec3 pa(mesh.positions[a]), axis = glm::dvec3(mesh.positions[b]) - pa;
    const double len2 = glm::dot(axis, axis);
    if (around.size() % 2 == 0 && len2 > 0.0 && std::isfinite(len2)) {
        // Angles round a -> b (counter-clockwise looking down the axis), measured from the first triangle's side.
        auto side = [&](uint32_t t) {
            const glm::uvec3 tri = mesh.triangles[t];
            const uint32_t c = tri.x != a && tri.x != b ? tri.x : tri.y != a && tri.y != b ? tri.y : tri.z;
            const glm::dvec3 d = glm::dvec3(mesh.positions[c]) - pa;
            return d - axis * (glm::dot(d, axis) / len2);
        };
        const glm::dvec3 x = side(around[0]), y = glm::cross(axis, x) / std::sqrt(len2);
        std::vector<std::pair<double, uint32_t>> order;
        for (uint32_t t : around) {
            const glm::dvec3 d = side(t);
            order.push_back({std::atan2(glm::dot(d, y), glm::dot(d, x)), t});
        }
        std::sort(order.begin(), order.end());
        const size_t n = order.size();
        for (size_t start = 0; start < 2 && pairs.empty(); ++start) {
            for (size_t i = start; i < n + start; i += 2) {
                const uint32_t t = order[i % n].second, u = order[(i + 1) % n].second;
                if (runs(mesh.triangles[t], a, b) || !runs(mesh.triangles[u], a, b)) {
                    pairs.clear();
                    break;
                }
                pairs.push_back({t, u});
            }
        }
        if (!pairs.empty()) {
            const auto kept = keptPair(mesh, a, b, around); // the same kept pair as before when it is one of them
            for (auto& p : pairs)
                if (p.first == kept.first || p.second == kept.first) std::swap(p, pairs.front());
            return;
        }
    }
    pairs.push_back(keptPair(mesh, a, b, around));
}

Mesh withoutTriangles(const Mesh& mesh, const std::vector<uint8_t>& drop) {
    std::vector<uint8_t> keep(drop.size());
    for (size_t t = 0; t < drop.size(); ++t) keep[t] = !drop[t];
    return extractTriangles(mesh, keep);
}

// Every triangle's corners through `target`; those that collapse are dropped.
Mesh remapped(const Mesh& mesh, const std::vector<uint32_t>& target) {
    std::vector<glm::uvec3> corners(mesh.triangles);
    std::vector<uint8_t> keep(corners.size());
    for (size_t t = 0; t < corners.size(); ++t) {
        for (int k = 0; k < 3; ++k) corners[t][k] = target[corners[t][k]];
        keep[t] = !degenerate(corners[t]);
    }
    TriangleRebuild how;
    how.corners = &corners;
    return rebuildTriangles(mesh, keep, how);
}

// The triangles around a point (ascending: `ring`) and which of them are joined (`join`, over places in `ring`).
struct Fans {
    std::vector<uint32_t> ring;
    UnionFind join{0};
    uint32_t at(uint32_t t) const { return uint32_t(std::lower_bound(ring.begin(), ring.end(), t) - ring.begin()); }
    bool together(uint32_t t, uint32_t u) { return join.find(at(t)) == join.find(at(u)); }
};

// The triangles around v joined across its ordinary edges (two triangles) only.
Fans ordinaryFans(const Mesh& mesh, uint32_t v) {
    Fans f;
    for (uint32_t t : mesh.vertexTriangles(v))
        if (!degenerate(mesh.triangles[t])) f.ring.push_back(t);
    std::sort(f.ring.begin(), f.ring.end());
    f.join = UnionFind(f.ring.size());
    std::vector<uint32_t> around;
    for (uint32_t w : mesh.neighbors(v)) {
        edgeTriangles(mesh, v, w, around);
        if (around.size() == 2) f.join.unite(f.at(around[0]), f.at(around[1]));
    }
    return f;
}

// The pairs that stay joined across the non-manifold edge a b, chosen once for both its points: two triangles wound
// opposite ways that are one sheet already round a or round b (two solids touching along the edge each stay
// closed), else the pairs round the edge (edgePairs).
void sheetPairs(const Mesh& mesh, uint32_t a, uint32_t b, const std::vector<uint32_t>& around, Fans& fa, Fans& fb,
                std::vector<std::pair<uint32_t, uint32_t>>& pairs) {
    pairs.clear();
    std::vector<uint8_t> used(around.size(), 0);
    for (size_t i = 0; i < around.size(); ++i)
        for (size_t j = i + 1; j < around.size() && !used[i]; ++j) {
            const uint32_t t = around[i], u = around[j];
            if (used[j] || runs(mesh.triangles[t], a, b) == runs(mesh.triangles[u], a, b)) continue;
            if (fa.together(t, u) || fb.together(t, u)) {
                pairs.push_back({t, u});
                used[i] = used[j] = 1;
            }
        }
    if (pairs.empty()) edgePairs(mesh, a, b, around, pairs);
}

// Loosens what the fans couldn't: each triangle past the kept pair of an edge still shared by three or more gets its
// own copies of the edge's two points. (A fan can wrap round to the kept pair's through ordinary edges, as where a
// solid is pinched to an edge it is joined round at both ends: splitting a point leaves the edge shared.) Returns how
// many edges.
size_t detachExtras(Mesh& mesh) {
    const size_t nv = mesh.vertexCount();
    std::vector<glm::uvec3> corners(mesh.triangles);
    std::vector<uint32_t> source(nv), around;
    std::iota(source.begin(), source.end(), 0u);
    size_t n = 0;
    for (uint32_t a = 0; a < nv; ++a)
        for (uint32_t b : mesh.neighbors(a)) {
            if (b <= a) continue;
            edgeTriangles(mesh, a, b, around);
            if (around.size() < 3) continue;
            ++n;
            const auto [p, q] = keptPair(mesh, a, b, around);
            for (uint32_t t : around) { // (the fans already kept every pair they could; what is left takes no risks)
                if (t == p || t == q) continue;
                for (int k = 0; k < 3; ++k) {
                    const uint32_t v = mesh.triangles[t][k];
                    if ((v == a || v == b) && corners[t][k] == v) {
                        corners[t][k] = uint32_t(source.size());
                        source.push_back(v);
                    }
                }
            }
        }
    if (!n) return 0;
    TriangleRebuild how;
    how.corners = &corners;
    how.source = &source;
    mesh = rebuildTriangles(mesh, std::vector<uint8_t>(mesh.triangleCount(), 1), how);
    return n;
}

uint64_t mix(uint64_t x) { // splitmix64's finaliser
    x ^= x >> 30;
    x *= 0xbf58476d1ce4e5b9ull;
    x ^= x >> 27;
    x *= 0x94d049bb133111ebull;
    return x ^ (x >> 31);
}

} // namespace

std::vector<uint32_t> weldTargets(const Mesh& mesh, float distance, size_t* merged, bool maskedOnly) {
    const size_t nv = mesh.vertexCount();
    std::vector<uint32_t> target(nv);
    std::iota(target.begin(), target.end(), 0u);
    size_t n = 0;
    const AABB box = mesh.bounds();
    const bool masked = maskedOnly && mesh.hasMask();
    if (nv > 1 && box.valid() && (masked || !maskedOnly)) {
        // A grid of cells at least twice `distance` wide holding the kept points: a point's matches are in its cell
        // and, along each axis, at most the one neighbour on the side it is near (8 cells at most). Kept points are
        // over `distance` apart, so a cell holds only a few of them, whatever the distance.
        const float d = std::max(0.0f, std::isfinite(distance) ? distance : 0.0f);
        const float cell = std::max({2.0f * d, glm::length(box.extent()) * 1e-6f, 1e-30f});
        constexpr int kBits = 21, kMax = (1 << kBits) - 1;
        auto coord = [&](float v, float lo) { return std::clamp(int((v - lo) / cell), 0, kMax); };
        auto key = [](int x, int y, int z) { return (uint64_t(x) << (2 * kBits)) | (uint64_t(y) << kBits) | uint64_t(z); };
        size_t cap = 16;
        while (cap < nv * 2) cap <<= 1;
        std::vector<uint64_t> keys(cap, ~0ull);
        std::vector<uint32_t> head(cap, kNone), next(nv, kNone);
        auto slot = [&](uint64_t k) {
            size_t i = mix(k) & (cap - 1);
            while (keys[i] != ~0ull && keys[i] != k) i = (i + 1) & (cap - 1);
            return i;
        };
        const float d2 = d * d;
        for (uint32_t v = 0; v < nv; ++v) {
            const glm::vec3 p = mesh.positions[v];
            if (!std::isfinite(p.x) || !std::isfinite(p.y) || !std::isfinite(p.z)) continue; // stays, never matched
            if (masked && mesh.maskAt(v) < 0.5f) continue; // Masked only: an unmasked point stays, never matched
            const int cx = coord(p.x, box.min.x), cy = coord(p.y, box.min.y), cz = coord(p.z, box.min.z);
            // The neighbour cell each axis needs: -1 / +1 when p is within d of that face, else none (0).
            auto side = [&](float v, float lo, int c) {
                const float local = v - lo - float(c) * cell;
                return local <= d ? -1 : local >= cell - d ? 1 : 0;
            };
            const int sx = side(p.x, box.min.x, cx), sy = side(p.y, box.min.y, cy), sz = side(p.z, box.min.z, cz);
            uint32_t best = kNone;
            float bestD = d2;
            for (int dx = std::min(0, sx); dx <= std::max(0, sx); ++dx)
                for (int dy = std::min(0, sy); dy <= std::max(0, sy); ++dy)
                    for (int dz = std::min(0, sz); dz <= std::max(0, sz); ++dz) {
                        const int x = cx + dx, y = cy + dy, z = cz + dz;
                        if (x < 0 || y < 0 || z < 0 || x > kMax || y > kMax || z > kMax) continue;
                        const size_t i = slot(key(x, y, z));
                        for (uint32_t u = keys[i] == ~0ull ? kNone : head[i]; u != kNone; u = next[u]) {
                            const glm::vec3 e = mesh.positions[u] - p;
                            const float dd = glm::dot(e, e);
                            if (dd < bestD || (dd == bestD && (best == kNone || u < best))) {
                                best = u;
                                bestD = dd;
                            }
                        }
                    }
            if (best != kNone) {
                target[v] = best;
                ++n;
                continue;
            }
            const uint64_t k = key(cx, cy, cz);
            const size_t i = slot(k);
            keys[i] = k;
            next[v] = head[i];
            head[i] = v;
        }
    }
    if (merged) *merged = n;
    return target;
}

Mesh weldByDistance(const Mesh& mesh, float distance, size_t* merged, bool maskedOnly) {
    size_t n = 0;
    const std::vector<uint32_t> target = weldTargets(mesh, distance, &n, maskedOnly);
    if (merged) *merged = n;
    return n ? remapped(mesh, target) : mesh;
}

const char* meshIssueName(MeshIssue issue) {
    switch (issue) {
    case MeshIssue::NonManifold: return "non_manifold";
    case MeshIssue::Holes: return "holes";
    case MeshIssue::Duplicate: return "duplicate";
    case MeshIssue::Degenerate: return "degenerate";
    case MeshIssue::ZeroArea: return "zero_area";
    case MeshIssue::Flipped: return "flipped";
    case MeshIssue::Isolated: return "isolated";
    default: return "";
    }
}

bool parseMeshIssue(const std::string& name, MeshIssue& out) {
    for (int i = 0; i < kMeshIssueCount; ++i)
        if (name == meshIssueName(MeshIssue(i))) {
            out = MeshIssue(i);
            return true;
        }
    return false;
}

size_t MeshReport::total() const {
    size_t n = 0;
    for (size_t c : count) n += c;
    return n;
}

std::string MeshReport::summary() const {
    static const char* const what[kMeshIssueCount][2] = {
        {"non-manifold edge", "non-manifold edges"}, {"hole", "holes"},
        {"duplicate triangle", "duplicate triangles"}, {"degenerate triangle", "degenerate triangles"},
        {"zero-area triangle", "zero-area triangles"}, {"flipped triangle", "flipped triangles"},
        {"isolated point", "isolated points"}};
    std::string s;
    for (int i = 0; i < kMeshIssueCount; ++i) {
        if (!count[i]) continue;
        if (!s.empty()) s += ", ";
        s += std::to_string(count[i]) + " " + what[i][count[i] == 1 ? 0 : 1];
    }
    return s.empty() ? "No problems found" : s;
}

MeshReport checkMesh(const Mesh& mesh) {
    MeshReport r;
    auto& c = r.count;
    const size_t nv = mesh.vertexCount(), nt = mesh.triangleCount();
    // The per-triangle and per-point counts in parallel chunks, each with its own tally.
    std::mutex lock;
    parallelFor(nt, [&](size_t begin, size_t end) {
        size_t degen = 0, dup = 0, zero = 0;
        for (size_t t = begin; t < end; ++t) {
            const glm::uvec3 tri = mesh.triangles[t];
            if (degenerate(tri)) ++degen;
            else if (duplicateOfEarlier(mesh, uint32_t(t))) ++dup;
            else if (zeroArea(mesh, tri)) ++zero;
        }
        const std::lock_guard<std::mutex> hold(lock);
        c[int(MeshIssue::Degenerate)] += degen;
        c[int(MeshIssue::Duplicate)] += dup;
        c[int(MeshIssue::ZeroArea)] += zero;
    });
    // Edges: non-manifold ones counted, open ones (one triangle) gathered to count the loops they form.
    std::vector<std::pair<uint32_t, uint32_t>> open;
    parallelFor(nv, [&](size_t begin, size_t end) {
        size_t isolated = 0, nonManifold = 0;
        std::vector<uint32_t> around;
        std::vector<std::pair<uint32_t, uint32_t>> edges;
        for (size_t a = begin; a < end; ++a) {
            if (mesh.vertexTriangles(uint32_t(a)).size() == 0) {
                ++isolated;
                continue;
            }
            for (uint32_t b : mesh.neighbors(uint32_t(a))) {
                if (b <= a) continue;
                edgeTriangles(mesh, uint32_t(a), b, around);
                if (around.size() >= 3) ++nonManifold;
                else if (around.size() == 1) edges.push_back({uint32_t(a), b});
            }
        }
        const std::lock_guard<std::mutex> hold(lock);
        c[int(MeshIssue::Isolated)] += isolated;
        c[int(MeshIssue::NonManifold)] += nonManifold;
        open.insert(open.end(), edges.begin(), edges.end());
    });
    // Holes: the connected sets of open edges (two loops touching at one point count as one).
    if (!open.empty()) {
        std::vector<uint32_t> points;
        points.reserve(open.size() * 2);
        for (const auto& [a, b] : open) points.insert(points.end(), {a, b});
        std::sort(points.begin(), points.end());
        points.erase(std::unique(points.begin(), points.end()), points.end());
        auto index = [&](uint32_t v) { return uint32_t(std::lower_bound(points.begin(), points.end(), v) - points.begin()); };
        UnionFind loops(points.size());
        for (const auto& [a, b] : open) loops.unite(index(a), index(b));
        size_t n = 0;
        for (uint32_t i = 0; i < points.size(); ++i) n += loops.find(i) == i;
        c[int(MeshIssue::Holes)] = n;
    }
    flipsNeeded(mesh, c[int(MeshIssue::Flipped)]);
    return r;
}


namespace {

uint64_t undirectedKey(uint32_t a, uint32_t b) { return a < b ? (uint64_t(a) << 32) | b : (uint64_t(b) << 32) | a; }

// The edges with one triangle (undirected), each as the directed edge of its triangle: a -> b, and which triangle.
struct OpenEdge {
    uint32_t a, b, tri;
};
std::vector<OpenEdge> openEdges(const Mesh& mesh) {
    std::unordered_map<uint64_t, std::pair<uint32_t, OpenEdge>> edges; // key -> count, first use
    edges.reserve(mesh.triangleCount() * 2);
    for (uint32_t t = 0; t < mesh.triangleCount(); ++t) {
        const glm::uvec3 tri = mesh.triangles[t];
        if (degenerate(tri)) continue;
        for (int k = 0; k < 3; ++k) {
            const uint32_t a = tri[k], b = tri[(k + 1) % 3];
            auto [it, fresh] = edges.try_emplace(undirectedKey(a, b), std::make_pair(0u, OpenEdge{a, b, t}));
            ++it->second.first;
        }
    }
    std::vector<OpenEdge> open;
    for (const auto& [key, e] : edges)
        if (e.first == 1) open.push_back(e.second);
    std::sort(open.begin(), open.end(), [](const OpenEdge& x, const OpenEdge& y) { return x.tri != y.tri ? x.tri < y.tri : x.a < y.a; });
    return open;
}

// Merges the points on open edges that sit on the same spot (a seam that came unwelded), or, with `tolerance` > 0, within that
// distance of each other (a crack a hair wide). Returns how many went.
size_t weldOpenPoints(Mesh& mesh, double tolerance = 0.0) {
    const std::vector<OpenEdge> open = openEdges(mesh);
    if (open.empty() || !mesh.bounds().valid()) return 0;
    const glm::vec3 ext = mesh.bounds().extent();
    const double diag = std::sqrt(double(glm::dot(ext, ext)));
    const double tol = tolerance > 0.0 ? tolerance : diag * 1e-6;
    if (!(tol > 0.0)) return 0;
    std::vector<uint32_t> points;
    for (const OpenEdge& e : open) points.insert(points.end(), {e.a, e.b});
    std::sort(points.begin(), points.end());
    points.erase(std::unique(points.begin(), points.end()), points.end());
    struct Key {
        int64_t x, y, z;
        bool operator==(const Key& o) const { return x == o.x && y == o.y && z == o.z; }
    };
    struct KeyHash {
        size_t operator()(const Key& k) const { return size_t(k.x * 73856093 ^ k.y * 19349663 ^ k.z * 83492791); }
    };
    std::unordered_map<Key, std::vector<uint32_t>, KeyHash> cells;
    auto cellOf = [&](const glm::vec3& p) { return Key{int64_t(std::floor(double(p.x) / tol)), int64_t(std::floor(double(p.y) / tol)), int64_t(std::floor(double(p.z) / tol))}; };
    std::vector<uint32_t> target(mesh.vertexCount());
    std::iota(target.begin(), target.end(), 0u);
    size_t merged = 0;
    for (uint32_t v : points) { // ascending: a point merges into the lowest one on its spot
        const Key c = cellOf(mesh.positions[v]);
        uint32_t into = v;
        for (int64_t dx = -1; dx <= 1 && into == v; ++dx)
            for (int64_t dy = -1; dy <= 1 && into == v; ++dy)
                for (int64_t dz = -1; dz <= 1 && into == v; ++dz) {
                    const auto it = cells.find(Key{c.x + dx, c.y + dy, c.z + dz});
                    if (it == cells.end()) continue;
                    for (uint32_t u : it->second)
                        if (glm::length(glm::dvec3(mesh.positions[u]) - glm::dvec3(mesh.positions[v])) <= tol) {
                            into = target[u];
                            break;
                        }
                }
        cells[c].push_back(v);
        if (into != v) {
            target[v] = into;
            ++merged;
        }
    }
    if (!merged) return 0;
    mesh = remapped(mesh, target);
    return merged;
}

// Loosened fins whose rim no cap can close: the copies of their edge's points on an open edge go back onto the point they were
// copied from (the same spot, bit for bit), so the fin sits on the edge again as the file had it and no crack shows along the
// surface. Only points on open edges move. Returns how many points went.
size_t rejoinLooseRims(Mesh& mesh) {
    const std::vector<OpenEdge> open = openEdges(mesh);
    if (open.empty()) return 0;
    std::vector<uint8_t> onOpen(mesh.vertexCount(), 0), used(mesh.vertexCount(), 0);
    for (const OpenEdge& e : open) onOpen[e.a] = onOpen[e.b] = 1;
    for (const glm::uvec3& t : mesh.triangles)
        for (int k = 0; k < 3; ++k) used[t[k]] = 1;
    struct Key {
        uint32_t x, y, z;
        bool operator==(const Key& o) const { return x == o.x && y == o.y && z == o.z; }
    };
    struct KeyHash {
        size_t operator()(const Key& k) const { return size_t(k.x * 73856093u ^ k.y * 19349663u ^ k.z * 83492791u); }
    };
    auto keyOf = [&](uint32_t v) {
        Key k;
        std::memcpy(&k, &mesh.positions[v], sizeof k);
        return k;
    };
    std::unordered_map<Key, std::vector<uint32_t>, KeyHash> spots; // spot -> the used points there (ascending)
    for (uint32_t v = 0; v < mesh.vertexCount(); ++v)
        if (used[v]) spots[keyOf(v)].push_back(v);
    // An open edge whose two points both have a twin on their spot, and the twins are the ends of an edge the Part has: it is a
    // copy of that edge (the fin was loosened from it), so its points go back to the twins. Any other open edge (a hole of the
    // file's own, a cap's rim) stays as it is.
    std::unordered_set<uint64_t> edges;
    for (const glm::uvec3& t : mesh.triangles)
        for (int k = 0; k < 3; ++k) edges.insert(undirectedKey(t[k], t[(k + 1) % 3]));
    UnionFind same(mesh.vertexCount());
    for (const OpenEdge& e : open) {
        bool joined = false;
        for (uint32_t ua : spots[keyOf(e.a)]) {
            if (ua == e.a) continue;
            for (uint32_t ub : spots[keyOf(e.b)])
                if (ub != e.b && ua != ub && edges.count(undirectedKey(ua, ub)) && !joined) {
                    same.unite(e.a, ua);
                    same.unite(e.b, ub);
                    joined = true;
                }
        }
    }
    std::vector<uint32_t> target(mesh.vertexCount());
    size_t merged = 0;
    for (uint32_t v = 0; v < mesh.vertexCount(); ++v) {
        target[v] = same.find(v);
        merged += target[v] != v;
    }
    if (!merged) return 0;
    mesh = remapped(mesh, target);
    return merged;
}

// Rotates triangle t's corners (and what is kept per corner) left by r.
void rotateTriangle(Mesh& m, uint32_t t, int r) {
    if (r == 0) return;
    glm::uvec3 c = m.triangles[t];
    for (int k = 0; k < 3; ++k) m.triangles[t][k] = c[(k + r) % 3];
    if (m.hasUvs()) {
        const glm::vec2 u[3] = {m.uvs[t * 3], m.uvs[t * 3 + 1], m.uvs[t * 3 + 2]};
        for (int k = 0; k < 3; ++k) m.uvs[t * 3 + size_t(k)] = u[(k + r) % 3];
    }
    if (m.hasUvFlags()) {
        const uint8_t f[3] = {m.uvFlags[t * 3], m.uvFlags[t * 3 + 1], m.uvFlags[t * 3 + 2]};
        for (int k = 0; k < 3; ++k) m.uvFlags[t * 3 + size_t(k)] = f[(k + r) % 3];
    }
    if (m.hasCreases()) {
        const float f[3] = {m.creases[t * 3], m.creases[t * 3 + 1], m.creases[t * 3 + 2]};
        for (int k = 0; k < 3; ++k) m.creases[t * 3 + size_t(k)] = f[(k + r) % 3];
    }
}

// Splits triangle t (rotated so its open edge is the first, a -> b, apex c) at the points `at` (parameters along a -> b,
// ascending, and the point ids) into a fan from c. The first piece stays t; the others are appended, with t's attributes.
void splitAtPoints(Mesh& m, uint32_t t, const std::vector<std::pair<double, uint32_t>>& at) {
    const glm::uvec3 tri = m.triangles[t];
    const uint32_t a = tri.x, b = tri.y, c = tri.z;
    const bool uvs = m.hasUvs(), flags = m.hasUvFlags(), creases = m.hasCreases();
    const glm::vec2 uvA = uvs ? m.uvs[t * 3] : glm::vec2(0.0f), uvB = uvs ? m.uvs[t * 3 + 1] : glm::vec2(0.0f),
                    uvC = uvs ? m.uvs[t * 3 + 2] : glm::vec2(0.0f);
    const uint8_t fl[3] = {flags ? m.uvFlags[t * 3] : uint8_t(0), flags ? m.uvFlags[t * 3 + 1] : uint8_t(0), flags ? m.uvFlags[t * 3 + 2] : uint8_t(0)};
    const float cr[3] = {creases ? m.creases[t * 3] : 0.0f, creases ? m.creases[t * 3 + 1] : 0.0f, creases ? m.creases[t * 3 + 2] : 0.0f};
    if (m.hasQuads() && m.quadPartners[t] < m.quadPartners.size()) m.quadPartners[m.quadPartners[t]] = Mesh::kNoQuad;
    const size_t k = at.size();
    for (size_t j = 0; j <= k; ++j) {
        const uint32_t p = j == 0 ? a : at[j - 1].second, q = j == k ? b : at[j].second;
        const double sp = j == 0 ? 0.0 : at[j - 1].first, sq = j == k ? 1.0 : at[j].first;
        uint32_t id = t;
        if (j == 0) {
            m.triangles[t] = {p, q, c};
        } else {
            id = uint32_t(m.triangles.size());
            m.triangles.push_back({p, q, c});
            const uint32_t from = t;
            if (m.hasFaceGroups()) m.facegroups.push_back(m.facegroups[from]);
            if (m.hasHidden()) m.hidden.push_back(m.hidden[from]);
            if (uvs) m.uvs.resize(size_t(id) * 3 + 3);
            if (flags) m.uvFlags.resize(size_t(id) * 3 + 3);
            if (creases) m.creases.resize(size_t(id) * 3 + 3);
        }
        if (m.hasQuads()) {
            if (id != t) m.quadPartners.push_back(Mesh::kNoQuad);
            else m.quadPartners[t] = Mesh::kNoQuad;
        }
        if (uvs) {
            m.uvs[size_t(id) * 3] = glm::mix(uvA, uvB, float(sp));
            m.uvs[size_t(id) * 3 + 1] = glm::mix(uvA, uvB, float(sq));
            m.uvs[size_t(id) * 3 + 2] = uvC;
        }
        if (flags) { // a seam stays on the edges that are the old ones; the pin stays on the old corners
            const bool first = j == 0, last = j == k;
            m.uvFlags[size_t(id) * 3] = uint8_t((fl[0] & kUvSeam) | (first ? fl[0] & kUvPin : 0));
            m.uvFlags[size_t(id) * 3 + 1] = uint8_t((last ? fl[1] & kUvSeam : 0) | (last ? fl[1] & kUvPin : 0));
            m.uvFlags[size_t(id) * 3 + 2] = uint8_t((first ? fl[2] & kUvSeam : 0) | (fl[2] & kUvPin));
        }
        if (creases) {
            m.creases[size_t(id) * 3] = cr[0];
            m.creases[size_t(id) * 3 + 1] = j == k ? cr[1] : 0.0f;
            m.creases[size_t(id) * 3 + 2] = j == 0 ? cr[2] : 0.0f;
        }
    }
}

// Sews T-junction cracks: an open edge a -> b with an open point m lying on it (the neighbour across the edge was split
// there, this triangle not) splits the triangle at m. Returns how many points it sewed in. A few passes, a triangle
// with two such edges taking one a pass. `relTol` is how far off the edge's line the point may sit, as a share of the edge (the
// default: a point on it; a few percent: the two sides of a crack made on a curved surface, whose points are on the surface, not on
// the chord).
size_t sewCracks(Mesh& mesh, double relTol = 2e-4) {
    size_t sewn = 0;
    for (int pass = 0; pass < 4; ++pass) {
        const std::vector<OpenEdge> open = openEdges(mesh);
        if (open.empty()) break;
        std::vector<uint32_t> points;
        double meanLen = 0.0;
        for (const OpenEdge& e : open) {
            points.insert(points.end(), {e.a, e.b});
            meanLen += double(glm::length(mesh.positions[e.a] - mesh.positions[e.b]));
        }
        meanLen /= double(open.size());
        if (!(meanLen > 0.0)) break;
        std::sort(points.begin(), points.end());
        points.erase(std::unique(points.begin(), points.end()), points.end());
        const double cell = meanLen;
        auto cellId = [&](double v) { return int64_t(std::floor(v / cell)); };
        struct Key {
            int64_t x, y, z;
            bool operator==(const Key& o) const { return x == o.x && y == o.y && z == o.z; }
        };
        struct KeyHash {
            size_t operator()(const Key& k) const { return size_t(k.x * 73856093 ^ k.y * 19349663 ^ k.z * 83492791); }
        };
        std::unordered_map<Key, std::vector<uint32_t>, KeyHash> grid;
        for (uint32_t v : points) {
            const glm::vec3 p = mesh.positions[v];
            grid[Key{cellId(p.x), cellId(p.y), cellId(p.z)}].push_back(v);
        }
        std::vector<uint8_t> touched(mesh.triangleCount(), 0);
        struct Job {
            uint32_t tri, a, b;
            std::vector<std::pair<double, uint32_t>> at;
        };
        std::vector<Job> jobs;
        for (const OpenEdge& e : open) {
            if (touched[e.tri]) continue;
            const glm::dvec3 pa(mesh.positions[e.a]), d = glm::dvec3(mesh.positions[e.b]) - pa;
            const double len2 = glm::dot(d, d);
            if (!(len2 > 0.0)) continue;
            const double len = std::sqrt(len2), tol = relTol * len;
            const glm::dvec3 lo = glm::min(pa, pa + d) - tol, hi = glm::max(pa, pa + d) + tol;
            const int64_t x0 = cellId(lo.x), x1 = cellId(hi.x), y0 = cellId(lo.y), y1 = cellId(hi.y), z0 = cellId(lo.z), z1 = cellId(hi.z);
            if ((x1 - x0 + 1) * (y1 - y0 + 1) * (z1 - z0 + 1) > 512) continue;
            Job job{e.tri, e.a, e.b, {}};
            for (int64_t x = x0; x <= x1; ++x)
                for (int64_t y = y0; y <= y1; ++y)
                    for (int64_t z = z0; z <= z1; ++z) {
                        const auto it = grid.find(Key{x, y, z});
                        if (it == grid.end()) continue;
                        for (uint32_t m : it->second) {
                            if (m == e.a || m == e.b) continue;
                            const glm::dvec3 r = glm::dvec3(mesh.positions[m]) - pa;
                            const double s = glm::dot(r, d) / len2;
                            if (s <= 1e-4 || s >= 1.0 - 1e-4) continue;
                            if (glm::length(r - d * s) > tol) continue;
                            job.at.push_back({s, m});
                        }
                    }
            if (job.at.empty()) continue;
            std::sort(job.at.begin(), job.at.end());
            job.at.erase(std::unique(job.at.begin(), job.at.end(), [](auto& p, auto& q) { return p.second == q.second; }), job.at.end());
            touched[e.tri] = 1;
            jobs.push_back(std::move(job));
        }
        if (jobs.empty()) break;
        for (Job& job : jobs) {
            const glm::uvec3 tri = mesh.triangles[job.tri];
            int r = 0;
            while (!(tri[r] == job.a && tri[(r + 1) % 3] == job.b)) ++r;
            rotateTriangle(mesh, job.tri, r);
            splitAtPoints(mesh, job.tri, job.at);
            sewn += job.at.size();
        }
        mesh.rebuildTopology();
    }
    return sewn;
}

// The triangles of the pieces that hold a triangle from `first` on (joined across edges with two triangles).
std::vector<uint8_t> piecesOf(const Mesh& mesh, size_t first) {
    std::vector<uint8_t> in(mesh.triangleCount(), 0);
    std::vector<uint32_t> queue, around;
    for (size_t t = first; t < mesh.triangleCount(); ++t) {
        in[t] = 1;
        queue.push_back(uint32_t(t));
    }
    for (size_t i = 0; i < queue.size(); ++i) {
        const glm::uvec3 tri = mesh.triangles[queue[i]];
        for (int k = 0; k < 3; ++k) {
            edgeTriangles(mesh, tri[k], tri[(k + 1) % 3], around);
            if (around.size() != 2) continue;
            for (uint32_t u : around)
                if (!in[u]) {
                    in[u] = 1;
                    queue.push_back(u);
                }
        }
    }
    return in;
}

} // namespace

bool fixHoles(const Mesh& mesh, Mesh& out, HoleFixStats& stats, const HoleFixOptions& options) {
    stats = {};
    const MeshReport first0 = checkMesh(mesh);
    stats.found = first0.count[int(MeshIssue::Holes)];
    stats.nonManifoldLeft = first0.count[int(MeshIssue::NonManifold)];
    if (!stats.found) return false;
    Mesh work = mesh;
    bool changed = false;
    // 0. Non-manifold edges (a scan's or a generated model's doubled skin): a hole whose rim runs along one is not a loop
    // a cap can follow. The Non-manifold fix loosens the extra triangles (nothing is deleted), then each piece is wound
    // one way again (the loosened fins come out with their own winding); the caps below then see simple rims.
    if (options.splitNonManifold && first0.count[int(MeshIssue::NonManifold)]) {
        Mesh w;
        size_t n = 0;
        if (fixMesh(work, MeshIssue::NonManifold, w, n) && n) {
            stats.split = n;
            stats.rewound = orientWinding(w);
            work = std::move(w);
            changed = true;
        }
    }
    // (A step that makes another kind of problem, a weld that folds triangles over each other, is not taken.)
    auto others = [](const Mesh& x) {
        const MeshReport r = checkMesh(x);
        return r.total() - r.count[int(MeshIssue::Holes)];
    };
    const size_t before = others(work);
    // 1. Doubled points on open edges (an unwelded seam).
    {
        Mesh w = work;
        if (const size_t n = weldOpenPoints(w); n && others(w) <= before) {
            work = std::move(w);
            stats.welded = n;
            changed = true;
        }
    }
    // 2. T-junction cracks.
    {
        Mesh w = work;
        if (const size_t n = sewCracks(w); n && others(w) <= others(work)) {
            work = std::move(w);
            stats.sewn = n;
            changed = true;
        }
    }
    // (Loose single triangles: nothing to cap, and a remesh would make a piece of each.)
    if (options.dropStray) {
        std::vector<uint8_t> openCount(work.triangleCount(), 0);
        for (const OpenEdge& e : openEdges(work)) ++openCount[e.tri];
        std::vector<uint8_t> strays(work.triangleCount(), 0);
        size_t n = 0;
        for (size_t t = 0; t < strays.size(); ++t) n += strays[t] = openCount[t] == 3;
        if (n) {
            work = withoutTriangles(work, strays);
            stats.stray = n;
            changed = true;
        }
    }
    // 3. Cap what is left, then drop the caps that land on other triangles or against their winding.
    Mesh m = work;
    CloseHolesStats capped;
    std::string error;
    const size_t first = m.triangleCount();
    CloseHolesOptions cap;
    cap.refine = options.refine;
    cap.newGroup = options.newGroup;
    cap.only = options.only;
    if (!closeHoles(m, cap, capped, error)) capped = {};
    const size_t added = m.triangleCount() - first;
    stats.loose = capped.loose; // (loose triangles: Fill Holes leaves them, their cap would only repeat them)
    std::vector<uint8_t> drop(m.triangleCount(), 0);
    size_t dropped = 0;
    if (added) {
        UnionFind caps(added);
        std::unordered_map<uint64_t, uint32_t> edgeCap;
        for (uint32_t i = 0; i < added; ++i) {
            const glm::uvec3 tri = m.triangles[first + i];
            for (int k = 0; k < 3; ++k) {
                const auto [it, fresh] = edgeCap.try_emplace(undirectedKey(tri[k], tri[(k + 1) % 3]), i);
                if (!fresh) caps.unite(it->second, i);
            }
        }
        std::vector<uint8_t> bad(added, 0);
        std::vector<uint32_t> around;
        for (uint32_t i = 0; i < added; ++i) {
            const uint32_t t = uint32_t(first + i);
            const glm::uvec3 tri = m.triangles[t];
            bool lands = degenerate(tri) || duplicateOfEarlier(m, t) || zeroArea(m, tri);
            for (int k = 0; k < 3 && !lands; ++k) {
                const uint32_t a = tri[k], b = tri[(k + 1) % 3];
                edgeTriangles(m, a, b, around);
                lands = around.size() >= 3;
                // wound against its neighbour (both run a -> b): a cap's rim runs the other way round the hole
                for (uint32_t u : around) lands = lands || (u != t && runs(m.triangles[u], a, b));
            }
            if (lands) bad[caps.find(i)] = 1;
        }
        for (uint32_t i = 0; i < added; ++i) {
            if (caps.find(i) == i) dropped += bad[i]; // (one per cap: its root)
            drop[first + i] = bad[caps.find(i)];
        }
        stats.loose += dropped;
        stats.closed = capped.filled > dropped ? capped.filled - dropped : 0;
        if (dropped) m = withoutTriangles(m, drop);
        if (stats.closed) changed = true;
    }
    // (Capping one of two loops that touch can leave the other as two: never more holes than before.)
    if (!changed) {
        stats.left = stats.found;
        stats.loose = std::min(stats.loose, stats.left);
        stats.other = stats.left - stats.loose;
        return false;
    }
    const size_t after = checkMesh(m).count[int(MeshIssue::Holes)];
    if (after >= stats.found && !stats.welded && !stats.sewn && !stats.stray && !stats.split) {
        stats.closed = 0;
        stats.left = stats.found;
        stats.loose = std::min(stats.loose, stats.left);
        stats.other = stats.left - stats.loose;
        return false;
    }
    // 4. A piece the caps closed may be wound inside out (an open piece has no inside): turn it outward.
    if (stats.closed && m.triangleCount() <= kOrientFullPassLimit) {
        size_t flips = 0;
        NestBudget budget;
        budget.work = kOrientNestWork;
        std::vector<uint8_t> flip = flipsNeeded(m, flips, &budget);
        if (flips) {
            // only the pieces that took a cap: the others are Find Problems > Flipped triangles' business
            const std::vector<uint8_t> mine = piecesOf(m, work.triangleCount());
            size_t n = 0;
            for (size_t t = 0; t < flip.size(); ++t) {
                flip[t] = uint8_t(flip[t] && mine[t]);
                n += flip[t];
            }
            if (n) {
                TriangleRebuild how;
                how.flip = &flip;
                m = rebuildTriangles(m, std::vector<uint8_t>(m.triangleCount(), 1), how);
                stats.turned = n;
            }
        }
    }
    // 5. A fin the split loosened and no cap could close would leave its open rim lying on the surface (a thin crack): it is joined
    // to its edge again, as the file had it. Then the winding once more (the caps joined pieces the split had wound on their own).
    if (stats.split) {
        Mesh joined = m;
        if (const size_t n = rejoinLooseRims(joined)) {
            joined.rebuildTopology();
            Mesh once; // (a fin lying on its host's triangles comes out as a repeat of them)
            size_t repeats = 0;
            if (fixMesh(joined, MeshIssue::Duplicate, once, repeats) && repeats) joined = std::move(once);
            stats.rejoined = n;
            m = std::move(joined);
        }
        stats.rewound += orientWinding(m);
    }
    const MeshReport now = checkMesh(m);
    stats.left = now.count[int(MeshIssue::Holes)];
    stats.nonManifoldLeft = now.count[int(MeshIssue::NonManifold)];
    if (stats.split) { // the fix without the split, when it leaves fewer holes (loosening fins opens their rims too)
        HoleFixOptions plain = options;
        plain.splitNonManifold = false;
        Mesh other;
        HoleFixStats otherStats;
        const bool took = fixHoles(mesh, other, otherStats, plain);
        // (holes and flipped triangles are what shows on the surface: a fin joined back can't always be wound with its host)
        const size_t flippedHere = now.count[int(MeshIssue::Flipped)];
        const size_t flippedPlain = checkMesh(took ? other : mesh).count[int(MeshIssue::Flipped)];
        if (otherStats.left + flippedPlain < stats.left + flippedHere) {
            stats = otherStats;
            if (took) out = std::move(other);
            return took;
        }
    }
    if (stats.loose > stats.left) stats.loose = stats.left;
    stats.other = stats.left - stats.loose;
    out = std::move(m);
    return true;
}

std::string holeFixSummary(const HoleFixStats& s) {
    auto plural = [](size_t n, const char* one, const char* many) { return std::to_string(n) + " " + (n == 1 ? one : many); };
    std::string msg;
    if (s.closed) msg = "Closed " + plural(s.closed, "hole", "holes");
    std::string extra;
    auto add = [&](const std::string& part) { extra += (extra.empty() ? "" : ", ") + part; };
    if (s.split) add("split " + plural(s.split, "non-manifold edge", "non-manifold edges") + " so their holes can be capped" +
                     (s.rewound ? ", turned " + plural(s.rewound, "triangle", "triangles") + " to match their neighbours" : std::string()));
    if (s.rejoined) add("left the fins no cap could close attached to their edges (" + plural(s.rejoined, "point", "points") + ")");
    if (s.sewn) add("sewed " + plural(s.sewn, "crack", "cracks"));
    if (s.welded) add("merged " + plural(s.welded, "doubled point", "doubled points"));
    if (s.stray) add("removed " + plural(s.stray, "loose triangle", "loose triangles"));
    if (s.turned) add("turned " + plural(s.turned, "triangle", "triangles") + " of closed pieces that were inside out");
    if (!extra.empty()) msg += (msg.empty() ? "Fixed: " : " (") + extra + (msg.empty() ? "" : ")");
    if (s.left) {
        std::string why;
        if (s.loose) why += plural(s.loose, "is the edge of a loose sheet or fin", "are the edges of loose sheets or fins") + " (a cap would lie on other triangles)";
        if (s.other)
            why += (why.empty() ? "" : "; ") +
                   (s.nonManifoldLeft ? plural(s.other, "runs", "run") + " along non-manifold edges or is not a closed loop (Fix non-manifold edges first)"
                                      : plural(s.other, "has", "have") + " a rim that is pinched or tangled, not one closed loop");
        msg += (msg.empty() ? "" : ". ") + plural(s.left, "hole", "holes") + " couldn't be closed" + (why.empty() ? "" : ": " + why);
        // (a torn or layered model: the sheets are the file's own; a Voxel Remesh builds one closed surface from them)
        if (s.loose) msg += ". Voxel Remesh turns a model made of loose sheets into one closed surface";
    }
    return msg;
}

bool hasOpenBoundary(const Mesh& mesh) {
    // As openEdges, without its map over the edges (15M of them on a 10M sculpt: seconds, on one thread, before every remesh): each
    // edge is looked at from its lower point, the points in parallel.
    const size_t nv = mesh.vertexCount();
    std::vector<uint32_t> off(nv + 1, 0);
    const auto each = [&](auto&& fn) {
        for (const glm::uvec3& tri : mesh.triangles)
            if (!degenerate(tri))
                for (int k = 0; k < 3; ++k) fn(std::min(tri[k], tri[(k + 1) % 3]), std::max(tri[k], tri[(k + 1) % 3]));
    };
    each([&](uint32_t a, uint32_t) { ++off[a + 1]; });
    for (size_t v = 0; v < nv; ++v) off[v + 1] += off[v];
    std::vector<uint32_t> ends(off[nv]);
    {
        std::vector<uint32_t> fill(off.begin(), off.end() - 1);
        each([&](uint32_t a, uint32_t b) { ends[fill[a]++] = b; });
    }
    std::atomic<bool> open{false};
    parallelFor(nv, [&](size_t first, size_t last) {
        for (size_t v = first; v < last && !open.load(std::memory_order_relaxed); ++v) {
            const auto b = ends.begin() + off[v], e = ends.begin() + off[v + 1];
            std::sort(b, e);
            for (auto i = b; i != e;) {
                const auto j = std::upper_bound(i, e, *i);
                if (j - i == 1) {
                    open = true;
                    break;
                }
                i = j;
            }
        }
    });
    return open;
}

size_t closeSeamsFirst(Mesh& mesh, size_t* sewn) {
    if (sewn) *sewn = 0;
    if (!hasOpenBoundary(mesh)) return 0;
    // (A step that makes another kind of problem, folded or doubled triangles, is not taken: as Fill Holes' own steps 1 and 2.)
    const auto others = [](const Mesh& x) {
        const MeshReport r = checkMesh(x);
        return r.total() - r.count[int(MeshIssue::Holes)];
    };
    size_t base = others(mesh), merged = 0;
    // 1. The same spot doubled along an edge, bit for bit.
    {
        Mesh w = mesh;
        if (const size_t n = weldOpenPoints(w); n && others(w) <= base) {
            mesh = std::move(w);
            merged += n;
        }
    }
    // 2. T-junction cracks: a point lying on a neighbour's edge, the triangle across not split there.
    if (hasOpenBoundary(mesh)) {
        Mesh w = mesh;
        if (const size_t n = sewCracks(w); n && others(w) <= base) {
            mesh = std::move(w);
            if (sewn) *sewn = n;
        }
    }
    // 2b. The same where the two sides sit on a curved surface: the lone point is on the surface, a hair off the chord of the
    // long edge across (a 128-around top on a 64-around bottom). Within 3% of that edge.
    if (hasOpenBoundary(mesh)) {
        Mesh w = mesh;
        const size_t before = openEdges(w).size();
        if (const size_t n = sewCracks(w, 0.03); n && openEdges(w).size() < before && others(w) <= base) {
            mesh = std::move(w);
            if (sewn) *sewn += n;
        }
    }
    // 3. A hairline gap along the seam: the points of open edges within a quarter of an open edge's median length of each other.
    if (const std::vector<OpenEdge> open = openEdges(mesh); !open.empty()) {
        std::vector<double> lengths;
        lengths.reserve(open.size());
        for (const OpenEdge& e : open) lengths.push_back(double(glm::length(mesh.positions[e.a] - mesh.positions[e.b])));
        std::nth_element(lengths.begin(), lengths.begin() + std::ptrdiff_t(lengths.size() / 2), lengths.end());
        Mesh w = mesh;
        const size_t before = open.size();
        if (const size_t n = weldOpenPoints(w, 0.25 * lengths[lengths.size() / 2]); n && openEdges(w).size() < before && others(w) <= base) {
            mesh = std::move(w);
            merged += n;
        }
    }
    return merged;
}

bool fixMesh(const Mesh& mesh, MeshIssue issue, Mesh& out, size_t& fixed) {
    const size_t nv = mesh.vertexCount(), nt = mesh.triangleCount();
    fixed = 0;
    switch (issue) {
    case MeshIssue::Degenerate:
    case MeshIssue::Duplicate: {
        std::vector<uint8_t> drop(nt, 0);
        for (uint32_t t = 0; t < nt; ++t) {
            const bool d = degenerate(mesh.triangles[t]);
            drop[t] = issue == MeshIssue::Degenerate ? d : !d && duplicateOfEarlier(mesh, t);
            fixed += drop[t];
        }
        if (!fixed) return false;
        out = withoutTriangles(mesh, drop);
        return true;
    }
    case MeshIssue::ZeroArea: {
        UnionFind points(nv);
        for (uint32_t t = 0; t < nt; ++t) {
            const glm::uvec3 tri = mesh.triangles[t];
            if (degenerate(tri) || duplicateOfEarlier(mesh, t) || !zeroArea(mesh, tri)) continue;
            int shortest = 0;
            float best = INFINITY;
            for (int k = 0; k < 3; ++k) {
                const glm::vec3 e = mesh.positions[tri[(k + 1) % 3]] - mesh.positions[tri[k]];
                if (glm::dot(e, e) < best) best = glm::dot(e, e), shortest = k;
            }
            points.unite(tri[shortest], tri[(shortest + 1) % 3]);
            ++fixed;
        }
        if (!fixed) return false;
        std::vector<uint32_t> target(nv);
        for (uint32_t v = 0; v < nv; ++v) target[v] = points.find(v);
        out = remapped(mesh, target);
        return true;
    }
    case MeshIssue::NonManifold: {
        // Around each point of a non-manifold edge, its triangles fall into fans joined across ordinary edges, then
        // across each non-manifold edge by the pairs chosen for it (sheetPairs, the same at both its points); every
        // fan past the first gets a copy of the point. What stays shared after that (a solid pinched to an edge at
        // both ends), detachExtras loosens.
        std::vector<uint32_t> around;
        std::vector<std::pair<uint32_t, uint32_t>> edges; // the non-manifold ones, a < b
        for (uint32_t a = 0; a < nv; ++a)
            for (uint32_t b : mesh.neighbors(a)) {
                if (b <= a) continue;
                edgeTriangles(mesh, a, b, around);
                if (around.size() >= 3) edges.push_back({a, b});
            }
        fixed = edges.size();
        if (!fixed) return false;
        // The fans through ordinary edges alone, per point of those edges.
        std::unordered_map<uint32_t, Fans> fans;
        for (const auto& [a, b] : edges)
            for (uint32_t v : {a, b})
                if (!fans.count(v)) fans.emplace(v, ordinaryFans(mesh, v));
        std::vector<glm::uvec3> corners(mesh.triangles);
        std::vector<uint32_t> source(nv);
        std::iota(source.begin(), source.end(), 0u);
        std::unordered_map<uint32_t, std::vector<std::pair<uint32_t, uint32_t>>> joins; // per point: ring places
        std::vector<std::pair<uint32_t, uint32_t>> pairs;
        for (const auto& [a, b] : edges) {
            edgeTriangles(mesh, a, b, around);
            Fans &fa = fans.at(a), &fb = fans.at(b);
            sheetPairs(mesh, a, b, around, fa, fb, pairs);
            for (const auto& [p, q] : pairs) {
                joins[a].push_back({fa.at(p), fa.at(q)});
                joins[b].push_back({fb.at(p), fb.at(q)});
            }
        }
        std::vector<uint32_t> fanOf;
        for (auto& [v, f] : fans) {
            for (const auto& [p, q] : joins[v]) f.join.unite(p, q);
            fanOf.assign(f.ring.size(), kNone); // fan root -> the id its triangles use for v
            for (size_t i = 0; i < f.ring.size(); ++i) {
                const uint32_t root = f.join.find(uint32_t(i));
                if (root == 0) continue; // the first fan keeps the point
                if (fanOf[root] == kNone) {
                    fanOf[root] = uint32_t(source.size());
                    source.push_back(v);
                }
                glm::uvec3& c = corners[f.ring[i]];
                for (int k = 0; k < 3; ++k)
                    if (mesh.triangles[f.ring[i]][k] == v) c[k] = fanOf[root];
            }
        }
        TriangleRebuild how;
        how.corners = &corners;
        how.source = &source;
        out = rebuildTriangles(mesh, std::vector<uint8_t>(nt, 1), how);
        detachExtras(out);
        return true;
    }
    case MeshIssue::Flipped: {
        const std::vector<uint8_t> flip = flipsNeeded(mesh, fixed);
        if (!fixed) return false;
        TriangleRebuild how;
        how.flip = &flip;
        out = rebuildTriangles(mesh, std::vector<uint8_t>(nt, 1), how);
        return true;
    }
    case MeshIssue::Isolated: {
        for (uint32_t v = 0; v < nv; ++v) fixed += mesh.vertexTriangles(v).size() == 0;
        if (!fixed) return false;
        out = extractTriangles(mesh, std::vector<uint8_t>(nt, 1));
        return true;
    }
    case MeshIssue::Holes: {
        HoleFixStats stats;
        HoleFixOptions options;
        options.splitNonManifold = true;
        if (!fixHoles(mesh, out, stats, options)) return false;
        fixed = stats.closed;
        return true;
    }
    default: return false;
    }
}

namespace {

// Fix all's order: deletions first (they clear what the others would trip on), the collapse, then the splits, the
// winding (it needs the fins loose) and the points left unused.
constexpr MeshIssue kFixAllOrder[] = {MeshIssue::Degenerate, MeshIssue::Duplicate,   MeshIssue::ZeroArea,
                                      MeshIssue::NonManifold, MeshIssue::Flipped, MeshIssue::Isolated};

size_t withoutHoles(const MeshReport& r) { return r.total() - r.count[int(MeshIssue::Holes)]; }

} // namespace

size_t countFlipped(const Mesh& mesh) {
    size_t n = 0;
    NestBudget budget; // (a hint and a recount, not a check: bounded like the import)
    budget.work = kOrientNestWork;
    if (mesh.triangleCount()) flipsNeeded(mesh, n, &budget);
    return n;
}

std::string flippedHint(size_t flipped) {
    if (!flipped) return {};
    return std::to_string(flipped) + (flipped == 1 ? " flipped triangle shows as a pit, not a hole" : " flipped triangles show as pits, not holes") +
           ": Find Problems > Flipped triangles > Fix turns the ones it can";
}

namespace {

// Is any directed edge used by two triangles the same way (two neighbours wound against each other, or a repeated triangle)?
// One parallel pass over the corners, no allocation: how a huge, already consistent mesh is told from a mixed one.
bool hasSameWayNeighbours(const Mesh& mesh) {
    std::atomic<bool> found{false};
    parallelFor(mesh.triangleCount(), [&](size_t begin, size_t end) {
        for (size_t t = begin; t < end && !found.load(std::memory_order_relaxed); ++t) {
            const glm::uvec3 tri = mesh.triangles[t];
            if (degenerate(tri)) continue;
            for (int k = 0; k < 3; ++k) {
                const uint32_t a = tri[k], b = tri[(k + 1) % 3];
                for (uint32_t u : mesh.vertexTriangles(a))
                    if (u != t && runs(mesh.triangles[u], a, b) && !degenerate(mesh.triangles[u])) {
                        found.store(true, std::memory_order_relaxed);
                        return;
                    }
            }
        }
    });
    return found.load();
}

} // namespace

size_t orientWinding(Mesh& mesh, size_t* left, OrientInfo* info) {
    size_t turned = 0;
    if (left) *left = 0;
    if (info) *info = {};
    if (mesh.triangleCount() == 0) return 0;
    // A huge mesh whose neighbours all agree is left alone (no pass over its pieces: a closed piece wound inside out
    // in a consistent file isn't turned either, to keep the import under a couple of seconds per 28 M triangles).
    if (mesh.triangleCount() > kOrientFullPassLimit && !hasSameWayNeighbours(mesh)) {
        if (info) info->quick = true;
        return 0;
    }
    NestBudget budget;
    budget.work = kOrientNestWork;
    const std::vector<uint8_t> flip = flipsNeeded(mesh, turned, &budget);
    if (info) info->nestSkipped = budget.skipped;
    if (!turned) return 0;
    // In place (unlike rebuildTriangles): the vertices stay as the file had them (order, unused points, creases).
    // Corners (x, y, z) become (x, z, y): corner attributes follow, and an edge's value (crease, seam) moves with
    // the edge: edge k runs corner k -> k+1, so new edges (x->z, z->y, y->x) are the old 2, 1, 0 reversed.
    const bool uvs = mesh.uvs.size() == mesh.triangleCount() * 3, creases = mesh.creases.size() == mesh.triangleCount() * 3,
               flags = mesh.uvFlags.size() == mesh.triangleCount() * 3;
    for (size_t t = 0; t < flip.size(); ++t) {
        if (!flip[t]) continue;
        std::swap(mesh.triangles[t].y, mesh.triangles[t].z);
        if (uvs) std::swap(mesh.uvs[t * 3 + 1], mesh.uvs[t * 3 + 2]);
        if (creases) std::swap(mesh.creases[t * 3], mesh.creases[t * 3 + 2]);
        if (flags) {
            uint8_t* f = &mesh.uvFlags[t * 3];
            const uint8_t seam[3] = {uint8_t(f[2] & kUvSeam), uint8_t(f[1] & kUvSeam), uint8_t(f[0] & kUvSeam)};
            const uint8_t pin[3] = {uint8_t(f[0] & kUvPin), uint8_t(f[2] & kUvPin), uint8_t(f[1] & kUvPin)};
            for (int k = 0; k < 3; ++k) f[k] = uint8_t(seam[k] | pin[k]);
        }
    }
    mesh.rebuildTopology();
    mesh.recomputeAllNormals();
    if (left && mesh.triangleCount() <= kOrientFullPassLimit) *left = countFlipped(mesh);
    return turned;
}

bool fixMeshAll(const Mesh& mesh, Mesh& out, MeshReport& fixed, MeshReport* left) {
    fixed = {};
    MeshReport now = checkMesh(mesh);
    Mesh best;
    const Mesh* m = &mesh;
    for (int pass = 0; pass < kMaxFixPasses && withoutHoles(now) > 0; ++pass) {
        Mesh cur;
        const Mesh* p = m;
        MeshReport did;
        for (MeshIssue issue : kFixAllOrder) {
            Mesh next;
            size_t n = 0;
            if (!fixMesh(*p, issue, next, n)) continue;
            cur = std::move(next);
            p = &cur;
            did.count[int(issue)] += n;
        }
        if (p == m) break; // nothing changed
        const MeshReport after = checkMesh(*p);
        if (withoutHoles(after) >= withoutHoles(now)) break; // no better: keep the last pass that was
        for (int i = 0; i < kMeshIssueCount; ++i) fixed.count[i] += did.count[i];
        best = std::move(cur);
        m = &best;
        now = after;
    }
    if (left) *left = now;
    if (m == &mesh) return false;
    out = std::move(best);
    return true;
}

std::string unfixedSummary(const MeshReport& left, bool holesSkipped) {
    std::string s;
    auto add = [&](const std::string& part) { s += (s.empty() ? "" : "; ") + part; };
    for (int i = 0; i < kMeshIssueCount; ++i) {
        const size_t n = left.count[i];
        if (!n) continue;
        MeshReport one;
        one.count[i] = n;
        const std::string what = one.summary();
        switch (MeshIssue(i)) {
        case MeshIssue::Holes:
            add(holesSkipped ? what + " left open (Fix all doesn't cap holes: a mesh can be open on purpose; use the "
                                      "Holes row's Fix)"
                             : what + " couldn't be capped (the edge of a loose sheet or fin, or flipped or "
                                      "non-manifold triangles along it: Fix all first, then delete or close what's "
                                      "left by hand)");
            break;
        case MeshIssue::Flipped:
            add(what + " couldn't be turned (a one-sided, twisted piece can't be wound one way everywhere)");
            break;
        default: add(what + " couldn't be fixed (each fix brings them back: they need work by hand)"); break;
        }
    }
    return s;
}

void registerMeshCheckCommands(CommandRegistry& reg) {
    using T = ParamSpec::Type;

    reg.add({"weld_points",
             "Merge by distance: merge the points of the active Part closer than a distance (one undo step). "
             "Triangles that collapse are removed; each merged point takes the kept one's position and attributes.",
             {{"distance", T::Number, "Largest distance between points that merge, in scene units (0 = only "
                                      "points exactly on top of each other).", true},
              {"preview", T::Bool, "Only count the points that would merge; change nothing.", false},
              {"masked_only", T::Bool, "Only masked points merge (with each other); default false.", false}},
             [](Document& doc, const Args& a) -> CommandResult {
                 const double d = argNumber(a, "distance", 0.0);
                 if (!(d >= 0.0) || !std::isfinite(d)) return {false, "distance must be 0 or more"};
                 if (doc.mesh.vertexCount() == 0) return {false, "The mesh is empty"};
                 size_t n = 0;
                 const bool maskedOnly = argBool(a, "masked_only", false);
                 if (argBool(a, "preview", false)) {
                     weldTargets(doc.mesh, float(d), &n, maskedOnly);
                     return {true, std::to_string(n) + " points would merge"};
                 }
                 Mesh m = weldByDistance(doc.mesh, float(d), &n, maskedOnly);
                 if (n == 0)
                     return {false, maskedOnly && !doc.mesh.hasMask() ? "Masked only: nothing is masked"
                                                                      : "No points are that close"};
                 doc.replaceMeshUndoable(std::move(m), "Merge by Distance");
                 return {true, "Merged " + std::to_string(n) + " points, " + std::to_string(doc.mesh.vertexCount()) + " left"};
             }});

    reg.add({"mesh_check",
             "Check the active Part for non-manifold edges, holes, duplicate, degenerate, zero-area and flipped "
             "triangles and isolated points. Changes nothing (mesh_fix repairs).",
             {},
             [](Document& doc, const Args&) -> CommandResult {
                 const MeshReport r = checkMesh(doc.mesh);
                 std::string s = r.summary() + " (";
                 for (int i = 0; i < kMeshIssueCount; ++i)
                     s += std::string(i ? " " : "") + meshIssueName(MeshIssue(i)) + "=" + std::to_string(r.count[i]);
                 s += ")";
                 if (const std::string hint = flippedHint(r.count[int(MeshIssue::Flipped)]); !hint.empty()) s += ". " + hint;
                 return {true, s};
             }});

    reg.add({"mesh_fix",
             "Fix one kind of problem mesh_check finds, as one undo step: non_manifold (loosen the extra triangles), "
             "holes (cap them), duplicate / degenerate (delete), zero_area (collapse), flipped (rewind), isolated "
             "(remove). all fixes everything except holes (an open mesh may be open on purpose).",
             {{"issue", T::String, "non_manifold, holes, duplicate, degenerate, zero_area, flipped, isolated or all.", true}},
             [](Document& doc, const Args& a) -> CommandResult {
                 const std::string name = argString(a, "issue");
                 Mesh out;
                 MeshReport fixed, left;
                 bool changed = false;
                 const bool all = name == "all";
                 if (all) {
                     changed = fixMeshAll(doc.mesh, out, fixed, &left);
                 } else if (name == "holes") { // the status says how many couldn't close and why
                     HoleFixStats h;
                     HoleFixOptions options;
                     options.splitNonManifold = true;
                     if (!fixHoles(doc.mesh, out, h, options)) {
                         const std::string why = holeFixSummary(h);
                         return {false, h.found ? "Nothing fixed: " + why : "Nothing to fix"};
                     }
                     doc.replaceMeshUndoable(std::move(out), "Fix Mesh");
                     return {true, holeFixSummary(h)};
                 } else if (MeshIssue one; parseMeshIssue(name, one)) {
                     size_t n = 0;
                     changed = fixMesh(doc.mesh, one, out, n);
                     fixed.count[int(one)] = n;
                     left.count[int(one)] = checkMesh(changed ? out : doc.mesh).count[int(one)];
                 } else {
                     return {false, "Unknown issue '" + name + "'"};
                 }
                 const std::string rest = unfixedSummary(left, all);
                 if (!changed) return {false, rest.empty() ? "Nothing to fix" : "Nothing fixed: " + rest};
                 doc.replaceMeshUndoable(std::move(out), "Fix Mesh");
                 return {true, "Fixed " + fixed.summary() + (rest.empty() ? "" : ". Left: " + rest)};
             }});
}

} // namespace sf
