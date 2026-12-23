// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Blend across Parts (the Brush palette's switch, draw.blend_parts; off by default): an appended Part and the one it
// overlaps become one form under Smooth and Dynamic strokes.
//   - Dynamic on: the stroke's start merges the shown Parts its brush touches, and that cross the active Part, into it
//     (blendPartsIntoActive below: their exact Union as a new Part, the sources hidden, one undo step), so the
//     remeshing and Smooth then work across the seam.
//   - Dynamic off: Smooth leaves the Parts apart and fillets the active Part onto the others. Near the seam (where the
//     surfaces cross), each vertex of the active Part is placed on a round fillet in the corner between the two surfaces,
//     from the active surface at the blend width (half the brush radius) away from the seam, turning three quarters of
//     the way to the other Part's surface: the crease becomes a curve that meets the other Part at a quarter of the angle.
//     Past the seam, inside the other Part, the active surface carries on from the fillet into it, so none of it shows.
//     The fillet fades out where the other surface is no plane (a cube's edges and corners): neighbouring vertices there
//     would find different faces and tear apart.
//     Each vertex aims at the place worked out from where the stroke first found it, so dabs going over it again settle
//     there instead of building up.
#pragma once

#include "core/Commands.h"
#include "core/SurfaceQuery.h"

#include <memory>
#include <string>
#include <vector>

namespace sf {

class Document;

// The surfaces the active Part blends onto: the shown Parts other than it (and its linked copies) whose bounds come near
// its own, in the active Part's space, with their vertex normals.
struct PartBlendField {
    TriangleBVH surface;
    std::vector<glm::vec3> normals; // per vertex of surface.positions()
    std::string key;                // what it was built from (partBlendField reuses a field whose key still matches)
};

// The field for the active Part, or null when no other shown Part comes near it. `cached` is returned as is while the
// Parts, their meshes and their places are unchanged (a stroke's start costs nothing then).
std::shared_ptr<const PartBlendField> partBlendField(const Document& doc, std::shared_ptr<const PartBlendField> cached = {});

// The signed distance from `p` to the field's surface (positive outside), and the surface's outward normal at the
// closest point, when that is within `maxDistance`. `flat` (optional): how much that surface is a plane there, 1 on a
// flat face fading to 0 where its smooth normal turns more than 25 degrees from the face's (an edge or a corner).
bool partBlendDistance(const PartBlendField& field, const glm::vec3& p, float maxDistance, float& distance, glm::vec3& normal,
                       float* flat = nullptr);

// Where a point `p` of the active surface (normal `na`) goes on the fillet of width `width` (measured along the active
// surface from the seam): `d` is its signed distance from the other surface, `nb` that surface's outward normal there.
// The two surfaces are taken as planes there. False when it stays: farther than `width` from the seam on either side, or
// where the surfaces are nearly parallel.
bool partBlendTarget(const glm::vec3& p, const glm::vec3& na, float d, const glm::vec3& nb, float width, glm::vec3& target);

// The blend width for a brush of world radius `radius`.
inline float partBlendWidth(float radius) { return 0.5f * radius; }

// The shown Parts, other than the active one and its linked copies, with surface within `radius` of the scene point
// `center` (what a Dynamic stroke starting there merges).
std::vector<int> partsTouching(Document& doc, const glm::vec3& center, float radius);

// With Dynamic on: the exact Union of the active Part and those of `others` that cross it, as a new Part named after the
// active one, made active, the sources hidden (one undo step: "Blend Parts", as Boolean Union makes its Part). Refused,
// with nothing changed, when the active Part has micro detail, layers, hidden faces or a mask (the Union keeps none of
// them), or none of `others` crosses it; one of `others` with any of them is left out.
CommandResult blendPartsIntoActive(Document& doc, const std::vector<int>& others);

} // namespace sf
