// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Tube source: the curve a tube was made from, kept. Tube from curve and Bake leave a copy of the curve (its points, radii
// and every Shape setting) as a hidden Curve Part in a "Curves" folder, and the tube remembers it (Mesh::tubeSource,
// core/Mesh.h; undo steps and projects carry it). Edit curve shows that curve and selects it: while it is edited (a point
// dragged or resized, a Shape setting changed, a command, undo) the tube is swept again from it, so the shape, the
// resolution and the settings of a baked tube can still be changed. The tube follows until it is sculpted (a plain mesh is
// the user's then); Edit curve on a sculpted tube sweeps it again on purpose (one undo step brings the sculpt back).
#pragma once

#include "core/Json.h"
#include "core/Mesh.h"

#include <string>

namespace sf {

class CommandRegistry;
struct Document;
struct CommandResult;

constexpr const char* kKeptCurvesFolder = "Curves";

// Leaves a copy of `shape` (as a Curve Part: curve = true, every setting kept) hidden in the "Curves" folder and returns its id
// (0 when it could not). The step goes on the active Part's history; the caller's UndoBatchScope makes it one undo step with
// the change it belongs to. `existing` (an id, 0: none): that kept curve is set to `shape` instead (when it differs).
uint32_t tubeKeepCurve(Document& doc, TubeShape shape, const std::string& name, uint32_t existing = 0);

// Links the active Part (a tube just swept from `curveId`'s shape, or its baked mesh) to that kept curve. Not an undo step of
// its own (the mesh step that made the Part carries it).
void tubeSourceLink(Document& doc, uint32_t curveId, bool baked, bool uniform);

// The tube Part (index) that follows the kept curve at `curvePart`, or -1.
int tubeSourceTubeOf(const Document& doc, int curvePart);

// Edit curve: part `i` (its kept curve is shown and selected; the tube follows its edits). A tube that was sculpted or changed
// since it was swept is swept again from the curve first (one undo step with the rest).
CommandResult tubeEditCurve(Document& doc, int i);
// Done editing: the kept curve is hidden again and its tube selected.
CommandResult tubeEditCurveDone(Document& doc, int curvePart);

// Sweeps again every tube whose kept curve changed since it was swept, and lets go of those that were sculpted (they stay as
// they are; Edit curve still goes back) or whose curve is gone (the reason goes to doc.notice). Cheap when nothing changed.
// Called after every command and every frame. `dragging`: a coarser sweep for the frames of a drag, a full one at the release.
int tubeSourceRefresh(Document& doc, bool dragging = false);

// Saved with the Part (curve ids as list positions + 1 until tubeSourceResolveIds).
Json tubeSourceToJson(const Mesh& mesh, const Document& doc);
TubeSourceLink tubeSourceFromJson(const Json& json);
void tubeSourceResolveIds(Document& doc);

// tube_edit_curve, tube_edit_curve_done.
void registerTubeSourceCommands(CommandRegistry& registry);

} // namespace sf
