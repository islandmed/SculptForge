// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Sculpt-like meshes of any density for remesh trials (sf_remesh_proof): our own starter meshes and shapes made by formula or
// scripted strokes, each with something a remesh finds hard. The same name and size give the same mesh every time.
//
// Dense means dense where the form is: a shape is a map from a coarse cage to the surface, and the cage's longest edges (as
// they lie on the surface) are split until the triangle count is reached, so a groove's walls get as many triangles as a flat,
// and finer still where a shape asks for it (a sculptor's fine detail sits on finer triangles).
#pragma once

#include "core/Commands.h"
#include "core/Document.h"
#include "core/MeshBoolean.h"
#include "core/Primitives.h"
#include "core/Sculpt.h"
#include "core/StarterMeshes.h"
#include "core/ThreadPool.h"

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <string>
#include <vector>

namespace sf::proof {

// A spot worth a close look, and the side to look from.
struct Spot {
    const char* name;
    glm::vec3 at{0.0f}, from{0.0f, 0.0f, 1.0f};
};

struct Model {
    Mesh mesh;
    int symmetry = -1;
    glm::vec3 front{0.0f, 0.0f, 1.0f};
    std::vector<Spot> spots;
};

struct ModelInfo {
    const char* name;
    const char* what;
};
inline const std::vector<ModelInfo>& models() {
    static const std::vector<ModelInfo> list = {
        {"ear", "starter ear: folds behind a thin rim, open border"},
        {"hand", "starter hand, wrinkle strokes across the fingers, open wrist"},
        {"horns", "stylised head with four long pulled horns, X symmetry, open neck"},
        {"cloth", "closed folded cloth 0.4% of the diagonal thick"},
        {"teeth", "a row of twelve teeth, the gaps between them 0.3% of the diagonal wide"},
        {"grooves", "sphere with cut lines closer together than a layout quad"},
        {"pits", "head with forty pits three times as deep as wide"},
        {"open", "one-sided cloth with big holes, pinholes and a slit"},
        {"shells", "sphere under 300 overlapping scales, each its own shell"},
        {"creature", "creature head sculpted with clay, crease and inflate strokes, then skin and wrinkle passes"},
        {"body", "full body, X symmetry"},
        {"head", "human head, open neck"},
        {"head-sym", "human head, X symmetry"},
        {"bust", "bust, open base"},
        {"bumpy", "bumpy sphere"},
        {"groove", "sphere with one deep Crease groove (tests/test_smooth_quad_groove.cpp)"},
        {"hard", "hard-edged block with bores and slots"},
    };
    return list;
}

namespace detail {

struct Cage {
    std::vector<glm::vec3> p, n; // on the cage; `n` = the cage's normal (kept through the splits)
    std::vector<glm::uvec3> t;
};
using Map = std::function<glm::vec3(const glm::vec3& p, const glm::vec3& n)>;

inline std::vector<glm::vec3> mapped(const Cage& c, const Map& f) {
    std::vector<glm::vec3> out(c.p.size());
    poolFor(out.size(), [&](size_t b, size_t e) {
        for (size_t i = b; i < e; ++i) out[i] = f ? f(c.p[i], c.n[i]) : c.p[i];
    });
    return out;
}

// Splits the longest edges until there are about `tris` triangles. Per pass every edge that is the longest of all its triangles
// goes (no triangle has two), the longest of those only when fewer are wanted.
inline Mesh build(Cage c, size_t tris, const Map& f, const std::function<float(const glm::vec3&)>& finer = {}) {
    std::vector<glm::vec3> at = mapped(c, f);
    std::vector<float> weight(finer ? c.p.size() : 0); // edges count as this much longer
    for (size_t v = 0; v < weight.size(); ++v) weight[v] = finer(c.p[v]);
    for (int pass = 0; pass < 64 && c.t.size() + 1 < tris; ++pass) {
        struct Side {
            uint64_t key;
            float len;
            uint32_t tri;
        };
        std::vector<Side> longest(c.t.size());
        poolFor(c.t.size(), [&](size_t b, size_t e) {
            for (size_t i = b; i < e; ++i) {
                Side s{0, -1.0f, uint32_t(i)};
                for (int k = 0; k < 3; ++k) {
                    const uint32_t u = c.t[i][k], v = c.t[i][(k + 1) % 3];
                    const uint64_t key = u < v ? (uint64_t(u) << 32) | v : (uint64_t(v) << 32) | u;
                    const glm::vec3 a = at[uint32_t(key >> 32)], b = at[uint32_t(key)];
                    // (an edge can span a groove with both ends on the flat: its length goes through its middle)
                    const glm::vec3 mid = finer && f ? f(0.5f * (c.p[u] + c.p[v]), c.n[u]) : 0.5f * (a + b);
                    const float l = (glm::distance(a, mid) + glm::distance(mid, b)) * (finer ? std::max(weight[u], weight[v]) : 1.0f);
                    if (l > s.len || (l == s.len && key > s.key)) s.len = l, s.key = key;
                }
                longest[i] = s;
            }
        });
        // How many triangles each of those edges has in all: only complete ones may go.
        std::vector<Side> sorted = longest;
        std::sort(sorted.begin(), sorted.end(), [](const Side& a, const Side& b) { return a.key < b.key || (a.key == b.key && a.tri < b.tri); });
        struct Pick {
            uint64_t key;
            float len;
            uint32_t a, b; // its triangles (b = ~0u: a border)
        };
        std::vector<Pick> picks;
        std::vector<uint8_t> border; // per run of one triangle: is the edge really a border?
        std::vector<uint32_t> degree(at.size() + 1, 0);
        for (const glm::uvec3& t : c.t) ++degree[t.x + 1], ++degree[t.y + 1], ++degree[t.z + 1];
        for (size_t v = 0; v < at.size(); ++v) degree[v + 1] += degree[v];
        std::vector<uint32_t> fan(c.t.size() * 3), fill(degree.begin(), degree.end() - 1);
        for (uint32_t t = 0; t < c.t.size(); ++t)
            for (int k = 0; k < 3; ++k) fan[fill[c.t[t][k]]++] = t;
        auto uses = [&](uint64_t key) {
            const uint32_t u = uint32_t(key >> 32), v = uint32_t(key);
            int n = 0;
            for (uint32_t i = degree[u]; i < degree[u + 1]; ++i) {
                const glm::uvec3 t = c.t[fan[i]];
                n += t.x == v || t.y == v || t.z == v;
            }
            return n;
        };
        for (size_t i = 0; i < sorted.size();) {
            size_t j = i + 1;
            while (j < sorted.size() && sorted[j].key == sorted[i].key) ++j;
            if (j - i <= 2 && uses(sorted[i].key) == int(j - i)) picks.push_back({sorted[i].key, sorted[i].len, sorted[i].tri, j - i == 2 ? sorted[i + 1].tri : ~0u});
            i = j;
        }
        if (picks.empty()) break;
        std::sort(picks.begin(), picks.end(), [](const Pick& a, const Pick& b) { return a.len > b.len || (a.len == b.len && a.key < b.key); });
        size_t adds = 0, keep = 0;
        // (not the short half of a pass: the next pass has longer edges than those)
        const float floor = 0.5f * picks.front().len;
        while (keep < picks.size() && c.t.size() + adds < tris && (picks[keep].len >= floor || keep < picks.size() / 4)) adds += picks[keep++].b == ~0u ? 1 : 2;
        for (size_t i = 0; i < keep; ++i) {
            const uint32_t u = uint32_t(picks[i].key >> 32), v = uint32_t(picks[i].key), m = uint32_t(c.p.size());
            c.p.push_back(0.5f * (c.p[u] + c.p[v]));
            const glm::vec3 n = c.n[u] + c.n[v];
            c.n.push_back(glm::length(n) > 1e-6f ? glm::normalize(n) : c.n[u]);
            at.push_back(f ? f(c.p.back(), c.n.back()) : c.p.back());
            if (finer) weight.push_back(finer(c.p.back()));
            for (uint32_t t : {picks[i].a, picks[i].b}) {
                if (t == ~0u) continue;
                glm::uvec3 one = c.t[t], two = one;
                for (int k = 0; k < 3; ++k) {
                    if (one[k] == u) one[k] = m;
                    if (two[k] == v) two[k] = m;
                }
                c.t[t] = one;
                c.t.push_back(two);
            }
        }
    }
    Mesh m;
    m.positions = std::move(at);
    m.triangles = std::move(c.t);
    m.rebuildTopology();
    m.recomputeAllNormals();
    return m;
}

inline Cage cageOf(Mesh m) {
    m.recomputeAllNormals();
    return {std::move(m.positions), std::move(m.normals), std::move(m.triangles)};
}

// A starter mesh's biggest part, divided as often as fits under `tris`.
inline Mesh starter(const char* id, size_t tris) {
    const StarterMesh* s = findStarterMesh(id);
    Mesh best;
    if (!s) return best;
    Document d;
    std::string error;
    if (!loadStarterMesh(*s, d, 2, error)) return best;
    for (int i = 0; i < d.partCount(); ++i)
        if (d.partMesh(i).triangleCount() > best.triangleCount()) best = d.partMesh(i);
    Mesh plain;
    plain.positions = best.positions;
    plain.triangles = best.triangles;
    plain.rebuildTopology();
    plain.recomputeAllNormals();
    while (plain.triangleCount() * 4 <= tris) plain = loopSubdivide(plain);
    plain.recomputeAllNormals();
    return plain;
}

inline uint32_t farthest(const std::vector<glm::vec3>& p, const glm::vec3& dir) {
    uint32_t best = 0;
    for (uint32_t v = 0; v < p.size(); ++v)
        if (glm::dot(p[v], dir) > glm::dot(p[best], dir)) best = v;
    return best;
}

// The surface's front (+z) at x, y given as shares of the diagonal from the middle.
inline glm::vec3 frontAt(const Mesh& m, float x, float y) {
    const AABB b = m.bounds();
    const float d = glm::length(b.extent());
    const glm::vec2 at = glm::vec2(b.center()) + d * glm::vec2(x, y);
    glm::vec3 best(at, -1e30f);
    for (const glm::vec3& p : m.positions)
        if (glm::distance(glm::vec2(p), at) < 0.01f * d && p.z > best.z) best = p;
    return best.z > -1e29f ? best : b.center();
}

inline float rnd(uint32_t& state) {
    state = state * 1664525u + 1013904223u;
    return float(state >> 8) / float(1u << 24);
}

// Cloth over [-1, 1]^2 (x, z), its height and its unit normal.
inline float clothHeight(float x, float z) {
    return 0.14f * std::sin(9.0f * x + 2.0f * std::sin(3.0f * z)) + 0.05f * std::sin(23.0f * x + 7.0f * z) - 0.25f * z * z;
}
inline glm::vec3 clothNormal(float x, float z) {
    const float e = 1e-3f;
    return glm::normalize(glm::vec3(-(clothHeight(x + e, z) - clothHeight(x - e, z)) / (2 * e), 1.0f, -(clothHeight(x, z + e) - clothHeight(x, z - e)) / (2 * e)));
}

inline Mesh run(const Mesh& m, const std::vector<std::pair<const char*, Args>>& commands) {
    CommandRegistry reg;
    Document doc;
    doc.setMesh(m);
    for (const auto& [name, args] : commands) {
        const CommandResult r = reg.execute(doc, name, args);
        if (!r.ok) std::fprintf(stderr, "%s: %s\n", name, r.message.c_str());
    }
    Mesh out;
    out.positions = doc.mesh.positions;
    out.triangles = doc.mesh.triangles;
    out.rebuildTopology();
    out.recomputeAllNormals();
    return out;
}

} // namespace detail

inline Model makeModel(const std::string& name, size_t tris) {
    using namespace detail;
    using glm::vec3;
    Model m;
    auto diag = [](const std::vector<vec3>& p) {
        AABB b;
        for (const vec3& q : p) b.expand(q);
        return glm::length(b.extent());
    };
    if (name == "head" || name == "head-sym" || name == "bust" || name == "body" || name == "ear") {
        const char* id = name == "bust" ? "bust" : name == "body" ? "full-body" : name == "ear" ? "ear" : "human-head";
        m.mesh = build(cageOf(starter(id, tris)), tris, {});
        if (name == "head-sym" || name == "body") m.symmetry = 0;
        const AABB b = m.mesh.bounds();
        if (name == "body") m.spots = {{"fingers", m.mesh.positions[farthest(m.mesh.positions, {1, -0.2f, 0})], {0.3f, 0.2f, 1}}};
        else if (name == "ear") m.spots = {{"rim", b.center() + vec3(0.0f, 0.15f * b.extent().y, 0.0f), {0.3f, 0.2f, 1}}};
        else if (name != "bust") m.spots = {{"eyelid", frontAt(m.mesh, 0.105f, 0.02f), {0.2f, 0.1f, 1}}, {"mouth corner", frontAt(m.mesh, 0.07f, -0.18f), {0.2f, 0, 1}}, {"ear", m.mesh.positions[farthest(m.mesh.positions, {1, 0, 0})], {1, 0, 0.5f}}};
        else m.spots = {{"ear", m.mesh.positions[farthest(m.mesh.positions, {1, 0.6f, 0})], {1, 0, 0.5f}}};
    } else if (name == "hand") {
        const Mesh base = build(cageOf(starter("hand", tris)), tris, {});
        const AABB b = base.bounds();
        auto line = [&](float y) {
            char s[160];
            std::snprintf(s, sizeof s, "%g,%g,%g %g,%g,%g", double(b.min.x), double(b.min.y + y * b.extent().y), double(b.max.z), double(b.max.x),
                          double(b.min.y + (y + 0.02f) * b.extent().y), double(b.max.z));
            return std::string(s);
        };
        auto wrinkle = [&](float y) { return std::pair<const char*, Args>("stroke", Args{{"points", line(y)}, {"brush", "Detail Wrinkle"}}); };
        m.mesh = run(base, {wrinkle(0.45f), wrinkle(0.6f), wrinkle(0.61f), wrinkle(0.75f), wrinkle(0.88f)});
        m.spots = {{"between fingers", frontAt(m.mesh, 0.042f, 0.066f), {0, 0, 1}},
                   {"fingertip", m.mesh.positions[farthest(m.mesh.positions, {0, 1, 0})], {0.3f, 0.2f, 1}}};
    } else if (name == "horns") {
        Cage c = cageOf(starter("stylised-head", tris / 4));
        const float d = diag(c.p);
        struct Horn {
            vec3 at, dir;
            float r, len;
        };
        std::vector<Horn> horns;
        for (vec3 dir : {vec3(0.45f, 1, 0.1f), vec3(0.9f, 0.6f, 0.4f)})
            for (float side : {1.0f, -1.0f}) {
                const vec3 u = glm::normalize(vec3(dir.x * side, dir.y, dir.z));
                horns.push_back({c.p[farthest(c.p, u)], u, 0.05f * d, (dir.y > 0.9f ? 0.55f : 0.3f) * d});
            }
        // (from the + side mirrored, so the two sides match exactly)
        horns[1].at = horns[0].at * vec3(-1, 1, 1), horns[3].at = horns[2].at * vec3(-1, 1, 1);
        m.mesh = build(std::move(c), tris, [horns, d](const vec3& p, const vec3&) {
            vec3 q = p;
            for (const Horn& h : horns) {
                const float s = 1.0f - glm::distance(p, h.at) / h.r;
                if (s <= 0.0f) continue;
                const float g = std::pow(s, 1.5f);
                q += h.dir * (h.len * g) + vec3(0.0f, 0.0f, -0.25f * h.len * g * g);
            }
            return q;
        }, [horns](const vec3& p) {
            float w = 1.0f;
            for (const Horn& h : horns) w = std::max(w, glm::distance(p, h.at) < 1.1f * h.r ? 3.0f : 1.0f);
            return w;
        });
        m.symmetry = 0;
        m.spots = {{"tip", m.mesh.positions[farthest(m.mesh.positions, {0.3f, 1, 0})], {0, 0, 1}}, {"horn base", horns[0].at, {0.2f, 0.4f, 1}}};
    } else if (name == "cloth" || name == "open") {
        const bool closed = name == "cloth";
        const int r = 96;
        Cage c;
        const uint32_t row = uint32_t(r + 1), side = row * row;
        for (int s = 0; s < (closed ? 2 : 1); ++s)
            for (int j = 0; j <= r; ++j)
                for (int i = 0; i <= r; ++i) c.p.push_back({2.0f * float(i) / float(r) - 1.0f, s ? -1.0f : 1.0f, 2.0f * float(j) / float(r) - 1.0f});
        for (int s = 0; s < (closed ? 2 : 1); ++s)
            for (uint32_t j = 0; j < uint32_t(r); ++j)
                for (uint32_t i = 0; i < uint32_t(r); ++i) {
                    const uint32_t a = uint32_t(s) * side + j * row + i, b = a + 1, e = a + row, f = e + 1;
                    if (s) c.t.push_back({a, b, f}), c.t.push_back({a, f, e});
                    else c.t.push_back({a, f, b}), c.t.push_back({a, e, f});
                }
        if (closed) {
            std::vector<uint32_t> rim;
            for (uint32_t i = 0; i < uint32_t(r); ++i) rim.push_back(i);
            for (uint32_t j = 0; j < uint32_t(r); ++j) rim.push_back(j * row + uint32_t(r));
            for (uint32_t i = uint32_t(r); i > 0; --i) rim.push_back(uint32_t(r) * row + i);
            for (uint32_t j = uint32_t(r); j > 0; --j) rim.push_back(j * row);
            for (size_t i = 0; i < rim.size(); ++i) {
                const uint32_t a = rim[i], b = rim[(i + 1) % rim.size()];
                c.t.push_back({a, b, b + side}), c.t.push_back({a, b + side, a + side});
            }
        }
        c.n.assign(c.p.size(), vec3(0, 1, 0));
        m.mesh = build(std::move(c), closed ? tris : tris + tris / 20, [closed](const vec3& p, const vec3&) {
            const vec3 q(p.x, clothHeight(p.x, p.z), p.z);
            return closed ? q + clothNormal(p.x, p.z) * (0.006f * p.y) : q;
        });
        m.front = {0.3f, 1.0f, 0.6f};
        if (!closed) {
            uint32_t state = 7u;
            std::vector<glm::vec3> holes; // x, z, radius
            for (int h = 0; h < 30; ++h) {
                const float x = 1.7f * rnd(state) - 0.85f, z = 1.7f * rnd(state) - 0.85f;
                holes.push_back({x, z, h < 8 ? 0.07f : 0.008f});
            }
            std::vector<glm::uvec3> kept;
            for (const glm::uvec3& t : m.mesh.triangles) {
                const vec3 q = (m.mesh.positions[t.x] + m.mesh.positions[t.y] + m.mesh.positions[t.z]) / 3.0f;
                bool in = std::abs(q.x - 0.31f) < 0.003f && std::abs(q.z) < 0.5f; // the slit
                for (const vec3& h : holes) in |= (q.x - h.x) * (q.x - h.x) + (q.z - h.y) * (q.z - h.y) < h.z * h.z;
                if (!in) kept.push_back(t);
            }
            // Where two openings meet in a point, its triangles go too (the sheet stays a manifold).
            for (bool again = true; again;) {
                std::vector<uint64_t> side;
                for (const glm::uvec3& t : kept)
                    for (int k = 0; k < 3; ++k) side.push_back(t[k] < t[(k + 1) % 3] ? (uint64_t(t[k]) << 32) | t[(k + 1) % 3] : (uint64_t(t[(k + 1) % 3]) << 32) | t[k]);
                std::sort(side.begin(), side.end());
                std::vector<uint8_t> ends(m.mesh.positions.size(), 0);
                for (size_t i = 0; i < side.size(); ++i)
                    if ((i == 0 || side[i] != side[i - 1]) && (i + 1 == side.size() || side[i] != side[i + 1])) ++ends[side[i] >> 32], ++ends[uint32_t(side[i])];
                const size_t before = kept.size();
                std::erase_if(kept, [&](const glm::uvec3& t) { return ends[t.x] > 2 || ends[t.y] > 2 || ends[t.z] > 2; });
                again = kept.size() != before;
            }
            Mesh cut;
            std::vector<uint32_t> to(m.mesh.positions.size(), ~0u);
            for (glm::uvec3& t : kept)
                for (int k = 0; k < 3; ++k) {
                    if (to[t[k]] == ~0u) to[t[k]] = uint32_t(cut.positions.size()), cut.positions.push_back(m.mesh.positions[t[k]]);
                    t[k] = to[t[k]];
                }
            cut.triangles = std::move(kept);
            cut.rebuildTopology();
            cut.recomputeAllNormals();
            m.mesh = std::move(cut);
            m.spots = {{"slit end", {0.31f, clothHeight(0.31f, 0.5f), 0.5f}, clothNormal(0.31f, 0.5f)},
                       {"pinhole", {holes[9].x, clothHeight(holes[9].x, holes[9].y), holes[9].y}, clothNormal(holes[9].x, holes[9].y)}};
        } else {
            m.spots = {{"hem", {0.9f, clothHeight(0.9f, 1.0f), 1.0f}, {0.4f, 0.5f, 1.0f}}, {"fold", {0.17f, clothHeight(0.17f, 0.2f), 0.2f}, {0, 1, 0.3f}}};
        }
    } else if (name == "teeth") {
        m.mesh = build(cageOf(makeQuadSphere(96, 2.0f)), tris, [](const vec3& p, const vec3&) {
            const vec3 n = glm::normalize(p);
            vec3 q = n * vec3(1.6f, 0.45f, 0.5f);
            if (n.y <= 0.0f) return q;
            auto in = [](float d) { return glm::smoothstep(0.0f, 0.012f, d); }; // d: inside the tooth's outline
            const float i = std::round(q.x / 0.22f - 0.5f);
            if (i < -6.0f || i > 5.0f) return q;
            const float dx = 0.105f - std::abs(q.x - (i + 0.5f) * 0.22f), dz = 0.16f - std::abs(q.z);
            q.y += in(dx) * in(dz) * (0.4f + 0.05f * std::sin(40.0f * q.x) * std::sin(30.0f * q.z));
            return q;
        }, [](const vec3& p) {
            const vec3 q = glm::normalize(p) * vec3(1.6f, 0.45f, 0.5f);
            const float i = std::round(q.x / 0.22f - 0.5f);
            if (q.y <= 0.0f || i < -6.0f || i > 5.0f || std::abs(q.z) > 0.18f) return 1.0f;
            return 0.105f - std::abs(q.x - (i + 0.5f) * 0.22f) < 0.02f || 0.16f - std::abs(q.z) < 0.02f ? 4.0f : 2.0f; // the walls
        });
        m.front = {0.2f, 0.7f, 1.0f};
        m.spots = {{"gap", {0.0f, 0.8f, 0.16f}, {0.1f, 0.6f, 1.0f}}, {"foot of a tooth", {0.22f, 0.5f, 0.16f}, {0.2f, 0.4f, 1.0f}}};
    } else if (name == "grooves") {
        m.mesh = build(cageOf(makeQuadSphere(128, 2.0f)), tris, [](const vec3& p, const vec3&) {
            const vec3 n = glm::normalize(p);
            if (n.z < 0.0f || std::abs(n.y) > 0.6f || std::abs(n.x) > 0.45f) return n;
            const float pitch = 0.018f, u = n.x / pitch, off = std::abs(u - std::round(u)) * pitch; // distance to the nearest line
            const float ends = glm::smoothstep(0.6f, 0.5f, std::abs(n.y)) * glm::smoothstep(0.45f, 0.4f, std::abs(n.x));
            return n * (1.0f - 0.012f * ends * glm::smoothstep(0.007f, 0.0f, off));
        }, [](const vec3& p) {
            const vec3 n = glm::normalize(p);
            return n.z > 0.0f && std::abs(n.y) < 0.61f && std::abs(n.x) < 0.46f ? 6.0f : 1.0f;
        });
        m.spots = {{"lines", {0.1f, 0.0f, 1.0f}, {0.2f, 0.1f, 1.0f}}, {"line ends", {0.1f, 0.55f, 0.83f}, {0.1f, 0.4f, 1.0f}}};
    } else if (name == "pits") {
        Cage c = cageOf(starter("human-head", tris));
        const float d = diag(c.p);
        std::vector<glm::vec4> pits;
        uint32_t state = 11u;
        AABB box;
        for (const vec3& p : c.p) box.expand(p);
        for (int guard = 0; pits.size() < 40 && guard < 100000; ++guard) {
            const uint32_t v = uint32_t(rnd(state) * float(c.p.size() - 1));
            const float r = (0.003f + 0.009f * float(pits.size() % 4) / 3.0f) * d;
            // Forehead and cheeks: through a lid, a lip or an ear a pit would be another shape.
            const vec3 q0 = (c.p[v] - box.center()) / d;
            if (c.n[v].z < 0.6f || !(q0.y > 0.07f || (std::abs(q0.x) > 0.07f && std::abs(q0.x) < 0.14f && q0.y > -0.13f && q0.y < -0.04f))) continue;
            bool clear = true;
            for (const glm::vec4& q : pits) clear &= glm::distance(vec3(q), c.p[v]) > 2.0f * (r + q.w);
            if (clear) pits.push_back(glm::vec4(c.p[v], r));
        }
        m.mesh = build(std::move(c), tris, [pits](const vec3& p, const vec3& n) {
            for (const glm::vec4& q : pits) {
                const float s = glm::distance(p, vec3(q)) / q.w;
                if (s < 1.0f) return p - n * (3.0f * q.w * glm::smoothstep(1.0f, 0.55f, s));
            }
            return p;
        }, [pits](const vec3& p) {
            for (const glm::vec4& q : pits)
                if (glm::distance(p, vec3(q)) < 1.2f * q.w) return 4.0f;
            return 1.0f;
        });
        m.spots = {{"small pit", vec3(pits[0]), {0, 0, 1}}, {"big pit", vec3(pits[3]), {0, 0, 1}}};
    } else if (name == "shells") {
        Cage c = cageOf(makeQuadSphere(32, 2.0f));
        for (vec3& p : c.p) p = glm::normalize(p);
        const Mesh scale = makeQuadSphere(6, 2.0f);
        for (int i = 0; i < 300; ++i) {
            const float y = 1.0f - 2.0f * (float(i) + 0.5f) / 300.0f, a = 2.39996323f * float(i), s = std::sqrt(1.0f - y * y);
            const vec3 n(s * std::cos(a), y, s * std::sin(a));
            const vec3 u = glm::normalize(glm::cross(std::abs(n.y) > 0.9f ? vec3(1, 0, 0) : vec3(0, 1, 0), n)), w = glm::cross(n, u);
            const vec3 lean = glm::normalize(n + 0.35f * w), v = glm::normalize(glm::cross(lean, u));
            const uint32_t first = uint32_t(c.p.size());
            for (const vec3& q : scale.positions) {
                const vec3 e = glm::normalize(q);
                c.p.push_back(1.02f * n + 0.13f * e.x * u + 0.16f * e.y * v + 0.012f * e.z * lean);
            }
            const bool flip = glm::dot(glm::cross(u, v), lean) < 0.0f;
            for (glm::uvec3 t : scale.triangles) {
                if (flip) std::swap(t.y, t.z);
                c.t.push_back(t + glm::uvec3(first));
            }
        }
        c.n.assign(c.p.size(), vec3(0, 1, 0));
        m.mesh = build(std::move(c), tris, {});
        m.spots = {{"scales", {0, 0, 1.03f}, {0, 0, 1}}};
    } else if (name == "creature") {
        const Mesh base = build(cageOf(starter("creature-head", tris)), tris, {});
        const AABB b = base.bounds();
        const float d = glm::length(b.extent());
        // Strokes on the front, in shares of the box; both sides by hand (the brush's own symmetry isn't what is tried here).
        auto stroke = [&](const char* brush, float radius, float strength, bool invert, std::vector<glm::vec2> path, float side) {
            std::string pts;
            for (const glm::vec2& q : path) {
                char s[96];
                std::snprintf(s, sizeof s, "%g,%g,%g ", double(b.center().x + side * q.x * b.extent().x), double(b.min.y + q.y * b.extent().y), double(b.max.z));
                pts += s;
            }
            return std::pair<const char*, Args>("stroke", Args{{"points", pts}, {"brush", brush}, {"radius", double(radius * d)}, {"strength", double(strength)}, {"invert", invert}});
        };
        std::vector<std::pair<const char*, Args>> steps;
        for (float side : {1.0f, -1.0f}) {
            steps.push_back(stroke("Clay", 0.05f, 0.8f, false, {{0.05f, 0.72f}, {0.18f, 0.8f}, {0.32f, 0.74f}}, side)); // brow
            steps.push_back(stroke("Standard", 0.045f, 0.9f, true, {{0.13f, 0.62f}, {0.24f, 0.62f}}, side));           // eye socket
            steps.push_back(stroke("Inflate", 0.025f, 0.8f, false, {{0.18f, 0.62f}, {0.2f, 0.62f}}, side));            // eyeball
            steps.push_back(stroke("Standard", 0.02f, 1.0f, true, {{0.05f, 0.42f}, {0.055f, 0.43f}}, side));           // nostril
            for (int i = 0; i < 4; ++i) steps.push_back(stroke("Crease", 0.012f, 0.9f, false, {{0.1f + 0.05f * float(i), 0.5f}, {0.16f + 0.05f * float(i), 0.4f}, {0.17f + 0.05f * float(i), 0.3f}}, side));
        }
        steps.push_back(stroke("Crease", 0.02f, 1.0f, false, {{-0.35f, 0.3f}, {-0.15f, 0.22f}, {0.15f, 0.22f}, {0.35f, 0.3f}}, 1.0f)); // mouth
        steps.push_back(steps.back());
        steps.push_back({"detail_pass", Args{{"kind", "skin"}}});
        steps.push_back({"detail_pass", Args{{"kind", "wrinkles"}}});
        m.mesh = run(base, steps);
        const AABB o = m.mesh.bounds();
        auto spot = [&](float x, float y) { return frontAt(m.mesh, x * b.extent().x / glm::length(o.extent()), (b.min.y + y * b.extent().y - o.center().y) / glm::length(o.extent())); };
        m.spots = {{"eye", spot(0.19f, 0.62f), {0.2f, 0, 1}}, {"mouth corner", spot(0.33f, 0.29f), {0.4f, 0, 1}}, {"nostril", spot(0.05f, 0.42f), {0, 0, 1}}};
    } else if (name == "bumpy") { // (sf_remesh_bench --bumpy)
        m.mesh = build(cageOf(makeQuadSphere(64, 2.0f)), tris, [](const vec3& p, const vec3&) {
            const vec3 n = glm::normalize(p);
            return n * (1.0f + 0.06f * std::sin(7.0f * n.x) * std::sin(5.0f * n.y) + 0.02f * std::sin(23.0f * n.z + 3.0f * n.x) + 0.008f * std::sin(61.0f * n.y) * std::sin(47.0f * n.x));
        });
        m.spots = {{"front", {0, 0, 1}, {0, 0, 1}}};
    } else if (name == "groove") {
        Document d;
        d.setMesh(build(cageOf(makeQuadSphere(64, 2.0f)), tris, [](const vec3& p, const vec3&) { return glm::normalize(p); }));
        for (int pass = 0; pass < 6; ++pass) {
            d.sculptor.beginStroke(d.mesh, "Crease");
            for (float y = 0.6f; y >= -0.6f; y -= 0.015f) {
                DabParams p;
                p.center = glm::normalize(vec3(0.0f, y, 1.0f));
                p.viewDir = {0, 0, -1};
                p.radius = 0.07f;
                p.strength = 1.0f;
                p.strokeDelta = {0, -0.015f, 0};
                d.sculptor.dab(d.mesh, d.bvh, BrushType::Crease, p, Symmetry{true, false, false});
            }
            d.sculptor.endStroke();
            d.mesh.recomputeAllNormals();
            d.bvh.build(d.mesh);
        }
        m.mesh.positions = d.mesh.positions;
        m.mesh.triangles = d.mesh.triangles;
        m.mesh.rebuildTopology();
        m.mesh.recomputeAllNormals();
        m.spots = {{"groove", {0, 0, 0.95f}, {0.3f, 0.1f, 1}}, {"groove end", {0, 0.5f, 0.85f}, {0.2f, 0.4f, 1}}};
    } else if (name == "hard") {
        Mesh block = makeCube(8, 2.0f);
        auto cut = [&](Mesh tool, const glm::mat4& at) {
            for (vec3& p : tool.positions) p = vec3(at * glm::vec4(p, 1.0f));
            tool.recomputeAllNormals();
            Mesh out;
            std::string error;
            if (booleanExact(block, tool, BooleanOp::Subtract, out, error)) block = std::move(out);
            else std::fprintf(stderr, "hard: %s\n", error.c_str());
        };
        const glm::mat4 one(1.0f);
        cut(makeCylinder(96, 2.0f), glm::scale(glm::translate(one, vec3(0.31f, 0.0f, 0.27f)), vec3(0.3f, 1.3f, 0.3f)));
        cut(makeCylinder(64, 2.0f), glm::scale(glm::rotate(glm::translate(one, vec3(-0.45f, 0.37f, 0.0f)), 1.5707963f, vec3(1, 0, 0)), vec3(0.17f, 1.3f, 0.17f)));
        for (int i = 0; i < 5; ++i) // slots 0.02 wide, 0.06 apart
            cut(makeCube(2, 2.0f), glm::scale(glm::translate(one, vec3(-0.6f + 0.08f * float(i), -0.45f, 1.0f)), vec3(0.01f, 0.33f, 0.21f)));
        m.mesh = build(cageOf(std::move(block)), tris, {});
        m.front = {0.5f, 0.6f, 1.0f};
        m.spots = {{"slots", {-0.44f, -0.12f, 1.0f}, {0.2f, 0.2f, 1}}, {"bore rim", {0.31f, 1.0f, 0.57f}, {0.2f, 1, 0.6f}}};
    }
    return m;
}

} // namespace sf::proof
