// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Sculpt layers across a remesh (Voxel Remesh, Quick Remesh, Remesh after each stroke; Keep Sculpt Layers): the new
// surface gets the old Part's layers, with their names, weights and offsets, over a base of its own.
#pragma once

#include "core/Mesh.h"

#include <functional>
#include <string>

namespace sf {

// Whether `mesh` has sculpt layers that fit its vertices.
bool hasSculptLayers(const Mesh& mesh);

// Gives `dst`, a rebuild of `source`'s surface as it is shown (every layer at its weight), the layers of `source`: each
// vertex takes the offsets at the closest point of the old surface, blended across that triangle (the wall it faces with,
// so the two sides of a thin sheet don't trade offsets), and its base is where it is less the weighted offsets
// (spread evenly over the old base where a fold that the remesh closed would tear it). The shown shape
// doesn't change by a bit; other weights give the shape the old Part had at them. A vertex that sits on an old one takes
// that one's offsets, so an area a remesh left alone keeps its layers however often the Part is remeshed. False when
// `stop` returned false (Cancel) or there is nothing to carry: `dst` is then as it was. Safe on a worker thread.
bool transferSculptLayers(const Mesh& source, Mesh& dst, const std::function<bool()>& stop = {});

// The layer weights of `from` on `mesh`, when both hold the same layers by name (a slider moved, or Play ran, while the
// remesh worked in the background: weights are no undo step, so nothing else tells). Else nothing changes.
void adoptLayerWeights(const Mesh& from, Mesh& mesh);

// transferSculptLayers for the status line: "" without layers, else "; 2 sculpt layers kept", or that they were baked (`keep` off).
std::string carryLayersNote(const Mesh& source, Mesh& dst, bool keep, const std::function<bool()>& stop = {});

} // namespace sf
