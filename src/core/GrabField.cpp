// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/GrabField.h"

#include "core/Mesh.h"
#include "core/Sculpt.h"
#include "core/ThreadPool.h"

#include <algorithm>
#include <cmath>

namespace sf {

namespace {
constexpr float kWeightMax = 1048575.0f;                 // 20 bits
constexpr float kSizeFrom = -10.0f, kSizeOctaves = 20.0f; // slope * radius from 2^-10 (flat enough to leave out) to 2^10
constexpr float kSizeMax = 16382.0f;                     // 14 bits, 0: none
} // namespace

void GrabField::clear() {
    if (verts.size() * 4 > code.size()) std::fill(code.begin(), code.end(), 0u);
    else
        for (uint32_t v : verts) code[v] = 0;
    words.clear();
    copies.clear();
    verts.clear();
}

void packGrabEntry(const GrabEntry& e, uint32_t out[2]) {
    const uint32_t w = uint32_t(std::clamp(e.weight, 0.0f, 1.0f) * kWeightMax + 0.5f);
    uint32_t size = 0, dir = 0;
    if (const float len = glm::length(e.slope); std::isfinite(len) && len > std::exp2(kSizeFrom)) {
        size = 1u + uint32_t(std::clamp((std::log2(len) - kSizeFrom) / kSizeOctaves, 0.0f, 1.0f) * kSizeMax + 0.5f);
        const glm::vec3 d = e.slope / (std::abs(e.slope.x) + std::abs(e.slope.y) + std::abs(e.slope.z));
        glm::vec2 o(d.x, d.y);
        if (d.z < 0.0f) o = glm::vec2((1.0f - std::abs(d.y)) * (d.x >= 0.0f ? 1.0f : -1.0f), (1.0f - std::abs(d.x)) * (d.y >= 0.0f ? 1.0f : -1.0f));
        dir = uint32_t(int(std::lround(o.x * 1023.0f)) + 1024) | uint32_t(int(std::lround(o.y * 1023.0f)) + 1024) << 11;
    }
    out[0] = w | (e.copy & 255u) << 20 | (size & 15u) << 28;
    out[1] = dir | (size >> 4) << 22;
}

GrabEntry unpackGrabEntry(uint32_t a, uint32_t b) {
    GrabEntry e;
    e.weight = float(a & 0xFFFFFu) / kWeightMax;
    e.copy = (a >> 20) & 255u;
    if (const uint32_t size = a >> 28 | (b >> 22) << 4; size != 0) {
        glm::vec2 o(float(int(b & 2047u) - 1024) / 1023.0f, float(int((b >> 11) & 2047u) - 1024) / 1023.0f);
        glm::vec3 n(o.x, o.y, 1.0f - std::abs(o.x) - std::abs(o.y));
        const float t = std::max(-n.z, 0.0f);
        n.x += n.x >= 0.0f ? -t : t;
        n.y += n.y >= 0.0f ? -t : t;
        e.slope = glm::normalize(n) * std::exp2(kSizeFrom + float(size - 1u) * (kSizeOctaves / kSizeMax));
    }
    return e;
}

glm::vec3 grabFieldPosition(const GrabField& f, uint32_t v, const glm::vec3& x, const glm::vec3& delta) {
    glm::vec3 at = x;
    const uint32_t code = v < f.code.size() ? f.code[v] : 0u, first = code >> GrabField::kCountBits;
    for (uint32_t i = 0; i < (code & GrabField::kMaxEntries); ++i) {
        const GrabEntry e = unpackGrabEntry(f.words[(first + i) * 2], f.words[(first + i) * 2 + 1]);
        at += (f.copies[e.copy] * delta) * e.weight;
    }
    return at;
}

glm::vec3 grabFieldNormal(const GrabField& f, uint32_t v, const glm::vec3& n, const glm::vec3& delta) {
    // The drag takes the surface around the vertex through F = I + sum(d * slope^T); a normal goes through F's cofactors.
    glm::mat3 F(1.0f);
    const uint32_t code = v < f.code.size() ? f.code[v] : 0u, first = code >> GrabField::kCountBits;
    for (uint32_t i = 0; i < (code & GrabField::kMaxEntries); ++i) {
        const GrabEntry e = unpackGrabEntry(f.words[(first + i) * 2], f.words[(first + i) * 2 + 1]);
        F += glm::outerProduct((f.copies[e.copy] * delta) / f.radius, e.slope);
    }
    const glm::vec3 out = glm::cross(F[1], F[2]) * n.x + glm::cross(F[2], F[0]) * n.y + glm::cross(F[0], F[1]) * n.z;
    const float len = glm::length(out);
    return len > 1e-12f ? out / len : n;
}

bool Sculptor::grabField(const Mesh& mesh, GrabField& out) {
    out.clear();
    const size_t nv = mesh.vertexCount();
    if (grabVerts_.empty() || grabMirrors_.empty() || grabMirrors_.size() > GrabField::kMaxCopies || mesh.normals.size() != nv ||
        !mesh.layerTakesOffsets(layer_) || (micro_.active() && microMesh_ == &mesh) || dynTopo_.active())
        return false;
    if (out.code.size() != nv) out.code.assign(nv, 0u);
    out.radius = grabRadius_;
    // What each copy pulls, the vertices next to it included: they stay, but the surface at them turns.
    if (grabWeightAt_.size() != nv) grabWeightAt_.assign(nv, 0.0f);
    if (grabNearBits_.capacity() < nv) grabNearBits_.resize(nv);
    struct Run {
        std::vector<uint32_t> verts;
        std::vector<uint32_t> words;
    };
    std::vector<Run> runs(grabMirrors_.size());
    size_t begin = 0;
    for (size_t c = 0; c < grabMirrors_.size(); ++c) {
        const size_t end = grabMirrors_[c].first, n = end - begin;
        poolFor(n, [&](size_t b, size_t e) {
            for (size_t i = begin + b; i < begin + e; ++i) grabWeightAt_[grabVerts_[i]] = grabWeights_[i] * vertexInfluence(mesh, grabVerts_[i]);
        });
        grabNearBits_.insertParallel(n, 4096, [&](size_t b, size_t e, IndexBits& set) {
            for (size_t i = begin + b; i < begin + e; ++i) {
                const uint32_t v = grabVerts_[i];
                if (!(grabWeightAt_[v] > 0.0f)) continue;
                set.insertLocal(v);
                for (uint32_t u : mesh.neighbors(v)) set.insertLocal(u);
            }
        });
        Run& run = runs[c];
        grabNearBits_.take(run.verts);
        run.words.resize(run.verts.size() * 2);
        poolFor(run.verts.size(), [&](size_t b, size_t e) {
            for (size_t i = b; i < e; ++i) {
                const uint32_t v = run.verts[i];
                // The slope over the faces around, each by its area, as the normal is summed (Mesh::updateNormals).
                glm::vec3 sum(0.0f);
                float area = 0.0f;
                for (uint32_t ti : mesh.vertexTriangles(v)) {
                    const glm::uvec3& t = mesh.triangles[ti];
                    const glm::vec3 &p0 = mesh.positions[t.x], &p1 = mesh.positions[t.y], &p2 = mesh.positions[t.z];
                    const glm::vec3 fn = glm::cross(p1 - p0, p2 - p0);
                    const float len = glm::length(fn);
                    if (!(len > 1e-20f)) continue;
                    const glm::vec3 edges = (p2 - p1) * grabWeightAt_[t.x] + (p0 - p2) * grabWeightAt_[t.y] + (p1 - p0) * grabWeightAt_[t.z];
                    sum += glm::cross(fn / len, edges);
                    area += len;
                }
                GrabEntry entry;
                entry.weight = grabWeightAt_[v];
                entry.copy = uint32_t(c);
                if (area > 0.0f) entry.slope = sum * (grabRadius_ / area);
                packGrabEntry(entry, &run.words[i * 2]);
            }
        });
        poolFor(n, [&](size_t b, size_t e) {
            for (size_t i = begin + b; i < begin + e; ++i) grabWeightAt_[grabVerts_[i]] = 0.0f;
        });
        out.copies.push_back(grabMirrors_[c].second);
        begin = end;
    }
    size_t total = 0;
    for (const Run& r : runs) total += r.verts.size();
    if (total >= (size_t(1) << (32 - GrabField::kCountBits))) return false;
    if (runs.size() == 1) { // (no other copy: the list is the codes)
        out.verts = std::move(runs[0].verts);
        out.words = std::move(runs[0].words);
        poolFor(out.verts.size(), [&](size_t b, size_t e) {
            for (size_t i = b; i < e; ++i) out.code[out.verts[i]] = uint32_t(i) << GrabField::kCountBits | 1u;
        });
        return !out.verts.empty();
    }
    // Copies that overlap: each vertex's entries side by side, in the copies' order.
    grabNearBits_.insertParallel(runs.size(), 1, [&](size_t b, size_t e, IndexBits& set) {
        for (size_t c = b; c < e; ++c)
            for (uint32_t v : runs[c].verts) set.insertLocal(v);
    });
    grabNearBits_.take(out.verts);
    out.words.resize(total * 2);
    std::vector<size_t> at(runs.size(), 0);
    size_t next = 0;
    for (uint32_t v : out.verts) {
        const size_t first = next;
        for (size_t c = 0; c < runs.size(); ++c) {
            Run& r = runs[c];
            if (at[c] >= r.verts.size() || r.verts[at[c]] != v) continue;
            out.words[next * 2] = r.words[at[c] * 2];
            out.words[next * 2 + 1] = r.words[at[c] * 2 + 1];
            ++at[c], ++next;
        }
        if (next - first > GrabField::kMaxEntries) {
            out.clear();
            return false;
        }
        out.code[v] = uint32_t(first) << GrabField::kCountBits | uint32_t(next - first);
    }
    return !out.verts.empty();
}

} // namespace sf
