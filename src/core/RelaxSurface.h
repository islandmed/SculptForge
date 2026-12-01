// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Relax that keeps the shape (a member's ask: clean up pinched, stretched topology after sculpting without losing the form or
// the detail). A relax step slides each vertex toward the middle of its neighbours along the surface; on a curved or grooved
// surface that slide leaves the surface a little (the straight line between neighbours cuts across a groove), so it is
// followed by a snap: the vertex goes back to the closest point of a reference surface. Two references:
//   * the surface as it was when the stroke (or the Part's Relax step) started: the vertices end up evenly spaced on the
//     same surface, so the shape and its grooves stay;
//   * a stored shape (Tool > Reshape > Store Shape, the selection set "Relax Shape"): the closest point of its SURFACE, not
//     the vertex's old place (Morph to Set would move each vertex back to where it was, undoing the relax). It follows the
//     stored shape's surface wherever the sculpt has moved from it.
// The brush (BrushType::RelaxSurface, core/Sculpt.cpp) builds the reference for the brush region only, per dab.
#pragma once

#include "core/Mesh.h"
#include "core/SurfaceQuery.h"

#include <algorithm>
#include <cstdint>
#include <functional>
#include <memory>
#include <span>
#include <string>
#include <vector>

namespace sf {

struct Document;
struct SelectionSet;

// The triangles around a set of vertices as a closest-point surface, each corner where `at(v)` puts it.
class LocalSurface {
public:
    void build(const Mesh& mesh, std::span<const uint32_t> verts, const std::function<glm::vec3(uint32_t)>& at);
    // The closest point of the surface within `maxDistance` of `p`; false when none.
    // `facing` (optional): only triangles that face the way it says count (the far wall of a groove does not).
    bool closest(const glm::vec3& p, float maxDistance, glm::vec3& out, const FacingFilter* facing = nullptr) const;
    // Where the line through `p` along `dir` meets the surface within `reach` either way: the height a vertex is off it. (Not the
    // closest point: on a steep wall that is sideways as well, and a vertex pulled by its vertical share alone lands below the wall.)
    bool along(const glm::vec3& p, const glm::vec3& dir, float reach, glm::vec3& out) const;
    bool empty() const { return bvh_.empty(); }
    size_t triangles() const { return count_; }

private:
    TriangleBVH bvh_;
    size_t count_ = 0;
    std::vector<uint32_t> slot_;      // vertex -> local index (~0u: none), reset after each build
    std::vector<uint32_t> used_;      // the vertices given a slot
    std::vector<uint64_t> seen_;      // a bit per triangle: already taken
    std::vector<uint32_t> taken_;
};

// How free a vertex is to slide: 1 on a smooth patch, 0 on a crease. `minDot` is the smallest dot of its normal with its
// neighbours'. A groove's bottom and a ridge's edge are lines of vertices the surface turns on: slid off the line they
// would round the groove (a V lost 4% of its depth), so they stay and the ones around them even out.
inline float relaxFreedom(float minDot) {
    const float t = std::clamp((minDot - 0.866f) / (0.985f - 0.866f), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

inline constexpr const char* kRelaxShapeName = "Relax Shape";
// The Part's stored Relax shape at the mesh's level (positions per vertex); false when there is none or it doesn't fit.
bool relaxShapeAt(const Mesh& mesh, std::vector<glm::vec3>& out);
bool hasRelaxShape(const Mesh& mesh);
// The set the stored shape is (null: none), to tell a changed one from the last.
std::shared_ptr<const SelectionSet> relaxShapeSet(const Mesh& mesh);

// Stores the Part's shape for Relax (replaces the old one) / deletes it; one undo step each (core/SelectionSets.cpp).
bool storeRelaxShape(Document& doc, std::string& message);
bool deleteRelaxShape(Document& doc, std::string& message);

} // namespace sf
