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

// Smooth's own Intensity, as an entry among the brushes: an older version loads it as a brush nobody picks and writes
// it back, so saving there does not lose it (no brush's key starts like this).
const char* const kSmoothIntensityKey = "smooth-intensity";

bool isSmoothKey(const std::string& key) { return key == brushSettingsKey(brushName(BrushType::Smooth)); }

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
    if (a.tileX != 1 || a.tileY != 1) {
        j.set("alpha_tile_x", a.tileX);
        j.set("alpha_tile_y", a.tileY);
    }
    j.set("pen_pressure_size", penPressureId(pressureSize)); // (always written: a missing one is the brush's default)
    j.set("pen_pressure_strength", penPressureId(pressureStrength));
    if (autoMask.any()) j.set("auto_mask", autoMask.toJson()); // (only when on: other brushes' entries stay as they were)
    if (!accumulate) j.set("accumulate", false); // (on is the default: files stay as they were)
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
    a.tileX = int(j["alpha_tile_x"].asNumber(a.tileX));
    a.tileY = int(j["alpha_tile_y"].asNumber(a.tileY));
    pressureSize = penPressureFromId(j["pen_pressure_size"].asString(), pressureSize);
    pressureStrength = penPressureFromId(j["pen_pressure_strength"].asString(), pressureStrength);
    if (j.has("auto_mask")) autoMask.applyJson(j["auto_mask"]);
    accumulate = j["accumulate"].asBool(accumulate);
    clamp();
}

Json BrushToolSettings::changesJson(const BrushToolSettings& factory) const {
    const Json mine = toJson(), base = factory.toJson();
    // The alpha's name, file and invert are read together: the name goes with either of the others.
    const bool alpha = alphaName != factory.alphaName || alphaPath != factory.alphaPath || alphaInvert != factory.alphaInvert;
    Json out = Json::object();
    for (const auto& [key, value] : mine.members())
        if (!base.has(key) || base[key].dump() != value.dump() || (alpha && key == "alpha")) out.set(key, value);
    return out;
}

