// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// What a Parametric Head's sliders are set to (core/GnmHead.h). The Document keeps it and a project saves it, so the
// sliders stay live after reopening, until the head is sculpted.
#pragma once

#include <cstdint>
#include <vector>

namespace sf {

// The shape's parameters: missing entries are 0, extra ones ignored, each clamped to +-kGnmParamLimit.
struct GnmHeadParams {
    std::vector<float> identity;
    std::vector<float> expression;
    float feminine = 0.0f; // -1 the average masculine face's shape .. +1 the average feminine one's (added to identity);
                           // out to +-2 it goes as far again (exaggerated)
    // Ancestry mix: a weight 0..1 per GnmHeadModel::ancestry group, normalised (only the proportions count; empty or
    // all 0 = an even mix, the average head).
    std::vector<float> ancestry;
    // Strength (character): how far the face is from the average head, as a multiple of all the above (1 = as set,
    // 0 = the average head, up to 3 = a caricature). Expression is not scaled.
    float strength = 1.0f;
};

struct ParametricHead {
    GnmHeadParams params;
    uint64_t sceneHash = 0; // the head's shape right after the sliders made it: any other value = sculpted since
};

} // namespace sf
