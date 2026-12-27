// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Brushes on micro-displacement levels (core/Micro.h). A dab:
//  1. finds the base triangles it can reach: the BVH over the base, with the radius grown by how far the micro
//     surface can leave the base (the Phong bulge plus the largest displacement), then each triangle's own box;
//  2. saves the grids of triangles the stroke touches for the first time (the undo step: whole tiles);
//  3. finds the brush plane (area normal and centre) from every second grid point under the brush;
//  4. runs the kernel over the triangles in parallel: each grid point inside the brush gets a new scalar;
//  5. stitches: copies of a point on a shared edge or corner are averaged (they differ only where a brush read
//     neighbours, like Smooth), so the surface stays closed.
#include "core/Micro.h"
#include "core/AtomicRef.h"
#include "core/MicroTiles.h"
#include "core/FocusDetail.h"
#include "core/MicroHistory.h"
#include "core/RayTriangle.h"

#include "core/BVH.h"
#include "core/BrushAlpha.h"
#include "core/Sculpt.h"
#include "core/SculptKernel.h"
#include "core/ThreadPool.h"
#include "core/TierConfig.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <thread>
#include <tuple>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace sf {

namespace {
// When the last dab on a micro level was placed (steady clock, ns): a stroke's undo packing on its own thread pauses while
// the next stroke's dabs run (MicroStroke::end, #184). A time, not a count: nothing can leave it stuck.
std::atomic<int64_t> gLastMicroDabNs{0};
int64_t steadyNs() { return std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
void noteMicroDab() { gLastMicroDabNs.store(steadyNs(), std::memory_order_relaxed); }
bool microDabRecently() { return steadyNs() - gLastMicroDabNs.load(std::memory_order_relaxed) < 50'000'000; } // (50 ms)

// Contact facing on a micro level: the micro surface's own normals over one base triangle's grid at a stride `h`, as a mesh
// vertex's: the sum of the grid triangles around a point (those inside the base triangle), so the points along a slot
// carved inside one base triangle lean the way its walls face. fill() evaluates the triangle's points once (each normal
// reads six neighbours).
struct MicroGridNormals {
    std::vector<glm::vec3> pts;
    int cm = 0;
    float out = 1.0f; // (the grid's i, j axes against the base triangle's winding)
    void fill(const MicroTriangle& T, const int16_t* g, float step, uint32_t n, uint32_t h) {
        cm = int(n / h);
        pts.resize(size_t(cm + 1) * size_t(cm + 2) / 2);
        for (int cj = 0; cj <= cm; ++cj)
            for (int ci = 0; ci + cj <= cm; ++ci) {
                glm::vec3 sp, nn;
                const uint32_t i = uint32_t(ci) * h, j = uint32_t(cj) * h;
                T.eval(i, j, sp, nn);
                pts[MicroMesh::index(uint32_t(ci), uint32_t(cj), uint32_t(cm))] = sp + nn * (float(g[MicroMesh::index(i, j, n)]) * step);
            }
        const glm::vec3 o = T.flat(0, 0);
        out = glm::dot(glm::cross(T.flat(n, 0) - o, T.flat(0, n) - o), T.nrm[0] + T.nrm[1] + T.nrm[2]) < 0.0f ? -1.0f : 1.0f;
    }
    // At grid point (ci, cj) of the stride's grid; `base` (the base normal there) when no triangle around it is inside.
    glm::vec3 at(int ci, int cj, const glm::vec3& base) const {
        static constexpr int ring[6][2] = {{1, 0}, {0, 1}, {-1, 1}, {-1, 0}, {0, -1}, {1, -1}}; // (counter-clockwise in i, j)
        const auto inside = [&](int a, int b) { return a >= 0 && b >= 0 && a + b <= cm; };
        const auto P = [&](int a, int b) { return pts[MicroMesh::index(uint32_t(a), uint32_t(b), uint32_t(cm))]; };
        const glm::vec3 p = P(ci, cj);
        glm::vec3 c(0.0f);
        for (int k = 0; k < 6; ++k) {
            const int a0 = ci + ring[k][0], b0 = cj + ring[k][1], a1 = ci + ring[(k + 1) % 6][0], b1 = cj + ring[(k + 1) % 6][1];
            if (inside(a0, b0) && inside(a1, b1)) c += glm::cross(P(a0, b0) - p, P(a1, b1) - p);
        }
        const float l = glm::length(c);
        return l > 1e-20f ? c * (out / l) : base;
    }
};
} // namespace

int microBrushSupport(BrushType type) {
    switch (type) {
    case BrushType::Standard:
    case BrushType::Clay:
    case BrushType::ClayBlock:
    case BrushType::Smooth:
    case BrushType::SmoothPeaks:
    case BrushType::Inflate:
    case BrushType::Flatten:
    case BrushType::Trim:
    case BrushType::Layer: return 2;
    case BrushType::Pinch:
    case BrushType::Crease:
    case BrushType::SharpCrease:
    case BrushType::Move: return 1;
    default: return 0;
    }
}

namespace {

glm::vec3 projectOnPlane(const glm::vec3& v, const glm::vec3& n) { return v - n * glm::dot(v, n); }

// The freedom (1 - mask) the base mesh's own mask leaves each grid point of triangle t, interpolated from its corners
// (the micro level's mask is per grid point, beside it). False, `out` untouched, when its corners are all free.
bool baseFreedom(const Mesh& m, uint32_t t, uint32_t n, std::vector<float>& out) {
    if (!m.hasMask()) return false;
    const glm::uvec3 tr = m.triangles[t];
    const float m0 = m.maskAt(tr.x), m1 = m.maskAt(tr.y), m2 = m.maskAt(tr.z);
    if (m0 <= 0.0f && m1 <= 0.0f && m2 <= 0.0f) return false;
    out.resize(size_t(n + 1) * (n + 2) / 2);
    const float inv = 1.0f / float(n);
    size_t k = 0;
    for (uint32_t j = 0; j <= n; ++j)
        for (uint32_t i = 0; i + j <= n; ++i, ++k) {
            const float masked = (float(n - i - j) * m0 + float(i) * m1 + float(j) * m2) * inv;
            out[k] = masked >= 0.9999f ? 0.0f : 1.0f - masked; // (fully masked corners: exactly none, not rounding off)
        }
    return true;
}

// A base triangle's box grown by its Phong bulge and displacement range.
bool triangleNear(const Mesh& m, const MicroMesh& mm, uint32_t t, const glm::vec3& c, float r) {
    const glm::uvec3 tr = m.triangles[t];
    const glm::vec3 a = m.positions[tr.x], b = m.positions[tr.y], d = m.positions[tr.z];
    const glm::vec3 na = m.normals[tr.x], nb = m.normals[tr.y], nd = m.normals[tr.z];
    float bulge = 0.0f;
    bulge = std::max({bulge, std::abs(glm::dot(b - a, na)), std::abs(glm::dot(d - a, na)), std::abs(glm::dot(a - b, nb)),
                      std::abs(glm::dot(d - b, nb)), std::abs(glm::dot(a - d, nd)), std::abs(glm::dot(b - d, nd))});
    const float grow = bulge * MicroMesh::kPhong + float(mm.triRange[t]) * mm.step;
    const glm::vec3 lo = glm::min(a, glm::min(b, d)) - grow, hi = glm::max(a, glm::max(b, d)) + grow;
    const glm::vec3 q = glm::clamp(c, lo, hi);
    return glm::dot(q - c, q - c) <= r * r;
}

// Every grid point of an n-grid with the values on the points `stride` apart (a grid of n / stride) interpolated
// over the coarse micro triangle holding it (exactly the coarse value on coarse points): each(index, i, j, value).
template <class T, class F>
void forInterpolated(const T* coarse, uint32_t n, uint32_t stride, F&& each) {
    const uint32_t cm = n / stride;
    const float inv = 1.0f / float(stride);
    uint32_t idx = 0;
    for (uint32_t j = 0; j <= n; ++j) {
        const uint32_t cj = j / stride, rj = j % stride;
        const float fj = float(rj) * inv;
        for (uint32_t i = 0; i + j <= n; ++i, ++idx) {
            const uint32_t ci = i / stride, ri = i % stride;
            const float fi = float(ri) * inv;
            T d;
            if (ri == 0 && rj == 0) d = coarse[MicroMesh::index(ci, cj, cm)];
            else if (fi + fj <= 1.0f)
                d = coarse[MicroMesh::index(ci, cj, cm)] * (1.0f - fi - fj) + coarse[MicroMesh::index(ci + 1, cj, cm)] * fi +
                    coarse[MicroMesh::index(ci, cj + 1, cm)] * fj;
            else
                d = coarse[MicroMesh::index(ci + 1, cj, cm)] * (1.0f - fj) + coarse[MicroMesh::index(ci + 1, cj + 1, cm)] * (fi + fj - 1.0f) +
                    coarse[MicroMesh::index(ci, cj + 1, cm)] * (1.0f - fi);
            each(idx, i, j, d);
        }
    }
}

// Writes the change at every grid point from `coarse` changes on the points `stride` apart (the same values as
// forInterpolated): apply(index, change) for the points whose change isn't 0. Coarse cell by cell, skipping the
// cells whose corners are all 0 (#184: a big brush's triangles are mostly outside it, and visiting every fine
// point of them was a tenth of a stroke frame at a high micro level).
template <class F>
void interpolateCoarse(const float* coarse, uint32_t n, uint32_t stride, F&& apply) {
    const uint32_t cm = n / stride;
    const float inv = 1.0f / float(stride);
    auto at = [&](uint32_t ci, uint32_t cj) { return ci + cj <= cm ? coarse[MicroMesh::index(ci, cj, cm)] : 0.0f; };
    for (uint32_t cj = 0; cj <= cm; ++cj)
        for (uint32_t ci = 0; ci + cj <= cm; ++ci) {
            const float c00 = at(ci, cj), c10 = at(ci + 1, cj), c01 = at(ci, cj + 1), c11 = at(ci + 1, cj + 1);
            if (c00 == 0.0f && c10 == 0.0f && c01 == 0.0f && c11 == 0.0f) continue;
            for (uint32_t rj = 0, j = cj * stride; rj < stride && j <= n; ++rj, ++j) {
                const float fj = float(rj) * inv;
                const uint32_t row = MicroMesh::index(0, j, n);
                for (uint32_t ri = 0, i = ci * stride; ri < stride && i + j <= n; ++ri, ++i) {
                    const float fi = float(ri) * inv;
                    float d;
                    if (ri == 0 && rj == 0) d = c00;
                    else if (fi + fj <= 1.0f) d = c00 * (1.0f - fi - fj) + c10 * fi + c01 * fj;
                    else d = c10 * (1.0f - fj) + c11 * (fi + fj - 1.0f) + c01 * (1.0f - fi);
                    if (d != 0.0f) apply(row + i, d);
                }
            }
        }
}

// Rounds `units` (a displacement over its step) to the nearest storable value (no libm call: brushes write
// millions of these).
inline int16_t quantizeUnits(float units) {
    units = std::clamp(units, -32767.0f, 32767.0f);
    return int16_t(units >= 0.0f ? int(units + 0.5f) : -int(0.5f - units));
}

// The six lattice neighbours of (i, j) inside the triangle.
template <class F>
void forNeighbors(uint32_t i, uint32_t j, uint32_t n, F&& f) {
    if (i > 0) f(i - 1, j);
    if (i + j < n) f(i + 1, j);
    if (j > 0) f(i, j - 1);
    if (i + j < n) f(i, j + 1);
    if (j > 0) f(i + 1, j - 1);
    if (i > 0) f(i - 1, j + 1);
}

// Pinch on a height field (Pinch, Crease, Sharp Crease; #125). Pulling the surface sideways towards the brush
// centre is, for a scalar displacement, resampling it from farther out: each point takes the value found where the
// pull brings the surface from (semi-Lagrangian). The values come from the grids as the dab found them (`snap` for
// the triangles it writes), interpolated on the micro triangles, walking across base triangles as far as the pull
// reaches. A scale-adaptive dab (stride > 1) works out the pull on its coarse points and resamples every grid point
// with it interpolated: resampling only the coarse points and interpolating their change handed each coarse point's
// detail to the points between, dab after dab (a hatch along big strokes). An interpolated value never leaves the range of the values around it, so
// unlike sharpening against the neighbours' average (which made every dab grow grid-scale noise) nothing amplifies,
// however many dabs land on a point.
struct PinchSampler {
    const Mesh& m;
    const MicroMesh& mm;
    const int16_t* snap = nullptr;
    const uint32_t* snapOf = nullptr; // per base triangle: its tile in `snap` + 1 (0: not written this dab, read mm.disp)

