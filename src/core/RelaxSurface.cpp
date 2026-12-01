// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/RelaxSurface.h"

#include "core/SelectionSets.h"

#include <algorithm>

namespace sf {

void LocalSurface::build(const Mesh& mesh, std::span<const uint32_t> verts, const std::function<glm::vec3(uint32_t)>& at) {
    if (slot_.size() != mesh.vertexCount()) slot_.assign(mesh.vertexCount(), ~0u);
    if (seen_.size() != (mesh.triangleCount() + 63) / 64) seen_.assign((mesh.triangleCount() + 63) / 64, 0);
    taken_.clear();
    for (uint32_t v : verts)
        for (uint32_t t : mesh.vertexTriangles(v)) {
            uint64_t& w = seen_[t >> 6];
            if (w >> (t & 63) & 1u) continue;
            w |= uint64_t(1) << (t & 63);
            taken_.push_back(t);
        }
    std::vector<glm::vec3> pos;
    std::vector<glm::uvec3> tris;
    pos.reserve(taken_.size() / 2 + 16);
    tris.reserve(taken_.size());
    used_.clear();
    const auto local = [&](uint32_t c) {
        if (slot_[c] == ~0u) {
            slot_[c] = uint32_t(pos.size());
            pos.push_back(at(c));
            used_.push_back(c);
        }
        return slot_[c];
    };
    for (uint32_t t : taken_) {
        const glm::uvec3 f = mesh.triangles[t];
        tris.push_back(glm::uvec3(local(f.x), local(f.y), local(f.z)));
    }
    for (uint32_t t : taken_) seen_[t >> 6] = 0;
    for (uint32_t c : used_) slot_[c] = ~0u;
    count_ = tris.size();
    if (tris.empty()) {
        bvh_ = TriangleBVH();
        return;
    }
    bvh_.build(std::move(pos), std::move(tris));
}

bool LocalSurface::closest(const glm::vec3& p, float maxDistance, glm::vec3& out, const FacingFilter* facing) const {
    if (bvh_.empty()) return false;
    SurfaceHit hit;
    if (!bvh_.closestPoint(p, maxDistance, hit, facing)) return false;
    out = hit.position;
    return true;
}

bool LocalSurface::along(const glm::vec3& p, const glm::vec3& dir, float reach, glm::vec3& out) const {
    if (bvh_.empty()) return false;
    SurfaceHit hit;
    if (!bvh_.raycast(p + dir * reach, -dir, 2.0f * reach, hit)) return false;
    out = hit.position;
    return true;
}

std::shared_ptr<const SelectionSet> relaxShapeSet(const Mesh& mesh) {
    const SelectionSetList* list = mesh.selectionSets.get();
    const int i = list ? list->find(kRelaxShapeName) : -1;
    if (i < 0 || !list->sets[size_t(i)]->has(kSetMorph)) return nullptr;
    return list->sets[size_t(i)];
}

bool hasRelaxShape(const Mesh& mesh) {
    const auto set = relaxShapeSet(mesh);
    return set && selectionSetFits(mesh, *set);
}

bool relaxShapeAt(const Mesh& mesh, std::vector<glm::vec3>& out) {
    const auto set = relaxShapeSet(mesh);
    if (!set) return false;
    SelectionSetData d;
    std::string error;
    if (!selectionSetAt(mesh, *set, kSetMorph, d, error) || d.positions.size() != mesh.vertexCount()) return false;
    out = std::move(d.positions);
    return true;
}

} // namespace sf
