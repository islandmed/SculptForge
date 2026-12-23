// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Lighting presets (Material > Viewport Shading > Lighting presets): the whole lit look of the viewport as one value,
// so it can be applied, saved under a name, handed to a friend as a small text file, and read by the Eevee render
// options ("Use viewport lighting"). The same keys serve the `lighting_preset` command, the files and the project:
//
//   shading (lit_sphere | pbr), environment (a name from the Environment list), rotation (degrees),
//   environment_fixed (world | view), exposure (EV), tone_map (aces | agx | reinhard | none), background (bool),
//   background_blur, roughness, metallic, cavity,
//   shadows (on | off | auto), shadow_strength (0-2), shadow_softness, ao (on | off | auto), ao_strength, ao_softness,
//   lit_sphere_occlusion (bool: shadows and AO with Lit Sphere shading too),
//   litsphere (the Lit Sphere material's name; empty: leave it as it is),
//   light { yaw, pitch, intensity, ambient }            (the Lit Sphere / studio light),
//   lights [ { role (key | fill | rim), yaw, pitch, color [r, g, b] (display sRGB 0-1), intensity, shadows } ]
//
// Plain data with no GL, so it is testable and the same everywhere (app/PanelLighting.cpp applies and reads it).
#pragma once

#include "core/EnvironmentMath.h"
#include "core/Json.h"

#include <string>
#include <vector>

namespace sf {

struct LightingLight {
    std::string role = "key";       // key, fill or rim
    float yaw = 0.0f, pitch = 0.0f; // degrees, view space (as ViewLight)
    float color[3] = {1, 1, 1};     // display sRGB, 0-1
    float intensity = 1.0f;         // 0-3
    bool shadows = false;
};

struct LightingPreset {
    std::string name;
    bool builtin = false; // ours (not saved with the member's own, can't be renamed or deleted)
    bool pbr = false;
    std::string environment = "studio";
    float rotation = 0.0f, exposure = 0.0f;
    bool environmentFixedToView = false;
    ToneMap toneMap = ToneMap::Aces;
    bool background = false;
    float backgroundBlur = 0.4f;
    float roughness = 0.45f, metallic = 0.0f, cavity = 0.5f;
    int shadows = -1, ao = -1; // -1 auto (by the hardware tier), 0 off, 1 on
    float shadowStrength = 1.0f, shadowSoftness = 0.35f, aoStrength = 0.8f, aoSoftness = 0.4f;
    bool occlusionInLitSphere = false;
    std::string litsphere; // empty: the Part's material stays
    float lightYaw = 0.0f, lightPitch = 0.0f, lightIntensity = 1.0f, lightAmbient = 0.0f;
    std::vector<LightingLight> lights;

    bool sameLook(const LightingPreset& o) const; // every value but the name (a little tolerance; no litsphere matches any)
};

constexpr int kMaxPresetLights = 4; // = kMaxViewLights

// The presets that ship, in list order (Studio clay first).
const std::vector<LightingPreset>& builtinLightingPresets();
const LightingPreset* findBuiltinLightingPreset(const std::string& name); // case-insensitive

Json lightingPresetToJson(const LightingPreset& p);
// Reads one preset; unknown keys are ignored, a missing key keeps `base`'s value, numbers are clamped to their range.
// False (with `error`) when it is not an object, or a word is not one it knows.
bool lightingPresetFromJson(const Json& j, const LightingPreset& base, LightingPreset& out, std::string& error);

// A file of presets: { "sculptforge_lighting_presets": 1, "presets": [ {name, ...}, ... ] }. A single preset's object
// (with its "name") is read too, so one can be pasted from the command's output.
std::string lightingPresetsToText(const std::vector<LightingPreset>& list);
bool lightingPresetsFromText(const std::string& text, std::vector<LightingPreset>& out, std::string& error);

// A free name: `wanted` if no preset in `names` has it (case-insensitive), else "wanted 2", "wanted 3"...
std::string uniqueLightingPresetName(const std::string& wanted, const std::vector<std::string>& names);

} // namespace sf
