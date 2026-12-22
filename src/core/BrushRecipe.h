// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// A brush recipe describes a sculpting brush as data: how the surface moves,
// the shape of the tip, surface texture, stroke behaviour and masking. Recipes
// are what artists (or the AI brush assistant) create; they are saved as
// shareable .sfbrush JSON files and never contain executable code.
#pragma once

#include "core/Json.h"
#include "core/PenPressure.h"

#include <string>
#include <vector>

namespace sf {

// Where a brush in the library came from (see core/BrushLibrary.h). Precedence
// for brushes of the same name: user library > studio folders > built-in.
enum class BrushSource {
    Session, // made this session and not in the library (brush_create, brush_load, an AI reply not yet saved)
    Builtin, // ships with SculptForge
    User,    // the artist's own library (<app data>/brushes), saved automatically
    Studio,  // a read-only shared folder from SCULPTFORGE_BRUSH_PATH
    Gallery, // installed from the community gallery (lives in the user library)
    Project, // came with an opened .sfproj and differs from (or is not in) the library
    Pack,    // from an installed pack (core/Pack.h): read-only, like a studio brush
};
const char* brushSourceName(BrushSource source); // "session", "built-in", "user", "studio", "gallery", "project"

struct BrushOrigin {
    BrushSource source = BrushSource::Session;
    std::string path; // the .sfbrush file it was loaded from or is saved to (user, gallery, studio)
    // A built-in or studio brush of the same name this user/gallery brush hides (Session = none).
    BrushSource overrides = BrushSource::Session;
    std::string pack; // Pack: the pack's name (the lists show it as the brush's tag)
};

struct BrushRecipe {
    enum class Direction { Normal, Inflate, View, Stroke };
    enum class Plane { None, Clay, Flatten, Fill, Scrape };
    enum class Pattern { None, Noise, Scales, Ridges, Pores, Cracks };

    std::string name = "Custom Brush";
    std::string description;

    // Every effect off: a stroke moves no vertex until a value is raised (Brush > New blank brush).
    static BrushRecipe blank(std::string name);

    // Surface motion
    Direction direction = Direction::Normal;
    float depth = 0.5f;       // -1..1: positive builds up, negative carves
    Plane plane = Plane::None;
    float planeAmount = 0.5f; // 0..1
    float pinch = 0.0f;       // -1..1: pulls surface toward the stroke centre line (crisp edges)
    float drag = 0.0f;        // 0..1: smears the surface along the stroke
    float smooth = 0.0f;      // 0..1: relaxes the surface after each dab

    // Tip shape
    float hardness = 0.0f;     // 0 = soft airbrush edge, 1 = hard stamp edge
    float tipSharpness = 0.0f; // 0 = rounded, 1 = needle-like point

    // Surface texture
    Pattern pattern = Pattern::None;
    float patternScale = 0.3f;  // feature size as a fraction of brush radius (0.03..2)
    float patternAmount = 0.0f; // 0..1

    // Stroke
    float spacing = 0.15f;      // dab spacing as a fraction of brush size (0.02..2)
    float jitter = 0.0f;        // 0..1 random scatter of dabs
    float pressureCurve = 1.0f; // 0.3..3: >1 needs a harder press, <1 responds to light touch

    // Masking
    bool frontFacesOnly = false;
    // Falloff options (DabParams::connectedOnly / viewFalloff), on with the app's own or on their own. Written to
    // the recipe's JSON only when on, so other recipes' files stay as they were.
    // Pinching carves (Crease Line, Engrave...): the groove stops deepening and tightening once the mesh can't hold it (Sculpt.cpp,
    // kGrooveSoft). Off: it cuts on, to the model's far side. Written to the JSON only when off. Not with Dynamic on.
    bool stopAtMeshDepth = true;
    bool connectedOnly = false;
    bool viewFalloff = false;
    // Hard-surface planes (Crisp Flatten; thanks _tfx on Discord). Written to the JSON only when on.
    // planeLock: the plane is taken at the stroke's first dab and kept for the whole stroke (off: it follows the
    // surface under each dab). crispEdge: the tip is full strength out to a hard edge with a thin anti-aliased band
    // (about two and a half vertices wide, so the boundary doesn't stair-step), and the plane pulls all the way at the
    // default Intensity (Hardness and Tip sharpness don't apply).
    bool planeLock = false;
    bool crispEdge = false;
    float cavityMask = 0.0f; // -1..1: >0 only affects cavities, <0 only ridges/peaks

    // The built-in alpha (core/BrushAlpha.h) the brush starts with the first time it is picked; empty = whatever
    // alpha is on. Written to the JSON only when set. An unknown name is dropped.
    std::string alpha;
    bool alphaFollow = false; // the alpha turns along the stroke (Alpha > Follow stroke direction) on that first pick
    bool alphaRoll = false;   // Stroke > Roll (core/RollStroke.h) on that first pick: the alpha is laid along the stroke as one strip
    float alphaAngle = 0.0f;  // Alpha > Angle (degrees, -180..180) and Angle jitter (0..180) on that first pick (#136);
    float alphaJitter = 0.0f; // written only when not 0. Save Brush Settings writes all three from the brush's live ones
    // Pen pressure > Size / Strength for this brush (#122, core/PenPressure.h): what it starts with, and what Brush
    // Lab sets. Written to the JSON only when not Use global.
    PenPressure pressureSize = PenPressure::Global;
    PenPressure pressureStrength = PenPressure::Global;

    // Library bookkeeping, not part of the recipe: never written by toJson().
    BrushOrigin origin;
    // Stable identity of a brush file in the library (written to the .sfbrush by the library, not by toJson, so brush
    // codes and projects never carry it): a shelf slot finds its brush by it after a rename or a move. Empty = none yet.
    std::string id;

    void clamp();
    // Numeric parameter by key (see recipeParams()), or nullptr.
    float* field(const std::string& key);
    // Enum parameters as indices into RecipeParam::options.
    int enumIndex(const std::string& key) const;
    void setEnumIndex(const std::string& key, int index);
    Json toJson() const;
    // Lenient: missing keys keep their current values, values are clamped.
    void applyJson(const Json& j);
    static BrushRecipe fromJson(const Json& j);

    bool save(const std::string& path, std::string& error) const;
    static bool load(const std::string& path, BrushRecipe& out, std::string& error);
};

// Describes each recipe parameter once, for UI, AI schema and commands.
struct RecipeParam {
    const char* key;
    const char* label;
    const char* help; // written for artists
    enum class Kind { Float, Enum, Bool } kind;
    float min = 0.0f, max = 1.0f;
    std::vector<const char*> options; // Enum values
};
const std::vector<RecipeParam>& recipeParams();

// JSON Schema (structured-output compatible: all keys required, no
// additionalProperties, ranges given in descriptions).
Json recipeJsonSchema();

// The built-ins: the seven classic recipes, then the brush packs (core/BrushPacks.h; origin.pack names the pack).
std::vector<BrushRecipe> builtinBrushRecipes();

} // namespace sf
