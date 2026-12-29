// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/ExactPart.h"

#include "core/RadialMenu.h"
#include "core/Sha256.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstring>
#include <memory>
#include <mutex>
#include <queue>
#include <thread>
#include <unordered_map>

#include <glm/geometric.hpp>

#if defined(SF_HAVE_WASMTIME) && defined(SF_HAVE_SCULTA)
#define SF_EXACT_PARTS 1
#include <wasmtime.h>
namespace sf::assets {
extern const unsigned char scultaWasm[];
extern const unsigned long long scultaWasm_size;
}
#endif

namespace sf {

bool readExactPartMesh(const uint8_t* data, size_t size, ExactPartMesh& out, std::string& error) {
    uint32_t nv = 0, ni = 0;
    if (size >= 8) {
        std::memcpy(&nv, data, 4);
        std::memcpy(&ni, data + 4, 4);
    }
    if (size < 8 || 8 + 12ull * nv + 4ull * ni != uint64_t(size) || nv < 3 || ni < 3 || ni % 3) {
        error = "the part came back damaged";
        return false;
    }
    if (ni / 3 > kMaxExactPartTriangles || nv > kMaxExactPartTriangles * 3ull) {
        error = "the part is too detailed (over 2 million triangles)";
        return false;
    }
    ExactPartMesh m;
    m.positions.resize(nv);
    m.triangles.resize(ni / 3);
    for (uint32_t i = 0; i < nv; ++i) {
        float p[3];
        std::memcpy(p, data + 8 + 12ull * i, 12);
        for (float v : p)
            if (!std::isfinite(v) || std::fabs(v) > kMaxExactPartCoordinate) {
                error = "the part is too big, or has a size that isn't a number";
                return false;
            }
        m.positions[i] = glm::vec3(p[0], p[2], -p[1]) * 0.001f;
    }
    const uint8_t* at = data + 8 + 12ull * nv;
    for (uint32_t i = 0; i < ni / 3; ++i) {
        uint32_t t[3];
        std::memcpy(t, at + 12ull * i, 12);
        if (t[0] >= nv || t[1] >= nv || t[2] >= nv) {
            error = "the part came back damaged";
            return false;
        }
        m.triangles[i] = glm::uvec3(t[0], t[1], t[2]);
    }
    out = std::move(m);
    return true;
}

namespace {

// A closed triangle mesh as corners: corner c starts the edge v[c] -> v[next(c)]; twin[c] is the same edge from the
// other side. n[c] is the surface's direction at v[c] on this corner's side of any hard edge.
struct CornerMesh {
    std::vector<glm::vec3>& p;
    std::vector<uint32_t> v, twin;
    std::vector<glm::dvec3> n;
    std::vector<uint8_t> hard; // the edge from this corner to the next is a hard one

    static uint32_t next(uint32_t c) { return c % 3 == 2 ? c - 2 : c + 1; }
    static uint32_t prev(uint32_t c) { return c % 3 == 0 ? c + 2 : c - 1; }
    glm::dvec3 at(uint32_t corner) const { return glm::dvec3(p[v[corner]]); }
    float length2(uint32_t c) const {
        const glm::vec3 d = p[v[next(c)]] - p[v[c]];
        return glm::dot(d, d);
    }
    void pair(uint32_t a, uint32_t b) { twin[a] = b, twin[b] = a; }

    bool link() {
        std::unordered_map<uint64_t, uint32_t> edges;
        edges.reserve(v.size() * 2);
        for (uint32_t c = 0; c < v.size(); ++c)
            if (v[c] == v[next(c)] || !edges.emplace(uint64_t(v[c]) << 32 | v[next(c)], c).second) return false;
        twin.resize(v.size());
        for (uint32_t c = 0; c < v.size(); ++c) {
            const auto it = edges.find(uint64_t(v[next(c)]) << 32 | v[c]);
            if (it == edges.end()) return false;
            twin[c] = it->second;
        }
        return true;
    }

