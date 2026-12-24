// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Per-brush settings (#78): the app side of core/BrushSettings.h. A brush switch is noticed once per frame, outside
// strokes, so every way of picking a brush (shelf, pickers, keys, the Library, scripts, Ctrl-held brushes) behaves
// the same without each of them knowing about it.
#include "app/App.h"
#include "app/AssetLibrary.h"
#include "app/BrushPreview.h"
#include "app/I18n.h"
#include "app/Ui.h"
#include <imgui.h>

#include "core/BrushLibrary.h"
#include "core/Image.h"

#include <algorithm>
#include <cmath>
#include <cctype>
#include <filesystem>

namespace sf {

namespace {

std::string lower(std::string s) {
    for (char& c : s) c = char(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

} // namespace

std::string App::brushSettingsPath() const {
    const std::string dir = appDataDir();
    return dir.empty() ? std::string() : dir + "/brush-settings.json";
}

std::string App::currentBrushKey() const {
    const bool custom = doc_.activeBrush >= 0 && doc_.activeBrush < int(doc_.brushes.size());
    return brushSettingsKey(brushName(brush_), custom ? doc_.brushes[size_t(doc_.activeBrush)].name : std::string());
}

BrushToolSettings App::liveBrushSettings() const {
    BrushToolSettings s;
    s.radiusPx = radiusPx_;
    s.strength = strength_;
    s.focal = focalShift_;
    s.rgbIntensity = rgbIntensity_;
    s.paintBlend = paintBlend_;
    s.stroke = strokeType_;
    s.sprayScatter = sprayScatter_;
    s.lazyRadius = lazyMouse_.radius;
    const BrushAlpha& a = doc_.brushAlpha;
    s.alphaName = a.empty() ? std::string("Round") : a.name;
    s.alphaPath = a.empty() ? std::string() : a.path;
    s.alphaInvert = !s.alphaPath.empty() && a.inverted;
    s.alphaOptions = alphaOptions_;
    s.pressureSize = penSize_;
    s.pressureStrength = penStrength_;
    s.autoMask = autoMask_;
    s.accumulate = accumulate_;
    s.inheritedAlpha = inheritedAlpha_;
    return s;
}

bool App::thumbnailLook(const std::string& key, BrushToolSettings& out) const {
    if (key == brushSettingsKey_) out = liveBrushSettings();
    else if (!brushSettings_.peek(key, out)) return false;
    // An alpha the brush only took over from the last one (a photo, a viewport capture) is not its own: the tile stays the clay ball.
    return hasAlphaLook(out) && !out.alphaIsInherited();
}

ImTextureID App::brushThumbnail(int brushType) {
    BrushToolSettings look;
    const bool has = brushType != kPaintBrush && brushType >= 0 && brushType < int(BrushType::Count) &&
                     thumbnailLook(brushSettingsKey(brushName(BrushType(brushType))), look);
    return thumbs_.brush(brushType, has ? &look : nullptr);
}

// True when `s` is just the look the recipe itself has (its own alpha and turn, the Dots stroke, no tiling): its thumbnail
// is then the recipe's own preview, the same before and after the brush is picked.
static bool recipesOwnLook(const BrushRecipe& r, const BrushToolSettings& s) {
    const AlphaOptions& o = s.alphaOptions;
    return s.alphaPath.empty() && !s.alphaInvert && s.stroke == StrokeType::Dots &&
           lower(s.alphaName) == lower(r.alpha.empty() ? std::string("Round") : r.alpha) && o.followStroke == r.alphaFollow && o.roll == r.alphaRoll &&
           o.angle == r.alphaAngle && o.tileX == 1 && o.tileY == 1;
}

ImTextureID App::recipeThumbnail(const BrushRecipe& recipe) {
    BrushToolSettings look;
    const bool has = thumbnailLook(brushSettingsKey("", recipe.name), look) && !recipesOwnLook(recipe, look);
    return thumbs_.recipe(recipe, has ? &look : nullptr);
}

void App::regenerateBrushThumbnail(int brushType) {
    BrushToolSettings look;
    const bool has = brushType != kPaintBrush && brushType >= 0 && brushType < int(BrushType::Count) &&
                     thumbnailLook(brushSettingsKey(brushName(BrushType(brushType))), look);
    thumbs_.regenerateBrush(brushType, has ? &look : nullptr);
}

void App::regenerateRecipeThumbnail(const BrushRecipe& recipe) {
    BrushToolSettings look;
    const bool has = thumbnailLook(brushSettingsKey("", recipe.name), look) && !recipesOwnLook(recipe, look);
    thumbs_.regenerateRecipe(recipe, has ? &look : nullptr);
}

void App::applyBrushSettings(const BrushToolSettings& in) {
    BrushToolSettings s = in;
    s.clamp();
    inheritedAlpha_ = s.inheritedAlpha;
    radiusPx_ = s.radiusPx;
    strength_ = s.strength;
    focalShift_ = s.focal;
    rgbIntensity_ = s.rgbIntensity;
    paintBlend_ = s.paintBlend;
    strokeType_ = s.stroke;
    sprayScatter_ = s.sprayScatter;
    lazyMouse_.radius = s.lazyRadius;
    alphaOptions_ = s.alphaOptions;
    penSize_ = s.pressureSize;
    penStrength_ = s.pressureStrength;
    autoMask_ = s.autoMask;
    accumulate_ = s.accumulate;
    // The alpha, loaded only when it differs; one that can't be loaded any more (a moved image) leaves the current.
    const BrushToolSettings live = liveBrushSettings();
    if (lower(live.alphaName) == lower(s.alphaName) && live.alphaPath == s.alphaPath && live.alphaInvert == s.alphaInvert)
        return;
    if (s.alphaPath.empty()) {
        BrushAlpha a;
        if (BrushAlpha::builtin(s.alphaName, a)) doc_.brushAlpha = std::move(a);
        return;
    }
    BrushAlpha a;
    std::string err;
    if (!BrushAlpha::fromFile(s.alphaPath, s.alphaName, s.alphaInvert, a, err)) {
        // Plain Round without Roll, never the last brush's alpha rolled. (What to do first: a narrow status line is cut.)
        BrushAlpha round;
        if (BrushAlpha::builtin("Round", round)) doc_.brushAlpha = std::move(round);
        alphaOptions_.roll = false;
        status_ = "Alpha not found, pick it again: '" + (s.alphaName.empty() ? s.alphaPath : s.alphaName) + "' (moved?)";
        return;
    }
    doc_.brushAlpha = std::move(a);
}

App::PressBrush App::brushNow() const {
    return {brush_, doc_.activeBrush, paintMode_, paintRgb_, invertToggle_, maskBrush_.on, faceGroupMode_, brushSettingsKey_, liveBrushSettings(), doc_.brushAlpha, doc_.brushVdm};
}

bool App::brushIs(const PressBrush& b) const {
    return b.brush == brush_ && b.custom == doc_.activeBrush && b.paint == paintMode_ && b.rgb == paintRgb_ && b.lower == invertToggle_ && b.mask == maskBrush_.on &&
           b.faceGroup == faceGroupMode_ && b.key == brushSettingsKey_ && b.vdm == doc_.brushVdm && b.settings == liveBrushSettings();
}

void App::useBrush(const PressBrush& b) {
    brush_ = b.brush;
    doc_.activeBrush = b.custom;
    paintMode_ = b.paint;
    paintRgb_ = b.rgb;
    invertToggle_ = b.lower;
    maskBrush_.on = b.mask;
    faceGroupMode_ = b.faceGroup;
    brushSettingsKey_ = b.key;
    doc_.brushVdm = b.vdm;
    doc_.brushAlpha = b.alpha; // (before the settings: they load an alpha from its file only when another one is on)
    applyBrushSettings(b.settings);
}

void App::initBrushSettings() {
    const bool recording = !options_.recordPath.empty() && options_.uiTest.empty(); // demo videos
    brushSettingsOn_ = !recording && !options_.benchmark && options_.timelapsePath.empty() &&
                       options_.renderPath.empty() && options_.measureIdle <= 0.0f && options_.measureStroke <= 0.0f && !options_.measureKeyNav;
    brushSettingsKey_ = currentBrushKey();
    registerPaintBlendCommand();
    registerAlphaOptionsCommand();
    registerAlphaPoolCommand();
    registerPenPressureCommand();
    registerAutoMaskCommand();
    shippedPenPressure();
    if (!brushSettingsOn_) return;
    std::string err;
    if (const std::string path = brushSettingsPath(); !path.empty() && !brushSettings_.load(path, err))
        SDL_Log("Brush settings: %s", err.c_str());
    if (BrushToolSettings s; brushSettings_.savedFor(brushSettingsKey_, s)) applyBrushSettings(s);
}

void App::syncBrushSettings() {
    if (drag_ != Drag::None) return;
    if (brushAfterHeld_) { // (unless yet another one was picked during that stroke)
        const PressBrush after = std::move(*brushAfterHeld_);
        brushAfterHeld_.reset();
        if (currentBrushKey() == brushSettingsKey_) useBrush(after);
    }
    // (a released stroke's waiting dabs have their own settings, queueDab: the next press already gets the brush picked now. An elastic
    // move's rest and a stamp's last placing read the live ones: these wait)
    if (doc_.sculptor.strokeActive() && (!strokeDraining() || kelvinStrokeBrush() || stampPlaced_)) return;
    syncAlphaTile();
    const std::string key = currentBrushKey();
    if (key == brushSettingsKey_) return;
    if (!brushSettingsOn_) { // (demo videos, benchmarks: their scripts set every value, but a grab brush's pen is its own)
        brushSettingsKey_ = key;
        shippedPenPressure();
        return;
    }
    const bool firstUse = !brushSettings_.known(key);
    const BrushToolSettings live = liveBrushSettings();
    const bool leavingOwnAlpha = firstUse && alphaIsBrushsOwn(brushSettingsKey_, live);
    BrushToolSettings next = brushSettings_.switchBrush(brushSettingsKey_, key, live);
    if (leavingOwnAlpha) { // a brush's own alpha stays with it: the next brush starts plain, thumbnail and strokes alike
        const BrushToolSettings plain = BrushSettingsStore::shipped(key);
        next.alphaName = plain.alphaName;
        next.alphaPath = plain.alphaPath;
        next.alphaInvert = plain.alphaInvert;
        next.alphaOptions = plain.alphaOptions;
    }
    // A brush not used yet strokes with the alpha on, but that alpha is not its own: its thumbnail keeps the plain ball.
    if (firstUse) next.inheritedAlpha = hasAlphaLook(next) ? next.alphaIdentity() : std::string();
    if (firstUse) recipeAlpha(next); // a brush-pack brush starts with its own alpha (or none), not the last brush's
    if (firstUse) recipePenPressure(next);
    applyBrushSettings(next);
    brushSettingsKey_ = key;
    syncAlphaTile();
}

// True when `s`'s alpha is the one the custom brush under `key` brought with it (a library or pack brush's own), not one
// picked for the session: that one must not spread to the next brush clicked.
bool App::alphaIsBrushsOwn(const std::string& key, const BrushToolSettings& s) const {
    if (key.rfind("custom:", 0) != 0 || !s.alphaPath.empty()) return false;
    for (const BrushRecipe& r : doc_.brushes) {
        if (brushSettingsKey("", r.name) != key) continue;
        const bool own = !r.alpha.empty() ? lower(s.alphaName) == lower(r.alpha) : !r.origin.pack.empty();
        return own && hasAlphaLook(s);
    }
    return false;
}

void App::recipeAlpha(BrushToolSettings& s) const {
    if (doc_.activeBrush < 0 || doc_.activeBrush >= int(doc_.brushes.size())) return;
    const BrushRecipe& r = doc_.brushes[size_t(doc_.activeBrush)];
    const bool turns = r.alphaFollow || r.alphaRoll || r.alphaAngle != 0.0f || r.alphaJitter != 0.0f; // (a shared brush's own turn, #136)
    if (r.alpha.empty() && r.origin.pack.empty() && !turns) return;
    if (!r.alpha.empty() || !r.origin.pack.empty()) {
        s.alphaName = r.alpha.empty() ? std::string("Round") : r.alpha;
        s.alphaPath.clear();
        s.alphaInvert = false;
        s.alphaOptions.tileX = s.alphaOptions.tileY = 1;
        s.inheritedAlpha.clear(); // (the brush's own, whatever was on before)
    }
    s.alphaOptions.followStroke = r.alphaFollow;
    s.alphaOptions.roll = r.alphaRoll;
    s.alphaOptions.angle = r.alphaAngle;
    s.alphaOptions.jitter = r.alphaJitter;
}

void App::recipePenPressure(BrushToolSettings& s) const {
    if (doc_.activeBrush < 0 || doc_.activeBrush >= int(doc_.brushes.size())) return;
    const BrushRecipe& r = doc_.brushes[size_t(doc_.activeBrush)];
    s.pressureSize = r.pressureSize;
    s.pressureStrength = r.pressureStrength;
}

void App::shippedPenPressure() {
    BrushToolSettings s = BrushSettingsStore::shipped(brushSettingsKey_);
    recipePenPressure(s);
    penSize_ = s.pressureSize;
    penStrength_ = s.pressureStrength;
}

void App::setPenPressure(bool size, PenPressure p) {
    (size ? penSize_ : penStrength_) = p;
    if (BrushRecipe* r = doc_.activeBrush >= 0 && doc_.activeBrush < int(doc_.brushes.size())
                             ? &doc_.brushes[size_t(doc_.activeBrush)]
                             : nullptr;
        r && (size ? r->pressureSize : r->pressureStrength) != p) {
        (size ? r->pressureSize : r->pressureStrength) = p; // a custom brush keeps it in its .sfbrush too
        saveBrushEdits(doc_.activeBrush);
    }
    const char* state = p == PenPressure::On ? "on" : p == PenPressure::Off ? "off" : "as Preferences > Tablet";
    status_ = std::string("Pen pressure > ") + (size ? "Size" : "Strength") + " for " +
              (activeRecipe() ? activeRecipe()->name : std::string(brushName(brush_))) + ": " + state;
}

void App::drawPenPressureSwitches(const char* id) {
    ImGui::PushID(id);
    ImGui::TextDisabled(tr("Pen pressure: %s"), activeRecipe() ? activeRecipe()->name.c_str() : brushLabel(brush_));
    const float labelW = std::max(ImGui::CalcTextSize(tr("Strength")).x, ImGui::CalcTextSize(tr("Size")).x) + ImGui::GetFontSize(); // (a clear gap before the segments)
    for (const bool size : {true, false}) {
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(tr(tr(size ? "Size" : "Strength")));
        ImGui::SameLine(labelW);
        if (size) ui::Segmented(*this, {"brush.pen_size_global", "brush.pen_size_on", "brush.pen_size_off"});
        else ui::Segmented(*this, {"brush.pen_strength_global", "brush.pen_strength_on", "brush.pen_strength_off"});
    }
    ImGui::PopID();
}

void App::registerPenPressureCommand() {
    commands_.add({"brush_pen_pressure",
                   "The current brush's own pen pressure switches (kept per brush; Save Brush Settings keeps them): "
                   "'global' follows Preferences > Tablet's Pressure > Size / Strength, 'on' and 'off' override it "
                   "for this brush. Omitted switches stay as they are.",
                   {{"size", ParamSpec::Type::String, "Pressure > Size: global, on or off.", false},
                    {"strength", ParamSpec::Type::String, "Pressure > Strength: global, on or off.", false}},
                   [this](Document&, const Args& a) -> CommandResult {
                       for (const char* key : {"size", "strength"}) {
                           const auto it = a.find(key);
                           if (it == a.end()) continue;
                           const std::string v = argString(a, key, "");
                           if (v != "global" && v != "on" && v != "off")
                               return {false, std::string(key) + " must be global, on or off"};
                           setPenPressure(std::string(key) == "size", penPressureFromId(v));
                       }
                       return {true, std::string("Pen pressure: size ") + penPressureId(penSize_) + " (" +
                                         (pressureSizeOn() ? "on" : "off") + "), strength " +
                                         penPressureId(penStrength_) + " (" + (pressureStrengthOn() ? "on" : "off") + ")"};
                   }});
}

void App::syncAlphaTile() { // Tile lives on the alpha (a new alpha starts at 1 x 1): the brush's option wins
    alphaOptions_.clamp();
    doc_.brushAlpha.tileX = alphaOptions_.tileX;
    doc_.brushAlpha.tileY = alphaOptions_.tileY;
}

void App::registerPaintBlendCommand() {
    using T = ParamSpec::Type;
    commands_.add({"brush_paint_blend",
                   "The brush's Blend mode for painting colour (Draw palette; kept per brush): how the paint mixes with the colour "
                   "already there, with the paint layers' maths. normal, multiply, screen, overlay, soft_light, add, subtract, "
                   "darken, lighten, difference, or erase (paint back to white, a layer's coverage away).",
                   {{"mode", T::String, "The blend mode.", true}},
                   [this](Document&, const Args& a) -> CommandResult {
                       uint8_t mode = 0;
                       if (!parseBrushBlend(argString(a, "mode"), mode))
                           return {false, "Unknown blend mode '" + argString(a, "mode") +
                                              "' (normal, multiply, screen, overlay, soft_light, add, subtract, darken, lighten, difference, erase)"};
                       paintBlend_ = mode;
                       return {true, std::string("Paint blend: ") + brushBlendLabel(mode)};
                   }});
}

void App::registerAlphaOptionsCommand() {
    using T = ParamSpec::Type;
    commands_.add({"brush_alpha_options",
                   "The brush's alpha options (Alpha palette; kept per brush): follow the stroke's direction, a fixed "
                   "angle, a random angle per dab, and tiling. Omitted options stay as they are.",
                   {{"follow_stroke", T::Bool, "Turn the alpha along the stroke (smoothed over 20 pixels).", false},
                    {"angle", T::Number, "Fixed angle in degrees, -180..180 (counter-clockwise).", false},
                    {"angle_jitter", T::Number, "Random turn per dab, up to this many degrees either way (0..180).", false},
                    {"scale_jitter", T::Number, "Random size per dab, up to this many percent bigger or smaller (0..90).", false},
                    {"position_jitter", T::Number, "Random shift per dab, up to this many percent of the dab's radius (0..100).", false},
                    {"roll", T::Bool, "Roll (Stroke settings): lay the alpha along the stroke as one continuous strip, one whole alpha per tile, its top along the path.", false},
                    {"roll_width", T::Bool, "With Roll, pen pressure narrows the strip (each tile keeps its length).", false},
                    {"tile_x", T::Number, "Repeat the alpha this many times across the dab (1..8).", false},
                    {"tile_y", T::Number, "Repeat the alpha this many times down the dab (1..8).", false}},
                   [this](Document&, const Args& a) -> CommandResult {
                       AlphaOptions& o = alphaOptions_;
                       o.followStroke = argBool(a, "follow_stroke", o.followStroke);
                       o.angle = float(argNumber(a, "angle", o.angle));
                       o.jitter = float(argNumber(a, "angle_jitter", o.jitter));
                       o.scaleJitter = float(argNumber(a, "scale_jitter", o.scaleJitter));
                       o.positionJitter = float(argNumber(a, "position_jitter", o.positionJitter));
                       o.roll = argBool(a, "roll", o.roll);
                       o.rollWidth = argBool(a, "roll_width", o.rollWidth);
                       o.tileX = int(std::lround(argNumber(a, "tile_x", o.tileX)));
                       o.tileY = int(std::lround(argNumber(a, "tile_y", o.tileY)));
                       syncAlphaTile();
                       if (vdmBrushActive()) // the VDM brush's Stamp rotation (#136): no tiling there
                           return {true, std::string("VDM: ") + (o.followStroke ? "follows the drag, " : "") + "angle " +
                                             std::to_string(int(std::lround(o.angle))) + ", jitter " +
                                             std::to_string(int(std::lround(o.jitter)))};
                       return {true, std::string("Alpha: ") + (o.roll ? "rolls along the stroke, " : "") + (o.followStroke ? "follows the stroke, " : "") + "angle " +
                                         std::to_string(int(std::lround(o.angle))) + ", jitter " +
                                         std::to_string(int(std::lround(o.jitter))) + ", scale jitter " +
                                         std::to_string(int(std::lround(o.scaleJitter))) + "%, position jitter " +
                                         std::to_string(int(std::lround(o.positionJitter))) + "%, tile " +
                                         std::to_string(o.tileX) + " x " + std::to_string(o.tileY)};
                   }});
}

// The alpha pool (core/AlphaOptions.h): each dab takes one of these alphas at random. Not kept per brush or in the
// project: a folder of scans is one command (or one right-click in the Library) away.
void App::registerAlphaPoolCommand() {
    using T = ParamSpec::Type;
    commands_.add({"brush_alpha_pool",
                   "The alpha pool: each dab (and each Drag Stamp) draws with one of these alphas, picked at random. "
                   "Use a folder of images, or add alphas one at a time; clear empties it. Combine with Angle, Scale and "
                   "Position jitter so the detail never repeats.",
                   {{"folder", T::String, "Replace the pool with the images in this folder (up to 32, A-Z).", false},
                    {"path", T::String, "Add this image file to the pool.", false},
                    {"name", T::String, "Add this built-in alpha to the pool.", false},
                    {"clear", T::Bool, "Empty the pool (the brush draws with its own alpha again).", false}},
                   [this](Document&, const Args& a) -> CommandResult {
                       if (argBool(a, "clear", false)) {
                           alphaPool_.reset();
                           return {true, "Alpha pool emptied"};
                       }
                       if (const std::string folder = argString(a, "folder"); !folder.empty()) {
                           std::string err;
                           auto pool = AlphaPool::fromFolder(folder, err);
                           if (!pool) return {false, err};
                           alphaPool_ = std::move(pool);
                       } else if (const std::string path = argString(a, "path"); !path.empty()) {
                           std::string err;
                           const auto stem = std::filesystem::path(std::u8string(path.begin(), path.end())).stem().u8string();
                           BrushAlpha alpha;
                           if (!BrushAlpha::fromFile(path, std::string(stem.begin(), stem.end()), false, alpha, err,
                                                     AlphaPool::kSide))
                               return {false, err};
                           alphaPool_ = (alphaPool_ ? alphaPool_ : std::make_shared<const AlphaPool>())->with(std::move(alpha));
                       } else if (const std::string name = argString(a, "name"); !name.empty()) {
                           BrushAlpha alpha; // (a Creature Skin or catalogue one at the pool's size)
                           if (!(BrushAlpha::isLarge(name) ? BrushAlpha::builtinAt(name, AlphaPool::kSide, alpha) : BrushAlpha::builtin(name, alpha)))
                               return {false, "Unknown alpha: " + name};
                           alphaPool_ = (alphaPool_ ? alphaPool_ : std::make_shared<const AlphaPool>())->with(std::move(alpha));
                       } else {
                           return {false, "Give a folder, a path or a built-in name (or clear)"};
                       }
                       return {true, "Alpha pool: " + std::to_string(alphaPool_->size()) + " alphas"};
                   }});
}

void App::saveBrushSettings() {
    syncBrushSettings(); // (the live values belong to the brush picked now)
    brushSettings_.store(brushSettingsKey_, liveBrushSettings());
    if (BrushRecipe* r = doc_.activeBrush >= 0 && doc_.activeBrush < int(doc_.brushes.size())
                             ? &doc_.brushes[size_t(doc_.activeBrush)]
                             : nullptr;
        r && (r->alphaFollow != alphaOptions_.followStroke || r->alphaRoll != alphaOptions_.roll ||
              r->alphaAngle != alphaOptions_.angle || r->alphaJitter != alphaOptions_.jitter)) {
        r->alphaFollow = alphaOptions_.followStroke; // the brush's .sfbrush (and so its packs and codes) keeps them (#136)
        r->alphaRoll = alphaOptions_.roll;
        r->alphaAngle = alphaOptions_.angle;
        r->alphaJitter = alphaOptions_.jitter;
        r->clamp();
        saveBrushEdits(doc_.activeBrush);
        watchActiveBrush(); // (saved now: the autosave has nothing left to do)
    }
    std::string err;
    const std::string path = brushSettingsPath();
    if (!brushSettingsOn_ || path.empty()) status_ = "Brush settings kept for this session";
    else if (!brushSettings_.save(path, err)) status_ = err;
    else status_ = "Saved this brush's settings: it starts with them from now on";
}

// A picture alpha (Load image..., the library's, a pack's) is the brush's own choice: it is remembered for the next start
// without Save Brush Settings (a member lost it at every restart). Only the alpha goes into the saved entry.
void App::keepPickedAlpha() {
    if (!brushSettingsOn_ || brushSettingsPath().empty()) return;
    syncBrushSettings();
    if (!brushSettings_.storeAlpha(brushSettingsKey_, liveBrushSettings())) return;
    std::string err;
    if (!brushSettings_.save(brushSettingsPath(), err)) status_ = err;
    else if (!doc_.brushAlpha.path.empty()) status_ = "Alpha '" + doc_.brushAlpha.name + "' kept for this brush";
}

// Roll, angle or tiling changed after the pick (any switch, key or command): the kept picture keeps them too. Every frame.
void App::keepAlphaOptions() {
    if (!brushSettingsOn_ || drag_ != Drag::None || doc_.sculptor.strokeActive() || currentBrushKey() != brushSettingsKey_) return;
    // Not while a slider is dragged: each change writes the file, and on Windows that can wait on a scanner. On release.
    if (ImGui::IsAnyItemActive()) return;
    if (doc_.brushAlpha.path.empty() || !brushSettings_.storeAlphaOptions(brushSettingsKey_, liveBrushSettings())) return;
    std::string err;
    if (const std::string path = brushSettingsPath(); !path.empty() && !brushSettings_.save(path, err)) status_ = err;
}

void App::restartBrushSettingsForTest() {
    brushSettings_ = BrushSettingsStore();
    BrushAlpha round;
    if (BrushAlpha::builtin("Round", round)) doc_.brushAlpha = std::move(round);
    std::string err;
    if (const std::string path = brushSettingsPath(); !path.empty() && !brushSettings_.load(path, err)) status_ = err;
    brushSettingsKey_ = currentBrushKey();
    if (BrushToolSettings s; brushSettings_.savedFor(brushSettingsKey_, s)) applyBrushSettings(s);
}

void App::resetBrushSettings() {
    syncBrushSettings();
    const bool wasSaved = brushSettings_.hasSaved(brushSettingsKey_);
    BrushToolSettings shipped = brushSettings_.reset(brushSettingsKey_);
    recipeAlpha(shipped); // (a pack brush's own alpha is part of its defaults)
    recipePenPressure(shipped);
    applyBrushSettings(shipped);
    std::string err;
    if (wasSaved && brushSettingsOn_ && !brushSettingsPath().empty() && !brushSettings_.save(brushSettingsPath(), err))
        status_ = err;
    else
        status_ = "Brush reset to its default settings";
}

void App::setShareBrushSize(bool on) {
    brushSettings_.shareSizeIntensity = on;
    std::string err;
    if (brushSettingsOn_ && !brushSettingsPath().empty() && !brushSettings_.save(brushSettingsPath(), err)) status_ = err;
}

} // namespace sf
