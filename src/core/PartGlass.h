// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Glass, water and diamond as a Part's own look (Part::glass): how see-through it is, how strongly it bends light
// (the index of refraction, which sets how much of the environment it reflects at a glancing angle), the colour
// it takes on through its thickness, and how frosted it is (roughness). The viewport draws it as Fresnel-weighted
// glass over the opaque scene behind it, that scene shifted by the refracted view ray in screen space and blurred
// by the roughness (render/Renderer.cpp); nothing is ray traced, and only what is on screen can show through
// bent: dispersion and caustics are what the Render Bridge is for. Saved in projects and written to glTF
// (KHR_materials_transmission, _ior, _volume).
#pragma once

#include "core/Json.h"

#include <glm/glm.hpp>

#include <cstddef>
#include <string>
#include <vector>

namespace sf {

struct PartGlass {
    float transmission = 0.0f;     // 0 = not glass (an ordinary Part) .. 1 = clear
    float ior = 1.5f;              // index of refraction, 1.0 .. 2.5
    glm::vec3 tint{1.0f};          // linear colour the glass reaches at its full depth; white = clear
    float depth = 1.0f;            // how far light goes before it has the full tint, in quarter-sizes of the Part (0.05 .. 8)
    float roughness = 0.0f;        // 0 = polished (the scene behind shows sharp) .. 1 = fully frosted (blurred)
    bool active() const { return transmission > 0.001f; }
    bool operator==(const PartGlass& o) const {
        return transmission == o.transmission && ior == o.ior && tint == o.tint && depth == o.depth && roughness == o.roughness;
    }
    bool operator!=(const PartGlass& o) const { return !(*this == o); }
};

constexpr float kGlassIorMin = 1.0f, kGlassIorMax = 2.5f;
constexpr float kGlassDepthMin = 0.05f, kGlassDepthMax = 8.0f;
// The thickness a typical wall has, as a fraction of the Part's size (its bounding box diagonal): depth 1 means the
// full tint is reached after this much glass. glTF's volume extension is written with the same lengths.
constexpr float kGlassWallFraction = 0.25f;

enum class GlassPreset { Water, Glass, Diamond };
constexpr int kGlassPresetCount = 3;
const char* glassPresetName(GlassPreset p); // "water", "glass", "diamond"
float glassPresetIor(GlassPreset p);        // 1.33, 1.5, 2.42
bool parseGlassPreset(const std::string& name, GlassPreset& out);
// The preset's look: transmission 1, its index, a clear tint (water a faint blue-green).
PartGlass glassFromPreset(GlassPreset p);

// The share of light a face looking straight at the eye reflects: ((n - 1) / (n + 1))^2. The shader adds the
// Schlick term for the glancing angle on top of it.
float glassF0(float ior);
// The same Fresnel the viewport uses: Schlick's approximation.
float glassFresnel(float ior, float cosTheta);

// Values clamped into their ranges (NaN becomes the default).
PartGlass clampedGlass(PartGlass g);

// {"transmission", "ior", "tint": [r,g,b] (display sRGB), "depth", "roughness" (only when frosted)}.
Json glassToJson(const PartGlass& g);
// Reads what is there (missing keys keep `out`'s values); false when `j` isn't an object.
bool glassFromJson(const Json& j, PartGlass& out);

// Screen-space refraction, the CPU twin of the glass shader's lookup (render/Renderer.cpp, GLASS: refractedScreen):
// where on screen the eye sees the opaque scene through a glass surface point. `point` and `normal` (towards the eye)
// are in view space, `thickness` is the glass behind the point along the view axis (view units), `proj` the projection
// and `viewport` the view's rectangle (x, y, w, h) in pixels. The refracted view ray (Snell, eta = 1 / ior) is
// followed for `thickness` and that point projected; the result is that pixel minus the surface point's own, i.e. the
// shift of what shows there. (0, 0) at normal incidence and at ior 1; the exit side is not refracted again (one
// bend per Part, as the view draws it).
glm::vec2 glassRefractShift(const glm::vec3& point, const glm::vec3& normal, float ior, float thickness, const glm::mat4& proj,
                            const glm::vec4& viewport);

// The order to draw see-through Parts in: farthest first. `distances` are each Part's centre's distance in front of
// the eye; the result lists indices into it (ties keep their order).
std::vector<size_t> glassDrawOrder(const std::vector<float>& distances);

} // namespace sf
