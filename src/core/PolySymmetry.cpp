// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/PolySymmetry.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace sf {

namespace {

constexpr int kCellBits = 21;
constexpr int kCellMax = (1 << kCellBits) - 3;

uint64_t cellKey(int x, int y, int z) {
    return (uint64_t(x) << (2 * kCellBits)) | (uint64_t(y) << kCellBits) | uint64_t(z);
}

} // namespace

PolyMirrorIndex::PolyMirrorIndex(const Mesh& mesh, const Symmetry& sym) : mesh_(&mesh) {
    for (const SymCopy& c : symmetryCopies(sym))
        if (!c.identity()) copies_.push_back(c);
    if (copies_.empty() || mesh.vertexCount() == 0) {
        copies_.clear();
        return;
    }
    AABB box;
    for (const glm::vec3& p : mesh.positions) box.expand(p);
    const float diag = box.valid() ? glm::length(box.extent()) : 0.0f;
    tol_ = std::max(diag * 1e-4f, 1e-9f);
    cell_ = 4.0f * tol_;
    origin_ = box.min;
    grid_.reserve(mesh.vertexCount());
    for (uint32_t v = 0; v < mesh.vertexCount(); ++v) {
        int c[3];
        if (cellOf(mesh.positions[v], c)) grid_.emplace_back(cellKey(c[0], c[1], c[2]), v);
    }
    std::sort(grid_.begin(), grid_.end());
}

bool PolyMirrorIndex::cellOf(const glm::vec3& p, int c[3]) const {
    for (int a = 0; a < 3; ++a) {
        const float f = std::floor((p[a] - origin_[a]) / cell_);
        if (!(f >= -1.0f && f <= float(kCellMax))) return false; // far outside the Part (or not a number): nothing is there
        c[a] = int(f) + 1;
    }
    return true;
}

uint32_t PolyMirrorIndex::partner(size_t c, uint32_t v) const {
    if (c >= copies_.size() || v >= mesh_->vertexCount()) return kNone;
    const glm::vec3 q = copies_[c].point(mesh_->positions[v]);
    int cc[3];
    if (!cellOf(q, cc)) return kNone;
    uint32_t best = kNone;
    float bestD = tol_ * tol_;
    for (int dx = -1; dx <= 1; ++dx)
        for (int dy = -1; dy <= 1; ++dy)
            for (int dz = -1; dz <= 1; ++dz) {
                const int x = cc[0] + dx, y = cc[1] + dy, z = cc[2] + dz;
                if (x < 0 || y < 0 || z < 0 || x > kCellMax + 2 || y > kCellMax + 2 || z > kCellMax + 2) continue;
                const uint64_t key = cellKey(x, y, z);
                auto it = std::lower_bound(grid_.begin(), grid_.end(), std::make_pair(key, uint32_t(0)));
                for (; it != grid_.end() && it->first == key; ++it) {
                    const glm::vec3 d = mesh_->positions[it->second] - q;
                    const float dd = glm::dot(d, d);
                    if (dd <= bestD) {
                        bestD = dd;
                        best = it->second;
                    }
                }
            }
    return best;
}

std::string polyMirrorLostText(size_t lost) {
    return std::to_string(lost) + (lost == 1 ? " mirror partner" : " mirror partners") + " not found";
}

std::string PolyMirrorStats::text() const { return unmatched == 0 ? std::string() : polyMirrorLostText(unmatched); }

namespace {

struct Polygon {
    std::array<uint32_t, 4> v{};
    int n = 0;
};

// The corners of the polygon triangle t belongs to (a quad: its four, sorted; a triangle: its three).
Polygon polygonOf(const Mesh& mesh, uint32_t t) {
    Polygon p;
    const glm::uvec3& a = mesh.triangles[t];
    p.v = {a.x, a.y, a.z, 0};
    p.n = 3;
    const uint32_t u = mesh.quadPartnerAt(t);
    if (u != Mesh::kNoQuad && u < mesh.triangleCount()) {
        const glm::uvec3& b = mesh.triangles[u];
        for (uint32_t w : {b.x, b.y, b.z})
            if (w != a.x && w != a.y && w != a.z) p.v[3] = w, p.n = 4;
    }
    std::sort(p.v.begin(), p.v.begin() + p.n);
    return p;
}

} // namespace

