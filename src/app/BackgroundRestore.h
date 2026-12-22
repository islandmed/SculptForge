// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The iPad ends apps whenever it likes (a second swipe up in the app switcher), and Android a background app, with no clean quit. When the sculpt was saved on the
// way to the background (the marker file "background_saved", written after the autosave), the next start restores it without
// asking: the "did not close normally" prompt is for a real crash, where nothing was saved on the way out. No window system in here.
#pragma once

#include <filesystem>

namespace sf::background {

// offered: the start found an autosave newer than the last clean exit (the prompt would show). markerExists / marker: the
// background-save marker and its time; saved: the autosave's time. An autosave written after the marker (a timer's, then a kill
// or crash) is not covered: its work is newer than the last background save, so the prompt stays.
inline bool restoresQuietly(bool offered, bool markerExists, std::filesystem::file_time_type saved,
                            std::filesystem::file_time_type marker) {
    return offered && markerExists && marker >= saved;
}

} // namespace sf::background
