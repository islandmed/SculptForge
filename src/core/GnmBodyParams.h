// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// What a Parametric Body's sliders are set to (core/GnmBody.h). The Document keeps it and a project saves it, so the
// sliders stay live after reopening, until the figure is sculpted.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace sf {

struct GnmBodyParams {
    std::vector<float> sliders; // missing = 0, extra ignored, each clamped to +-kGnmBodyLimit
    std::string pose = "A-Pose"; // a kGnmBodyPoses name
    std::string expression; // a Parametric Head expression name (kGnmPresetNames), empty = neutral
};

struct ParametricBody {
    GnmBodyParams params;
    uint64_t sceneHash = 0; // gnmBodySceneHash right after the sliders shaped it: any other value = sculpted since
    float heightCm = 0.0f;  // of the unposed figure
};

} // namespace sf