void BrushToolSettings::takeChanges(const BrushToolSettings& before, const BrushToolSettings& after) {
    auto take = [](auto& mine, const auto& was, const auto& now) {
        if (!(was == now)) mine = now;
    };
    take(radiusPx, before.radiusPx, after.radiusPx);
    take(strength, before.strength, after.strength);
    take(focal, before.focal, after.focal);
    take(rgbIntensity, before.rgbIntensity, after.rgbIntensity);
    take(paintBlend, before.paintBlend, after.paintBlend);
    take(stroke, before.stroke, after.stroke);
    take(sprayScatter, before.sprayScatter, after.sprayScatter);
    take(lazyRadius, before.lazyRadius, after.lazyRadius);
    if (before.alphaIdentity() != after.alphaIdentity()) {
        alphaName = after.alphaName;
        alphaPath = after.alphaPath;
        alphaInvert = after.alphaInvert;
        inheritedAlpha.clear(); // (picked for this brush: its own now)
    }
    AlphaOptions& a = alphaOptions;
    const AlphaOptions &was = before.alphaOptions, &now = after.alphaOptions;
    take(a.followStroke, was.followStroke, now.followStroke);
    take(a.angle, was.angle, now.angle);
    take(a.jitter, was.jitter, now.jitter);
    take(a.scaleJitter, was.scaleJitter, now.scaleJitter);
    take(a.positionJitter, was.positionJitter, now.positionJitter);
    take(a.tileX, was.tileX, now.tileX);
    take(a.tileY, was.tileY, now.tileY);
    take(pressureSize, before.pressureSize, after.pressureSize);
    take(pressureStrength, before.pressureStrength, after.pressureStrength);
    for (int i = 0; i < AutoMask::Count; ++i) {
        AutoMaskChannel& c = autoMask.channel[i];
        const AutoMaskChannel &b = before.autoMask.channel[i], &n = after.autoMask.channel[i];
        take(c.on, b.on, n.on);
        take(c.strength, b.strength, n.strength);
        take(c.curve, b.curve, n.curve);
    }
    take(autoMask.cavityInvert, before.autoMask.cavityInvert, after.autoMask.cavityInvert);
    take(autoMask.viewAngle, before.autoMask.viewAngle, after.autoMask.viewAngle);
    take(accumulate, before.accumulate, after.accumulate);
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

void BrushSettingsStore::store(const std::string& key, const BrushToolSettings& s) {
    saved_[key] = s;
    session_[key] = s;
}

BrushToolSettings BrushSettingsStore::reset(const std::string& key) {
    saved_.erase(key);
    session_.erase(key);
    if (isSmoothKey(key)) saved_.erase(kSmoothIntensityKey);
    return shipped(key);
}

bool BrushSettingsStore::keepChanges(const std::string& key, const BrushToolSettings& before,
                                     const BrushToolSettings& edited) {
    BrushToolSettings after = edited;
    if (shareSizeIntensity) after.radiusPx = before.radiusPx, after.strength = before.strength;
    if (before == after) return false;
    auto it = saved_.find(key);
    if (it == saved_.end()) it = saved_.emplace(key, shipped(key)).first;
    it->second.takeChanges(before, after);
    return true;
}

bool BrushSettingsStore::modified(const std::string& key) const {
    float smooth = 0.0f;
    if (isSmoothKey(key) && savedSmoothIntensity(smooth) && smooth != BrushToolSettings().strength) return true;
    const auto it = saved_.find(key);
    if (it == saved_.end()) return false;
    BrushToolSettings kept = it->second;
    const BrushToolSettings factory = shipped(key);
    if (isSmoothKey(key)) kept.strength = factory.strength; // (Smooth does not use it: its own entry, above)
    return !kept.changesJson(factory).members().empty();
}

void BrushSettingsStore::keepSmoothIntensity(float v) {
    BrushToolSettings s;
    s.strength = std::clamp(v, 0.0f, 1.0f);
    saved_[kSmoothIntensityKey] = s;
}

bool BrushSettingsStore::savedSmoothIntensity(float& out) const {
    const auto it = saved_.find(kSmoothIntensityKey);
    if (it == saved_.end()) return false;
    out = it->second.strength;
    return true;
}

size_t BrushSettingsStore::savedCount() const { return saved_.size() - saved_.count(kSmoothIntensityKey); }

BrushToolSettings BrushSettingsStore::shipped(const std::string& key) {
    BrushToolSettings s;
    if (key == brushSettingsKey(brushName(BrushType::Vdm))) {
        s.stroke = StrokeType::DragRect;     // stamps a VDM where you drag (PanelVdm.cpp)
        s.alphaOptions.followStroke = true; // ...turned by the drag, as before the VDM's own Angle options (#136)
    }
    for (BrushType t : {BrushType::Move, BrushType::KelvinGrab, BrushType::KelvinTwist, BrushType::KelvinScale,
                        BrushType::Tendril, BrushType::KelvinSnake})
        if (key == brushSettingsKey(brushName(t))) s.pressureSize = PenPressure::Off;
    return s;
}

Json BrushSettingsStore::toJson() const {
    Json brushes = Json::object();
    for (const auto& [key, s] : saved_) brushes.set(key, s.changesJson(shipped(key)));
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

bool BrushSettingsStore::save(const std::string& path, std::string& error) {
    std::error_code ec;
    std::filesystem::create_directories(utf8Path(path).parent_path(), ec);
    if (path == unreadable_ && std::filesystem::exists(utf8Path(path), ec)) {
        std::string copy;
        for (int n = 1; n < 100 && copy.empty(); ++n) {
            const std::string to = path + ".bad" + (n > 1 ? std::to_string(n) : std::string());
            if (std::filesystem::exists(utf8Path(to), ec)) continue;
            if (!std::filesystem::copy_file(utf8Path(path), utf8Path(to), ec)) break;
            copy = to;
        }
        if (copy.empty()) {
            error = "Cannot keep a copy of " + path + ", so it is not written";
            return false;
        }
        keptCopy_ = std::move(copy);
    }
    if (path == unreadable_) unreadable_.clear();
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
    std::error_code ec;
    if (!f && !std::filesystem::exists(utf8Path(path), ec)) return true; // nothing saved yet
    const std::string text((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    Json j;
    if (!f || !Json::parse(text, j, error) || !j["brushes"].isObject()) {
        error = path + ": " + (error.empty() ? std::string("not a brush settings file") : error);
        unreadable_ = path;
        return false;
    }
    applyJson(j);
    return true;
}

} // namespace sf
