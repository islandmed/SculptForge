// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Windows N / KN editions have no Media Foundation (mfplat.dll, mfreadwrite.dll) until the Media Feature Pack is added. The
// programs link both delay-loaded (CMakeLists, sculptforge_ai) so they still start there, and NO Media Foundation call may run
// before mediaFoundationPresent() says true: a delay load that fails throws a structured exception.
#pragma once

namespace sf::ai {

// Both DLLs are there (loaded once, from System32 only, never the app's or the current folder). False off Windows.
bool mediaFoundationPresent();
// Tests: act as an edition without them.
void setMediaFoundationMissingForTest(bool missing);

} // namespace sf::ai
