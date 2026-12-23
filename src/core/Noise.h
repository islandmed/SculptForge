// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Surface noise (Tool > Reshape > Noise, the Noise panel; public queue row "Noise panel"): procedural 3D noise or an alpha
// tiled over the surface, shaped by a curve, as displacement along the normals of the active Part (or its micro level) or
// as a mask. Every source gives a value 0..1 at a point; the curve maps it to 0..1, and 0.5 is no change, so a flat curve
// at 0.5 moves nothing and the surface keeps its average place. Evaluated in the Part's own space, so it is seamless
// (no UVs) and the same on every run and thread count.
//   Bumps  - value noise, `detail` octaves (each twice as fine and half as strong).
//   Ridges - the same folded at its middle: sharp creases between soft hollows (wrinkles, veins, cracked earth).
//   Cells  - distance to the nearest of one scattered point per unit cell: pebbles, scales, hammered metal.
//   Alpha  - a built-in alpha or an image tiled on the three axis planes, blended by the normal (no stretching on
//            any side).
// Mask Magnify sets what the mask does: each point's weight is (1 - mask) + mask x magnify, so 0 holds masked parts
// (as brushes do), 1 ignores the mask and above 1 makes the noise stronger where it is masked.
#pragma once

#include "core/Commands.h"
#include "core/Mesh.h"
#include "core/Precision.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace sf {

struct BrushAlpha;
class Json;
struct MicroMesh;
class UvBridge;

enum class NoiseType : uint8_t { Bumps, Ridges, Cells, Alpha };
constexpr int kNoiseTypeCount = 4;
const char* noiseTypeName(NoiseType t);                     // "Bumps", "Ridges", "Cells", "Alpha"
bool noiseTypeFromName(const std::string& name, NoiseType& t); // any case

struct NoiseSettings {
    NoiseType type = NoiseType::Bumps;
    float scale = 40.0f;      // features across the Part (its bounding box's diagonal), 1..2000
    float strength = 0.5f;    // the largest offset, percent of the Part's diagonal; negative turns it inside out
    int detail = 3;           // octaves, 1..6 (Alpha: always one)
    uint32_t seed = 1;
    float maskMagnify = 0.0f; // 0..10: see above
    bool symmetric = false;   // the same on both sides of X = 0 (evaluated at |x|)
    bool throughUvs = false;  // Alpha: tiled through the Part's UVs, island borders joined (core/UvBridge.h)
    PressurePoints curve;     // noise value (0..1, left to right) -> height (0..1, 0.5 = no change)
    std::string alpha = "Noise"; // Alpha: a built-in alpha's name or an image file's path

    bool operator==(const NoiseSettings& o) const;
    Json toJson() const;
    static NoiseSettings fromJson(const Json& j); // lenient: missing or bad values keep the defaults
    Args toArgs() const;
    static NoiseSettings fromArgs(const Args& a); // the noise_* command parameters (noiseParams)
};

// "0,0;0.4,0.7;1,1" <-> the curve (lenient: a bad text gives the straight line).
std::string noiseCurveText(const PressurePoints& c);
PressurePoints noiseCurveFromText(const std::string& text);

// The commands' noise parameters (type, scale, strength, detail, seed, mask_magnify, symmetric, curve, alpha,
// through_uvs).
// The alpha a pattern tiles: a built-in's name or an image file's path. Null + `error` when it can't be used. `wait`
// false: a built-in still being made comes as its tile (pending), as in NoiseField.
std::shared_ptr<const BrushAlpha> loadPatternAlpha(const std::string& name, std::string& error, bool wait = true);
// The alpha at (u, v), repeated both ways (bilinear; v down, as in the image).
float alphaWrapped(const BrushAlpha& a, float u, float v);
// Its average value.
float alphaMean(const BrushAlpha& a);
std::vector<ParamSpec> noiseParams();

struct CatalogAlpha;
// The catalogue's alphas that repeat on every side (core/AlphaCatalog.h), family by family: the ones that tile without
// a grid, so the Noise window lists them first.
std::vector<const CatalogAlpha*> noiseSeamlessAlphas();

// Settings made ready for one Part: sizes in its units, the alpha loaded.
class NoiseField {
public:
    // `bounds`: the Part's. False `ok()` with `error` set when an alpha can't be loaded. `alpha`: the Alpha type's
    // alpha already loaded (the preview keeps it while the settings change), else it is loaded here. `wait` false (the
    // preview): a built-in still being made comes as its tile (alpha()->pending) rather than holding the caller.
    NoiseField(const NoiseSettings& s, const AABB& bounds, std::shared_ptr<const BrushAlpha> alpha = nullptr, bool wait = true);
    bool ok() const { return error.empty(); }
    std::string error;
    // Through UVs: reads the Part's UVs (call before the values; false + `error` without UVs).
    bool bindMesh(const Mesh& m);
    bool throughUvs() const { return settings.throughUvs && settings.type == NoiseType::Alpha; }
    // The curve's output at vertex `v` of the bound mesh, and at a point of its triangle `t` with UV `uv`
    // (without through UVs: just value(p, n)).
    float vertexValue(const Mesh& m, uint32_t v) const;
    float surfaceValue(uint32_t t, const glm::vec3& p, const glm::vec3& n, const glm::vec2& uv) const;
    float toHeight(float value) const { return (value - 0.5f) * 2.0f * amplitude; }
    // The curve's output 0..1 at a point with normal `n` (0.5 = no change).
    float value(glm::vec3 p, glm::vec3 n) const;
    // The offset along the normal there (world units).
    float height(const glm::vec3& p, const glm::vec3& n) const { return toHeight(value(p, n)); }
    // A point's weight from its mask (0..1).
    float weight(float mask) const { return (1.0f - mask) + mask * magnify; }

    NoiseSettings settings;
    float amplitude = 0.0f; // world units at curve output 1
    float frequency = 1.0f; // cycles per world unit
    float magnify = 0.0f;
    const std::shared_ptr<const BrushAlpha>& alpha() const { return alpha_; }

private:
    float source(const glm::vec3& p, const glm::vec3& n, uint32_t seed) const;
    std::shared_ptr<const BrushAlpha> alpha_;
    std::shared_ptr<const UvBridge> bridge_;
    float mean_ = 0.5f, tiles_ = 1.0f; // through UVs: the alpha's average, tiles per UV unit
};

// Value noise -1..1 (smooth, one cell per unit), shared with microNoise.
float valueNoise3(const glm::vec3& p, uint32_t seed);

// Every vertex of `m` moved along its normal by the noise x its weight (hidden ones stay); `m` is left alone.
std::vector<glm::vec3> noisePositions(const Mesh& m, const NoiseField& f);
// The micro level's displacement: `out` (a micro level of `src`'s base mesh with the same layout, or src's own) gets
// `src`'s displacement plus the noise x each grid point's weight (hidden triangles stay). Widens `out` as needed.
void noiseMicro(const Mesh& src, MicroMesh& out, const NoiseField& f);
// The mask a point gets from Mask by noise (`unmask`: Unmask by noise), from its current mask and the curve's value.
inline float noiseMaskValue(float old, float value, bool unmask) {
    return unmask ? std::min(old, 1.0f - value) : std::max(old, value);
}

// noise_apply (and mask_by_noise in core/Masking.cpp).
void registerNoiseCommands(CommandRegistry& registry);

} // namespace sf