    // Faces that meet at less than 20 degrees are one round surface; steeper is a hard edge. A corner's direction is the
    // mean of its round surface's faces there, by angle and by the size of the flat face each triangle belongs to (so a
    // big flat face next to a narrow round strip stays flat).
    void directions() {
        const uint32_t tris = uint32_t(v.size() / 3);
        std::vector<glm::dvec3> face(tris);
        std::vector<double> area(tris);
        for (uint32_t t = 0; t < tris; ++t) {
            const glm::dvec3 x = glm::cross(at(3 * t + 1) - at(3 * t), at(3 * t + 2) - at(3 * t));
            const double l = glm::length(x);
            area[t] = l;
            face[t] = l > 0.0 ? x / l : glm::dvec3(0.0);
        }
        auto meet = [&](uint32_t c, double cosine) { return glm::dot(face[c / 3], face[twin[c] / 3]) > cosine; };
        std::vector<double> whole(tris, -1.0);
        std::vector<uint32_t> group;
        for (uint32_t t = 0; t < tris; ++t) {
            if (whole[t] >= 0.0) continue;
            group.assign(1, t);
            whole[t] = 0.0;
            double sum = 0.0;
            for (size_t i = 0; i < group.size(); ++i) {
                sum += area[group[i]];
                for (uint32_t c = 3 * group[i]; c < 3 * group[i] + 3; ++c)
                    if (const uint32_t o = twin[c] / 3; whole[o] < 0.0 && meet(c, 0.999999)) whole[o] = 0.0, group.push_back(o);
            }
            for (uint32_t g : group) whole[g] = sum;
        }
        for (uint32_t c = 0; c < v.size(); ++c) hard[c] = !meet(c, 0.9397);
        n.assign(v.size(), glm::dvec3(0.0));
        std::vector<uint8_t> done(v.size(), 0);
        for (uint32_t c = 0; c < v.size(); ++c) { // each fan once: a disc's middle can have thousands of corners
            if (done[c]) continue;
            uint32_t first = c;
            while (!hard[first] && next(twin[first]) != c) first = next(twin[first]); // back to a hard edge, or all the way round
            group.clear();
            glm::dvec3 sum(0.0);
            for (uint32_t e = first;;) {
                const glm::dvec3 a = at(next(e)) - at(e), b = at(prev(e)) - at(e);
                sum += face[e / 3] * (std::atan2(glm::length(glm::cross(a, b)), glm::dot(a, b)) * whole[e / 3]);
                done[e] = 1;
                group.push_back(e);
                if (hard[prev(e)]) break;
                e = twin[prev(e)];
                if (e == first) break;
            }
            const double l = glm::length(sum);
            for (uint32_t e : group) n[e] = l > 0.0 ? sum / l : face[e / 3];
        }
    }

    // The middle of an edge, on the curve the two sides' directions describe (straight on flat faces).
    glm::vec3 middle(uint32_t c) const {
        const uint32_t d = twin[c], cn = next(c), dn = next(d);
        const glm::dvec3 a = at(c), b = at(d), along = b - a, half = (a + b) * 0.5;
        auto tangent = [&](const glm::dvec3& n1, const glm::dvec3& n2) {
            const glm::dvec3 x = glm::cross(n1, n2);
            const double l = glm::length(x);
            if (l > 0.3) return x * (glm::dot(along, x) / (l * l)); // a hard edge: along it
            const glm::dvec3 m = n1 + n2;
            const double k = glm::dot(m, m);
            return k > 0.0 ? along - m * (glm::dot(along, m) / k) : along;
        };
        const glm::dvec3 bend = (tangent(n[c], n[dn]) - tangent(n[cn], n[d])) * 0.125;
        const double size = glm::length(bend), edge = glm::length(along);
        if (!(size > 1e-6 * edge) || size > 0.1 * edge) return glm::vec3(half);
        for (uint32_t k : {c, d}) // beside a needle the directions are noise
            if (size > 0.5 * glm::length(glm::cross(at(prev(k)) - a, along)) / edge) return glm::vec3(half);
        const glm::dvec3 m = half + bend;
        for (uint32_t k : {c, d}) { // never past a thin neighbour's far side
            const glm::dvec3 q = at(prev(k)), up = n[k] + n[next(k)];
            if (glm::dot(glm::cross(m - at(k), q - at(k)), up) <= 0.0 || glm::dot(glm::cross(at(next(k)) - m, q - m), up) <= 0.0)
                return glm::vec3(half);
        }
        return glm::vec3(m);
    }

