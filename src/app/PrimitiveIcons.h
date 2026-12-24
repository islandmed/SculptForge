// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Outline icons of the parametric primitives (core/PrimitiveKit.h) for the Append menu: our own line drawings, in the
// stroke style of the interface's other outline icons.
#pragma once

#include <imgui.h>

#include <string>

namespace sf {

// Draws `type`'s icon in the square at `min`, `size` across (nothing for an unknown type).
void drawPrimitiveIcon(ImDrawList* dl, ImVec2 min, float size, const std::string& type, ImU32 colour);

} // namespace sf
