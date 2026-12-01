// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Material Recipes: a stack of Fill layers (core/LayerStack.h) saved as a small JSON file (.sfmaterial) that can
// be laid onto any Part with a texture. The built-in recipes are data files in assets/materials, embedded in the
// program: Worn Metal, Painted Edges, Dirt and Dust, Rusted Iron. Because their masks read the Part's Mesh Maps,
// the same recipe wears each model where it would wear: edges, crevices, surfaces facing up.
//
//   { "format": "sculptforge-material-recipe", "version": 1, "id": "worn_metal", "name": "Worn Metal",
//     "description": "...", "layers": [ { "name": "Steel", "fill": <fillLayerJson> }, ... ] }   // bottom to top
//
// Version 2 adds an optional "material" object beside "layers": the Part's own look (core/PartGlass.h), laid on the
// active Part whether or not it has a texture. The built-ins Clear Glass, Water, Diamond and Frosted Glass are material-
// only recipes. A version 2 file has at least one of "layers", "material" (or a texture set's "set", core/MaterialSet.h,
// agreed with the material library: one version 2 schema). Version 1 files are unchanged; a build older than this reads a
// version 2 file as "from a newer SculptForge" and does nothing else with it.
//
//   { "format": "sculptforge-material-recipe", "version": 2, "id": "frosted_glass", "name": "Frosted Glass",
//     "description": "...",
//     "material": { "transmission": 1.0, "ior": 1.5, "tint": [1, 1, 1], "thickness_scale": 1.0, "roughness": 0.4 } }
#pragma once

#include "core/Json.h"
#include "core/PartGlass.h"

#include <string>
#include <vector>

namespace sf {

class CommandRegistry;
struct Document;
struct PaintTexture;

constexpr const char* kMaterialRecipeExtension = ".sfmaterial";
constexpr int kMaterialRecipeVersion = 2;

struct MaterialRecipe {
    std::string id, name, description;
    Json layers;              // array of {name, fill} (empty: a material-only recipe)
    bool hasMaterial = false; // the recipe sets the Part's own look
    PartGlass material;       // ... this one (clamped; transmission 0 = an ordinary Part)
};

// The "material" object of a version 2 recipe <-> the Part's look: {transmission, ior, tint [r,g,b] (display sRGB),
// thickness_scale (PartGlass::depth), roughness}. Missing keys keep `out`'s values; false when `j` isn't an object.
bool recipeMaterialFromJson(const Json& j, PartGlass& out);
Json recipeMaterialJson(const PartGlass& g);

// The built-in recipes, in order.
const std::vector<MaterialRecipe>& builtinMaterialRecipes();
// By id or name (any case); null when unknown.
const MaterialRecipe* findMaterialRecipe(const std::string& text);
bool parseMaterialRecipe(const std::string& text, MaterialRecipe& out, std::string& error);
// The recipe of a texture's Fill layers (bottom to top), as file text; with `glass` active (the Part's own look) a
// version 2 file with its "material", else version 1 as always.
std::string materialRecipeText(const PaintTexture& tex, const std::string& name, const PartGlass& glass = PartGlass());
// Adds the recipe's Fill layers on top of the active Part's layers (one undo step), turning on the channels it
// needs, and evaluates them (baking Mesh Maps first, or in the background in the app); a recipe's "material" sets
// the Part's own look (its own undo step, in the Part's history), with no texture needed.
bool applyMaterialRecipe(Document& doc, const MaterialRecipe& recipe, std::string& message);

// material_recipe (apply / list / save).
void registerMaterialRecipeCommands(CommandRegistry& registry);

} // namespace sf
