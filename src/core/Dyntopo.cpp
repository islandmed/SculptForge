// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/Dyntopo.h"
#include "core/SurfaceQuery.h"

#include "core/ThreadPool.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstring>
#include <string>
#include <cstdlib>
#include <chrono>
#include <functional>
#include <map>
#include <set>
#include <unordered_map>
#include <unordered_set>
#include <cmath>
#include <limits>

namespace sf {

namespace {

constexpr uint32_t kNone = ~0u;

// Calls f(meshArray, storedArray) for every per-vertex array of `m` an undo keeps (normals are recomputed).
template <class F>
void zipVertexArrays(Mesh& m, TopologyVertexValues& v, F&& f) {
    f(m.positions, v.positions);
    f(m.mask, v.mask);
    f(m.colors, v.colors);
    f(m.base, v.base);
    f(m.paintBase, v.paintBase);
    v.deltas.resize(m.layers.size());
    for (size_t i = 0; i < m.layers.size(); ++i) f(m.layers[i].delta, v.deltas[i]);
    v.paintColors.resize(m.paintLayers.size());
    v.paintAlphas.resize(m.paintLayers.size());
    for (size_t i = 0; i < m.paintLayers.size(); ++i) {
        f(m.paintLayers[i].color, v.paintColors[i]);
        f(m.paintLayers[i].alpha, v.paintAlphas[i]);
    }
}

template <class F>
void zipTriangleArrays(Mesh& m, TopologyTriangleValues& t, F&& f) {
    f(m.triangles, t.triangles);
    f(m.facegroups, t.facegroups);
    f(m.quadPartners, t.quadPartners);
    f(m.hidden, t.hidden);
}

// Calls f(array) for every per-vertex array of `m` (normals included).
template <class F>
void forVertexArrays(Mesh& m, F&& f) {
    f(m.positions);
    f(m.normals);
    f(m.mask);
    f(m.colors);
    f(m.base);
    f(m.paintBase);
    for (auto& l : m.layers) f(l.delta);
    for (auto& l : m.paintLayers) {
        f(l.color);
        f(l.alpha);
    }
}

template <class F>
void forTriangleArrays(Mesh& m, F&& f) {
    f(m.triangles);
    f(m.facegroups);
    f(m.quadPartners);
    f(m.hidden);
}

// Exchanges the values of `a` at `slots` with `stored` (the values of another state at the slots below
// `count`, in slot order) and resizes `a` to `count`. Absent arrays stay absent.
template <class T>
void swapSlots(std::vector<T>& a, const std::vector<uint32_t>& slots, std::vector<T>& stored, size_t count) {
    if (a.empty()) return;
    std::vector<T> current;
    current.reserve(slots.size());
    for (uint32_t s : slots)
        if (s < a.size()) current.push_back(a[s]);
    a.resize(count);
    size_t k = 0;
    for (uint32_t s : slots)
        if (s < count && k < stored.size()) a[s] = stored[k++];
    stored.swap(current);
}

// The same for per-corner values (3 per slot).
void swapSlots3(std::vector<glm::vec2>& a, const std::vector<uint32_t>& slots, std::vector<glm::vec2>& stored, size_t count) {
    if (a.empty()) return;
    std::vector<glm::vec2> current;
    current.reserve(slots.size() * 3);
    for (uint32_t s : slots)
        if (size_t(s) * 3 + 2 < a.size()) current.insert(current.end(), a.begin() + std::ptrdiff_t(s) * 3, a.begin() + std::ptrdiff_t(s) * 3 + 3);
    a.resize(count * 3);
    size_t k = 0;
    for (uint32_t s : slots)
        if (s < count && k + 3 <= stored.size()) {
            std::copy_n(stored.begin() + std::ptrdiff_t(k), 3, a.begin() + std::ptrdiff_t(s) * 3);
            k += 3;
        }
    stored.swap(current);
}

template <class T>
size_t bytesOf(const std::vector<T>& v) {
    return v.size() * sizeof(T);
}

bool setBit(std::vector<uint64_t>& bits, uint32_t i) {
    if (size_t(i >> 6) >= bits.size()) bits.resize(size_t(i >> 6) + 1 + bits.size() / 4, 0);
    const uint64_t b = uint64_t(1) << (i & 63);
    if (bits[i >> 6] & b) return false;
    bits[i >> 6] |= b;
    return true;
}

float quality(const glm::vec3& a, const glm::vec3& b, const glm::vec3& c) {
    // 1 for an equilateral triangle, 0 for a degenerate one.
    const float area2 = glm::length(glm::cross(b - a, c - a));
    const float sum = glm::dot(b - a, b - a) + glm::dot(c - b, c - b) + glm::dot(a - c, a - c);
    return sum > 0.0f ? 3.4641016f * area2 / sum : 0.0f; // 4 sqrt(3) * area / sum, area = area2 / 2
}

} // namespace

float dyntopoEdgeLength(const DyntopoSettings& s, float radius, float diagonal) {
    const float d = std::clamp(s.detail, 0.0f, 1.0f);
    if (s.constantDetail) return std::max(diagonal, 1e-6f) * 0.05f * std::pow(0.04f, d); // diag/20 .. diag/500
    return std::max(radius, 1e-7f) * 0.4f * std::pow(0.1f, d);                          // 0.4 .. 0.04 x the radius
}

std::string dyntopoBlocker(const Mesh& mesh) {
    if (mesh.multires)
        return "Dynamic topology needs a mesh without subdivision levels: Freeze Levels keeps the level shown and removes the others";
    if (mesh.triangleCount() == 0) return "The mesh has no triangles";
    if (!mesh.tube.empty()) return "This is a Tube Part: Bake it first (Tool > Tube > Bake)";
    return {};
}

size_t TopologyVertexValues::bytes() const {
    size_t n = bytesOf(positions) + bytesOf(colors) + bytesOf(base) + bytesOf(paintBase) + bytesOf(mask);
    for (const auto& d : deltas) n += bytesOf(d);
    for (const auto& d : paintColors) n += bytesOf(d);
    for (const auto& d : paintAlphas) n += bytesOf(d);
    return n;
}

size_t TopologyTriangleValues::bytes() const {
    return bytesOf(triangles) + bytesOf(facegroups) + bytesOf(quadPartners) + bytesOf(hidden) + bytesOf(uvs);
}

size_t TopologyUndo::bytes() const {
    return vertices.bytes() + triangles.bytes() + bytesOf(vertexSlots) + bytesOf(triangleSlots);
}

void TopologyUndo::swapWith(Mesh& mesh) {
    const uint32_t nv = uint32_t(mesh.vertexCount()), nt = uint32_t(mesh.triangleCount());
    zipVertexArrays(mesh, vertices, [&](auto& a, auto& stored) { swapSlots(a, vertexSlots, stored, vertexCount); });
    zipTriangleArrays(mesh, triangles, [&](auto& a, auto& stored) { swapSlots(a, triangleSlots, stored, triangleCount); });
    mesh.normals.resize(vertexCount, glm::vec3(0.0f, 1.0f, 0.0f));
    swapSlots3(mesh.uvs, triangleSlots, triangles.uvs, triangleCount);
    vertexCount = nv;
    triangleCount = nt;
}

// ---------------------------------------------------------------------------
// Recording and elements
// ---------------------------------------------------------------------------

void DynamicTopology::recordVertex(uint32_t v) {
    if (!setBit(vertRec_, v)) return;
    undo_->vertexSlots.push_back(v);
    recordedNow_.push_back(v);
    if (v < startVertices_)
        zipVertexArrays(*mesh_, undo_->vertices, [&](auto& a, auto& stored) {
            if (!a.empty()) stored.push_back(a[v]);
        });
}

void DynamicTopology::recordTriangle(uint32_t t) {
    if (!setBit(triRec_, t)) return;
    undo_->triangleSlots.push_back(t);
    if (t < startTriangles_)
        zipTriangleArrays(*mesh_, undo_->triangles, [&](auto& a, auto& stored) {
            if (!a.empty()) stored.push_back(a[t]);
        });
    if (t < startTriangles_ && !mesh_->uvs.empty())
        undo_->triangles.uvs.insert(undo_->triangles.uvs.end(), mesh_->uvs.begin() + std::ptrdiff_t(t) * 3, mesh_->uvs.begin() + std::ptrdiff_t(t) * 3 + 3);
}

void DynamicTopology::markVertex(uint32_t v) {
    if (v >= changedVFlag_.size()) changedVFlag_.resize(size_t(v) + 1, 0);
    if (changedVFlag_[v]) return;
    changedVFlag_[v] = 1;
    changedV_.push_back(v);
}

void DynamicTopology::markTriangle(uint32_t t) { changedT_.push_back(t); }

uint32_t DynamicTopology::newVertex() {
    Mesh& m = *mesh_;
    if (!freeV_.empty()) {
        const uint32_t v = freeV_.back();
        freeV_.pop_back();
        deadV_[v] = 0;
        return v; // (recorded when it died)
    }
    const uint32_t v = uint32_t(m.vertexCount());
    recordVertex(v);
    forVertexArrays(m, [&](auto& a) {
        if (!a.empty()) a.emplace_back();
    });
    m.normals.resize(m.positions.size(), glm::vec3(0.0f, 1.0f, 0.0f)); // (a mesh without normals gets them)
    m.addVertexSlot();
    deadV_.push_back(0);
    return v;
}

void DynamicTopology::interpolateVertex(uint32_t v, uint32_t a, uint32_t b, float t, const glm::vec3& position) {
    Mesh& m = *mesh_;
    saveVertexUvs(v);
    recordVertex(v);
    forVertexArrays(m, [&](auto& arr) {
        if (!arr.empty()) arr[v] = arr[a] + (arr[b] - arr[a]) * t;
    });
    m.positions[v] = position;
    const glm::vec3 n = m.normals[v];
    const float len = glm::length(n);
    m.normals[v] = len > 1e-20f ? n / len : glm::vec3(0.0f, 1.0f, 0.0f);
    markVertex(v);
}

void DynamicTopology::killVertex(uint32_t v) {
    recordVertex(v);
    deadV_[v] = 1;
    freeV_.push_back(v);
    mesh_->setVertexTriangles(v, {});
    mesh_->setNeighbors(v, {});
    for (size_t k = 0; k < mirrorMaps_.size(); ++k) {
        const uint32_t w = mirrorOf(k, v);
        if (w == kNone) continue;
        const size_t back = k < mirrorInverse_.size() ? mirrorInverse_[k] : k;
        if (mirrorOf(back, w) == v) forgetMirror(back, w);
        forgetMirror(k, v); // (known to have none: a mirror worked out on first use would find it again)
    }
}

void DynamicTopology::vtInsert(uint32_t v, uint32_t t) {
    const IndexRing r = mesh_->vertexTriangles(v);
    scratch_.assign(r.begin(), r.end());
    scratch_.insert(std::upper_bound(scratch_.begin(), scratch_.end(), t), t);
    mesh_->setVertexTriangles(v, scratch_);
}

void DynamicTopology::vtErase(uint32_t v, uint32_t t) {
    const IndexRing r = mesh_->vertexTriangles(v);
    scratch_.assign(r.begin(), r.end());
    auto it = std::lower_bound(scratch_.begin(), scratch_.end(), t);
    if (it == scratch_.end() || *it != t) return;
    scratch_.erase(it);
    mesh_->setVertexTriangles(v, scratch_);
}

void DynamicTopology::vtReplace(uint32_t v, uint32_t from, uint32_t to) {
    const IndexRing r = mesh_->vertexTriangles(v);
    scratch_.assign(r.begin(), r.end());
    auto it = std::lower_bound(scratch_.begin(), scratch_.end(), from);
    if (it != scratch_.end() && *it == from) scratch_.erase(it);
    scratch_.insert(std::upper_bound(scratch_.begin(), scratch_.end(), to), to);
    mesh_->setVertexTriangles(v, scratch_);
}

void DynamicTopology::unpairQuad(uint32_t t) {
    Mesh& m = *mesh_;
    if (m.quadPartners.empty() || t >= m.quadPartners.size()) return;
    const uint32_t p = m.quadPartners[t];
    if (p == Mesh::kNoQuad) return;
    recordTriangle(t);
    m.quadPartners[t] = Mesh::kNoQuad;
    if (p < m.quadPartners.size() && m.quadPartners[p] == t) {
        recordTriangle(p);
        m.quadPartners[p] = Mesh::kNoQuad;
        markTriangle(p); // its wireframe now shows the old diagonal
    }
}

uint32_t DynamicTopology::newTriangle(const glm::uvec3& tri, uint32_t like) {
    Mesh& m = *mesh_;
    uint32_t t;
    if (!freeT_.empty()) {
        t = freeT_.back();
        freeT_.pop_back();
        deadT_[t] = 0;
    } else {
        t = uint32_t(m.triangleCount());
        recordTriangle(t);
        forTriangleArrays(m, [&](auto& a) {
            if (!a.empty()) a.emplace_back();
        });
        if (!m.uvs.empty()) m.uvs.resize(m.uvs.size() + 3, glm::vec2(0.0f));
        if (!chartOf_.empty()) chartOf_.push_back(0);
        deadT_.push_back(0);
    }
    recordTriangle(t);
    m.triangles[t] = tri;
    if (!m.uvs.empty()) std::copy_n(m.uvs.begin() + std::ptrdiff_t(like) * 3, 3, m.uvs.begin() + std::ptrdiff_t(t) * 3); // (until transferUvs sets them)
    if (!chartOf_.empty()) chartOf_[t] = chartOf_[like];
    if (!m.facegroups.empty()) m.facegroups[t] = m.facegroups[like];
    if (!m.hidden.empty()) m.hidden[t] = m.hidden[like];
    if (!m.quadPartners.empty()) m.quadPartners[t] = Mesh::kNoQuad;
    for (int c = 0; c < 3; ++c) {
        vtInsert(tri[c], t);
        markVertex(tri[c]);
    }
    bvh_->insertTriangle(m, t, like);
    markTriangle(t);
    return t;
}

void DynamicTopology::setTriangle(uint32_t t, const glm::uvec3& tri) {
    Mesh& m = *mesh_;
    saveUv(t);
    recordTriangle(t);
    unpairQuad(t);
    const glm::uvec3 old = m.triangles[t];
    auto has = [](const glm::uvec3& x, uint32_t v) { return x.x == v || x.y == v || x.z == v; };
    for (int c = 0; c < 3; ++c) {
        if (!has(tri, old[c])) vtErase(old[c], t);
        markVertex(old[c]);
    }
    for (int c = 0; c < 3; ++c) {
        if (!has(old, tri[c])) vtInsert(tri[c], t);
        markVertex(tri[c]);
    }
    m.triangles[t] = tri;
    bvh_->touchTriangle(t);
    markTriangle(t);
}

void DynamicTopology::killTriangle(uint32_t t) {
    Mesh& m = *mesh_;
    saveUv(t);
    recordTriangle(t);
    unpairQuad(t);
    const glm::uvec3 tri = m.triangles[t];
    for (int c = 0; c < 3; ++c) {
        vtErase(tri[c], t);
        markVertex(tri[c]);
    }
    bvh_->removeTriangle(t);
    deadT_[t] = 1;
    freeT_.push_back(t);
    markTriangle(t);
}

// ---------------------------------------------------------------------------
// UV transfer
// ---------------------------------------------------------------------------

namespace {

// The point of triangle abc closest to p, as barycentric coordinates (Ericson, Real-Time Collision Detection).
glm::vec3 closestBary(const glm::vec3& p, const glm::vec3& a, const glm::vec3& b, const glm::vec3& c) {
    const glm::vec3 ab = b - a, ac = c - a, ap = p - a;
    const float d1 = glm::dot(ab, ap), d2 = glm::dot(ac, ap);
    if (d1 <= 0.0f && d2 <= 0.0f) return {1.0f, 0.0f, 0.0f};
    const glm::vec3 bp = p - b;
    const float d3 = glm::dot(ab, bp), d4 = glm::dot(ac, bp);
    if (d3 >= 0.0f && d4 <= d3) return {0.0f, 1.0f, 0.0f};
    const float vc = d1 * d4 - d3 * d2;
    if (vc <= 0.0f && d1 >= 0.0f && d3 <= 0.0f) {
        const float v = d1 / (d1 - d3);
        return {1.0f - v, v, 0.0f};
    }
    const glm::vec3 cp = p - c;
    const float d5 = glm::dot(ab, cp), d6 = glm::dot(ac, cp);
    if (d6 >= 0.0f && d5 <= d6) return {0.0f, 0.0f, 1.0f};
    const float vb = d5 * d2 - d1 * d6;
    if (vb <= 0.0f && d2 >= 0.0f && d6 <= 0.0f) {
        const float w = d2 / (d2 - d6);
        return {1.0f - w, 0.0f, w};
    }
    const float va = d3 * d6 - d5 * d4;
    if (va <= 0.0f && (d4 - d3) >= 0.0f && (d5 - d6) >= 0.0f) {
        const float w = (d4 - d3) / ((d4 - d3) + (d5 - d6));
        return {0.0f, 1.0f - w, w};
    }
    const float denom = 1.0f / (va + vb + vc);
    const float v = vb * denom, w = vc * denom;
    return {1.0f - v - w, v, w};
}

uint32_t findRoot(std::vector<uint32_t>& parent, uint32_t x) {
    while (parent[x] != x) {
        parent[x] = parent[parent[x]];
        x = parent[x];
    }
    return x;
}

} // namespace


uint64_t DynamicTopology::hashUvs(const Mesh& m) {
    uint64_t h = 1469598103934665603ull ^ uint64_t(m.triangleCount());
    auto mix = [&](const void* data, size_t bytes) {
        const unsigned char* c = static_cast<const unsigned char*>(data);
        size_t i = 0;
        for (; i + 8 <= bytes; i += 8) {
            uint64_t w;
            std::memcpy(&w, c + i, 8);
            h = (h ^ w) * 0x9E3779B97F4A7C15ull;
            h ^= h >> 29;
        }
        for (; i < bytes; ++i) h = (h ^ c[i]) * 1099511628211ull;
    };
    mix(m.uvs.data(), m.uvs.size() * sizeof(glm::vec2));
    mix(m.triangles.data(), m.triangles.size() * sizeof(glm::uvec3));
    return h;
}

// At a stroke's start: the charts (triangles joined at a vertex where both have the same UV), a label per triangle slot.
void DynamicTopology::labelCharts() {
    Mesh& m = *mesh_;
    chartOf_.clear();
    if (m.uvs.empty()) return;
    const size_t nt = m.triangleCount();
    chartOf_.resize(nt);
    for (size_t t = 0; t < nt; ++t) chartOf_[t] = uint32_t(t);
    auto same = [](const glm::vec2& a, const glm::vec2& b) { return std::abs(a.x - b.x) <= 1e-6f && std::abs(a.y - b.y) <= 1e-6f; };
    for (uint32_t v = 0; v < m.vertexCount(); ++v) {
        glm::vec2 repUv[8];
        uint32_t repTri[8];
        int reps = 0;
        for (uint32_t t : m.vertexTriangles(v)) {
            const glm::uvec3& tri = m.triangles[t];
            const glm::vec2 uv = m.uvs[size_t(t) * 3 + (tri.x == v ? 0u : tri.y == v ? 1u : 2u)];
            int k = 0;
            while (k < reps && !same(repUv[k], uv)) ++k;
            if (k == reps) {
                if (reps < 8) repUv[reps] = uv, repTri[reps++] = t;
                continue;
            }
            const uint32_t a = findRoot(chartOf_, t), b = findRoot(chartOf_, repTri[k]);
            if (a != b) chartOf_[std::max(a, b)] = std::min(a, b);
        }
    }
    for (size_t t = 0; t < nt; ++t) chartOf_[t] = findRoot(chartOf_, uint32_t(t));
    // Which way each chart turns (its triangles' UV area against their winding: the same all over a chart, a chart is not folded).
    std::vector<int32_t> votes(nt, 0);
    for (size_t t = 0; t < nt; ++t) {
        const glm::vec2 e1 = m.uvs[t * 3 + 1] - m.uvs[t * 3], e2 = m.uvs[t * 3 + 2] - m.uvs[t * 3];
        const float turn = e1.x * e2.y - e1.y * e2.x;
        votes[chartOf_[t]] += turn > 0.0f ? 1 : turn < 0.0f ? -1 : 0;
    }
    chartSign_.assign(nt, 0);
    for (size_t t = 0; t < nt; ++t) chartSign_[t] = votes[t] > 0 ? 1 : votes[t] < 0 ? -1 : 0;
}

// At a stroke's start: the texels the charts cover (and one round them), 1024 x 1024. A transferred triangle that would sample
// outside them (long ones across a chart's notch or bend) is drawn in towards its middle until it does not.
void DynamicTopology::buildUvMask() {
    const Mesh& m = *mesh_;
    uvMask_.clear();
    if (m.uvs.empty()) return;
    uvMask_.assign(size_t(kUvMask) * kUvMask, 0);
    auto mark = [&](const glm::vec2& q) {
        const int x = int(q.x * float(kUvMask)), y = int(q.y * float(kUvMask));
        for (int dy = -1; dy <= 1; ++dy)
            for (int dx = -1; dx <= 1; ++dx)
                if (x + dx >= 0 && x + dx < kUvMask && y + dy >= 0 && y + dy < kUvMask) uvMask_[size_t(y + dy) * kUvMask + size_t(x + dx)] = 1;
    };
    for (uint32_t t = 0; t < m.triangleCount(); ++t) {
        const glm::vec2 a = m.uvs[size_t(t) * 3], e1 = m.uvs[size_t(t) * 3 + 1] - a, e2 = m.uvs[size_t(t) * 3 + 2] - a;
        const int steps = int(std::max(glm::length(e1), glm::length(e2)) * float(kUvMask)) + 1;
        if (steps <= 2) { // (a few texels: its corners and middle)
            mark(a), mark(a + e1), mark(a + e2), mark(a + (e1 + e2) * (1.0f / 3.0f));
            continue;
        }
        for (int i = 0; i <= steps; ++i)
            for (int j = 0; i + j <= steps; ++j) mark(a + e1 * (float(i) / float(steps)) + e2 * (float(j) / float(steps)));
    }
}

bool DynamicTopology::uvFits(const glm::vec2* u) const {
    const glm::vec2 centre = (u[0] + u[1] + u[2]) * (1.0f / 3.0f);
    constexpr int n = 16;
    for (int i = 0; i <= n; ++i)
        for (int j = 0; i + j <= n; ++j) {
            const glm::vec2 p = u[0] * (float(i) / float(n)) + u[1] * (float(j) / float(n)) + u[2] * (float(n - i - j) / float(n));
            const glm::vec2 q = centre + (p - centre) * 0.97f;
            const int x = int(q.x * float(kUvMask)), y = int(q.y * float(kUvMask));
            if (x < 0 || x >= kUvMask || y < 0 || y >= kUvMask || !uvMask_[size_t(y) * kUvMask + size_t(x)]) return false;
        }
    return true;
}

// Before triangle t changes (its corners, or where a corner is): its corners as they are, once a dab. Triangles
// this dab makes are not part of the old surface.
void DynamicTopology::saveUv(uint32_t t) {
    if (!uvOn_ || t >= dabTriangles_ || triStamp_[t] == dabStamp_) return;
    const Mesh& m = *mesh_;
    UvSnap& s = snap_;
    triStamp_[t] = dabStamp_;
    const uint32_t i = uint32_t(s.slot.size());
    triSaved_[t] = i;
    s.slot.push_back(t);
    const glm::uvec3 tri = m.triangles[t];
    s.ids.push_back(tri);
    s.chart.push_back(chartOf_[t]);
    for (int c = 0; c < 3; ++c) {
        const uint32_t v = tri[c];
        const uint32_t e = i * 3 + uint32_t(c);
        snapNext_.push_back(snapStamp_[v] == dabStamp_ ? snapHead_[v] : ~0u);
        snapHead_[v] = e;
        snapStamp_[v] = dabStamp_;
        s.pos.push_back(m.positions[v]);
        s.uv.push_back(m.uvs[size_t(t) * 3 + size_t(c)]);
    }
}

void DynamicTopology::saveVertexUvs(uint32_t v) {
    if (!uvOn_) return;
    for (uint32_t t : mesh_->vertexTriangles(v)) saveUv(t);
}

void DynamicTopology::beginUvDab() {
    uvOn_ = !mesh_->uvs.empty() && chartOf_.size() == mesh_->triangleCount();
    snap_.slot.clear();
    snap_.ids.clear();
    snap_.chart.clear();
    snap_.pos.clear();
    snap_.uv.clear();
    snapNext_.clear();
    if (!uvOn_) return;
    const Mesh& m = *mesh_;
    dabTriangles_ = uint32_t(m.triangleCount());
    if (snapStamp_.size() < m.vertexCount()) {
        snapStamp_.resize(m.vertexCount() + m.vertexCount() / 4, 0);
        snapHead_.resize(snapStamp_.size());
    }
    if (triStamp_.size() < m.triangleCount()) {
        triStamp_.resize(m.triangleCount() + m.triangleCount() / 4, 0);
        triSaved_.resize(triStamp_.size());
    }
    if (++dabStamp_ == 0) {
        std::fill(snapStamp_.begin(), snapStamp_.end(), 0);
        std::fill(triStamp_.begin(), triStamp_.end(), 0);
        dabStamp_ = 1;
    }
    if (++hitGen_ == 0) {
        std::fill(hitStamp_.begin(), hitStamp_.end(), 0);
        hitGen_ = 1;
    }
}

// The grid over the saved triangles (a dab saves the ones it changes, a few hundred).
void DynamicTopology::buildUvGrid() {
    UvSnap& s = snap_;
    const size_t n = s.slot.size();
    s.usable.assign(n, 1);
    glm::vec3 lo(1e30f), hi(-1e30f);
    float edgeSum = 0.0f;
    for (size_t i = 0; i < n; ++i) {
        for (int c = 0; c < 3; ++c) {
            lo = glm::min(lo, s.pos[i * 3 + size_t(c)]);
            hi = glm::max(hi, s.pos[i * 3 + size_t(c)]);
        }
        const glm::vec3 e1 = s.pos[i * 3 + 1] - s.pos[i * 3], e2 = s.pos[i * 3 + 2] - s.pos[i * 3];
        const glm::vec3 cr = glm::cross(e1, e2);
        const float l1 = glm::length(e1), l2 = glm::length(e2);
        if (!(glm::dot(cr, cr) > 1e-24f * std::max(1.0f, l1 * l1 * l2 * l2))) s.usable[i] = 0;
        edgeSum += l1;
    }
    const float edge = n ? edgeSum / float(n) : 1.0f;
    float cell = std::max(2.0f * edge, 1e-6f);
    const glm::vec3 ext = glm::max(hi - lo, glm::vec3(cell));
    while (ext.x / cell * (ext.y / cell) * (ext.z / cell) > 262144.0f) cell *= 1.5f;
    s.lo = lo;
    s.cell = glm::vec3(cell);
    s.dims = glm::max(glm::ivec3(1), glm::ivec3(glm::ceil(ext / cell)));
    const size_t cells = size_t(s.dims.x) * size_t(s.dims.y) * size_t(s.dims.z);
    s.head.assign(cells + 1, 0);
    auto range = [&](size_t i, glm::ivec3& a, glm::ivec3& b) {
        glm::vec3 mn = glm::min(s.pos[i * 3], glm::min(s.pos[i * 3 + 1], s.pos[i * 3 + 2]));
        glm::vec3 mx = glm::max(s.pos[i * 3], glm::max(s.pos[i * 3 + 1], s.pos[i * 3 + 2]));
        a = glm::clamp(glm::ivec3(glm::floor((mn - s.lo) / cell)), glm::ivec3(0), s.dims - 1);
        b = glm::clamp(glm::ivec3(glm::floor((mx - s.lo) / cell)), glm::ivec3(0), s.dims - 1);
    };
    auto cellOf = [&](int x, int y, int z) { return (size_t(z) * size_t(s.dims.y) + size_t(y)) * size_t(s.dims.x) + size_t(x); };
    glm::ivec3 a, b;
    for (size_t i = 0; i < n; ++i) {
        if (!s.usable[i]) continue;
        range(i, a, b);
        for (int z = a.z; z <= b.z; ++z)
            for (int y = a.y; y <= b.y; ++y)
                for (int x = a.x; x <= b.x; ++x) ++s.head[cellOf(x, y, z) + 1];
    }
    for (size_t c = 0; c < cells; ++c) s.head[c + 1] += s.head[c];
    s.items.resize(s.head[cells]);
    std::vector<uint32_t> fill(s.head.begin(), s.head.end() - 1);
    for (size_t i = 0; i < n; ++i) {
        if (!s.usable[i]) continue;
        range(i, a, b);
        for (int z = a.z; z <= b.z; ++z)
            for (int y = a.y; y <= b.y; ++y)
                for (int x = a.x; x <= b.x; ++x) s.items[fill[cellOf(x, y, z)]++] = uint32_t(i);
    }
}

// The snapshot triangle closest to p (in `chart` unless anyChart), p's closest point on it, and (anyChart) whether a
// triangle of another chart is about as close (within `tie`): the chart is then a coin toss, and the caller lets the
// triangle's other corners decide.
bool DynamicTopology::nearestUv(const glm::vec3& p, uint32_t chart, bool anyChart, float tie, UvHit& out) const {
    const UvSnap& s = snap_;
    const glm::vec3 rel = (p - s.lo) / s.cell;
    const glm::ivec3 c0 = glm::clamp(glm::ivec3(glm::floor(rel)), glm::ivec3(0), s.dims - 1);
    // How far p is from the walls of its own cell (a cell of shell r is at least (r - 1) cells and this far away).
    float wall = 0.0f;
    if (rel.x >= 0.0f && rel.y >= 0.0f && rel.z >= 0.0f && rel.x < float(s.dims.x) && rel.y < float(s.dims.y) && rel.z < float(s.dims.z)) {
        const glm::vec3 f = rel - glm::floor(rel);
        const glm::vec3 g = glm::min(f, glm::vec3(1.0f) - f);
        wall = std::min(g.x, std::min(g.y, g.z)) * s.cell.x;
    }
    float best = 1e30f, other = 1e30f; // (squared distances: the closest, and the closest in a chart other than its)
    uint32_t bestTri = ~0u, bestChart = ~0u;
    glm::vec3 bestBary(0.0f);
    const int maxR = std::max(s.dims.x, std::max(s.dims.y, s.dims.z));
    for (int r = 0; r <= maxR; ++r) {
        if (bestTri != ~0u) {
            const float reach = float(r - 1) * s.cell.x + wall; // (a cell of shell r is at least this far from p)
            const float limit = std::sqrt(best) + (anyChart ? tie : 0.0f); // (a triangle farther than this changes neither the answer nor "tied")
            if (reach > limit) break;
        }
        const int x0 = c0.x - r, x1 = c0.x + r, y0 = c0.y - r, y1 = c0.y + r, z0 = c0.z - r, z1 = c0.z + r;
        for (int z = std::max(z0, 0); z <= std::min(z1, s.dims.z - 1); ++z)
            for (int y = std::max(y0, 0); y <= std::min(y1, s.dims.y - 1); ++y)
                for (int x = std::max(x0, 0); x <= std::min(x1, s.dims.x - 1); ++x) {
                    if (r > 0 && x != x0 && x != x1 && y != y0 && y != y1 && z != z0 && z != z1) continue; // (inside: an earlier shell)
                    const size_t cell = (size_t(z) * size_t(s.dims.y) + size_t(y)) * size_t(s.dims.x) + size_t(x);
                    for (uint32_t k = s.head[cell]; k < s.head[cell + 1]; ++k) {
                        const uint32_t i = s.items[k];
                        if (!anyChart && s.chart[i] != chart) continue;
                        const glm::vec3 w = closestBary(p, s.pos[i * 3], s.pos[i * 3 + 1], s.pos[i * 3 + 2]);
                        const glm::vec3 q = s.pos[i * 3] * w.x + s.pos[i * 3 + 1] * w.y + s.pos[i * 3 + 2] * w.z - p;
                        const float d = glm::dot(q, q);
                        const uint32_t ch = s.chart[i];
                        if (d < best || (d == best && i < bestTri)) {
                            if (bestChart != ch && bestChart != ~0u) other = std::min(other, best);
                            best = d, bestTri = i, bestBary = w, bestChart = ch;
                        } else if (ch != bestChart)
                            other = std::min(other, d);
                    }
                }
    }
    if (bestTri == ~0u) return false;
    out.tri = bestTri;
    out.bary = bestBary;
    out.chart = bestChart;
    out.dist2 = best;
    const float lim = std::sqrt(best) + tie;
    out.tied = anyChart && other < 1e30f && other <= lim * lim;
    return true;
}

// After a dab's operations: every triangle that changed (or has a vertex that moved) takes its UVs from the surface
// as it was. A corner that did not move keeps the UV it had (in the right chart); one that is new or moved takes the UV of
// its closest point there. A triangle's corners all come from one chart (the one most of them are in, a corner that is a
// toss-up between charts not voting, else the one the triangle was in): the closest points in it.
void DynamicTopology::transferUvs() {
    Mesh& m = *mesh_;
    UvSnap& s = snap_;
    if (!uvOn_ || s.count() == 0) return;
    buildUvGrid();
    std::vector<uint32_t>& cand = uvCandidates_;
    cand.assign(s.slot.begin(), s.slot.end()); // (triangles that changed, or have a corner that moved)
    for (uint32_t t : changedT_)
        if (t >= dabTriangles_) cand.push_back(t); // (and the ones this dab made)
    std::sort(cand.begin(), cand.end());
    cand.erase(std::unique(cand.begin(), cand.end()), cand.end());
    if (hitStamp_.size() < m.vertexCount()) {
        hitStamp_.resize(m.vertexCount() + m.vertexCount() / 4, 0);
        hits_.resize(hitStamp_.size());
    }
    const float tie = 0.25f * meshEdge_;
    const float still = 1e-4f * meshEdge_; // (a vertex that moved less keeps its UV)
    auto uvAt = [&](uint32_t tri, const glm::vec3& w) { return s.uv[size_t(tri) * 3] * w.x + s.uv[size_t(tri) * 3 + 1] * w.y + s.uv[size_t(tri) * 3 + 2] * w.z; };
    // The map of snapshot triangle `tri` carried on past its edges to the point q (its plane's barycentric coordinates, not clamped).
    auto affineUv = [&](uint32_t tri, const glm::vec3& q, bool& ok) {
        const size_t base = size_t(tri) * 3;
        const glm::vec3 a0 = s.pos[base], b0 = s.pos[base + 1] - a0, c0 = s.pos[base + 2] - a0, d = q - a0;
        const float d00 = glm::dot(b0, b0), d01 = glm::dot(b0, c0), d11 = glm::dot(c0, c0), den = d00 * d11 - d01 * d01;
        ok = den > 1e-30f;
        if (!ok) return s.uv[base];
        const float d20 = glm::dot(d, b0), d21 = glm::dot(d, c0);
        const float v = (d11 * d20 - d01 * d21) / den, w = (d00 * d21 - d01 * d20) / den;
        return s.uv[base] + (s.uv[base + 1] - s.uv[base]) * v + (s.uv[base + 2] - s.uv[base]) * w;
    };
    for (uint32_t t : cand) {
        if (t >= m.triangleCount() || deadT_[t]) continue;
        const glm::uvec3 tri = m.triangles[t];
        glm::vec3 p[3];
        for (int c = 0; c < 3; ++c) p[c] = m.positions[tri[c]];
        // Unchanged (the same corners in the same places as in the snapshot): its UVs stay as they are.
        uint32_t oldChart = ~0u;
        if (t < dabTriangles_ && triStamp_[t] == dabStamp_) {
            const size_t i = triSaved_[t];
            if (s.ids[i] == tri && s.pos[i * 3] == p[0] && s.pos[i * 3 + 1] == p[1] && s.pos[i * 3 + 2] == p[2]) continue;
            oldChart = s.chart[i];
        }
        // Each corner: the UVs the snapshot has for that vertex where it has not moved (one per chart it is in), else its closest point.
        struct Corner {
            glm::vec2 uv[3];
            uint32_t chart[3];
            int n = 0;
            bool moved = true, tied = false, ok = true;
            UvHit hit;
        } cor[3];
        for (int c = 0; c < 3; ++c) {
            Corner& k = cor[c];
            const uint32_t v = tri[c];
            if (v < snapStamp_.size() && snapStamp_[v] == dabStamp_) {
                for (uint32_t e = snapHead_[v]; e != ~0u; e = snapNext_[e]) {
                    const glm::vec3 d = s.pos[e] - p[c];
                    if (glm::dot(d, d) > still * still) { k.n = 0; break; }
                    bool known = false;
                    const uint32_t ch = s.chart[e / 3];
                    for (int j = 0; j < k.n; ++j) known = known || k.chart[j] == ch;
                    if (!known && k.n < 3) k.uv[k.n] = s.uv[e], k.chart[k.n++] = ch;
                }
                k.moved = k.n == 0;
            }
            if (!k.moved) continue;
            if (hitStamp_[v] != hitGen_ || false) {
                hits_[v].ok = nearestUv(p[c], 0, true, tie, hits_[v].hit);
                hitStamp_[v] = hitGen_;
            }
            k.ok = hits_[v].ok;
            k.hit = hits_[v].hit;
            k.tied = k.hit.tied;
        }
        if (!cor[0].ok || !cor[1].ok || !cor[2].ok) continue; // (nothing near: it keeps what it has)
        // The chart: most votes (a corner with one chart, or a moved one that is not a toss-up).
        uint32_t votes[3], nv = 0;
        for (int c = 0; c < 3; ++c) {
            const Corner& k = cor[c];
            if (k.moved ? !k.tied : k.n == 1) votes[nv++] = k.moved ? k.hit.chart : k.chart[0];
        }
        uint32_t chosen = ~0u;
        for (uint32_t a = 0; a < nv && chosen == ~0u; ++a) {
            uint32_t count = 0;
            for (uint32_t b = 0; b < nv; ++b) count += votes[b] == votes[a];
            if (count * 2 > nv || (count == nv)) chosen = votes[a];
        }
        if (chosen == ~0u) chosen = oldChart != ~0u && nv != 1 ? oldChart : nv ? votes[0] : ~0u;
        if (chosen == ~0u) { // (every corner a toss-up or on a seam: the chart under the middle)
            UvHit mid;
            if (nearestUv((p[0] + p[1] + p[2]) * (1.0f / 3.0f), 0, true, 0.0f, mid)) chosen = mid.chart;
            else continue;
        }
        glm::vec2 uv[3], carried[3];
        bool hasCarried[3] = {false, false, false}, anyCarried = false;
        for (int c = 0; c < 3; ++c) {
            Corner& k = cor[c];
            bool got = false;
            if (k.moved) {
                if (k.hit.chart == chosen) uv[c] = uvAt(k.hit.tri, k.hit.bary), got = true;
            } else {
                for (int j = 0; j < k.n && !got; ++j)
                    if (k.chart[j] == chosen) uv[c] = k.uv[j], got = true;
            }
            if (got) continue;
            UvHit h;
            if (nearestUv(p[c], chosen, false, 0.0f, h)) { // (a corner the chart does not reach: its closest point, or the map carried on past the edge)
                uv[c] = uvAt(h.tri, h.bary);
                bool ok;
                const glm::vec2 out = affineUv(h.tri, p[c], ok);
                if (ok && out != uv[c]) carried[c] = out, hasCarried[c] = anyCarried = true;
            } else uv[c] = m.uvs[size_t(t) * 3 + size_t(c)];
        }
        if (anyCarried) { // (the paint goes on past the chart's edge where there is room for it, else stops at the edge)
            glm::vec2 trial[3];
            for (int c = 0; c < 3; ++c) trial[c] = hasCarried[c] ? carried[c] : uv[c];
            if (uvMask_.empty() || uvFits(trial)) std::copy(trial, trial + 3, uv);
        }
        // A triangle across a bend of its chart can come out turned over (its corners' closest points in the other order): it then
        // takes the affine map of the chart's triangle at its middle instead, which never turns.
        if (chosen < chartSign_.size() && chartSign_[chosen] != 0) {
            const glm::vec2 f1 = uv[1] - uv[0], f2 = uv[2] - uv[0];
            if (float(chartSign_[chosen]) * (f1.x * f2.y - f1.y * f2.x) < 0.0f) {
                UvHit mh;
                if (nearestUv((p[0] + p[1] + p[2]) * (1.0f / 3.0f), chosen, false, 0.0f, mh)) {
                    bool ok;
                    glm::vec2 q[3];
                    for (int c = 0; c < 3; ++c) q[c] = affineUv(mh.tri, p[c], ok);
                    if (ok)
                        for (int c = 0; c < 3; ++c) uv[c] = q[c];
                }
            }
        }
        if (!uvMask_.empty() && !uvFits(uv)) { // (a long triangle across a notch: drawn in towards the chart's point nearest its middle)
            glm::vec2 centre = (uv[0] + uv[1] + uv[2]) * (1.0f / 3.0f);
            UvHit h;
            if (nearestUv((p[0] + p[1] + p[2]) * (1.0f / 3.0f), chosen, false, 0.0f, h)) centre = uvAt(h.tri, h.bary);
            glm::vec2 shrunk[3];
            for (float f : {0.85f, 0.7f, 0.55f, 0.4f, 0.3f, 0.2f, 0.12f, 0.06f, 0.02f, 0.0f}) {
                for (int c = 0; c < 3; ++c) shrunk[c] = centre + (uv[c] - centre) * f;
                if (f == 0.0f || uvFits(shrunk)) break; // (a thin chart: the paint in a speck)
            }
            for (int c = 0; c < 3; ++c) uv[c] = shrunk[c];
        }
        recordTriangle(t);
        for (int c = 0; c < 3; ++c) m.uvs[size_t(t) * 3 + size_t(c)] = uv[c];
        chartOf_[t] = chosen;
        markTriangle(t);
    }
}

void DynamicTopology::moveTriangle(uint32_t from, uint32_t to) {
    Mesh& m = *mesh_;
    recordTriangle(to);
    recordTriangle(from);
    forTriangleArrays(m, [&](auto& a) {
        if (!a.empty()) a[to] = a[from];
    });
    if (!m.uvs.empty()) std::copy_n(m.uvs.begin() + std::ptrdiff_t(from) * 3, 3, m.uvs.begin() + std::ptrdiff_t(to) * 3);
    if (!chartOf_.empty()) chartOf_[to] = chartOf_[from];
    if (!m.quadPartners.empty()) {
        const uint32_t p = m.quadPartners[to];
        if (p != Mesh::kNoQuad && p < m.quadPartners.size() && m.quadPartners[p] == from) {
            recordTriangle(p);
            m.quadPartners[p] = to;
        }
    }
    const glm::uvec3 tri = m.triangles[to];
    for (int c = 0; c < 3; ++c) vtReplace(tri[c], from, to);
    bvh_->renumberTriangle(from, to);
    markTriangle(to);
    markTriangle(from);
}

void DynamicTopology::moveVertex(uint32_t from, uint32_t to) {
    Mesh& m = *mesh_;
    recordVertex(to);
    recordVertex(from);
    forVertexArrays(m, [&](auto& a) {
        if (!a.empty()) a[to] = a[from];
    });
    const IndexRing tr = m.vertexTriangles(from);
    scratch2_.assign(tr.begin(), tr.end());
    m.setVertexTriangles(to, scratch2_);
    for (uint32_t t : scratch2_) {
        recordTriangle(t);
        glm::uvec3& tri = m.triangles[t];
        for (int c = 0; c < 3; ++c) {
            if (tri[c] == from) tri[c] = to;
            else markVertex(tri[c]); // its ring names `from`
        }
        markTriangle(t);
    }
    m.setVertexTriangles(from, {});
    markVertex(to);
    moved_.emplace_back(from, to);
}

// Fills the slots this remesh freed with the elements at the end of the arrays, so the mesh has no dead
// entries; then drops the end.
void DynamicTopology::compact() {
    Mesh& m = *mesh_;
    std::sort(freeT_.begin(), freeT_.end());
    size_t nt = m.triangleCount();
    for (uint32_t t : freeT_) {
        while (nt > 0 && deadT_[nt - 1]) --nt;
        if (t >= nt) break;
        moveTriangle(uint32_t(nt - 1), t);
        deadT_[t] = 0;
        --nt;
    }
    forTriangleArrays(m, [&](auto& a) {
        if (!a.empty()) a.resize(nt);
    });
    if (!m.uvs.empty()) m.uvs.resize(nt * 3);
    if (!chartOf_.empty()) chartOf_.resize(nt);
    bvh_->resizeTriangles(nt);
    deadT_.resize(nt); // (every slot below nt is live again)
    freeT_.clear();

    std::sort(freeV_.begin(), freeV_.end());
    const size_t before = m.vertexCount();
    size_t nv = before;
    for (uint32_t v : freeV_) {
        while (nv > 0 && deadV_[nv - 1]) --nv;
        if (v >= nv) break;
        moveVertex(uint32_t(nv - 1), v);
        deadV_[v] = 0;
        --nv;
    }
    forVertexArrays(m, [&](auto& a) {
        if (!a.empty()) a.resize(nv);
    });
    for (size_t i = nv; i < before; ++i) m.removeLastVertexSlot();
    deadV_.resize(nv);
    freeV_.clear();
    if (cutEnds_.empty()) return;
    std::unordered_map<uint32_t, CutEnd*> ends; // (one end a vertex: followCutEnds)
    for (CutEnd& e : cutEnds_) ends[e.vertex] = &e;
    for (const auto& [from, to] : moved_)
        if (const auto e = ends.find(from); e != ends.end()) e->second->vertex = to;
}

// ---------------------------------------------------------------------------
// Queries
// ---------------------------------------------------------------------------

int DynamicTopology::edgeTriangles(uint32_t a, uint32_t b, uint32_t* out) const {
    int n = 0;
    for (uint32_t t : mesh_->vertexTriangles(a)) {
        const glm::uvec3& tri = mesh_->triangles[t];
        if (tri.x == b || tri.y == b || tri.z == b) {
            if (n < 4) out[n] = t;
            ++n;
        }
    }
    return n;
}

void DynamicTopology::ring(uint32_t v, std::vector<uint32_t>& out) const {
    out.clear();
    for (uint32_t t : mesh_->vertexTriangles(v)) {
        const glm::uvec3& tri = mesh_->triangles[t];
        for (int c = 0; c < 3; ++c)
            if (tri[c] != v) out.push_back(tri[c]);
    }
    std::sort(out.begin(), out.end());
    out.erase(std::unique(out.begin(), out.end()), out.end());
}

float DynamicTopology::len2(uint32_t a, uint32_t b) const {
    const glm::vec3 d = mesh_->positions[a] - mesh_->positions[b];
    return glm::dot(d, d);
}

// The edge passes within the brush radius of the dab's centre (with `mirrored`, or of one of its mirror images).
bool DynamicTopology::inside(uint32_t a, uint32_t b, bool mirrored) const {
    const glm::vec3 p = mesh_->positions[a], d = mesh_->positions[b] - p;
    const float dd = glm::dot(d, d);
    auto within = [&](const glm::vec3& c) {
        const float t = dd > 0.0f ? std::clamp(glm::dot(c - p, d) / dd, 0.0f, 1.0f) : 0.0f;
        const glm::vec3 q = p + d * t - c;
        return glm::dot(q, q) <= radius_ * radius_;
    };
    if (within(center_)) return true;
    if (!mirrored) return false;
    for (const SymCopy& s : mirrorSigns_)
        if (within(s.point(center_))) return true;
    return false;
}

// Operations are found on the brush's side and done on every side at once (orbit), which needs each edge's
// mirror images. A mesh whose sides aren't mirrored (QRemesh's quads, a model edited without symmetry) has none
// to find, and its other sides were left coarse while the brush moved them too (#23): an edge under a mirror
// image of the brush whose own images are missing is remeshed where it is, as the brush's side is.
bool DynamicTopology::candidate(uint32_t a, uint32_t b) const {
    if (inside(a, b)) return true;
    if (mirrorSigns_.empty() || !inside(a, b, true)) return false;
    orbit(a, b, orbitScratch_);
    return orbitIncomplete_;
}

// The triangles under the brush and under its mirror images (for the edges candidate() takes there), and the
// slivers under all of them: a brush can squash a triangle on one side only (overlapping mirrored dabs), and
// they must be repaired where they are.
void DynamicTopology::queryRegion() {
    bvh_->queryTriangles(*mesh_, center_, radius_, regionTris_);
    mirrorTris_.clear();
    slivers_.clear();
    const auto& p = mesh_->positions;
    auto addSlivers = [&](const std::vector<uint32_t>& tris) {
        for (uint32_t t : tris) {
            const glm::uvec3& tri = mesh_->triangles[t];
            if (quality(p[tri.x], p[tri.y], p[tri.z]) < 0.05f) slivers_.push_back(t);
        }
    };
    addSlivers(regionTris_);
    std::vector<uint32_t> more;
    for (const SymCopy& s : mirrorSigns_) {
        bvh_->queryTriangles(*mesh_, s.point(center_), radius_, more);
        addSlivers(more);
        mirrorTris_.insert(mirrorTris_.end(), more.begin(), more.end());
    }
    std::sort(mirrorTris_.begin(), mirrorTris_.end());
    mirrorTris_.erase(std::unique(mirrorTris_.begin(), mirrorTris_.end()), mirrorTris_.end());
    std::sort(slivers_.begin(), slivers_.end());
    slivers_.erase(std::unique(slivers_.begin(), slivers_.end()), slivers_.end());
}

// Left alone: fully masked, next to a hidden triangle, on a non-manifold edge, or without triangles.
bool DynamicTopology::locked(uint32_t v) const {
    const Mesh& m = *mesh_;
    if (deadV_[v]) return true;
    if (m.maskAt(v) >= 1.0f - 1e-4f) return true;
    const IndexRing tris = m.vertexTriangles(v);
    if (tris.empty()) return true;
    if (m.hasHidden())
        for (uint32_t t : tris)
            if (m.hidden[t]) return true;
    // Each neighbour shares one (boundary) or two triangles with v; more is non-manifold. (A small table for the
    // usual valences; sorting for the rare fan with more neighbours.)
    if (tris.size() <= 32) {
        uint32_t other[96], count[96];
        int n = 0;
        for (uint32_t t : tris) {
            const glm::uvec3& tri = m.triangles[t];
            for (int c = 0; c < 3; ++c) {
                if (tri[c] == v) continue;
                int i = 0;
                while (i < n && other[i] != tri[c]) ++i;
                if (i == n) {
                    other[n] = tri[c];
                    count[n++] = 0;
                }
                if (++count[i] > 2) return true;
            }
        }
        return false;
    }
    std::vector<uint32_t>& others = lockScratch_;
    others.clear();
    for (uint32_t t : tris) {
        const glm::uvec3& tri = m.triangles[t];
        for (int c = 0; c < 3; ++c)
            if (tri[c] != v) others.push_back(tri[c]);
    }
    std::sort(others.begin(), others.end());
    for (size_t i = 0; i + 2 < others.size(); ++i)
        if (others[i] == others[i + 2]) return true;
    return false;
}

bool DynamicTopology::planeVertex(uint32_t v) const {
    for (size_t k = 0; k < mirrorMaps_.size(); ++k)
        if (mirrorOf(k, v) == v) return true;
    return false;
}

// Boundary, face group border, non-manifold, or lying in a symmetry plane.
bool DynamicTopology::featureEdge(uint32_t a, uint32_t b) const {
    uint32_t tris[4];
    const int n = edgeTriangles(a, b, tris);
    if (n != 2) return true;
    if (mesh_->facegroupAt(tris[0]) != mesh_->facegroupAt(tris[1])) return true;
    for (size_t k = 0; k < mirrorMaps_.size(); ++k)
        if (mirrorOf(k, a) == a && mirrorOf(k, b) == b) return true;
    return false;
}

// The number of feature edges at v (the other ends of the first two in `other`), or 3 for a corner: a vertex
// in a symmetry plane is a corner unless exactly two of its edges lie in that plane.
int DynamicTopology::featureEdges(uint32_t v, uint32_t* other) const {
    // (One walk of v's fan with a table on the stack, its neighbours in ring() order: featureEdge per neighbour walked the fan again
    // for each, a share of every collapse candidate's cost, #204. A fan past 32 triangles takes the long way.)
    const IndexRing fan = mesh_->vertexTriangles(v);
    if (fan.size() <= 32) {
        struct Nb { uint32_t u, count, t0, t1; };
        Nb nb[96];
        int m = 0;
        for (uint32_t t : fan) {
            const glm::uvec3& tri = mesh_->triangles[t];
            for (int c = 0; c < 3; ++c) {
                if (tri[c] == v) continue;
                int i = 0;
                while (i < m && nb[i].u != tri[c]) ++i;
                if (i == m) nb[m++] = {tri[c], 0, 0, 0};
                if (nb[i].count == 0) nb[i].t0 = t;
                else if (nb[i].count == 1) nb[i].t1 = t;
                ++nb[i].count;
            }
        }
        std::sort(nb, nb + m, [](const Nb& x, const Nb& y) { return x.u < y.u; });
        bool vOnPlane[8] = {};
        const size_t planes = std::min<size_t>(mirrorMaps_.size(), 8);
        for (size_t k = 0; k < planes; ++k) vOnPlane[k] = mirrorOf(k, v) == v;
        int n = 0;
        for (int i = 0; i < m; ++i) {
            bool feature = nb[i].count != 2 || mesh_->facegroupAt(nb[i].t0) != mesh_->facegroupAt(nb[i].t1);
            for (size_t k = 0; k < mirrorMaps_.size() && !feature; ++k)
                feature = (k < planes ? vOnPlane[k] : mirrorOf(k, v) == v) && mirrorOf(k, nb[i].u) == nb[i].u;
            if (!feature) continue;
            if (n < 2) other[n] = nb[i].u;
            ++n;
        }
        if (n == 0 && planeVertex(v)) return 3;
        return std::min(n, 3);
    }
    ring(v, scratch_);
    int n = 0;
    for (uint32_t u : scratch_)
        if (featureEdge(v, u)) {
            if (n < 2) other[n] = u;
            ++n;
        }
    if (n == 0 && planeVertex(v)) return 3;
    return std::min(n, 3);
}

bool DynamicTopology::boundaryVertex(uint32_t v) const {
    bool boundary = false;
    if (fanValence(v, &boundary) >= 0) return boundary;
    ring(v, scratch2_);
    uint32_t tris[4];
    for (uint32_t u : scratch2_)
        if (edgeTriangles(v, u, tris) == 1) return true;
    return false;
}

// v's number of neighbours (what ring() lists) and whether one of them shares a single triangle with it (boundaryVertex), in one walk
// of its fan with a table on the stack (flipGain asks for four vertices per candidate edge: sorting rings there was most of a dab's
// flip pass, #204). -1 for a fan of more than 32 triangles (the caller uses ring()).
int DynamicTopology::fanValence(uint32_t v, bool* boundary) const {
    const IndexRing tris = mesh_->vertexTriangles(v);
    if (tris.size() > 32) return -1;
    uint32_t other[96], count[96];
    int n = 0;
    for (uint32_t t : tris) {
        const glm::uvec3& tri = mesh_->triangles[t];
        for (int c = 0; c < 3; ++c) {
            if (tri[c] == v) continue;
            int i = 0;
            while (i < n && other[i] != tri[c]) ++i;
            if (i == n) other[n] = tri[c], count[n++] = 0;
            ++count[i];
        }
    }
    if (boundary) {
        *boundary = false;
        for (int i = 0; i < n && !*boundary; ++i) *boundary = count[i] == 1;
    }
    return n;
}

bool DynamicTopology::facesWithin(uint32_t v, const glm::vec3& normal, float cosine) const {
    const Mesh& m = *mesh_;
    const auto& p = m.positions;
    for (uint32_t t : m.vertexTriangles(v)) {
        const glm::uvec3& tri = m.triangles[t];
        const glm::vec3 a = p[tri.y] - p[tri.x], b = p[tri.z] - p[tri.x], c = glm::cross(a, b);
        const float l = glm::length(c);
        const float longest2 = std::max({glm::dot(a, a), glm::dot(b, b), glm::dot(b - a, b - a)});
        if (l > 0.01f * longest2 && glm::dot(c, normal) < cosine * l) return false; // (a sliver's normal is noise)
    }
    return true;
}

glm::vec3 DynamicTopology::faceNormalAt(uint32_t v) const {
    glm::vec3 n(0.0f);
    const auto& p = mesh_->positions;
    for (uint32_t t : mesh_->vertexTriangles(v)) {
        const glm::uvec3& tri = mesh_->triangles[t];
        n += glm::cross(p[tri.y] - p[tri.x], p[tri.z] - p[tri.x]);
    }
    const float len = glm::length(n);
    return len > 1e-30f ? n / len : glm::vec3(0.0f);
}

bool DynamicTopology::trace() {
    static const bool on = std::getenv("SF_DYN_TRACE") != nullptr;
    return on;
}

size_t DynamicTopology::foldsAround(std::initializer_list<uint32_t> verts) const {
    const Mesh& m = *mesh_;
    std::vector<uint32_t> tris;
    for (uint32_t v : verts) {
        if (v >= m.vertexCount() || deadV_[v]) continue;
        const IndexRing r = m.vertexTriangles(v);
        tris.insert(tris.end(), r.begin(), r.end());
    }
    std::sort(tris.begin(), tris.end());
    tris.erase(std::unique(tris.begin(), tris.end()), tris.end());
    size_t folds = 0;
    uint32_t on[4];
    auto normal = [&](uint32_t t) {
        const glm::uvec3& tri = m.triangles[t];
        const glm::vec3 n = glm::cross(m.positions[tri.y] - m.positions[tri.x], m.positions[tri.z] - m.positions[tri.x]);
        const float l = glm::length(n);
        return l > 0.0f ? n / l : glm::vec3(0.0f);
    };
    // A triangle of some shape (not a sliver, which the passes repair) against the average of its edge neighbours, where
    // those agree among themselves (a sharp crease is not a fold: the wall across it is one of three neighbours).
    for (uint32_t t : tris) {
        const glm::uvec3& tri = m.triangles[t];
        if (quality(m.positions[tri.x], m.positions[tri.y], m.positions[tri.z]) < 0.05f) continue;
        glm::vec3 avg(0.0f);
        int seen = 0;
        for (int c = 0; c < 3; ++c) {
            const int k = edgeTriangles(tri[c], tri[(c + 1) % 3], on);
            for (int i = 0; i < k && i < 4; ++i)
                if (on[i] != t) avg += normal(on[i]), ++seen;
        }
        if (seen > 0 && glm::length(avg) > 0.5f * float(seen) && glm::dot(normal(t), avg) < 0.0f) ++folds;
    }
    return folds;
}

namespace {
std::string& guardsOff() {
    static std::string names;
    return names;
}
} // namespace

void DynamicTopology::disableGuardsForTests(std::string names) { guardsOff() = std::move(names); }

bool DynamicTopology::guardOff(const char* name) {
    const std::string& off = guardsOff();
    return !off.empty() && off.find(name) != std::string::npos;
}

// ---------------------------------------------------------------------------
// Symmetry
// ---------------------------------------------------------------------------

uint32_t DynamicTopology::mirrorOf(size_t k, uint32_t v) const {
    const MirrorMap& map = mirrorMaps_[k];
    if (v < map.to.size() && map.stamp[v] == mirrorStamp_) return map.to[v];
    return k < lazyMirror_.size() && lazyMirror_[k] ? resolveMirror(k, v) : kNone;
}

void DynamicTopology::setMirror(size_t k, uint32_t v, uint32_t w) {
    MirrorMap& map = mirrorMaps_[k];
    const size_t need = size_t(std::max(v, w)) + 1;
    if (map.to.size() < need) {
        map.to.resize(need + need / 4, kNone);
        map.stamp.resize(need + need / 4, 0);
    }
    map.to[v] = w;
    map.stamp[v] = mirrorStamp_;
    // The inverse copy maps w back to v (the same map for a mirror).
    MirrorMap& back = mirrorMaps_[k < mirrorInverse_.size() ? mirrorInverse_[k] : k];
    if (back.to.size() < need) {
        back.to.resize(need + need / 4, kNone);
        back.stamp.resize(need + need / 4, 0);
    }
    back.to[w] = v;
    back.stamp[w] = mirrorStamp_;
}

// Pairs each vertex with the vertex at its mirror image (within eps_), for every mirror; only pairs that
// find each other both ways count. The match is loose because overlapping mirrored dabs near the plane don't
// move both sides exactly alike, but vertices are rarely closer than half an edge.
uint64_t DynamicTopology::gridKey(const glm::ivec3& q) {
    return (uint64_t(uint32_t(q.x) & 0x1FFFFF) << 42) | (uint64_t(uint32_t(q.y) & 0x1FFFFF) << 21) | uint64_t(uint32_t(q.z) & 0x1FFFFF);
}

size_t DynamicTopology::gridSlot(uint64_t key) const {
    const size_t mask = gridKeys_.size() - 1;
    size_t h = size_t((key * 0x9E3779B97F4A7C15ull) >> 20) & mask;
    while (gridKeys_[h] != ~uint64_t(0) && gridKeys_[h] != key) h = (h + 1) & mask;
    return h;
}

// The listed vertex nearest p, within eps_ (kNone: none; ties to the lower index).
uint32_t DynamicTopology::nearestListed(const glm::vec3& p) const {
    uint32_t best = kNone;
    float bestD = eps_ * eps_;
    const glm::vec3 f = p / gridCell_;
    const glm::ivec3 q = glm::ivec3(glm::floor(f));
    const glm::ivec3 step(f.x - float(q.x) < 0.5f ? -1 : 1, f.y - float(q.y) < 0.5f ? -1 : 1, f.z - float(q.z) < 0.5f ? -1 : 1);
    for (int c = 0; c < 8; ++c) {
        const uint64_t key = gridKey(q + glm::ivec3(c & 1 ? step.x : 0, c & 2 ? step.y : 0, c & 4 ? step.z : 0));
        const size_t h = gridSlot(key);
        if (gridKeys_[h] != key) continue;
        for (uint32_t i = gridHead_[h]; i != kNone; i = gridNext_[i]) {
            const glm::vec3 d = gridPos_[i] - p;
            const float dd = glm::dot(d, d);
            if (dd > bestD) continue;
            const uint32_t w = regionVerts_[i];
            if (dd < bestD || (best != kNone && w < best)) {
                bestD = dd;
                best = w;
            }
        }
    }
    return best;
}

void DynamicTopology::matchMirrors(const std::vector<uint32_t>& verts) {
    const Mesh& m = *mesh_;
    // A grid of cells twice the tolerance (an open-addressing table of the occupied cells): a point's nearest
    // vertex within the tolerance is in one of the 2 x 2 x 2 cells around it.
    gridCell_ = std::max(eps_ * 2.0f, 1e-12f);
    // Each occupied cell's first vertex in the table, the rest chained through gridNext_.
    size_t slots = 16;
    while (slots < verts.size() * 2) slots *= 2;
    gridKeys_.assign(slots, ~uint64_t(0));
    gridHead_.resize(slots);
    gridNext_.resize(verts.size());
    gridPos_.resize(verts.size()); // (the positions in list order: the searches read them, not the whole mesh's, scattered)
    for (uint32_t i = 0; i < verts.size(); ++i) gridPos_[i] = m.positions[verts[i]];
    for (uint32_t i = 0; i < verts.size(); ++i) {
        const uint64_t key = gridKey(glm::ivec3(glm::floor(gridPos_[i] / gridCell_)));
        const size_t h = gridSlot(key);
        gridNext_[i] = gridKeys_[h] == key ? gridHead_[h] : kNone;
        gridKeys_[h] = key;
        gridHead_[h] = i;
    }
    if (matchSlot_.size() < m.vertexCount()) matchSlot_.resize(m.vertexCount() + m.vertexCount() / 4, kNone);
    for (uint32_t i = 0; i < verts.size(); ++i) matchSlot_[verts[i]] = i;
    listed_ = verts.size();
    lazyMirror_.assign(mirrorSigns_.size(), 0);
    // Each vertex's partner is worked out in parallel (the grid is only read), then taken in order, so the pairs are
    // those the one-by-one search finds.
    std::vector<uint32_t> partner(verts.size());
    for (size_t k = 0; k < mirrorSigns_.size(); ++k) {
        const SymCopy& s = mirrorSigns_[k];
        // A mirror is its own inverse, so a pair is two vertices that find each other: worked out when an edge first asks for one
        // (mirrorOf -> resolveMirror), from the positions listed here. A refine pass lists a margin well past what it edits, and
        // pairing it all cost a Tendril refine pass a fifth of its time (#204).
        if (k < mirrorInverse_.size() && mirrorInverse_[k] == k && s.offset == glm::vec3(0.0f)) {
            lazyMirror_[k] = 1;
            continue;
        }
        poolFor(verts.size(), [&](size_t b, size_t e) {
            for (size_t i = b; i < e; ++i) partner[i] = nearestListed(s.point(gridPos_[i]));
        });
        poolFor(verts.size(), [&](size_t b, size_t e) {
            for (size_t i = b; i < e; ++i) {
                const uint32_t w = partner[i];
                partner[i] = w != kNone && nearestListed(s.inversePoint(gridPos_[matchSlot_[w]])) == verts[i] ? w : kNone;
            }
        });
        for (size_t i = 0; i < verts.size(); ++i) {
            const uint32_t v = verts[i];
            if (mirrorOf(k, v) != kNone || partner[i] == kNone) continue; // (its partner found it first)
            setMirror(k, v, partner[i]);
        }
    }
}

// Mirror k's image of listed vertex v, worked out on first use (matchMirrors), and kept: v and its partner each name the other
// when both find each other (the pairs the search of every listed vertex finds).
uint32_t DynamicTopology::resolveMirror(size_t k, uint32_t v) const {
    if (v >= seen_.size() || seen_[v] != mirrorStamp_ || listed_ == 0) return kNone; // (not listed this remesh)
    const uint32_t i = matchSlot_[v];
    const SymCopy& s = mirrorSigns_[k];
    uint32_t w = nearestListed(s.point(gridPos_[i]));
    if (w != kNone) {
        const uint32_t j = matchSlot_[w];
        if (nearestListed(s.point(gridPos_[j])) != v) w = kNone;
    }
    auto& self = const_cast<DynamicTopology&>(*this); // (a cache: the answer matchMirrors would have stored)
    if (w == kNone) self.forgetMirror(k, v);
    else self.setMirror(k, v, w);
    return w;
}

// Mirror k's image of v is none (known, not to be worked out).
void DynamicTopology::forgetMirror(size_t k, uint32_t v) {
    MirrorMap& map = mirrorMaps_[k];
    if (map.to.size() <= v) {
        const size_t need = size_t(v) + 1;
        map.to.resize(need + need / 4, kNone);
        map.stamp.resize(need + need / 4, 0);
    }
    map.to[v] = kNone;
    map.stamp[v] = mirrorStamp_;
}

// The edge a-b and its distinct mirror images (each once, either direction).
void DynamicTopology::orbit(uint32_t a, uint32_t b, std::vector<std::pair<uint32_t, uint32_t>>& out) const {
    out.assign(1, {a, b});
    orbitIncomplete_ = false;
    uint32_t tris[4];
    for (size_t k = 0; k < mirrorMaps_.size(); ++k) {
        const uint32_t ma = mirrorOf(k, a), mb = mirrorOf(k, b);
        if (ma == kNone || mb == kNone || ma == mb || edgeTriangles(ma, mb, tris) == 0) {
            orbitIncomplete_ = true;
            continue;
        }
        bool seen = false;
        for (const auto& e : out) seen = seen || (e.first == ma && e.second == mb) || (e.first == mb && e.second == ma);
        if (!seen && edgeTriangles(ma, mb, tris) > 0) out.emplace_back(ma, mb);
    }
}

bool DynamicTopology::orbitSharesTriangle(const std::vector<std::pair<uint32_t, uint32_t>>& edges) const {
    uint32_t ti[4], tj[4];
    for (size_t i = 0; i < edges.size(); ++i) {
        const int ni = std::min(4, edgeTriangles(edges[i].first, edges[i].second, ti));
        for (size_t j = i + 1; j < edges.size(); ++j) {
            const int nj = std::min(4, edgeTriangles(edges[j].first, edges[j].second, tj));
            for (int x = 0; x < ni; ++x)
                for (int y = 0; y < nj; ++y)
                    if (ti[x] == tj[y]) return true;
            // Sharing a vertex is enough to make the order of the two operations matter.
            const auto& e = edges[i];
            const auto& f = edges[j];
            if (e.first == f.first || e.first == f.second || e.second == f.first || e.second == f.second) return true;
        }
    }
    return false;
}

// ---------------------------------------------------------------------------
// Operations
// ---------------------------------------------------------------------------

// Splits edge a-b at its midpoint: each triangle on it becomes two. Returns the new vertex (kNone if the
// edge isn't a manifold one).
uint32_t DynamicTopology::split(uint32_t a, uint32_t b) {
    Mesh& m = *mesh_;
    uint32_t tris[4];
    const int n = edgeTriangles(a, b, tris);
    if (n < 1 || n > 2) return kNone;
    // On the curve the end normals describe (a PN-triangle edge's midpoint), not the chord: splitting a
    // coarse curved surface then keeps it round instead of showing its old flat facets. Kept within a quarter
    // of the edge, for creases.
    const glm::vec3 pa = m.positions[a], pb = m.positions[b];
    glm::vec3 bend(0.0f);
    // No curve at or beside a sharp edge (a thin wall's rim, a box corner): the normal there is halfway between the faces, and
    // a midpoint bent along it leaves the flat faces; on a thin wall the slivers that grew from it crossed and knotted (#244).
    const bool keep = keepSharp && !guardOff("crease") && m.normals.size() == m.vertexCount();
    const bool sharp = keep && !(facesWithin(a, m.normals[a], kSharpCos) && facesWithin(b, m.normals[b], kSharpCos));
    if (!sharp && m.normals.size() == m.vertexCount()) {
        const glm::vec3 na = m.normals[a], nb = m.normals[b], e = pb - pa;
        // Only the curve both ends agree on (on an arc they lean apart by the same angle): the smaller lean, none where only
        // one end leans (a long edge from a flat face to fine triangles whose normals say nothing about its length).
        float ha = -glm::dot(e, na), hb = glm::dot(e, nb);
        if (keep) ha = hb = ha * hb > 0.0f ? (std::abs(ha) < std::abs(hb) ? ha : hb) : 0.0f;
        bend = (na * ha + nb * hb) * 0.125f;
        const float len = glm::length(bend), limit = 0.25f * glm::length(e);
        if (!std::isfinite(len)) bend = glm::vec3(0.0f);
        else if (len > limit) bend *= limit / len;
    }
    // A corner across the edge gains a spoke: splitting a long sliver over and over gave its apex one spoke per split (a fan of
    // thousands in one Clay dab on the painted head, #244), so an apex at kMaxValence is left (the collapse and flip passes
    // reshape the sliver; one that does not shrink is left, as a needle is).
    if (!guardOff("valence"))
        for (int i = 0; i < n; ++i) {
            const glm::uvec3& tri = m.triangles[tris[i]];
            for (int k = 0; k < 3; ++k)
                if (tri[k] != a && tri[k] != b && m.vertexTriangles(tri[k]).size() >= kMaxValence) return kNone;
        }
    glm::vec3 mid = (pa + pb) * 0.5f + bend;
    // The bend must leave the four new triangles facing the way their neighbours do (where the end normals are off, as at
    // a fold or a crease the brush just made, a bent midpoint can turn one against the surface); else the chord's midpoint.
    if (bend != glm::vec3(0.0f) && !guardOff("split")) {
        const float minArea0 = 1e-4f * target_ * target_;
        glm::vec3 across[2] = {glm::vec3(0.0f), glm::vec3(0.0f)};
        uint32_t c[2] = {kNone, kNone};
        for (int i = 0; i < n; ++i) {
            const glm::uvec3& tri = m.triangles[tris[i]];
            for (int k = 0; k < 3; ++k)
                if (tri[k] != a && tri[k] != b) c[i] = tri[k];
            across[i] = glm::cross(m.positions[tri.y] - m.positions[tri.x], m.positions[tri.z] - m.positions[tri.x]);
        }
        bool fold = false;
        for (int i = 0; i < n && !fold; ++i) {
            const float l = glm::length(across[i]);
            if (l < minArea0) continue;
            const glm::vec3 pc = m.positions[c[i]];
            // The two halves, wound like their parent (the parent's normal is `across[i]`): each must face as the parent did.
            const glm::vec3 h1 = glm::cross(mid - pa, pc - pa), h2 = glm::cross(pb - mid, pc - mid);
            const glm::vec3 parent = glm::dot(glm::cross(pb - pa, pc - pa), across[i]) >= 0.0f ? across[i] : -across[i];
            for (const glm::vec3& h : {h1, h2}) {
                const float lh = glm::length(h);
                if (lh >= minArea0 && glm::dot(h, parent) < kFoldDot * lh * l) fold = true;
            }
        }
        if (fold) mid = (pa + pb) * 0.5f;
    }
    // Splitting a triangle squashed flat only makes more flat ones (collapses and flips repair those).
    const float minArea = 1e-6f * target_ * target_;
    for (int i = 0; i < n; ++i) {
        const glm::uvec3& tri = m.triangles[tris[i]];
        uint32_t c = tri.x;
        for (int k = 0; k < 3; ++k)
            if (tri[k] != a && tri[k] != b) c = tri[k];
        const glm::vec3 pc = m.positions[c];
        if (glm::length(glm::cross(mid - pa, pc - pa)) < minArea || glm::length(glm::cross(pb - mid, pc - mid)) < minArea) return kNone;
    }
    const size_t foldsBefore = trace() ? foldsAround({a, b}) : 0;
    const uint32_t v = newVertex();
    interpolateVertex(v, a, b, 0.5f, mid);
    if (!m.base.empty()) m.base[v] += mid - (pa + pb) * 0.5f; // (sculpt layers: positions stay base + offsets)
    // Beside a sharp edge the midpoint takes the normal of the faces it lies on, not the ends' average: a split next to it in
    // the same dab would else curve a flat face toward the tilted one.
    if (sharp) {
        glm::vec3 faces(0.0f); // (by area: a sliver's noisy normal counts for next to nothing)
        float area = 0.0f;
        for (int i = 0; i < n; ++i) {
            const glm::uvec3& tri = m.triangles[tris[i]];
            const glm::vec3 c = glm::cross(m.positions[tri.y] - m.positions[tri.x], m.positions[tri.z] - m.positions[tri.x]);
            faces += c;
            area += glm::length(c);
        }
        const float l = glm::length(faces);
        if (l > 0.1f * area && l > 0.0f) m.normals[v] = faces / l; // (faces back to back have no normal between them)
    }
    for (int i = 0; i < n; ++i) {
        const uint32_t t = tris[i];
        glm::uvec3 tri = m.triangles[t];
        int k = 0;
        while (k < 3 && !((tri[k] == a && tri[(k + 1) % 3] == b) || (tri[k] == b && tri[(k + 1) % 3] == a))) ++k;
        if (k == 3) continue;
        const uint32_t x = tri[k], y = tri[(k + 1) % 3], c = tri[(k + 2) % 3];
        glm::uvec3 first = tri;
        first[(k + 1) % 3] = v; // (x, v, c) in t's own rotation
        setTriangle(t, first);
        newTriangle(glm::uvec3(v, y, c), t);
        (void)x;
    }
    ++stats.splits;
    ++ops_;
    if (trace()) {
        for (uint32_t w : {a, b}) {
            ring(w, ringB_);
            if (ringB_.size() > 12) std::printf("[dyn] split %u-%u left %u at valence %zu%s\n", a, b, w, ringB_.size(), boundaryVertex(w) ? " (boundary)" : "");
        }
        for (int i = 0; i < n; ++i)
            for (int k = 0; k < 3; ++k) {
                const uint32_t w = m.triangles[tris[i]][k];
                if (w == a || w == b || w == v) continue;
                ring(w, ringB_);
                if (ringB_.size() > 12) std::printf("[dyn] split %u-%u left corner %u at valence %zu%s\n", a, b, w, ringB_.size(), boundaryVertex(w) ? " (boundary)" : "");
            }
        const size_t after = foldsAround({a, b, v});
        if (after > foldsBefore)
            std::printf("[dyn] split %u-%u -> %u made a fold (%zu -> %zu), bend %.3f of the edge\n", a, b, v, foldsBefore, after, glm::length(mid - (pa + pb) * 0.5f) / std::max(glm::length(pb - pa), 1e-12f));
    }
    return v;
}

void DynamicTopology::pushEdgesAround(uint32_t v, bool longer) {
    ring(v, scratch2_);
    for (uint32_t u : scratch2_) {
        if (deadV_[u] || !candidate(v, u)) continue;
        const float l = len2(v, u);
        // (Refine only, the collapses' neighbours: squashed past refineCollapse, as the region's own; nothing else is coarsened.)
        if (longer ? l > splitLen2_ : l < (refineOnly && refineCollapse > 0.0f ? refineCollapse * refineCollapse : collapseLen2_)) {
            heap_.push_back({longer ? l : -l, std::min(u, v), std::max(u, v)});
            std::push_heap(heap_.begin(), heap_.end(), [](const Edge& x, const Edge& y) {
                return x.len2 != y.len2 ? x.len2 < y.len2 : x.a != y.a ? x.a > y.a : x.b > y.b;
            });
        }
    }
}

void DynamicTopology::splitOrbit(uint32_t a, uint32_t b, int depth) {
    std::vector<std::pair<uint32_t, uint32_t>> edges;
    orbit(a, b, edges);
    // Two images of the edge on one triangle (a triangle across the symmetry plane): split its third edge,
    // which crosses the plane, first, so the two images end up apart and the result stays mirrored.
    if (edges.size() > 1 && depth < 3) {
        uint32_t ti[4], tj[4];
        bool again = false;
        for (size_t i = 0; i < edges.size() && !again; ++i) {
            const int ni = std::min(4, edgeTriangles(edges[i].first, edges[i].second, ti));
            for (size_t j = i + 1; j < edges.size() && !again; ++j) {
                const int nj = std::min(4, edgeTriangles(edges[j].first, edges[j].second, tj));
                for (int x = 0; x < ni && !again; ++x)
                    for (int y = 0; y < nj && !again; ++y) {
                        if (ti[x] != tj[y]) continue;
                        const glm::uvec3 tri = mesh_->triangles[ti[x]];
                        // The corner on neither edge... the third edge joins the two corners other than the shared one.
                        uint32_t shared = kNone;
                        for (uint32_t c : {edges[i].first, edges[i].second})
                            if (c == edges[j].first || c == edges[j].second) shared = c;
                        if (shared == kNone) continue;
                        uint32_t p = kNone, q = kNone;
                        for (int c = 0; c < 3; ++c)
                            if (tri[c] != shared) (p == kNone ? p : q) = tri[c];
                        if (p != kNone && q != kNone && !locked(p) && !locked(q)) {
                            splitOrbit(p, q, depth + 1);
                            again = true;
                        }
                    }
            }
        }
        if (again) orbit(a, b, edges);
    }
    if (orbitIncomplete_ && !mirrorMaps_.empty()) ++stats.unpaired;
    std::vector<uint32_t> made(edges.size(), kNone);
    uint32_t tris[4];
    for (size_t i = 0; i < edges.size(); ++i) {
        const auto [x, y] = edges[i];
        const int n = edgeTriangles(x, y, tris);
        if (n < 1 || n > 2 || locked(x) || locked(y)) continue;
        made[i] = split(x, y);
    }
    // The new vertices are each other's mirror images as their edges were.
    for (size_t k = 0; k < mirrorMaps_.size(); ++k)
        for (size_t i = 0; i < edges.size(); ++i) {
            if (made[i] == kNone) continue;
            const uint32_t ma = mirrorOf(k, edges[i].first), mb = mirrorOf(k, edges[i].second);
            for (size_t j = 0; j < edges.size(); ++j)
                if (made[j] != kNone && ((edges[j].first == ma && edges[j].second == mb) ||
                                         (edges[j].first == mb && edges[j].second == ma)))
                    setMirror(k, made[i], made[j]);
        }
    for (uint32_t v : made)
        if (v != kNone) pushEdgesAround(v, true);
}

void DynamicTopology::splitPass() {
    heap_.clear();
    uint32_t tris[4];
    for (uint32_t t : regionTris_) {
        const glm::uvec3 tri = mesh_->triangles[t];
        for (int c = 0; c < 3; ++c) {
            const uint32_t a = tri[c], b = tri[(c + 1) % 3];
            // Each edge once: from the triangle where it runs upwards (a boundary edge from its only one).
            const float l = len2(a, b); // (the length first: most edges are not long, and edgeTriangles walks a fan)
            if (l <= splitLen2_ || (a > b && edgeTriangles(a, b, tris) != 1)) continue;
            if (inside(a, b)) heap_.push_back({l, std::min(a, b), std::max(a, b)});
        }
    }
    // Under the mirror images: only edges whose image on the brush's side is missing (the others are split
    // with it, by splitOrbit).
    for (uint32_t t : mirrorTris_) {
        const glm::uvec3 tri = mesh_->triangles[t];
        for (int c = 0; c < 3; ++c) {
            const uint32_t a = tri[c], b = tri[(c + 1) % 3];
            const float l = len2(a, b);
            if (l <= splitLen2_ || (a > b && edgeTriangles(a, b, tris) != 1)) continue;
            if (!inside(a, b) && candidate(a, b)) heap_.push_back({l, std::min(a, b), std::max(a, b)});
        }
    }
    auto less = [](const Edge& x, const Edge& y) {
        return x.len2 != y.len2 ? x.len2 < y.len2 : x.a != y.a ? x.a > y.a : x.b > y.b;
    };
    std::make_heap(heap_.begin(), heap_.end(), less);
    size_t tries = 0; // (candidates that fail don't count as operations: bound them too, see kTriesPerOp)
    while (!heap_.empty() && ops_ < maxOps_ && tries++ < maxOps_ * kTriesPerOp) {
        std::pop_heap(heap_.begin(), heap_.end(), less);
        const Edge e = heap_.back();
        heap_.pop_back();
        if (deadV_[e.a] || deadV_[e.b]) continue;
        const int n = edgeTriangles(e.a, e.b, tris);
        if (n < 1 || n > 2 || len2(e.a, e.b) <= splitLen2_) continue;
        if (locked(e.a) || locked(e.b)) continue;
        // A long edge of needles only (a hair-thin strand, a sliver fan): splitting it makes two needles and a vertex more,
        // every dab, at one vertex (#244's fan and its triangle count); the collapse and dissolve passes take needles apart.
        if (!guardOff("needle") && !refineOnly) {
            bool needles = true;
            for (int i = 0; i < n && needles; ++i) needles = needleTriangle(tris[i]);
            if (needles) continue;
        }
        splitOrbit(e.a, e.b, 0);
    }
}

// Which end of edge a-b goes and where the other one ends up: a free vertex (no feature edges) goes onto a
// feature vertex, or both meet at the midpoint; a vertex on a feature curve (two feature edges) only slides
// along it onto the next vertex of the curve; corners stay.
bool DynamicTopology::collapseTarget(uint32_t a, uint32_t b, uint32_t& keep, uint32_t& drop, glm::vec3& p) const {
    uint32_t oa[2], ob[2];
    const int fa = featureEdges(a, oa), fb = featureEdges(b, ob);
    const auto& pos = mesh_->positions;
    if (fa == 0 && fb == 0) {
        keep = std::min(a, b);
        drop = std::max(a, b);
        p = (pos[a] + pos[b]) * 0.5f;
        return true;
    }
    if (fa == 0) {
        keep = b, drop = a, p = pos[b];
        return true;
    }
    if (fb == 0) {
        keep = a, drop = b, p = pos[a];
        return true;
    }
    if (!featureEdge(a, b)) return false;
    if (fa == 2 && (oa[0] == b || oa[1] == b)) {
        keep = b, drop = a, p = pos[b];
        return true;
    }
    if (fb == 2 && (ob[0] == a || ob[1] == a)) {
        keep = a, drop = b, p = pos[a];
        return true;
    }
    return false;
}

// The topology half of canCollapse: the edge is a manifold one, and merging its ends neither pinches the surface nor
// leaves a vertex with fewer than three neighbours. (Leaves the ends' rings in ringA_ and ringB_.)
bool DynamicTopology::collapseKeepsTopology(uint32_t keep, uint32_t drop) const {
    const Mesh& m = *mesh_;
    uint32_t tris[4];
    const int n = edgeTriangles(keep, drop, tris);
    if (n < 1 || n > 2) return false;
    uint32_t opposite[2] = {kNone, kNone};
    for (int i = 0; i < n; ++i) {
        const glm::uvec3& tri = m.triangles[tris[i]];
        for (int c = 0; c < 3; ++c)
            if (tri[c] != keep && tri[c] != drop) opposite[i] = tri[c];
        if (opposite[i] == kNone) return false;
    }
    if (n == 2 && opposite[0] == opposite[1]) return false;
    std::vector<uint32_t>& rk = ringA_;
    std::vector<uint32_t>& rd = ringB_;
    ring(keep, rk);
    ring(drop, rd);
    // Link condition: the ends share exactly the neighbours across the edge's triangles (else the surface
    // would pinch).
    size_t common = 0;
    for (uint32_t u : rk)
        if (std::binary_search(rd.begin(), rd.end(), u)) {
            if (u != opposite[0] && u != opposite[1]) return false;
            ++common;
        }
    if (common != size_t(n)) return false;
    // Nobody left with fewer than three neighbours (no flat double triangles).
    if (rk.size() + rd.size() - size_t(n) - 2 < 3) return false;
    std::vector<uint32_t>& ro = ringC_;
    for (int i = 0; i < n; ++i) {
        ring(opposite[i], ro);
        if (ro.size() <= 3) return false;
    }
    if (n == 1 && (rk.size() < 3 || rd.size() < 3)) return false;
    return true;
}

// Tendril's refine (refineCollapse): a collapse or relax move leaves each triangle within 60 degrees of its fan's summed normal.
constexpr float kFanFacing = 0.5f;

bool DynamicTopology::canCollapse(uint32_t keep, uint32_t drop, const glm::vec3& p) const {
    // (The tests are independent: the cheapest that fails most comes first. A pass tries far more collapses than it makes, and
    // most are turned down for a triangle they would leave poor, known before either end's ring is listed: #204.)
    const Mesh& m = *mesh_;
    uint32_t tris[4];
    const int n = edgeTriangles(keep, drop, tris);
    if (n < 1 || n > 2) return false;
    const auto& pos = m.positions;
    // No triangle turned over or made degenerate or much worse.
    const float minArea = 1e-4f * target_ * target_;
    // (Tendril's refine, refineCollapse: also none turned away from the fan as a whole. A pull bends the surface hard where it
    // squeezes it, and a triangle turned by less than the test below allows can still fold over its neighbour there: #204.)
    glm::vec3 fan(0.0f);
    if (refineOnly && refineCollapse > 0.0f)
        for (uint32_t v : {keep, drop})
            for (uint32_t t : m.vertexTriangles(v)) {
                if (v == drop && (t == tris[0] || (n == 2 && t == tris[1]))) continue; // (counted once, from keep)
                const glm::uvec3& tri = m.triangles[t];
                fan += glm::cross(pos[tri.y] - pos[tri.x], pos[tri.z] - pos[tri.x]);
            }
    const float fanLen = glm::length(fan);
    for (uint32_t v : {keep, drop})
        for (uint32_t t : m.vertexTriangles(v)) {
            if (t == tris[0] || (n == 2 && t == tris[1])) continue;
            const glm::uvec3& tri = m.triangles[t];
            glm::vec3 q[3], o[3];
            for (int c = 0; c < 3; ++c) {
                o[c] = pos[tri[c]];
                q[c] = tri[c] == keep || tri[c] == drop ? p : o[c];
            }
            const glm::vec3 nOld = glm::cross(o[1] - o[0], o[2] - o[0]);
            const glm::vec3 nNew = glm::cross(q[1] - q[0], q[2] - q[0]);
            const float lNew = glm::length(nNew), lOld = glm::length(nOld);
            if (lNew < minArea && lNew < lOld * 0.999f) return false;
            // (A triangle already squashed flat has no direction to keep: it is being repaired, not turned over.)
            if (lOld >= minArea && glm::dot(nOld, nNew) <= 0.3f * lOld * lNew) return false;
            if (fanLen > 0.0f && glm::dot(fan, nNew) <= kFanFacing * fanLen * lNew) return false;
            const float qNew = quality(q[0], q[1], q[2]);
            if (qNew < 0.1f && qNew < quality(o[0], o[1], o[2])) return false;
        }
    // No fan: the merged vertex's triangles (both ends' less the shared ones) stay within kMaxCollapseValence, unless an end was past it
    // already and this does not make it worse (a hub the collapses grew, each one walking the whole fan: seconds a dab, #244).
    if (!guardOff("valence")) {
        const size_t tk = m.vertexTriangles(keep).size(), td = m.vertexTriangles(drop).size();
        const size_t merged = tk + td - size_t(2 * n);
        if (merged > kMaxCollapseValence && merged > std::max(tk, td)) return false;
    }
    if (!collapseKeepsTopology(keep, drop)) return false;
    const std::vector<uint32_t>& rk = ringA_; // (the rings collapseKeepsTopology just listed)
    const std::vector<uint32_t>& rd = ringB_;
    // No long edge. (Only what the collapse makes worse counts: merging two vertices at one point moves nothing.)
    for (uint32_t end : {keep, drop})
        for (uint32_t u : end == keep ? rk : rd)
            if (u != keep && u != drop) {
                const glm::vec3 d = pos[u] - p;
                const float l = glm::dot(d, d);
                if (l >= splitLen2_ && l > len2(u, end) * 1.0001f) return false;
            }
    return true;
}

void DynamicTopology::collapse(uint32_t keep, uint32_t drop, const glm::vec3& p) {
    Mesh& m = *mesh_;
    uint32_t tris[4];
    const size_t foldsBefore = trace() ? foldsAround({keep, drop}) : 0;
    const int n = edgeTriangles(keep, drop, tris);
    for (int i = 0; i < n && i < 2; ++i) killTriangle(tris[i]);
    const IndexRing around = m.vertexTriangles(drop);
    std::vector<uint32_t>& list = ringA_;
    list.assign(around.begin(), around.end());
    for (uint32_t t : list) {
        glm::uvec3 tri = m.triangles[t];
        for (int c = 0; c < 3; ++c)
            if (tri[c] == drop) tri[c] = keep;
        setTriangle(t, tri);
    }
    const bool midpoint = p != m.positions[keep];
    if (midpoint) interpolateVertex(keep, keep, drop, 0.5f, p);
    markVertex(keep);
    killVertex(drop);
    ++stats.collapses;
    ++ops_;
    if (trace()) {
        const size_t after = foldsAround({keep});
        if (after > foldsBefore) std::printf("[dyn] collapse %u<-%u (%s) made a fold (%zu -> %zu)\n", keep, drop, midpoint ? "midpoint" : "onto keep", foldsBefore, after);
        ring(keep, ringB_);
        if (ringB_.size() > 12) std::printf("[dyn] collapse %u<-%u (%s) left valence %zu%s\n", keep, drop, midpoint ? "midpoint" : "onto keep", ringB_.size(), boundaryVertex(keep) ? " (boundary)" : "");
    }
}

void DynamicTopology::collapsePass() {
    heap_.clear();
    // (Refine only: the region's edges only where squashed under refineCollapse; slivers as always.)
    const float regionLen2 = refineOnly ? refineCollapse * refineCollapse : collapseLen2_; // (0 with refineCollapse 0: the loops below stop at once)
    uint32_t tris[4];
    for (uint32_t t : regionTris_) {
        if (refineOnly && refineCollapse <= 0.0f) break; // (refine only: slivers alone, below)
        if (t >= mesh_->triangleCount() || deadT_[t]) continue;
        const glm::uvec3 tri = mesh_->triangles[t];
        for (int c = 0; c < 3; ++c) {
            const uint32_t a = tri[c], b = tri[(c + 1) % 3];
            const float l = len2(a, b); // (as in splitPass: the length first)
            if (l >= regionLen2 || (a > b && edgeTriangles(a, b, tris) != 1)) continue;
            if (inside(a, b)) heap_.push_back({-l, std::min(a, b), std::max(a, b)});
        }
    }
    for (uint32_t t : mirrorTris_) { // (as in splitPass)
        if (refineOnly && refineCollapse <= 0.0f) break;
        if (t >= mesh_->triangleCount() || deadT_[t]) continue;
        const glm::uvec3 tri = mesh_->triangles[t];
        for (int c = 0; c < 3; ++c) {
            const uint32_t a = tri[c], b = tri[(c + 1) % 3];
            const float l = len2(a, b);
            if (l >= regionLen2 || (a > b && edgeTriangles(a, b, tris) != 1)) continue;
            if (!inside(a, b) && candidate(a, b)) heap_.push_back({-l, std::min(a, b), std::max(a, b)});
        }
    }
    for (uint32_t t : slivers_) {
        if (t >= mesh_->triangleCount() || deadT_[t]) continue;
        const glm::uvec3 tri = mesh_->triangles[t];
        for (int c = 0; c < 3; ++c) {
            const uint32_t a = tri[c], b = tri[(c + 1) % 3];
            const float l = len2(a, b);
            if (l < collapseLen2_ && inside(a, b, true)) heap_.push_back({-l, std::min(a, b), std::max(a, b)});
        }
    }
    auto less = [](const Edge& x, const Edge& y) {
        return x.len2 != y.len2 ? x.len2 < y.len2 : x.a != y.a ? x.a > y.a : x.b > y.b;
    };
    std::make_heap(heap_.begin(), heap_.end(), less);
    std::vector<std::pair<uint32_t, uint32_t>> edges;
    struct Plan {
        uint32_t keep, drop;
        glm::vec3 p;
    };
    std::vector<Plan> plans;
    size_t tries = 0;
    while (!heap_.empty() && ops_ < maxOps_ && tries++ < maxOps_ * kTriesPerOp) {
        std::pop_heap(heap_.begin(), heap_.end(), less);
        const Edge e = heap_.back();
        heap_.pop_back();
        if (deadV_[e.a] || deadV_[e.b]) continue;
        const int n = edgeTriangles(e.a, e.b, tris);
        if (n < 1 || n > 2 || len2(e.a, e.b) >= collapseLen2_) continue;
        if (locked(e.a) || locked(e.b)) continue;
        ++stats.collapseTries;
        orbit(e.a, e.b, edges);
        if (edges.size() > 1 && orbitSharesTriangle(edges)) continue; // at the symmetry plane: leave it
        plans.clear();
        bool ok = true;
        for (const auto& [x, y] : edges) {
            Plan pl;
            if (locked(x) || locked(y) || !collapseTarget(x, y, pl.keep, pl.drop, pl.p) || !canCollapse(pl.keep, pl.drop, pl.p)) {
                ok = false;
                break;
            }
            plans.push_back(pl);
        }
        if (!ok) continue;
        if (orbitIncomplete_ && !mirrorMaps_.empty()) ++stats.unpaired;
        for (size_t i = 0; i < plans.size(); ++i) {
            const Plan& pl = plans[i];
            if (deadV_[pl.keep] || deadV_[pl.drop]) continue;
            if (i > 0 && !canCollapse(pl.keep, pl.drop, pl.p)) continue; // (the first changed its surroundings)
            collapse(pl.keep, pl.drop, pl.p);
            pushEdgesAround(pl.keep, false);
        }
    }
}

// A needle: a triangle whose height over its longest edge is under kNeedleWidth of the target edge length (a hair-thin
// strip: its two long edges run side by side). Even triangles are around 0.8 of the target, a sliver a repair pass
// still has to look at is above this.
bool DynamicTopology::needleTriangle(uint32_t t) const {
    const auto& p = mesh_->positions;
    const glm::uvec3& tri = mesh_->triangles[t];
    const glm::vec3 e0 = p[tri.y] - p[tri.x], e1 = p[tri.z] - p[tri.y], e2 = p[tri.x] - p[tri.z];
    const float longest2 = std::max({glm::dot(e0, e0), glm::dot(e1, e1), glm::dot(e2, e2)});
    const float area2 = glm::length(glm::cross(e0, -e2));
    // (height = area2 / longest edge)
    const float w = kNeedleWidth * target_;
    return area2 * area2 < w * w * longest2;
}

// Smooth with Dynamic on, a neck thinned to nothing: the ring of vertices round it has shrunk to a few tiny edges, and every
// triangle across it is a sliver (one tiny edge, two long), which the collapse pass cannot take without pinching the surface
// shut (the ring would end as a three-cycle that is not a face). The tiny ring is cut out, with the whole hair-thin strand it is
// part of: its vertices and the triangles touching them go, and each of the two open ends is capped, so the neck becomes a clean
// cut with both sides closed. A tiny knot (one loop round it) or anything odd is left to the other passes.
//
// With symmetry a neck and its copies are cut together, so the sides stay alike; one that lies in a mirror plane or crosses it is
// its own copy. (The cut stopped at any symmetry before: X is on by default, and a member's cylinder never came apart.)

// The neck round `verts` (sorted): the triangles touching them and the two loops left when those are gone. False when it is not
// a clean ring of the surface (locked, a border, a knot, more or fewer than two loops). `sides` 1: a hair with a free end, one loop.
bool DynamicTopology::planNeck(std::vector<uint32_t> verts, NeckPlan& out, size_t sides) const {
    const Mesh& m = *mesh_;
    if (verts.size() < 3 || verts.size() > 600) return false;
    auto inCluster = [&](uint32_t v) { return std::binary_search(verts.begin(), verts.end(), v); };
    std::vector<uint32_t> star;
    for (uint32_t v : verts) {
        if (deadV_[v] || locked(v) || boundaryVertex(v)) return false;
        const IndexRing fan = m.vertexTriangles(v);
        for (uint32_t t : fan) {
            if (m.facegroupAt(t) != m.facegroupAt(fan[0])) return false; // (a face group border: a feature; a mirror plane is not one here)
            star.push_back(t);
        }
    }
    std::sort(star.begin(), star.end());
    star.erase(std::unique(star.begin(), star.end()), star.end());
    if (star.size() > 4000) return false;
    // The loops: the edge each one-corner triangle has opposite its cluster corner, and the triangle outside across it.
    std::map<uint32_t, uint32_t> next, like;
    auto cornersIn = [&](const glm::uvec3& tri) { return int(inCluster(tri.x)) + int(inCluster(tri.y)) + int(inCluster(tri.z)); };
    for (uint32_t t : star) {
        const glm::uvec3 tri = m.triangles[t];
        if (cornersIn(tri) != 1) continue;
        for (int c = 0; c < 3; ++c) {
            const uint32_t x = tri[c], y = tri[(c + 1) % 3];
            if (inCluster(x) || inCluster(y)) continue;
            uint32_t two[4];
            if (!next.emplace(x, y).second || edgeTriangles(x, y, two) != 2) return false;
            like[x] = two[0] == t ? two[1] : two[0];
        }
    }
    // Triangles with two cluster corners put their third corner on a loop as well (else the shape is not a clean ring).
    for (uint32_t t : star)
        for (int c = 0; c < 3; ++c)
            if (const uint32_t v = m.triangles[t][c]; !inCluster(v) && !next.count(v)) return false;
    if (next.size() < 3 * sides) return false;
    std::set<uint32_t> ends;
    for (const auto& [x, y] : next)
        if (!ends.insert(y).second) return false;
    std::set<uint32_t> seen;
    size_t loops = 0;
    for (const auto& [start, nx] : next) {
        if (seen.count(start)) continue;
        if (loops == sides) return false;
        std::vector<uint32_t> loop;
        uint32_t v = start;
        while (seen.insert(v).second) {
            loop.push_back(v);
            const auto it = next.find(v);
            if (it == next.end()) return false;
            v = it->second;
        }
        if (v != start || loop.size() < 3 || loop.size() > 40) return false;
        out.like[loops] = like[start];
        out.loops[loops++] = std::move(loop);
    }
    if (loops != sides) return false;
    if (sides == 1) out.loops[1].clear();
    out.sides = sides;
    out.verts = std::move(verts);
    out.star = std::move(star);
    return true;
}

// The rings beside the neck that are as thin as it is join it, one after another: a strand goes whole, to where the form is solid.
// Both sides together first (a neck across a mirror plane stays even), then each on its own: one that meets something odd does not
// hold the other back (it left a whisker on one half).
void DynamicTopology::growNeck(NeckPlan& neck) const {
    const auto& p = mesh_->positions;
    auto centre = [&](const std::vector<uint32_t>& vs) {
        glm::vec3 c(0.0f);
        for (uint32_t v : vs) c += p[v];
        return c / float(vs.size());
    };
    const float thin = 0.15f * target_;
    for (int step = 0; step < 200; ++step) {
        const glm::vec3 from = centre(neck.verts);
        const std::vector<uint32_t>* sides[2] = {nullptr, nullptr};
        size_t count = 0;
        for (const std::vector<uint32_t>& loop : neck.loops) {
            const glm::vec3 c = centre(loop), d = c - from;
            const float len = glm::length(d);
            const glm::vec3 axis = len > 1e-12f ? d / len : glm::vec3(0.0f);
            float across = 0.0f; // (how far the ring's vertices are from the strand's line: along it they may lie far apart)
            for (uint32_t v : loop) {
                const glm::vec3 e = p[v] - c;
                across = std::max(across, glm::length(e - axis * glm::dot(e, axis)));
            }
            if (across < thin) sides[count++] = &loop;
        }
        auto widen = [&](const std::vector<uint32_t>* a, const std::vector<uint32_t>* b) {
            std::vector<uint32_t> verts = neck.verts;
            for (const std::vector<uint32_t>* loop : {a, b})
                if (loop) verts.insert(verts.end(), loop->begin(), loop->end());
            std::sort(verts.begin(), verts.end());
            verts.erase(std::unique(verts.begin(), verts.end()), verts.end());
            NeckPlan wider;
            if (!planNeck(std::move(verts), wider)) return false;
            neck = std::move(wider);
            return true;
        };
        if (count == 0) return;
        if (widen(sides[0], sides[1])) continue;
        if (count < 2 || !(widen(sides[0], nullptr) || widen(sides[1], nullptr))) return;
    }
}

// A neck that is cut leaves no taper behind: each side goes back, ring by ring, to where the form is an edge out from its line (or, once
// half an edge out, no longer widens: a finger worn through keeps its length). It may lie a little outside the brush: up to a radius from
// where the neck ends on that side. A side that finds no such place stays as it is, only the neck is cut there.
void DynamicTopology::trimStumps(NeckPlan& neck) const {
    const auto& p = mesh_->positions;
    auto centre = [&](const std::vector<uint32_t>& vs) {
        glm::vec3 c(0.0f);
        for (uint32_t v : vs) c += p[v];
        return c / float(vs.size());
    };
    auto trim = [&](size_t side) {
        const std::vector<uint32_t> fixed = neck.loops[1 - side];
        std::vector<uint32_t> verts = neck.verts, loop = neck.loops[side]; // (what goes so far, and the next ring)
        const glm::vec3 from = centre(loop);
        NeckPlan best, plan = neck;
        bool clean = true, found = false;
        float last = 0.0f;
        for (int step = 0, odd = 0; step < 100; ++step) {
            if (clean) {
                const glm::vec3 c = centre(loop), d = c - centre(plan.verts);
                const float len = glm::length(d);
                const glm::vec3 axis = len > 1e-12f ? d / len : glm::vec3(0.0f);
                float across = 0.0f; // (off the stump's own line: a loop that runs up and down it is not wide)
                for (uint32_t v : loop) {
                    const glm::vec3 e = p[v] - c;
                    across = std::max(across, glm::length(e - axis * glm::dot(e, axis)));
                }
                if (across < 0.5f * target_) found = false; // (what was wide enough is a bead: the form is thin again behind it)
                else if (found && across > 0.85f * last && across < 1.15f * last) break;
                else best = plan, found = true;
                if (across >= target_) break;
                last = across;
            }
            for (uint32_t v : loop)
                if (glm::distance(p[v], from) > radius_) step = 100;
            if (step >= 100) break;
            verts.insert(verts.end(), loop.begin(), loop.end());
            std::sort(verts.begin(), verts.end());
            verts.erase(std::unique(verts.begin(), verts.end()), verts.end());
            NeckPlan wider;
            clean = planNeck(verts, wider, neck.sides) && (neck.sides == 1 || wider.loops[0] == fixed || wider.loops[1] == fixed);
            if (clean) {
                odd = 0;
                loop = wider.loops[neck.sides == 2 && wider.loops[0] == fixed ? 1 : 0];
                plan = std::move(wider);
                continue;
            }
            if (++odd > 3) break; // (a ring that is not clean by itself: the next one out may be)
            std::vector<uint32_t> out, around;
            for (uint32_t v : loop) {
                ring(v, around);
                for (uint32_t u : around)
                    if (!std::binary_search(verts.begin(), verts.end(), u) && std::find(fixed.begin(), fixed.end(), u) == fixed.end()) out.push_back(u);
            }
            std::sort(out.begin(), out.end());
            out.erase(std::unique(out.begin(), out.end()), out.end());
            if (out.empty()) break;
            loop = std::move(out);
        }
        if (trace())
            std::printf("[neck] %s, last ring %.2f of an edge at %.3f,%.3f,%.3f%s\n", found ? "trimmed" : "not trimmed", last / target_, centre(loop).x, centre(loop).y, centre(loop).z,
                        clean ? "" : " (odd)");
        if (!found) return;
        if (neck.sides == 2 && best.loops[side] == fixed) std::swap(best.loops[0], best.loops[1]), std::swap(best.like[0], best.like[1]);
        neck = std::move(best);
    };
    trim(0);
    if (neck.sides == 2) trim(1);
}

// A triangle over 16 times as long as it is high, whatever the edge length.
static bool longTriangle(const Mesh& m, uint32_t t) {
    const glm::uvec3 tri = m.triangles[t];
    const glm::vec3 a = m.positions[tri.y] - m.positions[tri.x], b = m.positions[tri.z] - m.positions[tri.x], c = b - a;
    const float longest2 = std::max({glm::dot(a, a), glm::dot(b, b), glm::dot(c, c)});
    return glm::length(glm::cross(a, b)) < 0.06f * longest2;
}

// The vertices the ends of earlier cuts are at now. An end is known by its vertex (compact keeps the number up to date); where that one is
// gone, it is the nearest one, within an edge of where it was. One that is no longer there under the brush (Undo, another
// tool) is forgotten.
std::unordered_set<uint32_t> DynamicTopology::followCutEnds() {
    std::unordered_set<uint32_t> at;
    if (cutEnds_.empty()) return at;
    const Mesh& m = *mesh_;
    auto under = [&](const glm::vec3& q) {
        if (glm::distance(q, center_) < radius_) return true;
        return std::any_of(mirrorSigns_.begin(), mirrorSigns_.end(), [&](const auto& s) { return glm::distance(q, s.point(center_)) < radius_; });
    };
    std::vector<CutEnd> kept, lost;
    for (const CutEnd& e : cutEnds_) {
        if (!under(e.at)) kept.push_back(e);
        else if (e.vertex < m.vertexCount() && !deadV_[e.vertex] && glm::distance(m.positions[e.vertex], e.at) < target_) {
            if (at.insert(e.vertex).second) kept.push_back({m.positions[e.vertex], e.vertex});
        } else if (std::none_of(lost.begin(), lost.end(), [&](const CutEnd& o) { return glm::distance(o.at, e.at) < 0.5f * target_; }))
            lost.push_back(e); // (several of one end, closer than half an edge: one is enough)
    }
    if (!lost.empty()) {
        // Cells of two edges; an end lies in each cell it reaches (at most 8), so a vertex looks into its own only. `marks`: which cells
        // hold any, so that nearly every vertex is passed over at once.
        glm::vec3 lo = lost[0].at, hi = lo;
        for (const CutEnd& e : lost) lo = glm::min(lo, e.at), hi = glm::max(hi, e.at);
        lo -= target_, hi += target_;
        const float cells = 0.5f / target_;
        auto key = [&](const glm::vec3& q) {
            const glm::uvec3 c((q - lo) * cells);
            return c.x * 73856093u ^ c.y * 19349663u ^ c.z * 83492791u;
        };
        std::array<uint8_t, 4096> marks{};
        std::unordered_map<uint32_t, std::vector<uint32_t>> grid;
        for (uint32_t i = 0; i < lost.size(); ++i)
            for (int k = 0; k < 8; ++k) {
                const glm::vec3 corner(k & 1 ? 1.0f : -1.0f, k & 2 ? 1.0f : -1.0f, k & 4 ? 1.0f : -1.0f);
                const uint32_t cell = key(glm::max(lost[i].at + corner * target_, lo));
                std::vector<uint32_t>& in = grid[cell];
                if (in.empty() || in.back() != i) in.push_back(i);
                marks[cell & 4095u] = 1;
            }
        std::vector<std::pair<float, uint32_t>> best(lost.size(), {target_, kNone}); // (distance, vertex)
        ++endLook_; // (each vertex once; the marks stay from dab to dab, so a big mesh costs nothing here)
        if (endLooked_.size() < m.vertexCount()) endLooked_.resize(m.vertexCount(), 0);
        for (const std::vector<uint32_t>* tris : {&regionTris_, &mirrorTris_})
            for (uint32_t t : *tris) {
                if (t >= m.triangleCount() || deadT_[t]) continue;
                for (int c = 0; c < 3; ++c) {
                    const uint32_t v = m.triangles[t][c];
                    if (endLooked_[v] == endLook_) continue;
                    endLooked_[v] = endLook_;
                    const glm::vec3 q = m.positions[v];
                    if (q.x < lo.x || q.y < lo.y || q.z < lo.z || q.x > hi.x || q.y > hi.y || q.z > hi.z) continue;
                    const uint32_t cell = key(q);
                    if (!marks[cell & 4095u]) continue;
                    if (const auto in = grid.find(cell); in != grid.end())
                        for (uint32_t i : in->second) best[i] = std::min(best[i], {glm::distance(lost[i].at, q), v});
                }
            }
        for (const auto& [d, v] : best)
            if (v != kNone && at.insert(v).second) kept.push_back({m.positions[v], v});
    }
    cutEnds_ = std::move(kept);
    return at;
}

// A loose end worn on by more strokes becomes a hair: a tangle of needles (triangles over 16 times as long as high) with a free end, that no
// smoothing takes away. Only on an end that a cut made (cutEnds_: a claw smoothed as thin is still somebody's claw), and by its own shape,
// whatever the brush: 60 times as long as it is thick (a thin
// claw or finger: around 10), longer than an edge, and it stands out: slivers lying in a surface are a line too, but the opening they would
// leave is as long as they are. `from`: a vertex of it; `seen`: the vertices looked at.
bool DynamicTopology::findHair(uint32_t from, const std::unordered_set<uint32_t>& ends, std::unordered_set<uint32_t>& seen, NeckPlan& out) const {
    const Mesh& m = *mesh_;
    auto needles = [&](uint32_t v) {
        if (deadV_[v] || locked(v)) return false;
        for (uint32_t t : m.vertexTriangles(v))
            if (longTriangle(m, t)) return true;
        return false;
    };
    if (seen.count(from) || !needles(from)) return false;
    std::vector<uint32_t> verts{from}, around;
    seen.insert(from);
    for (size_t i = 0; i < verts.size() && verts.size() <= 400; ++i) {
        ring(verts[i], around);
        for (uint32_t u : around)
            if (!seen.count(u) && needles(u)) seen.insert(u), verts.push_back(u);
    }
    if (verts.size() < 4 || verts.size() > 400) return false;
    glm::vec3 a = m.positions[from], b = a; // (its ends: the farthest from anywhere, and the farthest from that)
    for (glm::vec3* end : {&a, &b}) {
        const glm::vec3 other = end == &a ? m.positions[from] : a;
        for (uint32_t v : verts)
            if (glm::distance(m.positions[v], other) > glm::distance(*end, other)) *end = m.positions[v];
    }
    const float length = glm::distance(a, b);
    std::unordered_set<uint32_t> tris;
    for (uint32_t v : verts)
        for (uint32_t t : m.vertexTriangles(v))
            tris.insert(t);
    // (A round strand's surface is 2 pi x its radius x its length. The solid end it grows from is not counted: only triangles of needles alone.)
    double own = 0.0;
    std::sort(verts.begin(), verts.end());
    std::vector<uint32_t> inOrder(tris.begin(), tris.end()); // (the same sum on any library's hash)
    std::sort(inOrder.begin(), inOrder.end());
    for (uint32_t t : inOrder) {
        const glm::uvec3 tri = m.triangles[t];
        if (std::binary_search(verts.begin(), verts.end(), tri.x) && std::binary_search(verts.begin(), verts.end(), tri.y) && std::binary_search(verts.begin(), verts.end(), tri.z))
            own += 0.5 * double(glm::length(glm::cross(m.positions[tri.y] - m.positions[tri.x], m.positions[tri.z] - m.positions[tri.x])));
    }
    if (length < target_ || own > 6.2831853 / 60.0 * double(length) * double(length)) return false;
    // Its blunt tip and the ragged base are not needles: with the next ring or two it is one piece with one opening.
    for (int more = 0; more < 4; ++more) {
        if (planNeck(verts, out, 1)) {
            glm::vec3 c(0.0f);
            for (uint32_t v : out.loops[0]) c += m.positions[v] / float(out.loops[0].size());
            float opening = 0.0f, reach = 0.0f;
            for (uint32_t v : out.loops[0]) opening = std::max(opening, glm::distance(m.positions[v], c));
            for (uint32_t v : out.verts) reach = std::max(reach, glm::distance(m.positions[v], c));
            return reach > target_ && reach > 3.0f * opening && std::any_of(out.verts.begin(), out.verts.end(), [&](uint32_t v) { return ends.count(v) != 0; });
        }
        for (size_t i = 0, n = verts.size(); i < n; ++i) {
            ring(verts[i], around);
            verts.insert(verts.end(), around.begin(), around.end());
        }
        std::sort(verts.begin(), verts.end());
        verts.erase(std::unique(verts.begin(), verts.end()), verts.end());
    }
    return false;
}

// Whether cutting `necks` together leaves solid closed bodies: flood from each loop outwards, not through the necks. The two sides of
// one neck that meet again are a handle or a wall (the topology would change: no). A body must hold real volume (a hair-thin
// strand's tip, a blade's tip would be debris, and a claw's point is somebody's detail: no), except a bead between two of the necks (a strand
// across the mirror plane, cut on both sides): it goes with them (`crumbs`: its triangles and vertices, `dropped`: its loops, 2 a neck).
bool DynamicTopology::neckBodies(const std::vector<NeckPlan>& necks, std::vector<uint32_t>& crumbTris, std::vector<uint32_t>& crumbVerts,
                                 std::vector<uint8_t>& dropped) const {
    const Mesh& m = *mesh_;
    constexpr size_t kFloodCap = 200000;
    std::unordered_set<uint32_t> blocked;
    for (const NeckPlan& n : necks) blocked.insert(n.star.begin(), n.star.end());
    const size_t loops = necks.size() * 2;
    auto loopOf = [&](size_t i) -> const std::vector<uint32_t>& { return necks[i / 2].loops[i % 2]; };
    std::vector<int> body(loops, -1);
    std::vector<uint8_t> ended;
    size_t solidBodies = 0;
    crumbTris.clear(), crumbVerts.clear();
    dropped.assign(loops, 0);
    for (size_t i = 0; i < loops; ++i) {
        if (body[i] >= 0) continue;
        const int id = int(ended.size());
        std::unordered_set<uint32_t> seenV, seenT;
        std::vector<uint32_t> stack;
        for (uint32_t v : loopOf(i))
            if (seenV.insert(v).second) stack.push_back(v);
        const std::vector<uint32_t>& across = loopOf(i ^ 1);
        bool whole = true;
        while (!stack.empty() && whole) {
            const uint32_t v = stack.back();
            stack.pop_back();
            if (std::find(across.begin(), across.end(), v) != across.end()) return false; // (the neck's other side)
            for (uint32_t t : m.vertexTriangles(v)) {
                if (blocked.count(t) || !seenT.insert(t).second) continue;
                for (int c = 0; c < 3; ++c)
                    if (const uint32_t u = m.triangles[t][c]; seenV.insert(u).second) stack.push_back(u);
            }
            whole = seenT.size() <= kFloodCap;
        }
        ended.push_back(whole ? 1 : 0);
        body[i] = id;
        if (!whole) { // (too large to walk: solid)
            ++solidBodies;
            continue;
        }
        size_t mouths = 0;
        double volume = 0.0;
        std::vector<uint32_t> inOrder(seenT.begin(), seenT.end()); // (the same sum on any library's hash)
        std::sort(inOrder.begin(), inOrder.end());
        for (uint32_t t : inOrder) {
            const glm::uvec3 tri = m.triangles[t];
            volume += double(glm::dot(m.positions[tri.x], glm::cross(m.positions[tri.y], m.positions[tri.z]))) / 6.0;
        }
        for (size_t j = i; j < loops; ++j) {
            const std::vector<uint32_t>& loop = loopOf(j);
            if (body[j] >= 0 && j != i) continue;
            if (!seenV.count(loop[0])) continue;
            body[j] = id;
            ++mouths;
            // (each open end closed by the cap it will get, so the volume does not depend on the origin)
            for (size_t c = 1; c + 1 < loop.size(); ++c)
                volume += double(glm::dot(m.positions[loop[0]], glm::cross(m.positions[loop[c]], m.positions[loop[c + 1]]))) / 6.0;
        }
        if (std::abs(volume) >= 20.0 * double(target_) * target_ * target_) {
            ++solidBodies;
            continue;
        }
        if (mouths < 2) return false;
        for (uint32_t v : seenV)
            if (locked(v) || boundaryVertex(v)) return false;
        for (size_t j = 0; j < loops; ++j)
            if (body[j] == id) dropped[j] = 1;
        crumbTris.insert(crumbTris.end(), seenT.begin(), seenT.end());
        crumbVerts.insert(crumbVerts.end(), seenV.begin(), seenV.end());
    }
    for (size_t n = 0; n < necks.size(); ++n) // (neither side walked to its end: they may be one body)
        if (body[2 * n] == body[2 * n + 1] || (!ended[size_t(body[2 * n])] && !ended[size_t(body[2 * n + 1])])) return false;
    std::sort(crumbTris.begin(), crumbTris.end()); // (the same order on any library's hash)
    std::sort(crumbVerts.begin(), crumbVerts.end());
    crumbVerts.erase(std::unique(crumbVerts.begin(), crumbVerts.end()), crumbVerts.end());
    return solidBodies >= 2;
}

// Closes a loop. Without symmetry: a fan from the vertex that gives the best worst triangle (false: every one has a diagonal that
// is already an edge). With it a fan round a new vertex in the loop's middle (returned), the same on both sides of a mirror.
bool DynamicTopology::neckCapFan(const std::vector<uint32_t>& loop, std::vector<glm::uvec3>& tris) const {
    const Mesh& m = *mesh_;
    const size_t k = loop.size();
    float bestQ = -1.0f;
    size_t bestStart = 0;
    for (size_t s0 = 0; s0 < k; ++s0) {
        float q = 1e30f;
        bool fine = true;
        for (size_t j = 1; j + 1 < k && fine; ++j) {
            const uint32_t a = loop[s0], b = loop[(s0 + j) % k], c = loop[(s0 + j + 1) % k];
            uint32_t two[4];
            if (j > 1 && edgeTriangles(a, b, two) != 0) fine = false; // (a diagonal that exists would be on three triangles)
            q = std::min(q, quality(m.positions[a], m.positions[b], m.positions[c]));
        }
        if (fine && q > bestQ) bestQ = q, bestStart = s0;
    }
    if (bestQ < 0.0f) return false;
    for (size_t j = 1; j + 1 < k; ++j) tris.emplace_back(loop[bestStart], loop[(bestStart + j) % k], loop[(bestStart + j + 1) % k]);
    return true;
}

// The rims of fresh caps follow the rings of the mesh, a zigzag up to an edge high and another one on each side of a mirror plane. Each
// end (`caps`: the vertices of the caps; and two rings round them) goes halfway to its mirror image and is smoothed: round, both sides alike.
void DynamicTopology::settleCaps(const std::vector<uint32_t>& caps) {
    Mesh& m = *mesh_;
    std::vector<uint32_t> soft = caps, around, patch;
    auto unique = [](std::vector<uint32_t>& list) {
        std::sort(list.begin(), list.end());
        list.erase(std::unique(list.begin(), list.end()), list.end());
    };
    auto widen = [&](std::vector<uint32_t>& list) {
        for (size_t i = 0, n = list.size(); i < n; ++i) {
            ring(list[i], around);
            list.insert(list.end(), around.begin(), around.end());
        }
        unique(list);
    };
    widen(soft), widen(soft);
    std::vector<uint32_t> wide = soft; // (the surface to compare with reaches further than what moves, or its border would pull)
    // (And what lies where their images do: an end whose twin was cut some dabs ago.)
    if (!mirrorSigns_.empty()) {
        std::unordered_set<uint32_t> looked;
        for (const std::vector<uint32_t>* tris : {&regionTris_, &mirrorTris_})
            for (uint32_t t : *tris) {
                if (t >= m.triangleCount() || deadT_[t]) continue;
                for (int c = 0; c < 3; ++c) {
                    const uint32_t v = m.triangles[t][c];
                    if (!looked.insert(v).second) continue;
                    if (std::any_of(mirrorSigns_.begin(), mirrorSigns_.end(), [&](const SymCopy& copy) {
                            const glm::vec3 q = copy.point(m.positions[v]);
                            return std::any_of(caps.begin(), caps.end(), [&](uint32_t u) { return glm::distance(q, m.positions[u]) < target_; });
                        }))
                        wide.push_back(v);
                }
            }
        unique(wide);
    }
    widen(wide), widen(wide);
    for (uint32_t v : wide)
        for (uint32_t t : m.vertexTriangles(v)) patch.push_back(t);
    unique(patch);
    soft.erase(std::remove_if(soft.begin(), soft.end(), [&](uint32_t v) { return locked(v) || boundaryVertex(v); }), soft.end());
    std::vector<glm::vec3> by(soft.size());
    // Moves each vertex by its `by`, or half as far, unless a triangle round it would turn over or go flat.
    const float minArea = 1e-4f * target_ * target_;
    auto move = [&] {
        for (size_t i = 0; i < soft.size(); ++i) {
            const uint32_t v = soft[i];
            glm::vec3 d = by[i];
            for (int half = 0; half < 2; ++half, d *= 0.5f) {
                bool ok = true;
                for (uint32_t t : m.vertexTriangles(v)) {
                    glm::vec3 o[3], q[3];
                    for (int c = 0; c < 3; ++c) o[c] = q[c] = m.positions[m.triangles[t][c]], q[c] += m.triangles[t][c] == v ? d : glm::vec3(0.0f);
                    const glm::vec3 was = glm::cross(o[1] - o[0], o[2] - o[0]), now = glm::cross(q[1] - q[0], q[2] - q[0]);
                    if (glm::length(now) < minArea || glm::dot(was, now) <= 0.3f * glm::length(was) * glm::length(now)) ok = false;
                }
                if (!ok) continue;
                saveVertexUvs(v);
                recordVertex(v);
                markVertex(v); // (its normal and boxes are brought up to date)
                m.positions[v] += d;
                if (!m.base.empty()) m.base[v] += d;
                break;
            }
        }
    };
    auto even = [&] {
        if (mirrorSigns_.empty()) return;
        std::vector<int> count(soft.size(), 1);
        std::fill(by.begin(), by.end(), glm::vec3(0.0f));
        std::vector<glm::vec3> image(3 * patch.size());
        for (const SymCopy& copy : mirrorSigns_) { // (the copies hold each one's inverse too)
            for (size_t t = 0; t < patch.size(); ++t)
                for (int c = 0; c < 3; ++c) image[3 * t + size_t(c)] = copy.point(m.positions[m.triangles[patch[t]][c]]);
            for (size_t i = 0; i < soft.size(); ++i) {
                const glm::vec3 p = m.positions[soft[i]];
                float near = target_ * target_; // (no image that close: a side cut on its own)
                glm::vec3 on = p, bary;
                for (size_t t = 0; t < patch.size(); ++t) {
                    const glm::vec3 q = closestPointOnTriangle(p, image[3 * t], image[3 * t + 1], image[3 * t + 2], bary);
                    if (const float d = glm::dot(q - p, q - p); d < near) near = d, on = q;
                }
                if (near < target_ * target_) by[i] += on - p, ++count[i];
            }
        }
        for (size_t i = 0; i < soft.size(); ++i) by[i] /= float(count[i]);
        move();
    };
    even();
    for (int pass = 0; pass < 6; ++pass) {
        for (size_t i = 0; i < soft.size(); ++i) {
            by[i] = glm::vec3(0.0f);
            if (!std::binary_search(caps.begin(), caps.end(), soft[i])) continue; // (the rings outside are sculpted form: evened, not smoothed)
            ring(soft[i], around);
            for (uint32_t u : around) by[i] += m.positions[u];
            by[i] = 0.5f * (by[i] / float(around.size()) - m.positions[soft[i]]);
        }
        move();
    }
    even();
    even();
}

void DynamicTopology::cutNecks() {
    // SF_DYN_NECK=0 turns the cut off (to compare a pinched neck with and without it).
    static const bool enabled = [] {
        const char* e = std::getenv("SF_DYN_NECK");
        return !(e && e[0] == '0');
    }();
    if (!enabled || guardOff("neck")) return;
    if (trace()) std::printf("[neck] dab %.3f,%.3f,%.3f radius %.3f edge %.4f\n", center_.x, center_.y, center_.z, radius_, target_);
    Mesh& m = *mesh_;
    const bool mirrored = !mirrorSigns_.empty();
    const float tiny2 = 0.25f * 0.25f * target_ * target_;
    // Vertices joined by tiny edges, in the region the dab looked at (and its mirror images).
    std::unordered_map<uint32_t, uint32_t> up;
    std::function<uint32_t(uint32_t)> find = [&](uint32_t a) {
        auto it = up.find(a);
        if (it == up.end()) return a;
        return it->second == a ? a : (it->second = find(it->second));
    };
    auto join = [&](const std::vector<uint32_t>& tris) {
        for (uint32_t t : tris) {
            if (t >= m.triangleCount() || deadT_[t]) continue;
            const glm::uvec3 tri = m.triangles[t];
            for (int c = 0; c < 3; ++c) {
                const uint32_t a = tri[c], b = tri[(c + 1) % 3];
                if (len2(a, b) >= tiny2 || !inside(a, b, true)) continue;
                up.emplace(a, a), up.emplace(b, b);
                up[find(a)] = find(b);
            }
        }
    };
    join(regionTris_);
    if (mirrored) join(mirrorTris_);
    std::map<uint32_t, std::vector<uint32_t>> byRoot;
    for (const auto& kv : up) byRoot[find(kv.first)].push_back(kv.first);
    // The clusters thin enough to be a neck: under one edge across (along a strand they may be longer).
    struct Seed {
        std::vector<uint32_t> verts;
        glm::vec3 centre;
    };
    std::vector<Seed> seeds;
    for (auto& [root, verts] : byRoot) {
        if (verts.size() < 3 || verts.size() > 400) continue;
        std::sort(verts.begin(), verts.end());
        glm::vec3 c(0.0f);
        for (uint32_t v : verts) c += m.positions[v];
        c /= float(verts.size());
        auto farthest = [&](const glm::vec3& from) {
            glm::vec3 best = from;
            for (uint32_t v : verts)
                if (glm::distance(m.positions[v], from) > glm::distance(best, from)) best = m.positions[v];
            return best;
        };
        const glm::vec3 a = farthest(c), b = farthest(a);
        if (const float len = glm::distance(a, b); len > target_) {
            float across = 0.0f;
            for (uint32_t v : verts) across = std::max(across, glm::length(glm::cross(m.positions[v] - a, (b - a) / len)));
            if (across > 0.25f * target_) continue;
        }
        seeds.push_back({std::move(verts), c});
    }
    std::unordered_set<uint32_t> gone; // (what an earlier cut took: a cap's middle may use such a number again, so a seed with one is stale)
    auto stale = [&](const Seed& s) { return std::any_of(s.verts.begin(), s.verts.end(), [&](uint32_t v) { return gone.count(v) != 0; }); };
    std::vector<uint32_t> middles, caps;
    std::sort(seeds.begin(), seeds.end(), [](const Seed& x, const Seed& y) { return x.verts < y.verts; }); // (any library's hash)
    std::vector<uint32_t> crumbTris, crumbVerts;
    std::unordered_set<uint32_t> goneTris, goneVerts;
    struct Cap {
        std::vector<glm::uvec3> tris; // the fan (no symmetry, or a triangle)
        const std::vector<uint32_t>* rim = nullptr;
        bool round = false; // or a new middle vertex closes the rim
        uint32_t like = 0;
    };
    std::vector<Cap> plans;
    // Whether `these` can go: solid bodies left, and every end can be capped.
    auto ready = [&](const std::vector<NeckPlan>& these) {
        std::vector<uint8_t> dropped;
        plans.clear();
        if (these[0].sides == 1) { // (a hair: nothing beyond it)
            crumbTris.clear(), crumbVerts.clear();
            dropped = {0, 1};
        } else if (!neckBodies(these, crumbTris, crumbVerts, dropped)) return false;
        // What a cap rests on must stay: its loop, and the triangle it takes its face group from.
        goneTris.clear(), goneVerts.clear();
        goneTris.insert(crumbTris.begin(), crumbTris.end()), goneVerts.insert(crumbVerts.begin(), crumbVerts.end());
        for (const NeckPlan& n : these) goneTris.insert(n.star.begin(), n.star.end()), goneVerts.insert(n.verts.begin(), n.verts.end());
        for (size_t i = 0; i < these.size() * 2; ++i) {
            if (dropped[i]) continue;
            const std::vector<uint32_t>& loop = these[i / 2].loops[i % 2];
            Cap cap;
            cap.rim = &loop;
            cap.like = these[i / 2].like[i % 2];
            if (goneTris.count(cap.like) || std::any_of(loop.begin(), loop.end(), [&](uint32_t v) { return goneVerts.count(v) != 0; })) return false;
            if (loop.size() == 3) // (a loop that is one triangle's edge all round: the cap would lie on that triangle, nothing between)
                for (uint32_t t : m.vertexTriangles(loop[0])) {
                    const glm::uvec3 tri = m.triangles[t];
                    auto has = [&](uint32_t v) { return tri.x == v || tri.y == v || tri.z == v; };
                    if (!goneTris.count(t) && has(loop[1]) && has(loop[2])) return false;
                }
            if (mirrored && loop.size() > 3) cap.round = true;
            else if (!neckCapFan(loop, cap.tris)) return false;
            plans.push_back(std::move(cap));
        }
        return true;
    };
    auto cut = [&](const std::vector<NeckPlan>& these) {
        for (const NeckPlan& n : these) {
            for (uint32_t t : n.star) killTriangle(t);
            for (uint32_t v : n.verts) killVertex(v);
            stats.dissolved += n.verts.size();
            stats.necksCut += n.sides == 2;
            ++ops_;
        }
        for (uint32_t t : crumbTris) killTriangle(t);
        for (uint32_t v : crumbVerts) killVertex(v);
        gone.insert(goneVerts.begin(), goneVerts.end());
        for (const Cap& cap : plans) {
            for (const glm::uvec3& tri : cap.tris) newTriangle(tri, cap.like);
            const std::vector<uint32_t>& loop = *cap.rim;
            caps.insert(caps.end(), loop.begin(), loop.end());
            if (!cap.round) continue;
            glm::vec3 c(0.0f);
            for (uint32_t v : loop) c += m.positions[v];
            c /= float(loop.size());
            const uint32_t mid = newVertex();
            interpolateVertex(mid, loop[0], loop[1], 0.5f, c); // (colour, mask, layers: the loop's mean)
            for (size_t j = 2; j < loop.size(); ++j) interpolateVertex(mid, mid, loop[j], 1.0f / float(j + 1), c);
            for (size_t j = 0; j < loop.size(); ++j) newTriangle({mid, loop[j], loop[(j + 1) % loop.size()]}, cap.like);
            middles.push_back(mid);
        }
    };

    for (const Seed& seed : seeds) {
        if (ops_ >= maxOps_) break;
        if (stale(seed)) continue;
        std::vector<NeckPlan> necks(1);
        if (!planNeck(seed.verts, necks[0])) continue; // (also: gone with an earlier cut)
        growNeck(necks[0]);
        // Its copies: cut with it. One that shares anything with a neck already taken is the same neck (it lies in the plane or crosses it).
        bool ok = true;
        for (size_t k = 0; k < mirrorSigns_.size() && ok; ++k) {
            const glm::vec3 image = mirrorSigns_[k].point(seed.centre);
            auto near = [&](const NeckPlan& n) {
                return std::any_of(n.verts.begin(), n.verts.end(),
                                   [&](uint32_t v) { return glm::distance(m.positions[v], image) < 0.25f * target_; });
            };
            if (std::any_of(necks.begin(), necks.end(), near)) continue;
            const Seed* twin = nullptr;
            float best = 0.5f * target_;
            for (const Seed& s : seeds)
                if (const float d = glm::distance(s.centre, image); d < best && !stale(s)) best = d, twin = &s;
            // (None: a mesh whose sides are not alike, or a side a little behind: this one is cut on its own, the other when it is ready.)
            NeckPlan other;
            if (!twin || !planNeck(twin->verts, other)) {
                // (Not among the seeds, a little behind: what lies where this neck's image does. Left for later, it became a strand no seed finds.)
                // (The sides may be off by a good part of an edge by now: as near as finds a clean ring, and a thin one.)
                std::vector<glm::vec3> images;
                for (uint32_t v : necks[0].verts) images.push_back(mirrorSigns_[k].point(m.positions[v]));
                std::vector<std::pair<float, uint32_t>> close; // (distance from the image, vertex)
                std::unordered_set<uint32_t> looked;
                for (const std::vector<uint32_t>* tris : {&regionTris_, &mirrorTris_})
                    for (uint32_t t : *tris) {
                        if (t >= m.triangleCount() || deadT_[t]) continue;
                        for (int c = 0; c < 3; ++c) {
                            const uint32_t v = m.triangles[t][c];
                            if (!looked.insert(v).second) continue;
                            float d = target_;
                            for (const glm::vec3& q : images) d = std::min(d, glm::distance(q, m.positions[v]));
                            if (d < target_) close.emplace_back(d, v);
                        }
                    }
                bool found = false;
                for (float reach : {0.1f, 0.2f, 0.35f, 0.5f, 0.75f, 1.0f}) {
                    std::vector<uint32_t> verts;
                    for (const auto& [d, v] : close)
                        if (d < reach * target_) verts.push_back(v);
                    std::sort(verts.begin(), verts.end());
                    if (!planNeck(verts, other)) continue;
                    glm::vec3 c(0.0f), a(0.0f);
                    for (uint32_t v : verts) c += m.positions[v] / float(verts.size());
                    for (uint32_t v : verts)
                        if (glm::distance(m.positions[v], c) > glm::length(a)) a = m.positions[v] - c;
                    if (glm::length(a) > 0.5f * target_) a = glm::normalize(a);
                    else a = glm::vec3(0.0f); // (a ring, no line)
                    found = std::all_of(verts.begin(), verts.end(), [&](uint32_t v) {
                        const glm::vec3 e = m.positions[v] - c;
                        return glm::length(e - a * glm::dot(e, a)) < 0.25f * target_;
                    });
                    if (found) break;
                }
                if (!found) continue;
            }
            growNeck(other);
            for (size_t i = 0; i < necks.size();) {
                std::unordered_set<uint32_t> touched(necks[i].star.begin(), necks[i].star.end());
                const auto hit = [&](uint32_t t) { return touched.count(t) != 0; };
                if (!std::any_of(other.star.begin(), other.star.end(), hit) && !hit(other.like[0]) && !hit(other.like[1])) {
                    ++i;
                    continue;
                }
                std::vector<uint32_t> both = necks[i].verts;
                both.insert(both.end(), other.verts.begin(), other.verts.end());
                std::sort(both.begin(), both.end());
                both.erase(std::unique(both.begin(), both.end()), both.end());
                NeckPlan joined;
                if (!planNeck(std::move(both), joined)) {
                    ok = false;
                    break;
                }
                other = std::move(joined);
                necks.erase(necks.begin() + std::ptrdiff_t(i));
                i = 0;
            }
            if (ok) necks.push_back(std::move(other));
        }
        if (!ok) continue;
        std::vector<NeckPlan> trimmed = necks;
        std::unordered_set<uint32_t> taken;
        bool apart = true; // (two necks that would meet are not trimmed)
        for (NeckPlan& n : trimmed) {
            trimStumps(n);
            for (uint32_t t : n.star) apart = taken.insert(t).second && apart;
        }
        const std::vector<NeckPlan>* going = apart && ready(trimmed) ? &trimmed : ready(necks) ? &necks : nullptr;
        if (trace())
            std::printf("[neck] %.3f,%.3f,%.3f, %zu vertices, %zu necks: %s\n", seed.centre.x, seed.centre.y, seed.centre.z, necks[0].verts.size(), necks.size(),
                        going == &trimmed ? "cut" : going ? "cut, not trimmed" : "refused");
        if (!going) continue;
        cut(*going);
    }
    // Hairs with a free end, on what earlier cuts left.
    const auto t0 = std::chrono::steady_clock::now();
    const std::unordered_set<uint32_t> ends = followCutEnds();
    if (trace() && !cutEnds_.empty())
        std::printf("[neck] %zu of %zu cut ends followed in %.4f ms (%zu + %zu triangles, search %u)\n", ends.size(), cutEnds_.size(),
                    std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count(), regionTris_.size(), mirrorTris_.size(), endLook_);
    std::vector<uint32_t> work;
    for (const std::vector<uint32_t>* tris : {&regionTris_, &mirrorTris_})
        for (uint32_t t : *tris)
            if (!ends.empty() && t < m.triangleCount() && !deadT_[t] && longTriangle(m, t))
                for (int c = 0; c < 3; ++c)
                    if (inside(m.triangles[t][c], m.triangles[t][c], true)) work.push_back(m.triangles[t][c]);
    std::sort(work.begin(), work.end());
    work.erase(std::unique(work.begin(), work.end()), work.end());
    std::unordered_set<uint32_t> looked;
    for (uint32_t v : work) {
        if (ops_ >= maxOps_) break;
        NeckPlan hair;
        if (gone.count(v) || deadV_[v] || !findHair(v, ends, looked, hair)) continue;
        std::vector<NeckPlan> one{hair};
        trimStumps(one[0]);
        if (!ready(one)) {
            one[0] = std::move(hair);
            if (!ready(one)) continue;
        }
        if (trace()) std::printf("[neck] hair of %zu vertices cut off\n", one[0].verts.size());
        cut(one);
    }
    // The new middles are each other's mirror images, or their own: the nearest one to the image (two caps may lie close together).
    std::sort(middles.begin(), middles.end());
    middles.erase(std::unique(middles.begin(), middles.end()), middles.end());
    middles.erase(std::remove_if(middles.begin(), middles.end(), [&](uint32_t v) { return deadV_[v] != 0; }), middles.end());
    caps.insert(caps.end(), middles.begin(), middles.end());
    std::sort(caps.begin(), caps.end());
    caps.erase(std::unique(caps.begin(), caps.end()), caps.end());
    caps.erase(std::remove_if(caps.begin(), caps.end(), [&](uint32_t v) { return deadV_[v] != 0; }), caps.end()); // (gone with a later cut)
    if (!caps.empty()) settleCaps(caps);
    for (uint32_t v : caps) cutEnds_.push_back({m.positions[v], v});
    if (cutEnds_.size() > 256) cutEnds_.erase(cutEnds_.begin(), cutEnds_.end() - 256); // (the latest)
    for (size_t k = 0; k < mirrorSigns_.size(); ++k)
        for (uint32_t v : middles) {
            const glm::vec3 image = mirrorSigns_[k].point(m.positions[v]);
            uint32_t twin = kNone;
            float best = 0.1f * target_;
            for (uint32_t w : middles)
                if (const float d = glm::distance(image, m.positions[w]); d < best) best = d, twin = w;
            if (twin != kNone) setMirror(k, v, twin);
        }
}

// Smooth with Dynamic on: a hair-thin strand (a Tendril pulled long and thin, then smoothed) has edges far longer than the
// collapse length, so the collapse pass never takes them, and smoothing a straight line of vertices moves nothing. A vertex
// whose every triangle is a needle is merged onto a neighbour (the one with the most ordinary triangles: the strand's base,
// which does not move), from the strand's end inwards, until it is gone. Anything with a solid triangle around it is left.
void DynamicTopology::dissolvePass() {
    cutNecks();
    std::vector<uint32_t> work;
    for (uint32_t t : regionTris_) {
        if (t >= mesh_->triangleCount() || deadT_[t] || !needleTriangle(t)) continue;
        const glm::uvec3 tri = mesh_->triangles[t];
        for (int c = 0; c < 3; ++c)
            if (inside(tri[c], tri[c])) work.push_back(tri[c]);
    }
    if (work.empty()) return;
    std::sort(work.begin(), work.end());
    work.erase(std::unique(work.begin(), work.end()), work.end());
    auto allNeedles = [&](uint32_t v) {
        for (uint32_t t : mesh_->vertexTriangles(v))
            if (!needleTriangle(t)) return false;
        return true;
    };
    std::vector<uint32_t> neighbours;
    std::vector<std::pair<uint32_t, uint32_t>> edges;
    size_t tries = 0;
    for (size_t i = 0; i < work.size() && ops_ < maxOps_ && tries < maxOps_ * kTriesPerOp; ++i) {
        const uint32_t v = work[i];
        if (deadV_[v] || locked(v) || !allNeedles(v)) continue;
        uint32_t other[2];
        const int features = featureEdges(v, other);
        // A free vertex goes onto any neighbour; one on a feature curve (an open edge: #244's needle off a surface edge) only
        // onto the next vertex along it (as collapseTarget has it); corners and lone feature ends stay.
        if (features != 0 && (features != 2 || guardOff("edge"))) continue;
        ++tries;
        ring(v, neighbours);
        // The neighbour with the most ordinary triangles first (ties: the lowest index, so the result is the same on any thread count).
        std::vector<std::pair<int, uint32_t>> order;
        for (uint32_t u : neighbours) {
            int solid = 0;
            for (uint32_t t : mesh_->vertexTriangles(u)) solid += needleTriangle(t) ? 0 : 1;
            order.emplace_back(-solid, u);
        }
        std::sort(order.begin(), order.end());
        for (const auto& [solid, u] : order) {
            if (features == 2 && u != other[0] && u != other[1]) continue;
            if (locked(u) || !collapseKeepsTopology(u, v)) continue;
            orbit(v, u, edges);
            if (edges.size() > 1 && orbitSharesTriangle(edges)) break; // at the symmetry plane: leave it
            bool ok = true;
            for (const auto& [x, y] : edges)
                ok = ok && !deadV_[x] && !deadV_[y] && !locked(x) && !locked(y) && allNeedles(x) && collapseKeepsTopology(y, x);
            if (!ok) continue;
            if (orbitIncomplete_ && !mirrorMaps_.empty()) ++stats.unpaired;
            for (size_t k = 0; k < edges.size(); ++k) {
                const auto [x, y] = edges[k];
                if (deadV_[x] || deadV_[y] || (k > 0 && !collapseKeepsTopology(y, x))) continue; // (the first changed its surroundings)
                collapse(y, x, mesh_->positions[y]);
                ++stats.dissolved;
                ring(y, neighbours); // (what the strand's next vertex sees now)
                work.insert(work.end(), neighbours.begin(), neighbours.end());
            }
            break;
        }
    }
}

// Flipping a-b (between triangles a,b,c and b,a,d) to c-d: worth it when it brings the four valences closer
// to 6 (4 on a boundary) without folding or flattening the surface.
bool DynamicTopology::flipGain(uint32_t a, uint32_t b, uint32_t& c, uint32_t& d) const {
    const Mesh& m = *mesh_;
    uint32_t tris[4];
    if (edgeTriangles(a, b, tris) != 2) return false;
    // (featureEdge(a, b) without walking a's fan again: the edge has its two triangles)
    if (m.facegroupAt(tris[0]) != m.facegroupAt(tris[1])) return false;
    for (size_t k = 0; k < mirrorMaps_.size(); ++k)
        if (mirrorOf(k, a) == a && mirrorOf(k, b) == b) return false;
    c = d = kNone;
    for (int i = 0; i < 2; ++i) {
        const glm::uvec3& tri = m.triangles[tris[i]];
        int k = 0;
        while (k < 3 && tri[k] != a) ++k;
        if (k == 3) return false;
        const uint32_t next = tri[(k + 1) % 3], third = tri[(k + 2) % 3];
        if (next == b) c = third; // a -> b: the triangle a, b, c
        else d = next;            // b -> a: the triangle b, a, d
    }
    if (c == kNone || d == kNone || c == d) return false;
    const auto& p = m.positions;
    const glm::vec3 n1 = glm::cross(p[b] - p[a], p[c] - p[a]), n2 = glm::cross(p[a] - p[b], p[d] - p[b]);
    const float l1 = glm::length(n1), l2 = glm::length(n2);
    const glm::vec3 m1 = glm::cross(p[a] - p[c], p[d] - p[c]), m2 = glm::cross(p[b] - p[d], p[c] - p[d]);
    const float k1 = glm::length(m1), k2 = glm::length(m2);
    const float minArea = 1e-4f * target_ * target_;
    if (k1 < minArea || k2 < minArea) return false;
    const float qOld = std::min(quality(p[a], p[b], p[c]), quality(p[b], p[a], p[d]));
    const float qNew = std::min(quality(p[c], p[a], p[d]), quality(p[d], p[b], p[c]));
    const glm::vec3 nSum = n1 + n2;
    if (glm::dot(m1, nSum) <= 0.0f || glm::dot(m2, nSum) <= 0.0f) return false;
    // (The tests are independent: the geometric ones, cheapest, first; then whether c-d is an edge already, a walk of c's fan.)
    const bool sliver = qOld < 0.05f;
    if (!sliver && (glm::dot(n1, n2) <= 0.94f * l1 * l2 || glm::dot(m1, m2) <= 0.9f * k1 * k2)) return false;
    uint32_t tmp[4];
    if (edgeTriangles(c, d, tmp) > 0) return false;
    // A sliver (a triangle squashed flat, its normal meaningless) is flipped whenever that makes both clearly
    // better, whatever the valences: collapses can't always reach it, and splitting it only makes more.
    if (sliver) {
        if (!guardOff("valence") && (m.vertexTriangles(c).size() >= kMaxValence || m.vertexTriangles(d).size() >= kMaxValence)) return false; // (no fan)
        const auto ringSize = [&](uint32_t v) {
            const int n = fanValence(v, nullptr);
            if (n >= 0) return size_t(n);
            ring(v, ringC_);
            return ringC_.size();
        };
        if (ringSize(a) <= 3 || ringSize(b) <= 3) return false;
        return qNew > 2.0f * qOld + 0.02f && glm::dot(m1, m2) > 0.5f * k1 * k2;
    }
    // (Not a sliver: the tests above turned down a crease, where flipping would change the shape, and a new pair of triangles at
    // an angle.) No much worse triangle, and the valences evened.
    if (!(qNew >= 0.5f * qOld)) return false;
    std::vector<uint32_t>& r = ringC_;
    auto valence = [&](uint32_t v, int& target) {
        bool boundary = false;
        const int n = fanValence(v, &boundary);
        if (n >= 0) {
            target = boundary ? 4 : 6;
            return n;
        }
        ring(v, r);
        target = boundaryVertex(v) ? 4 : 6;
        return int(r.size());
    };
    int ta, tb, tc, td;
    const int va = valence(a, ta), vb = valence(b, tb), vc = valence(c, tc), vd = valence(d, td);
    if (va <= 3 || vb <= 3) return false;
    auto sq = [](int x) { return x * x; };
    const int before = sq(va - ta) + sq(vb - tb) + sq(vc - tc) + sq(vd - td);
    const int after = sq(va - 1 - ta) + sq(vb - 1 - tb) + sq(vc + 1 - tc) + sq(vd + 1 - td);
    return after < before;
}

void DynamicTopology::flip(uint32_t a, uint32_t b, uint32_t c, uint32_t d) {
    uint32_t tris[4];
    if (edgeTriangles(a, b, tris) != 2) return;
    const Mesh& m = *mesh_;
    uint32_t t1 = tris[0], t2 = tris[1];
    // t1 holds a -> b.
    {
        const glm::uvec3& tri = m.triangles[t1];
        int k = 0;
        while (k < 3 && tri[k] != a) ++k;
        if (tri[(k + 1) % 3] != b) std::swap(t1, t2);
    }
    const size_t foldsBefore = trace() ? foldsAround({a, b, c, d}) : 0;
    setTriangle(t1, glm::uvec3(c, a, d));
    setTriangle(t2, glm::uvec3(d, b, c));
    ++stats.flips;
    ++ops_;
    if (trace()) {
        const size_t after = foldsAround({a, b, c, d});
        if (after > foldsBefore) std::printf("[dyn] flip %u-%u -> %u-%u made a fold (%zu -> %zu)\n", a, b, c, d, foldsBefore, after);
    }
}

void DynamicTopology::flipPass() {
    // The interior edges of the triangles around changed vertices inside the brush, in a fixed order.
    std::vector<std::pair<uint32_t, uint32_t>> candidates;
    for (uint32_t v : changedV_) {
        if (deadV_[v]) continue;
        for (uint32_t t : mesh_->vertexTriangles(v)) {
            const glm::uvec3& tri = mesh_->triangles[t];
            for (int c = 0; c < 3; ++c) {
                const uint32_t a = tri[c], b = tri[(c + 1) % 3];
                if (a < b && candidate(a, b)) candidates.emplace_back(a, b);
            }
        }
    }
    // And the longest edge of every sliver under the brush and its mirror images (a brush can squash triangles
    // flat too).
    for (uint32_t t : slivers_) {
        if (t >= mesh_->triangleCount() || deadT_[t]) continue;
        const glm::uvec3& tri = mesh_->triangles[t];
        const auto& p = mesh_->positions;
        if (quality(p[tri.x], p[tri.y], p[tri.z]) >= 0.05f) continue;
        int longest = 0;
        for (int c = 1; c < 3; ++c)
            if (len2(tri[c], tri[(c + 1) % 3]) > len2(tri[longest], tri[(longest + 1) % 3])) longest = c;
        const uint32_t a = tri[longest], b = tri[(longest + 1) % 3];
        candidates.emplace_back(std::min(a, b), std::max(a, b));
    }
    std::sort(candidates.begin(), candidates.end());
    candidates.erase(std::unique(candidates.begin(), candidates.end()), candidates.end());
    std::vector<std::pair<uint32_t, uint32_t>> edges;
    struct Plan {
        uint32_t a, b, c, d;
    };
    std::vector<Plan> plans;
    size_t tries = 0;
    // locked() is asked of each corner many times over (every edge around it, and its mirror images'), and a flip changes nothing
    // it reads (no vertex dies, the fans stay manifold, no hidden or masked triangle is flipped): once per vertex per pass.
    if (lockStamp_.size() < mesh_->vertexCount()) lockStamp_.resize(mesh_->vertexCount() + mesh_->vertexCount() / 4, 0);
    if (++lockEpoch_ == 0) std::fill(lockStamp_.begin(), lockStamp_.end(), 0), lockEpoch_ = 1;
    const auto isLocked = [&](uint32_t v) {
        uint32_t& st = lockStamp_[v];
        if ((st >> 1) == (lockEpoch_ & 0x7FFFFFFFu)) return (st & 1u) != 0;
        const bool l = locked(v);
        st = ((lockEpoch_ & 0x7FFFFFFFu) << 1) | uint32_t(l);
        return l;
    };
    for (const auto& [a0, b0] : candidates) {
        if (ops_ >= maxOps_ || tries++ >= maxOps_ * kTriesPerOp) break;
        if (deadV_[a0] || deadV_[b0] || isLocked(a0) || isLocked(b0)) continue;
        uint32_t c, d;
        if (!flipGain(a0, b0, c, d)) continue;
        orbit(a0, b0, edges);
        if (edges.size() > 1 && orbitSharesTriangle(edges)) continue;
        plans.clear();
        bool ok = true;
        for (const auto& [x, y] : edges) {
            Plan pl{x, y, 0, 0};
            if (isLocked(x) || isLocked(y) || !flipGain(x, y, pl.c, pl.d)) {
                ok = false;
                break;
            }
            plans.push_back(pl);
        }
        if (!ok) continue;
        if (orbitIncomplete_ && !mirrorMaps_.empty()) ++stats.unpaired;
        for (const Plan& pl : plans) flip(pl.a, pl.b, pl.c, pl.d);
    }
}

// Moves each changed vertex inside the brush halfway to the centre of its neighbours, along the surface
// (free vertices only), which evens out the triangles the splits and collapses made.
void DynamicTopology::relaxPass() {
    Mesh& m = *mesh_;
    std::vector<std::pair<uint32_t, glm::vec3>> moves;
    std::vector<uint32_t>& r = ringC_;
    uint32_t other[2];
    const float r2 = radius_ * radius_;
    for (uint32_t v : changedV_) {
        if (deadV_[v] || locked(v)) continue;
        // (Refine only: the vertices that were there stay put, the new ones settle. Tendril's refine, refineCollapse, lets the old ones
        // settle too: the pull moves them anyway, and the trail it refines comes out even, not a band of new triangles among slivers: #204.)
        if (refineOnly && !(refineCollapse > 0.0f) && v < startVertices_) continue;
        bool in = glm::dot(m.positions[v] - center_, m.positions[v] - center_) <= r2;
        for (const SymCopy& s : mirrorSigns_) {
            const glm::vec3 d0 = m.positions[v] - s.point(center_);
            in = in || glm::dot(d0, d0) <= r2;
        }
        if (!in) continue;
        if (featureEdges(v, other) != 0) continue;
        ring(v, r);
        if (r.size() < 3) continue;
        glm::vec3 avg(0.0f);
        for (uint32_t u : r) avg += m.positions[u];
        avg /= float(r.size());
        const glm::vec3 n = faceNormalAt(v);
        glm::vec3 d = avg - m.positions[v];
        d -= n * glm::dot(d, n);
        moves.emplace_back(v, d * 0.5f);
    }
    // Applied one by one, each only if no triangle around it turns over or goes flat.
    const float minArea = 1e-4f * target_ * target_;
    for (const auto& [v, d] : moves) {
        glm::vec3 to = m.positions[v] + d;
        if (refineOnly) {
            // Refine only: the vertex slides on the surface itself, not in its tangent plane: the target's closest point on
            // the fan around v (the fan is the surface there), so a refresh never lifts the new vertices off the sculpt.
            float best = std::numeric_limits<float>::max();
            glm::vec3 on = to;
            for (uint32_t t : m.vertexTriangles(v)) {
                const glm::uvec3& tri = m.triangles[t];
                glm::vec3 bary;
                const glm::vec3 p = closestPointOnTriangle(to, m.positions[tri.x], m.positions[tri.y], m.positions[tri.z], bary);
                const float d2 = glm::dot(p - to, p - to);
                if (d2 < best) best = d2, on = p;
            }
            to = on;
        }
        bool ok = true;
        // (Tendril's refine: and none turned away from the fan as a whole, as in canCollapse.)
        glm::vec3 fan(0.0f);
        if (refineOnly && refineCollapse > 0.0f)
            for (uint32_t t : m.vertexTriangles(v)) {
                const glm::uvec3& tri = m.triangles[t];
                fan += glm::cross(m.positions[tri.y] - m.positions[tri.x], m.positions[tri.z] - m.positions[tri.x]);
            }
        const float fanLen = glm::length(fan);
        for (uint32_t t : m.vertexTriangles(v)) {
            const glm::uvec3& tri = m.triangles[t];
            glm::vec3 o[3], q[3];
            for (int c = 0; c < 3; ++c) {
                o[c] = m.positions[tri[c]];
                q[c] = tri[c] == v ? to : o[c];
            }
            const glm::vec3 nOld = glm::cross(o[1] - o[0], o[2] - o[0]), nNew = glm::cross(q[1] - q[0], q[2] - q[0]);
            const float lNew = glm::length(nNew);
            if (lNew < minArea || glm::dot(nOld, nNew) <= 0.5f * glm::length(nOld) * lNew ||
                (fanLen > 0.0f && glm::dot(fan, nNew) <= kFanFacing * fanLen * lNew)) {
                ok = false;
                break;
            }
        }
        if (!ok) continue;
        const size_t foldsBefore = trace() ? foldsAround({v}) : 0;
        saveVertexUvs(v);
        recordVertex(v);
        m.positions[v] = to;
        if (trace() && foldsAround({v}) > foldsBefore) std::printf("[dyn] relax %u made a fold\n", v);
        if (!m.base.empty()) m.base[v] += d;
    }
}

void DynamicTopology::gatherRegion() {
    queryRegion();
    if (mirrorSigns_.empty()) return;
    // Every vertex of the triangles under each mirror image of the brush, to pair up.
    std::vector<uint32_t>& verts = regionVerts_;
    std::vector<uint32_t> tris;
    verts.clear();
    if (seen_.size() < mesh_->vertexCount()) seen_.resize(mesh_->vertexCount() + mesh_->vertexCount() / 4, 0);
    auto addCorners = [&](const std::vector<uint32_t>& ts) {
        for (uint32_t t : ts)
            for (int c = 0; c < 3; ++c) {
                const uint32_t v = mesh_->triangles[t][c];
                if (seen_[v] == mirrorStamp_) continue;
                seen_[v] = mirrorStamp_;
                verts.push_back(v);
            }
    };
    // With a margin around each image of the brush: the mirror images of the corners found under one must be
    // among those found under the others, though the sides never match exactly.
    // (With the region cut the margin is the mesh's own size: the target edge of a big brush would bring the disc back.)
    const float reach = radius_ * 1.25f + (cut_ ? std::min(target_, 4.0f * meshEdge_) : target_) * 2.0f;
    bvh_->queryTriangles(*mesh_, center_, reach, tris);
    addCorners(tris);
    for (const SymCopy& s : mirrorSigns_) {
        bvh_->queryTriangles(*mesh_, s.point(center_), reach, tris);
        addCorners(tris);
    }
    // Matched within a third of the edge length (the target, or the mesh's own where it is finer, so the
    // search grid's cells hold a vertex or two however fine the mesh is).
    std::vector<float> lengths;
    const size_t stride = std::max<size_t>(1, regionTris_.size() / 1024);
    for (size_t i = 0; i < regionTris_.size(); i += stride) {
        const glm::uvec3& tri = mesh_->triangles[regionTris_[i]];
        lengths.push_back(glm::distance(mesh_->positions[tri.x], mesh_->positions[tri.y]));
    }
    float typical = target_;
    if (!lengths.empty()) {
        std::nth_element(lengths.begin(), lengths.begin() + std::ptrdiff_t(lengths.size() / 2), lengths.end());
        typical = std::min(typical, lengths[lengths.size() / 2]);
    }
    eps_ = std::max(typical * 0.3f, 1e-7f);
    matchMirrors(verts);
}

// A dab remeshes at most maxRegionTriangles triangles, the ones nearest its centre: radius_ shrinks to hold them.
// Finding the region, pairing its mirror images and building the edge heaps cost time in proportion to it, and a
// dab does at most maxOps_ operations whatever its size, so a big brush over a dense Part (803k triangles under a
// brush as big as the head: 100-380 ms a dab, a stalled first stroke) spent most of every dab looking at triangles
// it would not touch. The rest of the brush's disc is remeshed by the dabs that follow, as the brush moves and
// as the operations the cap leaves undone come round again; the brush itself still moves the whole disc.
void DynamicTopology::limitRegion() {
    bvh_->queryTriangles(*mesh_, center_, radius_, regionTris_);
    const auto& p = mesh_->positions;
    // The mesh's own edge length under the brush (a sample): the margins below are in it, not in the target edge, which
    // a big brush makes many triangles long.
    float edge = 0.0f;
    size_t sampled = 0;
    for (size_t i = 0; i < regionTris_.size(); i += regionTris_.size() / 64 + 1, ++sampled) {
        const glm::uvec3& tri = mesh_->triangles[regionTris_[i]];
        edge += glm::distance(p[tri.x], p[tri.y]);
    }
    meshEdge_ = edge / float(std::max<size_t>(sampled, 1));
    cut_ = false;
    if (regionTris_.size() <= maxRegionTriangles) return;
    cut_ = true;
    std::vector<float>& d2 = capDist_;
    d2.clear();
    d2.reserve(regionTris_.size());
    for (uint32_t t : regionTris_) {
        const glm::uvec3& tri = mesh_->triangles[t];
        const glm::vec3 c = (p[tri.x] + p[tri.y] + p[tri.z]) * (1.0f / 3.0f) - center_;
        d2.push_back(glm::dot(c, c));
    }
    std::nth_element(d2.begin(), d2.begin() + std::ptrdiff_t(maxRegionTriangles), d2.end());
    const float nearest = std::sqrt(d2[maxRegionTriangles]) + 2.0f * meshEdge_; // (a triangle or two past the last centre kept)
    radius_ = std::min(radius_, nearest);
    ++stats.limited;
}

bool DynamicTopology::remesh(Mesh& mesh, BVH& bvh, const glm::vec3& center, float radius, float edgeLength,
                             std::span<const SymCopy> mirrors) {
    const auto clock = std::chrono::steady_clock::now();
    moved_.clear();
    recordedNow_.clear();
    if (!dyntopoBlocker(mesh).empty() || !(edgeLength > 0.0f) || !(radius > 0.0f)) return false;
    if (mesh_ && mesh_ != &mesh) return false; // (another mesh mid-stroke)
    if (!mesh.uvs.empty() && mesh.uvs.size() != mesh.triangleCount() * 3) return false; // (UVs that don't fit: leave it alone)
    if (!mesh_) {
        // A former subdivision level (its levels deleted) may still derive its adjacency from them: store it.
        if (mesh.implicitAdjacency()) mesh.rebuildTopology();
        if (!mesh.beginDynamicAdjacency()) return false;
        mesh_ = &mesh;
        bvh_ = &bvh;
        startVertices_ = uint32_t(mesh.vertexCount());
        startTriangles_ = uint32_t(mesh.triangleCount());
        undo_ = std::make_unique<TopologyUndo>();
        vertRec_.assign((mesh.vertexCount() + 63) / 64, 0);
        triRec_.assign((mesh.triangleCount() + 63) / 64, 0);
        deadV_.assign(mesh.vertexCount(), 0);
        deadT_.assign(mesh.triangleCount(), 0);
        changedVFlag_.assign(mesh.vertexCount(), 0);
        // The charts and the footprint are the ones the last stroke left while nothing else has touched the UVs (a footprint made
        // again each stroke would take in the last one's strays, and drawn-in triangles would split the charts).
        if (mesh.uvs.empty()) {
            std::vector<uint32_t>().swap(chartOf_);
            std::vector<uint8_t>().swap(uvMask_);
        } else if (chartOf_.size() != mesh.triangleCount() || uvMask_.empty() || uvHash_ != hashUvs(mesh)) {
            labelCharts();
            buildUvMask();
        }
    }
    center_ = center;
    radius_ = radius;
    target_ = edgeLength;
    // Refine only: an edge counts as stretched at 1.5 times the target (a surface dynamic topology made has edges up to
    // 4/3 of its target, and an even sphere's vary by a quarter: neither is "stretched"), else 4/3 as always.
    const float splitAt = refineOnly ? 1.5f : 4.0f / 3.0f;
    splitLen2_ = (edgeLength * splitAt) * (edgeLength * splitAt);
    collapseLen2_ = (edgeLength * 0.6f) * (edgeLength * 0.6f);
    mirrorSigns_.assign(mirrors.size() > 1 ? mirrors.begin() + 1 : mirrors.end(), mirrors.end());
    // Each copy's inverse (a mirror is its own; a radial turn's is the opposite turn), without the identity.
    mirrorInverse_.clear();
    if (!mirrorSigns_.empty()) {
        const std::vector<size_t> inv = symmetryInverses(mirrors);
        for (size_t k = 1; k < inv.size(); ++k) mirrorInverse_.push_back(inv[k] > 0 ? inv[k] - 1 : k - 1);
    }
    mirrorMaps_.resize(mirrorSigns_.size());
    lazyMirror_.clear(); // (matchMirrors sets it up again)
    listed_ = 0;
    if (++mirrorStamp_ == 0) { // (wrapped: forget every old entry)
        for (MirrorMap& map : mirrorMaps_) std::fill(map.stamp.begin(), map.stamp.end(), 0);
        mirrorStamp_ = 1;
    }
    ops_ = 0;
    maxOps_ = 6000; // (bounds a dab's time: a big brush over fine triangles coarsens them over several dabs)
    limitRegion(); // (and so does the region it looks at: the work follows what it does, not the brush size)
    beginUvDab();

    auto lap = std::chrono::steady_clock::now();
    auto phase = [&](double& into) {
        const auto now = std::chrono::steady_clock::now();
        into += std::chrono::duration<double, std::milli>(now - lap).count();
        lap = now;
    };
    gatherRegion();
    phase(stats.gatherMs);
    if (regionTris_.empty()) return false;
    stats.maxRegion = std::max(stats.maxRegion, regionTris_.size());
    splitPass();
    bvh.refitChanged(mesh);
    phase(stats.splitMs);
    queryRegion();
    phase(stats.gatherMs);
    collapsePass();
    if (dissolveNeedles) dissolvePass();
    phase(stats.collapseMs);
    flipPass();
    phase(stats.flipMs);
    relaxPass();
    if (refineOnly && refineCollapse > 0.0f) relaxPass(); // (Tendril's refine: a second round, for an even trail)
    transferUvs();
    const bool changed = !changedV_.empty() || !changedT_.empty();
    compact();
    stats.maxOps = std::max(stats.maxOps, ops_);
    phase(stats.relaxMs);

    // Rings and normals of everything that changed, the BVH's boxes, and what the renderer must patch.
    const uint32_t nv = uint32_t(mesh.vertexCount());
    for (uint32_t v : changedV_)
        if (v < changedVFlag_.size()) changedVFlag_[v] = 0;
    std::vector<std::pair<uint32_t, uint32_t>> moves(moved_.begin(), moved_.end());
    std::sort(moves.begin(), moves.end());
    std::vector<uint32_t> verts;
    verts.reserve(changedV_.size());
    for (uint32_t v : changedV_) {
        if (v < nv) {
            verts.push_back(v);
            continue;
        }
        // (Past the end now: moved down, or removed.)
        const auto it = std::lower_bound(moves.begin(), moves.end(), std::make_pair(v, 0u));
        if (it != moves.end() && it->first == v) verts.push_back(it->second);
    }
    std::sort(verts.begin(), verts.end());
    verts.erase(std::unique(verts.begin(), verts.end()), verts.end());
    changedV_.clear();
    changedVFlag_.resize(nv, 0);
    for (uint32_t v : verts) {
        ring(v, scratch2_);
        mesh.setNeighbors(v, scratch2_);
        mesh.markDirty(v);
        for (uint32_t t : mesh.vertexTriangles(v)) bvh.touchTriangle(t); // (moved vertices: relaxed, collapsed)
    }
    mesh.updateNormals(verts);
    bvh.refitChanged(mesh);
    mesh.changedTriangles.insert(mesh.changedTriangles.end(), changedT_.begin(), changedT_.end());
    changedT_.clear();
    phase(stats.finishMs);
    lastMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - clock).count();
    return changed;
}

