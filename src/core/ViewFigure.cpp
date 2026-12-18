// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/ViewFigure.h"

#include "core/Decimate.h"
#include "core/Primitives.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <unordered_map>

namespace sf {

namespace {

// The skull as a displacement of the unit sphere (as the benchmark head's headPoint): broad forms only, they have to
// read in a corner a hundred pixels wide. y up, +z the face.
glm::vec3 skullPoint(glm::vec3 d) {
    auto g = [](float a, float b) { return std::exp(-(a * a + b * b)); }; // a 2D Gaussian
    const float ax = std::abs(d.x);
    const float front = std::max(0.0f, d.z);
    const float back = std::max(0.0f, -d.z);
    float r = 1.0f;
    r += 0.09f * front * g(d.x / 0.50f, (d.y - 0.28f) / 0.07f);                  // brow ridge
    r -= 0.44f * front * g((ax - 0.34f) / 0.16f, (d.y - 0.06f) / 0.15f);         // eye sockets
    r -= 0.34f * front * g(d.x / 0.11f, (d.y + 0.26f) / 0.15f);                  // nasal opening
    r += 0.13f * front * g((ax - 0.60f) / 0.13f, (d.y + 0.10f) / 0.10f);         // cheekbones
    r += 0.07f * front * g(d.x / 0.34f, (d.y + 0.50f) / 0.06f);                  // upper teeth
    r += 0.07f * front * g(d.x / 0.30f, (d.y + 0.70f) / 0.06f);                  // lower teeth
    r -= 0.05f * front * g(d.x / 0.40f, (d.y + 0.60f) / 0.015f);                 // the bite line
    r -= 0.09f * g((ax - 0.88f) / 0.13f, (d.y - 0.08f) / 0.20f) * (1.0f - front); // temples
    r += 0.10f * g((ax - 0.74f) / 0.12f, (d.y + 0.62f) / 0.12f) * (1.0f - back);  // the jaw's corners
    glm::vec3 p = d * r;
    // The cranium is round; the face narrows and sits back under it, the jaw ends in a flat base.
    const float jaw = std::clamp((-d.y - 0.15f) / 0.80f, 0.0f, 1.0f);
    p.x *= 0.80f * (1.0f - 0.30f * jaw * jaw);
    p.z *= 0.94f;
    p.z -= 0.10f * jaw * back;
    p.y = std::max(p.y, -0.92f);
    return p;
}

float gauss(float a, float b) { return std::exp(-(a * a + b * b)); } // a 2D Gaussian

float smoothstep(float a, float b, float x) {
    const float t = std::clamp((x - a) / (b - a), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

// The head as a displacement of the unit sphere: every feature is a broad, deep form (a face seen in a corner about
// seventy pixels wide has no use for fine ones). y up, +z the face.
glm::vec3 headPoint(glm::vec3 d) {
    const float ax = std::abs(d.x);
    const float front = std::max(0.0f, d.z);
    const float y = d.y;
    float r = 1.0f;
    r += 0.16f * front * gauss(d.x / 0.64f, (y - 0.32f) / 0.10f);          // the brow
    r -= 0.34f * front * gauss((ax - 0.36f) / 0.20f, (y - 0.14f) / 0.12f); // eye sockets
    r += 0.10f * front * gauss((ax - 0.36f) / 0.10f, (y - 0.13f) / 0.07f); // the eyeballs in them
    r += 0.46f * front * gauss(d.x / 0.15f, (y + 0.02f) / 0.34f);          // the nose: a long ridge
    r += 0.20f * front * gauss(d.x / 0.24f, (y + 0.32f) / 0.11f);          // its tip
    r += 0.09f * front * gauss((ax - 0.21f) / 0.10f, (y + 0.31f) / 0.08f); // and wings
    r += 0.09f * front * gauss((ax - 0.60f) / 0.17f, (y + 0.08f) / 0.14f); // cheekbones
    r -= 0.06f * front * gauss((ax - 0.52f) / 0.14f, (y + 0.42f) / 0.12f); // under them
    r += 0.12f * front * gauss(d.x / 0.32f, (y + 0.53f) / 0.075f);         // upper lip
    r += 0.12f * front * gauss(d.x / 0.28f, (y + 0.68f) / 0.075f);         // lower lip
    r -= 0.16f * front * gauss(d.x / 0.38f, (y + 0.605f) / 0.045f);        // the line between them
    r += 0.17f * front * gauss(d.x / 0.25f, (y + 0.86f) / 0.12f);          // chin
    const float side = std::clamp((ax - 0.68f) / 0.25f, 0.0f, 1.0f);
    r += 0.07f * side * gauss((d.z + 0.08f) / 0.24f, (y - 0.02f) / 0.26f);  // ears
    glm::vec3 p = d * r;
    // A narrower face and jaw under a round cranium; the face a little flat, the chin carried forward.
    const float jaw = std::clamp((-y - 0.10f) / 0.90f, 0.0f, 1.0f);
    p.x *= 0.78f * (1.0f - 0.30f * jaw * jaw);
    p.z *= 0.94f;
    p.y *= 1.04f;
    return p;
}

// The anvil as a box bent into shape: `c` a point on the surface of the cube [-1, 1]^3. The foot, the waist and the
// body each have their own half length and half width; the horn pulls the +x end out, thins it and draws it down.
glm::vec3 anvilPoint(glm::vec3 c) {
    struct Key { float t, lx, lz; };
    static const Key keys[] = {{0.00f, 0.74f, 0.50f}, {0.12f, 0.74f, 0.50f}, {0.26f, 0.42f, 0.30f},
                               {0.56f, 0.42f, 0.30f}, {0.70f, 0.90f, 0.52f}, {1.00f, 0.90f, 0.52f}};
    const float t = (c.y + 1.0f) * 0.5f;
    float lx = keys[0].lx, lz = keys[0].lz;
    for (size_t i = 1; i < sizeof keys / sizeof keys[0]; ++i)
        if (t <= keys[i].t) {
            const float u = smoothstep(keys[i - 1].t, keys[i].t, t);
            lx = keys[i - 1].lx + u * (keys[i].lx - keys[i - 1].lx);
            lz = keys[i - 1].lz + u * (keys[i].lz - keys[i - 1].lz);
            break;
        }
    const float body = smoothstep(0.55f, 0.72f, t);   // 0 in the waist and foot, 1 in the body
    const float horn = body * smoothstep(0.25f, 1.0f, c.x); // 0..1 along the horn
    float x = c.x * lx + 0.62f * horn;
    float z = c.z * lz * (1.0f - 0.66f * horn);
    float tt = t;
    if (t > 0.66f) tt = 0.66f + (t - 0.66f) * (1.0f - 0.58f * horn); // the horn is thin
    tt -= 0.12f * horn * horn;                                          // and curves down
    float y = (tt - 0.5f) * 1.45f;
    return glm::vec3(x, y, z);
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

Mesh makeViewFigureHead() {
    Mesh m = makeCube(18, 2.0f); // 3888 triangles
    for (glm::vec3& p : m.positions) p = headPoint(glm::normalize(p));
    fitFigure(m);
    m.recomputeAllNormals();
    return m;
}

Mesh makeViewFigureAnvil() {
    Mesh m = makeCube(18, 2.0f);
    for (glm::vec3& p : m.positions) p = anvilPoint(p);
    fitFigure(m);
    const float yaw = glm::radians(kViewFigureAnvilYawDeg), c = std::cos(yaw), s = std::sin(yaw);
    for (glm::vec3& p : m.positions) p = glm::vec3(p.x * c + p.z * s, p.y, -p.x * s + p.z * c);
    m.recomputeAllNormals();
    return m;
}

float viewFigureLight(const glm::vec3& nIn) {
    const float len = glm::length(nIn);
    if (!(len > 1e-6f)) return 0.3f;
    const glm::vec3 n = nIn / len;
    static const glm::vec3 key = glm::normalize(glm::vec3(-0.58f, 0.62f, 0.45f));
    static const glm::vec3 fill = glm::normalize(glm::vec3(0.70f, -0.30f, 0.40f));
    const float k = std::max(0.0f, glm::dot(n, key));
    const float f = std::max(0.0f, glm::dot(n, fill));
    const float edge = 1.0f - std::clamp(n.z, 0.0f, 1.0f);
    const float rim = edge * edge * edge;
    return std::clamp(0.08f + 0.80f * k + 0.12f * f + 0.40f * rim, 0.0f, 1.0f);
}

ViewFigureLook makeViewFigureLook(const Mesh& m) {
    ViewFigureLook look;
    const size_t nv = m.positions.size(), nt = m.triangles.size();
    look.cavity.assign(nv, 0.0f);
    look.across.assign(nt, {-1, -1, -1});
    if (nv == 0 || nt == 0) return look;

    // One id per point in space: an unwelded model's seams are not edges of the figure.
    std::vector<uint32_t> id(nv);
    {
        AABB box;
        for (const glm::vec3& p : m.positions) box.expand(p);
        const glm::vec3 ext = box.max - box.min;
        const float cell = std::max({ext.x, ext.y, ext.z, 1e-6f}) * 1e-4f;
        std::map<std::array<int64_t, 3>, uint32_t> byPoint;
        for (size_t v = 0; v < nv; ++v) {
            const glm::vec3 q = (m.positions[v] - box.min) / cell;
            const std::array<int64_t, 3> key{int64_t(std::llround(q.x)), int64_t(std::llround(q.y)), int64_t(std::llround(q.z))};
            id[v] = byPoint.try_emplace(key, uint32_t(byPoint.size())).first->second;
        }
    }
    // The triangle across each edge.
    std::unordered_map<uint64_t, std::pair<int32_t, int32_t>> edges; // (triangle, corner) of the first side
    edges.reserve(nt * 2);
    for (size_t t = 0; t < nt; ++t)
        for (int e = 0; e < 3; ++e) {
            const uint32_t a = id[m.triangles[t][e]], b = id[m.triangles[t][(e + 1) % 3]];
            if (a == b) continue;
            const uint64_t key = (uint64_t(std::min(a, b)) << 32) | std::max(a, b);
            auto [it, fresh] = edges.try_emplace(key, std::pair<int32_t, int32_t>(int32_t(t), e));
            if (!fresh) {
                look.across[t][e] = it->second.first;
                look.across[size_t(it->second.first)][size_t(it->second.second)] = int32_t(t);
            }
        }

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

Mesh makeViewFigureSkull() {
    Mesh m = makeCube(18, 2.0f); // 3888 triangles
    for (glm::vec3& p : m.positions) p = skullPoint(glm::normalize(p));
    m.recomputeAllNormals();
    return m;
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

} // namespace sf
