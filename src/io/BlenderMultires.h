// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Divide levels through the Blender bridge (io/BlenderBridge.h). Blender's Multires modifier keeps one displacement
// field at its top level (the lower levels it shows are samples of it, evaluated on the limit surface), so what
// travels is the base mesh, the number of levels and the top level, which the add-on rebuilds with a Multires
// modifier of the same number of levels (docs/blender.md). Three Bridge files per object: the base (the object's
// own file), the top level ("top") and the same level without detail ("pure": the base subdivided smoothly), whose
// vertices pair the two programs' vertex orders (each numbers its subdivided vertices its own way): a vertex goes to
// the vertex of the other pure level nearest to it, and the pairing is used only when the quads of both levels
// then agree.
#pragma once

#include "core/Mesh.h"

#include <string>
#include <vector>

namespace sf {

// The largest top level (triangles) that is carried; bigger stacks go as their current level, as before.
constexpr size_t kBlenderMultiresMaxTriangles = 4'000'000;

struct BlenderMultires {
    Mesh base; // the cage, with its attributes
    Mesh top;  // the highest level
    Mesh pure; // the base subdivided smoothly `levels` times, in the order `top` has
    int levels = 0;
};

// Splits a Part's mesh into what the add-on needs for a Multires modifier. False (with `why` set when the mesh does
// have levels) for meshes that cannot go that way: no levels, Loop or flat levels (Blender's Catmull-Clark would
// not match), sculpt layers (shape keys follow the base's vertices), or a top level over kBlenderMultiresMaxTriangles.
bool blenderMultiresFromMesh(const Mesh& mesh, BlenderMultires& out, std::string& why);

// The other way: `base` (what Blender sent, in the scene's space) gets `levels` levels with the detail of Blender's top
// level, `top`, `pure` being Blender's level without displacement (all three placed alike). False with `why` set when
// the two vertex orders cannot be paired; `base` is then untouched.
bool blenderMultiresToMesh(Mesh& base, const Mesh& top, const Mesh& pure, int levels, std::string& why);

} // namespace sf
