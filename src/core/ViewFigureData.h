// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The baked View Figure meshes (ViewFigureData.cpp, written by tools/view_figure/bake.cpp: never edit it by hand).
#pragma once

#include <cstdint>

namespace sf::viewfig {

constexpr float kBakedScale = 16000.0f; // positions are int16 in units of 1/16000

struct Baked {
    const int16_t* positions; // 3 per vertex
    uint32_t vertices;
    const uint16_t* indices;  // 3 per triangle
    uint32_t triangles;
};

extern const Baked kHead, kAnvil, kSkull, kPlanar;

} // namespace sf::viewfig
