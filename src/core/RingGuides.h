// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Ring guides: Quad Remesh Guides that wrap all the way round a limb (an arm, a leg, a finger, a horn), also where
// the camera can't see. A ring is the cross-section of the surface with a plane, walked triangle to triangle from
// the point picked, so it stays on that limb and never jumps to another one the plane also cuts.
//
//   ringThrough   the cross-section with a given plane (a stroke across the limb gives the plane)
//   ringAround    the ring square to the limb at a point: the direction of the limb is found from the surface
//   ringTipped    a ring tipped towards the viewer or away, its near edge moved along the limb
//   ringsAlong    evenly spaced rings along a path drawn down the limb
//
// The app side is src/app/PanelRetopo.cpp (Wrap Rings), the command qremesh_guide_ring (QRemeshGuides.cpp).
#pragma once

#include <glm/glm.hpp>

#include <cstdint>
#include <vector>

namespace sf {

class BVH;
class Mesh;
struct QRemeshGuide;
struct Symmetry;

struct SurfaceRing {
    std::vector<glm::vec3> points; // in order round the limb; the last joins the first
    glm::vec3 normal{0.0f};        // of the ring's plane: the direction of the limb
    glm::vec3 centre{0.0f};
    float length = 0.0f; // all the way round
};

constexpr int kMaxRings = 64; // ringsAlong makes at most this many

// The ring where the plane through `at` (a point on or near the surface) with `normal` cuts the surface. False when
// the cut doesn't close (it runs into a hole) or there is no surface at `at`.
bool ringThrough(const Mesh& mesh, const BVH& bvh, const glm::vec3& at, const glm::vec3& normal, SurfaceRing& out);

// The ring through `at` square to the limb: of the planes that hold the surface normal there, the one with the
// shortest way round, then turned square to the line through the centres of the cross-sections beside it.
bool ringAround(const Mesh& mesh, const BVH& bvh, const glm::vec3& at, SurfaceRing& out);

// `ring` tipped about the line through its centre that runs across the view: its edge nearest the viewer moves by `along`
// in the direction of ring.normal and the far edge the other way, as if the near edge were dragged. `view` is the
// direction looked in. At most 75 degrees. False when the cut doesn't close, or the view runs down the limb.
bool ringTipped(const Mesh& mesh, const BVH& bvh, const SurfaceRing& ring, const glm::vec3& view, float along, SurfaceRing& out);

// `count` rings evenly spaced along `path` (points on the surface, down the limb), the first at its start and the last
// at its end (one ring: in the middle). Neighbours even out each other's tilt, so muscles don't make them wobble.
// Places where no ring closes are left out.
std::vector<SurfaceRing> ringsAlong(const Mesh& mesh, const BVH& bvh, const std::vector<glm::vec3>& path, int count);

// Adds the rings as closed guides, mirrored as drawn curves are, all with one stroke number (Delete Last and
// Alt+click take the whole row). Returns how many guides were added.
int addRingGuides(std::vector<QRemeshGuide>& guides, const Mesh& mesh, const BVH& bvh, const std::vector<SurfaceRing>& rings,
                  const Symmetry& symmetry);

} // namespace sf
