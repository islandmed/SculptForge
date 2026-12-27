// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Where the dabs of a stroke on the picture go: today's own pick (DabPick.h: the search beside an outline, the filter on the distance, the size from the hit), asked of the
// mesh as the stroke's dabs so far leave it (core/ScreenSculptRay.h). So a stroke gets the places the brush on the mesh would get, and a stroke done again those of the
// one that waited. No window and no GL.
#pragma once

#include "app/DabPick.h"
#include "core/ScreenSculpt.h"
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
    PicturePick(const PicturePickFrom& from, const Mesh& mesh, const BVH& tree, const ScreenSculpt::Weight& weight = {}) : from_(from), mesh_(&mesh), was_(now()) { ray_.begin(mesh, tree, weight); }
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

private:
    // Its places in memory and its marks: whoever changes a mesh moves one of them.
    using Marks = std::tuple<const void*, size_t, const void*, size_t, uint64_t, size_t, size_t, bool>;
    Marks now() const {
        const Mesh& m = *mesh_;
        return {m.positions.data(), m.positions.size(), m.triangles.data(), m.triangles.size(), m.changeStamp, size_t(m.dirtyBegin), size_t(m.dirtyEnd), m.topologyDirty};
    }
    PicturePickFrom from_;
    const Mesh* mesh_;
    Marks was_;
    MeshRay ray_;
};

} // namespace sf
