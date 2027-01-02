// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The vertex shader's side of core/CardSteps.h: the loop over the steps, each kind's formula and the call that picks one. A vertex shader that takes it
// in declares it first, then calls cardMove(x, n) where a drag of steps is on.
#pragma once

#include "core/CardSteps.h"

#include <span>
#include <string>

namespace sf {

constexpr int kCardUnit = 18; // the numbers' texture unit (17: GrabWeights::kUnit, 19: its map, GrabWeights::kMapUnit, 20: CardKept::kUnit)

// Goes after `#version`; needs `vec3 decodeNormal(uint)` further down.
// Fragment: for the pass that works the steps out once (render/CardKept.h): no numbers per point (a kind with `own` is not for it), no table of shares.
enum class CardStage { Vertex, Fragment };
std::string cardShader(std::span<const CardKind* const> kinds = cardKinds(), CardStage stage = CardStage::Vertex);
// A point's place and normal as four numbers of a texel and back (the place to the bit): cardPlace, cardPlaceOf. In cardShader too.
std::string cardPlaceShader();

} // namespace sf
