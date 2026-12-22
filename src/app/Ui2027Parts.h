// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The drawing pieces the 2027 preview's desktop panels (Ui2027.cpp) and its phone layout (Ui2027Phone.cpp) share: the glass, the
// shelf's own glyphs, the labeled fold handle and the room the first start's bar and hint take at the bottom of the view.
#pragma once

#include "app/ShellGeometry.h"

#include <imgui.h>

namespace sf::ui2027 {

inline constexpr int kPartsMaskGlyph = 7; // the seven families are 0..6 (ToolFamilies.h), then Mask, then the Library
inline constexpr int kPartsLibraryGlyph = 8;

void glass(ImDrawList* dl, ImVec2 a, ImVec2 b, float rounding, float s, bool solid, bool light, unsigned blurTexture);
void glyph(ImDrawList* dl, ImVec2 centre, float halfSize, int tile, ImU32 colour, float width);
void chevron(ImDrawList* dl, ImVec2 centre, float r, int dir, ImU32 colour); // 0 left, 1 right, 2 up, 3 down
// A labeled handle: a click toggles it, and a drag toward `towards` does too, once per press. True on the toggle.
bool handle(const char* id, ImVec2 size, const char* label, int chevronDir, ImVec2 towards, float s, bool pill);
float firstStartReserve(const CanvasRect& canvas); // how far up from the canvas bottom the first start's bar and hint line reach

} // namespace sf::ui2027
