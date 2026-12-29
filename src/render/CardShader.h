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

// Goes after `#version`; needs `vec3 decodeNormal(uint)` further down.
std::string cardShader(std::span<const CardKind* const> kinds = cardKinds());

} // namespace sf
