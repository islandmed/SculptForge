// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The lighting of an Eevee render (the render bridge's Blender path): the Eevee settings an artist reaches for, one to one:
// Exposure and view transform, the World (a colour or a built-in environment, its strength and rotation) and a list of
// lights (kind, where, power, size, colour, on/off). Studio, Rim and Outdoor are starting points that fill these values.
// One value type for the Render window, the project (Document::projectSettings["render_eevee"]), render_bridge (the app's
// command, sculptforge-cli and the AI assistant's tool: the same keys, eeveeParams()) and job.json (jobFields()).
// Pure: no GL, no Blender (tests/test_render_blender.cpp).
#pragma once

#include "core/Commands.h"
#include "core/Json.h"

#include <glm/glm.hpp>

#include <array>
#include <string>
#include <vector>

namespace sf {
struct Document;
}

namespace sf::renderbridge::blender {

enum class Look; // (RenderBlender.h)

constexpr int kMaxEeveeLights = 8;

struct EeveeLight {
    std::string kind = "area"; // area | sun | point
    bool on = true;
    float azimuth = 0.0f;      // degrees around the model as the camera sees it: 0 in front (behind the camera), + to the right
    float elevation = 30.0f;   // degrees above the model's middle
    float distance = 4.0f;     // in model radii (moving a light never changes how bright it is; the sun has no distance)
    float power = 100.0f;      // area / point: watts for a model of radius 1 (scaled with the model); sun: its strength
    float size = 1.0f;         // area / point: in model radii; sun: its angular size in degrees
    glm::vec3 colour{1.0f};
    bool shadow = true;        // the light casts a shadow
};

struct EeveeLighting {
    std::string look = "studio";        // the preset these values started from (studio | rim | outdoor | studio_clay)
    float exposure = 0.0f;              // EV
    std::string viewTransform = "standard"; // standard | filmic | agx
    std::string worldType = "colour";   // colour | sky | sunset | overcast | softboxes | hdri (built from nodes: no image files)
    std::string environment = "studio"; // hdri: a viewport environment (core/EnvironmentMath.h environments() id); its light
                                        // goes to Blender as numbers (environmentRadiance), never as the image file
    glm::vec3 worldColour{0.62f};       // a flat world's colour, else the tint of the environment
    float worldStrength = 0.25f;
    float worldRotation = 0.0f;         // degrees about the up axis (the environments with a bright side or box)
    float lightStrength = 1.0f;         // a trim over every light's power
    float lightAngle = 0.0f;            // a trim: degrees every light is turned around the model
    std::vector<EeveeLight> lights;