    const int16_t* grid(uint32_t t) const {
        return snapOf[t] ? snap + size_t(snapOf[t] - 1) * mm.samples : mm.disp.data() + size_t(t) * mm.samples;
    }
    // The flat base point of grid point (i, j) of triangle t (corners in triangle order).
    glm::vec3 flat(uint32_t t, float i, float j) const {
        const glm::uvec3 tr = m.triangles[t];
        const glm::vec3 a = m.positions[tr.x];
        const float inv = 1.0f / float(mm.n);
        return a + (m.positions[tr.y] - a) * (i * inv) + (m.positions[tr.z] - a) * (j * inv);
    }
    // The displacement (in units of the step) at `q` near the flat base, starting from triangle t.
    float sample(uint32_t t, const glm::vec3& q) const {
        float w1 = 0.0f, w2 = 0.0f;
        for (int steps = 0;; ++steps) {
            const glm::uvec3 tr = m.triangles[t];
            const glm::vec3 a = m.positions[tr.x], e1 = m.positions[tr.y] - a, e2 = m.positions[tr.z] - a, d = q - a;
            const float g11 = glm::dot(e1, e1), g12 = glm::dot(e1, e2), g22 = glm::dot(e2, e2);
            const float det = g11 * g22 - g12 * g12;
            if (!(det > 0.0f)) break; // (degenerate: its first corner)
            const float d1 = glm::dot(d, e1), d2 = glm::dot(d, e2);
            w1 = (g22 * d1 - g12 * d2) / det;
            w2 = (g11 * d2 - g12 * d1) / det;
            const float w0 = 1.0f - w1 - w2;
            // Outside: on to the neighbour across the edge facing the most negative weight (edge e runs from corner
            // e to e + 1, so w2 < 0 is past edge 0, w0 past edge 1, w1 past edge 2).
            const float lowest = std::min({w0, w1, w2});
            if (lowest >= -1e-5f || steps == 32) break;
            const int e = lowest == w2 ? 0 : lowest == w0 ? 1 : 2;
            const uint32_t nb = mm.edgeNeighbor[size_t(t) * 3 + size_t(e)];
            if (nb == MicroMesh::kNone) break; // (a boundary: the nearest point inside)
            t = nb >> 2;
        }
        // Clamped into the triangle.
        w1 = std::max(w1, 0.0f), w2 = std::max(w2, 0.0f);
        if (w1 + w2 > 1.0f) {
            const float k = 1.0f / (w1 + w2);
            w1 *= k, w2 *= k;
        }
        const uint32_t cm = mm.n, n = mm.n;
        const int16_t* g = grid(t);
        const float fi = w1 * float(cm), fj = w2 * float(cm);
        uint32_t i0 = std::min(uint32_t(fi), cm - 1), j0 = std::min(uint32_t(fj), cm - 1);
        if (i0 + j0 > cm - 1) {
            if (fi >= fj) i0 = cm - 1 - j0;
            else j0 = cm - 1 - i0;
        }
        const float a = std::clamp(fi - float(i0), 0.0f, 1.0f), b = std::clamp(fj - float(j0), 0.0f, 1.0f);
        auto at = [&](uint32_t i, uint32_t j) { return float(g[MicroMesh::index(i, j, n)]); };
        if (a + b <= 1.0f || i0 + j0 + 2 > cm) {
            const float c = std::max(1.0f - a - b, 0.0f);
            return (at(i0, j0) * c + at(i0 + 1, j0) * a + at(i0, j0 + 1) * b) / (c + a + b);
        }
        return at(i0 + 1, j0) * (1.0f - b) + at(i0 + 1, j0 + 1) * (a + b - 1.0f) + at(i0, j0 + 1) * (1.0f - a);
    }
};

} // namespace

void MicroStroke::begin(Mesh& m) {
    MicroMesh& mm = mutableMicro(m);
    mm.ensureTopology(m);
    if (mm.dirtyBits.size() != (size_t(mm.baseTriangles) + 63) / 64) mm.dirtyBits.assign((size_t(mm.baseTriangles) + 63) / 64, 0);
    tileOf_.assign(mm.baseTriangles, 0);
    tiles_.clear();
    oldDisp_.clear();
    oldMask_.clear();
    maskAdded_ = false;
    if (dabStamp_.size() != mm.baseTriangles) {
        dabStamp_.assign(mm.baseTriangles, 0);
        stitchStamp_.assign(mm.baseTriangles, 0);
        dabEpoch_ = 0;
    }
    if (vertStamp_.size() != m.vertexCount()) vertStamp_.assign(m.vertexCount(), 0);
    strokeStep_ = mm.step;
    lastAdd_ = 0.0f;
    grabMirrors_.clear();
    grabTris_.clear();
    grabWeight_.clear();
    grabNormal_.clear();
    grabTotal_ = glm::vec3(0.0f);
    baseEdge_ = mm.baseEdge;
    bornKeys_.clear();
    bornSet_.clear();
    oldTiles_.clear();
    lastDepth = 0, lastTiles = 0;
    if (MicroTiles::enabled() && !mm.tiles) {
        mm.tiles = std::make_shared<MicroTiles>();
        mm.tiles->residentBudget = MicroTiles::defaultResidentBudget();
    }
    if (mm.tiles && mm.tiles->maxDepth.size() != mm.baseTriangles) mm.tiles->resize(mm.baseTriangles);
    strokeStamp_ = mm.tiles ? mm.tiles->useStamp + 1 : 0;
    mm.stroking = true;
    mm.grabbing = false;
    active_ = true;
}

// Saves the grids of the triangles in `tris` that this stroke hasn't touched yet.
void MicroStroke::touch(MicroMesh& mm, std::span<const uint32_t> tris) {
    if (mm.focus) mm.focus->ensureFull(mm, tris, true); // (edits write full tiles only)
    const size_t S = mm.samples, before = tiles_.size();
    for (uint32_t t : tris)
        if (!tileOf_[t]) {
            tiles_.push_back(t);
            tileOf_[t] = uint32_t(tiles_.size());
        }
    if (tiles_.size() == before) return;
    oldDisp_.resize(tiles_.size() * S);
    if (mm.hasMask()) oldMask_.resize(tiles_.size() * S);
    poolFor(tiles_.size() - before, [&](size_t b, size_t e) {
        for (size_t i = before + b; i < before + e; ++i) {
            const size_t t = tiles_[i];
            std::copy_n(mm.disp.data() + t * S, S, oldDisp_.data() + i * S);
            if (mm.hasMask()) std::copy_n(mm.mask.data() + t * S, S, oldMask_.data() + i * S);
        }
    }, 64);
}

// Makes the copies of every shared point of triangles `tris` equal again (see the file comment).
void MicroStroke::stitch(const Mesh& m, MicroMesh& mm, std::span<const uint32_t> tris, const uint8_t* changed) {
    const uint32_t n = mm.n, S = mm.samples;
    const uint32_t epoch = dabEpoch_;
    auto inDab = [&](uint32_t t) { return dabStamp_[t] == epoch; };
    if (stitchStamp_.size() != mm.baseTriangles) stitchStamp_.assign(mm.baseTriangles, 0);
    auto hit = [&](uint32_t t) { AtomicRef<uint32_t>(stitchStamp_[t]).store(epoch, std::memory_order_relaxed); };
    // Edges: each shared edge once, by the lower triangle of the two (both in this dab), or copied from a hidden
    // neighbour (which brushes leave alone).
    poolFor(tris.size(), [&](size_t b, size_t e) {
        for (size_t s = b; s < e; ++s) {
            const uint32_t t = tris[s];
            const glm::uvec3 tt = m.triangles[t];
            int16_t* g = mm.disp.data() + size_t(t) * S;
            uint8_t* mk = mm.hasMask() ? mm.mask.data() + size_t(t) * S : nullptr;
            for (int ed = 0; ed < 3; ++ed) {
                const uint32_t nb = mm.edgeNeighbor[size_t(t) * 3 + size_t(ed)];
                if (nb == MicroMesh::kNone) continue;
                const uint32_t u = nb >> 2;
                const int f = int(nb & 3);
                const bool hiddenU = m.triangleHidden(u);
                if (!(inDab(u) && t < u) && !(hiddenU && !inDab(u))) continue;
                int16_t* h = mm.disp.data() + size_t(u) * S;
                uint8_t* hk = mk ? mm.mask.data() + size_t(u) * S : nullptr;
                const bool reversed = m.triangles[u][f] != tt[ed];
                for (uint32_t k = 1; k < n; ++k) {
                    uint32_t i, j, i2, j2;
                    MicroMesh::edgePoint(ed, k, n, i, j);
                    MicroMesh::edgePoint(f, reversed ? n - k : k, n, i2, j2);
                    const uint32_t a = MicroMesh::index(i, j, n), c = MicroMesh::index(i2, j2, n);
                    if (hiddenU) {
                        if (g[a] != h[c] || (mk && mk[a] != hk[c])) hit(t);
                        g[a] = h[c];
                        if (mk) mk[a] = hk[c];
                    } else {
                        const int16_t v = int16_t((int(g[a]) + int(h[c]) + (int(g[a]) + int(h[c]) >= 0 ? 1 : 0)) / 2);
                        const uint8_t mv = mk ? uint8_t((int(mk[a]) + int(hk[c]) + 1) / 2) : 0;
                        if (g[a] != v || (mk && mk[a] != mv)) hit(t);
                        if (h[c] != v || (mk && hk[c] != mv)) hit(u);
                        g[a] = h[c] = v;
                        if (mk) mk[a] = hk[c] = mv;
                    }
                }
            }
        }
    }, 64);
    // Corners: every base vertex of these triangles once, averaged over the triangles around it in this dab (or
    // taken from a hidden one).
    corners_.clear();
    const uint32_t vmark = epoch;
    for (uint32_t t : tris) {
        const glm::uvec3 tt = m.triangles[t];
        for (int k = 0; k < 3; ++k)
            if (vertStamp_[tt[k]] != vmark) {
                vertStamp_[tt[k]] = vmark;
                corners_.push_back(tt[k]);
            }
    }
    poolFor(corners_.size(), [&](size_t b, size_t e) {
        for (size_t s = b; s < e; ++s) {
            const uint32_t v = corners_[s];
            const IndexRing ring = m.vertexTriangles(v);
            auto cornerIndex = [&](uint32_t u) {
                const glm::uvec3 ut = m.triangles[u];
                const int c = ut.x == v ? 0 : ut.y == v ? 1 : 2;
                return size_t(u) * S + (c == 0 ? 0 : c == 1 ? MicroMesh::index(n, 0, n) : MicroMesh::index(0, n, n));
            };
            long sum = 0, msum = 0;
            int count = 0;
            int hiddenValue = 0, hiddenMask = 0;
            bool fromHidden = false;
            for (uint32_t u : ring) {
                const size_t ci = cornerIndex(u);
                if (!inDab(u)) {
                    if (m.triangleHidden(u) && !fromHidden) {
                        fromHidden = true;
                        hiddenValue = mm.disp[ci];
                        hiddenMask = mm.hasMask() ? mm.mask[ci] : 0;
                    }
                    continue;
                }
                sum += mm.disp[ci];
                if (mm.hasMask()) msum += mm.mask[ci];
                ++count;
            }
            if (!count) continue;
            const int16_t value = fromHidden ? int16_t(hiddenValue)
                                             : int16_t((sum + (sum >= 0 ? count / 2 : -(count / 2))) / count);
            const uint8_t mval = fromHidden ? uint8_t(hiddenMask) : uint8_t((msum + count / 2) / count);
            for (uint32_t u : ring) {
                if (!inDab(u)) continue;
                const size_t ci = cornerIndex(u);
                if (mm.disp[ci] != value || (mm.hasMask() && mm.mask[ci] != mval)) hit(u);
                mm.disp[ci] = value;
                if (mm.hasMask()) mm.mask[ci] = mval;
            }
        }
    }, 256);
    // Ranges (the kernel grew them for what it wrote): stitching averaged shared points with the neighbours, so
    // a triangle's edges may now hold its neighbour's larger value.
    poolFor(tris.size(), [&](size_t b, size_t e) {
        for (size_t s = b; s < e; ++s) {
            const uint32_t t = tris[s];
            const int16_t* g = mm.disp.data() + size_t(t) * S;
            int r = mm.triRange[t];
            for (int ed = 0; ed < 3; ++ed)
                for (uint32_t k = 0; k < n; ++k) {
                    uint32_t i, j;
                    MicroMesh::edgePoint(ed, k, n, i, j);
                    r = std::max(r, std::abs(int(g[MicroMesh::index(i, j, n)])));
                }
            mm.triRange[t] = uint16_t(std::min(r, 32767));
        }
    }, 64);
    for (size_t s = 0; s < tris.size(); ++s) {
        const uint32_t t = tris[s];
        if (changed && !changed[s] && stitchStamp_[t] != epoch) continue; // (nothing of it moved)
        mm.rangeMax = std::max(mm.rangeMax, mm.triRange[t]);
        mm.markDirty(t);
    }
    ++mm.revision;
}

void MicroStroke::dab(Mesh& m, const BVH& bvh, BrushType type, const glm::vec3& center, const glm::vec3& viewDir, float radius,
                      float strength, bool invert, float focal, const glm::vec3& alphaUp, bool maskBrush, float maskStrength,
                      const BrushAlpha* alpha, const std::function<float(const glm::vec3&)>& texture,
                      const glm::vec3& strokeDir, float pxPerUnit) {
    if (!active_ || !m.micro || radius <= 0.0f) return;
    if (!maskBrush && microBrushSupport(type) == 0) return;
    noteMicroDab();
    auto clock = std::chrono::steady_clock::now();
    MicroMesh& mm = *m.micro; // (made unique by begin)
    const uint32_t n = mm.n, S = mm.samples;
    const float r = radius, r2 = r * r;
    const float s = std::clamp(strength, 0.0f, 1.0f);
    const float sign = invert ? -1.0f : 1.0f;
    // An alpha reaches its square's corners, the square Clay Block tip a little past the circle (as Sculpt.cpp).
    const bool useAlpha = alpha && !alpha->empty() && !maskBrush;
    const bool facingOn = !maskBrush && glm::dot(facingNormal, facingNormal) > 0.0f; // (Contact facing)
    const float reach = useAlpha ? kAlphaReach : type == BrushType::ClayBlock && !maskBrush ? 1.3f : 1.0f;

    // The displacement range this dab may need: widened first (it costs precision) when what a dab adds could
    // pass it; a dab that still clips (planes far off) widens it for the next one.
    if (!maskBrush) {
        lastAdd_ = 0.12f * r * s;
        widen(mm, float(mm.rangeMax) * mm.step + lastAdd_);
    }

    // 1. The base triangles within reach.
    if (++dabEpoch_ == 0) {
        std::fill(dabStamp_.begin(), dabStamp_.end(), 0);
        std::fill(stitchStamp_.begin(), stitchStamp_.end(), 0);
        std::fill(vertStamp_.begin(), vertStamp_.end(), 0);
        dabEpoch_ = 1;
    }
    microQueryTriangles(m, bvh, center, r * reach, cand_); // (each node grown by the displacement under it)
    std::erase_if(cand_, [&](uint32_t t) { return m.triangleHidden(t) || !triangleNear(m, mm, t, center, r * reach); });
    if (!maskBrush && cand_.size() > 1) dropCoveredTriangles(m, bvh, viewDir, r * reach, cand_); // (a shell under another one the brush crosses: not this surface's plane or moves)
    if (cand_.empty()) return;
    for (uint32_t t : cand_) dabStamp_[t] = dabEpoch_;
    if (maskBrush && !mm.hasMask()) {
        mm.mask.assign(mm.disp.size(), 0);
        oldMask_.assign(tiles_.size() * S, 0); // (the tiles saved so far had no mask: zeros)
        maskAdded_ = true;
        mm.maskDirty = true;
    }
    touch(mm, cand_);
    const double dabFindMs = lapMs(clock);
    findMs += dabFindMs;

    // The kernel's stride (step 3).
    const float microEdge = baseEdge_ / float(n);
    uint32_t stride = 1;
    if (adaptive && microEdge > 0.0f)
        while (stride < n && microEdge * float(stride * 2) <= r / float(kBrushSamples)) stride *= 2;

    // 2. The brush plane: weighted area normal and centre over every second grid point under the brush, coarser (up
    // to the kernel's stride) only while the brush still covers planeSamples points (#184: every second fine point
    // of every triangle a big brush reached was a fifth of a stroke frame at a high micro level). Small and detail
    // brushes keep every second point.
    // Contact facing: the contact normal, the micro surface's normals within a quarter of the radius that face about the way
    // the hint (facingNormal: the picked normal) does (contactNormal's rule), at the kernel's stride.
    glm::vec3 contact(0.0f);
    if (facingOn) {
        const float near = 0.25f * r, near2 = near * near;
        const glm::vec3 hint = glm::normalize(facingNormal);
        glm::dvec3 sum(0.0);
        MicroTriangle T;
        MicroGridNormals gn;
        for (uint32_t t : cand_) {
            if (!triangleNear(m, mm, t, center, near)) continue;
            T.set(m, t, n);
            const int16_t* g = mm.disp.data() + size_t(t) * S;
            gn.fill(T, g, mm.step, n, n >= 4 ? 2 : 1); // (the plane's stride)
            for (int cj = 0; cj <= gn.cm; ++cj)
                for (int ci = 0; ci + cj <= gn.cm; ++ci) {
                    const glm::vec3 p = gn.pts[MicroMesh::index(uint32_t(ci), uint32_t(cj), uint32_t(gn.cm))];
                    const float d2 = glm::dot(p - center, p - center);
                    if (d2 >= near2) continue;
                    const glm::vec3 sn = gn.at(ci, cj, glm::normalize(T.nrm[0] + T.nrm[1] + T.nrm[2]));
                    if (glm::dot(sn, hint) > kContactCone) sum += glm::dvec3(sn * brushFalloff(std::sqrt(d2), near));
                }
        }
        const double l = glm::length(sum);
        contact = l > 1e-20 ? glm::vec3(sum / l) : hint;
        // The falloff along the surface, on the base (as Sculptor::keepFacing does on a mesh): its vertices within reach
        // (and two edges, so the corners of the triangles reached are in), flooded from the centre.
        // (a fold within the brush, some corner unreached: again kDetourFlood radii wide, how far round, keepFacing's)
        const float pad = 2.0f * baseEdge_ + float(mm.rangeMax) * mm.step;
        ConnectedScratch flood;
        flood.stamp.swap(floodStamp_), flood.queue.swap(floodQueue_), flood.dist.swap(floodDist_), flood.epoch = floodEpoch_;
        brushVertices(m, bvh, center, r * reach + pad, floodVerts_);
        const size_t within = floodVerts_.size();
        keepConnected(m, center, floodVerts_, flood, &floodSurface_, &contact);
        PieceStamps st{flood.epoch, 0};
        if (floodVerts_.size() != within) {
            brushVertices(m, bvh, center, r * reach * kDetourFlood + pad, floodWide_);
            floodVerts_ = floodWide_;
            keepConnected(m, center, floodVerts_, flood, &floodSurface_, &contact);
            st = markClosedPieces(m, floodWide_, flood);
        }
        flood.stamp.swap(floodStamp_), flood.queue.swap(floodQueue_), flood.dist.swap(floodDist_), floodEpoch_ = flood.epoch;
        floodReached_ = st.reached, floodClosed_ = st.closed;
        // Each base vertex's detour (detourRadii): the grid's points mix their corners' (the detour changes smoothly along
        // the surface; the distance along it, a cone round the centre, does not, and its mix cut whole triangles).
        for (size_t k = 0; k < floodVerts_.size(); ++k) {
            const uint32_t v = floodVerts_[k];
            floodDist_[v] = detourRadii(glm::distance(m.positions[v], center), floodSurface_[k], baseEdge_, r * reach);
        }
    }
    // A point's detour: its base triangle's corners' (`D`; a corner the flood didn't reach: past the cut, unless on a
    // piece of its own, markClosedPieces: none) mixed by where it lies.
    const auto cornerSurface = [&](uint32_t t, float D[3]) {
        const glm::uvec3 tr = m.triangles[t];
        for (int k = 0; k < 3; ++k) {
            const uint32_t at = !floodVerts_.empty() && tr[k] < floodStamp_.size() ? floodStamp_[tr[k]] : 0u;
            D[k] = at != 0u && at == floodReached_ ? floodDist_[tr[k]] : at != 0u && at == floodClosed_ ? 0.0f : 2.0f * kDetourCut;
        }
    };
    const auto surfaceShare = [&](const float D[3], uint32_t i, uint32_t j) {
        return (D[0] * float(n - i - j) + D[1] * float(i) + D[2] * float(j)) / float(n);
    };
    // A point's weight from its normal `sn` and its detour (contactWeight, Sculpt.h).
    const auto facingAt = [&](const glm::vec3& sn, float detour) {
        return contactWeight(facingWeight(sn, contact, facingAngle), detour, glm::dot(sn, contact));
    };
    glm::vec3 areaNormal(0.0f), areaCenter(0.0f);
    const bool needPlane = !maskBrush && type != BrushType::Smooth && type != BrushType::SmoothPeaks && type != BrushType::Inflate && type != BrushType::Pinch;
    if (needPlane) {
        uint32_t planeStride = n >= 4 ? 2 : 1;
        // (grid points in the brush's disc at a spacing: one per 0.866 spacing^2)
        auto covers = [&](uint32_t st) { const float e = microEdge * float(st); return 3.14159265f * r2 / (0.866f * e * e); };
        while (planeStride * 2 <= stride && covers(planeStride * 2) >= planeSamples) planeStride *= 2;
        lastPlaneStride = planeStride;
        struct Sum {
            glm::dvec3 nrm{0.0}, ctr{0.0};
            double w = 0.0;
        };
        const size_t block = 8;
        std::vector<Sum> sums((cand_.size() + block - 1) / block);
        poolFor(cand_.size(), [&](size_t b, size_t e) {
            Sum acc;
            MicroTriangle T;
            thread_local MicroGridNormals gn;
            for (size_t ci = b; ci < e; ++ci) {
                const uint32_t t = cand_[ci];
                T.set(m, t, n);
                const int16_t* g = mm.disp.data() + size_t(t) * S;
                float D[3];
                if (facingOn) gn.fill(T, g, mm.step, n, planeStride), cornerSurface(t, D);
                for (uint32_t j = 0; j <= n; j += planeStride)
                    for (uint32_t i = 0; i + j <= n; i += planeStride) {
                        glm::vec3 sp, nn;
                        T.eval(i, j, sp, nn);
                        const glm::vec3 p = sp + nn * (float(g[MicroMesh::index(i, j, n)]) * mm.step);
                        const float d2 = glm::dot(p - center, p - center);
                        if (d2 >= r2) continue;
                        const float w = brushFalloff(std::sqrt(d2), r, focal) *
                                        (facingOn ? facingAt(gn.at(int(i / planeStride), int(j / planeStride), nn), surfaceShare(D, i, j)) : 1.0f);
                        acc.nrm += glm::dvec3(nn * w);
                        acc.ctr += glm::dvec3(p * w);
                        acc.w += w;
                    }
            }
            sums[b / block] = acc;
        }, block, 2);
        Sum total;
        for (const Sum& x : sums) total.nrm += x.nrm, total.ctr += x.ctr, total.w += x.w;
        if (total.w <= 0.0) {
            // nothing under the brush (it only grazed the boxes): the stitch below still runs for the saved tiles
            areaNormal = -viewDir;
            areaCenter = center;
        } else {
            areaCenter = glm::vec3(total.ctr / total.w);
            const double len = glm::length(total.nrm);
            areaNormal = len > 1e-12 ? glm::vec3(total.nrm / len) : -viewDir;
        }
    }
    const double dabPlaneMs = lapMs(clock);
    kernelMs += dabPlaneMs;
    glm::vec3 up = projectOnPlane(alphaUp, areaNormal);
    if (glm::length(up) < 1e-6f)
        up = projectOnPlane(std::abs(areaNormal.x) < 0.9f ? glm::vec3(1, 0, 0) : glm::vec3(0, 1, 0), areaNormal);
    up = glm::normalize(up);
    const glm::vec3 right = glm::cross(up, areaNormal);
    // Adaptive Detail tiles (core/MicroTiles.h): a dab finer than the root grid writes delta tiles at its own depth
    // and leaves the root alone (the plane, found above, is the same).
    lastDepth = 0, lastTiles = 0;
    if (mm.tiles && !maskBrush) {
        const int depth = MicroTiles::depthFor(baseEdge_ / float(n), r, pxPerUnit);
        std::function<float(uint32_t, const float*, const glm::vec3&, float)> facingTile;
        if (facingOn)
            facingTile = [&](uint32_t t, const float* w, const glm::vec3& nn, float) {
                float D[3];
                cornerSurface(t, D);
                return facingAt(nn, D[0] * w[0] + D[1] * w[1] + D[2] * w[2]);
            };
        if (depth > 0 && dabTiles(m, type, center, r, s, invert, focal, areaNormal, areaCenter, right, up, useAlpha ? alpha : nullptr, texture, depth,
                                  facingTile)) {
            lastDepth = depth;
            kernelMs += lapMs(clock);
            return;
        }
    }
    const float layerHeight = r * 0.08f * s;
    const bool readsNeighbours = type == BrushType::Smooth || type == BrushType::SmoothPeaks;
    // Pinch, Crease and Sharp Crease pull the surface towards the centre (PinchSampler), reading the grids as the
    // dab found them: those it writes copied first.
    const bool pinches = !maskBrush && (type == BrushType::Pinch || type == BrushType::Crease || type == BrushType::SharpCrease);
    if (pinches) {
        if (snapOf_.size() != mm.baseTriangles) snapOf_.assign(mm.baseTriangles, 0);
        snap_.resize(cand_.size() * S);
        poolFor(cand_.size(), [&](size_t b, size_t e) {
            for (size_t ci = b; ci < e; ++ci) {
                std::copy_n(mm.disp.data() + size_t(cand_[ci]) * S, S, snap_.data() + ci * S);
                snapOf_[cand_[ci]] = uint32_t(ci + 1);
            }
        }, 64);
    }
    // Sharp Crease pulls across the stroke only (as on a mesh), so the groove narrows without bunching up along it.
    const glm::vec3 alongStroke = glm::length(strokeDir) > 1e-12f ? glm::normalize(strokeDir) : glm::vec3(0.0f);

    // 3. The kernel, in parallel over the triangles (each writes only its own grid). Scale-adaptive: the brush is
    // evaluated on the grid points `stride` apart, about kBrushSamples across its radius, and the points in between
    // get the change interpolated over the coarse micro triangle holding them (a big brush moves big forms; the
    // finer displacement rides on top unchanged). Brush evaluation then costs the same at any micro level; what
    // grows with the level is only writing the interpolated values.
    lastStride = stride;
    const uint32_t cm = n / stride;
    std::vector<uint64_t> visited((cand_.size() + 7) / 8, 0);
    std::vector<float> clipped((cand_.size() + 7) / 8, 0.0f); // per block: the largest |d| that didn't fit
    const float invStep = 1.0f / mm.step;
    const PinchSampler pinchSampler{m, mm, snap_.data(), snapOf_.data()};
    // Which candidates the kernel writes (#184): the stitch marks only those (and the ones it changes) dirty. Marking every
    // candidate re-shaded the whole square an alpha reaches, most of it untouched, and the stroke's shading fell seconds behind.
    changed_.assign(cand_.size(), 0);
    poolFor(cand_.size(), [&](size_t b, size_t e) {
        thread_local std::vector<int16_t> before;
        thread_local std::vector<float> coarse, baseFree;
        thread_local std::vector<glm::vec3> coarsePull; // pinches at stride > 1: the pull on the coarse points
        thread_local std::vector<glm::vec4> coarsePinch; // ... with the depth change
        thread_local MicroGridNormals gn; // (Contact facing)
        MicroTriangle T;
        uint64_t count = 0;
        float over = 0.0f;
        for (size_t ci = b; ci < e; ++ci) {
            const uint32_t t = cand_[ci];
            T.set(m, t, n);
            int16_t* g = mm.disp.data() + size_t(t) * S;
            uint8_t* mk = mm.hasMask() ? mm.mask.data() + size_t(t) * S : nullptr;
            const float* bf = !maskBrush && baseFreedom(m, t, n, baseFree) ? baseFree.data() : nullptr;
            if (readsNeighbours && !maskBrush) before.assign(g, g + S); // Jacobi: neighbours as they were
            float D[3];
            if (facingOn) gn.fill(T, g, mm.step, n, stride), cornerSurface(t, D); // (before this triangle's writes)
            const int16_t* old = !maskBrush && type == BrushType::Layer ? oldDisp_.data() + size_t(tileOf_[t] - 1) * S : nullptr;
            coarse.assign(size_t(cm + 1) * (cm + 2) / 2, 0.0f);
            const bool pullCoarse = pinches && stride > 1;
            if (pullCoarse) coarsePull.assign(coarse.size(), glm::vec3(0.0f));
            // Smooth and Smooth Peaks at stride > 1 (#220): the coarse points give the brush's weight only, and every grid
            // point takes its own neighbours' average (the write below). Interpolating the coarse points' change left the
            // points between them as they were: a big Smooth kept every crease along the coarse micro triangles (a
            // diamond lattice after a big Flatten), and smoothed at a scale that jumped with the stride.
            const bool smoothFine = readsNeighbours && !maskBrush && stride > 1;
            bool any = false;
            uint32_t cidx = 0;
            for (uint32_t cj = 0; cj <= cm; ++cj)
                for (uint32_t cii = 0; cii + cj <= cm; ++cii, ++cidx) {
                    const uint32_t i = cii * stride, j = cj * stride, idx = MicroMesh::index(i, j, n);
                    glm::vec3 sp, nn;
                    T.eval(i, j, sp, nn);
                    const float d = float(g[idx]) * mm.step;
                    const glm::vec3 p = sp + nn * d;
                    const glm::vec3 o = p - center;
                    const float dist2 = glm::dot(o, o);
                    if (dist2 >= r2 * reach * reach) continue;
                    ++count;
                    if (maskBrush) {
                        if (dist2 >= r2) continue;
                        coarse[cidx] = std::clamp(maskStrength, 0.0f, 1.0f) * brushFalloff(std::sqrt(dist2), r, focal);
                        any = true;
                        continue;
                    }
                    float f = useAlpha ? alpha->stamp(glm::dot(o, right) / r, glm::dot(o, up) / r, focal)
                                       : brushFalloff(std::sqrt(dist2), r, focal);
                    if (type == BrushType::ClayBlock && !useAlpha) { // square tip, rounded corners (as Sculpt.cpp)
                        const float cheb = std::max(std::abs(glm::dot(o, right)), std::abs(glm::dot(o, up))) / r;
                        const float corner = std::clamp((1.3f - std::sqrt(dist2) / r) / 0.3f, 0.0f, 1.0f);
                        const float edge = std::clamp((1.0f - cheb) / 0.35f, 0.0f, 1.0f);
                        f = edge * edge * (3.0f - 2.0f * edge) * corner;
                    }
                    if (texture) f *= texture(p);
                    if (facingOn) f *= facingAt(gn.at(int(cii), int(cj), nn), surfaceShare(D, i, j));
                    if (mk && stride == 1) f *= 1.0f - float(mk[idx]) / 255.0f; // (coarse: the fine points' mask, below)
                    if (bf && stride == 1) f *= bf[idx];
                    if (f <= 0.0f) continue;
                    const float facingRaw = glm::dot(nn, areaNormal);
                    const float facing = std::max(facingRaw, 0.3f); // moving along nn reaches a plane this much slower
                    // The plane brushes (Flatten, Clay, Clay Block, Trim) move a point along its normal towards their
                    // plane. A point turned edge-on or away from it (a fold's far wall, a scan's noisy normal) can't
                    // get there that way: moving it anyway only takes it further, dab after dab, into a spike where
                    // the dabs pile up (a stroke's end). Those stay put, and no point moves more than a quarter of
                    // the brush a dab.
                    const bool reachesPlane = facingRaw > 0.1f;
                    const float planeCap = r * 0.25f * f;
                    float delta = 0.0f;
                    auto neighbourAverage = [&](float& lo, float& hi) {
                        float sum = 0.0f;
                        int c = 0;
                        lo = 1e30f, hi = -1e30f;
                        forNeighbors(cii, cj, cm, [&](uint32_t a2, uint32_t b2) {
                            const float v = float(before[MicroMesh::index(a2 * stride, b2 * stride, n)]);
                            sum += v, ++c;
                            lo = std::min(lo, v), hi = std::max(hi, v);
                        });
                        return c ? sum / float(c) : float(before[idx]);
                    };
                    // The surface pulled by k times its offset from the centre (along the base): the change, in world
                    // units (at stride > 1 the pull is kept for the write below, which resamples every grid point).
                    auto pinch = [&](float k, bool across) {
                        glm::vec3 pull = projectOnPlane(center - p, nn);
                        if (across) pull -= alongStroke * glm::dot(pull, alongStroke);
                        if (pullCoarse) {
                            coarsePull[cidx] = pull * k;
                            any = any || k != 0.0f;
                            return 0.0f;
                        }
                        const glm::vec3 from = pinchSampler.flat(t, float(i), float(j)) - pull * k;
                        return (pinchSampler.sample(t, from) - float(pinchSampler.grid(t)[idx])) * mm.step;
                    };
                    if (smoothFine) {
                        coarse[cidx] = std::min(1.0f, s * f);
                        any = true;
                        continue;
                    }
                    switch (type) {
                    case BrushType::Standard: delta = sign * s * r * 0.06f * f * glm::dot(areaNormal, nn); break;
                    case BrushType::Inflate: delta = sign * s * r * 0.05f * f; break;
                    case BrushType::Smooth: {
                        float lo, hi;
                        const float avg = neighbourAverage(lo, hi);
                        delta = (avg - float(before[idx])) * mm.step * std::min(1.0f, s * f);
                        break;
                    }
                    case BrushType::SmoothPeaks: { // the heights above the neighbours' average come down
                        float lo, hi;
                        const float avg = neighbourAverage(lo, hi);
                        delta = std::min(0.0f, avg - float(before[idx])) * mm.step * std::min(1.0f, s * f);
                        break;
                    }
                    case BrushType::Flatten: {
                        if (!reachesPlane) break;
                        const float h = glm::dot(p - areaCenter, areaNormal);
                        delta = std::clamp(-h * s * f * (invert ? -0.5f : 1.0f) / facing, -planeCap, planeCap);
                        break;
                    }
                    case BrushType::Clay: {
                        if (!reachesPlane) break;
                        float k;
                        const glm::vec3 pp = PlaneKernel::clayPlaneAt(areaCenter, areaNormal, center, sign, r * 0.05f * s, k); // (reaches the cursor)
                        const float h = glm::dot(p - pp, areaNormal);
                        if (sign * h < 0.0f) delta = std::clamp(-h * f * clayPull(s) * k / facing, -planeCap, planeCap);
                        break;
                    }
                    case BrushType::ClayBlock: {
                        if (!reachesPlane) break;
                        const glm::vec3 pp = areaCenter + areaNormal * (sign * r * 0.08f * s);
                        const float h = glm::dot(p - pp, areaNormal);
                        if (sign * h < 0.0f) delta = std::clamp(-h * f * clayPull(s) / facing, -planeCap, planeCap);
                        break;
                    }
                    case BrushType::Trim: {
                        if (!reachesPlane) break;
                        const glm::vec3 pp = areaCenter - areaNormal * (sign * r * 0.02f * s);
                        const float h = glm::dot(p - pp, areaNormal);
                        if (sign * h > 0.0f) delta = std::clamp(-h * std::min(1.0f, std::sqrt(f) * trimGain(s)) / facing, -planeCap, planeCap);
                        break;
                    }
                    case BrushType::Layer: {
                        // Up to one height per stroke above where the point started (overlaps never stack).
                        const float start = float(old[idx]) * mm.step;
                        const float target = start + sign * layerHeight * f;
                        delta = sign > 0.0f ? std::max(0.0f, target - d) : std::min(0.0f, target - d);
                        break;
                    }
                    // (the pulls of the mesh brushes, core/SculptKernel.h)
                    case BrushType::Pinch: delta = pinch(sign * 0.2f * s * f, false); break;
                    case BrushType::Crease: delta = -sign * s * r * 0.05f * f * f + pinch(0.25f * s * f, false); break;
                    case BrushType::SharpCrease:
                        delta = -sign * s * r * 0.08f * f * f * f * f + pinch(0.3f * s * f, true);
                        break;
                    default: break;
                    }
                    coarse[cidx] = delta;
                    any = any || delta != 0.0f;
                }
            if (!any) continue;
            changed_[ci] = 1;
            // Write: every grid point gets the change interpolated from the coarse points around it (stride 1: its own).
            int triMax = mm.triRange[t];
            auto apply = [&](uint32_t idx, float delta) {
                if (maskBrush) {
                    const float a = std::clamp(delta, 0.0f, 1.0f);
                    const float cur = float(mk[idx]) * (1.0f / 255.0f);
                    const float nv = invert ? cur * (1.0f - a) : cur + (1.0f - cur) * a;
                    mk[idx] = uint8_t(std::clamp(int(nv * 255.0f + 0.5f), 0, 255));
                    return;
                }
                if (stride > 1 && mk) delta *= 1.0f - float(mk[idx]) * (1.0f / 255.0f);
                if (stride > 1 && bf) delta *= bf[idx];
                const float nd = float(g[idx]) + delta * invStep; // (in units of the step)
                if (std::abs(nd) > 32767.0f) over = std::max(over, std::abs(nd) * mm.step);
                const int16_t q = quantizeUnits(nd);
                g[idx] = q;
                triMax = std::max(triMax, q >= 0 ? int(q) : -int(q));
            };
            if (stride == 1) {
                for (uint32_t k = 0; k < S; ++k)
                    if (coarse[k] != 0.0f) apply(k, coarse[k]);
            } else if (pullCoarse) {
                // The depth change and the pull interpolated together; each grid point resampled with its pull.
                coarsePinch.resize(coarse.size());
                for (size_t k = 0; k < coarse.size(); ++k) coarsePinch[k] = glm::vec4(coarsePull[k], coarse[k]);
                const int16_t* own = pinchSampler.grid(t);
                forInterpolated(coarsePinch.data(), n, stride, [&](uint32_t idx, uint32_t i, uint32_t j, const glm::vec4& v) {
                    float delta = v.w;
                    if (v.x != 0.0f || v.y != 0.0f || v.z != 0.0f) {
                        const glm::vec3 from = pinchSampler.flat(t, float(i), float(j)) - glm::vec3(v);
                        delta += (pinchSampler.sample(t, from) - float(own[idx])) * mm.step;
                    }
                    if (delta != 0.0f) apply(idx, delta);
                });
                count += S;
            } else if (smoothFine) {
                // Each grid point towards its neighbours' average (as at stride 1), by the interpolated weight.
                forInterpolated(coarse.data(), n, stride, [&](uint32_t idx, uint32_t i, uint32_t j, float w) {
                    if (w <= 0.0f) return;
                    float d;
                    if (i > 0 && j > 0 && i + j < n) { // (inside: the rows above and below by offset)
                        const int16_t* q = before.data() + idx;
                        const ptrdiff_t up = ptrdiff_t(n + 1 - j), down = -ptrdiff_t(n + 2 - j);
                        d = (int(q[-1]) + q[1] + q[up] + q[up - 1] + q[down] + q[down + 1]) * (1.0f / 6.0f) - float(*q);
                    } else {
                        float sum = 0.0f;
                        int c = 0;
                        forNeighbors(i, j, n, [&](uint32_t a2, uint32_t b2) { sum += float(before[MicroMesh::index(a2, b2, n)]), ++c; });
                        d = c ? sum / float(c) - float(before[idx]) : 0.0f;
                    }
                    if (type == BrushType::SmoothPeaks) d = std::min(0.0f, d);
                    d *= w;
                    if (std::abs(d) >= 0.5f) apply(idx, d * mm.step); // (less rounds back to the value it has)
                });
                count += S;
            } else {
                interpolateCoarse(coarse.data(), n, stride, apply);
                count += S;
            }
            mm.triRange[t] = uint16_t(std::min(triMax, 32767));
        }
        visited[b / 8] = count;
        clipped[b / 8] = over;
    }, 8, 2);
    for (uint64_t c : visited) points += c;
    const double dabKernelMs = lapMs(clock);
    kernelMs += dabKernelMs;
    float over = 0.0f;
    for (float c : clipped) over = std::max(over, c);

    if (pinches)
        for (uint32_t t : cand_) snapOf_[t] = 0;

    // 4. Stitch the shared points.
    stitch(m, mm, cand_, maskBrush ? nullptr : changed_.data());
    if (over > 0.0f) widen(mm, over * 1.5f);
    const double dabStitchMs = lapMs(clock);
    stitchMs += dabStitchMs;
    // SF_STROKE_LOG: one line per dab, where its time went (the app's line per frame sums these)
    static const bool log = std::getenv("SF_STROKE_LOG") != nullptr;
    if (log)
        std::fprintf(stderr, "micro dab: %zu of %zu triangles changed, stride %u: find %.1f, plane %.1f, kernel %.1f, stitch %.1f ms\n",
                     size_t(std::count(changed_.begin(), changed_.end(), uint8_t(1))), cand_.size(), stride, dabFindMs, dabPlaneMs,
                     dabKernelMs, dabStitchMs);
}

bool MicroStroke::layTakes(BrushType type) {
    return type == BrushType::Standard || type == BrushType::Inflate || type == BrushType::Clay || type == BrushType::Flatten || type == BrushType::Trim;
}

namespace {

// What one dab adds to a grid point's height: dab()'s formulas, for a round tip.
struct LayKernel {
    BrushType type;
    glm::vec3 center, normal{0.0f}, middle{0.0f}, plane{0.0f}; // plane: a point of the one it fills up to or cuts down to
    float r, r2, s, sign, focal, share, gain = 1.0f;
    bool invert;
    LayKernel(BrushType t, const MicroStroke::LayDab& d)
        : type(t), center(d.center), r(d.radius), r2(d.radius * d.radius), s(std::clamp(d.strength, 0.0f, 1.0f)), sign(d.invert ? -1.0f : 1.0f), focal(d.focal),
          share(d.share), invert(d.invert) {}
    void settle(const glm::vec3& areaNormal, const glm::vec3& areaCenter) {
        normal = areaNormal, middle = plane = areaCenter;
        if (type == BrushType::Clay) plane = PlaneKernel::clayPlaneAt(areaCenter, areaNormal, center, sign, r * 0.05f * s, gain), gain *= clayPull(s);
        if (type == BrushType::Trim) plane = areaCenter - areaNormal * (sign * r * 0.02f * s);
        plane += areaNormal * MicroStroke::tryPlaneOff;
    }
    // `free`: what a mask lets it move, 0..1.
    float add(const glm::vec3& p, const glm::vec3& nn, float free) const {
        const glm::vec3 o = p - center;
        const float far = glm::dot(o, o);
        if (!(far < r2)) return 0.0f;
        const float f = brushFalloff(std::sqrt(far), r, focal) * free;
        if (f <= 0.0f) return 0.0f;
        if (type == BrushType::Standard) return share * sign * s * r * 0.06f * f * glm::dot(normal, nn);
        if (type == BrushType::Inflate) return share * sign * s * r * 0.05f * f;
        const float toward = glm::dot(nn, normal), h = glm::dot(p - plane, normal), cap = r * 0.25f * f;
        if (!(toward > 0.1f)) return 0.0f; // (edge-on to the plane: it can't get there along its normal)
        float by = 0.0f;
        if (type == BrushType::Flatten) by = -h * s * f * (invert ? -0.5f : 1.0f);
        else if (type == BrushType::Clay) by = sign * h < 0.0f ? -h * f * gain : 0.0f;
        else by = sign * h > 0.0f ? -h * std::min(1.0f, std::sqrt(f) * trimGain(s)) : 0.0f;
        return share * std::clamp(by / std::max(toward, 0.3f), -cap, cap);
    }
};

} // namespace

MicroStroke::Laid MicroStroke::layWithin(Mesh& m, const BVH& bvh, BrushType type, std::span<const LayDab> dabs, const LayPlace& place) {
    auto clock = std::chrono::steady_clock::now();
    MicroMesh& mm = *m.micro;
    const uint32_t n = mm.n, S = mm.samples;
    const size_t D = dabs.size();
    std::vector<LayKernel> kernels;
    kernels.reserve(D);
    for (const LayDab& d : dabs) kernels.emplace_back(type, d);

    // 1. The triangles the stroke can reach: as dab() finds them, wider by what the dabs before can have raised or lowered there. A dab whose ball lies in
    // another's asks nothing (from the last on: those reach the furthest).
    std::vector<glm::vec4> balls;
    const bool raises = type != BrushType::Flatten && type != BrushType::Trim; // (those go to a plane: by the detail's height, however many dabs)
    {
        std::vector<float> wides(D, 0.0f);
        poolFor(D, [&](size_t b, size_t e) {
            for (size_t k = b; k < e; ++k) {
                const LayKernel& d = kernels[k];
                if (!(d.r > 0.0f) || !std::isfinite(d.r) || !std::isfinite(glm::dot(d.center, d.center))) continue;
                float grown = 0.0f;
                for (size_t j = 0; j < k; ++j)
                    if (raises && glm::distance(kernels[j].center, d.center) < 1.5f * (kernels[j].r + d.r)) grown += 0.06f * kernels[j].r * kernels[j].s * kernels[j].share;
                if (k > 0) grown += 0.05f * d.r; // (some room from the start: the pick's filter lags, and what goes to a plane moves by the detail's height)
                wides[k] = d.r + 2.0f * std::min(grown, d.r); // (the surface and the dab on it)
            }
        }, 16, 4);
        for (size_t k = D; k-- > 0;) {
            if (!(wides[k] > 0.0f)) continue;
            const glm::vec3 c = kernels[k].center;
            const bool within = std::any_of(balls.begin(), balls.end(), [&](const glm::vec4& b) { return glm::distance(glm::vec3(b), c) + wides[k] <= b.w * 1.0001f; });
            if (!within) balls.push_back(glm::vec4(c, wides[k]));
        }
    }
    std::vector<std::vector<uint32_t>> found(balls.size());
    poolFor(balls.size(), [&](size_t b, size_t e) {
        for (size_t k = b; k < e; ++k) {
            const glm::vec3 c = balls[k];
            microQueryTriangles(m, bvh, c, balls[k].w, found[k]);
            std::erase_if(found[k], [&](uint32_t t) { return m.triangleHidden(t) || !triangleNear(m, mm, t, c, balls[k].w); });
        }
    }, 1, 2);
    if (++dabEpoch_ == 0) {
        std::fill(dabStamp_.begin(), dabStamp_.end(), 0);
        std::fill(stitchStamp_.begin(), stitchStamp_.end(), 0);
        std::fill(vertStamp_.begin(), vertStamp_.end(), 0);
        dabEpoch_ = 1;
    }
    cand_.clear();
    for (const auto& r : found)
        for (uint32_t t : r)
            if (dabStamp_[t] != dabEpoch_) dabStamp_[t] = dabEpoch_, cand_.push_back(t);
    if (cand_.empty()) return Laid::Done;
    std::sort(cand_.begin(), cand_.end());
    layFindMs = lapMs(clock);
    // Shells under the one the brush is on (dropCoveredTriangles): every corner is asked once a stroke, and only a dab that reaches one with something before it
    // has its own triangles sorted out.
    std::vector<glm::vec3> ways;
    float lowest = 1e30f; // (the ray that starts lowest meets all the others meet)
    for (size_t k = 0; k < D; ++k) {
        if (!(kernels[k].r > 0.0f)) continue;
        lowest = std::min(lowest, kernels[k].r);
        if (std::find(ways.begin(), ways.end(), dabs[k].viewDir) == ways.end()) ways.push_back(dabs[k].viewDir);
    }
    const auto hiding = [&](const std::vector<uint32_t>& tris) { // which of them have such a corner
        std::vector<uint8_t> out(tris.size(), 0);
        std::vector<uint32_t> corners;
        corners.reserve(tris.size() * 3);
        for (uint32_t t : tris)
            for (int i = 0; i < 3; ++i) corners.push_back(m.triangles[t][i]);
        std::sort(corners.begin(), corners.end());
        corners.erase(std::unique(corners.begin(), corners.end()), corners.end());
        std::vector<uint8_t> all(corners.size(), 0), one;
        if (ways.size() > 8) std::fill(all.begin(), all.end(), uint8_t(1)); // (a view that turns under the stroke: each dab asks for itself)
        else
            for (const glm::vec3& way : ways) {
                coveredFront(m, bvh, way, lowest, corners, one);
                for (size_t i = 0; i < all.size(); ++i) all[i] |= one[i];
            }
        if (std::find(all.begin(), all.end(), uint8_t(1)) != all.end())
            poolFor(tris.size(), [&](size_t b, size_t e) {
                for (size_t c = b; c < e; ++c)
                    for (int i = 0; i < 3; ++i) out[c] |= all[size_t(std::lower_bound(corners.begin(), corners.end(), m.triangles[tris[c]][i]) - corners.begin())];
            }, 512);
        return out;
    };
    std::vector<uint8_t> behind = hiding(cand_);
    layCoverMs = lapMs(clock);
    if (mm.focus) mm.focus->ensureFull(mm, cand_, false); // (the sample reads them; what the dabs reach is marked as changed below)

    // 2. The dabs' planes, from a sample of the grid points that goes through the dabs with them: as many under the smallest dab as steady its plane.
    float least = 1e30f;
    for (const LayKernel& d : kernels)
        if (d.r > 0.0f) least = std::min(least, d.r);
    uint32_t apart = n >= 4 ? 2 : 1;
    const auto covers = [&](uint32_t st) { const float e = baseEdge_ / float(n) * float(st); return 3.14159265f * least * least / (0.866f * e * e); };
    while (apart * 2 <= n && covers(apart * 2) >= layEnough) apart *= 2;
    lastPlaneStride = apart;
    struct Sampled {
        glm::vec3 at, normal;
        float now, free;
    };
    size_t C = cand_.size(); // (it grows where a dab goes past what was looked for)
    const uint32_t cs = n / apart, per = (cs + 1) * (cs + 2) / 2;
    struct Box { // where a triangle's grid points are, as far as the sample tells, and `pad` for those between
        glm::vec3 lo, hi;
        float pad;
        bool meets(const glm::vec3& c, float r) const {
            const glm::vec3 o = glm::clamp(c, lo, hi) - c;
            return glm::dot(o, o) < (r + pad) * (r + pad);
        }
    };
    std::vector<Box> boxes(C);
    std::vector<Sampled> sample(C * per);
    const auto freedom = [&](uint32_t t, std::vector<float>& base) { // (what the masks let a grid point move; null: all of it)
        const bool some = baseFreedom(m, t, n, base);
        if (!mm.hasMask()) return some ? base.data() : nullptr;
        if (!some) base.assign(S, 1.0f);
        const uint8_t* mk = mm.mask.data() + size_t(t) * S;
        for (uint32_t i = 0; i < S; ++i) base[i] *= 1.0f - float(mk[i]) / 255.0f;
        return base.data();
    };
    const auto asFound = [&](size_t c, std::vector<float>& base) { // a triangle's sample and box as the stroke found it
        MicroTriangle T;
        const uint32_t t = cand_[c];
        T.set(m, t, n);
        const int16_t* g = mm.disp.data() + size_t(t) * S;
        const float* free = freedom(t, base);
        Sampled* q = &sample[c * per];
        glm::vec3 lo(1e30f), hi(-1e30f);
        float low = 1e30f, high = -1e30f;
        for (uint32_t j = 0; j <= n; j += apart)
            for (uint32_t i = 0; i + j <= n; i += apart, ++q) {
                const uint32_t idx = MicroMesh::index(i, j, n);
                T.eval(i, j, q->at, q->normal);
                q->now = float(g[idx]) * mm.step, q->free = free ? free[idx] : 1.0f;
                const glm::vec3 p = q->at + q->normal * q->now;
                lo = glm::min(lo, p), hi = glm::max(hi, p), low = std::min(low, q->now), high = std::max(high, q->now);
            }
        const auto [least16, most16] = std::minmax_element(g, g + S);
        boxes[c] = {lo, hi, std::max({low - float(*least16) * mm.step, float(*most16) * mm.step - high, 0.0f}) + mm.bulgeMax * 0.25f + baseEdge_ / float(cs) * 0.25f};
    };
    poolFor(C, [&](size_t b, size_t e) {
        std::vector<float> base;
        for (size_t c = b; c < e; ++c) asFound(c, base);
    }, 64, 2);
    struct Sum {
        glm::dvec3 nrm{0.0}, ctr{0.0};
        double w = 0.0;
        void add(const Sum& o) { nrm += o.nrm, ctr += o.ctr, w += o.w; }
    };
    std::vector<Sum> sums;
    // Where the pen touches when a dab's turn comes: its ray, against the surface as the dabs before have left it. (Seen at a slant the raised surface meets the
    // ray beside the old place, not above it.)
    std::vector<std::vector<uint32_t>> by(C); // each triangle's dabs so far, in order
    // A ray that skims an outline meets a ridge between the sample's points, or passes over one of its faces: so the grid's own faces are asked, in the sample's
    // cells the ray can go through, the nearest first.
    std::vector<float> between(C, -1.0f); // how far a triangle's grid points stand off the sample's faces, once it is asked for
    const auto offFaces = [&](size_t c) {
        if (between[c] >= 0.0f) return between[c];
        const int16_t* g = mm.disp.data() + size_t(cand_[c]) * S;
        float most = 0.0f;
        const auto at = [&](uint32_t i, uint32_t j) { return float(g[MicroMesh::index(i * apart, j * apart, n)]); };
        for (uint32_t j = 0; j <= n; ++j)
            for (uint32_t i = 0; i + j <= n; ++i) {
                const uint32_t ci = i / apart, cj = j / apart;
                const float x = float(i % apart) / float(apart), y = float(j % apart) / float(apart);
                if (x == 0.0f && y == 0.0f) continue;
                const float face = x + y <= 1.0f ? at(ci, cj) * (1.0f - x - y) + at(ci + 1, cj) * x + at(ci, cj + 1) * y
                                                 : at(ci + 1, cj + 1) * (x + y - 1.0f) + at(ci, cj + 1) * (1.0f - x) + at(ci + 1, cj) * (1.0f - y);
                most = std::max(most, std::abs(float(g[MicroMesh::index(i, j, n)]) - face));
            }
        return between[c] = most * mm.step + mm.bulgeMax * 0.25f + baseEdge_ / float(cs) * 0.25f; // (the rest as Box::pad)
    };
    // The dabs bend the surface between the sample's points as well: each by its greatest move times (a cell's edge / its radius) squared, over the triangles it reached.
    std::vector<float> bent(C, 0.0f);
    struct Cell {
        float enter;
        uint32_t c, i, j;
        bool upper;
    };
    std::vector<Cell> cells;
    // A cell a ray has asked for keeps its grid points: the next ray there takes them through the dabs since, not through all of them again.
    struct GridPoint {
        glm::vec3 at, normal, now;
        float height, free;
    };
    const size_t across = apart + 1, room = across * across, perTriangle = size_t(cs) * cs * 2;
    std::vector<uint32_t> keptAt(C * perTriangle, ~0u), keptDabs; // by cell: its place in `kept`; by place: how many of its triangle's dabs it has been through
    std::vector<GridPoint> kept;
    std::vector<float> let;
    const auto meet = [&](const glm::vec3& from, const glm::vec3& dir, bool frontOnly, RayHit& hit) {
        const float len = glm::length(dir);
        if (!(len > 1e-9f)) return false;
        const glm::vec3 way = dir / len;
        const glm::vec3 inv(1.0f / (std::abs(way.x) > 1e-20f ? way.x : 1e-20f), 1.0f / (std::abs(way.y) > 1e-20f ? way.y : 1e-20f), 1.0f / (std::abs(way.z) > 1e-20f ? way.z : 1e-20f));
        const auto through = [&](const glm::vec3& lo, const glm::vec3& hi, float pad, float& enter) {
            const glm::vec3 t0 = (lo - pad - from) * inv, t1 = (hi + pad - from) * inv, tn = glm::min(t0, t1), tf = glm::max(t0, t1);
            enter = std::max({tn.x, tn.y, tn.z, 0.0f});
            return enter <= std::min({tf.x, tf.y, tf.z});
        };
        cells.clear();
        for (size_t c = 0; c < C; ++c) {
            float enter;
            if (!through(boxes[c].lo, boxes[c].hi, boxes[c].pad + bent[c], enter)) continue;
            const float pad = offFaces(c) + bent[c];
            const Sampled* q = &sample[c * per];
            const auto pos = [&](uint32_t i, uint32_t j) {
                const Sampled& a = q[MicroMesh::index(i, j, cs)];
                return a.at + a.normal * a.now;
            };
            for (uint32_t j = 0; j < cs; ++j)
                for (uint32_t i = 0; i + j < cs; ++i) {
                    const glm::vec3 b1 = pos(i + 1, j), b2 = pos(i, j + 1);
                    for (int upper = 0; upper < (i + j + 1 < cs ? 2 : 1); ++upper) {
                        const glm::vec3 a = upper ? pos(i + 1, j + 1) : pos(i, j);
                        if (through(glm::min(a, glm::min(b1, b2)), glm::max(a, glm::max(b1, b2)), pad, enter)) cells.push_back({enter, uint32_t(c), i, j, upper != 0});
                    }
                }
        }
        std::sort(cells.begin(), cells.end(), [](const Cell& a, const Cell& b) { return std::tie(a.enter, a.c, a.j, a.i, a.upper) < std::tie(b.enter, b.c, b.j, b.i, b.upper); });
        float best = std::numeric_limits<float>::max();
        for (const Cell& cell : cells) {
            if (cell.enter > best) break;
            const uint32_t tri = cand_[cell.c];
            if (m.triangleHidden(tri)) continue;
            const auto each = [&](GridPoint* grid, auto&& what) {
                for (uint32_t y = 0; y <= apart; ++y)
                    for (uint32_t x = 0; x + y <= apart; ++x) what(grid[size_t(y) * across + x], x, y);
            };
            uint32_t& place = keptAt[cell.c * perTriangle + (size_t(cell.j) * cs + cell.i) * 2 + size_t(cell.upper)];
            if (place == ~0u) {
                place = uint32_t(keptDabs.size()), keptDabs.push_back(0), kept.resize(kept.size() + room);
                MicroTriangle T;
                T.set(m, tri, n);
                const float* free = freedom(tri, let);
                const int16_t* g = mm.disp.data() + size_t(tri) * S;
                each(&kept[place * room], [&](GridPoint& p, uint32_t x, uint32_t y) { // (an upper cell: from its far corner back)
                    const uint32_t i = cell.upper ? (cell.i + 1) * apart - x : cell.i * apart + x, j = cell.upper ? (cell.j + 1) * apart - y : cell.j * apart + y, idx = MicroMesh::index(i, j, n);
                    T.eval(i, j, p.at, p.normal);
                    p.height = float(g[idx]) * mm.step, p.free = free ? free[idx] : 1.0f, p.now = p.at + p.normal * p.height;
                });
            }
            GridPoint* grid = &kept[place * room];
            if (const std::vector<uint32_t>& laid = by[cell.c]; keptDabs[place] < laid.size()) {
                each(grid, [&](GridPoint& p, uint32_t, uint32_t) {
                    if (!(p.free > 0.0f)) return;
                    for (size_t w = keptDabs[place]; w < laid.size(); ++w) p.height += kernels[laid[w]].add(p.at + p.normal * p.height, p.normal, p.free);
                    p.now = p.at + p.normal * p.height;
                });
                keptDabs[place] = uint32_t(laid.size());
            }
            const auto point = [&](uint32_t x, uint32_t y) -> const glm::vec3& { return grid[size_t(y) * across + x].now; };
            const auto face = [&](const glm::vec3& a, const glm::vec3& b, const glm::vec3& c) {
                RayTriangleHit at;
                if (!rayTriangle(from, way, a, b, c, at) || !(at.t > 0.0f && at.t < best) || (frontOnly && looksAway(a, b, c, way))) return;
                best = at.t, hit.triangle = tri, hit.normal = glm::cross(b - a, c - a);
            };
            for (uint32_t y = 0; y < apart; ++y)
                for (uint32_t x = 0; x + y < apart; ++x) {
                    // (each face's corners in microRaycast's order: the same sums, the same bits)
                    if (cell.upper) face(point(x, y + 1), point(x, y), point(x + 1, y));
                    else face(point(x, y), point(x + 1, y), point(x, y + 1));
                    if (x + y + 1 >= apart) continue;
                    if (cell.upper) face(point(x + 1, y + 1), point(x, y + 1), point(x + 1, y));
                    else face(point(x + 1, y), point(x + 1, y + 1), point(x, y + 1));
                }
        }
        if (best == std::numeric_limits<float>::max()) return false;
        hit.t = best, hit.position = from + way * best;
        if (const float l = glm::length(hit.normal); l > 0.0f) hit.normal /= l;
        return true;
    };
    // The same with all the stroke has not looked for, which is as it was, by microRaycast's rules: a ray that misses the base finds nothing, however high the
    // heights stand beyond its outline, and one that meets the base but no height takes the point under it.
    float known = -1.0f; // how far along the dab's first ray the surface was when its place was looked for: nothing of the rest stands before that
    size_t asked = 0;
    std::vector<LayRay> asks; // (layProof)
    const char* answer = "nothing";
    if (layRays) layRays->clear();
    const auto look = [&](const glm::vec3& origin, const glm::vec3& dir, bool frontOnly, RayHit& hit) {
        const float before = std::exchange(known, -1.0f);
        RayHit base, near, other;
        const bool front = bvh.raycast(m, origin, dir, base, frontOnly);
        answer = "off the base";
        if (!front && !(frontOnly && bvh.raycast(m, origin, dir, base))) return false;
        answer = "nothing";
        const bool met = meet(origin, dir, frontOnly, near);
        if (met) hit = near, answer = "own";
        if (met && near.t <= before) return true;
        const glm::vec3 way = glm::normalize(dir);
        if (microRaycast(m, bvh, origin, dir, other, frontOnly, cand_) && !(met && near.t < glm::dot(other.position - origin, way))) {
            hit = other, hit.t = glm::dot(other.position - origin, way), answer = "the rest";
            return true;
        }
        if (met) return true;
        if (!front) return false;
        answer = "under the base";
        hit = base;
        const auto own = std::lower_bound(cand_.begin(), cand_.end(), base.triangle);
        if (own == cand_.end() || *own != base.triangle) {
            hit.position = microUnderBase(m, base, &hit.normal), hit.t = glm::dot(hit.position - origin, way);
            return !(frontOnly && glm::dot(hit.normal, dir) > 0.0f);
        }
        std::vector<float> free;
        MicroTriangle T;
        T.set(m, base.triangle, n);
        const float* let = freedom(base.triangle, free);
        hit.position = microUnderBase(m, base, &hit.normal, [&](uint32_t i, uint32_t j) {
            const uint32_t idx = MicroMesh::index(i, j, n);
            float h = float(mm.disp[size_t(base.triangle) * S + idx]) * mm.step;
            glm::vec3 p, nn;
            T.eval(i, j, p, nn);
            if (!let || let[idx] > 0.0f)
                for (uint32_t w : by[size_t(own - cand_.begin())]) h += kernels[w].add(p + nn * h, nn, let ? let[idx] : 1.0f);
            return h;
        });
        hit.t = glm::dot(hit.position - origin, way);
        return !(frontOnly && glm::dot(hit.normal, dir) > 0.0f);
    };
    const LayCast cast = [&](const glm::vec3& origin, const glm::vec3& dir, bool frontOnly, RayHit& hit) {
        const bool on = look(origin, dir, frontOnly, hit);
        if (layProof) asks.push_back({asked, origin, glm::normalize(dir), frontOnly, 0.0f, 0, ""});
        if (layRays) layRays->push_back({asked, origin, glm::normalize(dir), frontOnly, on ? hit.t : -1.0f, on ? hit.triangle : ~0u, answer});
        return on;
    };
    // layProof: every grid point of every triangle found, taken through the dabs as they come, and every face asked.
    std::vector<glm::vec3> flat, up, all;
    std::vector<float> stands, frees;
    const auto proofOf = [&](size_t c) {
        MicroTriangle T;
        T.set(m, cand_[c], n);
        const float* free = freedom(cand_[c], let);
        for (uint32_t j = 0; j <= n; ++j)
            for (uint32_t i = 0; i + j <= n; ++i) {
                const uint32_t idx = MicroMesh::index(i, j, n);
                const size_t x = c * S + idx;
                T.eval(i, j, flat[x], up[x]);
                stands[x] = float(mm.disp[size_t(cand_[c]) * S + idx]) * mm.step, all[x] = flat[x] + up[x] * stands[x];
                frees[x] = free ? free[idx] : 1.0f;
            }
    };
    if (layProof) {
        flat.resize(C * S), up.resize(C * S), all.resize(C * S), stands.resize(C * S), frees.resize(C * S, 1.0f);
        for (size_t c = 0; c < C; ++c) proofOf(c);
    }
    const auto prove = [&](size_t k) {
        ++layProof->dabs;
        const auto eachFace = [&](size_t c, auto&& each) {
            for (uint32_t j = 0; j < n; ++j)
                for (uint32_t i = 0; i + j < n; ++i) {
                    const glm::vec3 &p1 = all[c * S + MicroMesh::index(i + 1, j, n)], &p2 = all[c * S + MicroMesh::index(i, j + 1, n)];
                    each(all[c * S + MicroMesh::index(i, j, n)], p1, p2);
                    if (i + j + 1 < n) each(p1, all[c * S + MicroMesh::index(i + 1, j + 1, n)], p2);
                }
        };
        if (asks.empty()) return;
        // Beside the pen's own: rays from its eye past edges where one face looks at it and the next doesn't, a little to either side.
        const LayRay pen = asks.front();
        std::vector<glm::vec3> ridges;
        for (size_t c = 0; c < C; ++c) {
            glm::vec3 last(0.0f);
            int before = 0;
            eachFace(c, [&](const glm::vec3& a, const glm::vec3& b, const glm::vec3& d) {
                const glm::vec3 middle = (a + b + d) / 3.0f;
                const int now = looksAway(a, b, d, middle - pen.from) ? 1 : 2;
                if (before && now != before) ridges.push_back((last + b) * 0.5f);
                last = b, before = now;
            });
        }
        std::vector<std::pair<glm::vec3, glm::vec3>> around(C); // (all its points: a ray that misses it meets none of its faces)
        for (size_t c = 0; c < C; ++c) {
            glm::vec3 lo(1e30f), hi(-1e30f);
            for (size_t x = c * S; x < (c + 1) * S; ++x) lo = glm::min(lo, all[x]), hi = glm::max(hi, all[x]);
            around[c] = {lo - 1e-3f * baseEdge_, hi + 1e-3f * baseEdge_};
        }
        const size_t pens = asks.size();
        for (size_t i = 0; i < 16 && !ridges.empty(); ++i) {
            const glm::vec3 at = ridges[(k * 7919 + i * (ridges.size() / 16 + 1)) % ridges.size()], off(float(int(i % 3) - 1), float(int(i / 3 % 3) - 1), float(int(i / 9 % 3) - 1));
            asks.push_back({k, pen.from, glm::normalize(at + off * (0.004f * baseEdge_) - pen.from), i % 4 == 3, 0.0f, 0, ""});
        }
        layProof->skim += asks.size() - pens;
        for (LayRay ray : asks) {
            RayHit hit;
            const float got = meet(ray.from, ray.way, ray.front, hit) ? hit.t : -1.0f;
            ray.way = ray.way / glm::length(ray.way); // (as meet() does: a length of 1 to the last bit it isn't)
            float want = std::numeric_limits<float>::max();
            const glm::vec3 inv = 1.0f / glm::vec3(std::abs(ray.way.x) > 1e-20f ? ray.way.x : 1e-20f, std::abs(ray.way.y) > 1e-20f ? ray.way.y : 1e-20f, std::abs(ray.way.z) > 1e-20f ? ray.way.z : 1e-20f);
            const auto beside = [&](size_t c) {
                const glm::vec3 t0 = (around[c].first - ray.from) * inv, t1 = (around[c].second - ray.from) * inv, tn = glm::min(t0, t1), tf = glm::max(t0, t1);
                return std::max({tn.x, tn.y, tn.z, 0.0f}) > std::min({tf.x, tf.y, tf.z});
            };
            for (size_t c = 0; c < C; ++c)
                if (!m.triangleHidden(cand_[c]) && !beside(c))
                    eachFace(c, [&](const glm::vec3& a, const glm::vec3& b, const glm::vec3& d) {
                        RayTriangleHit at;
                        if (rayTriangle(ray.from, ray.way, a, b, d, at) && at.t > 0.0f && at.t < want && !(ray.front && looksAway(a, b, d, ray.way))) want = at.t;
                    });
            if (want == std::numeric_limits<float>::max()) want = -1.0f;
            ++layProof->rays, layProof->met += want >= 0.0f;
            if (want != got) ++layProof->differ, layProof->worst = std::max(layProof->worst, want < 0.0f || got < 0.0f ? 1e9f : std::abs(want - got) / baseEdge_);
        }
        asks.clear();
    };
    // A dab that goes past what was looked for (cut into detail, a flat slant, an outline): the triangles round it are added. No dab before has reached one of them
    // (each lay wholly within what was looked for by then), so they stand as the stroke found them, and all that was asked and laid so far stays right.
    const auto grow = [&](const glm::vec3& at, float wide) {
        ++layLooks;
        balls.push_back(glm::vec4(at, wide));
        std::vector<uint32_t> more;
        microQueryTriangles(m, bvh, at, wide, more);
        std::erase_if(more, [&](uint32_t t) { return dabStamp_[t] == dabEpoch_ || m.triangleHidden(t) || !triangleNear(m, mm, t, at, wide); });
        std::sort(more.begin(), more.end());
        more.erase(std::unique(more.begin(), more.end()), more.end());
        if (more.empty()) return;
        for (uint32_t t : more) dabStamp_[t] = dabEpoch_;
        if (mm.focus) mm.focus->ensureFull(mm, more, false);
        const std::vector<uint8_t> hidden = hiding(more);
        const size_t was = C, now = C + more.size();
        std::vector<uint32_t> cand(now);
        std::vector<uint32_t> from(now); // the place each had; from `was` on: of `more`
        for (size_t c = 0, a = 0, b = 0; c < now; ++c) {
            const bool old = b == more.size() || (a < was && cand_[a] < more[b]);
            cand[c] = old ? cand_[a] : more[b], from[c] = uint32_t(old ? a++ : was + b++);
        }
        const auto carried = [&](auto& list, size_t each, auto none) {
            std::remove_reference_t<decltype(list)> out(now * each, none);
            for (size_t c = 0; c < now; ++c)
                if (from[c] < was) std::move(list.begin() + std::ptrdiff_t(from[c] * each), list.begin() + std::ptrdiff_t((from[c] + 1) * each), out.begin() + std::ptrdiff_t(c * each));
            list.swap(out);
        };
        carried(boxes, 1, Box{}), carried(sample, per, Sampled{}), carried(by, 1, std::vector<uint32_t>{}), carried(between, 1, -1.0f), carried(bent, 1, 0.0f), carried(keptAt, perTriangle, ~0u), carried(behind, 1, uint8_t(0));
        if (layProof) carried(flat, S, glm::vec3(0.0f)), carried(up, S, glm::vec3(0.0f)), carried(all, S, glm::vec3(0.0f)), carried(stands, S, 0.0f), carried(frees, S, 1.0f);
        cand_.swap(cand), C = now;
        std::vector<float> base;
        for (size_t c = 0; c < C; ++c) {
            if (from[c] < was) continue;
            behind[c] = hidden[from[c] - was], asFound(c, base);
            if (layProof) proofOf(c);
        }
    };
    layPlaced.assign(dabs.begin(), dabs.end());
    layAskMs = 0.0;
    std::vector<uint32_t> tris, named; // a dab's triangles, by their places in cand_: those that stand in its ball when its turn comes
    for (size_t k = 0; k < D; ++k) {
        LayKernel& d = kernels[k];
        tris.clear();
        LayDab& put = layPlaced[k];
        known = -1.0f, asked = k;
        bool fresh = true;
        auto turn = std::chrono::steady_clock::now();
        if (place) {
            const LayCast first = [&](const glm::vec3& origin, const glm::vec3& dir, bool frontOnly, RayHit& hit) {
                if (std::exchange(fresh, false) && dabs[k].radius > 0.0f && glm::length(dir) > 1e-9f) {
                    const glm::vec3 way = glm::normalize(dir);
                    const float t = glm::dot(dabs[k].center - origin, way);
                    if (glm::distance(dabs[k].center, origin + way * t) < 1e-3f * baseEdge_) known = t + 1e-3f * baseEdge_; // (else it was found beside the pen)
                }
                return cast(origin, dir, frontOnly, hit);
            };
            if (!place(k, first, put)) put.radius = 0.0f;
            d = LayKernel(type, put);
        } else if (RayHit hit; k > 0 && d.r > 0.0f && glm::length(put.viewDir) > 1e-9f) {
            float back = 0.0f;
            for (const glm::vec4& b : balls) back = std::max(back, b.w);
            if (meet(put.center - glm::normalize(put.viewDir) * back, put.viewDir, false, hit)) d.center = put.center = hit.position;
        }
        layAskMs += lapMs(turn);
        if (layProof) prove(k);
        if (!(d.r > 0.0f) || !std::isfinite(d.r) || !std::isfinite(glm::dot(d.center, d.center))) {
            put.radius = 0.0f;
            continue;
        }
        if (k == layLeaveAt) return Laid::Left;
        if (place || k > 0) {
            if (std::none_of(balls.begin(), balls.end(), [&](const glm::vec4& b) { return glm::distance(glm::vec3(b), d.center) + d.r <= b.w * 1.001f; })) {
                // (more than a radius to each side of where all of them were to lie: the caller lays them one by one)
                if (std::none_of(dabs.begin(), dabs.end(), [&](const LayDab& o) { return o.radius > 0.0f && glm::distance(o.center, d.center) + d.r <= 3.0f * o.radius * 1.001f; })) return Laid::Left;
                grow(d.center, 1.5f * d.r);
            }
        }
        bool sort = false;
        for (size_t c = 0; c < C; ++c)
            if (boxes[c].meets(d.center, d.r)) tris.push_back(uint32_t(c)), sort = sort || behind[c];
        if (sort && tris.size() > 1) {
            named.clear();
            for (uint32_t c : tris) named.push_back(cand_[c]);
            if (dropCoveredTriangles(m, bvh, dabs[k].viewDir, d.r, named) > 0) {
                tris.clear();
                for (uint32_t t : named) tris.push_back(uint32_t(std::lower_bound(cand_.begin(), cand_.end(), t) - cand_.begin()));
            }
        }
        if (tris.empty()) continue;
        constexpr size_t kBlock = 32;
        const auto over = [&](auto&& each) {
            sums.assign((tris.size() + kBlock - 1) / kBlock, Sum{});
            poolFor(tris.size(), [&](size_t b, size_t e) {
                Sum s;
                for (size_t i = b; i < e; ++i)
                    for (Sampled *q = &sample[size_t(tris[i]) * per], *end = q + per; q < end; ++q) each(*q, s);
                sums[b / kBlock] = s;
            }, kBlock, 2);
            Sum all;
            for (const Sum& s : sums) all.add(s);
            return all;
        };
        const Sum area = over([&](const Sampled& q, Sum& s) {
            const glm::vec3 p = q.at + q.normal * q.now, o = p - d.center;
            const float far = glm::dot(o, o);
            if (far >= d.r2) return;
            const float w = brushFalloff(std::sqrt(far), d.r, d.focal);
            s.nrm += glm::dvec3(q.normal * w), s.ctr += glm::dvec3(p * w), s.w += w;
        });
        glm::vec3 normal = -dabs[k].viewDir, middle = d.center;
        if (area.w > 0.0) {
            middle = glm::vec3(area.ctr / area.w);
            const double len = glm::length(area.nrm);
            if (len > 1e-12) normal = glm::vec3(area.nrm / len);
        }
        d.settle(normal, middle);
        std::vector<float> moved(tris.size(), 0.0f);
        poolFor(tris.size(), [&](size_t b, size_t e) {
            for (size_t i = b; i < e; ++i) {
                glm::vec3 lo(1e30f), hi(-1e30f);
                for (Sampled *q = &sample[size_t(tris[i]) * per], *end = q + per; q < end; ++q) {
                    const float by = d.add(q->at + q->normal * q->now, q->normal, q->free);
                    q->now += by, moved[i] = std::max(moved[i], std::abs(by));
                    const glm::vec3 p = q->at + q->normal * q->now;
                    lo = glm::min(lo, p), hi = glm::max(hi, p);
                }
                boxes[tris[i]].lo = lo, boxes[tris[i]].hi = hi;
            }
        }, kBlock, 2);
        const float cell = baseEdge_ / float(cs) / d.r, bend = *std::max_element(moved.begin(), moved.end()) * cell * cell;
        for (uint32_t c : tris) by[c].push_back(uint32_t(k)), bent[c] += bend;
        if (layProof)
            for (uint32_t c : tris)
                for (size_t x = c * size_t(S), end = x + S; x < end; ++x)
                    if (frees[x] > 0.0f) stands[x] += d.add(flat[x] + up[x] * stands[x], up[x], frees[x]), all[x] = flat[x] + up[x] * stands[x];
    }
    float need = 0.0f;
    for (const Sampled& q : sample) need = std::max(need, std::abs(q.now));
    std::vector<Sampled>().swap(sample);
    layPlaneMs = lapMs(clock);
    std::vector<uint32_t> first, which; // each triangle's dabs, in order; from here on only triangles that have one
    {
        std::vector<uint32_t> kept;
        first.push_back(0);
        for (size_t c = 0; c < C; ++c)
            if (!by[c].empty()) kept.push_back(cand_[c]), which.insert(which.end(), by[c].begin(), by[c].end()), first.push_back(uint32_t(which.size()));
        cand_.swap(kept);
    }
    const size_t L = cand_.size();
    if (L == 0) return Laid::Done;
    touch(mm, cand_);
    laySaveMs = lapMs(clock);

    // 3. Every grid point through its dabs. The range is made wide enough first (it costs precision, so no more than the sample asks for); a point
    // between the sample's that still passes it says how far, and all of them are written again from the stroke's start.
    // A brush much wider than the points lie apart is worked out on every second, fourth.. one, its change spread over those between, as dab() does.
    uint32_t stride = 1;
    {
        float smallest = 1e30f;
        for (const LayKernel& d : kernels)
            if (d.r > 0.0f && std::isfinite(d.r)) smallest = std::min(smallest, d.r);
        const float fine = baseEdge_ / float(n);
        if (adaptive && fine > 0.0f && smallest < 1e30f)
            while (stride < n && fine * float(stride * 2) <= smallest / float(kBrushSamples)) stride *= 2;
    }
    lastStride = stride;
    changed_.assign(L, 0);
    std::vector<float> past((L + 7) / 8, 0.0f);
    std::vector<uint64_t> visited((L + 7) / 8, 0);
    for (int tries = 0; tries < 4; ++tries) {
        widen(mm, need * (tries ? 1.1f : 1.02f));
        std::fill(past.begin(), past.end(), 0.0f);
        const float step = mm.step, invStep = 1.0f / step;
        poolFor(L, [&](size_t b, size_t e) {
            thread_local std::vector<float> base, coarse;
            MicroTriangle T;
            float most = 0.0f;
            uint64_t count = 0;
            for (size_t c = b; c < e; ++c) {
                const uint32_t t = cand_[c];
                T.set(m, t, n);
                int16_t* g = mm.disp.data() + size_t(t) * S;
                const int16_t* old = oldDisp_.data() + size_t(tileOf_[t] - 1) * S;
                const float* free = freedom(t, base);
                int range = 0;
                bool any = false;
                if (stride > 1) {
                    std::copy(old, old + S, g);
                    const uint32_t cm = n / stride;
                    coarse.assign(size_t(cm + 1) * (cm + 2) / 2, 0.0f);
                    for (uint32_t j = 0, at = 0; j <= cm; ++j)
                        for (uint32_t i = 0; i + j <= cm; ++i, ++at) {
                            const uint32_t idx = MicroMesh::index(i * stride, j * stride, n);
                            const float let = free ? free[idx] : 1.0f;
                            glm::vec3 p, nn;
                            T.eval(i * stride, j * stride, p, nn);
                            float h = float(old[idx]) * step;
                            for (uint32_t w = first[c]; w < first[c + 1]; ++w) { // (what a mask lets go is each point's own, below)
                                const float by = kernels[which[w]].add(p + nn * h, nn, 1.0f);
                                coarse[at] += by, h += by * let;
                            }
                        }
                    interpolateCoarse(coarse.data(), n, stride, [&](uint32_t idx, float by) {
                        if (free) by *= free[idx];
                        if (by == 0.0f) return;
                        const float units = float(old[idx]) + by * invStep;
                        if (std::abs(units) > 32767.0f) most = std::max(most, std::abs(units) * step);
                        g[idx] = quantizeUnits(units), any = true;
                    });
                    for (uint32_t k = 0; k < S; ++k) range = std::max(range, std::abs(int(g[k])));
                    count += coarse.size();
                } else {
                    for (uint32_t j = 0, idx = 0; j <= n; ++j)
                        for (uint32_t i = 0; i + j <= n; ++i, ++idx) {
                            g[idx] = old[idx];
                            if (!free || free[idx] > 0.0f) {
                                glm::vec3 at, nn;
                                T.eval(i, j, at, nn);
                                const float from = float(old[idx]) * step;
                                float h = from;
                                for (uint32_t w = first[c]; w < first[c + 1]; ++w) h += kernels[which[w]].add(at + nn * h, nn, free ? free[idx] : 1.0f);
                                if (h != from) {
                                    if (std::abs(h * invStep) > 32767.0f) most = std::max(most, std::abs(h));
                                    g[idx] = quantizeUnits(h * invStep), any = true;
                                }
                            }
                            range = std::max(range, std::abs(int(g[idx])));
                        }
                }
                if (stride == 1) count += S;
                changed_[c] = any;
                if (any) mm.triRange[t] = uint16_t(std::max(range, int(mm.triRange[t])));
            }
            past[b / 8] = most, visited[b / 8] = count;
        }, 8, 2);
        const float most = *std::max_element(past.begin(), past.end());
        if (most == 0.0f) break;
        need = most;
    }
    for (uint64_t c : visited) points += c;
    layPointsMs = lapMs(clock);

    // 4. The shared points.
    stitch(m, mm, cand_, changed_.data());
    layStitchMs = lapMs(clock);
    return Laid::Done;
}

bool MicroStroke::lay(Mesh& m, const BVH& bvh, BrushType type, std::span<const LayDab> dabs, const LayPlace& place) {
    if (!active_ || !m.micro || !layTakes(type) || m.micro->tiles || !tiles_.empty()) return false;
    layLooks = 1;
    return layWithin(m, bvh, type, dabs, place) == Laid::Done; // (else the dabs one by one)
}

bool MicroStroke::dabTiles(Mesh& m, BrushType type, const glm::vec3& center, float r, float s, bool invert, float focal,
                           const glm::vec3& areaNormal, const glm::vec3& areaCenter, const glm::vec3& right, const glm::vec3& up,
                           const BrushAlpha* alpha, const std::function<float(const glm::vec3&)>& texture, int depth,
                           const std::function<float(uint32_t, const float*, const glm::vec3&, float)>& facing) {
    switch (type) { // the brushes that read nothing but the point under them (Smooth, Layer and the pinches: the root)
    case BrushType::Standard:
    case BrushType::Inflate:
    case BrushType::Flatten:
    case BrushType::Clay:
    case BrushType::ClayBlock:
    case BrushType::Trim: break;
    default: return false;
    }
    MicroMesh& mm = *m.micro;
    MicroTiles& tiles = *mm.tiles;
    const float sign = invert ? -1.0f : 1.0f, r2 = r * r, invStep = 1.0f / mm.step;
    const bool useAlpha = alpha && !alpha->empty();
    const float reach = useAlpha ? kAlphaReach : type == BrushType::ClayBlock ? 1.3f : 1.0f;
    // 1. The tiles at `depth` the brush reaches: down each candidate's quadtree, dropping sub-triangles whose sphere
    // (grown by how far the surface can leave the base) misses the brush.
    struct Target {
        uint32_t tri, path;
        TileFrame f;
    };
    std::vector<Target> targets;
    struct Node {
        TileFrame f;
        uint32_t path;
        int d;
    };
    std::vector<Node> stack;
    for (uint32_t t : cand_) {
        const glm::uvec3 tr = m.triangles[t];
        const glm::vec3 P0 = m.positions[tr.x], P1 = m.positions[tr.y], P2 = m.positions[tr.z];
        const float grow = mm.bulgeMax + float(mm.triRange[t]) * mm.step + r * reach;
        auto at = [&](const glm::vec3& w) { return P0 * w.x + P1 * w.y + P2 * w.z; };
        stack.assign(1, Node{TileFrame{}, 0u, -1});
        while (!stack.empty()) {
            const Node nd = stack.back();
            stack.pop_back();
            const glm::vec3 c0 = at(nd.f.at(0, 0)), c1 = at(nd.f.at(1, 0)), c2 = at(nd.f.at(0, 1)), ctr = (c0 + c1 + c2) / 3.0f;
            const float rad = std::sqrt(std::max({glm::dot(c0 - ctr, c0 - ctr), glm::dot(c1 - ctr, c1 - ctr), glm::dot(c2 - ctr, c2 - ctr)})) + grow;
            if (glm::dot(ctr - center, ctr - center) > rad * rad) continue;
            if (nd.d == depth) {
                targets.push_back({t, nd.path, nd.f});
                continue;
            }
            for (int q = 0; q < 4; ++q) stack.push_back({nd.f.child(q), nd.path << 2 | uint32_t(q), nd.d + 1});
        }
    }
    if (targets.empty()) return true;
    // 2. The tiles: made (born in this stroke: undo frees them) or copied once for the undo step.
    std::vector<uint32_t> slots(targets.size());
    std::vector<uint8_t> bornNow(targets.size(), 0);
    for (size_t k = 0; k < targets.size(); ++k) {
        const uint64_t key = MicroTiles::key(targets[k].tri, depth, targets[k].path);
        bool born = false;
        MicroTiles::Tile* t = tiles.obtain(key, born);
        slots[k] = tiles.slot(t);
        if (born) bornNow[k] = 1;
        else if (!bornSet_.count(key) && !oldTiles_.count(key)) oldTiles_.emplace(key, std::vector<int16_t>(t->delta.begin(), t->delta.end()));
        tiles.residentAbove(targets[k].tri, depth, targets[k].path); // (the kernel reads the deltas above: resident, not unpacked per point)
    }
    // 3. The kernel over the tiles in parallel (each writes its own; the deltas above it are read only). The surface
    // under a tile point is the root plus the deltas down to this tile's own, so a brush sees what it sculpts.
    std::vector<uint8_t> wrote(targets.size(), 0);
    std::vector<int> triMax(targets.size(), 0);
    std::atomic<uint64_t> count{0};
    poolFor(targets.size(), [&](size_t b, size_t e) {
        MicroTriangle T;
        uint64_t visited = 0;
        for (size_t k = b; k < e; ++k) {
            const Target& tg = targets[k];
            T.set(m, tg.tri, mm.n);
            MicroTiles::Tile& tile = tiles.at(slots[k]);
            int range = 0;
            bool any = false;
            uint32_t p = 0;
            for (uint32_t j = 0; j <= MicroTiles::kN; ++j)
                for (uint32_t i = 0; i + j <= MicroTiles::kN; ++i, ++p) {
                    const glm::vec3 w = tg.f.at(float(i) / float(MicroTiles::kN), float(j) / float(MicroTiles::kN));
                    glm::vec3 sp, nn;
                    T.evalWeights(&w.x, sp, nn);
                    const float hUnits = tiles.heightAt(mm, tg.tri, w, depth - 1) + float(tile.delta[p]);
                    const glm::vec3 pt = sp + nn * (hUnits * mm.step);
                    const glm::vec3 o = pt - center;
                    const float dist2 = glm::dot(o, o);
                    if (dist2 >= r2 * reach * reach) continue;
                    ++visited;
                    float f = useAlpha ? alpha->stamp(glm::dot(o, right) / r, glm::dot(o, up) / r, focal) : brushFalloff(std::sqrt(dist2), r, focal);
                    if (type == BrushType::ClayBlock && !useAlpha) { // (as the root kernel)
                        const float cheb = std::max(std::abs(glm::dot(o, right)), std::abs(glm::dot(o, up))) / r;
                        const float corner = std::clamp((1.3f - std::sqrt(dist2) / r) / 0.3f, 0.0f, 1.0f);
                        const float edge = std::clamp((1.0f - cheb) / 0.35f, 0.0f, 1.0f);
                        f = edge * edge * (3.0f - 2.0f * edge) * corner;
                    }
                    if (texture) f *= texture(pt);
                    if (facing && f > 0.0f) f *= facing(tg.tri, &w.x, nn, std::sqrt(dist2));
                    if (f <= 0.0f) continue;
                    const float facingRaw = glm::dot(nn, areaNormal);
                    const float facing = std::max(facingRaw, 0.3f);
                    const bool reachesPlane = facingRaw > 0.1f;
                    const float planeCap = r * 0.25f * f;
                    float delta = 0.0f;
                    switch (type) {
                    case BrushType::Standard: delta = sign * s * r * 0.06f * f * glm::dot(areaNormal, nn); break;
                    case BrushType::Inflate: delta = sign * s * r * 0.05f * f; break;
                    case BrushType::Flatten: {
                        if (!reachesPlane) break;
                        const float h = glm::dot(pt - areaCenter, areaNormal);
                        delta = std::clamp(-h * s * f * (invert ? -0.5f : 1.0f) / facing, -planeCap, planeCap);
                        break;
                    }
                    case BrushType::Clay: {
                        if (!reachesPlane) break;
                        float k2;
                        const glm::vec3 pp = PlaneKernel::clayPlaneAt(areaCenter, areaNormal, center, sign, r * 0.05f * s, k2);
                        const float h = glm::dot(pt - pp, areaNormal);
                        if (sign * h < 0.0f) delta = std::clamp(-h * f * clayPull(s) * k2 / facing, -planeCap, planeCap);
                        break;
                    }
                    case BrushType::ClayBlock: {
                        if (!reachesPlane) break;
                        const glm::vec3 pp = areaCenter + areaNormal * (sign * r * 0.08f * s);
                        const float h = glm::dot(pt - pp, areaNormal);
                        if (sign * h < 0.0f) delta = std::clamp(-h * f * clayPull(s) / facing, -planeCap, planeCap);
                        break;
                    }
                    case BrushType::Trim: {
                        if (!reachesPlane) break;
                        const glm::vec3 pp = areaCenter - areaNormal * (sign * r * 0.02f * s);
                        const float h = glm::dot(pt - pp, areaNormal);
                        if (sign * h > 0.0f) delta = std::clamp(-h * std::min(1.0f, std::sqrt(f) * trimGain(s)) / facing, -planeCap, planeCap);
                        break;
                    }
                    default: break;
                    }
                    if (delta == 0.0f) continue;
                    tile.delta[p] = quantizeUnits(float(tile.delta[p]) + delta * invStep);
                    range = std::max(range, int(std::abs(hUnits + delta * invStep)) + 1);
                    any = true;
                }
            if (any) wrote[k] = 1, triMax[k] = range;
        }
        count += visited;
    }, 4, 2);
    points += count;
    // 4. Ranges (the BVH's reach), what the renderer re-reads; tiles born for nothing go again.
    size_t written = 0;
    for (size_t k = 0; k < targets.size(); ++k) {
        const uint64_t key = MicroTiles::key(targets[k].tri, depth, targets[k].path);
        if (!wrote[k]) {
            if (bornNow[k]) tiles.release(key);
            continue;
        }
        ++written;
        if (bornNow[k]) bornKeys_.push_back(key), bornSet_.insert(key);
        mm.triRange[targets[k].tri] = uint16_t(std::min(std::max<int>(mm.triRange[targets[k].tri], triMax[k]), 32767));
        mm.rangeMax = std::max(mm.rangeMax, mm.triRange[targets[k].tri]);
        mm.markDirty(targets[k].tri);
    }
    lastTiles = written;
    ++mm.revision;
    return true;
}

bool MicroStroke::widenAhead(MicroMesh& mm) {
    if (!active_ || lastAdd_ <= 0.0f) return false;
    const float need = float(mm.rangeMax) * mm.step + 2.0f * lastAdd_;
    if (!(need > mm.rangeWorld())) return false;
    widen(mm, need);
    return true;
}

void MicroStroke::widen(MicroMesh& mm, float need) {
    const int div = mm.widen(need);
    if (div == 1) return;
    // (the undo copies of the tiles touched so far: a long stroke's are a few hundred MB, #184)
    poolFor(oldDisp_.size(), [&](size_t b, size_t e) {
        for (size_t i = b; i < e; ++i) oldDisp_[i] = int16_t(int(oldDisp_[i]) / div);
    }, 1 << 16);
    for (auto& [key, old] : oldTiles_)
        for (int16_t& v : old) v = int16_t(int(v) / div);
    strokeStep_ = mm.step;
}

void MicroStroke::beginGrab(Mesh& m, const BVH& bvh, const glm::vec3& center, float radius, float focal, const glm::mat3& mirror,
                            const glm::vec3& view, bool frontOnly) {
    if (!active_ || !m.micro) return;
    MicroMesh& mm = *m.micro;
    mm.grabbing = true;
    const uint32_t n = mm.n;
    widen(mm, float(mm.rangeMax) * mm.step + radius); // room to move a radius either way
    // Scale-adaptive like dab(): the weights on grid points `stride` apart, interpolated in between when moving.
    uint32_t stride = 1;
    const float microEdge = baseEdge_ / float(n);
    if (adaptive && microEdge > 0.0f)
        while (stride < n && microEdge * float(stride * 2) <= radius / float(kBrushSamples)) stride *= 2;
    lastStride = stride;
    const uint32_t cm = n / stride, cs = (cm + 1) * (cm + 2) / 2;
    std::vector<uint32_t> cand;
    microQueryTriangles(m, bvh, center, radius, cand);
    std::erase_if(cand, [&](uint32_t t) { return m.triangleHidden(t) || !triangleNear(m, mm, t, center, radius); });
    touch(mm, cand);
    GrabMirror gm;
    gm.mirror = mirror;
    gm.stride = stride;
    gm.firstTri = uint32_t(grabTris_.size());
    const size_t base = grabWeight_.size();
    grabTris_.insert(grabTris_.end(), cand.begin(), cand.end());
    grabWeight_.resize(base + cand.size() * cs, 0.0f);
    grabNormal_.resize(base + cand.size() * cs, glm::vec3(0.0f));
    std::vector<uint8_t> used(cand.size(), 0);
    // Front faces only: the base corners' weights (facing, and distance from what faces away), mixed to each grid point.
    std::unordered_map<uint32_t, float> front;
    if (frontOnly) {
        std::vector<uint32_t> region;
        for (uint32_t t : cand)
            for (int c = 0; c < 3; ++c) region.push_back(m.triangles[t][c]);
        std::sort(region.begin(), region.end());
        region.erase(std::unique(region.begin(), region.end()), region.end());
        front = grabFrontField(m, region, view, kGrabFrontReach * radius);
    }
    poolFor(cand.size(), [&](size_t b, size_t e) {
        MicroTriangle T;
        for (size_t k = b; k < e; ++k) {
            const uint32_t t = cand[k];
            T.set(m, t, n);
            float corner[3] = {1.0f, 1.0f, 1.0f}; // (Front faces only: the base corners' weights)
            if (frontOnly)
                for (int c = 0; c < 3; ++c) {
                    const auto it = front.find(m.triangles[t][c]);
                    if (it != front.end()) corner[c] = it->second;
                }
            const int16_t* g = mm.disp.data() + size_t(t) * mm.samples;
            float* w = grabWeight_.data() + base + k * cs;
            glm::vec3* nrm = grabNormal_.data() + base + k * cs;
            uint32_t c = 0;
            for (uint32_t cj = 0; cj <= cm; ++cj)
                for (uint32_t ci = 0; ci + cj <= cm; ++ci, ++c) {
                    const uint32_t i = ci * stride, j = cj * stride;
                    glm::vec3 sp, nn;
                    T.eval(i, j, sp, nn);
                    const glm::vec3 p = sp + nn * (float(g[MicroMesh::index(i, j, n)]) * mm.step);
                    const float d = glm::distance(p, center);
                    if (d >= radius) continue;
                    float k = 1.0f;
                    if (frontOnly) { // (facing away: stays; near it, and near what faces away on the base, it eases in)
                        const float wi = float(n - i - j) / float(n), wj = float(i) / float(n), wk = float(j) / float(n);
                        k = std::min(grabFrontWeight(-glm::dot(nn, view) / std::max(glm::length(view), 1e-12f)),
                                     corner[0] * wi + corner[1] * wj + corner[2] * wk);
                        if (k <= 0.0f) continue;
                    }
                    w[c] = brushFalloff(d, radius, focal) * k;
                    nrm[c] = nn;
                    used[k] = 1;
                }
        }
    }, 16);
    gm.tris = uint32_t(cand.size());
    grabMirrors_.push_back(gm);
    for (uint8_t u : used) points += u ? (size_t(cm + 1) * (cm + 2) / 2) : 0;
}

void MicroStroke::grab(Mesh& m, const glm::vec3& delta) {
    if (!active_ || !m.micro || grabMirrors_.empty()) return;
    noteMicroDab();
    auto clock = std::chrono::steady_clock::now();
    MicroMesh& mm = *m.micro;
    const uint32_t n = mm.n, S = mm.samples;
    const float invStep = 1.0f / mm.step;
    // Each event writes the rounded change of the whole drag so far less the rounded change before it (from the
    // values the stroke found): rounding each event's own change lost every change under half a unit (the falloff's
    // tail, a soft mask edge, never moved) and gave a whole one to those just above, a terrace per event.
    const glm::vec3 before = grabTotal_, total = grabTotal_ + delta;
    grabTotal_ = total;
    // One mirror after another (a point may be in two), each in parallel over its triangles.
    size_t weightBase = 0;
    for (const GrabMirror& gm : grabMirrors_) {
        const uint32_t cm = n / gm.stride, cs = (cm + 1) * (cm + 2) / 2;
        const glm::vec3 d0 = gm.mirror * before, d1 = gm.mirror * total;
        poolFor(gm.tris, [&](size_t b, size_t e) {
            thread_local std::vector<glm::vec2> coarse; // (the change before this event, and after it)
            thread_local std::vector<float> baseFree;
            coarse.resize(cs);
            for (size_t k = b; k < e; ++k) {
                const uint32_t t = grabTris_[gm.firstTri + k];
                const float* w = grabWeight_.data() + weightBase + k * cs;
                const glm::vec3* nrm = grabNormal_.data() + weightBase + k * cs;
                bool any = false;
                for (uint32_t c = 0; c < cs; ++c) {
                    coarse[c] = w[c] > 0.0f ? glm::vec2(glm::dot(d0, nrm[c]), glm::dot(d1, nrm[c])) * w[c] : glm::vec2(0.0f);
                    any = any || coarse[c].x != coarse[c].y;
                }
                if (!any) continue;
                int16_t* g = mm.disp.data() + size_t(t) * S;
                const int16_t* start = oldDisp_.data() + size_t(tileOf_[t] - 1) * S; // (touched by beginGrab)
                const uint8_t* mk = mm.hasMask() ? mm.mask.data() + size_t(t) * S : nullptr;
                const float* bf = baseFreedom(m, t, n, baseFree) ? baseFree.data() : nullptr;
                int triMax = mm.triRange[t];
                forInterpolated(coarse.data(), n, gm.stride, [&](uint32_t idx, uint32_t, uint32_t, glm::vec2 dd) {
                    if (dd.x == dd.y) return;
                    if (mk) dd *= 1.0f - float(mk[idx]) * (1.0f / 255.0f);
                    if (bf) dd *= bf[idx];
                    const float s0 = float(start[idx]);
                    const int change = int(quantizeUnits(s0 + dd.y * invStep)) - int(quantizeUnits(s0 + dd.x * invStep));
                    if (change == 0) return;
                    const int16_t q = int16_t(std::clamp(int(g[idx]) + change, -32767, 32767));
                    g[idx] = q;
                    triMax = std::max(triMax, q >= 0 ? int(q) : -int(q));
                });
                mm.triRange[t] = uint16_t(std::min(triMax, 32767));
            }
        }, 8);
        weightBase += size_t(gm.tris) * cs;
    }
    kernelMs += lapMs(clock);
    cand_.clear();
    if (++dabEpoch_ == 0) dabEpoch_ = 1;
    for (uint32_t t : grabTris_)
        if (dabStamp_[t] != dabEpoch_) {
            dabStamp_[t] = dabEpoch_;
            cand_.push_back(t);
        }
    stitch(m, mm, cand_);
    stitchMs += lapMs(clock);
}

void MicroStroke::restore(Mesh& m) {
    if (!active_ || !m.micro || (tiles_.empty() && bornKeys_.empty() && oldTiles_.empty())) return;
    grabTotal_ = glm::vec3(0.0f); // (back where the drag began)
    MicroMesh& mm = *m.micro;
    const size_t S = mm.samples;
    if (mm.tiles) { // Adaptive Detail tiles: those born go, those changed get their old deltas
        for (uint64_t key : bornKeys_) mm.tiles->release(key), mm.markDirty(MicroTiles::keyTri(key));
        bornKeys_.clear();
        bornSet_.clear();
        for (auto& [key, old] : oldTiles_)
            if (MicroTiles::Tile* t = mm.tiles->resident(key)) std::copy(old.begin(), old.end(), t->delta.begin()), mm.markDirty(MicroTiles::keyTri(key));
    }
    poolFor(tiles_.size(), [&](size_t b, size_t e) {
        for (size_t i = b; i < e; ++i) {
            const size_t t = tiles_[i];
            std::copy_n(oldDisp_.data() + i * S, S, mm.disp.data() + t * S);
            if (mm.hasMask() && oldMask_.size() == tiles_.size() * S) std::copy_n(oldMask_.data() + i * S, S, mm.mask.data() + t * S);
        }
    }, 64);
    for (uint32_t t : tiles_) mm.markDirty(t);
    ++mm.revision;
}

// The stroke's Adaptive Detail tiles into the step: each tile's change (from zero for one born in the stroke) as a
// journal, as the root tiles' (a tile changed and changed back is left out).
void MicroStroke::endTiles(MicroUndo& u, const MicroTiles& tiles) {
    constexpr uint32_t S = MicroTiles::kSamples, N = MicroTiles::kN;
    std::vector<int16_t> change;
    const std::array<int16_t, S> zeros{};
    MicroTiles::Tile scratch;
    auto add = [&](uint64_t key, const int16_t* old, bool born) {
        const MicroTiles::Tile* t = tiles.read(key, scratch);
        if (!t) return;
        if (!born && std::equal(t->delta.begin(), t->delta.end(), old)) return;
        const size_t base = change.size();
        change.resize(base + S);
        int16_t* out = change.data() + base;
        uint32_t p = 0;
        int16_t first = 0;
        for (uint32_t j = 0; j <= N; ++j)
            for (uint32_t i = 0; i + j <= N; ++i, ++p) {
                const int d = int(t->delta[p]) - int(old[p]);
                int pred = 0;
                if (i > 0) pred = int(t->delta[p - 1]) - int(old[p - 1]);
                else if (j > 0) {
                    const uint32_t q = MicroTiles::index(0, j - 1);
                    pred = int(t->delta[q]) - int(old[q]);
                }
                if (p == 0) first = int16_t(d);
                out[p] = p == 0 ? int16_t(0) : int16_t(std::clamp(d - pred, -32767, 32767));
            }
        u.tileKeys.push_back(key);
        u.tileBorn.push_back(born ? 1 : 0);
        u.tileFirsts.push_back(first);
    };
    for (uint64_t key : bornKeys_) add(key, zeros.data(), true);
    for (const auto& [key, old] : oldTiles_) add(key, old.data(), false);
    if (!u.tileKeys.empty()) microPackTiles(change.data(), u.tileKeys.size(), S, u.tilePacked);
    u.tilesApplied = true;
    bornKeys_.clear();
    bornSet_.clear();
    oldTiles_.clear();
}

namespace {

// A stroke's undo journal, off the frame (MicroStroke::end): tile k's change (now[k] less was[from[k]]), each point
// predicted from the one before it in its row (a row's first point: from the row below; the very first is kept
// apart), so a smooth change needs few bits; packed. A change wider than 16 bits keeps the whole old tiles instead.
void microPackJournal(MicroUndo::Pack& out, uint32_t n, size_t S, std::vector<int16_t>& was, std::vector<int16_t>& now,
                      const std::vector<uint32_t>& from) {
    const PoolInline alone; // (the frame's dabs keep the pool)
    const LowerThreadPriority behind; // (and the cores: the frames after the release come first)
    const size_t count = from.size();
    // Each tile's change goes back over its `now` tile (through one tile's scratch): no third buffer the stroke's size, so
    // the release peaks no higher than the step built in the frame did (artist-qa, 8 GB floor).
    std::vector<int16_t> firsts(count), change(S);
    bool fits = true;
    for (size_t k = 0; k < count && fits; ++k) {
        // (#184: run beside the next stroke's dabs, it slowed their slowest frames 12-23%; it waits for a pause, unless
        // an undo or a dropped step waits for it)
        if (k % 256 == 0)
            while (microDabRecently() && !out.hurry.load(std::memory_order_relaxed)) std::this_thread::sleep_for(std::chrono::milliseconds(2));
        int16_t* a = now.data() + k * S;
        const int16_t* b = was.data() + size_t(from[k]) * S;
        uint32_t p = 0;
        for (uint32_t j = 0; j <= n; ++j)
            for (uint32_t i = 0; i + j <= n; ++i, ++p) {
                const int d = int(a[p]) - int(b[p]);
                int pred = 0;
                if (i > 0) pred = int(a[p - 1]) - int(b[p - 1]);
                else if (j > 0) {
                    const uint32_t q = MicroMesh::index(0, j - 1, n);
                    pred = int(a[q]) - int(b[q]);
                }
                const int r = d - pred;
                if (r < -32767 || r > 32767) fits = false;
                if (p == 0) firsts[k] = int16_t(std::clamp(d, -32767, 32767)), fits = fits && d >= -32767 && d <= 32767;
                change[p] = p == 0 ? int16_t(0) : int16_t(r);
            }
        std::copy_n(change.data(), S, a);
    }
    if (fits) {
        std::vector<int16_t>().swap(was); // (before the packed bytes are allocated)
        microPackTiles(now.data(), count, uint32_t(S), out.packed);
        out.firsts = std::move(firsts);
        out.journal = true;
    } else {
        out.disp.resize(count * S);
        for (size_t k = 0; k < count; ++k) std::copy_n(was.data() + size_t(from[k]) * S, S, out.disp.data() + k * S);
    }
}

} // namespace

std::unique_ptr<MicroUndo> MicroStroke::end(Mesh& m) {
    active_ = false;
    if (m.micro) {
        m.micro->stroking = false;
        // (the stroke's last queued dabs moved the base before this: not a base moved by anything but a stroke, which
        // the renderer shades whole at once; core-800m: ~500k triangles of backlog in one 2-3 s frame, +1.9 GB)
        m.micro->strokeEnded = true;
        if (m.micro->grabbing) m.micro->grabbing = false, m.micro->shadeNow = true; // (a Move's last frame shows whole)
        if (const uint64_t cap = currentTierConfig().residentCacheCapMB) m.micro->disp.trim(size_t(cap) << 20);
    }
    grabMirrors_.clear();
    grabTris_.clear();
    grabWeight_.clear();
    grabNormal_.clear();
    const bool tileChanges = m.micro && m.micro->tiles && (!bornKeys_.empty() || !oldTiles_.empty());
    if ((tiles_.empty() && !tileChanges) || !m.micro) {
        tiles_.clear();
        bornKeys_.clear();
        bornSet_.clear();
        oldTiles_.clear();
        return nullptr;
    }
    auto u = std::make_unique<MicroUndo>();
    const MicroMesh& mm = *m.micro;
    const size_t S = mm.samples, count = tiles_.size();
    u->step = strokeStep_;
    u->samples = mm.samples;
    for (uint32_t t : tiles_) tileOf_[t] = 0;
    if (tileChanges) endTiles(*u, *mm.tiles);
    if (mm.tiles) mm.tiles->trim(); // (the stroke is over: the least recently used tiles park beyond the budget, this stroke's last)
    if (count) {
    // The journal: tiles in Morton order of their centres, each the stroke's change, packed.
    AABB box;
    for (uint32_t t : tiles_) {
        const glm::uvec3 tr = m.triangles[t];
        box.expand(m.positions[tr.x]);
    }
    const glm::vec3 lo = box.min, ext = glm::max(box.extent(), glm::vec3(1e-20f));
    auto spread = [](uint32_t x) {
        uint64_t v = x & 0x1FFFFF;
        v = (v | v << 32) & 0x1F00000000FFFFull;
        v = (v | v << 16) & 0x1F0000FF0000FFull;
        v = (v | v << 8) & 0x100F00F00F00F00Full;
        v = (v | v << 4) & 0x10C30C30C30C30C3ull;
        v = (v | v << 2) & 0x1249249249249249ull;
        return v;
    };
    std::vector<std::pair<uint64_t, uint32_t>> order(count);
    for (size_t i = 0; i < count; ++i) {
        const glm::uvec3 tr = m.triangles[tiles_[i]];
        const glm::vec3 c = ((m.positions[tr.x] + m.positions[tr.y] + m.positions[tr.z]) / 3.0f - lo) / ext;
        const glm::uvec3 q(glm::clamp(c, 0.0f, 1.0f) * 2097151.0f);
        order[i] = {spread(q.x) | spread(q.y) << 1 | spread(q.z) << 2, uint32_t(i)};
    }
    std::sort(order.begin(), order.end());
    u->tris.resize(count);
    u->keys.resize(count);
    for (size_t k = 0; k < count; ++k) u->tris[k] = tiles_[order[k].second], u->keys[k] = order[k].first;
    const bool masked = mm.hasMask() && oldMask_.size() == count * S;
    tilePre.clear(), tilePost.clear();
    if (hashTiles) { // (Forge Ink: before the next edit can change the tiles)
        tilePre.resize(count), tilePost.resize(count);
        poolFor(count, [&](size_t b, size_t e) {
            for (size_t k = b; k < e; ++k) {
                const size_t i = order[k].second;
                const uint32_t t = tiles_[i];
                tilePre[k] = microTileHash(m, t, oldDisp_.data() + i * S, masked ? oldMask_.data() + i * S : nullptr);
                tilePost[k] = microTileHash(m, t, mm.tileDisp(t), mm.tileMask(t));
            }
        }, 64);
    }
    if (masked) {
        u->mask.resize(count * S);
        for (size_t k = 0; k < count; ++k) std::copy_n(oldMask_.data() + size_t(order[k].second) * S, S, u->mask.data() + k * S);
    }
    // The tiles as the stroke left them (the next stroke, Focus Detail or a trim may change `disp` meanwhile), in the
    // step's order; the change is worked out and packed on a background thread, not in the release's frame (#184).
    std::vector<int16_t> now(count * S);
    poolFor(count, [&](size_t b, size_t e) {
        for (size_t k = b; k < e; ++k) std::copy_n(mm.disp.data() + size_t(tiles_[order[k].second]) * S, S, now.data() + k * S);
    }, 256);
    std::vector<uint32_t> from(count);
    for (size_t k = 0; k < count; ++k) from[k] = order[k].second;
    auto pack = std::make_shared<MicroUndo::Pack>();
    pack->rawBytes = count * S * sizeof(int16_t);
    pack->done = std::async(std::launch::async, [pack = pack.get(), was = std::move(oldDisp_), now = std::move(now),
                                                 from = std::move(from), n = mm.n, S]() mutable {
                     microPackJournal(*pack, n, S, was, now, from);
                     // The async state keeps this lambda (and its captures) until the step settles: free the raw tiles now.
                     std::vector<int16_t>().swap(was), std::vector<int16_t>().swap(now), decltype(from)().swap(from);
                 }).share();
    u->pending = std::move(pack);
    } // (count)
    u->maskAdded = maskAdded_;
    tiles_.clear();
    oldDisp_.clear();
    oldMask_.clear();
    return u;
}

} // namespace sf
