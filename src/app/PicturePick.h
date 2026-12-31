// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Where the dabs of a stroke on the picture go: today's own pick (DabPick.h: the search beside an outline, the filter on the distance, the size from the hit), asked of the
// mesh as the stroke's dabs so far leave it (core/ScreenSculptRay.h). So a stroke gets the places the brush on the mesh would get, and a stroke done again those of the
// one that waited. No window and no GL.
#pragma once

#include "app/DabPick.h"
#include "core/Micro.h"
#include "core/ScreenSculpt.h"
#include "core/ScreenSculptAhead.h"
#include "core/ScreenSculptRay.h"

#include <tuple>

namespace sf {

// The view and the brush at the press; what a dab brings itself (place, size, pressure) is the dab's.
struct PicturePickFrom {
    DabPickFrom pick;    // camera, canvas, worldRadius, culling
    float scale = 1.0f;  // the picture's pixels in one of the canvas
    PickSmoother filter; // as the brush on the mesh has it, at its beginning
};

class PicturePick : public ScreenSculpt::Picker {
public:
    // `mesh` and `tree` as they are before the stroke: borrowed. Nobody may change them while this lives; if somebody does, holds() says so before they are looked at (of a mesh that had no marks waiting: lend no other).
    PicturePick(const PicturePickFrom& from, const Mesh& mesh, const BVH& tree, const ScreenSculpt::Weight& weight = {}, const ScreenSculpt::Weight& atReach = {}, const ScreenSculpt::Weight& imageWeight = {}, const ScreenSculpt::Weight& imageAtReach = {}) : from_(from), mesh_(&mesh), tree_(&tree), was_(now()), weighs_(weight || atReach || imageWeight || imageAtReach) { ray_.begin(mesh, tree, weight, atReach, imageWeight, imageAtReach); }
    bool holds() const override { return now() == was_; }
    bool pick(const ScreenSculpt::Dab& d, bool shown, ScreenSculpt::Picked& out) override {
        DabPickFrom f = from_.pick;
        const float full = std::max(d.full, d.radius);
        if (!(full > 0.0f) || !(from_.scale > 0.0f)) return false;
        f.x = f.canvas.x + d.x / from_.scale, f.y = f.canvas.y + f.canvas.w - d.y / from_.scale; // (the picture counts from below)
        f.radiusPx = full / from_.scale, f.pressed = d.radius / full;
        PickSmoother once = from_.filter; // (a dab only shown reads it and doesn't feed it)
        DabParams p;
        if (!pickDabAgain(f, [&](const glm::vec3& origin, const glm::vec3& dir, bool front, RayHit& hit) { return ray_.cast(origin, dir, hit, front); }, shown ? &once : &from_.filter, p)) return false;
        out.at = p.center, out.radius = p.radius;
        return true;
    }
    void laid(const ScreenSculpt::OnMesh& dab) override { ray_.add(dab); }
    void mirrored(const SymCopy& copy) override { ray_.mirror(copy); }
    // What has been laid beside the mesh of the dabs so far (MeshRay::laid): between two dabs, any time.
    void ahead(std::shared_ptr<const LayAhead::Seen> seen) { ray_.laid(std::move(seen)); }
    float moved(const glm::vec3& centre, float radius, size_t since = 0) const override { return ray_.moved(centre, radius, since); }
    size_t dabsLaid() const override { return ray_.dabsLaid(); }
    void within(const glm::vec3& centre, float radius, const std::function<bool(uint32_t)>& keep, std::vector<uint32_t>& points, float known = 0.0f) override {
        if (ray_.ready()) return ray_.within(centre, radius, keep, points, MeshRay::kUnopened, known);
        tree_->queryVertices(*mesh_, centre, radius, points);
        std::erase_if(points, [&](uint32_t v) { return !keep(v); });
    }
    Stands point(uint32_t v) override {
        const MeshRay::At& at = ray_.at(v);
        return {at.x, at.normal, at.lean, at.weight, at.otherWeight, at.otherLean};
    }
    glm::vec3 place(uint32_t v) override { return ray_.place(v); }
    void ask(std::span<const uint32_t> points, const glm::vec3& centre, float radius) override { ray_.ask(points, centre, radius); }
    void normals(std::span<const uint32_t> points, glm::vec3* out) override { ray_.normals(points, out); }
    bool weighs() const override { return weighs_; }

private:
    // Its places in memory and its marks, and the tree's: whoever changes a mesh moves one of them.
    using Marks = std::tuple<const void*, size_t, const void*, size_t, uint64_t, size_t, size_t, bool, uint64_t, const void*, uint64_t>;
    Marks now() const {
        const Mesh& m = *mesh_;
        return {m.positions.data(), m.positions.size(), m.triangles.data(), m.triangles.size(), m.changeStamp, size_t(m.dirtyBegin), size_t(m.dirtyEnd), m.topologyDirty, tree_->structureSerial(), // (the ray keeps what it found by the tree's node numbers)
                m.micro.get(), m.micro ? m.micro->revision : 0}; // (a Micro stroke moves heights, not the mesh's points)
    }
    PicturePickFrom from_;
    const Mesh* mesh_;
    const BVH* tree_;
    Marks was_;
    bool weighs_;
    MeshRay ray_;
};

} // namespace sf
