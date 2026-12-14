// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Per-brush settings (#78): each brush keeps its own Size, Intensity, Falloff, Colour intensity, stroke and
// alpha. Picking another brush remembers the one left and brings back what the picked one had this session (or what
// Save Brush Settings stored for it, <app data>/brush-settings.json); a brush not used yet takes the current values,
// so nothing jumps the first time. Reset Brush to Default puts back the shipped values. The file holds only what
// differs from the shipped (factory) values, so the rest follows later versions' defaults. Pen pressure (#122) and Accumulate are
// the exception to "nothing jumps": a brush not used yet starts with its own (grab brushes: Size off; Accumulate on).
#pragma once

#include "core/AlphaOptions.h"
#include "core/AutoMask.h"
#include "core/Json.h"
#include "core/PaintLayer.h"
#include "core/PenPressure.h"
#include "core/Stroke.h"

#include <map>
#include <string>
#include <utility>

namespace sf {

struct BrushToolSettings {
    float radiusPx = 60.0f;     // Size (pixels)
    float strength = 0.5f;      // Intensity, 0..1
    float focal = 0.0f;         // Falloff, -1..1
    float rgbIntensity = 1.0f;  // paint strength, 0..1
    uint8_t paintBlend = 0;     // how paint mixes with the colour there: a BlendMode, or kBrushBlendErase (Normal = 0)
    StrokeType stroke = StrokeType::Dots;
    float sprayScatter = 1.0f;  // Spray's scatter (fraction of the brush size)
    float lazyRadius = 40.0f;   // LazyMouse's string (pixels)
    // The alpha: a built-in by name (alphaPath empty), or an image file (the library's, a pack's, a loaded one).
    std::string alphaName = "Round";
    std::string alphaPath;
    bool alphaInvert = false;
    AlphaOptions alphaOptions; // Follow stroke direction, Angle, Angle jitter, Tile (#76)
    // The alpha (alphaIdentity()) this brush took over from the brush before it the first time it was used, "nothing
    // jumps". It still strokes with it, but it is not the brush's own: its thumbnail stays the plain clay ball until the
    // brush gets an alpha of its own (a different one). Empty = none was taken over.
    std::string inheritedAlpha;
    std::string alphaIdentity() const { return alphaName + "|" + alphaPath + (alphaInvert ? "|inv" : ""); }
    bool alphaIsInherited() const { return !inheritedAlpha.empty() && inheritedAlpha == alphaIdentity(); }
    // Pen pressure > Size / Strength for this brush (#122): Use global (Preferences > Tablet), On or Off.
    PenPressure pressureSize = PenPressure::Global;
    PenPressure pressureStrength = PenPressure::Global;
    // Sculpt > Brush > Auto-masking (core/AutoMask.h): the brush's own; a brush not used yet starts with none.
    AutoMask autoMask;
    // Accumulate: on (the default) a stroke piles up where it crosses itself; off, a vertex moves at most as far as one dab
    // moves it within a stroke (DabParams::accumulate). Only the brushes that build on the surface have it (brushAccumulates).
    bool accumulate = true;

    bool operator==(const BrushToolSettings&) const = default;
    void clamp();
    Json toJson() const;
    void applyJson(const Json& j); // lenient: missing keys keep their values, values are clamped
    // toJson()'s keys that differ from `factory`: what is written for a brush. applyJson() on `factory` gives this back.
    Json changesJson(const BrushToolSettings& factory) const;
    // Copies in the fields one edit changed (those that differ between `before` and `after`), and no others.
    void takeChanges(const BrushToolSettings& before, const BrushToolSettings& after);
};

// The key a brush's settings are kept under: "builtin:<brushName>" or "custom:<recipe name>".
std::string brushSettingsKey(const std::string& builtinName, const std::string& customName = "");

class BrushSettingsStore {
public:
    // Preferences > Brushes > Share size and intensity across brushes: Size and Intensity stay as they are
    // when switching (the behaviour before 0.10.8); the rest still follows the brush.
    bool shareSizeIntensity = false;

    // A switch from `from` (whose live values are `current`) to `to`: what `to` uses now.
    BrushToolSettings switchBrush(const std::string& from, const std::string& to, const BrushToolSettings& current);
    // What `key` uses at startup (its saved settings) when it has any.
    bool savedFor(const std::string& key, BrushToolSettings& out) const;
    // What `key` has now without switching to it: this session's values, else the saved ones (the brush thumbnails
    // show the alpha and stroke it uses, #208). False for a brush not used yet.
    bool peek(const std::string& key, BrushToolSettings& out) const;
    // Save Brush Settings: `key` starts with `s` from now on (call save(path) to write the file).
    void store(const std::string& key, const BrushToolSettings& s);
    // Reset Brush to Default: forgets `key`'s session and saved values; returns the shipped ones.
    BrushToolSettings reset(const std::string& key);
    // An edit in a built-in brush's settings (Brush Lab, Brush palette): keeps just the fields it changed for `key`
    // (call save(path) to write the file). False when it changed nothing. With shareSizeIntensity, Size and Intensity
    // are every brush's, so they are not kept for this one.
    bool keepChanges(const std::string& key, const BrushToolSettings& before, const BrushToolSettings& after);
    // What is kept for `key` differs from the shipped values (the brush's M).
    bool modified(const std::string& key) const;
    // Smooth's own Intensity is not its BrushToolSettings::strength (files have long held the sculpt Intensity
    // there), so it is kept in an entry of its own. reset("builtin:Smooth") forgets it too.
    void keepSmoothIntensity(float v);
    bool savedSmoothIntensity(float& out) const;
    // The Vector Displacement brush stamps with DragRect; grab brushes (Move, the Kelvinlet grab / twist / scale,
    // the tendrils) have Pressure > Size off, since a pen's press is nearly weightless (#122).
    static BrushToolSettings shipped(const std::string& key);
    bool hasSaved(const std::string& key) const { return saved_.count(key) != 0; }
    // Used this session or saved: switchBrush brings its own values back (otherwise it takes the current ones).
    bool known(const std::string& key) const { return session_.count(key) != 0 || saved_.count(key) != 0; }
    size_t savedCount() const;

    Json toJson() const; // the saved settings and shareSizeIntensity (the session's values are not written)
    void applyJson(const Json& j);
    // A file load() could not read holds settings that are not in this store: save() first copies it to
    // <path>.bad (.bad2, ... : no copy is ever overwritten), and writes nothing when that copy fails.
    bool save(const std::string& path, std::string& error);
    bool load(const std::string& path, std::string& error); // a missing file is no error (nothing saved yet)
    // The copy the last save() made of an unreadable file, once ("" when it made none).
    std::string takeKeptCopy() { return std::exchange(keptCopy_, {}); }

private:
    std::map<std::string, BrushToolSettings> session_, saved_;
    BrushToolSettings lastSolid_; // the live values the last brush other than Smooth left
    bool hasLastSolid_ = false;
    std::string unreadable_, keptCopy_; // the path load() could not read; the copy made of it
};

} // namespace sf
