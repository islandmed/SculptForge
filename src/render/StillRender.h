// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Still Render, the GL side (core/StillRender.h has the sampling and the averaging): what one accumulation frame needs
// beyond the camera. Renderer::stillFrame draws the frame the way the view draws it, then darkens it by how much of the
// environment's light each point can see: a shadow map from each of the frame's sampled directions (the same scene
// drawn from the light, depth only in effect), compared in the frame's own depth. Meshes of every kind (the micro
// levels too) go through the one draw(), so there is nothing to keep in step with the view's shaders.
#pragma once

#include <glm/glm.hpp>

#include <vector>

namespace sf {

struct StillLightDir {
    glm::vec3 dir{0.0f, 1.0f, 0.0f}; // towards the light
    float weight = 1.0f;             // what the sample is worth next to the others of the frame
};

struct StillFrame {
    std::vector<StillLightDir> lights;
    bool inEnvironmentFrame = true; // dir is in the environment's own frame (turned by its rotation); false: world space
    glm::vec3 centre{0.0f};         // the scene's bounding sphere, world space
    float radius = 1.0f;
    int shadowSize = 2048;          // texels across a shadow map
    float strength = 1.0f;          // 0 = no cast shadows, 1 = as lit
};

} // namespace sf
