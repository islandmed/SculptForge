// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/ViewFigure.h"

#include "core/ViewFigureData.h"

#include "core/Decimate.h"
#include "core/Primitives.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <unordered_map>

namespace sf {

namespace {

float smoothstep(float a, float b, float x) {
    const float t = std::clamp((x - a) / (b - a), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

// Centres a figure on its bounding box and fits the sphere that holds it into the figure's radius.
void fitFigure(Mesh& m) {
    AABB box;
    for (const glm::vec3& p : m.positions) box.expand(p);
    const glm::vec3 centre = (box.min + box.max) * 0.5f;
    float reach = 0.0f;
    for (const glm::vec3& p : m.positions) reach = std::max(reach, glm::length(p - centre));
    if (!(reach > 0.0f)) return;
    const float k = kViewFigureRadius * 0.96f / reach;
    for (glm::vec3& p : m.positions) p = (p - centre) * k;
}

} // namespace

namespace {
Mesh fromBaked(const viewfig::Baked& b) {
    Mesh m;
    m.positions.resize(b.vertices);
    for (uint32_t v = 0; v < b.vertices; ++v)
        m.positions[v] = glm::vec3(b.positions[3 * v], b.positions[3 * v + 1], b.positions[3 * v + 2]) * (1.0f / viewfig::kBakedScale);
    m.triangles.resize(b.triangles);
    for (uint32_t t = 0; t < b.triangles; ++t) m.triangles[t] = glm::uvec3(b.indices[3 * t], b.indices[3 * t + 1], b.indices[3 * t + 2]);
    m.rebuildTopology();
    m.recomputeAllNormals();
    return m;
}
} // namespace

Mesh makeViewFigureHead() { return fromBaked(viewfig::kHead); }
Mesh makeViewFigurePlanar() { return fromBaked(viewfig::kPlanar); }
Mesh makeViewFigureAnvil() { return fromBaked(viewfig::kAnvil); }
Mesh makeViewFigureSkull() { return fromBaked(viewfig::kSkull); }

float viewFigureLight(const glm::vec3& nIn) {
    const float len = glm::length(nIn);
    if (!(len > 1e-6f)) return 0.3f;
    const glm::vec3 n = nIn / len;
    static const glm::vec3 key = glm::normalize(glm::vec3(-0.50f, 0.70f, 0.52f));
    static const glm::vec3 up(0.0f, 1.0f, 0.0f);
    const float k = std::pow(std::clamp(glm::dot(n, key), 0.0f, 1.0f), 0.85f);       // the key: bright, ends in a deep terminator
    const float amb = 0.5f + 0.5f * glm::dot(n, up);                                   // soft ambient from above: planes facing down are darkest
    const float edge = 1.0f - std::clamp(n.z, 0.0f, 1.0f);
    const float rim = edge * edge * edge * edge;                                       // a thin bright rim
    return std::clamp(0.04f + 0.72f * k + 0.20f * amb + 0.50f * rim, 0.0f, 1.0f);
}

ViewFigureLook makeViewFigureLook(const Mesh& m) {
    ViewFigureLook look;
    const size_t nv = m.positions.size(), nt = m.triangles.size();
    look.cavity.assign(nv, 0.0f);
    if (nv == 0 || nt == 0) return look;

    // Hollows: how far a point lies below the smoothed shape around it (the Laplacian-relaxed surface, a few rings
    // wide), measured along its normal. Positive in a socket or a nostril, negative on a ridge.
    std::vector<std::vector<uint32_t>> ring(nv);
    for (size_t t = 0; t < nt; ++t)
        for (int e = 0; e < 3; ++e) {
            const uint32_t a = m.triangles[t][e], b = m.triangles[t][(e + 1) % 3];
            ring[a].push_back(b);
            ring[b].push_back(a);
        }
    std::vector<glm::vec3> q = m.positions, next(nv);
    for (int pass = 0; pass < 3; ++pass) {
        for (size_t v = 0; v < nv; ++v) {
            if (ring[v].empty()) { next[v] = q[v]; continue; }
            glm::vec3 s(0.0f);
            for (uint32_t w : ring[v]) s += q[w];
            next[v] = s / float(ring[v].size());
        }
        q.swap(next);
    }
    float reach = 1e-6f;
    for (const glm::vec3& p : m.positions) reach = std::max(reach, glm::length(p));
    for (size_t v = 0; v < nv && v < m.normals.size(); ++v) {
        const float depth = glm::dot(q[v] - m.positions[v], m.normals[v]) / reach; // (>0: in a hollow)
        look.cavity[v] = std::clamp(depth * 22.0f, 0.0f, 1.0f);
    }
    return look;
}

Mesh makeViewFigureFromMesh(const Mesh& src) {
    Mesh out;
    if (src.triangles.empty() || src.positions.empty()) return out;
    AABB box;
    for (const glm::vec3& p : src.positions) box.expand(p);
    const glm::vec3 extent = box.max - box.min;
    const float size = std::max({extent.x, extent.y, extent.z});
    if (!(size > 0.0f) || !std::isfinite(size)) return out;

    // A huge model: weld its vertices on a coarse grid first (a few tens of thousands of triangles are left), so the
    // decimator, which is far from instant on millions, only sees a light copy. Triangles that collapse are dropped.
    if (src.triangles.size() > 200000) {
        constexpr int kCells = 72;
        const float cell = size / float(kCells);
        std::unordered_map<uint64_t, uint32_t> byCell;
        std::vector<uint32_t> remap(src.positions.size());
        std::vector<glm::vec3> sum;
        std::vector<uint32_t> count;
        for (size_t v = 0; v < src.positions.size(); ++v) {
            const glm::ivec3 c = glm::ivec3((src.positions[v] - box.min) / cell);
            const uint64_t key = (uint64_t(uint32_t(c.x)) << 42) | (uint64_t(uint32_t(c.y)) << 21) | uint64_t(uint32_t(c.z));
            auto [it, fresh] = byCell.try_emplace(key, uint32_t(sum.size()));
            if (fresh) {
                sum.emplace_back(0.0f);
                count.push_back(0);
            }
            remap[v] = it->second;
            sum[it->second] += src.positions[v];
            ++count[it->second];
        }
        Mesh light;
        light.positions.resize(sum.size());
        for (size_t i = 0; i < sum.size(); ++i) light.positions[i] = sum[i] / float(count[i]);
        for (const glm::uvec3& t : src.triangles) {
            const glm::uvec3 n(remap[t.x], remap[t.y], remap[t.z]);
            if (n.x != n.y && n.y != n.z && n.x != n.z) light.triangles.push_back(n);
        }
        if (light.triangles.empty()) return out;
        light.rebuildTopology();
        out = light.triangles.size() > kViewFigureTriangles ? decimate(light, kViewFigureTriangles) : std::move(light);
    } else if (src.triangles.size() > kViewFigureTriangles) {
        Mesh plain; // (positions and triangles only: nothing of the Part's layers, groups or levels comes along)
        plain.positions = src.positions;
        plain.triangles = src.triangles;
        plain.rebuildTopology();
        out = decimate(plain, kViewFigureTriangles);
    } else {
        out.positions = src.positions;
        out.triangles = src.triangles;
    }

    // Centre on the bounding box and fit the sphere that holds it into the figure's radius.
    const glm::vec3 centre = (box.min + box.max) * 0.5f;
    float reach = 0.0f;
    for (const glm::vec3& p : out.positions) reach = std::max(reach, glm::length(p - centre));
    if (!(reach > 0.0f)) return Mesh();
    const float k = kViewFigureRadius * 0.96f / reach;
    for (glm::vec3& p : out.positions) p = (p - centre) * k;
    out.rebuildTopology();
    out.recomputeAllNormals();
    return out;
}

void renderViewFigure(const Mesh& m, const ViewFigureLook& look, const glm::mat3& rot, int size, std::vector<uint8_t>& rgba,
                      int supersample) {
    const int SS = std::clamp(supersample, 1, 4);
    size = std::max(size, 8);
    rgba.assign(size_t(size) * size_t(size) * 4, 0);
    const size_t nv = m.positions.size();
    if (m.triangles.empty() || m.normals.size() != nv) return;
    const int N = size * SS;
    const float k = float(N) * 0.5f * 0.94f / kViewFigureRadius, c0 = float(N) * 0.5f;
    std::vector<glm::vec3> pos(nv), nor(nv);
    for (size_t v = 0; v < nv; ++v) {
        const glm::vec3 p = rot * m.positions[v];
        pos[v] = glm::vec3(c0 + p.x * k, c0 - p.y * k, p.z);
        nor[v] = rot * m.normals[v];
    }
    const bool hollows = look.cavity.size() == nv;
    std::vector<float> depth(size_t(N) * N, -1e30f);
    std::vector<glm::vec3> colour(size_t(N) * N);
    std::vector<uint8_t> covered(size_t(N) * N, 0);
    static const glm::vec3 shade0(24.0f, 29.0f, 44.0f), light0(246.0f, 241.0f, 230.0f); // shadow (cool) .. light (warm), 0..255
    for (const glm::uvec3& t : m.triangles) {
        const glm::vec3 &a = pos[t.x], &b = pos[t.y], &c = pos[t.z];
        if (nor[t.x].z + nor[t.y].z + nor[t.z].z <= 0.0f) continue; // (faces away)
        const float den = (b.y - c.y) * (a.x - c.x) + (c.x - b.x) * (a.y - c.y);
        if (std::abs(den) < 1e-6f) continue;
        const int x0 = std::max(0, int(std::floor(std::min({a.x, b.x, c.x})))), x1 = std::min(N - 1, int(std::ceil(std::max({a.x, b.x, c.x}))));
        const int y0 = std::max(0, int(std::floor(std::min({a.y, b.y, c.y})))), y1 = std::min(N - 1, int(std::ceil(std::max({a.y, b.y, c.y}))));
        const float inv = 1.0f / den;
        for (int y = y0; y <= y1; ++y)
            for (int x = x0; x <= x1; ++x) {
                const float px = float(x) + 0.5f, py = float(y) + 0.5f;
                const float u = ((b.y - c.y) * (px - c.x) + (c.x - b.x) * (py - c.y)) * inv;
                const float v = ((c.y - a.y) * (px - c.x) + (a.x - c.x) * (py - c.y)) * inv;
                const float w = 1.0f - u - v;
                if (u < -1e-4f || v < -1e-4f || w < -1e-4f) continue;
                const float z = u * a.z + v * b.z + w * c.z;
                const size_t i = size_t(y) * N + x;
                if (z <= depth[i]) continue;
                depth[i] = z;
                covered[i] = 1;
                glm::vec3 n = u * nor[t.x] + v * nor[t.y] + w * nor[t.z];
                float lit = viewFigureLight(n);
                if (hollows) lit *= 1.0f - 0.62f * (u * look.cavity[t.x] + v * look.cavity[t.y] + w * look.cavity[t.z]);
                lit = std::clamp(lit, 0.0f, 1.0f);
                colour[i] = shade0 + (light0 - shade0) * lit;
            }
    }
    // The outline: the samples just outside the silhouette (a box of `ink` output pixels round it), no mesh edges involved,
    // so a fold inside the figure can never leave a mark.
    // (a box of 2R+1 samples, done as two sliding-window passes: the cost is the same at any outline width)
    const int R = std::max(SS, int(std::lround(float(SS) * std::max(1.0f, float(size) / 120.0f))));
    std::vector<uint8_t> rowGrow(size_t(N) * N, 0), grown(size_t(N) * N, 0);
    for (int y = 0; y < N; ++y) {
        const uint8_t* in = &covered[size_t(y) * N];
        uint8_t* out = &rowGrow[size_t(y) * N];
        int inWindow = 0;
        for (int d = 0; d <= std::min(N - 1, R - 1); ++d) inWindow += in[d];
        for (int x = 0; x < N; ++x) {
            if (x + R < N) inWindow += in[x + R];
            if (x - R - 1 >= 0) inWindow -= in[x - R - 1];
            out[x] = inWindow > 0;
        }
    }
    std::vector<int> column(size_t(N), 0);
    for (int d = 0; d <= std::min(N - 1, R - 1); ++d)
        for (int x = 0; x < N; ++x) column[x] += rowGrow[size_t(d) * N + x];
    for (int y = 0; y < N; ++y) {
        if (y + R < N)
            for (int x = 0; x < N; ++x) column[x] += rowGrow[size_t(y + R) * N + x];
        if (y - R - 1 >= 0)
            for (int x = 0; x < N; ++x) column[x] -= rowGrow[size_t(y - R - 1) * N + x];
        for (int x = 0; x < N; ++x) grown[size_t(y) * N + x] = column[x] > 0;
    }
    const glm::vec3 ink(9.0f, 10.0f, 15.0f);
    for (int y = 0; y < size; ++y)
        for (int x = 0; x < size; ++x) {
            glm::vec3 sum(0.0f);
            int nCov = 0, nInk = 0;
            for (int sy = 0; sy < SS; ++sy)
                for (int sx = 0; sx < SS; ++sx) {
                    const size_t i = size_t(y * SS + sy) * N + (x * SS + sx);
                    if (covered[i]) { sum += colour[i]; ++nCov; }
                    else if (grown[i]) { sum += ink; ++nInk; }
                }
            const int n = nCov + nInk;
            if (!n) continue;
            uint8_t* o = &rgba[(size_t(y) * size + x) * 4];
            const glm::vec3 col = sum / float(n);
            o[0] = uint8_t(std::clamp(col.x, 0.0f, 255.0f));
            o[1] = uint8_t(std::clamp(col.y, 0.0f, 255.0f));
            o[2] = uint8_t(std::clamp(col.z, 0.0f, 255.0f));
            o[3] = uint8_t(std::clamp(255.0f * (float(nCov) + 0.92f * float(nInk)) / float(SS * SS), 0.0f, 255.0f));
        }
}

} // namespace sf
