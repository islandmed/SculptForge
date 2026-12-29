// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The library of exact parts (bolt, flange, vent, ...): each a recipe of our own for core/ExactPart.h with a few named
// measures. A part placed on the sculpt is an ordinary Part; it also keeps which recipe and measures made it
// (Part::recipe), so its sliders come back when it is picked again. Its place, size and turn are read off its own
// points (fitPartRecipe), so moving it or undoing a slider needs nothing kept in step, and a part that was sculpted on
// is known by not fitting any more.
#pragma once

#include "core/Commands.h"
#include "core/ExactPart.h"
#include "core/PartRecipeUse.h"

#include <memory>
#include <string>
#include <vector>

#include <glm/mat4x4.hpp>

namespace sf {

class Json;
class Mesh;
struct Document;
struct Part;

struct PartMeasure {
    const char* id;    // the recipe's variable
    const char* label; // English; the UI translates it
    const char* unit;  // "mm", "" (a count) or "°"
    float min, max, def, step;
    bool more = false; // behind More
};

struct PartRecipe {
    const char* id;    // saved in projects: never renamed
    const char* name;  // English; the UI translates it
    const char* words; // what else people search for
    std::vector<PartMeasure> measures;
    const char* text;    // makes `part`; the sculpt's surface is z = 0
    const char* outline; // makes `part` for Cut out: the plain shape, through the surface
};

const std::vector<PartRecipe>& partRecipes();
const PartRecipe* findPartRecipe(const std::string& id);

float partMeasure(const PartRecipeUse& use, const PartMeasure& m); // its value, in range and on its step
std::string partRecipeText(const PartRecipeUse& use);              // "" for an unknown recipe

// The finished mesh (metres, +Y out of the surface at the origin), evenly split. The last ones are kept, so asking
// again is free: the app builds on a worker and the command then finds it here. Null with `error`; that is kept too, so
// only a cancelled build is ever tried again.
using RecipeMesh = std::shared_ptr<const ExactPartMesh>;
RecipeMesh buildPartRecipe(const PartRecipeUse& use, std::string& error, const std::atomic<bool>* cancel = nullptr);
bool partRecipeReady(const PartRecipeUse& use); // buildPartRecipe would answer at once
int partRecipeBuildsHere();                     // how many this thread had to build itself (tests: none on the app's own)
void forgetPartRecipesForTest();                // as in a new session: nothing kept, the engine not compiled

struct PartRecipeFit {
    PartRecipeUse use;
    RecipeMesh mesh;
    std::vector<glm::dmat4> places; // one for the part and one for each symmetry copy: recipe -> the Part's mesh
};
// Which recipe `part` still is, and where its pieces stand. False when it never was one or was sculpted on.
// `points` / `triangles`: the Part's mesh (the active Part's is the Document's).
bool fitPartRecipe(const Part& part, const std::vector<glm::vec3>& points, const std::vector<glm::uvec3>& triangles, PartRecipeFit& out);
// The same for the app's own thread: it never builds. NotReady: build `missing` on a worker, then ask again.
enum class PartFit { Fits, No, NotReady };
PartFit fitReadyPartRecipe(const Part& part, const std::vector<glm::vec3>& points, const std::vector<glm::uvec3>& triangles, PartRecipeFit& out,
                           PartRecipeUse& missing);

// The pieces of the live preview and of the commands: the recipe standing at every place; the places changed in the recipe's
// own space (so symmetry copies follow): size, a turn about its axis in degrees, depth in scene units; and how far a part sinks so
// that its rim closes with a curved surface (0 or less).
Mesh partRecipeMesh(const ExactPartMesh& r, const std::vector<glm::dmat4>& places);
void adjustPartPlaces(std::vector<glm::dmat4>& places, double scale, double turn, double depth);
float partRecipeSink(Document& doc, const ExactPartMesh& r, const glm::vec3& at, const glm::vec3& n, float scale);
glm::vec3 partRecipeExtent(const ExactPartMesh& r);

Json partRecipeUsesToJson(const std::vector<PartRecipeUse>& uses);
std::vector<PartRecipeUse> partRecipeUsesFromJson(const Json& j); // unknown recipes and damaged values are left out

// parts_list, parts_place, parts_set, parts_finish.
// Would this parts_* command have to build a shape first? `missing`: the next one. Build it on a worker and ask again; false: run it now.
bool partCommandMissing(const Document& doc, const std::string& name, const Args& args, PartRecipeUse& missing);
void registerPartRecipeCommands(CommandRegistry& registry);

} // namespace sf
