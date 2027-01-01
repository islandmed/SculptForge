// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Changing Quad Remesh Guides (and Fold guides) after they were drawn, core/QRemeshGuides.h:
//
//   dragGuide           pulls a point of a guide over the surface; the rest follows as far as the falloff reaches
//   relaxGuide          smooths the shakes out of a stretch of a guide
//   guideToHardEdges    moves guides onto the hard edges beside them, which a hand can't follow exactly
//   eraseGuides         rubs out the stretches within a radius of a point, cutting guides in pieces
//   joinGuides          makes one curve of guides whose ends meet, and a loop of one whose own ends do
//
// The app side is src/app/PanelRetopo.cpp (Ctrl+drag, Snap to Edges, Push to Edges).
#pragma once

#include <glm/glm.hpp>

#include <vector>

namespace sf {

class BVH;
class CommandRegistry;
class Mesh;
struct QRemeshGuide;
struct Symmetry;

// How far each point of the guide follows when its point `at` is pulled (1: all the way, 0: not at all), by the distance
// along the curve. `falloff` 0 .. 1: near 0 only the points beside it, a V; 0.5 fades out at the far end of the curve; 1
// moves the whole guide alike.
std::vector<float> guideFalloff(const QRemeshGuide& guide, size_t at, float falloff);

// Pulls point `at` of guides[which] by `move`, over the surface. Always from the guides as they are given, so a drag calls
// it with the ones it began with. A mirror image of the guide across a plane of `symmetry` moves as well, and a guide that
// is its own mirror image stays so. `changed` (optional) lists the guides that moved. Their other points stay where they were.
std::vector<QRemeshGuide> dragGuide(const std::vector<QRemeshGuide>& guides, const Mesh& mesh, const BVH& bvh, size_t which, size_t at,
                                    const glm::vec3& move, float falloff, const Symmetry& symmetry,
                                    std::vector<size_t>* changed = nullptr);

// Moves the guide's points sideways onto the hard edges (ridges and creases, sharp or bevelled) within `reach` of them along
// the surface. The whole curve is fitted at once, so it stays on one edge rather than hopping between two. Stretches with no
// edge near stay as they are. `degrees`: how much the surface must turn at an edge (90: a box's), measured over a strip
// never narrower than the triangles, so those of a bumpy surface are not edges. On a sharp edge the points lie exactly;
// along a soft crease the line runs smoothly. Returns how many points now lie on an edge.
int guideToHardEdges(QRemeshGuide& guide, const Mesh& mesh, const BVH& bvh, float reach, float degrees = 30.0f);

// Smooths guides[which] about its point `at`, as far along it as the falloff reaches (guideFalloff), `passes` times. The
// ends of an open guide stay. Mirror images as dragGuide.
std::vector<QRemeshGuide> relaxGuide(const std::vector<QRemeshGuide>& guides, const Mesh& mesh, const BVH& bvh, size_t which, size_t at,
                                     float falloff, int passes, const Symmetry& symmetry, std::vector<size_t>* changed = nullptr);

// Rubs out what lies within `radius` of `at` (and of its mirror images across `symmetry`) of the guides of the kind `fold`. A
// loop becomes an open curve, a curve two; scraps shorter than `radius` go too. The cut is clean at the radius and the other
// points stay as they are. Pieces get stroke numbers of their own (a piece and its mirror image the same), so each can be
// deleted by itself. Returns how many guides were cut or removed.
int eraseGuides(std::vector<QRemeshGuide>& guides, const glm::vec3& at, float radius, const Symmetry& symmetry, bool fold = false);

// Joins guides end to end where an end of one of `which` comes within `reach` of an end of another open guide of its kind,
// and closes one whose own ends come that near. A joined curve takes the place and the stroke number of the one in `which`.
// Returns how many ends were joined (indices into `guides` change when that isn't 0).
// `ends`: which ends of those in `which` may join (their others are left alone however near they lie to something).
constexpr int kGuideStart = 1, kGuideEnd = 2;
int joinGuides(std::vector<QRemeshGuide>& guides, const Mesh& mesh, const BVH& bvh, std::vector<size_t> which, float reach,
               int ends = kGuideStart | kGuideEnd);

// Brings the last point (or the first) of an open guide to `to`, its last stretch bending there without a kink.
void leadGuideEnd(QRemeshGuide& guide, const Mesh& mesh, const BVH& bvh, bool last, const glm::vec3& to);

// qremesh_guide_drag, qremesh_guides_to_edges, qremesh_guides_join.
void registerGuideEditCommands(CommandRegistry& registry);

} // namespace sf
