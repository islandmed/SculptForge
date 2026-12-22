// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// What Tool > Parametric Head (PanelParamHead.cpp) and Tool > Parametric Body (PanelParamBody.cpp) share.
#pragma once

#include <string>
#include <vector>

namespace sf::ui {

// A slider that shows its name and value inside (`fmt`); double-click puts it back to `def`. True when `v` changed.
bool ParamSlider(float& v, const char* id, const char* fmt, float lo, float hi, float def = 0.0f);
// Wrapped, greyed text.
void DimText(const char* text);
// {1.5f, -0.25f} -> "1.5,-0.25" (a command's list argument).
std::string ParamList(const std::vector<float>& v);

} // namespace sf::ui