PolyMirrorStats mirrorPolySelection(const Mesh& mesh, const EdgeTopology& topo, const PolyMirrorIndex& index, PolyElement element,
                                    PolyOpSelection& sel) {
    PolyMirrorStats stats;
    const size_t nv = mesh.vertexCount(), nt = mesh.triangleCount();
    if (index.copyCount() == 0) return stats;
    const bool picksFaces = element == PolyElement::Faces, picksEdges = element == PolyElement::Edges;
    // One counter per picked element and copy: how many have a partner.
    std::vector<uint8_t> pointFlag(nv, 0), edgeFlag(topo.edgeCount(), 0);
    std::vector<uint8_t> triFlag = sel.triangleFlags;
    triFlag.resize(nt, 0);
    for (uint32_t v : sel.vertices)
        if (v < nv) pointFlag[v] = 1;
    for (uint32_t e : sel.edges)
        if (e < topo.edgeCount()) edgeFlag[e] = 1;

    // Points.
    {
        const std::vector<uint32_t> src = sel.vertices;
        for (uint32_t v : src)
            for (size_t c = 0; c < index.copyCount(); ++c) {
                const uint32_t w = index.partner(c, v);
                if (w == PolyMirrorIndex::kNone) {
                    if (!picksFaces && !picksEdges) ++stats.unmatched;
                } else {
                    pointFlag[w] = 1;
                }
            }
    }
    // Edges: the edge between the partners of its two ends.
    {
        const std::vector<uint32_t> src = sel.edges;
        for (uint32_t e : src) {
            const glm::uvec2 ends = topo.ends[e];
            for (size_t c = 0; c < index.copyCount(); ++c) {
                const uint32_t a = index.partner(c, ends.x), b = index.partner(c, ends.y);
                uint32_t found = ~0u;
                if (a != PolyMirrorIndex::kNone && b != PolyMirrorIndex::kNone && a != b && a < nv) {
                    const glm::uvec2 want(std::min(a, b), std::max(a, b));
                    for (uint32_t i = topo.vertexOffsets[a]; i < topo.vertexOffsets[a + 1] && found == ~0u; ++i)
                        if (topo.ends[topo.vertexEdges[i]] == want) found = topo.vertexEdges[i];
                }
                if (found != ~0u) edgeFlag[found] = 1;
                else if (picksEdges) ++stats.unmatched;
            }
        }
    }
    // Faces: the polygon whose corners are the partners of the corners.
    if (!sel.triangles.empty()) {
        std::vector<uint32_t> off(nv + 1, 0), list;
        for (const glm::uvec3& t : mesh.triangles)
            for (uint32_t w : {t.x, t.y, t.z}) ++off[w + 1];
        for (size_t i = 0; i < nv; ++i) off[i + 1] += off[i];
        list.resize(off[nv]);
        std::vector<uint32_t> fill(off.begin(), off.end() - 1);
        for (uint32_t t = 0; t < nt; ++t)
            for (uint32_t w : {mesh.triangles[t].x, mesh.triangles[t].y, mesh.triangles[t].z}) list[fill[w]++] = t;
        const std::vector<uint32_t> src = sel.triangles;
        for (uint32_t t : src) {
            const uint32_t u = mesh.quadPartnerAt(t);
            const bool upper = u != Mesh::kNoQuad && u < t; // a quad is counted from its lower half
            const Polygon poly = polygonOf(mesh, t);
            if (!upper && picksFaces) ++stats.selected;
            if (upper) continue;
            for (size_t c = 0; c < index.copyCount(); ++c) {
                Polygon image;
                image.n = poly.n;
                bool all = true;
                for (int k = 0; k < poly.n && all; ++k) {
                    const uint32_t w = index.partner(c, poly.v[size_t(k)]);
                    all = w != PolyMirrorIndex::kNone;
                    image.v[size_t(k)] = w;
                }
                uint32_t found = ~0u;
                if (all) {
                    std::sort(image.v.begin(), image.v.begin() + image.n);
                    for (uint32_t i = off[image.v[0]]; i < off[image.v[0] + 1] && found == ~0u; ++i) {
                        const Polygon q = polygonOf(mesh, list[i]);
                        if (q.n == image.n && std::equal(q.v.begin(), q.v.begin() + q.n, image.v.begin())) found = list[i];
                    }
                }
                if (found == ~0u) {
                    if (picksFaces) ++stats.unmatched;
                    continue;
                }
                if (!triFlag[found]) {
                    if (picksFaces) ++stats.added;
                    triFlag[found] = 1;
                    const uint32_t f = mesh.quadPartnerAt(found);
                    if (f != Mesh::kNoQuad && f < nt) triFlag[f] = 1;
                }
            }
        }
    }

    // Back into the op's lists (sorted, as PolySelection builds them).
    const size_t before = picksFaces ? 0 : picksEdges ? sel.edges.size() : sel.vertices.size();
    sel.vertices.clear();
    for (uint32_t v = 0; v < nv; ++v)
        if (pointFlag[v]) sel.vertices.push_back(v);
    sel.edges.clear();
    sel.edgePairs.clear();
    for (uint32_t e = 0; e < edgeFlag.size(); ++e)
        if (edgeFlag[e]) {
            sel.edges.push_back(e);
            sel.edgePairs.push_back(topo.ends[e]);
        }
    sel.triangles.clear();
    for (uint32_t t = 0; t < nt; ++t)
        if (triFlag[t]) sel.triangles.push_back(t);
    sel.triangleFlags = std::move(triFlag);
    if (!picksFaces) {
        stats.selected = before;
        stats.added = (picksEdges ? sel.edges.size() : sel.vertices.size()) - before;
    }
    return stats;
}

