// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Blend across Parts (see PartBlend.h): the field of the other Parts' surfaces and Smooth's fillet onto it.

#include "core/PartBlend.h"

#include "core/Document.h"
#include "core/PartBoolean.h"
#include "core/Parts.h"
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

// A Part's mesh as a Union operand, where it is in the scene (as Boolean Union reads it: shape, face groups, paint, UVs).
BooleanOperand operandOf(const Document& doc, int i) {
    BooleanOperand o;
    Mesh scratch;
    const Mesh& placed = partPlacedMesh(doc, i, scratch);
    o.mesh.positions = placed.positions;
    o.mesh.triangles = placed.triangles;
    o.mesh.facegroups = placed.facegroups;
    o.mesh.colors = placed.colors;
    o.mesh.uvs = placed.uvs;
    o.partId = doc.parts[size_t(i)].id;
    o.name = doc.parts[size_t(i)].name;
    return o;
}

// The merged mesh as a new Part named `name` below the last source, made active, the sources hidden: one undo step in its
// history that takes it away and shows the sources again (as Boolean Union adds its Part, core/PartBoolean.cpp).
CommandResult addMergedPart(Document& doc, Mesh out, size_t count, const std::vector<int>& sources, const std::string& name) {
    const int last = *std::max_element(sources.begin(), sources.end());
    const uint32_t returnTo = doc.activePartInfo().id;
    const uint32_t folder = doc.parts[size_t(last)].folder;
    const int litsphere = doc.parts[size_t(sources.front())].litsphere; // (the Part being smoothed keeps its own material)
    const PartMaterialSet materialSet = doc.parts[size_t(sources.front())].materialSet();
    const size_t triangles = out.triangleCount();
    const int at = doc.addPart(std::move(out), doc.uniquePartName(name), false, last + 1);
    doc.parts[size_t(at)].folder = folder;
    doc.parts[size_t(at)].litsphere = litsphere;
    doc.parts[size_t(at)].setMaterialSet(materialSet);
    auto step = std::make_shared<PartStep>();
    step->id = doc.parts[size_t(at)].id;
    step->at = at;
    step->returnTo = returnTo;
    for (int i : sources) // (all above `at`: their indices didn't move)
        if (doc.parts[size_t(i)].visible) {
            doc.parts[size_t(i)].visible = false;
            step->hid.push_back(doc.parts[size_t(i)].id);
        }
    doc.selectPart(at);
    UndoRecord r;
    r.label = "Blend Parts";
    r.part = std::move(step);
    doc.undo.push(std::move(r));
    doc.modified = true;
    return {true, "Blend Parts: " + std::to_string(count) + " Parts -> " + doc.activePartInfo().name + ", " +
                      std::to_string(triangles) + " triangles (exact)"};
}

} // namespace

