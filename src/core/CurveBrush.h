// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Brush along curve: a sculpt brush applied along a Curve (or Tube) Part's line onto the active Part, the way a
// steady hand would drag it: a crease down a seam, inflate along a vein, a groove round a wrist. Each dab lands on
// the closest point of the active Part's surface to the curve (so a curve drawn on the surface, snapped to it or
// taken from its edges is followed exactly, from any side, whatever the view), pressed along the surface normal
// there. The dab's size is the curve's thickness at that point times `width` (or a fixed `radius`), so a point made
// thicker or thinner (Ctrl+drag a dot) widens or narrows the brush there; with `followThickness` the pressure follows
// it too (a taper fades the stroke out).
//
// The result follows the curve: the stroke is remembered (for this session, never saved), and applying it again from
// the same curve after its points were moved first puts back the surface the last application changed, then strokes
// the new line, all one undo step. That is exact for every brush (positions are restored, not subtracted). It only
// happens when the surface is still exactly as that stroke left it: a stroke over it since, a remesh, dynamic topology,
// sculpt layers or a micro level drop the link (the new stroke is then simply added, and the message says so).
//
// The alpha's options turn each stamp as they do a stroke in the viewport: Follow stroke direction turns its top along
// the curve (the line's own direction, lying on the surface), otherwise it keeps one direction (up, the world's +Y
// laid on the surface); Angle turns it by a fixed amount either way, Angle jitter by a random amount per stamp (from a
// seed, so the same curve strokes the same again and a re-applied stroke is the one it replaces).
// `fit` spaces the stamps so a whole number of them covers the curve end to end (the spacing is then the nearest that fits).
#pragma once

#include "core/AlphaOptions.h"
#include "core/Sculpt.h"

#include <glm/glm.hpp>

#include <cstddef>
#include <string>
#include <vector>

namespace sf {

class CommandRegistry;
struct Document;
struct BrushRecipe;
struct CommandResult;

constexpr size_t kCurveBrushMaxDabs = 20000; // a longer line is dabbed with a wider spacing

// (what a stroke made before the alpha options existed did: stamps turned along the curve)
inline AlphaOptions followingCurve() {
    AlphaOptions a;
    a.followStroke = true;
    return a;
}

// Push along curve reaches further than a dab by default: a long drag over a thin reach raises a fin a few edges wide.
inline constexpr float kCurvePushWidth = 4.0f;

struct CurveBrushOptions {
    int curve = -1;          // the Curve or Tube Part (index in doc.parts); not the active Part
    float width = 1.0f;      // dab radius = the curve's radius there times this
    float radius = 0.0f;     // > 0: a fixed dab radius in scene units instead
    float strength = 0.5f;   // 0..1
    bool invert = false;
    bool followThickness = false; // pressure = radius there / the thickest point's
    float spacing = -1.0f;   // in dab radii; < 0: the recipe's (0.15 for built-ins)
    bool fit = false;        // a whole number of stamps over the curve's length, `spacing` rounded to what fits
    AlphaOptions alpha = followingCurve(); // Follow stroke direction (here: along the curve), Angle, Angle jitter
    uint32_t alphaSeed = 1;  // the random turns' seed
    Symmetry symmetry{false, false, false}; // (a curve with a mirror copy also strokes across X)
    bool reapply = true;     // put back the last stroke from this curve first, when it can
    // Push along curve: instead of dabs, the surface within `width` of the whole line moves together (no brush,
    // strength or alpha): `distance` along the surface normal at each place on the curve, or with `screenPlane` by `drag`.
    bool push = false;
    float distance = 0.0f;       // scene units, in the active Part's space; negative pushes in
    bool screenPlane = false;
    glm::vec3 drag{0.0f};        // the active Part's space
    float taper = 0.0f;          // 0..1: the push eases to nothing over taper/2 of the length at each end (not on a loop)
};

// What Push along curve moves: per vertex, the offset for a unit distance (`along`) and the matrix a screen-plane drag
// goes through (`plane`: its weight, and its mirror image on a mirrored side).
struct CurvePushField {
    std::vector<uint32_t> verts;
    std::vector<glm::vec3> along;
    std::vector<glm::mat3> plane;
    glm::vec3 offset(size_t i, const CurveBrushOptions& o) const { return o.screenPlane ? plane[i] * o.drag : along[i] * o.distance; }
};

struct CurveBrushResult {
    int dabs = 0;            // dabs that reached the surface
    bool replaced = false;   // the last stroke from this curve was put back first
    bool linked = false;     // this stroke can be re-applied (see above)
    float spacing = 0.0f;    // the distance between stamps used, in dab radii (the nearest that fits, with `fit`)
    std::string note;        // why an earlier stroke was kept (empty when nothing to say)
};

// Strokes the active Part along the curve with `recipe` (when not null) or the built-in `type`, one undo step.
// False with `error` when it can't (no such curve, a curve of the active Part, an empty or Tube target, a grab brush,
// or the curve never comes near the surface).
bool curveBrushStroke(Document& doc, const BrushRecipe* recipe, BrushType type, const CurveBrushOptions& options,
                      CurveBrushResult& result, std::string& error);

// The field of a push along `options.curve` on the active Part as it is now (the live preview works it out once).
// False with `error` when the curve can't push it (as curveBrushStroke).
bool curvePushField(Document& doc, const CurveBrushOptions& options, CurvePushField& field, std::string& error);

// Forgets the remembered strokes (a new scene, an open). Also bounded: the last kCurveBrushMemory strokes (an older one
// of a curve is kept too: after an undo the surface is as it left it, and it is put back next).
constexpr size_t kCurveBrushMemory = 16;
void curveBrushForget();
// True when the curve Part `curve` has a stroke that can be re-applied on the active Part now.
bool curveBrushLinked(const Document& doc, int curve);
// True when the last stroke from `curve` can be made again on the Part it was made on (active or not).
bool curveBrushCanReapply(const Document& doc, int curve);
// Makes it again with the same brush and settings: that Part is selected for the stroke, then the active Part is
// selected again. With `join` the stroke and the curve Part's last undo step (its points moved) are one undo step.
// False with `message` saying why when there is none, or the surface was changed since.
bool curveBrushReapply(Document& doc, int curve, bool join, std::string& message);

// curve_stroke, curve_push, curve_reapply.
void registerCurveBrushCommands(CommandRegistry& registry);

} // namespace sf