std::vector<float> mirrorPolyWeights(const Mesh& mesh, std::vector<float> weights, const PolyMirrorIndex& index, size_t* unmatched) {
    if (unmatched) *unmatched = 0;
    if (weights.size() != mesh.vertexCount() || index.copyCount() == 0) return weights;
    const std::vector<float> src = weights;
    for (uint32_t v = 0; v < src.size(); ++v) {
        if (src[v] <= 0.0f) continue;
        for (size_t c = 0; c < index.copyCount(); ++c) {
            const uint32_t w = index.partner(c, v);
            if (w == PolyMirrorIndex::kNone) {
                if (unmatched) ++*unmatched;
            } else if (!mesh.vertexHidden(w)) {
                weights[w] = std::max(weights[w], src[v]);
            }
        }
    }
    return weights;
}

std::vector<uint32_t> mirrorPolyItems(const Mesh& mesh, const EdgeTopology& topo, const PolyMirrorIndex& index, PolyElement element,
                                      const std::vector<uint32_t>& items) {
    std::vector<uint32_t> out;
    if (items.empty() || index.copyCount() == 0) return out;
    PolyOpSelection sel;
    sel.triangleFlags.assign(mesh.triangleCount(), 0);
    switch (element) {
    case PolyElement::Points: sel.vertices = items; break;
    case PolyElement::Edges:
        sel.edges = items;
        for (uint32_t e : items) sel.edgePairs.push_back(topo.ends[e]);
        break;
    case PolyElement::Faces:
        for (uint32_t t : items) {
            sel.triangles.push_back(t);
            const uint32_t u = mesh.quadPartnerAt(t);
            if (u != Mesh::kNoQuad && u < mesh.triangleCount()) sel.triangles.push_back(u);
        }
        for (uint32_t t : sel.triangles) sel.triangleFlags[t] = 1;
        break;
    }
    const std::vector<uint32_t> had = items;
    mirrorPolySelection(mesh, topo, index, element, sel);
    std::vector<uint8_t> in;
    const std::vector<uint32_t>& now = element == PolyElement::Points ? sel.vertices : element == PolyElement::Edges ? sel.edges : sel.triangles;
    in.assign(element == PolyElement::Points ? mesh.vertexCount() : element == PolyElement::Edges ? topo.edgeCount() : mesh.triangleCount(), 0);
    for (uint32_t i : had) in[i] = 1;
    for (uint32_t i : now) {
        if (i >= in.size() || in[i]) continue;
        if (element == PolyElement::Faces) { // one entry per polygon: its lower triangle (the overlay's)
            const uint32_t u = mesh.quadPartnerAt(i);
            if (u != Mesh::kNoQuad && u < i) continue;
        }
        out.push_back(i);
    }
    return out;
}

} // namespace sf
