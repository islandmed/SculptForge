// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/ScreenSculptRay.h"

#include "core/ThreadPool.h"

#include <vector>

namespace sf {

// First form, to build against: every point through every dab and a whole tree of its own. Exact, far too slow and too big for a heavy model.
struct MeshRay::State {
    const Mesh* start = nullptr;
    const BVH* tree = nullptr;
    ScreenSculpt::Weight weight;
    Mesh bent; // from the first add()
    BVH own;
    std::vector<float> notes;
    bool any = false, stale = false;
};

MeshRay::MeshRay() = default;
MeshRay::~MeshRay() = default;

void MeshRay::begin(const Mesh& start, const BVH& tree, const ScreenSculpt::Weight& weight) {
    s_ = std::make_unique<State>();
    s_->start = &start, s_->tree = &tree, s_->weight = weight;
}

void MeshRay::add(const ScreenSculpt::OnMesh& dab) {
    if (!s_) return;
    State& s = *s_;
    const Mesh& was = *s.start;
    if (!s.any) s.bent = was, s.own.build(s.bent), s.notes.assign(was.vertexCount(), 0.0f), s.any = true;
    const bool carries = dab.rule && dab.rule->normals && s.bent.normals.size() == s.bent.positions.size();
    poolFor(was.vertexCount(), [&](size_t from, size_t to) {
        for (size_t i = from; i < to; ++i) {
            const uint32_t v = uint32_t(i);
            ScreenSculpt::Point p;
            p.x = s.bent.positions[i], p.from = was.positions[i], p.index = v, p.note = s.notes[i];
            if (s.bent.normals.size() == s.bent.positions.size()) p.normal = s.bent.normals[i];
            if (s.weight) p.weight = s.weight(v);
            if (!(p.weight > 0.0f) || !dab.take(p, carries)) continue;
            s.bent.positions[i] = p.x, s.notes[i] = p.note;
            if (carries) s.bent.normals[i] = p.normal;
        }
    });
    s.stale = true;
}

bool MeshRay::cast(const glm::vec3& from, const glm::vec3& way, RayHit& hit, bool frontOnly) {
    if (!s_) return false;
    State& s = *s_;
    if (!s.any) return s.tree->raycast(*s.start, from, way, hit, frontOnly);
    if (s.stale) s.own.refitAll(s.bent), s.stale = false;
    return s.own.raycast(s.bent, from, way, hit, frontOnly);
}

bool MeshRay::ready() const { return s_ != nullptr; }
void MeshRay::end() { s_.reset(); }

} // namespace sf
