// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// What a finished Quad Remesh still takes over from the old surface: the painted texture, the UV map and the edge creases
// (mask, paint, face groups and hidden faces come with the quads, core/QRemesh.cpp). The app's button, the command and the
// scripts all go through carryAfterQuadRemesh.
//
// Edge creases (Mesh::creases, core/EdgeSelect.h) across a Quad Remesh. A crease belongs to an edge, so it can only be kept where
// the new quads have one along it: hard edges (Keep Hard Edges), face group borders (Follow Face Groups) and guides, where
// nearly every crease is set. An edge of the result that lies along a creased edge of the old surface takes its value.
#pragma once

#include "core/Mesh.h"

#include <functional>
#include <string>

namespace sf {

struct CreaseTransferStats {
    size_t edges = 0;                       // creased edges of the result
    double sourceLength = 0.0, length = 0.0; // the creased edges' length before and after
};

// Gives `target` the creases of `source` by the rule above (a quad's diagonal gets none). False, `target` as it was, when
// `source` has none or no edge of `target` runs along one.
bool transferCreases(const Mesh& source, Mesh& target, CreaseTransferStats* stats = nullptr);

// The bar's first part: what is done to the sculpt before the remesh (doubled triangles, seams, holes).
inline constexpr float kQuadRemeshPrepare = 0.03f;
// The share of the bar the remesh itself takes; carryAfterQuadRemesh fills the rest.
float quadRemeshShare(const Mesh& source, bool keepTexture);
// Everything above, with the notes for the status line. `progress`: the whole bar, from quadRemeshShare to 1, called on this thread;
// false (Cancel) stops it: the caller drops `target`.
std::string carryAfterQuadRemesh(const Mesh& source, Mesh& target, bool keepTexture, const std::function<bool(float)>& progress = {});

// transferCreases for the status line: "" without creases, else "; edge creases kept (120 edges)", with the share kept when the
// quads have no edge along the rest.
std::string carryCreasesNote(const Mesh& source, Mesh& target);

} // namespace sf
