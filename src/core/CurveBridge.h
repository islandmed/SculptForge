// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Curve bridge: a strip of quads between two curves (Curve or Tube Parts), a new Part that follows them. The two
// curves are walked by length, so the same fraction of each is joined; `rows` quads lie across the strip, `segments`
// along it (0: as many as make the quads about square). The strip lies where the curves are, on a surface or in
// space, and can be given a thickness (a fraction of its width) which closes it into a watertight solid. The Part
// is live: while either curve is edited (a point dragged, resized, added, undone, a slider moved) the strip is
// built again, until the strip itself is sculpted or Bake keeps it as it is. Mesh::bridge (BridgeSpec, core/Mesh.h)
// holds the setup, so undo and projects carry it.
#pragma once

#include "core/Json.h"
#include "core/Mesh.h"

#include <functional>
#include <string>
#include <vector>

namespace sf {

class CommandRegistry;
struct Document;
struct CommandResult;

// A curve's line by length, in scene space: `count` + 1 points from its start to its end, evenly spaced along it
// (`count` >= 1). Empty for a curve with fewer than two distinct points.
std::vector<glm::vec3> bridgeCurveLine(const TubeShape& curve, const glm::mat4& placement, size_t count);

// The strip between two lines of the same size (rows x segments quads, more with a thickness): vertices
// (rows + 1) x (segments + 1), the front facing along x across (a x b). Face groups: 1 the front, 2 the back (a
// thickness only), 3 the edge walls (a thickness only). Watertight and outward with a thickness. Empty (with
// `error`) when the lines differ in size or are too short, or the setup is out of range. `spec.segments` must be
// set; `spec.reverse` is not read here (the caller reverses b).
// `snap` (optional) moves each vertex of the rows between the two curves (the first and last row stay) before the
// thickness is made: Follow surface puts them on a model.
using BridgeSnap = std::function<glm::vec3(const glm::vec3&)>;
Mesh bridgeStrip(const std::vector<glm::vec3>& a, const std::vector<glm::vec3>& b, const BridgeSpec& spec, std::string* error = nullptr,
                 const BridgeSnap* snap = nullptr);

// True when b runs the other way than a (the end of b is nearer the start of a than its start is).
bool bridgeCurvesOpposed(const std::vector<glm::vec3>& a, const std::vector<glm::vec3>& b);

// The strip for Parts `ia` and `ib` (indices) as the spec says, in scene space; automatic segments are worked out. Empty
// (with `error`) when either is not a Curve or Tube Part or has no length. `built`: the resolved spec (segments).
// `preview`: Follow surface is left out (the rows run straight across), for the frames of a drag.
Mesh bridgeBuild(Document& doc, int ia, int ib, const BridgeSpec& spec, std::string* error = nullptr, int* segments = nullptr, bool preview = false);

// Adds a bridge Part between Parts `ia` and `ib` (both Curve or Tube Parts, not the same one): one undo step, undo
// removes the strip. The strip is named "Bridge"; the curves stay as they are and the active Part stays active
// unless `select`. `spec.reverse` is chosen here (the curves are joined start to start). `made`: the new Part's index.
CommandResult curveBridge(Document& doc, int ia, int ib, BridgeSpec spec, bool select = false, int* made = nullptr);

// Changes the look of bridge Part `i` (rows, segments, thickness, reverse, flip): built again at once, one undo step.
CommandResult curveBridgeSet(Document& doc, int i, const BridgeSpec& look);

// Builds again every bridge Part whose curves or setup changed since it was made, and lets go of those whose curve is
// gone or that were sculpted (they stay as plain Parts; the reason goes to doc.notice). Cheap when nothing changed
// (it hashes the two curves' points). Returns how many were built. Called after every command and every frame; a
// strip is not an undo step of its own (undoing the curve edit brings it back as it was).
// `dragging` (a curve point or the Gizmo is being dragged): a strip with Follow surface is built without it (the nearest
// surface of a dense model is the one costly part), and built in full by the first refresh after the drag.
int bridgeRefresh(Document& doc, bool dragging = false);

// The Part keeps the strip as it is and no longer follows its curves (one undo step).
CommandResult curveBridgeBake(Document& doc, int i);

// Part ids -> list positions + 1 for saving, and back after a project has been read.
Json bridgeToJson(const BridgeSpec& spec, const Document& doc);
BridgeSpec bridgeFromJson(const Json& json); // a and b hold list positions + 1 until bridgeResolveIds
void bridgeResolveIds(Document& doc);

// curve_bridge, curve_bridge_set, curve_bridge_bake.
void registerCurveBridgeCommands(CommandRegistry& registry);

} // namespace sf