    // Cuts the edge in half, and the triangles on both sides with it.
    void split(uint32_t c) {
        const uint32_t d = twin[c], cn = next(c), dn = next(d), outC = twin[cn], outD = twin[dn];
        const uint32_t a = v[c], b = v[d], m = uint32_t(p.size()), t = uint32_t(v.size()), u = t + 3;
        p.push_back(middle(c));
        auto mean = [](const glm::dvec3& x, const glm::dvec3& y) {
            const double l = glm::length(x + y);
            return l > 0.0 ? (x + y) / l : x;
        };
        const glm::dvec3 na = n[c], nb = n[cn], ma = mean(na, nb), oa = n[dn], ob = n[d], mo = mean(oa, ob);
        n.insert(n.end(), {ma, nb, n[prev(c)], mo, oa, n[prev(d)]});
        n[cn] = ma, n[dn] = mo;
        hard.insert(hard.end(), {hard[c], hard[cn], 0, hard[d], hard[dn], 0});
        hard[cn] = hard[dn] = 0;
        v.insert(v.end(), {m, b, v[prev(c)], m, a, v[prev(d)]});
        twin.resize(v.size());
        v[cn] = m, v[dn] = m;
        pair(c, u), pair(t, d);
        pair(cn, t + 2), pair(dn, u + 2);
        // (the two outer edges can be each other's twin: read them again through the new corners)
        pair(t + 1, outC == dn ? u + 1 : outC);
        if (outC != dn) pair(u + 1, outD);
    }

    bool connected(uint32_t c, uint32_t other) const { // is v[c] already joined to `other`?
        uint32_t e = c;
        do {
            if (v[next(e)] == other) return true;
            e = twin[prev(e)];
        } while (e != c);
        return false;
    }

    // Turns the edge between two triangles of one flat face when that makes them less thin (Delaunay).
    bool turn(uint32_t c) {
        if (hard[c]) return false;
        const uint32_t d = twin[c], cn = next(c), cp = prev(c), dn = next(d), dp = prev(d);
        const glm::dvec3 a = at(c), b = at(d), q = at(cp), r = at(dp);
        const glm::dvec3 n1 = glm::cross(b - a, q - a), n2 = glm::cross(a - b, r - b);
        const double l1 = glm::length(n1), l2 = glm::length(n2), edge = glm::length(b - a);
        if (l1 + l2 <= 0.0) return false;
        const glm::dvec3 up = l1 > l2 ? n1 / l1 : n2 / l2;
        if (std::fabs(glm::dot(r - a, up)) > 1e-4 * edge || std::fabs(glm::dot(q - a, up)) > 1e-4 * edge) return false;
        // The angles facing the edge add up to more than half a turn.
        const double c1 = glm::dot(a - q, b - q), c2 = glm::dot(a - r, b - r);
        if (c1 * l2 + c2 * l1 >= -1e-9 * (std::fabs(c1 * l2) + std::fabs(c2 * l1)) - 1e-30) return false;
        if (glm::dot(glm::cross(r - a, q - a), up) <= 1e-9 * edge * edge || glm::dot(glm::cross(q - b, r - b), up) <= 1e-9 * edge * edge)
            return false;
        if (connected(cp, v[dp])) return false;
        const uint32_t outD = twin[dn], outC = twin[cn];
        v[cn] = v[dp], v[dn] = v[cp];
        n[cn] = n[dp], n[dn] = n[cp];
        hard[c] = hard[dn], hard[d] = hard[cn], hard[cn] = hard[dn] = 0;
        pair(c, outD), pair(d, outC), pair(cn, dn);
        return true;
    }

    void turnAll(std::vector<uint32_t> todo) {
        std::vector<uint8_t> queued(v.size(), 0);
        for (uint32_t c : todo) queued[c] = 1;
        for (size_t budget = v.size() * 8; !todo.empty() && budget; --budget) { // (rounding can't make it go round for ever)
            const uint32_t c = todo.back();
            todo.pop_back();
            queued[c] = 0;
            const uint32_t t = c - c % 3, u = twin[c] - twin[c] % 3;
            if (!turn(c)) continue;
            for (uint32_t k : {t, t + 1, t + 2, u, u + 1, u + 2})
                if (!queued[k]) queued[k] = 1, todo.push_back(k);
        }
    }

