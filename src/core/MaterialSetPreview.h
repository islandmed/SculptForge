// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The Library's picture of a material set (core/MaterialSet.h): a sphere wearing the set by triplanar projection
// (core/TextureProjection.h sampleTriplanar, the arithmetic the PBR view and the bake use), lit the way the PBR view
// lights (render/Renderer.cpp pbrShade: the environment's SH9 diffuse, GGX through the split sum with the prefiltered
// environment, ACES), anti-aliased, on a transparent background. CPU only, any thread: the thumbnail cache renders it
// on a worker.
#pragma once

#include "core/EnvironmentMath.h"
#include "core/MaterialSet.h"

#include <cstdint>
#include <string>
#include <vector>

namespace sf {

// The light every preview shares: the bundled Photo Studio environment, prefiltered once (about a second; build it on
// a worker and keep it).
struct MaterialPreviewLight {
    EnvironmentLighting env;
    std::vector<glm::vec2> brdf; // brdfLut()
    bool valid() const { return env.levels.size() == size_t(kEnvLevels) && !brdf.empty(); }
};
bool buildMaterialPreviewLight(MaterialPreviewLight& out, std::string& error);

// The size a bundled set's own pattern size (MaterialSet::params.tileScale) is meant for: a Part whose bounding box
// diagonal is this many scene units (about the default sphere, 3.46). The Library scales the pattern by a Part's own
// diagonal over this when it puts a set on it, so a head and a full figure show the same grain.
constexpr float kReferencePartSize = 4.0f;
// The pattern size for set `set` on a Part whose bounding box diagonal is `partSize` (<= 0: the set's own value).
float patternSizeFor(const MaterialSet& set, float partSize);

// The ball spans `size` pixels (rows top-down, sRGB RGBA8, alpha = coverage). It is a Part of kReferencePartSize,
// so the grain shows as it will on a sculpt.
void renderMaterialSetSphere(const MaterialSetPlanes& planes, const TriplanarParams& params,
                             const MaterialPreviewLight& light, int size, std::vector<uint8_t>& rgba);

} // namespace sf
