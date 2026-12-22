// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The procedural material generator behind the built-in Lit Spheres. A look is a LitMaterial: a small set of
// plain parameters (colours, highlight size and strength, rim, subsurface wrap, toon steps, metal and environment,
// brushed-metal stretch, iridescence ...). shadeLitMaterial() turns one view-space normal into a colour, and
// generateLitSphere() paints that over a sphere image, so a whole material is still one texture fetch in the
// viewport. Every built-in is a preset of this one model (litMaterialPresets()); nothing is a third-party image.
// The same struct is what the Material editor edits and what "My materials" saves (litMaterialToJson).
#pragma once

#include "core/LitSphere.h"

#include <glm/glm.hpp>

#include <string>
#include <vector>

namespace sf {

struct LitMaterial {
    // Which shared light the model uses; Sculpt and SoftClay are the two hand-tuned readability lights.
    enum class Light { Shared, Sculpt, SoftClay };
    // What the studio reflection of a metal (or a glossy look's mirror part) shows.
    enum class Env { Studio, Warm, Dark, Outdoor, Soft };
    // Shaded: the lighting model. NormalColor: the view-space normal as red, green, blue (a reading aid).
    enum class Mode { Shaded, NormalColor };

    const char* name = "";
    const char* family = ""; // the heading the browser groups it under
    const char* note = "";   // one line for the tooltip when the name alone does not say what it is for
    glm::vec3 albedo{0.5f};  // linear base colour
    float wrap = 0.0f;       // diffuse wrap: soft, waxy lights wrap round the terminator
    glm::vec3 subsurface{0.0f}; // colour bleeding into the shadow edge
    float specular = 0.0f, shininess = 0.0f; // tight highlight: strength, tightness (exponent)
    glm::vec3 rim{0.0f};     // colour of the rim / fresnel glow at grazing angles
    float metal = 0.0f;      // 0 = dielectric, 1 = pure environment reflection
    float roughness = 0.0f;  // blurs the environment (metals)
    Light light = Light::Shared;
    LitSphereCavity cavity{};

    // --- Added by the generator (the defaults reproduce the first eight looks exactly) ---
    glm::vec3 shadow{0.0f};  // colour of the unlit side (as a multiple of albedo). Toon: the colour of the darkest band
    glm::vec3 keyColor{1.0f}, fillColor{1.0f};
    float fillStrength = 0.2f;
    glm::vec3 sky{0.12f}, ground{0.06f}; // ambient from above / below, as a multiple of albedo
    glm::vec3 keyDir{-0.45f, 0.6f, 0.65f}; // view space; normalised on use (a back light has z < 0)
    glm::vec3 highlight{1.0f}; // colour of the tight highlight
    float spec2 = 0.0f, shin2 = 8.0f; // a broad sheen lobe under it: strength, tightness
    float rimPower = 3.0f;
    float translucency = 0.0f;  // light glowing through into the shadow side (uses `subsurface`)
    glm::vec3 metalTint{1.0f};  // multiplies the reflection (gold, copper ...)
    Env env = Env::Studio;
    float iridescence = 0.0f;   // thin-film colour that shifts with the angle (0..1)
    int toonSteps = 0;          // 0 = smooth; 2..6 = hard bands
    float toonSoftness = 0.03f; // band edge width
    float outline = 0.0f;       // ink line at the silhouette: width in n.z (0 = none)
    glm::vec3 outlineColor{0.02f};
    glm::vec3 fog{0.0f};        // colour the surface fades to where it turns away from the viewer
    float fogAmount = 0.0f;
    float exposure = 1.0f, saturation = 1.0f;
    Mode mode = Mode::Shaded;
    float diffuseExp = 2.0f;    // how fast light falls off with the slope: higher = harder planes (form reading)
};

// Linear colour from an sRGB hex such as 0xd9a07c.
glm::vec3 linearFromHex(unsigned hex);

// The colour (linear, unclamped) of normal `n` (unit, view space, +z towards the viewer).
glm::vec3 shadeLitMaterial(const LitMaterial& m, const glm::vec3& n);

// The built-in looks, in index order (the first eight keep their old places). Never changes while the app runs.
const std::vector<LitMaterial>& litMaterialPresets();
// The preset behind a built-in Lit Sphere, or null.
const LitMaterial* litMaterialPreset(int index);
// `size` x `size` RGBA8, as generateLitSphere, for any material (the editor's live preview ball).
std::vector<uint8_t> generateLitMaterial(const LitMaterial& m, int size = 256);

// The families, in the order the browser lists them.
const std::vector<std::string>& litMaterialFamilies();
const char* litsphereFamily(int index); // "" for custom Lit Spheres
const char* litsphereNote(int index);   // a one-line tooltip for the looks that need one, else ""

// Names are stable ids. JSON (compact) round trip for "My materials" and project files; unknown keys are ignored,
// missing ones keep the defaults, and values are clamped to their ranges. False with `error` on text that isn't JSON.
std::string litMaterialToJson(const LitMaterial& m);
bool litMaterialFromJson(const std::string& json, LitMaterial& out, std::string& error);
// A fixed-size description of every editable parameter, for the editor: label, range and where it lives.
struct LitParamInfo {
    const char* key;     // JSON key
    const char* label;   // English label (shown through tr())
    const char* group;   // "Colour", "Highlight", "Edge", "Metal", "Style"
    float lo, hi;
    int components;      // 1 = float, 3 = colour (or a direction)
    bool editor = true;  // false: saved with the material but not a slider (lighting set-up details)
};
const std::vector<LitParamInfo>& litMaterialParams();
// Reads/writes parameter `key` (component 0..2) of `m`; false for an unknown key.
bool litMaterialGet(const LitMaterial& m, const std::string& key, int component, float& out);
bool litMaterialSet(LitMaterial& m, const std::string& key, int component, float value);

} // namespace sf
