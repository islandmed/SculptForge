// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/ViewFigure.h"

#include "core/Decimate.h"
#include "core/Primitives.h"

#include <algorithm>
#include <cmath>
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

} // namespace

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