    // A two-step bevel on every hard edge: each face steps back from the edge by `width` and the edge itself moves in, so the shading
    // stays crisp. Where the triangles are narrower than that the step is narrower, there only. Links are stale after it.
    void bevel(double width) {
        const uint32_t corners = uint32_t(v.size());
        std::vector<uint32_t> inset = v, sides(p.size(), 0), fan;
        std::vector<double> room(p.size(), width);
        std::vector<glm::dvec3> pull(p.size(), glm::dvec3(0.0));
        struct Face { // one face's corners at a point on a hard edge, from that edge to the next one
            uint32_t from, to;
            glm::dvec3 step; // for a width of 1
        };
        std::vector<Face> faces;
        std::vector<uint32_t> edge;
        for (uint32_t c = 0; c < corners; ++c) {
            if (!hard[c]) continue;
            fan.assign(1, c);
            while (!hard[prev(fan.back())]) fan.push_back(twin[prev(fan.back())]);
            const uint32_t last = fan.back();
            ++sides[v[c]];
            edge.push_back(c);
            if (twin[prev(last)] == c) continue; // the edge ends here
            const glm::dvec3 a = at(c);
            auto into = [&](const glm::dvec3& normal, const glm::dvec3& along) {
                const glm::dvec3 x = glm::cross(normal, along);
                const double l = glm::length(x);
                return l > 0.0 ? x / l : x;
            };
            const glm::dvec3 way = into(n[c], at(next(c)) - a) + into(n[last], a - at(prev(last)));
            const double k = glm::dot(way, way);
            if (k < 0.05) continue; // (a slit)
            faces.push_back({c, last, way * (2.0 / k)});
            double most = 3.0 * width;
            for (uint32_t e : fan) {
                const glm::dvec3 q = at(next(e)), r = at(prev(e));
                const double far = glm::length(r - q);
                if (far > 0.0) most = std::min(most, 0.3 * glm::length(glm::cross(q - a, r - a)) / far);
            }
            room[v[c]] = std::min(room[v[c]], most / glm::length(faces.back().step));
        }
        // A narrow place widens again slowly, or a straight edge would look wavy.
        for (int pass = 0; pass < 24; ++pass)
            for (uint32_t c : edge)
                room[v[c]] = std::min(room[v[c]], room[v[next(c)]] * 1.1);
        for (const Face& f : faces) {
            const uint32_t at0 = v[f.from], id = uint32_t(p.size());
            const glm::dvec3 step = f.step * room[at0];
            p.push_back(glm::vec3(at(f.from) + step));
            pull[at0] += step;
            for (uint32_t e = f.from;; e = twin[prev(e)]) {
                inset[e] = id;
                if (e == f.to) break;
            }
        }
        for (uint32_t c = 0; c < corners; ++c) {
            if (!hard[c]) continue;
            const uint32_t a = v[c], b = v[next(c)], ia = inset[c], ib = inset[next(c)];
            if (ib != b) inset.insert(inset.end(), {a, b, ib});
            if (ia != a) inset.insert(inset.end(), {a, ib, ia});
        }
        for (size_t i = 0; i < pull.size(); ++i)
            if (sides[i]) p[i] = glm::vec3(glm::dvec3(p[i]) + pull[i] * (0.586 / sides[i])); // (the middle of a round bevel)
        v = std::move(inset);
    }
};

// The reader's rules again, with a lower ceiling, for a mesh on its way into the splitting and the bevel and on its way out.
bool withinLimits(const std::vector<glm::vec3>& points, const std::vector<glm::uvec3>& triangles) {
    if (points.size() < 3 || points.size() > kMaxWorkedPartTriangles * 3ull || triangles.empty() || triangles.size() > kMaxWorkedPartTriangles)
        return false;
    for (const glm::vec3& p : points)
        for (int k = 0; k < 3; ++k)
            if (!(std::fabs(p[k]) <= kMaxExactPartCoordinate * 0.001f)) return false; // (not a number: false as well)
    for (const glm::uvec3& t : triangles)
        if (std::max({t.x, t.y, t.z}) >= points.size()) return false;
    return true;
}

} // namespace

float evenPartEdge(const ExactPartMesh& mesh) {
    if (!withinLimits(mesh.positions, mesh.triangles)) return 0.0f;
    glm::vec3 lo(1e9f), hi(-1e9f);
    for (const glm::vec3& p : mesh.positions) lo = glm::min(lo, p), hi = glm::max(hi, p);
    double area = 0.0;
    for (const glm::uvec3& t : mesh.triangles)
        area += 0.5 * glm::length(glm::cross(glm::dvec3(mesh.positions[t.y] - mesh.positions[t.x]), glm::dvec3(mesh.positions[t.z] - mesh.positions[t.x])));
    const glm::vec3 size = hi - lo;
    return std::max({size.x, size.y, size.z, 0.0f}) > 0.0f ? std::max(std::max({size.x, size.y, size.z}) / 40.0f, float(std::sqrt(area / 2200.0))) : 0.0f;
}

bool splitExactPart(ExactPartMesh& mesh, float maxEdge, uint32_t maxTriangles, float bevel) {
    if (!(maxEdge > 0.0f) || !std::isfinite(bevel) || !withinLimits(mesh.positions, mesh.triangles)) return false;
    maxTriangles = std::min(maxTriangles, kMaxWorkedPartTriangles);
    std::vector<glm::vec3> points = mesh.positions;
    CornerMesh m{points, {}, {}, {}, {}};
    m.v.reserve(mesh.triangles.size() * 3);
    for (const glm::uvec3& t : mesh.triangles)
        for (int k = 0; k < 3; ++k) m.v.push_back(t[k]);
    if (!m.link()) return false;
    m.hard.assign(m.v.size(), 0);
    m.n.assign(m.v.size(), glm::dvec3(0.0));
    std::vector<uint32_t> all(m.v.size());
    for (uint32_t c = 0; c < all.size(); ++c) all[c] = c;
    m.turnAll(std::move(all)); // (first: the slivers of a flat face have no direction of their own)
    m.directions();
    // Longest edges first, halving the allowed length each round, turning edges in between: the pieces stay well shaped.
    float longest = 0.0f;
    for (uint32_t c = 0; c < m.v.size(); ++c) longest = std::max(longest, std::sqrt(m.length2(c)));
    const float limit = maxEdge * maxEdge;
    // The ceiling keeps room for the bevel: two triangles on each side of every hard edge.
    size_t strips = bevel > 0.0f ? 2 * size_t(std::count(m.hard.begin(), m.hard.end(), 1)) : 0;
    const auto full = [&] { return m.v.size() / 3 + strips + 6 > maxTriangles; };
    for (float len = longest * 0.5f;; len *= 0.5f) {
        const bool last = len <= maxEdge;
        const float now = last ? limit : len * len;
        for (int pass = 0; pass < 8; ++pass) {
            std::priority_queue<std::pair<float, uint32_t>> heap;
            for (uint32_t c = 0; c < m.v.size(); ++c)
                if (c < m.twin[c] && m.length2(c) > now) heap.push({m.length2(c), c});
            if (heap.empty()) break;
            std::vector<uint32_t> fresh;
            while (!heap.empty() && !full()) {
                const auto [l, c] = heap.top();
                heap.pop();
                if (m.length2(c) != l) continue; // split since
                const uint32_t t = uint32_t(m.v.size()), d = m.twin[c];
                if (bevel > 0.0f && m.hard[c]) strips += 4;
                m.split(c);
                for (uint32_t k : {c - c % 3, d - d % 3, t, t + 3})
                    for (uint32_t e = k; e < k + 3; ++e) {
                        fresh.push_back(e);
                        if (m.length2(e) > now) heap.push({m.length2(e), e});
                    }
            }
            std::sort(fresh.begin(), fresh.end());
            fresh.erase(std::unique(fresh.begin(), fresh.end()), fresh.end());
            m.turnAll(std::move(fresh));
            if (full()) break;
        }
        if (last || full()) break;
    }
    if (bevel > 0.0f && m.v.size() / 3 + 2 * size_t(std::count(m.hard.begin(), m.hard.end(), 1)) <= maxTriangles) m.bevel(bevel);
    std::vector<glm::uvec3> triangles(m.v.size() / 3);
    for (size_t i = 0; i < triangles.size(); ++i) triangles[i] = {m.v[3 * i], m.v[3 * i + 1], m.v[3 * i + 2]};
    if (!withinLimits(points, triangles)) return false;
    mesh.positions = std::move(points);
    mesh.triangles = std::move(triangles);
    return true;
}

#ifdef SF_EXACT_PARTS
namespace {

// sculta-3d 0.6.0's wasm/sculta.wasm (the archive itself is pinned in cmake/Fetch.cmake).
constexpr const char* kScultaSha256 = "b8188da772454b221d22920aca8aee7d3db8b52160c7cad7db439dd3d3265457";

std::string takeText(wasmtime_error_t* e, wasm_trap_t* t) {
    std::string s;
    wasm_byte_vec_t m;
    if (e) {
        wasmtime_error_message(e, &m);
        s.assign(m.data, m.size);
        wasm_byte_vec_delete(&m);
        wasmtime_error_delete(e);
    }
    if (t) wasm_trap_delete(t);
    return radialCleanText(s, 300);
}

// No work counter (the clock stops a run that never ends) and no NaN fixing (non-finite numbers are refused on the way
// out); bounds checks stay explicit, so no signal handler gets in the way of the app's own. Relaxed SIMD off: the same
// numbers on every computer.
wasm_engine_t* engine() {
    static wasm_engine_t* e = [] {
        wasm_config_t* c = wasm_config_new();
        wasmtime_config_epoch_interruption_set(c, true);
        wasmtime_config_max_wasm_stack_set(c, 512 * 1024);
        wasmtime_config_wasm_threads_set(c, false);
        wasmtime_config_wasm_memory64_set(c, false);
        wasmtime_config_wasm_multi_memory_set(c, false);
        wasmtime_config_wasm_component_model_set(c, false);
        wasmtime_config_wasm_gc_set(c, false);
        wasmtime_config_wasm_relaxed_simd_set(c, false);
        wasmtime_config_signals_based_traps_set(c, false);
        return wasm_engine_new_with_config(c);
    }();
    return e;
}

using ModulePtr = std::shared_ptr<wasmtime_module_t>;

ModulePtr compile(const uint8_t* wasm, size_t size, std::string& error) {
    wasmtime_module_t* m = nullptr;
    if (wasmtime_error_t* e = wasmtime_module_new(engine(), wasm, size, &m)) {
        error = std::string(kExactPartsName) + " can't start: " + takeText(e, nullptr);
        return nullptr;
    }
    ModulePtr module(m, wasmtime_module_delete);
    wasm_importtype_vec_t imports;
    wasmtime_module_imports(m, &imports);
    const size_t n = imports.size;
    wasm_importtype_vec_delete(&imports);
    if (n) {
        error = std::string(kExactPartsName) + " can't start: its engine asks for something from outside";
        return nullptr;
    }
    return module;
}

std::mutex g_moduleMutex;
ModulePtr g_module;

ModulePtr sculta(std::string& error) {
    static std::string failed;
    std::lock_guard<std::mutex> lock(g_moduleMutex); // a second caller waits for the first one's compile
    if (!g_module && failed.empty()) {
        if (sha256Hex(assets::scultaWasm, size_t(assets::scultaWasm_size)) != kScultaSha256)
            failed = std::string(kExactPartsName) + " is off: its engine file isn't the one SculptForge ships";
        else
            g_module = compile(assets::scultaWasm, size_t(assets::scultaWasm_size), failed);
    }
    error = failed;
    return g_module;
}

struct RunClock {
    std::chrono::steady_clock::time_point start = std::chrono::steady_clock::now();
    double seconds = 5.0;
    const std::atomic<bool>* cancel = nullptr;
    ExactPartFailure stop = ExactPartFailure::None;
};

wasmtime_error_t* onEpoch(const wasmtime_context_t*, void* data, uint64_t* delta, wasmtime_update_deadline_kind_t* kind) {
    RunClock& c = *static_cast<RunClock*>(data);
    if (c.cancel && c.cancel->load()) c.stop = ExactPartFailure::Cancelled;
    else if (std::chrono::duration<double>(std::chrono::steady_clock::now() - c.start).count() > c.seconds)
        c.stop = ExactPartFailure::Timeout;
    if (c.stop != ExactPartFailure::None) return wasmtime_error_new("stopped by SculptForge");
    *delta = 1;
    *kind = WASMTIME_UPDATE_DEADLINE_CONTINUE;
    return nullptr;
}

// Ticks the engine's epoch every 10 ms while a run is going.
class Ticker {
public:
    Ticker() : thread_([this] {
        std::unique_lock<std::mutex> lock(mu_);
        while (!cv_.wait_for(lock, std::chrono::milliseconds(10), [this] { return done_; }))
            wasmtime_engine_increment_epoch(engine());
    }) {}
    ~Ticker() {
        {
            std::lock_guard<std::mutex> lock(mu_);
            done_ = true;
        }
        cv_.notify_all();
        thread_.join();
    }

private:
    std::mutex mu_;
    std::condition_variable cv_;
    bool done_ = false;
    std::thread thread_;
};

ExactPartFailure run(const ModulePtr& module, const std::string& recipe, ExactPartMesh& out, std::string& error,
                     const std::atomic<bool>* cancel, const ExactPartLimits& limits) {
    if (cancel && cancel->load()) { // (the ticks look only every 10 ms, and a plain part is done by then)
        error = "Cancelled";
        return ExactPartFailure::Cancelled;
    }
    RunClock clock;
    clock.seconds = limits.seconds;
    clock.cancel = cancel;
    std::unique_ptr<wasmtime_store_t, void (*)(wasmtime_store_t*)> store(wasmtime_store_new(engine(), nullptr, nullptr),
                                                                         wasmtime_store_delete);
    wasmtime_context_t* cx = wasmtime_store_context(store.get());
    wasmtime_store_limiter(store.get(), int64_t(limits.memoryBytes), 100000, 1, 4, 1);
    wasmtime_store_epoch_deadline_callback(store.get(), onEpoch, &clock, nullptr);
    wasmtime_context_set_epoch_deadline(cx, 1);
    Ticker ticker;

    ExactPartFailure failure = ExactPartFailure::None;
    auto stopped = [&](wasmtime_error_t* e, wasm_trap_t* trap) {
        takeText(e, trap);
        if (clock.stop == ExactPartFailure::Cancelled) error = "Cancelled";
        else if (clock.stop == ExactPartFailure::Timeout) error = "This part takes too long to build. Use fewer pieces or fewer cuts.";
        else error = "This part is too much to build. Use fewer pieces or less detail.";
        failure = clock.stop != ExactPartFailure::None ? clock.stop : ExactPartFailure::Crashed;
    };
    wasmtime_instance_t instance;
    wasm_trap_t* trap = nullptr;
    if (wasmtime_error_t* e = wasmtime_instance_new(cx, module.get(), nullptr, 0, &instance, &trap); e || trap) {
        stopped(e, trap);
        return failure;
    }
    wasmtime_extern_t memory;
    if (!wasmtime_instance_export_get(cx, &instance, "memory", 6, &memory) || memory.kind != WASMTIME_EXTERN_MEMORY) {
        error = std::string(kExactPartsName) + " can't start: its engine has no memory";
        return ExactPartFailure::Damaged;
    }
    // Every function of the engine takes i32s and returns one or nothing. After a failure the rest are skipped.
    auto call = [&](const char* name, std::initializer_list<uint32_t> args) -> uint32_t {
        if (failure != ExactPartFailure::None) return 0;
        wasmtime_extern_t f;
        if (!wasmtime_instance_export_get(cx, &instance, name, std::strlen(name), &f) || f.kind != WASMTIME_EXTERN_FUNC) {
            error = std::string(kExactPartsName) + " can't start: its engine lacks a function";
            failure = ExactPartFailure::Damaged;
            return 0;
        }
        wasm_functype_t* type = wasmtime_func_type(cx, &f.of.func);
        const size_t results = wasm_functype_results(type)->size;
        wasm_functype_delete(type);
        wasmtime_val_t in[8], result;
        size_t n = 0;
        for (uint32_t a : args) {
            in[n].kind = WASMTIME_I32;
            in[n++].of.i32 = int32_t(a);
        }
        result.kind = WASMTIME_I32;
        result.of.i32 = 0;
        if (results > 1) {
            error = std::string(kExactPartsName) + " can't start: its engine doesn't fit this version";
            failure = ExactPartFailure::Damaged;
            return 0;
        }
        wasm_trap_t* t = nullptr;
        if (wasmtime_error_t* e = wasmtime_func_call(cx, &f.of.func, in, n, &result, results, &t); e || t) {
            stopped(e, t);
            return 0;
        }
        return result.kind == WASMTIME_I32 ? uint32_t(result.of.i32) : 0;
    };
    auto view = [&](uint32_t at, uint64_t size) -> uint8_t* { // nullptr: outside the engine's memory
        if (failure != ExactPartFailure::None) return nullptr;
        if (uint64_t(at) + size <= wasmtime_memory_data_size(cx, &memory.of.memory))
            return wasmtime_memory_data(cx, &memory.of.memory) + at;
        error = "the part came back damaged";
        failure = ExactPartFailure::BadOutput;
        return nullptr;
    };
    auto put = [&](const std::string& s) {
        const uint32_t at = call("sculta_alloc", {uint32_t(s.size())});
        if (uint8_t* p = view(at, s.size()); p && !s.empty()) std::memcpy(p, s.data(), s.size());
        return at;
    };
    // The last call's result; an error of the engine's own becomes BadRecipe with its message.
    auto result = [&](size_t& size) -> const uint8_t* {
        const uint32_t at = call("sculta_result_ptr", {});
        size = call("sculta_result_len", {});
        const bool bad = call("sculta_result_is_err", {}) != 0;
        const uint8_t* p = view(at, size);
        if (p && bad) {
            error = radialCleanText(std::string(reinterpret_cast<const char*>(p), std::min<size_t>(size, 600)), 300);
            failure = ExactPartFailure::BadRecipe;
            return nullptr;
        }
        return p;
    };

    const uint32_t session = call("sculta_session_new", {});
    const uint32_t text = put(recipe);
    size_t size = 0;
    call("sculta_session_eval", {session, text, uint32_t(recipe.size()), 0, 1}); // pipe dialect, strict: watertight or an error
    result(size);
    const uint32_t none = put("");
    call("sculta_session_export_indexed_triangles", {session, none, 0, 0}); // "": the last part of the recipe
    const uint8_t* mesh = result(size);
    if (!mesh) return failure;
    return readExactPartMesh(mesh, size, out, error) ? ExactPartFailure::None : ExactPartFailure::BadOutput;
}

} // namespace
#endif // SF_EXACT_PARTS

bool exactPartsAvailable() {
#ifdef SF_EXACT_PARTS
    return true;
#else
    return false;
#endif
}

bool exactPartsPrepare(std::string& error) {
#ifdef SF_EXACT_PARTS
    return sculta(error) != nullptr;
#else
    error = std::string("This build of SculptForge has no ") + kExactPartsName;
    return false;
#endif
}

static bool recipeFits(const std::string& recipe, std::string& error) {
    if (recipe.size() <= kMaxExactPartRecipe) return true;
    error = "This recipe is too long (64 KB at most)";
    return false;
}

ExactPartFailure buildExactPart(const std::string& recipe, ExactPartMesh& out, std::string& error, const std::atomic<bool>* cancel,
                                const ExactPartLimits& limits) {
    if (!recipeFits(recipe, error)) return ExactPartFailure::BadRecipe;
    if (!exactPartsPrepare(error)) return exactPartsAvailable() ? ExactPartFailure::Damaged : ExactPartFailure::NoRuntime;
#ifdef SF_EXACT_PARTS
    return run(sculta(error), recipe, out, error, cancel, limits);
#else
    (void)out, (void)cancel, (void)limits;
    return ExactPartFailure::NoRuntime;
#endif
}

void forgetExactPartsForTest() {
#ifdef SF_EXACT_PARTS
    std::lock_guard<std::mutex> lock(g_moduleMutex);
    g_module = nullptr;
#endif
}

ExactPartFailure buildExactPartWithModuleForTest(const std::vector<uint8_t>& wasm, const std::string& recipe, ExactPartMesh& out,
                                                 std::string& error, const std::atomic<bool>* cancel, const ExactPartLimits& limits) {
    if (!recipeFits(recipe, error)) return ExactPartFailure::BadRecipe;
#ifdef SF_EXACT_PARTS
    ModulePtr module = compile(wasm.data(), wasm.size(), error);
    return module ? run(module, recipe, out, error, cancel, limits) : ExactPartFailure::Damaged;
#else
    (void)wasm, (void)out, (void)cancel, (void)limits;
    error = std::string("This build of SculptForge has no ") + kExactPartsName;
    return ExactPartFailure::NoRuntime;
#endif
}

} // namespace sf
