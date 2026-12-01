// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Blend across Parts (see PartBlend.h): the field of the other Parts' surfaces and Smooth's fillet onto it.

#include "core/PartBlend.h"

#include "core/Document.h"
#include "core/Sculpt.h"

#include <glm/gtc/matrix_inverse.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace sf {

namespace {

AABB transformedBounds(const AABB& local, const glm::mat4& m) {
    AABB b;
    for (int c = 0; c < 8; ++c)
        b.expand(glm::vec3(m * glm::vec4(c & 1 ? local.max.x : local.min.x, c & 2 ? local.max.y : local.min.y,
                                         c & 4 ? local.max.z : local.min.z, 1.0f)));
    return b;
}

bool overlaps(const AABB& a, const AABB& b) {
    return a.min.x <= b.max.x && b.min.x <= a.max.x && a.min.y <= b.max.y && b.min.y <= a.max.y && a.min.z <= b.max.z &&
           b.min.z <= a.max.z;
}

void appendMatrix(std::string& key, const glm::mat4& m) {
    char buf[32];
    for (int c = 0; c < 4; ++c)
        for (int r = 0; r < 4; ++r) {
            std::snprintf(buf, sizeof buf, ",%a", double(m[c][r]));
            key += buf;
        }
}

} // namespace

std::shared_ptr<const PartBlendField> partBlendField(const Document& doc, std::shared_ptr<const PartBlendField> cached) {
    AABB mine = doc.mesh.bounds();
    if (!mine.valid()) return nullptr;
    const glm::vec3 pad(0.05f * glm::length(mine.extent()));
    mine.min -= pad, mine.max += pad;
    const glm::mat4 toActive = glm::inverse(doc.activePartInfo().transform);
    std::string key;
    appendMatrix(key, toActive);
    std::vector<int> picked;
    for (int i = 0; i < doc.partCount(); ++i) {
        const Part& part = doc.parts[size_t(i)];
        const Mesh& m = doc.partMesh(i);
        if (i == doc.activePart || doc.checkedOut(i) || !part.visible || m.triangleCount() == 0) continue;
        if (!overlaps(mine, transformedBounds(m.bounds(), toActive * part.transform))) continue;
        picked.push_back(i);
        key += "|" + std::to_string(part.id) + ":" + std::to_string(doc.meshKey(i)) + ":" +
               std::to_string(doc.partUndo(i).revision()) + ":" + std::to_string(m.vertexCount()) + ":" +
               std::to_string(m.triangleCount());
        appendMatrix(key, part.transform);
    }
    if (picked.empty()) return nullptr;
    if (cached && cached->key == key) return cached;
    auto field = std::make_shared<PartBlendField>();
    field->key = std::move(key);
    std::vector<glm::vec3> positions;
    std::vector<glm::uvec3> triangles;
    for (int i : picked) {
        const Mesh& m = doc.partMesh(i);
        const glm::mat4 place = toActive * doc.parts[size_t(i)].transform;
        const glm::mat3 turn = glm::inverseTranspose(glm::mat3(place));
        const uint32_t base = uint32_t(positions.size());
        for (size_t v = 0; v < m.vertexCount(); ++v) {
            positions.push_back(glm::vec3(place * glm::vec4(m.positions[v], 1.0f)));
            const glm::vec3 n = v < m.normals.size() ? turn * m.normals[v] : glm::vec3(0.0f);
            const float len = glm::length(n);
            field->normals.push_back(len > 0.0f ? n / len : glm::vec3(0.0f));
        }
        for (uint32_t t = 0; t < m.triangleCount(); ++t)
            if (!m.triangleHidden(t)) triangles.push_back(m.triangles[t] + glm::uvec3(base));
    }
    if (triangles.empty()) return nullptr;
    field->surface.build(std::move(positions), std::move(triangles));
    return field;
}

bool partBlendDistance(const PartBlendField& field, const glm::vec3& p, float maxDistance, float& distance, glm::vec3& normal) {
    SurfaceHit hit;
    if (field.surface.empty() || !field.surface.closestPoint(p, maxDistance, hit)) return false;
    const glm::uvec3 t = field.surface.triangles()[hit.prim];
    glm::vec3 n = hit.bary.x * field.normals[t.x] + hit.bary.y * field.normals[t.y] + hit.bary.z * field.normals[t.z];
    if (glm::dot(n, n) < 1e-12f) n = field.surface.faceNormal(hit.prim);
    if (glm::dot(n, n) < 1e-12f) return false;
    normal = glm::normalize(n);
    distance = glm::dot(p - hit.position, normal) >= 0.0f ? hit.distance : -hit.distance;
    return true;
}

