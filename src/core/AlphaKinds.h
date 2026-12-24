// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The generators of the alpha catalogue (core/AlphaCatalog.h), by group.
#pragma once

#include "core/AlphaCatalog.h"

namespace sf::alphakinds {

// AlphaKindsShapes.cpp: basics and symbols (stamps).
extern const AlphaKind falloff, polygon, rings, bars, crescent, symbol, impact, glyph;
// AlphaKindsOrganic.cpp: skin and scales.
extern const AlphaKind pores, bumps, skinWeb, wrinkles, fan, folds, scar, scaleRows, plates, diamonds, belly, turtle, spikes;
// AlphaKindsNature.cpp
extern const AlphaKind bark, woodGrain, rock, cracks, columns, ripples, pebbles, moss, lichen, leaves, leafStamp, feathers,
    featherStamp, fibres, coral, shell;
// AlphaKindsMade.cpp: fabric, leather, hard surface, noise.
extern const AlphaKind weave, knit, cable, leather, mesh, quilt, ribs, panels, greeble, fasteners, rivetRing, vents, holes,
    hexes, checkerPlate, tread, knurl, machined, circuit, noiseField, worleyField, craters, speckle, terraces;
// AlphaKindsOrnament.cpp: ornament and Roll strips.
extern const AlphaKind rope, chain, braid, chainMail, interlace, waveBand, scrolls, sScroll, filigree, rosette, beads, scallop, meander,
    starTile, stitch, zipper, weld, vine;

} // namespace sf::alphakinds
