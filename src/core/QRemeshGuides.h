// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// QRemesh Guides (QRemesh Guides brush): curves drawn on the surface that QRemesh's edge loops
// follow, around the eyes, the mouth, a joint. Each Part keeps its own (Document::qremeshGuides while it is
// active, Part::qremeshGuides otherwise) and projects save them ("qremesh_guides" in a Part's manifest
// entry, so older versions ignore them and older projects open without any).
//
// QRemesh (core/QRemesh.cpp) uses them twice: the cross field turns to follow every curve, with a falloff
// over a few quads that Guide Strength widens, and the quad lattice gets a line along each curve, so one edge
// loop runs right on it.
#pragma once

#include "core/Json.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <string>
#include <vector>

namespace sf {

class BVH;
class CommandRegistry;
class Mesh;
struct Document;
struct Symmetry;

struct QRemeshGuide {
    std::vector<glm::vec3> points; // on the surface, in the Part's space, evenly spaced
    bool closed = false;           // a loop: the last point joins the first
    uint32_t stroke = 0;           // guides drawn together (a curve and its mirror) share a stroke number
    bool fold = false;             // a Fold guide (cloth folds form along it), not a Quad Remesh guide
};

// The Part's Fold guides (the curves the Cloth brush and Drape pull folds along) share this storage and drawing
// with the Quad Remesh Guides; `fold` tells them apart. Quad Remesh uses only the others.
std::vector<QRemeshGuide> remeshGuides(const std::vector<QRemeshGuide>& guides);
size_t foldGuideCount(const std::vector<QRemeshGuide>& guides);
// The Fold guides' curves for the cloth solver (a loop repeats its first point).
std::vector<std::vector<glm::vec3>> foldGuideLines(const std::vector<QRemeshGuide>& guides);

// How far (on average) a guide may be from its image across the planes `m` flips (a Sculptor::mirrors entry) and still count
// as its own mirror image. A curve that lies about as much on one side as on the other (a loop round the mouth) gets the
// slack of a hand; one beside the plane (down the side of the nose) must really lie on it. `size`: the Part's.
float guideMirrorTolerance(const QRemeshGuide& guide, const glm::vec3& m, float size);

// Turns a drawn path (points on or near the surface) into guides: the path is resampled every `step` (<= 0:
// 0.5% of the Part's size, finer for a short path), snapped onto the surface, closed when it ends near where it started
// (`closeNear`: within a tenth of its length; else only right on its start), and copied
// across each mirror plane of `symmetry` (planes through the world's centre, as the brushes mirror). Appends to
// `guides` with a new stroke number; returns how many guides were added (0: the path was too short). `fold`: Fold guides.
int addQRemeshGuide(std::vector<QRemeshGuide>& guides, const Mesh& mesh, const BVH& bvh,
                    const std::vector<glm::vec3>& path, const Symmetry& symmetry, float step = 0.0f, bool fold = false,
                    bool closeNear = true);
// Removes the guides of the last stroke of that kind (Fold guides or the others); false when there are none.
bool deleteLastQRemeshGuide(std::vector<QRemeshGuide>& guides, bool fold = false);
// Total length of the guides (for the status line).
float qremeshGuideLength(const std::vector<QRemeshGuide>& guides);

// Projects: [{"closed": bool, "stroke": n, "points": [x, y, z, x, y, z, ...]}, ...]. Bad entries are skipped.
Json qremeshGuidesToJson(const std::vector<QRemeshGuide>& guides);
std::vector<QRemeshGuide> qremeshGuidesFromJson(const Json& json);

// qremesh_guide, qremesh_guide_ring (core/RingGuides.h), qremesh_guide_delete_last, qremesh_guides_clear, qremesh_guides_info, and the same for Fold guides:
// fold_guide, fold_guide_delete_last, fold_guides_clear, fold_guides_info.
void registerQRemeshGuideCommands(CommandRegistry& registry);

} // namespace sf