std::unique_ptr<TopologyUndo> DynamicTopology::finish(Mesh& mesh, BVH& bvh) {
    if (!mesh_) return nullptr;
    mesh.endDynamicAdjacency();
    if (bvh.degraded()) bvh.build(mesh);
    std::unique_ptr<TopologyUndo> undo = std::move(undo_);
    undo->vertexCount = startVertices_;
    undo->triangleCount = startTriangles_;
    mesh_ = nullptr;
    bvh_ = nullptr;
    std::vector<uint64_t>().swap(vertRec_);
    std::vector<uint64_t>().swap(triRec_);
    std::vector<uint8_t>().swap(deadV_);
    std::vector<uint8_t>().swap(deadT_);
    std::vector<uint8_t>().swap(changedVFlag_);
    // (The mirror maps and the vertex stamps stay for the next stroke: their stamps make them empty, and
    // sized for the whole mesh they would cost a pass over it to make again.)
    std::vector<uint64_t>().swap(gridKeys_);
    std::vector<uint32_t>().swap(gridHead_);
    std::vector<uint32_t>().swap(gridNext_);
    std::vector<uint32_t>().swap(regionVerts_);
    lazyMirror_.clear();
    listed_ = 0;
    if (!mesh.uvs.empty()) uvHash_ = hashUvs(mesh); // (chartOf_ and uvMask_ stay for the next stroke)
    uvOn_ = false;
    if (undo->vertexSlots.empty() && undo->triangleSlots.empty()) return nullptr;
    return undo;
}

} // namespace sf
