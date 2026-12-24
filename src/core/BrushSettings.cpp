// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/BrushSettings.h"
#include "core/FileReplace.h"
#include "core/LegacyNames.h"
#include "core/Precision.h"
#include "core/Sculpt.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>

namespace sf {

namespace {

std::filesystem::path utf8Path(const std::string& s) { return std::filesystem::path(std::u8string(s.begin(), s.end())); }

// Stroke types by a stable id (the labels may change).
const char* const kStrokeIds[] = {"dots", "drag_rect", "drag_dot", "spray", "lazy_mouse"};
static_assert(std::size(kStrokeIds) == size_t(StrokeType::Count));

void readFloat(const Json& j, const char* key, float& v) {
    if (j[key].isNumber()) v = float(j[key].asNumber());
}

} // namespace

void BrushToolSettings::clamp() {
    radiusPx = clampDrawSize(radiusPx); // (0.5 px and up: core/Precision.h)
    strength = std::clamp(strength, 0.0f, 1.0f);
    focal = std::clamp(focal, -1.0f, 1.0f);
    rgbIntensity = std::clamp(rgbIntensity, 0.0f, 1.0f);
    sprayScatter = std::clamp(sprayScatter, 0.0f, 4.0f);
    lazyRadius = std::clamp(lazyRadius, 0.0f, 400.0f);
    if (paintBlend >= kBrushBlendCount) paintBlend = 0;
    if (int(stroke) < 0 || stroke >= StrokeType::Count) stroke = StrokeType::Dots;
    alphaOptions.clamp();
    autoMask.clamp();
    const auto unit = [](float& v, float lo, float hi, float fallback) { v = std::isfinite(v) ? std::clamp(v, lo, hi) : fallback; };
    unit(extra.drift, 0.0f, 1.0f, 0.0f);
    unit(extra.driftX, -1.0f, 1.0f, 0.0f), unit(extra.driftY, -1.0f, 1.0f, -1.0f), unit(extra.driftZ, -1.0f, 1.0f, 0.0f);
    unit(extra.edgeReach, 0.0f, 1.0f, 0.5f);
    unit(extra.solidCore, 0.0f, 1.0f, 0.7f);
    unit(extra.bendSpread, 0.1f, 1.0f, 0.5f);
}

Json BrushToolSettings::toJson() const {
    Json j = Json::object();
    j.set("draw_size", double(radiusPx));
    j.set("z_intensity", double(strength));
    j.set("focal_shift", double(focal));
    j.set("rgb_intensity", double(rgbIntensity));
    if (paintBlend != 0) j.set("paint_blend", brushBlendId(paintBlend)); // (only when set: other files stay as they were)
    j.set("stroke", kStrokeIds[int(stroke)]);
    j.set("spray_scatter", double(sprayScatter));
    j.set("lazy_radius", double(lazyRadius));
    j.set("alpha", alphaName);
    if (!alphaPath.empty()) j.set("alpha_path", alphaPath);
    if (alphaInvert) j.set("alpha_invert", true);
    if (!inheritedAlpha.empty()) j.set("alpha_inherited", inheritedAlpha); // (only when set: other entries stay as they were)
    const AlphaOptions& a = alphaOptions;
    j.set("alpha_follow_stroke", a.followStroke); // (always: the VDM brush's default is on)
    if (a.angle != 0.0f) j.set("alpha_angle", double(a.angle));
    if (a.jitter != 0.0f) j.set("alpha_angle_jitter", double(a.jitter));
    if (a.scaleJitter != 0.0f) j.set("alpha_scale_jitter", double(a.scaleJitter));
    if (a.positionJitter != 0.0f) j.set("alpha_position_jitter", double(a.positionJitter));
    if (a.roll) j.set("alpha_roll", true); // (only when on: other brushes' entries stay as they were)
    if (a.rollWidth) j.set("alpha_roll_width", true);
    if (a.tileX != 1 || a.tileY != 1) {
        j.set("alpha_tile_x", a.tileX);
        j.set("alpha_tile_y", a.tileY);
    }
    j.set("pen_pressure_size", penPressureId(pressureSize)); // (always written: a missing one is the brush's default)
    j.set("pen_pressure_strength", penPressureId(pressureStrength));
    if (autoMask.any()) j.set("auto_mask", autoMask.toJson()); // (only when on: other brushes' entries stay as they were)
    if (!accumulate) j.set("accumulate", false); // (on is the default: files stay as they were)
    const BrushExtras d; // (only what differs: files stay as they were)
    if (extra.drift != d.drift) j.set("drift", double(extra.drift));
    if (extra.driftMode != d.driftMode) j.set("drift_mode", int(extra.driftMode));
    if (extra.driftMode == DriftMode::Custom)
        j.set("drift_x", double(extra.driftX)), j.set("drift_y", double(extra.driftY)), j.set("drift_z", double(extra.driftZ));
    if (extra.edgeReach != d.edgeReach) j.set("edge_reach", double(extra.edgeReach));
    if (extra.solidCore != d.solidCore) j.set("solid_core", double(extra.solidCore));
    if (extra.carryTurn) j.set("carry_turn", true);
    if (extra.bendSpread != d.bendSpread) j.set("bend_spread", double(extra.bendSpread));
    if (!extra.bendThickness) j.set("bend_keep_thickness", false);
    if (!extra.bendConnected) j.set("bend_connected", false);
    return j;
}

void BrushToolSettings::applyJson(const Json& j) {
    if (!j.isObject()) return;
    readFloat(j, "draw_size", radiusPx);
    readFloat(j, "z_intensity", strength);
    readFloat(j, "focal_shift", focal);
    readFloat(j, "rgb_intensity", rgbIntensity);
    if (j["paint_blend"].isString() && !parseBrushBlend(j["paint_blend"].asString(), paintBlend)) paintBlend = 0;
    readFloat(j, "spray_scatter", sprayScatter);
    readFloat(j, "lazy_radius", lazyRadius);
    for (int i = 0; i < int(StrokeType::Count); ++i)
        if (j["stroke"].asString() == kStrokeIds[i]) stroke = StrokeType(i);
    if (j["alpha"].isString()) {
        alphaName = j["alpha"].asString();
        alphaPath = j["alpha_path"].isString() ? j["alpha_path"].asString() : std::string();
        alphaInvert = j["alpha_invert"].asBool(false);
    }
    if (j["alpha_inherited"].isString()) inheritedAlpha = j["alpha_inherited"].asString();
    AlphaOptions& a = alphaOptions;
    a.followStroke = j["alpha_follow_stroke"].asBool(a.followStroke);
    readFloat(j, "alpha_angle", a.angle);
    readFloat(j, "alpha_angle_jitter", a.jitter);
    readFloat(j, "alpha_scale_jitter", a.scaleJitter);
    readFloat(j, "alpha_position_jitter", a.positionJitter);
    a.roll = j["alpha_roll"].asBool(a.roll);
    a.rollWidth = j["alpha_roll_width"].asBool(a.rollWidth);
    a.tileX = int(j["alpha_tile_x"].asNumber(a.tileX));
    a.tileY = int(j["alpha_tile_y"].asNumber(a.tileY));
    pressureSize = penPressureFromId(j["pen_pressure_size"].asString(), pressureSize);
    pressureStrength = penPressureFromId(j["pen_pressure_strength"].asString(), pressureStrength);
    if (j.has("auto_mask")) autoMask.applyJson(j["auto_mask"]);
    accumulate = j["accumulate"].asBool(accumulate);
    readFloat(j, "drift", extra.drift);
    extra.driftMode = DriftMode(std::clamp(int(j["drift_mode"].asNumber(int(extra.driftMode))), 0, int(DriftMode::Custom)));
    readFloat(j, "drift_x", extra.driftX);
    readFloat(j, "drift_y", extra.driftY);
    readFloat(j, "drift_z", extra.driftZ);
    readFloat(j, "edge_reach", extra.edgeReach);
    readFloat(j, "solid_core", extra.solidCore);
    extra.carryTurn = j["carry_turn"].asBool(extra.carryTurn);
    readFloat(j, "bend_spread", extra.bendSpread);
    extra.bendThickness = j["bend_keep_thickness"].asBool(extra.bendThickness);
    extra.bendConnected = j["bend_connected"].asBool(extra.bendConnected);
    clamp();
}

std::string brushSettingsKey(const std::string& builtinName, const std::string& customName) {
    return customName.empty() ? "builtin:" + builtinName : "custom:" + customName;
}

BrushToolSettings BrushSettingsStore::switchBrush(const std::string& from, const std::string& to,
                                                  const BrushToolSettings& current) {
    const bool fromSmooth = from == brushSettingsKey(brushName(BrushType::Smooth));
    if (!from.empty()) session_[from] = current;
    if (!from.empty() && !fromSmooth) lastSolid_ = current, hasLastSolid_ = true;
    BrushToolSettings next = current; // a brush not used yet: the current values, nothing jumps
    // ...but not Smooth's: its Size, Falloff, stroke and alpha are for smoothing (a project saved on Smooth, or a session
    // that began there, has no other brush's values to go back to: Clay picked next kept Smooth's cursor and tip).
    if (fromSmooth && !known(to)) {
        next = hasLastSolid_ ? lastSolid_ : BrushToolSettings();
        if (!hasLastSolid_) { // (Intensity and Colour intensity are the live ones: Smooth has its own Intensity)
            next.strength = current.strength;
            next.rgbIntensity = current.rgbIntensity;
        }
    }
    if (auto it = session_.find(to); it != session_.end()) next = it->second;
    else if (auto s = saved_.find(to); s != saved_.end()) next = s->second;
    else {
        const BrushToolSettings own = shipped(to); // ...except pen pressure, the brush's own (a grab brush's Size off)
        next.pressureSize = own.pressureSize;
        next.pressureStrength = own.pressureStrength;
        next.autoMask = own.autoMask; // (none: the last brush's auto-masking is its own)
        next.accumulate = own.accumulate; // (a brush's own: one brush's Accumulate off is not another's)
        next.extra = own.extra; // (the same for Drift and the move options)
        next.alphaOptions.roll = own.alphaOptions.roll; // (Roll is a brush's own: it changes the whole stroke, so it never follows to the next)
        next.alphaOptions.rollWidth = own.alphaOptions.rollWidth;
        next.paintBlend = own.paintBlend; // (a blend mode belongs to the brush it was set on: Multiply never follows to the next)
        if (to == brushSettingsKey(brushName(BrushType::Vdm))) next.alphaOptions = own.alphaOptions; // (turns with the drag)
    }
    if (shareSizeIntensity) {
        next.radiusPx = current.radiusPx;
        next.strength = current.strength;
    }
    return next;
}

bool BrushSettingsStore::savedFor(const std::string& key, BrushToolSettings& out) const {
    const auto it = saved_.find(key);
    if (it == saved_.end()) return false;
    out = it->second;
    return true;
}

bool BrushSettingsStore::peek(const std::string& key, BrushToolSettings& out) const {
    if (const auto it = session_.find(key); it != session_.end()) {
        out = it->second;
        return true;
    }
    return savedFor(key, out);
}

bool BrushSettingsStore::storeAlpha(const std::string& key, const BrushToolSettings& live) {
    const auto it = saved_.find(key);
    const bool hadPicture = it != saved_.end() && !it->second.alphaPath.empty();
    if (live.alphaPath.empty() && !hadPicture) return false;
    BrushToolSettings s = it != saved_.end() ? it->second : shipped(key);
    if (s.alphaName == live.alphaName && s.alphaPath == live.alphaPath && s.alphaInvert == live.alphaInvert &&
        s.alphaOptions == live.alphaOptions)
        return false;
    s.alphaName = live.alphaName;
    s.alphaPath = live.alphaPath;
    s.alphaInvert = live.alphaInvert;
    s.alphaOptions = live.alphaOptions; // (a rolled picture without Roll is another brush)
    s.inheritedAlpha.clear();
    saved_[key] = s;
    return true;
}

bool BrushSettingsStore::storeAlphaOptions(const std::string& key, const BrushToolSettings& live) {
    const auto it = saved_.find(key);
    if (it == saved_.end() || it->second.alphaPath.empty() || it->second.alphaPath != live.alphaPath) return false;
    if (it->second.alphaOptions == live.alphaOptions) return false;
    it->second.alphaOptions = live.alphaOptions;
    return true;
}

void BrushSettingsStore::store(const std::string& key, const BrushToolSettings& s) {
    saved_[key] = s;
    session_[key] = s;
}

BrushToolSettings BrushSettingsStore::reset(const std::string& key) {
    saved_.erase(key);
    session_.erase(key);
    return shipped(key);
}

BrushToolSettings BrushSettingsStore::shipped(const std::string& key) {
    BrushToolSettings s;
    if (key == brushSettingsKey(brushName(BrushType::Vdm))) {
        s.stroke = StrokeType::DragRect;     // stamps a VDM where you drag (PanelVdm.cpp)
        s.alphaOptions.followStroke = true; // ...turned by the drag, as before the VDM's own Angle options (#136)
    }
    for (BrushType t : {BrushType::Move, BrushType::KelvinGrab, BrushType::KelvinTwist, BrushType::KelvinScale,
                        BrushType::Tendril, BrushType::KelvinSnake, BrushType::Bend, BrushType::Carry})
        if (key == brushSettingsKey(brushName(t))) s.pressureSize = PenPressure::Off;
    return s;
}

Json BrushSettingsStore::toJson() const {
    Json brushes = Json::object();
    for (const auto& [key, s] : saved_) brushes.set(key, s.toJson());
    Json j = Json::object();
    j.set("format", "sculptforge-brush-settings");
    j.set("version", 1);
    j.set("share_size_intensity", shareSizeIntensity);
    j.set("brushes", std::move(brushes));
    return j;
}

void BrushSettingsStore::applyJson(const Json& j) {
    shareSizeIntensity = j["share_size_intensity"].asBool(shareSizeIntensity);
    const Json& brushes = j["brushes"];
    if (!brushes.isObject()) return;
    for (const auto& [key, value] : brushes.members()) {
        if (!value.isObject()) continue;
        const std::string stored = key.rfind("builtin:", 0) == 0 ? legacy::modernize(key) : key; // (a built-in brush's old name)
        BrushToolSettings s = shipped(stored); // (files before 0.11.1 have no pen pressure: the brush's default)
        s.applyJson(value);
        saved_[stored] = s;
    }
}

bool BrushSettingsStore::save(const std::string& path, std::string& error) const {
    std::error_code ec;
    std::filesystem::create_directories(utf8Path(path).parent_path(), ec);
    const std::string tmp = path + ".tmp";
    {
        std::ofstream f(utf8Path(tmp), std::ios::binary);
        if (!(f << toJson().dump(true) << "\n")) {
            error = "Cannot write " + path;
            return false;
        }
    }
    return replaceFile(utf8Path(tmp), utf8Path(path), error);
}

bool BrushSettingsStore::load(const std::string& path, std::string& error) {
    std::ifstream f(utf8Path(path), std::ios::binary);
    if (!f) return true; // nothing saved yet
    const std::string text((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    Json j;
    if (!Json::parse(text, j, error)) {
        error = path + ": " + error;
        return false;
    }
    applyJson(j);
    return true;
}

} // namespace sf
