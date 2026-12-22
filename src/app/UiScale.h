// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The UI scale (Preferences > Interface > UI scale, #87): what the fonts and the style are built at. Pure functions,
// so sculptforge_tests checks them without a window.
#pragma once

#include <algorithm>
#include <cmath>
#include <string>
#include <utility>
#include <vector>

namespace sf {

// The scale "Automatic" follows: the display's content scale over its pixel density. Pixel density (Retina, a scaled
// Wayland output) is already covered by the framebuffer scale, so only the rest scales the UI. Windows (per-monitor
// DPI v2) reports 1.5 / 1 at 150 %, macOS 2 / 2 on Retina.
//
// Android (fingers, not a mouse): `displayScale` is the density (dp = px / density), and the desktop layout is made half
// again as large so its rows and buttons are about 30 dp tall (the density alone makes them 20 dp). On a big tablet that
// overflowed (Lenovo 12.1in, 2560x1600, density ~1.6: 1067x667 logical px, a Discord report 12-03), so touchUiScale
// also looks at the window's size in pixels (0 = unknown: the plain 1.5).
inline float touchUiScale(float density, float pixelW, float pixelH) {
    const float d = density > 0.0f && std::isfinite(density) ? density : 1.0f;
    const float base = d * 1.5f;
    const float shortPx = std::min(pixelW, pixelH);
    if (shortPx > 0.0f && shortPx / d < 380.0f) // a small phone: by the width there is (1.5 left 240 units of a 360 dp screen)
        return d * std::clamp(shortPx / d / 300.0f, 1.2f, 1.5f);
    if (!(shortPx > 0.0f) || shortPx / d < 720.0f) return base; // a phone or a small tablet: as before
    // A big tablet: the logical short side stays near 800 (the desktop's 1600x900 shape: a landscape 12in panel is then
    // 1280 wide and keeps both trays), but never below 1.2 x the density (rows about 26 dp, 30 dp at the Lenovo's).
    return std::clamp(shortPx / 800.0f, d * 1.2f, base);
}

inline float automaticUiScale(float displayScale, float pixelDensity, float windowPixelW = 0.0f, float windowPixelH = 0.0f) {
    float s = displayScale / (pixelDensity > 0.0f ? pixelDensity : 1.0f);
#if defined(SF_IOS)
    // iOS: the scale here is per point, so the window is given in points too (in pixels every iPad read as a huge tablet and got the
    // 1.5 ceiling: an owner's 12.9in upright had 680 units of width, the panels over most of it).
    const float perPoint = pixelDensity > 0.0f ? pixelDensity : 1.0f;
    const float shortPt = std::min(windowPixelW, windowPixelH) / perPoint;
    if (shortPt > 0.0f && shortPt < 720.0f) // an iPhone or an iPad's narrow split view: by the width there is (about 300 units across)
        s *= std::clamp(shortPt / 300.0f, 1.2f, 1.5f);
    else
        s = touchUiScale(s, windowPixelW / perPoint, windowPixelH / perPoint);
#elif defined(__ANDROID__)
    s = touchUiScale(s, windowPixelW, windowPixelH);
#else
    (void)windowPixelW;
    (void)windowPixelH;
#endif
    return s > 0.0f && std::isfinite(s) ? s : 1.0f;
}

// Automatic on a desktop also follows the display's class (ebarranco's 720 / 1080 / 2K / 4K, 12-11): `logicalShortSide` is the
// display's short side in pixels over the scale above (a 4K panel at the system's 100 % is 2160; at 150 %, 1440). A 720p/768p
// screen gets the compact arrangement, 1080p the standard one, larger classes a larger one. Touch layouts keep touchUiScale.
inline float displayClassFactor(float logicalShortSide) {
    if (!(logicalShortSide > 0.0f) || !std::isfinite(logicalShortSide)) return 1.0f; // (unknown: as before)
    return logicalShortSide <= 800.0f ? 0.85f : logicalShortSide <= 1200.0f ? 1.0f : logicalShortSide <= 1600.0f ? 1.1f
           : logicalShortSide <= 2400.0f ? 1.5f : 2.0f;
}

// The scales Preferences offers: 70 % (a 4K or 5K monitor at its native resolution, the system scaling the UI too large;
// Fenix 11-22) to 300 %. Below 70 % the 10.5 px captions fall under 8 px and stop reading.
constexpr float kMinUiScale = 0.7f, kMaxUiScale = 3.0f;
// Menu size (Preferences > Interface): a 70-130 % multiplier on the scale above, a phone's at most 110 % (it is already at
// 300 % and the model would be left a sliver). The result may pass kMaxUiScale by this much.
constexpr int kMenuSizeMin = 70, kMenuSizeMax = 130, kMenuSizePhoneMax = 110, kMenuSizeCompact = 85, kMenuSizeNormal = 100, kMenuSizeLarge = 120;
constexpr float kMaxMenuScale = kMaxUiScale * 1.3f;
// What ui.json's "menuSize" gives: a number in 70-130 is kept (100 is the default, 0); a missing, NaN, negative or huge one is 0 (the default).
inline int sanitizeMenuSize(double v) {
    if (!std::isfinite(v) || v < kMenuSizeMin || v > kMenuSizeMax) return 0;
    const int pct = int(std::lround(v));
    return pct == kMenuSizeNormal ? 0 : pct;
}
// The scale the UI is built at for a base scale and a Menu size in percent (100 = the base itself).
inline float menuSizedScale(float base, int pct) {
    return pct == kMenuSizeNormal ? base : std::clamp(base * float(pct) / 100.0f, kMinUiScale, kMaxMenuScale);
}

// The scale the UI is built at: the user's choice (0 = Automatic), kept to 70-300 %.
inline float resolveUiScale(float preference, float automatic) {
    return std::clamp(preference > 0.0f ? preference : automatic, kMinUiScale, kMaxUiScale);
}

// The slider's steps: whole 5 % (a dragged 73 lands on 75; a typed value is kept as typed, clamped).
inline float snapUiScale(float scale) { return std::clamp(std::round(scale * 20.0f) / 20.0f, kMinUiScale, kMaxUiScale); }

// What the paddings, scrollbars and slider grabs shrink by below 100 %: text shrinks with the scale, the room around it
// only by its square root (70 % text keeps 84 % padding), so buttons and grabs stay easy to hit with a mouse or pen.
// At and above 100 % everything scales alike, as before.
inline float compactPadScale(float uiScale) { return uiScale >= 1.0f ? uiScale : std::sqrt(std::max(uiScale, 0.01f)); }

// Remembered per monitor (Preferences > Interface > UI scale): the chosen scale for each display the window has been
// on, by the display's name and pixel size (two identical monitors share a name; the size tells a 4K from a 1080p
// one). A display without an entry uses the general choice; an entry of 0 is Automatic on that display.
using DisplayScales = std::vector<std::pair<std::string, float>>;

inline std::string displayScaleKey(const char* name, int pixelW, int pixelH) {
    return std::string(name && *name ? name : "display") + " " + std::to_string(pixelW) + "x" + std::to_string(pixelH);
}

inline float displayScaleFor(const DisplayScales& scales, const std::string& key, float fallback) {
    for (const auto& [k, v] : scales)
        if (k == key) return v;
    return fallback;
}

inline bool hasDisplayScale(const DisplayScales& scales, const std::string& key) {
    for (const auto& [k, v] : scales)
        if (k == key) return true;
    return false;
}

// Sets (or adds) the entry; keeps the list to the last 16 displays so a laptop that met many projectors stays tidy.
inline void setDisplayScale(DisplayScales& scales, const std::string& key, float scale) {
    for (auto& [k, v] : scales)
        if (k == key) {
            v = scale;
            return;
        }
    if (scales.size() >= 16) scales.erase(scales.begin());
    scales.emplace_back(key, scale);
}

// True when the UI must be rebuilt to show `target` (fonts, style and layout all at the new scale); a display
// reporting 1.2499 after 1.25, or a repeated event, rebuilds nothing.
inline bool uiScaleChanged(float current, float target) { return std::abs(current - target) >= 0.005f; }

// How many framebuffer pixels per logical pixel the fonts are rasterised at: the window's pixel density, so text and
// icons are crisp on Retina and scaled Wayland outputs (a 5K display drew a 1x atlas stretched 2x: soft text, icons off,
// fenix 11-08). With the UI scale kept to 3x the 100 % size: 300 % alone already makes a 4096x16384 atlas (in Chinese
// too), a GPU's usual texture limit, so a 2x display gets 2x up to 150 %, 1.5x at 200 % and 1x at 300 %.
inline float fontRasterDensity(float uiScale, float pixelDensity, float maxTotal = 3.0f) {
    if (!(pixelDensity > 1.0f) || !std::isfinite(pixelDensity) || !(uiScale > 0.0f)) return 1.0f;
    return std::clamp(std::min(pixelDensity, 4.0f), 1.0f, std::max(1.0f, maxTotal / uiScale));
}

} // namespace sf
