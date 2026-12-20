// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Whole-mesh deformations (Tool > Reshape, from the discussions): Smooth, Relax, Polish and Balloon, each over
// the whole active Part with an amount, the mask holding masked parts in place (partly masked ones move partly),
// hidden faces and open borders kept, and one undo step. They write through the Sculptor, so a sculpt layer that
// is being recorded takes the change as a stroke would.
//   Polish  - flattens fine noise while keeping planes and sharp edges: each vertex moves along its normal by a
//             bilateral average of its neighbours' heights (Fleishman, Drori and Cohen-Or 2003, one ring), so
//             small bumps average out and big steps (edges) barely count.
//   Relax   - evens out the spacing of the vertices along the surface without changing its shape: the Laplacian
//             step with its normal part removed. Keep shape snaps each pass back onto the surface the Part had (or its
//             stored shape's surface), so grooves keep their depth.
//   Smooth  - Laplacian smoothing; with keepVolume, Taubin's lambda | mu steps, which don't shrink the form.
//   Balloon - pushes the surface out along its normals with a little smoothing each step, so the form fills out
//             toward a rounder volume (a negative amount lets the air out).
// And shape operations (docs/design/deform-panel.md, foirgairwolf on Discord), each about a pivot (the Part's bounds centre
// by default) along the chosen axes, borders moving with the rest:
//   Transform    - Move, Turn, Scale, Squash (scale along an axis, keeping the volume).
//   Bend & Twist - Bend, Twist, Taper, Shear, each along an axis; Soft eases the effect out toward the ends.
//   Shape        - Round (toward a sphere or cylinder), Box, Flatten (cut one side flat), Sag (outer parts droop
//                  along -axis), Depth (a perspective along the axis).
// Several run in order as one step (deformStackPositions, the deform_stack command).
#pragma once

#include "core/Mesh.h"

#include <cstdint>
#include <string>
#include <vector>

namespace sf {

class CommandRegistry;
struct Document;

enum class DeformOp {
    Polish, Relax, Smooth, Balloon,                // Surface
    Move, Turn, Scale, Squash,                     // Transform
    Bend, Twist, Taper, Shear,                     // Bend & Twist
    Round, Box, Flatten, Sag, Depth,               // Shape
};
constexpr int kDeformOpCount = 17;
const char* deformName(DeformOp op);    // "Polish", ... "Depth"
const char* deformCommand(DeformOp op); // "deform_polish", ... "deform_depth"
bool deformFromName(const std::string& name, DeformOp& op); // a name or command, any case
// The amount's range and default ("Turn" in degrees, the rest mostly percent).
void deformRange(DeformOp op, float& lo, float& hi, float& def);
bool deformUsesDirection(DeformOp op); // Bend, Shear
bool deformUsesSoft(DeformOp op);      // Bend, Twist, Taper, Shear, Flatten
bool deformUsesAxes(DeformOp op);      // every shape operation (not Polish, Relax, Smooth, Balloon)

enum DeformAxis : uint8_t { DeformX = 1, DeformY = 2, DeformZ = 4 };

struct DeformOptions {
    float amount = 50.0f;    // see deformRange
    bool keepVolume = false; // Smooth: Taubin smoothing
    bool keepShape = false;  // Relax: after each pass every vertex goes back onto the surface it started on (core/RelaxSurface.h)
    bool toStored = false;   // Relax with keepShape: onto the surface of the Part's stored Relax shape instead, when it has one
    bool useMask = true;     // false: the mask is ignored (hidden faces are still kept)
    uint8_t axes = DeformY;  // DeformAxis bits; shape operations only
    float direction = 0.0f;  // Bend, Shear: degrees about the axis (0: +Y for X and Z, +X for Y)
    bool soft = false;       // Bend, Twist, Taper, Shear, Flatten: eased profile
    bool hasPivot = false;   // false: the Part's bounds centre
    glm::vec3 pivot{0.0f};
};

struct DeformStep {
    DeformOp op = DeformOp::Bend;
    DeformOptions options;
};
// "bend 40 y soft dir=90; twist 90 xz" (axes letters, "soft", "dir=", ";" between steps) <-> steps.
bool parseDeformStack(const std::string& text, std::vector<DeformStep>& steps, std::string& error);
std::string deformStackText(const std::vector<DeformStep>& steps);
std::string axesLetters(uint8_t axes); // "xz"

// The positions `mesh` gets from `op` (the mesh is left alone); every vertex, in order. Deterministic (the same
// result for any thread count).
std::vector<glm::vec3> deformPositions(const Mesh& mesh, DeformOp op, const DeformOptions& options);
// Every step in order, each on the result of the one before (each with its own mask setting).
std::vector<glm::vec3> deformStackPositions(const Mesh& mesh, const std::vector<DeformStep>& steps);

// Runs `op` on the active Part of `doc` as one undo step. Returns how many vertices moved (0 with `error` set when
// nothing could: an empty Part, everything masked, a micro level, a stroke in progress).
size_t deformActivePart(Document& doc, DeformOp op, const DeformOptions& options, std::string& error);
// The steps as one undo step labelled `label`.
size_t deformActivePart(Document& doc, const std::vector<DeformStep>& steps, std::string& error,
                        const std::string& label = "Deform stack");
// For other whole-Part deformers (core/Plugin.h): whether the active Part can be deformed now (false with `error`), and
// moving its vertices to `P` through the Sculptor as one undo step labelled `label`.
bool canDeformActivePart(Document& doc, const std::string& label, std::string& error);
size_t commitDeformedPositions(Document& doc, const std::vector<glm::vec3>& P, const std::string& label, bool masked,
                               std::string& error);

// Smooth Face Group Borders (Tool > Reshape and Tool > Face Groups, tysoares on Discord): every face group border
// becomes a clean curve in one go. The brush's rule (Smooth > face group borders only, groupBorderNeighbours): a vertex
// with exactly two border neighbours moves toward their midpoint along its tangent plane; junctions where three groups
// meet, inner vertices and open borders stay. Each step is then snapped back onto the surface as it was (closest point),
// so the border slides along the surface and the mesh doesn't shrink. The mask holds partly, hidden faces stay.
struct GroupBorderOptions {
    float strength = 50.0f;   // percent, 0-100: how far each iteration moves toward the midpoint (100 = half way, stable)
    int iterations = 10;      // 1-200
    bool useMask = true;
    uint8_t symmetryAxes = 0; // DeformAxis bits: border vertices on that mirror plane (through the origin) stay on it
};
// The positions `mesh` gets (the mesh is left alone); every vertex, in order. Deterministic for any thread count.
std::vector<glm::vec3> smoothGroupBordersPositions(const Mesh& mesh, const GroupBorderOptions& options);
// Runs it on the active Part of `doc` as one undo step ("Smooth Group Borders"). Returns how many vertices moved (0 with
// `error` set when nothing could: no face groups, no borders, everything masked, a micro level, a stroke in progress).
size_t smoothGroupBordersActivePart(Document& doc, const GroupBorderOptions& options, std::string& error);

// Resizes the active Part to `size` (scene units per axis; <= 0 keeps that axis) about its bounds centre, weighted
// by 1 - mask when `useMask`, as one undo step ("Size").
size_t resizeActivePart(Document& doc, const glm::vec3& size, bool useMask, std::string& error);

// deform_<op> for every operation, deform_size and deform_stack.
void registerDeformCommands(CommandRegistry& registry);

} // namespace sf
