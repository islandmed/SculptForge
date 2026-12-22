// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/LayerTransfer.h"

#include "core/SurfaceQuery.h"
#include "core/ThreadPool.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <glm/geometric.hpp>
#include <utility>
#include <vector>

namespace sf {

namespace {

// The most the map from triangle a to triangle b stretches any direction in its plane.
float mostStretch(const glm::vec3 (&a)[3], const glm::vec3 (&b)[3]) {
    const glm::vec3 e = a[1] - a[0], f = a[2] - a[0], g = b[1] - b[0], h = b[2] - b[0];
    const double ex = glm::length(e);
    if (!(ex > 0.0)) return 1.0f;
    const double fx = glm::dot(f, e) / ex, fy = glm::length(glm::cross(e, f)) / ex;
    if (!(fy > 0.0)) return 1.0f;
    const glm::dvec3 u = glm::dvec3(g) / ex, v = (glm::dvec3(h) - u * fx) / fy; // the images of the plane's unit axes
    const double uu = glm::dot(u, u), vv = glm::dot(v, v), uv = glm::dot(u, v);
    const float most = float(std::sqrt(0.5 * (uu + vv + std::sqrt((uu - vv) * (uu - vv) + 4.0 * uv * uv))));
    return std::isfinite(most) ? most : 1.0f;
}

// A pull that folds the skin over itself loses the buried part to the remesh (it makes one closed surface), so where the fold
// closed, neighbours of the new surface come from places of the base far apart: a tear, that long flat triangles would span.
// The vertices around each tear are spread out evenly over the old base instead. `most`: the stretch from the shown surface to
// the base at each vertex, what an edge may grow by without being a tear. `held`: vertices that stay (no layer shows there).
// Returns the vertices moved.
std::vector<uint32_t> closeTears(const Mesh& source, const Mesh& dst, const std::vector<float>& most, const std::vector<uint8_t>& held,
                                 std::vector<glm::vec3>& base, const std::function<bool()>& stop) {
    constexpr float kTear = 3.0f; // times the edge the surface's own stretch would give
    constexpr int kRings = 14, kRounds = 30, kPasses = 8;
    const size_t nv = dst.positions.size();
    std::vector<uint8_t> in(nv, 0);
    poolFor(nv, [&](size_t b, size_t e) {
        for (size_t v = b; v < e; ++v) {
            for (const uint32_t w : dst.neighbors(uint32_t(v))) {
                const float edge = glm::distance(dst.positions[v], dst.positions[w]);
                if (glm::distance(base[v], base[w]) > kTear * std::max({most[v], most[w], 1.0f}) * edge) {
                    in[v] = 1;
                    break;
                }
            }
        }
    }, 1 << 13);
    std::vector<uint32_t> zone;
    for (uint32_t v = 0; v < nv; ++v)
        if (in[v]) zone.push_back(v);
    if (zone.empty()) return zone;
    for (size_t begin = 0, ring = 0; ring < size_t(kRings); ++ring) {
        const size_t end = zone.size();
        for (size_t i = begin; i < end; ++i)
            for (const uint32_t w : dst.neighbors(zone[i]))
                if (!in[w]) in[w] = 1, zone.push_back(w);
        begin = end;
    }
    std::erase_if(zone, [&](uint32_t v) { return held[v] != 0; });
    TriangleBVH bvh;
    if (zone.empty() || !bvh.build(source.base, source.triangles, stop) || bvh.empty()) return {};
    const float reach = 2.0f * glm::length(source.bounds().extent());
    std::vector<glm::vec3> next(zone.size());
    for (int round = 0; round < kRounds; ++round) {
        if (stop && !stop()) return {};
        for (int pass = 0; pass < kPasses; ++pass) {
            poolFor(zone.size(), [&](size_t b, size_t e) {
                for (size_t i = b; i < e; ++i) {
                    glm::vec3 sum(0.0f);
                    float n = 0.0f;
                    for (const uint32_t w : dst.neighbors(zone[i])) sum += base[w], n += 1.0f;
                    next[i] = n > 0.0f ? sum / n : base[zone[i]];
                }
            }, 1 << 11);
            for (size_t i = 0; i < zone.size(); ++i) base[zone[i]] = next[i];
        }
        poolFor(zone.size(), [&](size_t b, size_t e) { // back onto the old base
            for (size_t i = b; i < e; ++i) {
                SurfaceHit hit;
                if (bvh.closestPoint(base[zone[i]], reach, hit)) base[zone[i]] = hit.position;
            }
        }, 1 << 10);
    }
    return zone;
}

} // namespace

bool hasSculptLayers(const Mesh& mesh) {
    const size_t nv = mesh.positions.size();
    return nv > 0 && !mesh.layers.empty() && mesh.base.size() == nv &&
           std::all_of(mesh.layers.begin(), mesh.layers.end(), [&](const SculptLayer& l) { return l.delta.size() == nv; });
}

bool transferSculptLayers(const Mesh& source, Mesh& dst, const std::function<bool()>& stop) {
    const size_t nv = dst.positions.size();
    if (!hasSculptLayers(source) || source.triangleCount() == 0 || nv == 0) return false;
    TriangleBVH bvh;
    if (!bvh.build(source.positions, source.triangles, stop) || bvh.empty()) return false;
    const bool facing = dst.normals.size() == nv;
    const float reach = glm::length(source.bounds().extent()) + glm::length(dst.bounds().extent());
    std::vector<SculptLayer> layers;
    layers.reserve(source.layers.size());
    for (const SculptLayer& l : source.layers) layers.push_back({l.name, std::vector<glm::vec3>(nv, glm::vec3(0.0f)), l.weight});
    std::vector<glm::vec3> base = dst.positions;
    std::vector<float> most(nv, 1.0f);
    std::vector<uint8_t> held(nv, 1);
    // A vertex's layers take up `rest`, so that base + weighted offsets stays where the shown surface is.
    const auto absorb = [&](size_t v, const glm::vec3& rest) {
        float share = 0.0f;
        for (const SculptLayer& l : layers) share += l.weight * l.weight * glm::dot(l.delta[v], l.delta[v]);
        if (!(share > 0.0f)) return false;
        for (SculptLayer& l : layers) l.delta[v] += rest * (l.weight * glm::dot(l.delta[v], l.delta[v]) / share);
        return true;
    };
    std::atomic<bool> stopped{false};
    poolFor(nv, [&](size_t b, size_t e) {
        if (stopped.load(std::memory_order_relaxed)) return;
        if (stop && !stop()) {
            stopped = true;
            return;
        }
        for (size_t v = b; v < e; ++v) {
            const glm::vec3 p = dst.positions[v];
            SurfaceHit hit;
            if (!bvh.closestPoint(p, reach, hit)) continue;
            if (facing && glm::dot(bvh.faceNormal(hit.prim), dst.normals[v]) < 0.0f) {
                // The nearest wall faces away: the other side of a thin sheet, or a fold. The one that faces this way counts when
                // it is about as near (within an edge of the new surface); an inside-out Part has none there and keeps the nearest.
                float edge = 0.0f;
                for (const uint32_t w : dst.neighbors(uint32_t(v))) edge = std::max(edge, glm::distance(p, dst.positions[w]));
                const FacingFilter filter{dst.normals[v], 0.0f};
                SurfaceHit front;
                if (bvh.closestPoint(p, hit.distance + edge, front, &filter)) hit = front;
            }
            const glm::uvec3 tri = source.triangles[hit.prim];
            glm::vec3 w = hit.bary;
            if (!(std::isfinite(w.x) && std::isfinite(w.y) && std::isfinite(w.z))) w = {1.0f, 0.0f, 0.0f};
            const auto at = [&](const std::vector<glm::vec3>& a) { return a[tri.x] * w.x + a[tri.y] * w.y + a[tri.z] * w.z; };
            glm::vec3 offset(0.0f); // the layers' weighted offsets here
            bool finite = true;
            for (size_t l = 0; l < layers.size(); ++l) {
                const glm::vec3 d = at(source.layers[l].delta);
                finite = finite && std::isfinite(d.x) && std::isfinite(d.y) && std::isfinite(d.z);
                layers[l].delta[v] = d;
                offset += layers[l].weight * d;
            }
            if (!finite) {
                for (SculptLayer& l : layers) l.delta[v] = glm::vec3(0.0f);
                continue;
            }
            base[v] = p - offset;
            if (offset == glm::vec3(0.0f)) continue; // (no layer shows here: the base is the shown surface)
            const glm::vec3 shown[3] = {source.positions[tri.x], source.positions[tri.y], source.positions[tri.z]};
            const glm::vec3 under[3] = {source.base[tri.x], source.base[tri.y], source.base[tri.z]};
            most[v] = mostStretch(shown, under);
            held[v] = 0;
        }
    }, 1 << 13);
    if (stopped) return false;
    std::vector<glm::vec3> closed = base;
    for (const uint32_t v : closeTears(source, dst, most, held, closed, stop))
        if (absorb(v, base[v] - closed[v])) base[v] = closed[v];
    if (stop && !stop()) return false;
    dst.base = std::move(base);
    dst.layers = std::move(layers);
    return true;
}

void adoptLayerWeights(const Mesh& from, Mesh& mesh) {
    if (from.layers.size() != mesh.layers.size()) return;
    bool changed = false;
    for (size_t i = 0; i < mesh.layers.size(); ++i) {
        if (from.layers[i].name != mesh.layers[i].name) return;
        changed = changed || from.layers[i].weight != mesh.layers[i].weight;
    }
    if (!changed) return;
    for (size_t i = 0; i < mesh.layers.size(); ++i) mesh.layers[i].weight = from.layers[i].weight;
    mesh.evaluateAll();
    mesh.recomputeAllNormals();
}

std::string carryLayersNote(const Mesh& source, Mesh& dst, bool keep, const std::function<bool()>& stop) {
    if (!hasSculptLayers(source)) return {};
    const size_t n = source.layers.size();
    const std::string layers = std::to_string(n) + (n == 1 ? " sculpt layer" : " sculpt layers");
    if (!keep) return "; " + layers + " baked into the shape (keep_layers=false)";
    return transferSculptLayers(source, dst, stop) ? "; " + layers + " kept"
                                                    : "; " + layers + " could not be kept: undo brings them back";
}

} // namespace sf
