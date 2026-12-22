// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// UV transfer: keeps a Part's UV map when its surface is rebuilt (Quad Remesh).
//
// Every new face takes its UV island from the old surface under its centre, and every corner of it the UVs of
// the closest point of *that island* alone, so a face next to a seam never reads the island across it (no
// bleed), and the seams of the result are the old island borders, not a band of edges around them. Marked
// seams (Mesh::uvFlags) are carried the same way. A quad stays one face: its two halves share an island.
// A short seam that ends inside an island (a slit: the surface goes on round its tip, so the island is one) is
// carried too: a face near a slit reads only the triangles close to its own along the surface (not across the
// slit), so a row of new edges is a UV split (and a marked seam where the old one was marked).
// Without a painted texture only; a Part with one gets Auto UVs and a projected texture (core/TextureTransfer.h).
#pragma once

#include "core/Mesh.h"

#include <functional>
#include <string>

namespace sf {

struct UvTransferStats {
    uint32_t sourceIslands = 0;
    uint32_t islands = 0;       // islands of the result
    size_t sourceSeamEdges = 0; // island borders (interior edges between two faces) before and after
    size_t seamEdges = 0;
};

// Gives `target` the UVs of `source` (per triangle corner, same layout) by the rule above. False (target
// untouched) when `source` has no usable UVs or `target` has no triangles.
// `progress` (0..1, on the calling thread) returning false stops it: false, target untouched.
using UvTransferProgress = std::function<bool(float)>;
bool transferUvs(const Mesh& source, Mesh& target, UvTransferStats* stats = nullptr, const UvTransferProgress& progress = {});

// Status text for a rebuild of `source` into `target`: runs transferUvs when `source` has UVs but no painted
// texture to move (or the texture was dropped) and says what happened ("; UV map kept (4 islands, 20 seam
// edges)"), or that it could not be kept. Empty when `source` has no UVs (carriesUvs), or when `progress` stopped it.
bool carriesUvs(const Mesh& source, bool keepTexture);
std::string carryUvsNote(const Mesh& source, Mesh& target, bool keepTexture, const UvTransferProgress& progress = {});

} // namespace sf
