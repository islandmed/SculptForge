// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Ring round the model: Shift+drag a line across the model with Draw Tube and a plane through that line and the view
// direction slices the model; the closed section it makes becomes the curve (or tube), moved a little outward so it lies on
// the skin, over the back and all the way round. tubeSectionLoop is the slice (testable without a window), tubeRing makes
// the Part, `tube_ring` is the command.
#pragma once

#include "core/Mesh.h"

#include <functional>
#include <string>
#include <vector>

namespace sf {

class CommandRegistry;
struct Document;
struct CommandResult;

struct TubeSection {
    std::vector<glm::vec3> points; // the closed loop (the last joins the first), in scene space, moved `outward` along the surface normal
    int loops = 0;                 // closed loops the plane made in the Part (the one nearest the seed is returned)
    std::string error;             // why there are no points
};

// The section of Part `part` (an index; -1: the active Part) by the plane through `planePoint` with normal `planeNormal`, in scene
// space: the closed loop nearest `seed` (null: the longest one), `outward` scene units out along the surface normal. Hidden faces
// don't count. A section that stays open (a hole in the model) is not a ring: `error` says so.
TubeSection tubeSectionLoop(const Document& doc, int part, const glm::vec3& planePoint, const glm::vec3& planeNormal,
                            const glm::vec3* seed = nullptr, float outward = 0.0f);

// What the drawn line crosses: pick(f, part, hit) says which Part lies under the point a fraction f along the line (false:
// none), asked every `step` of the line's `length` (pixels). Each stretch of one Part is a crossing; with several, the one
// nearest the line's middle. `part` and `hit` (a surface point under it, on the section's loop) are that crossing's.
// False when the line crosses nothing.
bool tubeRingCross(float length, float step, const std::function<bool(float f, int& part, glm::vec3& hit)>& pick, int& part, glm::vec3& hit);

// A drag line on screen to a plane: through the world points `a` and `b` of the line, containing the view direction `view`.
// False when the line is too short or lies along the view.
bool tubeRingPlane(const glm::vec3& a, const glm::vec3& b, const glm::vec3& view, glm::vec3& point, glm::vec3& normal);

// Adds the ring as a new Tube (or Curve) Part from the section: points `spacing` radii apart (like a drawn stroke), `radius` each,
// the first point repeated at the end so the curve closes. One undo step (as a drawn tube: the active Part is left alone unless
// `select`). `shape` carries the look (profile, ends, ...) and is filled with the points. `merge`/`subtract` as in the Tube tool.
CommandResult tubeRing(Document& doc, const TubeSection& section, TubeShape shape, float radius, float spacing, const std::string& name,
                       int* edited = nullptr, bool select = false);

// tube_ring.
void registerTubeRingCommands(CommandRegistry& registry);

} // namespace sf