// In the plane across the seam: O the seam point, u along the active surface away from the seam, na its normal; the other
// surface leaves O along w = -c u + sin(g) na (g the angle between the normals, c its cosine). The fillet is the circle
// of radius R = L cot(g / 2) tangent to both at L from O. A point s from O (s = d / sin g) goes to the circle's point
// a = (1 - s / L) kTurn g of the way round from the active side, (L - R sin a) u + R (1 - cos a) na: the arc turns three
// quarters of the way to the other surface, so the two meet at a quarter of the old angle along a clean line (turned all
// the way, they met nearly tangent and crossed along a ragged one). Past the seam (s < 0, inside the other Part) the
// sheet carries on from the arc's end along its tangent, into the other Part, easing back to where it was by the band's
// end: it never folds back at the arc's end (a fold there turned the end's normals over), never runs over the surface
// behind it (that made the Part cross itself, and a later merge refused it), and none of it shows.
bool partBlendTarget(const glm::vec3& p, const glm::vec3& na, float d, const glm::vec3& nb, float width, glm::vec3& target) {
    constexpr float kTurn = 0.75f;
    const float L = width;
    const float c = std::clamp(glm::dot(na, nb), -1.0f, 1.0f);
    const float sinG = std::sqrt(std::max(0.0f, 1.0f - c * c));
    if (!(L > 0.0f) || !std::isfinite(d) || sinG < 0.05f) return false;
    const float s = d / sinG;
    if (!(std::abs(s) < L)) return false;
    const glm::vec3 u = (nb - c * na) / sinG;
    const glm::vec3 o = p - s * u;
    const float g = std::acos(c), r = L / std::tan(0.5f * g);
    auto arc = [&](float a) { return o + (L - r * std::sin(a)) * u + r * (1.0f - std::cos(a)) * na; };
    if (s >= 0.0f) {
        target = arc((1.0f - s / L) * kTurn * g);
    } else {
        const float end = kTurn * g;
        const glm::vec3 along = -std::cos(end) * u + std::sin(end) * na; // (the arc's direction at its end)
        const float f = (s / L) * (s / L); // (0 at the seam, 1 where the band ends and nothing moves: back where it was by then)
        target = (arc(end) + along * (-s * r * end / L)) * (1.0f - f) + p * f;
    }
    return std::isfinite(target.x + target.y + target.z);
}

std::vector<int> partsTouching(Document& doc, const glm::vec3& center, float radius) {
    std::vector<int> out;
    std::vector<uint32_t> tris;
    for (int i = 0; i < doc.partCount(); ++i) {
        const Part& part = doc.parts[size_t(i)];
        if (i == doc.activePart || doc.checkedOut(i) || !part.visible || doc.partMesh(i).triangleCount() == 0) continue;
        const glm::mat4 toLocal = glm::inverse(part.transform);
        const glm::mat3 l(toLocal);
        const float r = radius * std::max({glm::length(l[0]), glm::length(l[1]), glm::length(l[2])});
        const glm::vec3 c = glm::vec3(toLocal * glm::vec4(center, 1.0f));
        const Mesh& m = doc.partMesh(i);
        doc.partBvh(i).queryTriangles(m, c, r, tris);
        for (uint32_t t : tris) {
            if (m.triangleHidden(t)) continue;
            glm::vec3 bary;
            const glm::uvec3 tri = m.triangles[t];
            if (glm::distance(closestPointOnTriangle(c, m.positions[tri.x], m.positions[tri.y], m.positions[tri.z], bary), c) <= r) {
                out.push_back(i);
                break;
            }
        }
    }
    return out;
}

void Sculptor::blendDab(Mesh& mesh, BVH& bvh, const DabParams& p, Symmetry sym) {
    const PartBlendField& field = *partBlend;
    const float k = partBlendWidth(p.radius);
    const float strength = std::clamp(p.strength * std::clamp(p.pressure, 0.0f, 1.0f), 0.0f, 1.0f);
    if (!(k > 0.0f) || strength <= 0.0f || mesh.normals.size() != mesh.vertexCount()) return;
    std::unordered_map<uint32_t, float> weight; // (each vertex once: the strongest copy's falloff)
    std::vector<uint32_t> verts;
    for (const SymCopy& m : copies(sym)) {
        const glm::vec3 c = m.point(p.center);
        brushVertices(mesh, bvh, c, p.radius, verts);
        for (uint32_t v : verts) {
            const float w = brushFalloff(glm::distance(mesh.positions[v], c), p.radius, p.focal);
            if (w > 0.0f) weight[v] = std::max(weight[v], w);
        }
    }
    std::vector<std::pair<uint32_t, float>> list(weight.begin(), weight.end());
    std::sort(list.begin(), list.end());
    std::vector<uint32_t> moved;
    std::vector<glm::vec3> deltas;
    for (const auto& [v, w] : list) {
        auto it = blendTargets_.find(v);
        if (it == blendTargets_.end()) { // where this stroke first found it: the place it aims at, for the whole stroke
            const glm::vec3 at = mesh.positions[v], n = mesh.normals[v];
            float d = 0.0f;
            glm::vec3 other(0.0f), target(0.0f);
            const bool moves = partBlendDistance(field, at, k, d, other) && partBlendTarget(at, n, d, other, k, target);
            it = blendTargets_.emplace(v, moves ? glm::vec4(target, 1.0f) : glm::vec4(0.0f)).first;
        }
        if (it->second.w == 0.0f) continue;
        const glm::vec3 delta = (glm::vec3(it->second) - mesh.positions[v]) * std::min(1.0f, 2.0f * strength * w);
        if (!(glm::dot(delta, delta) > 0.0f) || !std::isfinite(delta.x + delta.y + delta.z)) continue;
        moved.push_back(v);
        deltas.push_back(delta);
    }
    moveVertices(mesh, bvh, moved, deltas);
}

} // namespace sf
