// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/AlphaCatalog.h"

#include "core/AlphaKinds.h"

#include <algorithm>
#include <cmath>
#include <iterator>

namespace sf {

namespace {

using namespace alphakinds;
constexpr AlphaTiling ST = AlphaTiling::Stamp, SE = AlphaTiling::Seamless, RO = AlphaTiling::Strip;

#define A(name, family, tiling, kind, seed, help, ...) {name, family, tiling, &kind, {__VA_ARGS__}, seed, help}

const CatalogAlpha kCatalog[] = {
    // Basics
    A("Firm Round", "Basics", ST, falloff, 1, "A round tip with a wide flat middle and a soft edge.", 0, 0.45f),
    A("Hard Round", "Basics", ST, falloff, 1, "A nearly flat disc with a short soft edge.", 0, 0.78f),
    A("Linear Cone", "Basics", ST, falloff, 1, "Falls in a straight line from the centre: a clean cone.", 1, 0),
    A("Bell", "Basics", ST, falloff, 1, "A narrow bell curve with long soft skirts, for gentle building.", 2, 0),
    A("Half Sphere", "Basics", ST, falloff, 1, "A round dome, for beads, studs and bumps.", 3, 0),
    A("Needle Point", "Basics", ST, falloff, 1, "A sharp point, for thorns and fine pits.", 4, 0),
    A("Raised Rim", "Basics", ST, falloff, 1, "A cup with a raised rim, for suckers and moulded rings.", 5, 0),
    A("Hard Square", "Basics", ST, polygon, 1, "A crisp square.", 4, 0.02f, 0, 0, 45, 0),
    A("Rounded Square", "Basics", ST, polygon, 1, "A square with rounded corners.", 4, 0.04f, 0, 0.25f, 45, 0),
    A("Diamond", "Basics", ST, polygon, 1, "A square on its point.", 4, 0.03f, 0, 0, 0, 0),
    A("Pyramid", "Basics", ST, polygon, 1, "A square pyramid, for studs and spikes.", 4, 0.02f, 0, 0, 45, 1),
    A("Triangle", "Basics", ST, polygon, 1, "A triangle with one corner up.", 3, 0.03f, 0, 0, 0, 0),
    A("Hexagon", "Basics", ST, polygon, 1, "A six-sided stamp.", 6, 0.03f, 0, 0, 30, 0),
    A("Five Point Star", "Basics", ST, polygon, 1, "A five point star.", 5, 0.03f, 0.55f, 0, 0, 0),
    A("Thin Ring", "Basics", ST, rings, 1, "A fine circle line.", 1, 0.16f, 0, 0.92f, 0),
    A("Wide Ring", "Basics", ST, rings, 1, "One broad rounded ring.", 1, 0.55f, 1, 0.96f, 0),
    A("Double Ring", "Basics", ST, rings, 1, "Two rings, one inside the other.", 2, 0.45f, 1, 0.95f, 0),
    A("Ripple Rings", "Basics", ST, rings, 1, "Rings that fade toward the middle.", 5, 0.8f, 1, 0.96f, 0.65f),
    A("Soft Bar", "Basics", ST, bars, 1, "A short straight bar with soft sides.", 0.72f, 0.14f, 0.6f, 0, 1, 0),
    A("Tapered Slash", "Basics", ST, bars, 1, "A slash that thins to nothing at both ends.", 0.86f, 0.12f, 0.5f, 45, 1, 0.96f),
    A("Plus", "Basics", ST, bars, 1, "Two crossed bars.", 0.7f, 0.14f, 0.25f, 0, 2, 0),
    A("Burst", "Basics", ST, bars, 1, "Crossed tapered rays.", 0.85f, 0.08f, 0.3f, 0, 4, 0.9f),
    A("Crescent", "Basics", ST, crescent, 1, "A half moon, for nail marks and pecks.", 0.5f, 0.85f, 0.012f),

    // Skin
    A("Pores Tiny", "Skin", SE, pores, 101, "Dense small pores, for cheeks and foreheads (press in with Sub).", 34, 0.34f, 0.5f, 0.35f, 0.4f, 0.25f),
    A("Pores Medium", "Skin", SE, pores, 102, "Everyday pores of mixed sizes (press in with Sub).", 20, 0.4f, 0.6f, 0.22f, 0.5f, 0.2f),
    A("Pores Open", "Skin", SE, pores, 103, "Large open pores, for noses and chins (press in with Sub).", 13, 0.46f, 0.5f, 0.16f, 0.6f, 0),
    A("Pores Deep", "Skin", SE, pores, 104, "Even, deep pits, for heavy rough skin.", 16, 0.55f, 0.25f, 0.08f, 0.25f, 0),
    A("Pores Patchy", "Skin", SE, pores, 105, "Pores that gather in patches, so the surface does not look even.", 28, 0.45f, 0.65f, 0.18f, 0.4f, 1),
    A("Stubble Follicles", "Skin", SE, pores, 106, "Small round dots of shaved hair (press in, or paint through it).", 30, 0.24f, 0.3f, 0, 0, 0),
    A("Goosebumps", "Skin", SE, bumps, 111, "Small raised bumps all over.", 22, 0.68f, 0.3f, 0, 0.1f, 0.15f),
    A("Freckle Bumps", "Skin", SE, bumps, 112, "Scattered small raised spots with flat tops.", 13, 0.42f, 0.55f, 0.55f, 0.18f, 0.08f),
    A("Blemishes", "Skin", SE, bumps, 113, "A few soft pimples of different sizes.", 7, 0.42f, 0.7f, 0, 0.12f, 0.25f),
    A("Orange Peel", "Skin", SE, bumps, 114, "Crowded soft swellings, for thick oily skin.", 15, 0.85f, 0.25f, 0, 0.2f, 0.12f),
    A("Warts", "Skin", SE, bumps, 115, "Lumpy irregular growths, for trolls and toads.", 8, 0.7f, 0.55f, 0.15f, 0.3f, 0.3f),
    A("Fine Skin Web", "Skin", SE, skinWeb, 121, "The fine crisscross of young skin.", 18, 0.14f, 0.55f, 0.6f, 1, 0.45f),
    A("Hand Skin", "Skin", SE, skinWeb, 122, "Longer creases over a finer web, for hands and arms.", 10, 0.11f, 0.85f, 0.55f, 1.8f, 0.3f),
    A("Elbow Skin", "Skin", SE, skinWeb, 123, "Heavy folded plates, for elbows and knees.", 7, 0.2f, 0.65f, 0.85f, 1.7f, 0.65f),
    A("Aged Skin", "Skin", SE, skinWeb, 124, "Loose, stretched creases of old skin.", 9, 0.13f, 0.7f, 0.95f, 2.4f, 0.15f),
    A("Wrinkles Fine", "Skin", SE, wrinkles, 131, "Many short fine lines.", 18, 0.24f, 0.6f, 0.55f, 0.4f, 0.6f),
    A("Forehead Lines", "Skin", SE, wrinkles, 132, "A few long wavy lines across the brow.", 6, 0.2f, 0.9f, 0.35f, 0.5f, 0.2f),
    A("Neck Rings", "Skin", SE, wrinkles, 133, "Broad soft creases round a neck.", 4, 0.3f, 0.55f, 0.1f, 0.15f, 0),
    A("Weathered Lines", "Skin", SE, wrinkles, 134, "Deep broken lines that cross, for weathered faces.", 11, 0.32f, 1.3f, 0.65f, 0.75f, 1.6f),
    A("Crow's Feet", "Skin", ST, fan, 141, "Creases fanning from the corner of an eye (stamp; turn with Angle).", 6, 72, 0.06f, 0.06f),
    A("Eye Corner Fine", "Skin", ST, fan, 142, "A finer, wider fan of creases.", 11, 95, 0.033f, 0.07f),
    A("Soft Rolls", "Skin", SE, folds, 151, "Soft rolls of flesh with a line under each.", 3, 0.45f, 0.25f, 0.25f, 0),
    A("Deep Folds", "Skin", SE, folds, 152, "Tight deep folds, for bellies and heavy brows.", 4, 0.2f, 0.35f, 0.45f, 0.1f),
    A("Loose Skin", "Skin", SE, folds, 153, "Sagging folds covered in fine lines.", 6, 0.35f, 0.6f, 0.75f, 0.9f),
    A("Healed Scar", "Skin", ST, scar, 161, "A raised healed scar (stamp).", 0.11f, 0, 0.85f, 0.2f, 0.15f),
    A("Thin Cut", "Skin", ST, scar, 162, "A thin open cut with raised lips.", 0.05f, 0, 0, 0.22f, 0),
    A("Stitched Scar", "Skin", ST, scar, 163, "A sewn wound with its stitches.", 0.055f, 6, 0.35f, 0.1f, 0),
    A("Puckered Scar", "Skin", ST, scar, 164, "A thick knotted scar that pulls the skin around it.", 0.2f, 0, 1, 0.45f, 0.9f),

    // Scales
    A("Fish Scales", "Scales", SE, scaleRows, 201, "Round overlapping fish scales.", 8, 12, 0, 0, 0.1f, 0),
    A("Ribbed Scales", "Scales", SE, scaleRows, 203, "Round scales with ribs running to their edges.", 7, 10, 0, 0, 0.1f, 1),
    A("Arrow Scales", "Scales", SE, scaleRows, 204, "Pointed scales with a low keel.", 8, 14, 0.9f, 0.45f, 0.1f, 0),
    A("Dragon Scales", "Scales", SE, scaleRows, 205, "Large pointed keeled scales.", 6, 10, 0.7f, 1, 0.2f, 0.2f),
    A("Dragon Shields", "Scales", SE, scaleRows, 206, "Broad shield scales with a ridge down each.", 5, 8, 0.35f, 0.85f, 0.35f, 0.45f),
    A("Slender Keels", "Scales", SE, scaleRows, 207, "Long narrow keeled scales, as on a lizard's back.", 11, 14, 1, 0.9f, 0.05f, 0),
    A("Armour Lames", "Scales", SE, scaleRows, 208, "Regular smooth scales, for scale armour.", 7, 10, 0.12f, 0.35f, 0, 0),
    A("Lizard Pebbles", "Scales", SE, plates, 211, "Rounded pebble scales with fine granules between.", 11, 11, 0.09f, 0.7f, 0.35f, 0),
    A("Lizard Keeled", "Scales", SE, plates, 213, "Scales with a ridge along each.", 9, 13, 0.08f, 0.5f, 0.2f, 1),
    A("Crocodile Scutes", "Scales", SE, plates, 214, "Big domed keeled scutes in deep grooves.", 5, 6, 0.11f, 0.9f, 0.55f, 0.85f),
    A("Gecko Granules", "Scales", SE, plates, 215, "Very small round granules.", 30, 30, 0.07f, 1, 0.1f, 0),
    A("Giant Hide Plates", "Scales", SE, plates, 216, "Huge cracked plates for large creatures.", 4, 4, 0.14f, 0.4f, 1, 0),
    A("Snake Diamonds", "Scales", SE, diamonds, 221, "Flat diamond scales.", 9, 0.06f, 0, 0.45f, 0.05f, 1),
    A("Viper Keels", "Scales", SE, diamonds, 222, "Long keeled diamonds, as on a viper.", 8, 0.06f, 1, 0.3f, 0.1f, 1.7f),
    A("Python Smooth", "Scales", SE, diamonds, 223, "Smooth rounded scales packed close.", 11, 0.04f, 0, 1, 0.25f, 1),
    A("Snake Belly", "Scales", SE, belly, 231, "Wide bowed belly plates.", 9, 0.16f, 0.35f, 0, 0.3f),
    A("Grub Segments", "Scales", SE, belly, 232, "Soft rounded segments, for worms and larvae.", 12, 0.4f, 0.15f, 0, 0.6f),
    A("Turtle Shell", "Scales", SE, turtle, 241, "Shell plates with growth rings.", 3, 0.05f, 7, 0.7f, 0.5f),
    A("Tortoise Domes", "Scales", SE, turtle, 242, "Raised, deeply ringed tortoise plates.", 4, 0.08f, 5, 1, 0.9f),
    A("Horn Knobs", "Scales", SE, spikes, 251, "Blunt horn knobs over pebbled skin.", 6, 0.95f, 0.5f, 0.35f, 0.2f, 0.35f),
    A("Spiked Hide", "Scales", SE, spikes, 252, "Leaning horn spikes.", 8, 0.85f, 0.45f, 0.9f, 0.55f, 0.25f),
    A("Toad Knobs", "Scales", SE, spikes, 253, "Round knobs of mixed sizes.", 8, 0.95f, 0.65f, 0, 0, 0.4f),
    A("Thorn Field", "Scales", SE, spikes, 254, "Many small sharp thorns.", 13, 0.6f, 0.4f, 1, 0.75f, 0),

    // Fabric & Leather
    A("Plain Weave", "Fabric & Leather", SE, weave, 301, "Threads over one, under one.", 24, 1, 1, 1, 1, 0.1f),
    A("Canvas Weave", "Fabric & Leather", SE, weave, 302, "Coarse uneven threads of canvas.", 16, 1, 1, 1, 1, 0.65f),
    A("Basket Weave", "Fabric & Leather", SE, weave, 303, "Pairs of threads woven together.", 24, 1, 1, 1, 2, 0.1f),
    A("Twill", "Fabric & Leather", SE, weave, 304, "A diagonal weave.", 30, 2, 2, 1, 1, 0.15f),
    A("Denim", "Fabric & Leather", SE, weave, 305, "Fine slanted denim with uneven yarn.", 44, 3, 1, 1, 1, 0.55f),
    A("Burlap", "Fabric & Leather", SE, weave, 306, "Loose, rough sacking.", 10, 1, 1, 1, 1, 1),
    A("Stockinette Knit", "Fabric & Leather", SE, knit, 311, "The V stitches of plain knitting.", 10, 12, 0.72f, 0.7f, 0, 0.15f),
    A("Rib Knit", "Fabric & Leather", SE, knit, 312, "Knit and purl ribs, for cuffs and collars.", 12, 14, 0.72f, 0.6f, 1, 0.1f),
    A("Garter Knit", "Fabric & Leather", SE, knit, 313, "Rows of sideways bumps.", 10, 16, 0.6f, 0.6f, 2, 0.2f),
    A("Seed Stitch", "Fabric & Leather", SE, knit, 314, "A pebbly knit of alternating stitches.", 12, 16, 0.7f, 0.5f, 3, 0.25f),
    A("Cable Knit", "Fabric & Leather", SE, cable, 315, "Twisted cables on a knitted ground.", 3, 3, 0.42f, 1),
    A("Pebble Leather", "Fabric & Leather", SE, leather, 321, "Rounded pebble grain.", 15, 0.3f, 3, 0.3f, 0.4f, 1),
    A("Calf Leather", "Fabric & Leather", SE, leather, 322, "A fine tight grain.", 30, 0.34f, 4, 0.2f, 0.6f, 1),
    A("Creased Leather", "Fabric & Leather", SE, leather, 323, "Worn leather with deep creases.", 14, 0.22f, 4, 0.9f, 0.4f, 1),
    A("Knotted Net", "Fabric & Leather", SE, mesh, 331, "A diamond net with knots.", 8, 0.24f, 1, 1),
    A("Square Mesh", "Fabric & Leather", SE, mesh, 332, "A square open mesh.", 14, 0.32f, 0, 0),
    A("Tulle", "Fabric & Leather", SE, mesh, 333, "Very fine netting.", 28, 0.3f, 1, 0),
    A("Diamond Quilt", "Fabric & Leather", SE, quilt, 341, "Puffed diamonds with stitched seams.", 3, 1, 0.6f, 9, 0.5f),
    A("Square Quilt", "Fabric & Leather", SE, quilt, 342, "Stitched square pads.", 3, 0, 0.4f, 10, 0.3f),
    A("Padded Diamonds", "Fabric & Leather", SE, quilt, 343, "Full padded upholstery.", 2, 1, 1, 0, 1),
    A("Corduroy", "Fabric & Leather", SE, ribs, 351, "Soft raised cords.", 16, 0.22f, 0.65f, 0.1f),
    A("Ribbed Cloth", "Fabric & Leather", SE, ribs, 352, "Fine tight ribs.", 32, 0.1f, 0.25f, 0.15f),
    A("Felt", "Fabric & Leather", SE, fibres, 361, "Matted fibres in every direction.", 34, 2.6f, 0.16f, 0, 2, 0),
    A("Velvet Nap", "Fabric & Leather", SE, fibres, 362, "A short soft pile.", 64, 1.6f, 0.3f, 0, 0.4f, 0.5f),
    A("Suede", "Fabric & Leather", SE, noiseField, 363, "A soft mottled nap.", 24, 4, 0.75f, 0.25f, 0, 1),

    // Hard Surface
    A("Panel Grid", "Hard Surface", SE, panels, 401, "Square plates with bevelled gaps.", 4, 4, 0.05f, 0.5f, 0, 0),
    A("Panel Bricks", "Hard Surface", SE, panels, 402, "Offset oblong plates.", 3, 6, 0.08f, 0.6f, 0.5f, 0),
    A("Screwed Panels", "Hard Surface", SE, panels, 403, "Plates with a screw in each corner.", 2, 2, 0.04f, 0.3f, 0, 1),
    A("Tech Plates", "Hard Surface", SE, greeble, 411, "Irregular machine plating with hatches and slots.", 4, 0.5f, 0.7f, 0.7f),
    A("Dense Greeble", "Hard Surface", SE, greeble, 412, "Many small boxes and details.", 6, 0.4f, 0.9f, 1),
    A("Hull Plating", "Hard Surface", SE, greeble, 413, "Large plates, few details.", 3, 0.35f, 0.45f, 0.3f),
    A("Rivet Head", "Hard Surface", ST, fasteners, 1, "One domed rivet.", 0, 1, 1, 0.82f, 0),
    A("Flat Rivet", "Hard Surface", ST, fasteners, 1, "One flat rivet with a pressed ring.", 1, 1, 1, 0.85f, 0),
    A("Hex Bolt Head", "Hard Surface", ST, fasteners, 1, "A six-sided bolt on a washer.", 2, 1, 1, 0.66f, 1),
    A("Socket Screw", "Hard Surface", ST, fasteners, 1, "A screw with a hex socket.", 3, 1, 1, 0.72f, 1),
    A("Cross Screw", "Hard Surface", ST, fasteners, 1, "A cross-head screw.", 4, 1, 1, 0.72f, 1),
    A("Star Screw", "Hard Surface", ST, fasteners, 1, "A screw with a six point star socket.", 6, 1, 1, 0.72f, 1),
    A("Rivet Field", "Hard Surface", SE, fasteners, 1, "An even field of rivets.", 0, 6, 6, 0.55f, 0),
    A("Bolt Field", "Hard Surface", SE, fasteners, 1, "An even field of bolt heads.", 2, 4, 4, 0.6f, 1),
    A("Rivet Ring", "Hard Surface", ST, rivetRing, 1, "Rivets round a raised band.", 10, 0.72f, 0.11f, 1),
    A("Vent Slots", "Hard Surface", ST, vents, 1, "A plate of open slots.", 6, 0.42f, 0.68f, 0, 0),
    A("Louvres", "Hard Surface", ST, vents, 1, "A framed louvred vent.", 6, 0.72f, 0.6f, 1, 1),
    A("Round Grille", "Hard Surface", SE, holes, 1, "Round holes in rows, with rims.", 8, 0.36f, 0, 0, 1),
    A("Square Grille", "Hard Surface", SE, holes, 1, "Square holes in rows.", 8, 0.44f, 0, 4, 0),
    A("Perforated Sheet", "Hard Surface", SE, holes, 1, "Staggered round holes.", 12, 0.34f, 1, 0, 0),
    A("Honeycomb", "Hard Surface", SE, hexes, 421, "Thin hexagonal walls.", 7, 0.12f, 1, 0),
    A("Hex Tiles", "Hard Surface", SE, hexes, 422, "Hexagonal plates at slightly different heights.", 6, 0.08f, 0, 0.4f),
    A("Hex Studs", "Hard Surface", SE, hexes, 423, "Domed hexagonal studs.", 8, 0.1f, 2, 0.2f),
    A("Checker Plate", "Hard Surface", SE, checkerPlate, 1, "Raised lozenges, as on steel floor plate.", 6, 0.62f, 0.12f),
    A("Chevron Tread", "Hard Surface", SE, tread, 1, "Arrow tread for tyres and boots.", 5, 0.7f, 0.35f, 0.07f, 0),
    A("Block Tread", "Hard Surface", SE, tread, 1, "Tyre blocks with a centre groove.", 6, 0.35f, 0.35f, 0.14f, 4),
    A("Diamond Knurl", "Hard Surface", SE, knurl, 1, "Crossed knurling for grips.", 14, 1, 0.7f),
    A("Straight Knurl", "Hard Surface", SE, knurl, 1, "Straight ridges for dials and handles.", 20, 0, 0.5f),
    A("Turned Metal", "Hard Surface", ST, machined, 431, "The rings a lathe leaves (stamp).", 44, 0.6f, 0.3f),
    A("Brushed Metal", "Hard Surface", SE, fibres, 432, "Fine parallel brush marks.", 26, 7, 0.1f, 90, 0.02f, 0),
    A("Hammered Metal", "Hard Surface", SE, worleyField, 433, "Overlapping hammer dents.", 8, 0, 0.9f, 1, 0.15f),
    A("Circuit Traces", "Hard Surface", SE, circuit, 434, "Tracks and pads.", 14, 0.26f, 0.25f, 0),
    A("Circuit Chips", "Hard Surface", SE, circuit, 435, "Tracks with chips and their legs.", 12, 0.22f, 0.3f, 0.7f),

    // Nature
    A("Furrowed Bark", "Nature", SE, bark, 501, "Rough ridged bark.", 6, 0.7f, 0.35f, 0.65f, 0.5f, 0.25f),
    A("Plated Bark", "Nature", SE, bark, 502, "Flaking plates, as on pine.", 5, 0.35f, 1.1f, 0.5f, 0, 0.2f),
    A("Ridged Oak Bark", "Nature", SE, bark, 503, "Deep wandering ridges.", 4, 1.1f, 0.3f, 0.8f, 0.9f, 0.4f),
    A("Straight Grain", "Nature", SE, woodGrain, 511, "Even grain lines with pores.", 14, 0.4f, 0, 0.55f, 0.7f),
    A("Wavy Grain", "Nature", SE, woodGrain, 512, "Flowing grain.", 12, 1.9f, 0, 0.4f, 0.4f),
    A("Knotty Pine", "Nature", SE, woodGrain, 513, "Grain bending round knots.", 11, 0.7f, 3, 0.3f, 0.6f),
    A("Rough Rock", "Nature", SE, rock, 521, "Uneven broken stone.", 3, 6, 0.5f, 0.3f, 0, 0),
    A("Sharp Rock", "Nature", SE, rock, 522, "Angular faceted rock.", 3, 5, 0.3f, 0.2f, 0.85f, 0),
    A("Fractured Rock", "Nature", SE, rock, 523, "Split rock with open fissures.", 4, 5, 0.35f, 1, 0.45f, 0),
    A("Slate Layers", "Nature", SE, rock, 524, "Stepped layers of slate.", 2, 5, 0.35f, 0.2f, 0.15f, 1),
    A("Granite Grain", "Nature", SE, rock, 525, "Fine crystalline stone.", 14, 4, 0.2f, 0, 0.35f, 0),
    A("Mud Cracks", "Nature", SE, cracks, 531, "Dried earth with curled plates.", 5, 0.09f, 0.25f, 0.2f, 1, 0.3f),
    A("Stone Fissures", "Nature", SE, cracks, 532, "Long wandering cracks in stone.", 3, 0.045f, 0.65f, 0.75f, 0, 0.6f),
    A("Crazed Glaze", "Nature", SE, cracks, 533, "A fine web of cracks, as in old glaze.", 10, 0.035f, 0.2f, 0.5f, 0, 0),
    A("Basalt Columns", "Nature", SE, columns, 534, "Packed stone columns at many heights.", 7, 0.08f, 0.65f, 0.55f, 0.4f),
    A("Sand Ripples", "Nature", SE, ripples, 541, "Wind ripples on sand.", 9, 0.8f, 0.5f, 0.8f, 0.6f, 0),
    A("Wind Dunes", "Nature", SE, ripples, 542, "Large sharp-crested dunes.", 3, 1.2f, 0.7f, 0.3f, 0.15f, 0),
    A("Water Ripples", "Nature", SE, ripples, 543, "Crossing wavelets.", 6, 1.3f, 0, 0.5f, 0, 1),
    A("River Pebbles", "Nature", SE, pebbles, 551, "Smooth stones over finer grit.", 6, 0.74f, 0.35f, 0.2f, 0),
    A("Gravel", "Nature", SE, pebbles, 552, "Small rough stones.", 13, 0.68f, 0.6f, 0.7f, 0),
    A("Set Stones", "Nature", SE, pebbles, 553, "Flat-topped stones pressed together.", 5, 0.95f, 0.2f, 0.5f, 1),
    A("Moss Clumps", "Nature", SE, moss, 561, "Soft mounds of moss.", 5, 0.75f, 0, 0.5f),
    A("Lichen", "Nature", SE, lichen, 562, "Round ruffled crusts.", 5, 0.95f, 0.75f, 1),
    A("Leaf Litter", "Nature", SE, leaves, 571, "Fallen leaves on leaves.", 4, 1.1f, 0.5f, 1, 6, 0.35f),
    A("Ivy Cover", "Nature", SE, leaves, 572, "Broad leaves hanging one way.", 5, 0.85f, 0.7f, 0.3f, 4, 0),
    A("Single Leaf", "Nature", ST, leafStamp, 573, "One leaf with its veins (stamp).", 0.55f, 7, 0.4f, 0.3f),
    A("Layered Feathers", "Nature", SE, feathers, 581, "Rows of overlapping feathers.", 6, 8, 0.62f, 14, 0.3f, 0.4f),
    A("Single Feather", "Nature", ST, featherStamp, 583, "One feather with its quill (stamp).", 0.42f, 22, 0.55f, 0.4f),
    A("Short Fur", "Nature", SE, fibres, 591, "Short strands lying one way.", 26, 3.2f, 0.24f, 0, 0.25f, 0.5f),
    A("Fur Clumps", "Nature", SE, fibres, 592, "Longer fur gathered into tufts.", 22, 5, 0.24f, 0, 0.35f, 1.5f),
    A("Flowing Hair", "Nature", SE, fibres, 593, "Long fine strands.", 30, 7, 0.18f, 0, 0.12f, 0.35f),
    A("Grass Blades", "Nature", SE, fibres, 594, "Upright blades.", 12, 4, 0.36f, 180, 0.45f, 0.4f),
    A("Scratches", "Nature", SE, fibres, 595, "Random scratches, for wear and damage.", 8, 5, 0.08f, 60, 2, 0),
    A("Coral Polyps", "Nature", SE, coral, 601, "Ringed mouths of coral.", 9, 0.3f, 0.2f, 0.3f, 0),
    A("Sponge", "Nature", SE, coral, 602, "Irregular holes of many sizes.", 7, 0.38f, 0.35f, 0.7f, 1),
    A("Scallop Shell", "Nature", ST, shell, 611, "A ribbed fan shell (stamp).", 15, 0.65f, 0.5f, 140),

    // Noise
    A("Fine Noise", "Noise", SE, noiseField, 702, "Small-scale surface noise.", 16, 4, 0.6f, 0, 0, 1),
    A("Clouds", "Noise", SE, noiseField, 703, "Layered noise at every scale.", 3, 6, 0.55f, 0.35f, 0, 1),
    A("Billow", "Noise", SE, noiseField, 704, "Puffy lumps with sharp seams.", 6, 5, 0.5f, 0, 1, 1),
    A("Turbulence", "Noise", SE, noiseField, 705, "Churned, folded noise.", 5, 6, 0.55f, 0.2f, 3, 1),
    A("Ridged Noise", "Noise", SE, noiseField, 706, "Sharp crests and veins.", 4, 5, 0.5f, 0.15f, 2, 1),
    A("Marble Warp", "Noise", SE, noiseField, 707, "Warped bands.", 3, 5, 0.5f, 0.85f, 4, 1),
    A("Swirls", "Noise", SE, noiseField, 708, "Strongly twisted ridges.", 3, 3, 0.45f, 1, 2, 1),
    A("Streaks", "Noise", SE, noiseField, 709, "Long stretched noise.", 20, 4, 0.55f, 0, 0, 0.12f),
    A("Erosion Channels", "Noise", SE, noiseField, 710, "Running channels, as water leaves.", 8, 5, 0.55f, 0.6f, 2, 0.25f),
    A("Cell Points", "Noise", SE, worleyField, 721, "Pits at scattered points.", 8, 0, 1, 1, 0),
    A("Cell Bumps", "Noise", SE, worleyField, 722, "Crowded round bumps.", 9, 1, 0.9f, 1, 0.1f),
    A("Cell Borders", "Noise", SE, worleyField, 723, "Thin walls between cells.", 7, 2, 1, 1, 0.3f),
    A("Flat Shards", "Noise", SE, worleyField, 724, "Flat cells at random heights.", 7, 3, 1, 1, 0),
    A("Crystal Facets", "Noise", SE, worleyField, 725, "Tilted flat faces.", 6, 4, 1, 1, 0),
    A("Craters", "Noise", SE, craters, 731, "Impact craters with rims.", 3, 0.5f, 0.85f, 0.6f, 0.5f),
    A("Pockmarks", "Noise", SE, craters, 732, "Many small craters.", 7, 0.42f, 0.7f, 0.7f, 0.3f),
    A("Fine Speckle", "Noise", SE, speckle, 741, "Sand-like dots.", 48, 0.5f, 0.6f, 0.5f, 0.3f),
    A("Terraces", "Noise", SE, terraces, 743, "Stepped contour shelves.", 2, 7, 0.7f, 0.4f),

    // Ornament
    A("Chain Mail", "Ornament", SE, chainMail, 1, "Linked rings in rows.", 8, 16, 0.14f, 0.58f),
    A("Heavy Mail", "Ornament", SE, chainMail, 1, "Large thick rings.", 5, 10, 0.19f, 0.6f),
    A("Knot Lattice", "Ornament", SE, interlace, 1, "Straight bands woven over and under.", 3, 0.42f, 0, 0),
    A("Curved Strapwork", "Ornament", SE, interlace, 1, "Bowed double bands, interlaced.", 3, 0.55f, 1, 1),
    A("Arc Waves", "Ornament", SE, scallop, 1, "Rows of nested arcs.", 6, 12, 3),
    A("Shingles", "Ornament", SE, scallop, 1, "Rounded shingles in rows.", 5, 10, 1),
    A("Star and Cross Tile", "Ornament", SE, starTile, 1, "Eight point stars with bosses between.", 3, 0.26f, 0.035f, 1),
    A("Rosette Eight", "Ornament", ST, rosette, 1, "Eight petals round a boss (stamp).", 8, 1, 0.85f, 1, 0, 0.3f),
    A("Layered Rosette", "Ornament", ST, rosette, 1, "Three rings of petals.", 10, 3, 0.9f, 0.8f, 0, 0),
    A("Sunburst", "Ornament", ST, rosette, 1, "Pointed rays inside a ring of beads.", 20, 1, 0.7f, 0.6f, 1, 1),
    A("Beaded Flower", "Ornament", ST, rosette, 1, "A full flower with a beaded rim.", 13, 2, 0.95f, 1, 1, 0),
    A("Scroll Curls", "Ornament", ST, sScroll, 1, "A leafy S-scroll, curled at both ends.", 0.085f, 1.6f, 1),
    A("Filigree Medallion", "Ornament", ST, filigree, 1, "Fine wire curls around a boss, set with granules.", 0.024f, 1),

    // Symbols
    A("Heart", "Symbols", ST, symbol, 1, "A heart.", 0, 0, 0),
    A("Sun", "Symbols", ST, symbol, 1, "A sun with rays.", 2, 0, 0),
    A("Lightning", "Symbols", ST, symbol, 1, "A lightning bolt.", 3, 0, 0),
    A("Flame", "Symbols", ST, symbol, 1, "A flame.", 5, 0, 0),
    A("Paw Print", "Symbols", ST, symbol, 1, "An animal's paw print.", 6, 0, 0.6f),
    A("Gear Wheel", "Symbols", ST, symbol, 1, "A toothed wheel.", 7, 0, 0),
    A("Snowflake", "Symbols", ST, symbol, 1, "A six armed snowflake.", 8, 0, 0),
    A("Arrow", "Symbols", ST, symbol, 1, "An arrow pointing up.", 9, 0, 0),
    A("Shield", "Symbols", ST, symbol, 1, "A shield shape.", 11, 0, 0),
    A("Crown", "Symbols", ST, symbol, 1, "A three point crown.", 12, 0, 0),
    A("Anchor", "Symbols", ST, symbol, 1, "A ship's anchor.", 13, 0, 0),
    A("Compass Rose", "Symbols", ST, symbol, 1, "Eight points inside a circle.", 14, 0, 0),
    A("Spiral", "Symbols", ST, symbol, 1, "A single spiral.", 15, 0, 0),
    A("Eye", "Symbols", ST, symbol, 1, "A simple eye.", 16, 0, 0),
    A("Impact Hole", "Symbols", ST, impact, 17, "A chipped crater with forking cracks.", 0.2f, 7, 1),
    A("Claw Marks", "Symbols", ST, symbol, 1, "Three claw slashes.", 18, 0.04f, 0.8f),
    A("Bite Marks", "Symbols", ST, symbol, 1, "A ring of tooth dents.", 19, 0.05f, 0.8f),
    A("Skull Icon", "Symbols", ST, symbol, 1, "A plain skull sign.", 21, 0, 0),
    A("Digit 0", "Symbols", ST, glyph, 1, "The number 0.", 0, 0.09f, 0.6f),
    A("Digit 1", "Symbols", ST, glyph, 1, "The number 1.", 1, 0.09f, 0.6f),
    A("Digit 2", "Symbols", ST, glyph, 1, "The number 2.", 2, 0.09f, 0.6f),
    A("Digit 3", "Symbols", ST, glyph, 1, "The number 3.", 3, 0.09f, 0.6f),
    A("Digit 4", "Symbols", ST, glyph, 1, "The number 4.", 4, 0.09f, 0.6f),
    A("Digit 5", "Symbols", ST, glyph, 1, "The number 5.", 5, 0.09f, 0.6f),
    A("Digit 6", "Symbols", ST, glyph, 1, "The number 6.", 6, 0.09f, 0.6f),
    A("Digit 7", "Symbols", ST, glyph, 1, "The number 7.", 7, 0.09f, 0.6f),
    A("Digit 8", "Symbols", ST, glyph, 1, "The number 8.", 8, 0.09f, 0.6f),
    A("Digit 9", "Symbols", ST, glyph, 1, "The number 9.", 9, 0.09f, 0.6f),

    // Roll Tiles: repeat from top to bottom, for Roll stroke.
    A("Running Stitch", "Roll Tiles", RO, stitch, 801, "A line of straight stitches (use with Roll stroke).", 0, 4, 0.036f, 0.62f, 0, 0.08f),
    A("Zigzag Stitch", "Roll Tiles", RO, stitch, 802, "A zigzag seam.", 1, 4, 0.026f, 0.9f, 0.8f, 0.17f),
    A("Cross Seam", "Roll Tiles", RO, stitch, 803, "A seam of cross stitches.", 2, 5, 0.024f, 0.72f, 0.8f, 0.15f),
    A("Blanket Stitch", "Roll Tiles", RO, stitch, 804, "An edging stitch.", 3, 6, 0.024f, 1, 0.5f, 0.17f),
    A("Twin Needle Stitch", "Roll Tiles", RO, stitch, 805, "Two rows of stitches, as on jeans.", 4, 5, 0.026f, 0.72f, 0.9f, 0.14f),
    A("Overlock Stitch", "Roll Tiles", RO, stitch, 806, "A wrapped edge seam.", 5, 6, 0.019f, 1, 0.6f, 0.16f),
    A("Rope Twist", "Roll Tiles", RO, rope, 811, "A three strand rope.", 3, 4, 0.3f, 1, 1),
    A("Fine Cord", "Roll Tiles", RO, rope, 812, "A thin tight cord.", 2, 7, 0.18f, 0.5f, 1),
    A("Chain Links", "Roll Tiles", RO, chain, 1, "A linked chain.", 3, 0.24f, 0.13f),
    A("Heavy Chain", "Roll Tiles", RO, chain, 1, "A thick chain.", 2, 0.34f, 0.15f),
    A("Three Strand Braid", "Roll Tiles", RO, braid, 821, "A plait of three strands.", 4, 3, 0.36f, 0.7f),
    A("Flat Braid", "Roll Tiles", RO, braid, 822, "A wide plait of five strands.", 7, 5, 0.42f, 0.3f),
    A("Guilloche Band", "Roll Tiles", RO, waveBand, 1, "Crossing waves between rails.", 3, 2, 0.24f, 0.028f),
    A("Scroll Border", "Roll Tiles", RO, scrolls, 1, "Alternating curls on a running stem.", 2, 2.2f, 0.065f, 0),
    A("Filigree Border", "Roll Tiles", RO, scrolls, 1, "Fine curls with small tendrils between.", 4, 2.6f, 0.042f, 1),
    A("Bead Row", "Roll Tiles", RO, beads, 1, "A row of beads between rails.", 5, 0.17f, 0, 1),
    A("Bead and Reel", "Roll Tiles", RO, beads, 1, "Beads with flat discs between.", 3, 0.2f, 1, 0),
    A("Key Border", "Roll Tiles", RO, meander, 1, "A squared key pattern.", 3, 0.062f, 1),
    A("Zip Teeth", "Roll Tiles", RO, zipper, 831, "A closed zip with its tape.", 9, 0.12f, 1),
    A("Weld Bead", "Roll Tiles", RO, weld, 832, "A rough welded seam with spatter.", 9, 0.24f, 0.65f, 0.75f),
    A("Leaf Vine", "Roll Tiles", RO, vine, 834, "A winding stem with leaves.", 1, 3, 0.26f, 0.032f),
    A("Rivet Strip", "Roll Tiles", RO, fasteners, 1, "A line of rivets.", 0, 1, 3, 0.72f, 0),
};
#undef A

} // namespace

const std::vector<CatalogAlpha>& alphaCatalog() {
    static const std::vector<CatalogAlpha> all(std::begin(kCatalog), std::end(kCatalog));
    return all;
}

const std::vector<const char*>& alphaFamilies() {
    static const std::vector<const char*> f{"Basics", "Skin",     "Scales", "Fabric & Leather", "Hard Surface",
                                            "Nature", "Ornament", "Noise",  "Symbols",          "Roll Tiles"};
    return f;
}

void renderAlphaRows(const CatalogAlpha& a, int n, int y0, int y1, float* out) {
    const int ss = n <= 512 ? 2 : 1; // supersampled while a pixel is wider than the finest detail
    const float step = 1.0f / float(n * ss);
    for (int y = y0; y < y1; ++y)
        for (int x = 0; x < n; ++x) {
            float sum = 0.0f;
            for (int j = 0; j < ss; ++j)
                for (int i = 0; i < ss; ++i)
                    sum += a.kind->height((float(x * ss + i) + 0.5f) * step, (float(y * ss + j) + 0.5f) * step, a.p, a.seed);
            const float v = sum / float(ss * ss);
            out[size_t(y) * size_t(n) + size_t(x)] = std::isfinite(v) ? v : 0.0f;
        }
}

void stretchAlpha(const CatalogAlpha& a, std::vector<float>& values) {
    if (a.kind->stretch && !values.empty()) {
        const auto [mn, mx] = std::minmax_element(values.begin(), values.end());
        const float lo0 = *mn, span0 = std::max(*mx - *mn, 1e-6f);
        constexpr int kBins = 4096;
        std::vector<size_t> hist(kBins, 0);
        for (float v : values) ++hist[size_t(std::min(int((v - lo0) / span0 * float(kBins)), kBins - 1))];
        const size_t cut = values.size() / 2000; // the outermost 0.05% never set the range
        int b0 = 0, b1 = kBins - 1;
        for (size_t sum = 0; b0 < kBins - 1 && (sum += hist[size_t(b0)]) <= cut;) ++b0;
        for (size_t sum = 0; b1 > b0 && (sum += hist[size_t(b1)]) <= cut;) --b1;
        const float lo = lo0 + span0 * float(b0) / float(kBins), hi = lo0 + span0 * float(b1 + 1) / float(kBins);
        for (float& v : values) v = (v - lo) / std::max(hi - lo, 1e-6f);
    }
    for (float& v : values) v = std::clamp(v, 0.0f, 1.0f);
}

} // namespace sf
