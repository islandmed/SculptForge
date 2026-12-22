// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Cutter presets: a small set of ready-made cutter Parts for the scene's Boolean (core/PartBoolean.h): a rounded slot,
// a countersunk hole, a chamfered pocket, a cylinder bore and a panel groove. cutter_preset adds one where the surface
// is (a point and its normal), sized in scene units, as a new Part set to Subtract, so the base shows the cut at once.
//
// Every cutter is built in its own frame: the origin on the surface, +Y out of it (along the normal), the shape below the
// surface down to its depth and a little way above it, so the cut leaves the surface cleanly. The mesh is one closed
// convex solid (rings joined side to side, a fan on each end), outward facing, in three face groups (floor 1, walls 2,
// top 3). A user's own cutter is a saved Part (cutter_save writes a .obj in the Library's Cutters folder, in the same
// frame: its bounding box centre on the origin), placed the same way, scaled so its width is `size`.
#pragma once

#include "core/Mesh.h"

#include <glm/glm.hpp>

#include <string>
#include <string_view>
#include <vector>

namespace sf {

class CommandRegistry;

struct CutterPreset {
    const char* id;    // "slot", "countersink", "chamfer_pocket", "bore", "groove"
    const char* label; // "Rounded slot"
    const char* tip;   // one line for the menu
    float depth;       // the default depth, as a multiple of the width
    float length;      // the default length (the long side), as a multiple of the width; 0 = round, no length
};

// The presets, in menu order.
const std::vector<CutterPreset>& cutterPresets();
const CutterPreset* findCutterPreset(std::string_view id);

// What a cutter measures, in scene units: its width (the diameter of a round one), the long side (== width for a round
// one) and how deep it goes below the surface.
struct CutterDims {
    float width = 0.0f;
    float length = 0.0f;
    float depth = 0.0f;
};

// The preset `id` in its own frame, `width` wide; depth and length 0 = the preset's own. False for an unknown preset or a
// width that is not above 0 (and finite). `dims` gets what it came out as.
bool makeCutterMesh(std::string_view id, float width, float depth, float length, Mesh& out, CutterDims* dims = nullptr);

// Turns +Y onto `normal` (any length; zero = +Y) after a turn of `twistDegrees` about +Y.
glm::mat3 cutterRotation(glm::vec3 normal, float twistDegrees);

// The twist (degrees, for cutterRotation) that lays a cutter's long side (its local Z) along `direction` once it is
// turned onto `normal`; the part of `direction` out of the surface plane is ignored. 0 when it lies along the normal.
float cutterTwistToward(glm::vec3 normal, glm::vec3 direction);

// A mesh in a cutter file's frame, scaled so its wider horizontal side is `width` (0 = as it is), turned onto `normal`
// and moved to `at`. The cutter file's own frame is the bounding box centre.
Mesh placeCutter(const Mesh& local, const glm::mat3& rotation, glm::vec3 at, float scale);

// cutter_list, cutter_preset, cutter_save.
void registerCutterCommands(CommandRegistry& registry);

} // namespace sf