std::shared_ptr<const PartBlendField> partBlendField(const Document& doc, std::shared_ptr<const PartBlendField> cached) {
    AABB mine = doc.mesh.bounds();
    if (!mine.valid()) return nullptr;
    const glm::vec3 pad(0.05f * glm::length(mine.extent()));
    mine.min -= pad, mine.max += pad;
    if (!(std::abs(glm::determinant(doc.activePartInfo().transform)) > 1e-12f)) return nullptr; // (a Part scaled to nothing)
    const glm::mat4 toActive = glm::inverse(doc.activePartInfo().transform);
    std::string key;
    appendMatrix(key, toActive);
    std::vector<int> picked;
    for (int i = 0; i < doc.partCount(); ++i) {
        const Part& part = doc.parts[size_t(i)];
        const Mesh& m = doc.partMesh(i);
        if (i == doc.activePart || doc.checkedOut(i) || !part.visible || m.triangleCount() == 0 ||
            !(std::abs(glm::determinant(part.transform)) > 1e-12f))
            continue;
        if (!overlaps(mine, transformedBounds(m.bounds(), toActive * part.transform))) continue;
        picked.push_back(i);
        key += "|" + std::to_string(part.id) + ":" + std::to_string(doc.meshKey(i)) + ":" +
               std::to_string(doc.partUndo(i).revision()) + ":" + std::to_string(m.vertexCount()) + ":" +
               std::to_string(m.triangleCount()) + ":" + std::to_string(std::count(m.hidden.begin(), m.hidden.end(), uint8_t(0))) +
               ":" + std::to_string(reinterpret_cast<uintptr_t>(m.positions.data())); // (hidden faces; and the mesh itself, a new document's too)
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

bool partBlendDistance(const PartBlendField& field, const glm::vec3& p, float maxDistance, float& distance, glm::vec3& normal,
                       float* flat) {
    SurfaceHit hit;
    if (field.surface.empty() || !field.surface.closestPoint(p, maxDistance, hit)) return false;
    const glm::uvec3 t = field.surface.triangles()[hit.prim];
    glm::vec3 n = hit.bary.x * field.normals[t.x] + hit.bary.y * field.normals[t.y] + hit.bary.z * field.normals[t.z];
    if (!(glm::dot(n, n) >= 1e-12f)) return false; // (no normal there, or not a number)
    normal = glm::normalize(n);
    distance = glm::dot(p - hit.position, normal) >= 0.0f ? hit.distance : -hit.distance;
    if (flat) {
        const glm::vec3 face = field.surface.faceNormal(hit.prim);
        // (abs: a mirrored Part's triangles wind the other way, its face normals point in)
        const float c = glm::dot(face, face) > 0.0f ? std::abs(glm::dot(glm::normalize(face), normal)) : 0.0f;
        constexpr float kEdge = 0.9063f, kFlat = 0.9903f; // (cos 25 and cos 8 degrees)
        const float t = std::clamp((c - kEdge) / (kFlat - kEdge), 0.0f, 1.0f);
        *flat = t * t * (3.0f - 2.0f * t);
    }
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
    if (!(L > 0.0f) || !std::isfinite(d) || !(std::abs(glm::dot(na, na) - 1.0f) < 0.1f) || !(sinG >= 0.05f)) return false; // (unit normals only)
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
        if (i == doc.activePart || doc.checkedOut(i) || !part.visible || doc.partMesh(i).triangleCount() == 0 ||
            !(std::abs(glm::determinant(part.transform)) > 1e-12f))
            continue;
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
    // The move the fillet asks of `u` alone, from where this stroke first found it.
    auto rawMove = [&](uint32_t u) -> const std::pair<glm::vec3, glm::vec3>& {
        auto it = blendMoves_.find(u);
        if (it != blendMoves_.end()) return it->second;
        const glm::vec3 at = mesh.positions[u], n = mesh.normals[u];
        float d = 0.0f, flat = 0.0f;
        glm::vec3 other(0.0f), target(0.0f);
        bool moves = partBlendDistance(field, at, k, d, other, &flat) && flat > 0.0f && partBlendTarget(at, n, d, other, k, target);
        if (moves) { // the model takes the other surface as a plane: where it isn't one there, fade the move out
            const float expected = glm::dot(target - at, other) + d; // (the target's distance from that plane)
            float actual = 0.0f;
            glm::vec3 ignored(0.0f);
            if (partBlendDistance(field, target, std::abs(expected) + 2.0f * k, actual, ignored))
                flat *= std::clamp(1.0f - std::abs(actual - expected) / (0.4f * k), 0.0f, 1.0f);
            else
                flat = 0.0f;
            moves = flat > 0.0f;
        }
        return blendMoves_.emplace(u, std::make_pair(at, moves ? (target - at) * flat : glm::vec3(0.0f))).first->second;
    };
    for (const auto& [v, w] : list) {
        auto it = blendTargets_.find(v);
        if (it == blendTargets_.end()) { // its move averaged with its neighbours': next to each other, two vertices that found
            // different faces of the other Part (a cube's edge) would shear apart and fold the triangles between them
            const auto& [at, own] = rawMove(v);
            glm::vec3 sum = own;
            float count = 1.0f;
            for (uint32_t u : mesh.neighbors(v)) {
                sum += rawMove(u).second;
                count += 1.0f;
            }
            const glm::vec3 move = sum / count;
            it = blendTargets_.emplace(v, glm::dot(move, move) > 0.0f ? glm::vec4(at + move, 1.0f) : glm::vec4(0.0f)).first;
        }
        if (it->second.w == 0.0f) continue;
        const glm::vec3 delta = (glm::vec3(it->second) - mesh.positions[v]) * std::min(1.0f, 2.0f * strength * w);
        if (!(glm::dot(delta, delta) > 0.0f) || !std::isfinite(delta.x + delta.y + delta.z)) continue;
        moved.push_back(v);
        deltas.push_back(delta);
    }
    moveVertices(mesh, bvh, moved, deltas);
}

CommandResult blendPartsIntoActive(Document& doc, const std::vector<int>& others) {
    const std::string name = doc.activePartInfo().name;
    // (the Union keeps none of these: refuse rather than drop them unasked)
    const char* why = doc.mesh.micro                ? "has micro detail"
                      : !doc.mesh.layers.empty()    ? "has sculpt layers"
                      : doc.mesh.hasHidden()        ? "has hidden faces"
                      : doc.mesh.hasMask()          ? "has a mask"
                                                    : nullptr;
    if (why) return {false, "Blend across Parts: " + name + " " + why + ", so it isn't merged"};
    BooleanSceneOptions options;
    options.voxelFallback = false; // (a remesh of the whole Part at a stroke's start would be a surprise)
    const BooleanOperand self = operandOf(doc, doc.activePart);
    std::vector<int> crossing;
    std::vector<BooleanOperand> operands{self};
    Mesh out;
    BooleanInfo info;
    std::string error;
    for (int i : others) {
        if (i < 0 || i >= doc.partCount() || i == doc.activePart || doc.checkedOut(i) ||
            std::find(crossing.begin(), crossing.end(), i) != crossing.end())
            continue;
        const Mesh& m = doc.partMesh(i);
        const char* skip = m.micro ? "has micro detail" : !m.layers.empty() ? "has sculpt layers" : m.hasHidden() ? "has hidden faces"
                           : m.hasMask() ? "has a mask" : nullptr;
        if (skip || !m.triangleCount()) { // (nor one whose mask, layers, hidden faces or micro detail the Union would drop)
            if (skip && error.empty()) error = doc.parts[size_t(i)].name + " " + skip + ", so it isn't merged";
            continue;
        }
        BooleanOperand other = operandOf(doc, i);
        Mesh pair;
        BooleanInfo pairInfo;
        std::string pairError;
        if (!combineOperands({self, other}, options, pair, pairError, &pairInfo)) {
            if (error.empty()) error = pairError;
            continue;
        }
        if (pairInfo.cutTriangles == 0) continue; // (touched, but apart or one inside the other: nothing to blend)
        crossing.push_back(i);
        operands.push_back(std::move(other));
        out = std::move(pair);
        info = pairInfo;
    }
    if (crossing.empty())
        return {false, "Blend across Parts: " + (error.empty() ? "no Part under the brush crosses " + name : error)};
    const size_t count = operands.size();
    if (count > 2 && !combineOperands(std::move(operands), options, out, error, &info)) return {false, "Blend across Parts: " + error};
    std::vector<int> sources{doc.activePart};
    sources.insert(sources.end(), crossing.begin(), crossing.end());
    return addMergedPart(doc, std::move(out), count, sources, name);
}

} // namespace sf