    bool operator==(const EeveeLighting& o) const;
};

const char* const* eeveeWorldTypes(int& count);     // {"colour", "sky", ...}
const char* eeveeWorldLabel(const std::string& type); // "Flat colour", "Sky", ...
const char* const* eeveeViewTransforms(int& count);
const char* eeveeViewTransformLabel(const std::string& id);
const char* eeveeKindLabel(const std::string& kind);

// The starting points: Studio, Rim, Outdoor, Studio clay (calibrated on a mid-grey and a skin-tone Part; sf_render.py header).
EeveeLighting presetLighting(Look look);
EeveeLighting presetLighting(const std::string& lookId); // an unknown id gives Studio

// What the viewport's lighting holds, as plain numbers (the app fills it from its RenderSettings): the added view lights
// (directions in the camera's frame, as the Eevee lights have them), or the Lit Sphere / studio light when none is added.
struct ViewportLight {
    float yaw = 0.0f, pitch = 0.0f; // degrees, + to the right / up
    glm::vec3 colour{1.0f};         // linear
    float intensity = 1.0f;         // 0..3
    bool shadows = false;
};
struct ViewportLighting {
    std::string environment;             // PBR: the environment's id (it lights the view); "" for Lit Sphere / studio
    int litSphere = -1;                  // Lit Sphere view: its material (core/LitSphere.h); -1 = the studio shading
    float mainAmbient = 0.0f;            // the Lit Sphere / studio light's ambient lift
    std::vector<ViewportLight> lights;
    float mainYaw = 0.0f, mainPitch = 0.0f, mainIntensity = 1.0f; // used when `lights` is empty
    float balance = 1.0f;                // viewLightsBalance(lights): the factor the viewport scales the lights by
    float exposure = 0.0f;               // stops
    std::string toneMap = "aces";        // aces | agx | reinhard | none
    float environmentRotation = 0.0f;    // degrees
};
// The Eevee options a viewport setup stands for. Lights, exposure and rotation copy over (a light's watts are
// kWattsPerViewIntensity x its intensity: the same brightness on the model); the tone map goes to the nearest view transform
// Blender has (ACES -> Filmic, AgX -> AgX, else Standard). A PBR view's environment becomes an "hdri" world at strength 1
// (it lights the model as in the view; the view's own studio light is not used under PBR); a Lit Sphere view keeps
// `current`'s world and adds its studio light. A Lit Sphere view's image becomes its light (litSphereLighting). Shadow strength
// and softness, ambient occlusion, roughness and cavity are not read.
// Filmic sits darker than the viewport's ACES curve: the view's ACES becomes Filmic this many EV up (Blender 5.2, measured on a
// clay head under Studio clay and the PBR default: face brightness within 2%).
constexpr float kFilmicForAces = 0.7f;
constexpr float kWattsPerViewIntensity = 140.0f; // measured in Blender 5.2: an area light at distance 4 lights a facing model as a view light of 1
EeveeLighting lightingFromViewport(const ViewportLighting& v, const EeveeLighting& current);

// A Lit Sphere view as Eevee options: its image, read as the light on our clay per normal facing the camera (the view turns
// it by the light's yaw / pitch and scales it by its intensity), fitted by a flat world and one soft key light (camera frame:
// the image turns with the view) that come closest; Standard view transform at 0 EV, as the Lit Sphere is shown.
void litSphereLighting(const ViewportLighting& v, EeveeLighting& l);

// An "hdri" world's light: environment `id`'s radiance as nine spherical-harmonic coefficients (linear RGB, the
// environment's own frame: Y up, before its rotation; the basis of core/EnvironmentMath.h shBasis). That is the light the
// viewport's diffuse shading uses (irradianceSH9 is these with the cosine lobe), so the model is lit as in the view; sharp
// reflections of the image are not carried. Loads the environment once per id (cached); an unknown or unreadable one
// falls back to the generated Studio, and `used` says which was used.
std::array<glm::vec3, 9> environmentRadiance(const std::string& id, std::string* used = nullptr);

// Every value into its range; unknown names back to the defaults; at most kMaxEeveeLights lights.
void clampLighting(EeveeLighting& l);

// The project's / saved form. fromJson is tolerant (a missing key keeps `base`'s value) and clamps.
Json lightingToJson(const EeveeLighting& l);
EeveeLighting lightingFromJson(const Json& j, const EeveeLighting& base);

// The lighting for a document: its project's saved one, else the preset `lookId` gives.
EeveeLighting documentLighting(const Document& doc, const std::string& lookId);
void storeDocumentLighting(Document& doc, const EeveeLighting& l); // marks the document modified when it changed

// render_bridge's Eevee keys (the app's command, sculptforge-cli and the assistant all list these).
std::vector<ParamSpec> eeveeParams();
// Applies them on top of `l` (`look` first, which restarts from that preset). "" or the sentence for a bad value.
std::string applyEeveeArgs(EeveeLighting& l, const Args& a);

// The job.json lines for these values (with lightStrength and lightAngle applied), each ending ",\n". An "hdri" world
// carries `sh` (environmentRadiance) as its "sh" list; without it, the world goes as a flat colour.
std::string lightingJobFields(const EeveeLighting& l, const std::array<glm::vec3, 9>* sh = nullptr);

} // namespace sf::renderbridge::blender
