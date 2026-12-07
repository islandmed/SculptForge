// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// `sculptforge --hid-probe [vid:pid]`: see core/HidProbe.h. macOS only; elsewhere it says so and exits.
#pragma once

namespace sf {
// `match` = "vid:pid" or empty (every multi-axis device, usage page 1 / usage 8, plus anything 3Dconnexion). Prints the
// text, returns the exit code.
int runHidProbe(const char* match);
} // namespace sf
