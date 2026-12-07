// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Panel strips (Tool > Parts > Make panel): turns a region of the surface (a face group, the masked area, or the strip
// along the mask's border) into a thick inset panel, the hard-surface plate: the region is cut along its border with a
// gap (the groove), the panel inside it is pushed out or in by a depth, and the edge it stands on is bevelled. The
// result replaces the region in place, or is a closed solid of its own as a new Part. Watertight when the Part is.
//
//   region ---> gap ---> depth ---> bevel
//   (border)   (a rim of quads between the old border and the panel's, edge flow following the border)
//              (walls on the panel's border, a cap that keeps the region's shape: an offset of the surface)
//              (size, segments across; on the visible edge: the top of the wall out, the foot of it in)
//
// It is built from the Polygon mode's own ops (core/PolyInset.h, PolyExtrude.h, PolyBevel.h), so the topology rules are
// theirs: face groups, UVs, paint and the mask stay on the faces they were on, the rim takes its face's group, the walls
// and the bevel strips take the cap's.
//
// Local by design: everything reads the region's triangles alone, so a panel on a 1M-triangle sculpt costs what the
// panel's own faces cost. panelPatch() builds the panel from the region cut out of the Part (an open patch whose border
// is the region's border: the live preview draws it over the Part with the region hidden), panelInPlace() the same
// pipeline on the whole Part for the Make panel step.
#pragma once

#include "core/Mesh.h"
#include "core/PolyExtrude.h"

#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace sf {

class CommandRegistry;

enum class PanelSource : uint8_t {
    FaceGroup,  // the visible triangles of one face group
    Mask,       // the visible triangles whose corners' mean mask reaches 0.5 (the rule Extract and Group from mask use)
    MaskBorder, // the visible triangles the mask's edge crosses: a strip one triangle wide along it
};

struct PanelOptions {
    float gap = 0.01f;         // scene units: the groove's width (0: the panel stands on the region's own border)
    float depth = 0.02f;       // scene units: how far the panel stands out (negative: sunk in); 0 = the groove only
    float bevel = 0.0f;        // scene units: how far the bevel cuts back from the edge (0 = none)
    int bevelSegments = 2;     // faces across the bevel (1 = a flat chamfer)
    int smooth = 0;            // passes that even out the panel's outline (the staircase a mask or group leaves on a triangle mesh); needs a gap
    bool newPart = false;      // panelSolid(): the panel as a closed solid of its own (see below)
};

struct PanelResult {
    bool ok = false;
    std::string error;          // when !ok: what was wrong, in plain words
    Mesh mesh;                  // the Part with the panel (panelInPlace), the patch (panelPatch) or the solid (panelSolid); topology built
    size_t bevelFaces = 0;      // triangles the bevel added
    float gapUsed = 0.0f;       // the gap actually cut (smaller than asked when the region was too narrow for it)
    float bevelUsed = 0.0f;     // the bevel width actually cut (smaller than asked when the wall is low)
    bool clamped = false;       // the gap or the bevel was held back
    size_t regionFaces = 0;     // polygons in the region
    size_t panelFaces = 0;      // triangles the panel added (rim, walls, bevel strips)
};

// The triangles of `mesh` the source names, both halves of a quad together, ascending. `group` for FaceGroup. A vertex
// counts as masked at 0.5 (the rule Group from mask uses). Hidden triangles never take part.
std::vector<uint32_t> panelRegion(const Mesh& mesh, PanelSource source, uint32_t group);

// Why `mesh` can't take a panel now (no faces, Forge Spheres, a Tube, Micro, subdivision levels), or "".
std::string panelBlocker(const Mesh& mesh);

// The region alone: its triangles and the vertices they use (positions, face groups, quads), an open patch.
// `vertexMap[i]` = the vertex of `mesh` patch vertex i is.
Mesh panelRegionMesh(const Mesh& mesh, std::span<const uint32_t> region, std::vector<uint32_t>* vertexMap = nullptr);

// What a live drag keeps between panelPatch() calls on the same patch: the mesh after the gap and the extrusion's plan, so a
// change of Depth only re-places the panel's vertices (no inset, no plan, no topology) and a change of Bevel redoes just the
// bevel. A different Gap rebuilds both. Keep one per patch; drop it (reset) when the patch changes.
struct PanelPatchCache {
    float gap = -1.0f, gapUsed = 0.0f;
    int smooth = -1;
    bool clamped = false, haveStage1 = false, haveExtrude = false;
    Mesh stage1;
    std::vector<uint32_t> inner;
    ExtrudePlan plan;
    Mesh extruded;
    void reset() { *this = PanelPatchCache(); }
};

// The panel built on the patch `panelRegionMesh` made: its vertices on the region's border keep their positions.
// This is what the live preview draws (the Part's own region hidden under it).
PanelResult panelPatch(const Mesh& patch, const PanelOptions& options, PanelPatchCache* cache = nullptr);

// The panel on the whole `mesh` in place of `region` (the triangles `panelRegion` named).
PanelResult panelInPlace(const Mesh& mesh, std::span<const uint32_t> region, const PanelOptions& options);

// The panel as a closed solid: the cap, the walls (and the bevel) and a back that is the region's own surface, so a
// panel taken from the Part is one watertight shell (a negative depth makes the plug that fills the recess). Nothing
// of the Part changes.
PanelResult panelSolid(const Mesh& mesh, std::span<const uint32_t> region, const PanelOptions& options);

// The Part's largest side: gap, depth and bevel are asked as fractions of it (the way Solidify and Extract ask), so one
// slider fits every Part.
float panelScale(const Mesh& mesh);
// The options for fractions of that: gap 0.01 is 1%.
PanelOptions panelOptionsFor(const Mesh& mesh, float gap, float depth, float bevel, int bevelSegments, int smooth = 0);

// panel_strips source= group= gap= depth= bevel= bevel_segments= new_part=
void registerPanelStripsCommands(CommandRegistry& registry);

} // namespace sf
