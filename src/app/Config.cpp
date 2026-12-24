// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Default actions and shortcuts, the preferences' autosave, Save Layout / Revert / Export / Import Interface,
// the Preferences > Saving & Layouts / Interface / Hotkeys / Library sections, the F1
// Controls sheet (generated from the action registry) and classic
// shortcut assignment.
#include <cstdlib>
#include "app/MemberSignin.h"
#include "app/IconsUsed.h"
#include "app/UiScale.h"
#include "app/NativeDialog.h"
#include "app/Config.h"
#include "app/OrbitSpeed.h"

#include "app/App.h"
#include "app/StoreBilling.h"
#include "app/Demo.h"
#include "app/UiServe.h"
#include "app/CrashLog.h"
#include "core/PerfTrace.h"
#include "app/LookSchemes.h"
#include "app/Palettes.h"
#include "app/Ui.h"
#include "app/I18n.h"
#include "app/UserData.h"
#include "core/ExtractMirror.h"
#include "core/FileReplace.h"
#include "core/LegacyNames.h"
#include "core/Bake.h"
#include "core/MaskColour.h"
#include "core/ListSort.h"
#include "core/Micro.h"
#include "core/FigurePose.h"
#include "core/Multires.h"
#include "core/Script.h"
#include "core/Units.h"
#include "core/Utf8Path.h"

#include <IconsLucide.h>
#include <imgui_internal.h>

#include <algorithm>
#include <ctime>
#include <unordered_map>
#include <array>
#include <cctype>
#include <cfloat>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <map>
#include <span>

namespace sf {

namespace assets {
extern const unsigned char fontSemiBold[];
extern const unsigned long long fontSemiBold_size;
extern const unsigned char fontLucide[];
extern const unsigned long long fontLucide_size;
} // namespace assets

void lookToJson(const UiPrefs& p, Json& j) {
    Json look = Json::object();
    look.set("name", std::string(looks::lookKey(looks::LookId(p.look.look))));
    look.set("scheme", p.look.scheme);
    look.set("matchOmarchy", p.look.matchOmarchy);
    look.set("custom", looks::customToJson(p.look.custom, p.look.customColours)); // kept while off, so switching it on finds them
    look.set("phosphor", std::string(p.look.amber ? "amber" : "green"));
    look.set("effects", p.look.effects);
    look.set("outlines", std::string(p.look.outlines == 0 ? "off" : p.look.outlines == 2 ? "on" : "subtle"));
    look.set("outlineOpacity", double(p.look.outlineOpacity));
    look.set("popupColors", std::string(p.look.rolePopups ? "role" : "plain"));
    j.set("look", std::move(look));
    j.set("layout", std::string(p.shellLayout == 1 ? "sculptforge" : "classic"));
}

bool lookFromJson(const Json& j, UiPrefs& p) {
    if (!j.isObject()) return false;
    if (const Json& look = j["look"]; look.isObject()) {
        if (look["name"].isString()) p.look.look = int(looks::lookFromKey(look["name"].asString()));
        if (look["scheme"].isString() && looks::findScheme(look["scheme"].asString())) p.look.scheme = look["scheme"].asString();
        p.look.matchOmarchy = look["matchOmarchy"].asBool(p.look.matchOmarchy);
        looks::customFromJson(look["custom"], p.look.custom, p.look.customColours);
        if (look["phosphor"].isString()) p.look.amber = look["phosphor"].asString() == "amber";
        p.look.effects = look["effects"].asBool(p.look.effects);
        if (look["outlines"].isString()) {
            const std::string o = look["outlines"].asString();
            p.look.outlines = o == "off" ? 0 : o == "on" ? 2 : 1;
        }
        p.look.outlineOpacity = std::clamp(float(look["outlineOpacity"].asNumber(p.look.outlineOpacity)), 0.0f, 1.0f);
        if (look["popupColors"].isString()) p.look.rolePopups = look["popupColors"].asString() != "plain";
    }
    if (j["layout"].isString()) p.shellLayout = j["layout"].asString() == "sculptforge" ? 1 : 0;
    return j["look"].isObject() || j["layout"].isString();
}

// Split view lenses in ui.json (UiPrefs::splitLens): words, so a hand edit reads.
const char* splitLensName(int lens) {
    static const char* const names[4] = {"free", "front", "right", "top"};
    return names[std::clamp(lens, 0, 3)];
}
int splitLensFromName(const std::string& name, int fallback) {
    for (int i = 0; i < 4; ++i)
        if (name == splitLensName(i)) return i;
    return fallback;
}

Json perfFlagsToJson(const PerfFlags& f) {
    Json j = Json::object();
    j.set("keepStrokesEditable", f.keepStrokesEditable);
    j.set("backgroundPreview", f.backgroundPreview);
    j.set("fastUpload", f.fastUpload);
    j.set("fastBigBrushes", f.fastBigBrushes);
    return j;
}
PerfFlags perfFlagsFromJson(const Json& j) {
    PerfFlags f;
    if (!j.isObject()) return f;
    f.keepStrokesEditable = j["keepStrokesEditable"].asBool(false);
    f.backgroundPreview = j["backgroundPreview"].asBool(false);
    f.fastUpload = j["fastUpload"].asBool(false);
    f.fastBigBrushes = j["fastBigBrushes"].asBool(false);
    return f;
}

Json toJson(const UiPrefs& p) {
    Json j = Json::object();
    j.set("popupInfo", p.popupInfo);
    j.set("helpOpacity", double(p.helpOpacity));
    j.set("tooltipDelay", double(p.tooltipDelay));
    j.set("reduceMotion", p.reduceMotion);
    j.set("oneSubpalette", p.oneSubpalette);
    j.set("autoCollapseLeft", p.autoCollapseLeft);
    j.set("autoCollapseRight", p.autoCollapseRight);
    j.set("uiScale", double(p.uiScale));
    if (p.menuSize > 0) j.set("menuSize", double(p.menuSize));
    if (!p.uiScaleByDisplay.empty()) { // per monitor (UiScale.h): {"DELL U2720Q 3840x2160": 0.8, ...}
        Json byDisplay = Json::object();
        for (const auto& [key, scale] : p.uiScaleByDisplay) byDisplay.set(key, double(scale));
        j.set("uiScaleByDisplay", byDisplay);
    }
    j.set("libraryAtStartup", p.libraryAtStartup);
    j.set("startupSplash", p.startupSplash);
    j.set("fixImportWinding", p.fixImportWinding);
    j.set("libraryFolder", p.libraryFolder);
    j.set("cameraNotch", double(p.cameraNotch));
    j.set("orbitLock", std::string(orbitLockName(p.orbitLock)));
    j.set("turntable", p.orbitLock == 1);
    j.set("inputStyle", std::string(p.inputStyle == 3 ? "maya" : p.inputStyle == 2 ? "blender" : p.inputStyle == 1 ? "sculptforge" : "classic"));
    j.set("emulateNumpad", p.emulateNumpad);
    j.set("frameDoubleTapMs", double(p.frameDoubleTapMs));
    j.set("rightClickQuickMenu", p.rightClickQuickMenu);
    j.set("modifierBrushes", toJson(p.modifierBrushes));
    j.set("brushSort", p.brushSort);
    j.set("alphaSort", p.alphaSort);
    j.set("materialSort", p.materialSort);
    j.set("librarySort", p.librarySort);
    if (!p.favouriteMaterials.empty()) {
        Json names = Json::array();
        for (const std::string& n : p.favouriteMaterials) names.push(n);
        j.set("favouriteMaterials", names);
    }
    if (!p.favouriteAlphas.empty()) {
        Json names = Json::array();
        for (const std::string& n : p.favouriteAlphas) names.push(n);
        j.set("favouriteAlphas", names);
    }
    if (!p.importedAlphas.empty()) {
        Json files = Json::array();
        for (const std::string& f : p.importedAlphas) files.push(f);
        j.set("importedAlphas", files);
    }
    if (!p.brushSet.empty()) j.set("brushSet", p.brushSet);
    j.set("spaceCamera", p.spaceCamera);
    if (p.nav.any()) j.set("navDrag", toJson(p.nav)); // Preferences > Navigation's custom drag gestures (NavBindings.h)
    j.set("emulate3Button", p.emulate3Button);
    j.set("mayaZoomHorizontal", p.mayaZoomHorizontal);
    j.set("wheelZoomToPointer", p.wheelZoomToPointer);
    j.set("orbitAtPointer", p.orbitAtPointer);
    j.set("benchTabs", p.benchTabs);
    j.set("mouseOrbitSpeed", p.mouseOrbitSpeed);
    j.set("invertZoom", p.invertZoom);
    j.set("invertTwist", p.invertTwist);
    j.set("touchTapUndo", p.touchTapUndo);
    j.set("touchTapRedo", p.touchTapRedo);
    j.set("touchTapFullscreen", p.touchTapFullscreen);
    j.set("touchDragSize", p.touchDragSize);
    j.set("touchDragIntensity", p.touchDragIntensity);
    if (p.touchFingerNav >= 0) j.set("touchFingerNav", p.touchFingerNav);
    if (p.penEverSeen) j.set("penEverSeen", true);
    j.set("keyNavSpeed", p.keyNavSpeed);
    j.set("twoKeyShortcuts", p.twoKeyShortcuts);
    j.set("twoKeyWindow", p.twoKeyWindow);
    // The effective value as before (the Classic golden file keeps its quickRemesh=false); an explicit off is its own key,
    // since quickRemesh=false is also what every pre-0.14 file says (read as: by layout).
    j.set("quickRemesh", p.quickRemesh < 0 ? p.shellLayout != 0 : p.quickRemesh != 0);
    if (p.quickRemesh == 0) j.set("quickRemeshOff", true);
    j.set("remeshAfterStroke", p.remeshAfterStroke);
    j.set("alongNormal", std::string(p.alongNormal == 1 ? "always" : p.alongNormal == 2 ? "never" : "invert_key"));
    j.set("connectedOnly", p.connectedOnly);
    j.set("maskPenFrontFaces", p.maskPenFrontFaces);
    j.set("viewFalloff", p.viewFalloff);
    j.set("surfaceDistance", p.surfaceDistance);
    j.set("contactFacing", p.contactFacing);
    j.set("visibleOnly", p.visibleOnly);
    j.set("blendParts", p.blendParts);
    j.set("insertMask", p.insertMask);
    j.set("insertPivotAt", p.insertPivotAt);
    j.set("insertNewPart", p.insertNewPart);
    j.set("insertPreview", p.insertPreview);
    j.set("maskShapeVisibleOnly", p.maskShapeVisibleOnly);
    j.set("facingAngle", double(p.facingAngle));
    j.set("dyntopoSmoothRemesh", double(p.dyntopoSmoothRemesh));
    j.set("airStrokes", p.airStrokes);
    j.set("slideRotateKey", std::string(p.slideRotateKey == 1 ? "ctrl" : p.slideRotateKey == 2 ? "alt" : p.slideRotateKey == 3 ? "off" : "shift"));
    j.set("cursorFollowsSurface", p.cursorFollowsSurface);
    j.set("hideRingWhileStroking", p.hideRingWhileStroking);
    j.set("showBrushNormalLine", p.showBrushNormalLine);
    j.set("timelinePosition", std::string(p.timelineTop ? "top" : "bottom"));
    j.set("showAxes", p.showAxes);
    j.set("axisGizmoSize", std::string(p.axisGizmoSize == 0 ? "small" : p.axisGizmoSize == 2 ? "large" : "medium"));
    j.set("showViewFigure", p.showViewFigure);
    if (p.viewFigureKind >= 1 && p.viewFigureKind <= 4) {
        static const char* const kNames[] = {"head", "skull", "model", "anvil", "planar"};
        j.set("viewFigure", std::string(kNames[p.viewFigureKind]));
    }
    if (p.screencastKeys) j.set("screencastKeys", true); // (off is the default: not written, so the saved prefs of everyone else stay as they were)
    if (p.cornerWidget >= 0) j.set("cornerGizmo", std::string(p.cornerWidget == 1 ? "orientation" : "axes"));
    if (p.cornerPosition == 1) j.set("cornerGizmoPosition", std::string("top-right"));
    if (p.gizmoSize != 1.0f) j.set("gizmoSize", double(p.gizmoSize)); // (the defaults are not written)
    if (p.gizmoLineWeight != 1.0f) j.set("gizmoLineWeight", double(p.gizmoLineWeight));
    if (p.gizmoOpacity != 1.0f) j.set("gizmoOpacity", double(p.gizmoOpacity));
    if (!p.gizmoFadeWhileDragging) j.set("gizmoFadeWhileDragging", false);
    if (p.gizmoFadeTo != 0.5f) j.set("gizmoFadeTo", double(p.gizmoFadeTo));
    if (p.gizmoArrowsOutside) j.set("gizmoArrowsOutside", true); // (off is the default: not written)
    j.set("alphabeticalPalettes", p.alphabeticalPalettes);
    j.set("appendAtOrigin", p.appendAtOrigin);
    j.set("appendLowPoly", p.appendLowPoly);
    if (p.exportActivePartOnly) j.set("exportActivePartOnly", true); // (off is the default: not written)
    j.set("showHiddenSelection", p.showHiddenSelection);
    if (p.polyAutoGroup) j.set("polyAutoGroup", true); // (off is the default: not written)
    if (p.polyBoxFromEmpty) j.set("polyBoxFromEmpty", true);
    if (p.newerMenuRows >= 0) j.set("newerMenuRows", p.newerMenuRows != 0); // (unset = by layout)
    lookToJson(p, j);
    j.set("language", p.language);
    j.set("lengthUnit", p.lengthUnit);
    j.set("showBrushMm", p.showBrushMm);
    j.set("fileUnit", p.fileUnit);
    j.set("tablet", toJson(p.tablet));
    j.set("spaceMouse", toJson(p.spaceMouse));
    j.set("controller", toJson(p.controller));
    j.set("antialiasing", double(p.antialiasing));
    j.set("fastNavigation", p.fastNavigation);
    j.set("viewResolution", double(p.viewResolution));
    j.set("glassRefraction", p.glassRefraction);
    j.set("splitView", std::string(p.splitView == 1 ? "beside" : p.splitView == 2 ? "below" : "off"));
    j.set("splitLensFirst", std::string(splitLensName(p.splitLens[0])));
    j.set("splitLensSecond", std::string(splitLensName(p.splitLens[1])));
    j.set("splitRatio", double(p.splitRatio));
    j.set("viewAo", double(p.viewAo));
    j.set("viewShadows", double(p.viewShadows));
    j.set("aoStrength", double(p.aoStrength));
    j.set("aoSoftness", double(p.aoSoftness));
    j.set("shadowSoftness", double(p.shadowSoftness));
    j.set("shadowStrength", double(p.shadowStrength));
    j.set("viewOcclusionLitSphere", p.viewOcclusionLitSphere);
    if (!p.lightingPresets.empty()) {
        Json list = Json::array();
        for (const LightingPreset& l : p.lightingPresets) list.push(lightingPresetToJson(l));
        j.set("lightingPresets", std::move(list));
    }
    j.set("multithreading", p.multithreading);
    j.set("predictiveStrokes", p.predictiveStrokes);
    j.set("draftStrokes", p.draftStrokes);
    j.set("keepStrokesEditable", p.keepStrokesEditable);
    j.set("liveMove", p.liveMove);
    j.set("backgroundPreview", p.backgroundPreview);
    j.set("fastUpload", p.fastUpload);
    j.set("forgeDeck", p.forgeDeck);
    j.set("preview2027", p.preview2027);
    j.set("preview2027Light", p.preview2027Light);
    j.set("preview2027Layout", double(p.preview2027Layout));
    j.set("preview2027Solid", p.preview2027Solid);
    j.set("preview2027Hidden", double(p.preview2027Hidden));
    j.set("preview2027Calm", p.preview2027Calm);
    j.set("preview2027ShelvesBefore", double(p.preview2027ShelvesBefore));
    j.set("fastBigBrushes", p.fastBigBrushes);
    j.set("perfTrial", perfFlagsToJson(p.perfTrial));
    j.set("perfRolledBack", perfFlagsToJson(p.perfRolledBack));
    j.set("perfSessionAsleep", p.perfSessionAsleep);
    j.set("dyntopoConstantDetail", p.dyntopoConstantDetail);
    j.set("flatShading", p.flatShading);
    j.set("viewportCursor", double(p.viewportCursor));
    j.set("backfaceCulling", p.backfaceCulling);
    j.set("floorGrid", p.floorGrid);
    j.set("floorGridFixed", p.floorGridFixed);
    j.set("showSymmetryLine", p.showSymmetryLine);
    j.set("uvPackColumns", double(p.uvPackColumns));
    j.set("uvPackRows", double(p.uvPackRows));
    j.set("maskDarkness", double(p.maskDarkness));
    if (p.maskColorCustom) j.set("maskColor", maskColorToJson(p.maskColor));
    j.set("confirmSubdivide", p.confirmSubdivide);
    j.set("confirmRemeshLevels", p.confirmRemeshLevels);
    j.set("background", std::string(p.gradientBackground ? "gradient" : "flat"));
    Json bg = Json::array();
    for (int i = 0; i < 3; ++i) bg.push(double(p.backgroundColor[i]));
    j.set("backgroundColor", std::move(bg));
    j.set("showHints", p.showHints);
    Json hints = Json::array();
    for (const std::string& h : p.hiddenHints) hints.push(h);
    j.set("hiddenHints", std::move(hints));
    if (p.startExperience >= 0) j.set("startExperience", p.startExperience);
    if (p.startLook >= 0) j.set("startLook", p.startLook);
    if (p.look2027Done) j.set("look2027Done", true);
    if (p.look2027NoEarlier) j.set("look2027NoEarlier", true);
    return j;
}

const char* orbitLockName(int lock) {
    static constexpr const char* names[4] = {"free", "y", "x", "z"};
    return names[std::clamp(lock, 0, 3)];
}

int parseOrbitLock(std::string_view name) {
    for (int i = 0; i < 4; ++i)
        if (name == orbitLockName(i)) return i;
    return name == "turntable" ? 1 : -1;
}

void fromJson(const Json& j, UiPrefs& p) {
    if (!j.isObject()) return;
    p.popupInfo = j["popupInfo"].asBool(p.popupInfo);
    p.helpOpacity = std::clamp(float(j["helpOpacity"].asNumber(p.helpOpacity)), 0.3f, 1.0f);
    p.tooltipDelay = std::clamp(float(j["tooltipDelay"].asNumber(p.tooltipDelay)), 0.0f, 3.0f);
    p.reduceMotion = j["reduceMotion"].asBool(p.reduceMotion);
    p.oneSubpalette = j["oneSubpalette"].asBool(p.oneSubpalette);
    p.autoCollapseLeft = j["autoCollapseLeft"].asBool(p.autoCollapseLeft);
    p.autoCollapseRight = j["autoCollapseRight"].asBool(p.autoCollapseRight);
    p.menuSize = sanitizeMenuSize(j["menuSize"].asNumber(0.0)); // (the default for a missing, garbage or out-of-range value)
    p.uiScale = std::clamp(float(j["uiScale"].asNumber(p.uiScale)), 0.0f, kMaxUiScale);
    if (p.uiScale > 0.0f) p.uiScale = std::max(p.uiScale, kMinUiScale);
    if (j["uiScaleByDisplay"].isObject()) {
        p.uiScaleByDisplay.clear();
        for (const auto& [key, value] : j["uiScaleByDisplay"].members()) {
            float scale = std::clamp(float(value.asNumber(0.0)), 0.0f, kMaxUiScale);
            if (scale > 0.0f) scale = std::max(scale, kMinUiScale);
            setDisplayScale(p.uiScaleByDisplay, key, scale);
        }
    }
    p.libraryAtStartup = j["libraryAtStartup"].asBool(p.libraryAtStartup);
    p.startupSplash = j["startupSplash"].asBool(p.startupSplash);
    p.fixImportWinding = j["fixImportWinding"].asBool(p.fixImportWinding);
    if (j["libraryFolder"].isString()) p.libraryFolder = j["libraryFolder"].asString();
    p.cameraNotch = std::clamp(int(j["cameraNotch"].asNumber(p.cameraNotch)), 0, 2);
    if (j["turntable"].asBool(false)) p.orbitLock = 1;
    if (j["orbitLock"].isString()) p.orbitLock = std::max(parseOrbitLock(j["orbitLock"].asString()), 0);
    if (j["inputStyle"].isString()) {
        p.inputStyleSaved = true;
        const std::string style = j["inputStyle"].asString();
        p.inputStyle = style == "maya" ? 3 : style == "blender" ? 2 : style == "sculptforge" ? 1 : 0;
    }
    p.emulateNumpad = j["emulateNumpad"].asBool(p.emulateNumpad);
    p.frameDoubleTapMs = std::clamp(int(j["frameDoubleTapMs"].asNumber(p.frameDoubleTapMs)), 0, 1000);
    p.rightClickQuickMenu = j["rightClickQuickMenu"].asBool(p.rightClickQuickMenu);
    fromJson(j["modifierBrushes"], p.modifierBrushes);
    for (auto [key, v] : {std::pair{"brushSort", &p.brushSort}, std::pair{"alphaSort", &p.alphaSort},
                          std::pair{"materialSort", &p.materialSort}, std::pair{"librarySort", &p.librarySort}})
        if (j[key].isString()) *v = listSortId(listSortFromId(j[key].asString()));
    p.favouriteMaterials.clear();
    for (const Json& f : j["favouriteMaterials"].items())
        if (f.isString() && !f.asString().empty() && f.asString().size() <= 100 && p.favouriteMaterials.size() < 200) p.favouriteMaterials.push_back(f.asString());
    p.favouriteAlphas.clear();
    for (const Json& f : j["favouriteAlphas"].items())
        if (f.isString() && !f.asString().empty() && f.asString().size() <= 100 && p.favouriteAlphas.size() < 300)
            p.favouriteAlphas.push_back(f.asString());
    p.importedAlphas.clear();
    for (const Json& f : j["importedAlphas"].items())
        if (f.isString() && !f.asString().empty() && p.importedAlphas.size() < 200) p.importedAlphas.push_back(f.asString());
    if (j["brushSet"].isString() && j["brushSet"].asString().size() <= 64) p.brushSet = j["brushSet"].asString();
    p.spaceCamera = j["spaceCamera"].asBool(p.spaceCamera);
    fromJson(j["navDrag"], p.nav);
    p.emulate3Button = j["emulate3Button"].asBool(p.emulate3Button);
    p.mayaZoomHorizontal = j["mayaZoomHorizontal"].asBool(p.mayaZoomHorizontal);
    p.wheelZoomToPointer = j["wheelZoomToPointer"].asBool(p.inputStyle == 3); // (inputStyle is read above)
    p.orbitAtPointer = j["orbitAtPointer"].asBool(p.orbitAtPointer);
    p.benchTabs = j["benchTabs"].asBool(p.benchTabs);
    p.mouseOrbitSpeed = clampMouseOrbitSpeed(float(j["mouseOrbitSpeed"].asNumber(p.mouseOrbitSpeed)));
    p.invertZoom = j["invertZoom"].asBool(p.invertZoom);
    p.invertTwist = j["invertTwist"].asBool(p.invertTwist);
    p.touchTapUndo = j["touchTapUndo"].asBool(p.touchTapUndo);
    p.touchTapRedo = j["touchTapRedo"].asBool(p.touchTapRedo);
    p.touchTapFullscreen = j["touchTapFullscreen"].asBool(p.touchTapFullscreen);
    p.touchDragSize = j["touchDragSize"].asBool(p.touchDragSize);
    p.touchFingerNav = std::clamp(int(j["touchFingerNav"].asNumber(-1)), -1, 1);
    p.penEverSeen = j["penEverSeen"].asBool(false);
    p.touchDragIntensity = j["touchDragIntensity"].asBool(p.touchDragIntensity);
    p.twoKeyShortcuts = j["twoKeyShortcuts"].asBool(p.twoKeyShortcuts);
    p.twoKeyWindow = std::clamp(float(j["twoKeyWindow"].asNumber(p.twoKeyWindow)), kKeySequenceMin, kKeySequenceMax);
    p.keyNavSpeed = std::clamp(float(j["keyNavSpeed"].asNumber(p.keyNavSpeed)), 0.1f, 5.0f);
    p.quickRemesh = j["quickRemeshOff"].asBool(false) ? 0 : j["quickRemesh"].asBool(false) ? 1 : -1;
    p.remeshAfterStroke = j["remeshAfterStroke"].asBool(p.remeshAfterStroke);
    if (j["alongNormal"].isString()) {
        const std::string a = j["alongNormal"].asString();
        p.alongNormal = a == "always" ? 1 : a == "never" ? 2 : 0;
    }
    p.connectedOnly = j["connectedOnly"].asBool(p.connectedOnly);
    p.maskPenFrontFaces = j["maskPenFrontFaces"].asBool(p.maskPenFrontFaces);
    p.viewFalloff = j["viewFalloff"].asBool(p.viewFalloff);
    p.surfaceDistance = j["surfaceDistance"].asBool(p.surfaceDistance);
    p.contactFacing = j["contactFacing"].asBool(p.contactFacing);
    p.visibleOnly = j["visibleOnly"].asBool(p.visibleOnly);
    p.blendParts = j["blendParts"].asBool(p.blendParts);
    p.insertMask = j["insertMask"].isNumber() ? int(std::clamp(j["insertMask"].asNumber(), 0.0, 2.0))
                                              : (j["insertMasked"].asBool(false) ? 1 : 0); // (0.15.7's checkbox)
    p.insertPivotAt = j["insertPivotAt"].isNumber() ? int(std::clamp(j["insertPivotAt"].asNumber(), 0.0, 2.0))
                                                   : (j["insertPivot"].asBool(false) ? 2 : 0);
    p.insertNewPart = j["insertNewPart"].asBool(p.insertNewPart);
    p.insertPreview = j["insertPreview"].asBool(p.insertPreview);
    p.maskShapeVisibleOnly = j["maskShapeVisibleOnly"].asBool(p.visibleOnly); // (before it: the shapes followed the brush's Visible surface only)
    p.facingAngle = std::clamp(float(j["facingAngle"].asNumber(p.facingAngle)), 30.0f, 180.0f);
    p.dyntopoSmoothRemesh = std::clamp(float(j["dyntopoSmoothRemesh"].asNumber(p.dyntopoSmoothRemesh)), 0.0f, 1.0f);
    p.airStrokes = j["airStrokes"].asBool(p.airStrokes);
    if (j["slideRotateKey"].isString()) {
        const std::string k = j["slideRotateKey"].asString();
        p.slideRotateKey = k == "ctrl" ? 1 : k == "alt" ? 2 : k == "off" ? 3 : 0;
    }
    p.cursorFollowsSurface = j["cursorFollowsSurface"].asBool(p.cursorFollowsSurface);
    p.hideRingWhileStroking = j["hideRingWhileStroking"].asBool(p.hideRingWhileStroking);
    p.showBrushNormalLine = j["showBrushNormalLine"].asBool(p.showBrushNormalLine);
    if (j["timelinePosition"].isString()) p.timelineTop = j["timelinePosition"].asString() != "bottom";
    p.showAxes = j["showAxes"].asBool(p.showAxes);
    if (j["axisGizmoSize"].isString()) {
        const std::string size = j["axisGizmoSize"].asString();
        p.axisGizmoSize = size == "small" ? 0 : size == "large" ? 2 : 1;
    }
    p.showViewFigure = j["showViewFigure"].asBool(p.showViewFigure);
    if (j["viewFigure"].isString()) {
        static const char* const kNames[] = {"head", "skull", "model", "anvil", "planar"};
        p.viewFigureKind = 0;
        for (int i = 0; i < 5; ++i)
            if (j["viewFigure"].asString() == kNames[i]) p.viewFigureKind = i;
    }
    p.screencastKeys = j["screencastKeys"].asBool(p.screencastKeys);
    if (j["cornerGizmo"].isString()) p.cornerWidget = j["cornerGizmo"].asString() == "orientation" ? 1 : 0;
    if (j["cornerGizmoPosition"].isString()) p.cornerPosition = j["cornerGizmoPosition"].asString() == "top-right" ? 1 : 0;
    p.gizmoSize = std::clamp(float(j["gizmoSize"].asNumber(p.gizmoSize)), 0.7f, 1.6f);
    p.gizmoLineWeight = std::clamp(float(j["gizmoLineWeight"].asNumber(p.gizmoLineWeight)), 0.5f, 2.0f);
    p.gizmoOpacity = std::clamp(float(j["gizmoOpacity"].asNumber(p.gizmoOpacity)), 0.3f, 1.0f);
    p.gizmoFadeWhileDragging = j["gizmoFadeWhileDragging"].asBool(p.gizmoFadeWhileDragging);
    p.gizmoFadeTo = std::clamp(float(j["gizmoFadeTo"].asNumber(p.gizmoFadeTo)), 0.2f, 0.8f);
    p.gizmoArrowsOutside = j["gizmoArrowsOutside"].asBool(p.gizmoArrowsOutside);
    p.alphabeticalPalettes = j["alphabeticalPalettes"].asBool(p.alphabeticalPalettes);
    p.appendAtOrigin = j["appendAtOrigin"].asBool(p.appendAtOrigin);
    p.appendLowPoly = j["appendLowPoly"].asBool(p.appendLowPoly);
    p.exportActivePartOnly = j["exportActivePartOnly"].asBool(p.exportActivePartOnly);
    p.showHiddenSelection = j["showHiddenSelection"].asBool(p.showHiddenSelection);
    p.polyAutoGroup = j["polyAutoGroup"].asBool(p.polyAutoGroup);
    p.polyBoxFromEmpty = j["polyBoxFromEmpty"].asBool(p.polyBoxFromEmpty);
    if (j["newerMenuRows"].isBool()) p.newerMenuRows = j["newerMenuRows"].asBool() ? 1 : 0;
    // A ui.json from before 0.10.7 names neither: it was stored with the Classic look and the Classic layout,
    // and keeps them (the new-look card offers the new default once, PanelSupport.cpp).
    p.lookSaved = lookFromJson(j, p);
    if (!p.lookSaved) {
        p.look.look = int(looks::LookId::Classic);
        p.shellLayout = 0;
    }
    if (j["language"].isString()) p.language = languageCode(languageFromCode(j["language"].asString()));
    if (const LengthUnit* u = findLengthUnit(j["lengthUnit"].asString())) p.lengthUnit = u->id;
    p.showBrushMm = j["showBrushMm"].asBool(p.showBrushMm);
    if (const LengthUnit* u = findLengthUnit(j["fileUnit"].asString())) p.fileUnit = u->id;
    fromJson(j["tablet"], p.tablet);
    fromJson(j["spaceMouse"], p.spaceMouse);
    fromJson(j["controller"], p.controller);
    const int aa = int(j["antialiasing"].asNumber(p.antialiasing));
    p.antialiasing = aa >= 8 ? 8 : aa >= 4 ? 4 : aa >= 2 ? 2 : 1;
    p.fastNavigation = j["fastNavigation"].asBool(p.fastNavigation);
    p.glassRefraction = j["glassRefraction"].asBool(p.glassRefraction);
    {
        const int r = int(j["viewResolution"].asNumber(p.viewResolution));
        p.viewResolution = r <= 50 ? 50 : r <= 75 ? 75 : 100;
    }
    if (j["splitView"].isString()) {
        const std::string s = j["splitView"].asString();
        p.splitView = s == "beside" ? 1 : s == "below" ? 2 : 0;
    }
    if (j["splitLensFirst"].isString()) p.splitLens[0] = splitLensFromName(j["splitLensFirst"].asString(), p.splitLens[0]);
    if (j["splitLensSecond"].isString()) p.splitLens[1] = splitLensFromName(j["splitLensSecond"].asString(), p.splitLens[1]);
    p.splitRatio = std::clamp(float(j["splitRatio"].asNumber(p.splitRatio)), 0.2f, 0.8f);
    p.viewAo = std::clamp(int(j["viewAo"].asNumber(p.viewAo)), -1, 1);
    p.viewShadows = std::clamp(int(j["viewShadows"].asNumber(p.viewShadows)), -1, 1);
    p.aoStrength = std::clamp(float(j["aoStrength"].asNumber(p.aoStrength)), 0.0f, 1.0f);
    p.aoSoftness = std::clamp(float(j["aoSoftness"].asNumber(p.aoSoftness)), 0.0f, 1.0f);
    p.shadowSoftness = std::clamp(float(j["shadowSoftness"].asNumber(p.shadowSoftness)), 0.0f, 1.0f);
    p.shadowStrength = std::clamp(float(j["shadowStrength"].asNumber(p.shadowStrength)), 0.0f, 2.0f);
    p.viewOcclusionLitSphere = j["viewOcclusionLitSphere"].asBool(p.viewOcclusionLitSphere);
    if (j["lightingPresets"].isArray()) {
        p.lightingPresets.clear();
        for (size_t i = 0; i < j["lightingPresets"].size() && i < 64; ++i) {
            LightingPreset l;
            std::string err;
            if (lightingPresetFromJson(j["lightingPresets"][i], LightingPreset{}, l, err) && !l.name.empty() && !findBuiltinLightingPreset(l.name)) {
                l.builtin = false;
                p.lightingPresets.push_back(std::move(l));
            }
        }
    }
    p.multithreading = j["multithreading"].asBool(p.multithreading);
    p.predictiveStrokes = j["predictiveStrokes"].asBool(p.predictiveStrokes);
    p.draftStrokes = j["draftStrokes"].asBool(p.draftStrokes);
    p.keepStrokesEditable = j["keepStrokesEditable"].asBool(p.keepStrokesEditable);
    p.liveMove = j["liveMove"].asBool(p.liveMove);
    p.backgroundPreview = j["backgroundPreview"].asBool(p.backgroundPreview);
    p.fastUpload = j["fastUpload"].asBool(p.fastUpload);
    p.forgeDeck = j["forgeDeck"].asBool(p.forgeDeck);
    p.preview2027 = j["preview2027"].asBool(p.preview2027);
    p.preview2027Light = j["preview2027Light"].asBool(p.preview2027Light);
    p.preview2027Layout = std::clamp(int(j["preview2027Layout"].asNumber(double(p.preview2027Layout))), -1, 1);
    p.preview2027Solid = j["preview2027Solid"].asBool(p.preview2027Solid);
    p.preview2027Hidden = std::clamp(int(j["preview2027Hidden"].asNumber(double(p.preview2027Hidden))), 0, 15);
    p.preview2027Calm = j["preview2027Calm"].asBool(p.preview2027Calm);
    p.preview2027ShelvesBefore = std::clamp(int(j["preview2027ShelvesBefore"].asNumber(double(p.preview2027ShelvesBefore))), -1, 15);
    p.fastBigBrushes = j["fastBigBrushes"].asBool(p.fastBigBrushes);
    p.perfTrial = perfFlagsFromJson(j["perfTrial"]);
    p.perfRolledBack = perfFlagsFromJson(j["perfRolledBack"]);
    p.perfSessionAsleep = j["perfSessionAsleep"].asBool(false);
    p.dyntopoConstantDetail = j["dyntopoConstantDetail"].asBool(p.dyntopoConstantDetail);
    p.flatShading = j["flatShading"].asBool(p.flatShading);
    p.viewportCursor = std::clamp(int(j["viewportCursor"].asNumber(p.viewportCursor)), 0, 1);
    p.backfaceCulling = j["backfaceCulling"].asBool(p.backfaceCulling);
    p.floorGrid = j["floorGrid"].asBool(p.floorGrid);
    p.floorGridFixed = j["floorGridFixed"].asBool(p.floorGridFixed);
    p.showSymmetryLine = j["showSymmetryLine"].asBool(p.showSymmetryLine);
    p.uvPackColumns = std::clamp(int(j["uvPackColumns"].asNumber(p.uvPackColumns)), 1, 10);
    p.uvPackRows = std::clamp(int(j["uvPackRows"].asNumber(p.uvPackRows)), 1, 10);
    p.maskDarkness = std::clamp(float(j["maskDarkness"].asNumber(p.maskDarkness)), 0.0f, 1.0f);
    p.maskColorCustom = maskColorFromJson(j["maskColor"], p.maskColor);
    p.confirmSubdivide = j["confirmSubdivide"].asBool(p.confirmSubdivide);
    p.confirmRemeshLevels = j["confirmRemeshLevels"].asBool(p.confirmRemeshLevels);
    if (j["background"].isString()) p.gradientBackground = j["background"].asString() != "flat";
    p.showHints = j["showHints"].asBool(p.showHints);
    if (j["startExperience"].isNumber()) p.startExperience = std::clamp(int(j["startExperience"].asNumber(-1)), -1, 1);
    if (j["startLook"].isNumber()) p.startLook = std::clamp(int(j["startLook"].asNumber(-1)), -1, 1);
    p.look2027Done = j["look2027Done"].asBool(p.look2027Done);
    p.look2027NoEarlier = j["look2027NoEarlier"].asBool(p.look2027NoEarlier);
    if (const Json& hints = j["hiddenHints"]; hints.size() > 0) {
        p.hiddenHints.clear();
        for (size_t i = 0; i < hints.size() && i < 64; ++i)
            if (hints[i].isString() && hints[i].asString().size() < 64) p.hiddenHints.insert(hints[i].asString());
    }
    if (const Json& bg = j["backgroundColor"]; bg.size() == 3)
        for (int i = 0; i < 3; ++i) p.backgroundColor[i] = std::clamp(float(bg[size_t(i)].asNumber(p.backgroundColor[i])), 0.0f, 1.0f);
}

namespace {

enum UiFileKind { kSaveUi, kLoadUi, kRunScript, kLibraryFolder, kBlenderKeymap, kRadialImport, kRadialExport, kMayaFolder, kMaxFolder, kArtCraftFolder, kArtCraftSendFolder, kHdriFile, kSkeletonPoseSave, kSkeletonPoseLoad, kBenchExport, kBenchImport, kLightingExport, kLightingImport, kUiFileKinds };

struct UiFileRequest {
    App* app = nullptr;
    int kind = 0;
};
UiFileRequest g_requests[kUiFileKinds];

void SDLCALL onUiFileChosen(void* userdata, const char* const* files, int) {
    wakeMainLoop(); // a file dialog answered (maybe on another thread): redraw now
    if (!files || !files[0]) return;
    auto* req = static_cast<UiFileRequest*>(userdata);
    req->app->queueUiFile(req->kind, files[0]);
}

const SDL_DialogFileFilter kUiFilters[] = {{"SculptForge UI layout", "json"}};
const SDL_DialogFileFilter kBlenderKeymapFilters[] = {{"Blender keymap", "py"}, {"All files", "*"}};
const SDL_DialogFileFilter kHdriFilters[] = {{"HDR environment", "hdr;exr"}};
const SDL_DialogFileFilter kRadialFilters[] = {{"SculptForge radial menu", "json"}};
const SDL_DialogFileFilter kPoseFilters[] = {{"SculptForge pose", "json"}};
const SDL_DialogFileFilter kLightingFilters[] = {{"SculptForge lighting presets", "json"}};
const SDL_DialogFileFilter kBenchFilters[] = {{"SculptForge Bench", "sfbench"}};
const SDL_DialogFileFilter kScriptFilters[] = {{"SculptForge script", "sfscript;txt"}, {"Python script", "py"}, {"All files", "*"}};

std::filesystem::path fsPath(const std::string& utf8) { return std::filesystem::path(std::u8string(utf8.begin(), utf8.end())); }

bool fileExists(const std::string& path) {
    std::error_code ec;
    return !path.empty() && std::filesystem::is_regular_file(fsPath(path), ec);
}

std::string lower(std::string s) {
    for (auto& c : s) c = char(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

ImVec4 col(ImU32 c) { return ImGui::ColorConvertU32ToFloat4(c); }

// The mouse and pen gestures (not actions, so not in the registry).
struct Gesture {
    const char* what;
    const char* how;
};
constexpr Gesture kGestures[] = {
    {"Sculpt", "Left drag on the model"},
    {"Invert (subtract)", "Hold Alt while sculpting"},
    {"Smooth", "Hold Shift while sculpting"},
    {"Rotate", "Left drag on the background, or right drag"},
    {"Pan", "Alt + left drag on the background, or middle drag"},
    {"Zoom", "Mouse wheel, Ctrl + middle drag, or Ctrl + left drag on the background (nothing masked)"},
    {"Paint mask", "Hold Ctrl while stroking (Ctrl+Alt erases)"},
    {"Invert mask", "Ctrl + click the background"},
    {"Clear mask", "Ctrl + drag on the background (Mask Pen)"},
    {"Mask a lasso, rectangle or circle", "Ctrl + drag with Lasso Mask / Rectangle Mask / Circle Mask (Tool > Masking; Ctrl+Alt unmasks)"},
    {"Isolate face group", "Ctrl+Shift + click it (again: invert)"},
    {"Hide face group", "Ctrl+Shift+Alt + click it"},
    {"Show all", "Ctrl+Shift + click the background"},
    {"Hide outside a rectangle, lasso or circle", "Ctrl+Shift + drag (add Alt: inside; shape in Tool > Visibility)"},
    {"Select a Part", "Alt + click it"},
    {"Help on any control", "Hold Ctrl and point at it (Ctrl+Alt: scripting parameters)"},
    {"Assign a shortcut", "Ctrl+Alt + click any button, then press the key"},
    {"Tablet pressure", "Used automatically when a pen is detected (Preferences > Tablet: curve, test area)"},
    {"Pen eraser end", "Inverts the brush (Ctrl + eraser erases mask); Preferences > Tablet"},
    {"Pen side buttons", "Lower: right-click (drag to rotate), upper: Alt (invert); Preferences > Tablet"},
    {"Open files", "Drop a model (.obj, .glb ...), brush (.sfbrush) or image onto the window"},
};

// The same in the Blender style (Preferences > Input).
constexpr Gesture kBlenderGestures[] = {
    {"Sculpt", "Left drag on the model"},
    {"Invert (subtract)", "Hold Ctrl while sculpting"},
    {"Smooth", "Hold Shift while sculpting"},
    {"Rotate", "Middle drag, Alt + left drag (pen, trackpad), or left drag beside the model"},
    {"Pan", "Shift + middle drag, or Alt+Shift + left drag"},
    {"Zoom", "Mouse wheel, Ctrl + middle drag, or Alt+Ctrl + left drag"},
    {"Views", "Numpad 1 front, 3 right, 7 top (Ctrl: the opposite side), 5 orthographic, . frame the Part, Home "
              "frame everything; Emulate Numpad (Preferences > Input) for the number row"},
    {"Paint mask", "M for the Mask brush, then drag (Ctrl+drag unmasks); M again goes back"},
    {"Invert / clear mask", "Ctrl+I / Alt+M"},
    {"Select a Part", "Alt+Q over it (Alt+click masks in this style), or triple-click it"},
    {"Hide face group", "H over it (Shift+H: show only it, again: everything; Alt+H shows all)"},
    {"Hide outside a shape", "Ctrl+Shift + drag a rectangle, lasso or circle (add Alt: inside; shape in Tool > Visibility); "
                             "click: isolate the face group, the background shows all"},
    {"Cut", "Pick a Cut shape (Ctrl+Shift + click the brush tile, or Ctrl+Shift+B), then Ctrl+Shift + drag"},
    {"Brush radius / strength", "F / Shift+F, then drag or type a number"},
    {"Help on any control", "Hold Ctrl and point at it (Ctrl+Alt: scripting parameters)"},
    {"Assign a shortcut", "Ctrl+Alt + click any button, then press the key"},
    {"Tablet pressure", "Used automatically when a pen is detected (Preferences > Tablet: curve, test area)"},
    {"Pen side buttons", "Lower: right-click (drag to rotate), upper: invert; Preferences > Tablet"},
    {"Open files", "Drop a model (.obj, .glb ...), brush (.sfbrush) or image onto the window"},
};

} // namespace

// ---------------------------------------------------------------------------
// Startup
// ---------------------------------------------------------------------------

void App::initUiConfig(bool deterministic) {
    uiConfigDeterministic_ = deterministic;
    configDir_ = userDataDir();
    layout_ = standardLayout(uiPrefs_.shellLayout);
    if (deterministic) { // tests, renders and recordings always use the standard layout, without the Bench tabs
        uiPrefs_.benchTabs = false;
        return;
    }
    loadHdriPrefs();
    std::string err;
    if (fileExists(uiConfigPath())) {
        if (!readUiConfig(uiConfigPath(), err, true)) SDL_Log("%s", err.c_str());
        if (options_.resetLayout) { // --reset-layout: the saved layout is dropped (the next save writes without it); keys and preferences stay
            const bool customize = layout_.customize;
            layout_ = standardLayout(uiPrefs_.shellLayout);
            layout_.customize = customize; // (the autosave writes this; Save Layout's snapshot stays for Revert)
        }
    } else if (const std::string& studio = studioMode().profile.preferences; !studio.empty() && fileExists(studio)) {
        // A studio build's first start: the studio's layout, keys and scale (core/StudioProfile.h); saved as the
        // artist's own from the first change on.
        if (!readUiConfig(studio, err)) SDL_Log("Studio preferences: %s", err.c_str());
    } else { // a new install: the Bench tabs, and Sculpt with its short Tool list (the whole palette is under Mesh and F3)
        benchBeginner_ = true;
        layout_.toolSections = beginnerSculptSections();
        applyTouchLayoutDefaults();
    }
    switch2027Pending_ = true;
}

// Menu size: Compact / Normal / Large presets, a 70-130 % slider (a phone's tops out at 110 %) and Reset. The presets and Reset apply at once;
// the slider when it is let go (rebuilding the fonts under a dragged slider would move it from under the finger), a sample line shows the size
// while it is dragged. Used by Preferences > Interface.
void App::drawMenuSizeControls() {
    const int cur = menuSizePct(), top = menuSizeMax();
    if (revealSection_ == "menu_size") { // the Menu size action asked for it: scrolled into view
        ImGui::SetScrollHereY(0.3f);
        revealSection_.clear();
    }
    const int presets[3] = {kMenuSizeCompact, kMenuSizeNormal, std::min(kMenuSizeLarge, top)};
    const char* const names[3] = {"Compact##menu_size.compact", "Normal##menu_size.normal", "Large##menu_size.large"};
    const float spacing = ImGui::GetStyle().ItemSpacing.x;
    const float bw = (ImGui::GetContentRegionAvail().x - 2.0f * spacing) / 3.0f;
    for (int i = 0; i < 3; ++i) {
        if (i) ImGui::SameLine();
        const bool on = cur == presets[i];
        if (on) ImGui::PushStyleColor(ImGuiCol_Button, ImGui::ColorConvertU32ToFloat4(theme::u32(theme::accent, 0.85f)));
        if (ImGui::Button(tr(names[i]), ImVec2(bw, 0.0f))) setMenuSize(presets[i]);
        if (on) ImGui::PopStyleColor();
    }
    static int pending = -1;
    int pct = pending >= 0 ? pending : cur;
    ImGui::SetNextItemWidth(-FLT_MIN);
    ImGui::SliderInt("##menu_size", &pct, kMenuSizeMin, top, "%d%%", ImGuiSliderFlags_AlwaysClamp);
    if (ImGui::IsItemActive()) pending = pct;
    else if (ImGui::IsItemDeactivatedAfterEdit() && pending >= 0) {
        setMenuSize(std::clamp(int(std::lround(pending / 5.0)) * 5, kMenuSizeMin, top));
        pending = -1;
    } else
        pending = -1;
    ui::HelpText("Menu size", nullptr,
                 "Makes the shelves, tiles, text and spacing of the menus smaller or larger together: Compact 85%, Normal 100%, Large 120% "
                 "(a phone tops out at 110%). Applied when you let the slider go. It adds to the UI scale below.",
                 "Preferences > Interface");
    const float sample = std::clamp(float(pct) / float(std::max(cur, 1)), 0.5f, 2.0f);
    ImGui::SetWindowFontScale(sample);
    ImGui::TextDisabled("%s", (std::string(ICON_LC_SEARCH "  ") + tr("Aa Bb 123")).c_str());
    ImGui::SetWindowFontScale(1.0f);
    ImGui::BeginDisabled(uiPrefs_.menuSize == 0);
    if (ImGui::Button(tr("Reset##menu_size.reset"))) setMenuSize(0);
    ImGui::EndDisabled();
}

// A new install on a finger screen (iPad, Android tablet or phone): the right tray starts folded away so the model gets the room (a
// 30 px handle on its edge opens it; asking for one of its palettes does too; the layout then remembers the choice on this device).
void App::applyTouchLayoutDefaults() {
    if (!touchLayout()) return;
    layout_.rightTrayOpen = false;
    touchShelfDefaultsPending_ = true; // (a phone also folds its shelves: Shell.cpp drawShell, once the window's size is known)
}

void App::addHelpFonts(float scale) {
    ImGuiIO& io = ImGui::GetIO();
    ImFontConfig cfg;
    cfg.FontDataOwnedByAtlas = false;
    cfg.OversampleH = 2;
    fontHelpTitle_ = io.Fonts->AddFontFromMemoryTTF(const_cast<unsigned char*>(assets::fontSemiBold),
                                                    int(assets::fontSemiBold_size), 15.0f * scale, &cfg);
        ImFontConfig icons;
    icons.MergeMode = true;
    icons.PixelSnapH = true;
    icons.FontDataOwnedByAtlas = false;
    icons.GlyphMinAdvanceX = 15.0f * scale;
    icons.GlyphOffset = ImVec2(0, 2.0f * scale);
    io.Fonts->AddFontFromMemoryTTF(const_cast<unsigned char*>(assets::fontLucide), int(assets::fontLucide_size), 15.0f * scale,
                                   &icons, kUsedIconRanges);
    mergeCjkFont(15.0f * scale, true);
    // ProggyClean (ships inside Dear ImGui) is a pixel font: keep it at whole multiples of 13 px.
    ImFontConfig mono;
    mono.SizePixels = 13.0f * std::max(1.0f, std::floor(scale + 0.25f));
    fontConsole_ = io.Fonts->AddFontDefault(&mono);
}

bool App::mirrorVisibleParts() const {
    return mirrorPartsPick_ == 1 && mirrorPartsFor_ == doc_.activePartInfo().id; // (This Part until chosen otherwise)
}

void App::initActions() {
    for (int i = 0; i < kUiFileKinds; ++i) g_requests[i] = {this, i};
    auto add = [&](const char* id, const char* label, const char* palette, const char* shortcut, std::function<void()> run,
                   const char* icon = nullptr, const char* command = nullptr, std::function<bool()> checked = nullptr,
                   std::function<bool()> enabled = nullptr, const char* description = nullptr) {
        Action a;
        a.id = id;
        a.label = label;
        a.palette = palette;
        a.shortcut = shortcut ? shortcut : "";
        a.run = std::move(run);
        a.icon = icon;
        a.command = command ? command : "";
        a.checked = std::move(checked);
        a.enabled = std::move(enabled);
        if (description) a.description = description;
        else if (const Command* c = a.command.empty() ? nullptr : commands_.find(a.command)) a.description = c->description;
        actions_.add(std::move(a));
    };

    // --- The shortcuts SculptForge always had (unchanged meaning) ---
    add("edit.undo", "Undo", "Edit", "Ctrl+Z", [this] { runCommand("undo"); }, ICON_LC_UNDO_2, "undo", nullptr,
        [this] { return undoAvailable(); });
    add("edit.redo", "Redo", "Edit", "Ctrl+Shift+Z / Ctrl+Y", [this] { runCommand("redo"); }, ICON_LC_REDO_2, "redo", nullptr,
        [this] { return doc_.canRedo(); });
    // Subdivide bakes: it keeps no levels, and on a Part with levels it removes them. Named and placed apart from
    // Add Level, and it asks first on a Part with levels (Discord 11-02: "I keep pressing the wrong one").
    add("geometry.subdivide", "Subdivide (removes levels)", "Tool > Geometry", nullptr,
        [this] {
            if (doc_.mesh.multires && uiPrefs_.confirmSubdivide) openSubdivideConfirm_ = true;
            else runCommand("subdivide");
        },
        nullptr, "subdivide", nullptr, nullptr,
        "Destructive: four times the polygons as one plain mesh, with no lower levels to step back to. On a Part "
        "with subdivision levels it removes them (it asks first; Ctrl+Z brings them back). To keep levels, use "
        "Add Level instead.");
    // Tool > Geometry > Cleanup > Find Problems (PanelMeshCheck.cpp, its Check button): here so F3 finds it.
    add("geometry.mesh_check", "Find Problems", "Tool > Geometry", nullptr,
        [this] {
            runMeshCheck();
            status_ = meshReport_.summary();
        },
        nullptr, "mesh_check", nullptr, [this] { return doc_.mesh.triangleCount() > 0; },
        "Count what makes the active Part hard to sculpt, remesh, print or export: non-manifold edges, holes, "
        "duplicate, degenerate and flipped triangles. Changes nothing; Tool > Geometry > Find Problems lists each "
        "with its Fix.");
    add("geometry.close_holes", "Fill Holes", "Tool > Geometry", nullptr, [this] { runCommand("close_holes"); },
        ICON_LC_CIRCLE_DOT, "close_holes", nullptr, nullptr,
        "Cap every open boundary of the active Part (a hole, an open bottom, the rim of an extracted shell) with a "
        "new patch sized like the polygons around it, so remeshing and sculpting see a closed surface. The rest of "
        "the Part stays as it is; the patches get a face group of their own (#103).");
    // Subdivision levels (Tool > Geometry; core/Multires.h).
    add("geometry.divide", "Add Level", "Tool > Geometry", "Ctrl+D", [this] { runCommand("subdiv_divide", {{"smooth", smt_}}); },
        ICON_LC_GRID_2X2, "subdiv_divide", nullptr, nullptr,
        "Non-destructive: add a subdivision level: four times the polygons, and the lower levels are kept, so you can step down to "
        "shape big forms and back up to the detail. Quads stay quads (Catmull-Clark). Smooth off divides without smoothing.");
    add("geometry.smt", "Smooth", "Tool > Geometry", nullptr, [this] { smt_ = !smt_; }, nullptr, nullptr,
        [this] { return smt_; }, nullptr,
        "Smooth the next new level (on by default). Off: the new level keeps the hard edges and flat faces of the one below.");
    add("geometry.lower_res", "Lower Level", "Tool > Geometry", "Shift+D", [this] { runCommand("subdiv_lower"); },
        ICON_LC_CHEVRON_DOWN, "subdiv_lower", nullptr, [this] { return subdivCurrentLevel(doc_.mesh) > 0; },
        "Step one subdivision level down (fewer polygons, for big forms). The detail of the higher levels is kept.");
    add("geometry.higher_res", "Higher Level", "Tool > Geometry", "D", [this] { runCommand("subdiv_higher"); },
        ICON_LC_CHEVRON_UP, "subdiv_higher", nullptr,
        [this] { return subdivCurrentLevel(doc_.mesh) + 1 < subdivLevelCount(doc_.mesh); },
        "Step one subdivision level up (more polygons, for detail). Edits made below carry the detail along.");
    add("geometry.del_lower", "Remove Below", "Tool > Geometry", nullptr, [this] { confirmLevelDelete("subdiv_delete_lower"); }, nullptr,
        "subdiv_delete_lower", nullptr, [this] { return subdivCurrentLevel(doc_.mesh) > 0; });
    add("geometry.del_higher", "Remove Above", "Tool > Geometry", nullptr, [this] { confirmLevelDelete("subdiv_delete_higher"); }, nullptr,
        "subdiv_delete_higher", nullptr,
        [this] { return subdivCurrentLevel(doc_.mesh) + 1 < subdivLevelCount(doc_.mesh); });
    add("geometry.reconstruct", "Rebuild Lower Levels", "Tool > Geometry", nullptr, [this] { runCommand("subdiv_reconstruct"); },
        nullptr, "subdiv_reconstruct", nullptr, [this] { return subdivCurrentLevel(doc_.mesh) == 0; });
    add("geometry.freeze", "Freeze Levels", "Tool > Geometry", nullptr, [this] { runCommand("subdiv_freeze_detail"); }, nullptr,
        "subdiv_freeze_detail", nullptr, [this] { return subdivLevelCount(doc_.mesh) > 0 && !doc_.mesh.frozen; },
        "Keep the sculpted detail aside and turn the level shown into a plain mesh (step to Level 1 for the base cage), so "
        "you can remesh it or edit its polygons. Unfreeze Levels then adds levels again and puts the detail back on them.");
    add("geometry.unfreeze", "Unfreeze Levels", "Tool > Geometry", nullptr, [this] { runCommand("subdiv_unfreeze"); }, nullptr,
        "subdiv_unfreeze", nullptr, [this] { return bool(doc_.mesh.frozen); },
        "Add levels to the edited base until it is as fine as before Freeze Levels, and put the frozen detail back on "
        "them (the lower levels follow). New forms far from the old surface stay smooth.");
    // Micro-displacement levels (Tool > Geometry > Micro; core/Micro.h).
    add("geometry.micro_divide", "Add Micro", "Tool > Geometry", nullptr,
        [this] { runCommand("micro_divide", {{"level", double(microSlider_)}}); }, ICON_LC_GRID_3X3, "micro_divide", nullptr,
        [this] { return !hasMicro(doc_.mesh) && subdivCurrentLevel(doc_.mesh) + 1 >= subdivLevelCount(doc_.mesh); },
        "Store the surface above the highest level as micro displacements: hundreds of millions of sculptable "
        "triangles in a fraction of the memory (300M take about 0.4 GB). The Micro slider sets how fine.");
    add("geometry.micro_delete", "Delete Micro", "Tool > Geometry", nullptr, [this] { runCommand("micro_delete"); }, nullptr,
        "micro_delete", nullptr, [this] { return hasMicro(doc_.mesh); });
    add("geometry.micro_bake", "Bake Micro", "Tool > Geometry", nullptr, [this] { runCommand("micro_bake"); }, nullptr, "micro_bake",
        nullptr, [this] { return hasMicro(doc_.mesh); },
        "Turn the micro level into a regular mesh in a new Part (for export or tools that need real geometry).");
    add("geometry.micro_export", "Export Displacement", "Tool > Geometry", nullptr,
        [this] {
            const std::string path = pathToUtf8(pathFromUtf8(defaultBakeFolder(doc_)) / pathFromUtf8(doc_.assetName() + "_micro_displacement.exr"));
            runCommand("micro_export_displacement", {{"path", path}});
        },
        nullptr, "micro_export_displacement", nullptr, [this] { return hasMicro(doc_.mesh) && doc_.mesh.hasUvs(); },
        "Write the micro level as a 32-bit EXR displacement map over the base UVs (next to the project).");
    add("geometry.micro_noise", "Micro Surface Noise", "Tool > Geometry", nullptr, [this] { runCommand("micro_noise"); }, nullptr,
        "micro_noise", nullptr, [this] { return hasMicro(doc_.mesh); });
    add("part.duplicate", "Duplicate Part", "Tool > Parts", "Ctrl+Shift+D", [this] { duplicateParts(); },
        ICON_LC_COPY, "part_duplicate", nullptr, nullptr,
        "Copy the active Part, with its layers and attributes, and make the copy active (also in the Parts list's "
        "right-click menu).");
    add("part.make_boolean_mesh", "Make Boolean Mesh", "Tool > Parts", nullptr,
        [this] { runCommand("make_boolean_mesh", booleanArgs()); }, nullptr, "make_boolean_mesh", nullptr,
        [this] { return booleanPartIndices(doc_).size() >= 2; },
        "Combine the shown Parts with a Boolean (Add, Subtract or Intersect, set in the Parts list) into a new Part, in "
        "list order. They stay as they are, hidden. One undo step.");
    add("part.split_hidden", "Split Hidden", "Tool > Parts", nullptr, [this] { runCommand("part_split_hidden"); }, nullptr,
        "part_split_hidden", nullptr, [this] { return doc_.mesh.hasHidden(); },
        "Move the hidden triangles of the active Part into a new Part just below it, shown. One undo step.");
    add("part.split_masked", "Split Masked", "Tool > Parts", nullptr, [this] { runCommand("part_split_masked"); }, nullptr,
        "part_split_masked", nullptr, [this] { return doc_.mesh.hasMask(); },
        "Move the masked triangles (the average mask of their corners above 50%) into a new, unmasked Part just "
        "below. One undo step.");
    add("part.split_unmasked", "Split Unmasked", "Tool > Parts", nullptr, [this] { runCommand("part_split_unmasked"); },
        nullptr, "part_split_unmasked", nullptr, [this] { return doc_.mesh.hasMask(); },
        "Move the triangles that are not masked into a new Part just below; the masked ones stay. One undo step.");
    add("geometry.delete_masked", "Delete Masked", "Tool > Visibility", nullptr, [this] { runCommand("delete_masked"); },
        nullptr, "delete_masked", nullptr, [this] { return doc_.mesh.hasMask(); },
        "Delete the masked triangles (the average mask of their corners above 50%) of the active Part. Ctrl+Z "
        "brings them back.");
    add("part.sculpt_under_cursor", "Sculpt the Part under the cursor", "Tool > Parts", "Alt+Q",
        [this] { sculptPartUnderCursor(); }, ICON_LC_MOUSE_POINTER_CLICK, nullptr, nullptr, nullptr,
        "Make the Part under the pointer the one you sculpt, without moving the view (each Part keeps its mask). "
        "The same key as Blender's; Preferences > Hotkeys changes it.");
    add("part.duplicate_linked", "Linked Duplicate", "Tool > Parts", nullptr, [this] { runCommand("part_duplicate_linked"); },
        ICON_LC_LINK, "part_duplicate_linked", nullptr, [this] { return doc_.mesh.triangleCount() > 0; },
        "A copy that shares the active Part's mesh, beside it: sculpt, paint or mask any of them and all change. Move "
        "each with the Gizmo; Make Unique gives one its own mesh again. Hundreds of copies cost about one mesh.");
    add("part.make_unique", "Make Unique", "Tool > Parts", nullptr, [this] { runCommand("part_make_unique"); },
        ICON_LC_UNLINK, "part_make_unique", nullptr, [this] { return doc_.linkCount(doc_.activePart) > 1; },
        "Give the active linked Part its own copy of the mesh: it stays where it is and no longer changes with the "
        "others.");
    // Tool > Part > Extract, Tool > Geometry > Symmetry (Make Symmetric, Mirror), Tool > Reshape (PanelExtract.cpp).
    add("part.extract", "Make Shell", "Tool > Parts", nullptr, [this] { runExtract(); }, nullptr, "extract", nullptr,
        [this] { return doc_.mesh.hasMask(); },
        "Make a shell from the masked part of the Part (a helmet, a strap, clothing), shown as a preview below it. "
        "Change Thickness, Edge Smooth, Both Sides, Corners or Border and it updates; Accept keeps it as a new Part.");
    add("part.extract_accept", "Accept", "Tool > Parts", nullptr, [this] { runCommand("extract_accept"); }, nullptr,
        "extract_accept", nullptr, [this] { return doc_.extractPreviewCurrent(); },
        "Keep the Extract preview as a new Part below this one. Ctrl+Z takes it away again.");
    // Figure Pose (core/FigurePose.h, PanelParts.cpp).
    add("part.figure_pose", "Pose all Parts", "Tool > Parts", nullptr, [this] { runCommand("figure_pose_begin"); }, nullptr,
        "figure_pose_begin", nullptr, [this] { return !figurePoseActive(doc_); },
        "Merge the visible Parts into one light Pose Mesh and pose it with the Gizmo and masks; Apply Pose gives "
        "every Part the pose at full resolution.");
    add("part.figure_pose_apply", "Apply Pose", "Tool > Parts", nullptr, [this] { runCommand("figure_pose_apply"); },
        nullptr, "figure_pose_apply", nullptr, [this] { return figurePoseActive(doc_); },
        "Give every Part the Pose Mesh's moves at full resolution, as one undo step, and remove the Pose Mesh.");
    add("part.figure_pose_cancel", "Cancel Pose", "Tool > Parts", nullptr, [this] { askCancelPose(); },
        nullptr, "figure_pose_cancel", nullptr, [this] { return figurePoseActive(doc_); },
        "Remove the Pose Mesh and show the Parts again; nothing changes.");
    // Solidify (core/Solidify.h, PanelExtract.cpp): thickness for a flat, single-sided Part, in place.
    add("part.solidify", "Solidify", "Tool > Parts", nullptr,
        [this] { runCommand("solidify", {{"thickness", double(solidifyThick_)}, {"both", solidifyBoth_}}); }, nullptr, "solidify",
        nullptr, [this] { return doc_.mesh.triangleCount() > 0; },
        "Give a flat, single-sided Part thickness in place: a back pushed along the normals by Thickness, joined by a rim of "
        "quads along every open edge, one closed mesh. For a Plane, or an Extract made with Thickness 0.");
    add("part.solidify_both", "Centred", "Tool > Parts", nullptr, [this] { solidifyBoth_ = !solidifyBoth_; }, nullptr, nullptr,
        [this] { return solidifyBoth_; }, nullptr,
        "Solidify centres the thickness on the surface, half in front and half behind, instead of all behind it.");
    // Make panel (core/PanelStrips.h, PanelExtract.cpp): a face group, the mask or its border as a thick inset panel.
    add("part.panel_make", "Make panel", "Tool > Parts", nullptr, [this] { runPanelStrips(); }, nullptr, "panel_strips", nullptr,
        [this] { return doc_.mesh.triangleCount() > 0 && (panel_.source == 0 || doc_.mesh.hasMask()); },
        "Make a thick inset panel from a face group, the masked area or the strip along the mask's edge: cut along its border "
        "with a Gap, pushed out or in by Depth, the visible edge bevelled. One undo step; the face groups, paint and UVs stay.");
    add("part.panel_src_group", "Face group", "Tool > Parts", nullptr, [this] { panel_.source = 0; }, nullptr, nullptr,
        [this] { return panel_.source == 0; }, nullptr, "Make the panel from the face group picked in Tool > Face groups.");
    add("part.panel_src_mask", "Mask", "Tool > Parts", nullptr, [this] { panel_.source = 1; }, nullptr, nullptr,
        [this] { return panel_.source == 1; }, nullptr, "Make the panel from the masked area (Ctrl+drag to mask).");
    add("part.panel_src_border", "Mask border", "Tool > Parts", nullptr, [this] { panel_.source = 2; }, nullptr, nullptr,
        [this] { return panel_.source == 2; }, nullptr,
        "Make the panel from the strip of faces the mask's edge runs through: a panel strip all round the masked area.");
    add("part.panel_new_part", "As new Part", "Tool > Parts", nullptr, [this] { panel_.newPart = !panel_.newPart; }, nullptr, nullptr,
        [this] { return panel_.newPart; }, nullptr,
        "Make the panel as a closed solid of its own, a new Part, and leave the Part as it is.");
    add("part.extract_double", "Both Sides", "Tool > Parts", nullptr,
        [this] {
            extractDouble_ = !extractDouble_;
            if (doc_.extractPreviewCurrent()) runExtract();
        },
        nullptr, nullptr, [this] { return extractDouble_; }, nullptr,
        "Grow the extracted shell both inward and outward from the surface, instead of outward only.");
    add("part.extract_triangle_corners", "Corners", "Tool > Parts", nullptr,
        [this] {
            extractTriCorners_ = !extractTriCorners_;
            if (doc_.extractPreviewCurrent()) runExtract();
        },
        nullptr, nullptr, [this] { return extractTriCorners_; }, nullptr,
        "Triangle corners: where the extracted edge turns sharply, the rim is made of triangles instead of quads.");
    add("part.extract_triangle_border", "Border", "Tool > Parts", nullptr,
        [this] {
            extractTriBorder_ = !extractTriBorder_;
            if (doc_.extractPreviewCurrent()) runExtract();
        },
        nullptr, nullptr, [this] { return extractTriBorder_; }, nullptr,
        "Triangle border: the whole rim of the extracted shell is made of triangles instead of quads.");
    add("geometry.mirror_weld", "Make Symmetric", "Tool > Geometry", nullptr,
        [this] { runCommand("mirror_and_weld", {{"axis", axesText(mirrorWeldAxes_)}, {"sides", mirrorWeldSides()}}); }, nullptr,
        "mirror_and_weld", nullptr, [this] { return !axesText(mirrorWeldAxes_).empty() && doc_.mesh.triangleCount() > 0; },
        "Mirror one side of the Part onto the other across the chosen axis and weld the seam into one watertight "
        "mesh. The arrows beside it pick which side is copied: + to -, - to +, or the side you sculpted last. "
        "Face Groups and vertex paint come along.");
    add("geometry.mirror_weld_pos", "+ to -", "Tool > Geometry", nullptr, [this] { mirrorWeldSide_ = 0; }, nullptr, nullptr,
        [this] { return mirrorWeldSide_ == 0; }, nullptr,
        "Make Symmetric copies the + side onto the - side (X: the model's left onto its right).");
    add("geometry.mirror_weld_neg", "- to +", "Tool > Geometry", nullptr, [this] { mirrorWeldSide_ = 1; }, nullptr, nullptr,
        [this] { return mirrorWeldSide_ == 1; }, nullptr,
        "Make Symmetric copies the - side onto the + side (X: the model's right onto its left).");
    add("geometry.mirror_weld_last", "Last stroke", "Tool > Geometry", nullptr, [this] { mirrorWeldSide_ = 2; }, nullptr, nullptr,
        [this] { return mirrorWeldSide_ == 2; }, nullptr,
        "Make Symmetric keeps the side you sculpted last and copies it onto the other. Until you have sculpted this Part, "
        "the + side is used.");
    add("geometry.mirror_weld_both", "Both sides (average)", "Tool > Geometry", nullptr, [this] { mirrorWeldSide_ = 3; }, nullptr,
        nullptr, [this] { return mirrorWeldSide_ == 3; }, nullptr,
        "Make Symmetric blends the two sides: each point moves halfway to where the other side mirrors it, then the result is "
        "copied across. Use it when neither side is the one to keep. The two sides may have different topology.");
    add("deformation.mirror", "Mirror", "Tool > Geometry", nullptr,
        [this] {
            runCommand("mirror", {{"axis", axesText(mirrorAxes_)}, {"parts", std::string(mirrorVisibleParts() ? "visible" : "active")}});
        },
        nullptr, "mirror", nullptr, [this] { return !axesText(mirrorAxes_).empty() && doc_.mesh.vertexCount() > 0; },
        "Flip the Part across the chosen axis, through the origin (the plane symmetry and Make Symmetric use).");
    add("deformation.mirror_this", "This Part", "Tool > Geometry", nullptr,
        [this] {
            mirrorPartsPick_ = 0;
            mirrorPartsFor_ = doc_.activePartInfo().id;
        },
        nullptr, nullptr, [this] { return !mirrorVisibleParts(); }, nullptr,
        "Mirror flips only this Part, or every visible Part about the same plane so the Eyes follow the head.");
    add("deformation.mirror_visible", "Visible Parts", "Tool > Geometry", nullptr,
        [this] {
            mirrorPartsPick_ = 1;
            mirrorPartsFor_ = doc_.activePartInfo().id;
        },
        nullptr, nullptr, [this] { return mirrorVisibleParts(); }, nullptr,
        "Mirror flips only this Part, or every visible Part about the same plane so the Eyes follow the head.");
    for (int k = 0; k < 3; ++k) {
        static const char* const kWeldIds[3] = {"geometry.mirror_weld_x", "geometry.mirror_weld_y", "geometry.mirror_weld_z"};
        static const char* const kMirrorIds[3] = {"deformation.mirror_x", "deformation.mirror_y", "deformation.mirror_z"};
        static const char* const kNames[3] = {"X", "Y", "Z"};
        add(kWeldIds[k], kNames[k], "Tool > Geometry", nullptr, [this, k] { mirrorWeldAxes_[k] = !mirrorWeldAxes_[k]; },
            nullptr, nullptr, [this, k] { return mirrorWeldAxes_[k]; }, nullptr,
            "An axis Make Symmetric mirrors across (several: one after the other).");
        add(kMirrorIds[k], kNames[k], "Tool > Geometry", nullptr, [this, k] { mirrorAxes_[k] = !mirrorAxes_[k]; }, nullptr,
            nullptr, [this, k] { return mirrorAxes_[k]; }, nullptr, "An axis Mirror flips along (several: one after the other).");
    }
    // Whole-mesh deformations (core/Deform.h) at amount 50, for menus, keys and search; the panel has them as Stack
    // steps with their own amount (PanelDeform.cpp).
    {
        static const char* const kIds[4] = {"deformation.polish", "deformation.relax", "deformation.smooth", "deformation.balloon"};
        static const char* const kLabels[4] = {"Polish", "Relax", "Smooth", "Balloon"};
        static const char* const kCommands[4] = {"deform_polish", "deform_relax", "deform_smooth", "deform_balloon"};
        static const char* const kHelp[4] = {
            "Polish the whole Part (amount 50): fine noise and small bumps flatten out while flat areas and sharp "
            "edges stay. For another amount, add a Polish step to Tool > Reshape > Stack. The mask holds what it "
            "covers; one undo step.",
            "Relax the whole Part: the vertices even out their spacing along the surface without changing its shape "
            "(stretched areas after big moves). For another amount, add a Relax step to the Stack. The mask holds "
            "what it covers; one undo step.",
            "Smooth the whole Part (amount 50). For another amount, or to keep the volume, add a Smooth step to the "
            "Stack. The mask holds what it covers; one undo step.",
            "Fill the whole Part out toward a rounder volume, like a balloon (amount 50). For another amount, or a "
            "negative one that lets the air out, add a Balloon step to the Stack. The mask holds what it covers; "
            "one undo step."};
        for (int k = 0; k < 4; ++k)
            add(kIds[k], kLabels[k], "Tool > Reshape", nullptr,
                [this, k] { runCommand(kCommands[k], {{"amount", 50.0}}); }, nullptr, kCommands[k], nullptr,
                [this] { return doc_.mesh.vertexCount() > 0; },
                kHelp[k]);
    }
    // Smooth group borders (PanelDeform.cpp): its Strength and Iterations are in Tool > Reshape and Tool > Face Groups.
    add("facegroup.smooth_borders", "Smooth group borders", "Tool > Reshape", nullptr, [this] { smoothGroupBorders(); }, nullptr,
        "smooth_group_borders", nullptr, [this] { return doc_.mesh.vertexCount() > 0; }, // (no groups: the click says so in the status line)
        "Relax every face group border into a clean curve in one click (set Strength and Iterations beside it, in Tool > "
        "Reshape or Tool > Face Groups). Border points slide along the surface, so the shape and size stay; points where "
        "three groups meet stay put. The mask holds what it covers, mirror axes are respected, hidden faces stay; one "
        "undo step. It needs face groups (Tool > Face Groups > By normals or From mask makes some).");
    // Reshape > Stack (PanelDeform.cpp, docs/design/deform-panel.md).
    {
        auto sel = [this]() -> DeformStep* {
            DeformStackUi& ds = deformStack_;
            return ds.selected >= 0 && ds.selected < int(ds.steps.size()) ? &ds.steps[size_t(ds.selected)] : nullptr;
        };
        auto any = [this] { return !deformStack_.steps.empty(); };
        add("deformation.stack_apply", "Apply", "Tool > Reshape", nullptr, [this] { deformStackApply(false); }, nullptr,
            nullptr, nullptr, any,
            "Keep the stack's result on the Part (one undo step) and start a new stack. With Preview on, what you "
            "see is what stays.");
        add("deformation.stack_apply_selected", "Apply Selected", "Tool > Reshape", nullptr,
            [this] { deformStackApply(true); }, nullptr, nullptr, nullptr, [sel] { return sel() != nullptr; },
            "Keep only the selected step on the Part (one undo step) and take it off the stack; the rest stay to "
            "edit.");
        add("deformation.stack_reset", "Reset", "Tool > Reshape", nullptr, [this] { deformStackReset(); }, nullptr,
            nullptr, nullptr, any, "Take the preview back off the Part and empty the stack.");
        add("deformation.stack_repeat", "Repeat", "Tool > Reshape", nullptr,
            [this, sel] {
                if (DeformStep* st = sel()) {
                    const DeformStep copy = *st;
                    deformStack_.steps.insert(deformStack_.steps.begin() + deformStack_.selected + 1, copy);
                    deformStack_.on.insert(deformStack_.on.begin() + deformStack_.selected + 1, char(1));
                    ++deformStack_.selected;
                    deformStackRefresh();
                }
            },
            nullptr, nullptr, nullptr, [sel] { return sel() != nullptr; },
            "Add the selected step again right after it (twice the twist, a second bend...).");
        add("deformation.stack_remove", "Remove", "Tool > Reshape", nullptr,
            [this, sel] {
                if (sel()) {
                    deformStack_.steps.erase(deformStack_.steps.begin() + deformStack_.selected);
                    deformStack_.on.erase(deformStack_.on.begin() + deformStack_.selected);
                    deformStack_.selected = std::min(deformStack_.selected, int(deformStack_.steps.size()) - 1);
                    deformStackRefresh();
                }
            },
            nullptr, nullptr, nullptr, [sel] { return sel() != nullptr; }, "Take the selected step off the stack.");
        static const char* const kAxisIds[3] = {"deformation.stack_x", "deformation.stack_y", "deformation.stack_z"};
        static const char* const kAxisNames[3] = {"X", "Y", "Z"};
        for (int k = 0; k < 3; ++k)
            add(kAxisIds[k], kAxisNames[k], "Tool > Reshape", nullptr,
                [this, sel, k] {
                    DeformStep* st = sel();
                    if (!st) return;
                    const uint8_t bit = uint8_t(1 << k);
                    if ((st->options.axes & ~bit) == 0) return; // keep at least one axis
                    st->options.axes ^= bit;
                    deformStackRefresh();
                },
                nullptr, nullptr,
                [sel, k] {
                    const DeformStep* st = sel();
                    return st && (st->options.axes & (1 << k));
                },
                [sel] {
                    const DeformStep* st = sel();
                    return st && deformUsesAxes(st->op);
                },
                "An axis the selected step works along (several: one after the other, or together for Move, Scale, "
                "Round and Box).");
    }
    add("file.new_sphere", "New Sphere", "File", "Ctrl+N", [this] { confirmDiscard([this] { runCommand("new_sphere"); }); },
        ICON_LC_FILE_PLUS, "new_sphere");
    add("file.new_plane", "New Plane", "File", nullptr, [this] { confirmDiscard([this] { runCommand("new_plane"); }); }, nullptr,
        "new_plane");
    add("file.new_starter", "New from Starter Mesh...", "File", nullptr, [this] { showStarterMeshes(); }, nullptr, nullptr,
        nullptr, nullptr,
        "Start from a base mesh: human head, bust, full body, hand, foot, ear, eye, stylised and creature heads, "
        "torso, or a bevelled box, cylinder, capsule or ring (Library > Tool > Starter meshes).");
    add("file.open", "Open...", "File", "Ctrl+O", [this] { confirmDiscard([this] { openFileDialog(); }); }, ICON_LC_FOLDER_OPEN,
        nullptr, nullptr, nullptr, "Open a project (.sfproj), a model (.obj, .glb, .fbx, .stl, .ply, .usd ...) or splats.");
    add("file.save", "Save", "File", "Ctrl+S", [this] { saveProjectAs(false); }, ICON_LC_SAVE, nullptr, nullptr, nullptr,
        "Save the project (.sfproj: every Part, layer, brush and setting). Asks for a name the first time.");
    add("file.save_as", "Save As...", "File", "Ctrl+Shift+S", [this] { saveProjectAs(true); }, nullptr, nullptr, nullptr, nullptr,
        "Save the project under a new name.");
    add("file.save_version_up", "Save Version Up", "File", "Ctrl+Alt+Shift+S", [this] { saveVersionUp(); }, nullptr, nullptr, nullptr, nullptr,
        "Save the project as the next numbered file beside it: Dragon.sfproj becomes Dragon_v002.sfproj, then _v003 and so on. "
        "A new file each time, never over an earlier one. An untitled scene asks for a name first.");
    add("file.startup_choose", "Choose startup project...", "File", nullptr, [this] { chooseStartupProject(); }, nullptr, nullptr,
        nullptr, nullptr,
        "Pick a project (.sfproj) that opens each time SculptForge starts, as an untitled copy: Save asks for a name, so the "
        "startup file itself stays as it is. Preferences > Files.");
    add("file.startup_save_current", "Save current as startup project", "File", nullptr, [this] { saveAsStartupProject(); }, nullptr,
        nullptr, nullptr, nullptr,
        "Keep a copy of the scene you have now in the settings folder and open it at each start. Your open project stays as it "
        "is. Preferences > Files.");
    add("file.startup_open", "Open startup project now", "File", nullptr, [this] { confirmDiscard([this] { openStartupCopy(); }); },
        nullptr, nullptr, nullptr, [this] { return !startupProject_.empty(); },
        "Open the startup project again as an untitled copy, for one that was not opened at start. Preferences > Files.");
    add("file.startup_clear", "Clear startup project", "File", nullptr, [this] { startupProject_.clear(); clearStartupMarker(); saveProjectPrefs(); status_ = "Startup project cleared: SculptForge starts with a sphere again"; },
        nullptr, nullptr, nullptr, [this] { return !startupProject_.empty(); },
        "Go back to the normal start (a sphere). The startup project's file is not deleted. Preferences > Files.");
    add("file.recover_ai_replaced", "Recover AI-replaced scene", "File", nullptr, [this] { recoverAiReplaced(); }, nullptr,
        nullptr, nullptr,
        [this] {
            std::error_code ec;
            return !aiReplacedPath().empty() && std::filesystem::is_regular_file(fsPath(aiReplacedPath()), ec);
        },
        "Open the scene an AI tool replaced while you had allowed that for the session (the last 3 are kept in the "
        "settings folder).");
    add("file.save_visible_parts", "Save Visible Parts As...", "File", nullptr, [this] { saveVisiblePartsAs(); }, nullptr, nullptr,
        nullptr, nullptr,
        "Save a copy of the project (.sfproj) with only the visible Parts, and their materials and layers. The open project stays as it is.");
    add("file.export_glb", "Export GLB...", "File > Export", "Ctrl+E", [this] { saveFileDialog(FileAction::ExportGlb); },
        ICON_LC_PACKAGE, nullptr, nullptr, nullptr,
        "Export the model as glTF binary, with sculpt layers as blend shapes (morph targets).");
    add("file.export_stl", "Export STL...", "File > Export", nullptr, [this] {
            static const SDL_DialogFileFilter filters[] = {{"STL", "stl"}, {"All files", "*"}};
            sf::dialogs::saveFile(onBridgeFileChosen, &bridgeDialogs_[int(BridgeFile::ExportStl)], window_, filters, 2, nullptr);
        },
        nullptr, nullptr, nullptr, nullptr, "Save the visible Parts as one binary STL, for 3D printing.");
    // Forge Notes (PanelForgeNotes.cpp): a client marks up the model in a page you send; their notes come back as an overlay.
    add("file.export_forge_notes", "Export Forge Notes...", "File > Export", nullptr, [this] { openForgeNotesExport(); },
        ICON_LC_MESSAGE_SQUARE_SHARE, nullptr, nullptr, nullptr,
        "Write one page your client opens in any browser, offline, with nothing to install: they draw on the model, add "
        "arrows, circles, notes, pins and views, and send you back forge-notes.json.");
    add("file.import_forge_notes", "Import Forge Notes...", "File > Import", nullptr, [this] {
            static const SDL_DialogFileFilter filters[] = {{"Forge Notes", "json"}, {"All files", "*"}};
            sf::dialogs::openFile(
                [](void* user, const char* const* files, int) {
                    wakeMainLoop();
                    if (files && files[0]) static_cast<App*>(user)->queueFile(FileAction::ImportForgeNotes, files[0]);
                },
                this, window_, filters, 2, nullptr, false);
        },
        ICON_LC_MESSAGE_SQUARE_TEXT, nullptr, nullptr, nullptr,
        "Show a client's forge-notes.json on the model: their drawings, arrows, circles, notes and pins, their saved "
        "views and comment threads. It never changes the mesh.");
    add("forge_notes.play", "Play Forge Notes", "File > Import", nullptr, [this] { playForgeNotes(!forgeNotes_.playing); }, nullptr,
        nullptr, nullptr, [this] { return forgeNotesLoaded(); },
        "Fly from note to note like a presentation: each saved view, then the pins. Arrow keys step, Space pauses, Esc stops.");
    add("file.send_unreal", "Send to Unreal", "File > Export", "Ctrl+U", [this] { sendToUnreal(); }, ICON_LC_SEND, nullptr,
        nullptr, [this] { return !pendingUnreal_.valid(); },
        "Export a game-ready FBX and import it into the running Unreal Editor (Python remote execution).");
    // Blender bridge (PanelBlender.cpp, addons/blender).
    add("file.send_blender", "Send to Blender", "File > Blender", nullptr, [this] {
            runCommand("blender_send");
            blenderLastBeatNs_ = 0; // beat now: the add-on must see this SculptForge as running when Blender sends next
        },
        ICON_LC_SEND, "blender_send", nullptr, nullptr,
        "Send the visible Parts back to Blender (the SculptForge add-on): objects that came from Blender update "
        "in place, keeping their transform, materials and modifiers; new Parts become new objects.");
    add("file.receive_blender", "Receive from Blender", "File > Blender", nullptr, [this] { receiveFromBlender(); },
        nullptr, "blender_receive", nullptr, nullptr,
        "Load what Blender last sent with the add-on's Send to SculptForge. Each object updates its Part (undoable) "
        "or becomes a new one; this happens by itself while Receive automatically is on.");
    // Maya bridge (PanelMaya.cpp, integrations/maya, #42): off until an exchange folder is chosen.
    add("file.send_maya", "Send to Maya", "File > Maya", nullptr, [this] { sendToMaya(); }, ICON_LC_SEND, "maya_send",
        nullptr, nullptr,
        "Send the visible Parts to Maya (OBJ with quads and UVs) through the exchange folder you chose; Get from "
        "SculptForge on Maya's SculptForge shelf loads them, replacing the objects they came from by name.");
    add("file.receive_maya", "Get from Maya", "File > Maya", nullptr, [this] { receiveFromMaya(); }, nullptr,
        "maya_receive", nullptr, nullptr,
        "Load what Maya last sent with the shelf's Send to SculptForge. Each object replaces the Part with its name "
        "(undoable) or becomes a new one.");
    add("file.maya_folder", "Exchange folder...", "File > Maya", nullptr, [this] { chooseMayaFolder(); },
        ICON_LC_FOLDER_OPEN, nullptr, nullptr, nullptr,
        "Choose the folder SculptForge and Maya exchange meshes through (pick the same one in Maya's shelf script). "
        "SculptForge reads and writes only there: when you send or get, and when Maya sends while Get "
        "automatically is on.");
    // 3ds Max bridge (PanelMax.cpp, integrations/max): the same exchange folder design, off until a folder is chosen.
    add("file.send_max", "Send to 3ds Max", "File > 3ds Max", nullptr, [this] { sendToMax(); }, ICON_LC_SEND, "max_send",
        nullptr, nullptr,
        "Send the visible Parts to 3ds Max (OBJ with quads and UVs) through the exchange folder you chose; Get from "
        "SculptForge in 3ds Max's SculptForge menu loads them, replacing the objects they came from by name.");
    add("file.receive_max", "Get from 3ds Max", "File > 3ds Max", nullptr, [this] { receiveFromMax(); }, nullptr,
        "max_receive", nullptr, nullptr,
        "Load what 3ds Max last sent with the script's Send to SculptForge. Each object replaces the Part with its "
        "name (undoable) or becomes a new one.");
    add("file.max_folder", "Exchange folder...", "File > 3ds Max", nullptr, [this] { chooseMaxFolder(); },
        ICON_LC_FOLDER_OPEN, nullptr, nullptr, nullptr,
        "Choose the folder SculptForge and 3ds Max exchange meshes through (pick the same one in 3ds Max's "
        "SculptForge script). SculptForge reads and writes only there: when you send or get, and when 3ds Max sends "
        "while Get automatically is on.");
    // ArtCraft (PanelArtCraft.cpp, ai/ArtCraft.h): files only, nothing is read until the user picks a folder.
    add("file.open_artcraft", "Open from ArtCraft...", "File > ArtCraft", nullptr, [this] { openFromArtCraft(); },
        ICON_LC_FOLDER_OPEN, nullptr, nullptr, nullptr,
        "List the models ArtCraft saved (.glb, .gltf, .obj) in the folder you chose, newest first, and open one. "
        "Nothing is opened by itself; a Clean up step follows (even surface, centred, on the floor).");
    add("file.send_artcraft", "Send to ArtCraft...", "File > ArtCraft", nullptr, [this] { sendToArtCraft(); }, ICON_LC_SEND,
        nullptr, nullptr, nullptr,
        "Export the visible Parts as a GLB (UVs, textures and vertex paint kept) into the send folder you chose, then "
        "show it there: drop it into ArtCraft's 3D import.");
    add("file.artcraft_folder", "Models folder...", "File > ArtCraft", nullptr, [this] { chooseArtCraftFolder(); },
        ICON_LC_FOLDER_OPEN, nullptr, nullptr, nullptr,
        "Choose the folder ArtCraft saves its models in. SculptForge lists only that folder (and the folders directly "
        "in it), and only when you open the list; it never reads ArtCraft's settings or accounts.");
    add("file.artcraft_send_folder", "Send folder...", "File > ArtCraft", nullptr, [this] { chooseArtCraftSendFolder(); },
        ICON_LC_FOLDER_OPEN, nullptr, nullptr, nullptr,
        "Choose the folder Send to ArtCraft writes its GLB files to.");
    add("brush.paste", "Paste brush", "Brush", "Ctrl+V", [this] { pasteBrush(); }, ICON_LC_CLIPBOARD_PASTE, nullptr, nullptr,
        nullptr, "Add the brush on the clipboard: a brush code someone shared, or the text of a .sfbrush file.");
    // Per-brush settings (#78, BrushSettingsUi.cpp).
    add("brush.save_settings", "Save Brush Settings", "Brush", nullptr, [this] { saveBrushSettings(); }, ICON_LC_SAVE,
        nullptr, nullptr, nullptr,
        "Every brush keeps its own Size, Intensity, Falloff, Colour intensity, stroke and alpha while you work. "
        "This saves the current brush's, so it starts with them every time SculptForge opens.");
    add("brush.reset_settings", "Reset Brush to Default", "Brush", nullptr, [this] { resetBrushSettings(); },
        ICON_LC_ROTATE_CCW, nullptr, nullptr, nullptr,
        "Put the current brush's Size, Intensity, Falloff, Colour intensity, stroke and alpha back to the values "
        "SculptForge ships with, and forget what Save Brush Settings stored for it.");
    // Pen pressure per brush (#122, BrushSettingsUi.cpp): segments of Brush, Brush Lab and Preferences > Tablet.
    for (const bool size : {true, false})
        for (const PenPressure p : {PenPressure::Global, PenPressure::On, PenPressure::Off}) {
            const std::string id = std::string("brush.pen_") + (size ? "size_" : "strength_") + penPressureId(p);
            const std::string switchName = std::string("Pressure > ") + (size ? "Size" : "Strength");
            const std::string description =
                p == PenPressure::Global
                    ? "This brush follows " + switchName + " (Preferences > Tablet, the shelf). Grab brushes (Move, KelvinGrab, "
                      "KelvinTwist, KelvinScale, the tendrils) start with Size off instead, since a pen's press is "
                      "nearly weightless."
                    : std::string("Pen pressure ") + (p == PenPressure::On ? "always scales" : "never scales") +
                          " this brush's " + (size ? "size" : "strength") + ", whatever " + switchName +
                          " says. Kept per brush; Save Brush Settings keeps it for next time.";
            add(id.c_str(), p == PenPressure::Global ? "Use global" : p == PenPressure::On ? "On" : "Off",
                size ? "Brush > Pen pressure > Size" : "Brush > Pen pressure > Strength", nullptr,
                [this, size, p] { setPenPressure(size, p); }, nullptr, nullptr,
                [this, size, p] { return (size ? penSize_ : penStrength_) == p; }, nullptr, description.c_str());
        }
    add("brush.share_size", "Share size and intensity across brushes", "Preferences > Input", nullptr,
        [this] { setShareBrushSize(!brushSettings_.shareSizeIntensity); }, nullptr, nullptr,
        [this] { return brushSettings_.shareSizeIntensity; }, nullptr,
        "On: Size and Intensity stay as they are when you pick another brush (as before 0.10.8); Falloff, "
        "Colour intensity, the stroke and the alpha still follow each brush. Off (the default): every brush keeps its own.");
    add("brush.size_down", "Smaller brush", "Draw", "[", [this] { radiusPx_ = drawSizeStep(radiusPx_, -1, false); }, nullptr,
        nullptr, nullptr, nullptr, "Make the brush 10% smaller (hold to repeat; Shift+[ steps one pixel).");
    add("brush.size_up", "Larger brush", "Draw", "]", [this] { radiusPx_ = drawSizeStep(radiusPx_, 1, false); }, nullptr,
        nullptr, nullptr, nullptr, "Make the brush 10% larger (hold to repeat; Shift+] steps one pixel).");
    add("transform.symmetry_x", "Symmetry X", "Transform", "X", [this] { symmetry_.x = !symmetry_.x; }, ICON_LC_FLIP_HORIZONTAL_2,
        nullptr, [this] { return symmetry_.x; }, nullptr, "Mirror strokes across the X axis (left / right).");
    add("prefs.two_key_shortcuts", "Two-key shortcuts", "Preferences > Input", "",
        [this] { uiPrefs_.twoKeyShortcuts = !uiPrefs_.twoKeyShortcuts; actions_.setTwoKeyShortcuts(uiPrefs_.twoKeyShortcuts); },
        nullptr, nullptr, [this] { return uiPrefs_.twoKeyShortcuts; }, nullptr,
        "On: a key that is part of a two-key shortcut waits the Two-key window for its partner key. Off: every key with an action of its own runs the moment you press it, and two-key shortcuts work only on keys that do nothing alone.");
    add("view.wireframe", "Wireframe", "Render", "Shift+F", [this] { renderSettings_.wireframe = !renderSettings_.wireframe; },
        ICON_LC_GRID_3X3, nullptr, [this] { return renderSettings_.wireframe; }, nullptr,
        "Show the mesh's polygons (quads and triangles) over the surface.");
    add("view.frame", "Frame model", "Transform", "F", [this] { frameKeyPress(); }, ICON_LC_SCAN, nullptr, nullptr,
        nullptr, "Fit the whole model in the view. Classic sculpting keys, with several Parts: F frames the active Part, "
        "F twice quickly frames the whole scene.");
    add("view.frame_scene", "Frame scene", "Transform", "", [this] { frameShown(); }, ICON_LC_SCAN, nullptr, nullptr,
        nullptr, "Fit every visible Part in the view (bind a key to it: F frames the active Part on the Classic sculpting keys).");
    add("color.pick", "Pick colour", "Color", "C", [this] { pickColorUnderCursor(); }, ICON_LC_PIPETTE, nullptr, nullptr, nullptr,
        "Take the paint colour from the model under the cursor.");
    for (int i = 0; i < int(BrushType::Count); ++i) {
        const auto type = BrushType(i);
        std::string id = "brush.";
        for (const char* c = brushName(type); *c; ++c)
            if (*c != ' ') id += char(std::tolower(static_cast<unsigned char>(*c)));
        const std::string key = i < 9 ? std::to_string(i + 1) : i == 9 ? std::string("0") : std::string();
        add(id.c_str(), brushLabel(type), "Brush", key.c_str(),
            [this, type] {
                brush_ = type;
                doc_.activeBrush = -1;
                paintMode_ = false;
                guidesMode_ = false; // leaves the QRemesh Guides brush
                faceGroupMode_ = false; // and the Face group brush
                edgesMode_ = false;  // and Edges mode
                if (polyMode_) setPolyMode(false); // and Polygon mode (PanelPolygon.cpp)
                maskBrush_.on = false;
                leaveDrawModesStatus(); // and Draw Tube / Append > Insert
            },
            ICON_LC_BRUSH, nullptr, [this, type] { return brush_ == type && doc_.activeBrush < 0 && !paintMode_ && !guidesMode_ && !faceGroupMode_; }, nullptr,
            (std::string("Sculpt with the ") + brushLabel(type) + " brush.").c_str());
    }

    // --- Help ---
    add("help.search", "Search help", "Help", "Ctrl+Shift+/",
        [this] { // Help opens with the cursor in its Search help box (the same key and box everywhere)
            helpSearch_.reset("help");
            helpSearch_.requestFocus("help");
            if (const Action* open = actions_.find("ui.palette.help"); open && open->run) open->run();
        },
        ICON_LC_SEARCH, nullptr, nullptr, nullptr,
        "Type what you want in your own words (\"make it smoother\", \"lost my model\") and get the control, its key or "
        "the guide section. Also at the top of the right-click menu.");
    add("help.controls", "Controls", "Help", "F1", [this] { showHelp_ = !showHelp_; }, ICON_LC_KEYBOARD, nullptr,
        [this] { return showHelp_; }, nullptr, "Every shortcut and mouse gesture, generated from the commands themselves.");
    add("help.guide", "User Guide", "Help", "Shift+F1", [this] { guide_.toggle(); }, ICON_LC_BOOK_OPEN_TEXT, nullptr,
        [this] { return guide_.isOpen(); }, nullptr,
        "The SculptForge user guide: every tool explained, with search. Hold Ctrl over a control and press F1 to open "
        "the chapter about it.");
    add("help.first_sculpt", "Your first sculpt (10 min)", "Help", nullptr, [this] { guide_.open("first-sculpt.md"); },
        ICON_LC_GRADUATION_CAP, nullptr, nullptr, nullptr,
        "A step-by-step lesson for complete beginners: a cute owl head from the default sphere, painted and "
        "rendered, in about ten minutes.");
    add("help.quick_tour", "Quick tour", "Help", nullptr, [this] { showQuickTour(0); }, ICON_LC_COMPASS, nullptr, nullptr,
        nullptr, "Short slides for sculptors who know another app: where remeshing, dynamic topology, Parts, posing, "
                 "texturing and rendering are, each with a Show me button.");
    add("help.whats_new", "What's New", "Help", nullptr, [this] { showWhatsNew(); }, ICON_LC_SPARKLES, nullptr,
        nullptr, nullptr, "What changed in this version and the ones before it (opens once by itself after an update).");
#if SF_UPDATE_CHECK || !defined(__ANDROID__) // (an Android store build has no network: the store updates it, so no control asks the website)
    add("help.check_updates", "Check for updates", "Help", nullptr, [this] { startUpdateCheck(true); }, ICON_LC_REFRESH_CW,
        nullptr, nullptr, [this] { return !updateJob_; },
        "Ask the SculptForge website whether a newer version is out. SculptForge also checks by itself once a day "
        "(Preferences > Updates).");
#endif
    add("help.about", "About SculptForge", "Help", nullptr, [this] { showAbout_ = true; }, ICON_LC_INFO, nullptr, nullptr, nullptr,
        "Version, licence and the open-source components SculptForge is built with.");
    if (kSiteMembershipShown) // (a store build: the store's membership instead, below; Support.h)
        add("help.support", "Support SculptForge...", "Help", nullptr, [this] { openSupportPage("help-menu"); }, ICON_LC_HEART, nullptr,
            nullptr, nullptr,
            "SculptForge is free and stays free. A membership adds each release about two weeks early, starting with SculptForge 2027, Member Requests (one request "
            "a month, built first and credited to you), a vote on what we build next and your name in the credits: opens sculptforge.app/support.html in your browser. Nothing in the app changes either way.");
    if (storebilling::ownOffered()) // (a store build that sells the app itself, once: PanelStoreMembership.cpp)
        add("help.membership", "Purchase and restore...", "Help", nullptr, [this] { showStoreMembership_ = true; }, ICON_LC_KEY_ROUND,
            nullptr, nullptr, nullptr,
            membersignin::enabled() ? "Own the app, restore your purchase on this device or sign in with a member code."
                                    : "Own the app or restore your purchase on this device."); // (the Google Play build has no sign-in)
    else if (membershipBuild())
        add("help.membership", "Membership...", "Help", nullptr, [this] { showStoreMembership_ = true; }, ICON_LC_HEART, nullptr,
            nullptr, nullptr, "Become a member, restore a membership on this device or manage it in the store.");
    add("help.discord", "Join the Discord...", "Help", nullptr, [this] { openDiscordPage(); }, ICON_LC_MESSAGE_CIRCLE,
        nullptr, nullptr, nullptr,
        "The official SculptForge community on Discord: questions, tips and work in progress. Opens the invite in "
        "your browser. Bugs still go to Report a problem (GitHub issues).");
    add("help.welcome", "Getting started", "Help", nullptr, [this] { showWelcome_ = true; }, ICON_LC_SPARKLES, nullptr, nullptr,
        nullptr, "The lesson, the quick tour, a starter head, the language, the look and the keys, in one window.");
    add("help.website", "Website & documentation", "Help", nullptr, [] { sf::dialogs::openUrl("https://sculptforge.app/"); },
        ICON_LC_BOOK_OPEN, nullptr, nullptr, nullptr, "Open the SculptForge website and user guide in your browser.");
    add("help.report", "Report a problem", "Help", nullptr, [] { sf::dialogs::openUrl("https://github.com/islandmed/SculptForge/issues"); },
        ICON_LC_CIRCLE_ALERT, nullptr, nullptr, nullptr, "Open the issue tracker in your browser.");
    add("help.log", "Open log folder", "Help", nullptr,
        [this] {
            const std::string url = crashlog::folderUrl();
            if (url.empty()) status_ = "There is no log file (the user data folder couldn't be written).";
            else if (!sf::dialogs::openUrl(url.c_str()))
                status_ = "The log is " + crashlog::path() + " (couldn't open its folder: " + SDL_GetError() + ")";
        },
        ICON_LC_FILE_TEXT, nullptr, nullptr, nullptr,
        "Open the folder with sculptforge.log: what SculptForge did and, after a crash, what crashed. "
        "sculptforge-previous.log beside it is the last session's. Attach both to a problem report.");
    add("help.log_copy", "Copy log to clipboard", "Help", nullptr,
        [this] {
            // The end of the log as text, for a report where a file can't be attached or found (Android keeps the app's
            // folder out of the Files app: a Pixel owner, 11-12).
            std::ifstream f(fsPath(crashlog::path()), std::ios::binary | std::ios::ate);
            if (!f) {
                status_ = "There is no log file to copy.";
                return;
            }
            constexpr std::streamoff kTail = 24 * 1024;
            const std::streamoff size = f.tellg();
            f.seekg(std::max<std::streamoff>(0, size - kTail));
            std::string text((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
            if (size > kTail) text.erase(0, text.find('\n') == std::string::npos ? 0 : text.find('\n') + 1); // (a whole first line)
            size_t keep = text.size(), lines = 0; // the last 60 lines
            while (keep > 0 && lines <= 60)
                if (text[--keep] == '\n') ++lines;
            if (lines > 60) text.erase(0, keep + 1);
            SDL_SetClipboardText(text.c_str());
            status_ = "Copied the end of the log: paste it into your report.";
        },
        ICON_LC_COPY, nullptr, nullptr, nullptr,
        "Copies the last 60 lines of sculptforge.log, so you can paste them into a problem report where a file can't be "
        "attached or found.");
    add("help.perf_trace", "Record a performance trace", "Help", nullptr, [this] { togglePerfTrace(); }, ICON_LC_ACTIVITY,
        nullptr, [] { return perftrace::on(); }, nullptr,
        "While on, sculptforge-trace.log in the log folder records what makes SculptForge slow: every frame over 33 ms "
        "with where its time went, strokes, uploads to the GPU, remeshes and other background jobs, the mesh size and "
        "levels, and the GPU and driver. Turn it on, do what is slow, turn it off and attach the file to your report. "
        "A small file on this computer only; off by default and costs nothing when off.");
    add("help.feedback", "Fixes & suggestions", "Help", nullptr,
        [] { sf::dialogs::openUrl("https://github.com/islandmed/SculptForge/issues/new/choose"); }, ICON_LC_MESSAGE_SQUARE_PLUS,
        nullptr, nullptr, nullptr,
        "Submit a request for a fix or a suggestion: opens the bug report and feature request forms in your browser.");

    // --- Command palette and console ---
    add("ui.command_palette", "Command palette", "Help", "F3 / Ctrl+Shift+P", [this] { palette_.open(); }, ICON_LC_SEARCH, nullptr,
        nullptr, nullptr,
        "Search every command, brush and setting by name and run it. Commands that need parameters open in the console.");
    add("ui.console", "Console", "Script", "`", [this] { setConsoleOpen(!layout_.consoleOpen); }, ICON_LC_SQUARE_TERMINAL, nullptr,
        [this] { return layout_.consoleOpen; }, nullptr,
        "The script console: every command you run appears as a script line, and you can type commands yourself.");
    add("script.run_file", "Run script file...", "Script", nullptr,
        [this] {
            sf::dialogs::openFile(onUiFileChosen, &g_requests[kRunScript], window_, kScriptFilters, 3, nullptr, false);
        },
        ICON_LC_FILE_CODE, nullptr, nullptr, nullptr, "Run a text file of script statements, one per line (# starts a comment).");
    add("script.copy_session", "Copy session as script", "Script", nullptr,
        [this] {
            const std::string script = console_.sessionScript();
            SDL_SetClipboardText(script.c_str());
            status_ = script.empty() ? "No commands run yet" : "Session copied as a script - paste it into a file to run it again";
        },
        ICON_LC_COPY, nullptr, nullptr, nullptr,
        "Put every command run this session on the clipboard as a script, ready to replay (a macro recorder).");
    add("script.copy_console", "Copy console", "Script", nullptr, [this] { console_.copyLog(*this, false); }, ICON_LC_COPY, nullptr,
        nullptr, nullptr, "Copy the whole console log as text: commands, results, errors and warnings.");
    add("script.copy_console_selection", "Copy console selection", "Script", nullptr, [this] { console_.copyLog(*this, true); },
        ICON_LC_COPY, nullptr, nullptr, nullptr,
        "Copy the selected console lines. Click a line or drag over several to select; Shift+click extends.");
    add("script.clear_console", "Clear console", "Script", nullptr, [this] { console_.clear(); }, ICON_LC_TRASH_2, nullptr, nullptr,
        nullptr, "Empty the console log (the session script is kept).");

    // --- Config (Preferences > Saving & Layouts) ---
    // Preferences and the layout save themselves (#117, layoutSavedKey_); Save Layout marks the layout Revert returns to. config.store (Ctrl+Shift+I before
    // 0.11.1) stays as an id, so keymaps and macros that name it still load: it saves the preferences at once.
    add("config.save_layout", "Save my layout", "Preferences > Saving & Layouts", nullptr, [this] { saveLayout(); }, ICON_LC_SAVE, nullptr,
        nullptr, nullptr,
        "Keep the current layout (shelves, trays, open palettes) as your saved layout, the one Restore my saved layout returns to. "
        "The layout, preferences and shortcuts also save themselves.");
    add("config.store", "Save Preferences Now", "Preferences > Saving & Layouts", nullptr, [this] { savePrefsNow(); }, ICON_LC_SAVE,
        nullptr, nullptr, nullptr,
        "Write the preferences and shortcuts to disk now. Not needed: they save themselves a moment after every change.");
    add("config.restore_standard", "Reset layout and shortcuts", "Preferences > Saving & Layouts", nullptr, [this] { askLayoutReset(3); },
        ICON_LC_ROTATE_CCW, nullptr, nullptr, nullptr,
        "Go back to the built-in layout, shortcuts and radial menus. Your current ones are kept as a backup (Undo last reset); "
        "your saved layout stays, and Restore my saved layout still returns to it.");
    add("config.reset_layout", "Reset panels and shelves", "Preferences > Saving & Layouts", nullptr, [this] { askLayoutReset(2); },
        ICON_LC_LAYOUT_TEMPLATE, nullptr, nullptr, nullptr,
        "Back to the built-in shelves, trays and panels, with every panel in the main window. Shortcuts and preferences stay. "
        "Your current layout is kept as a backup (Undo last reset). "
        "Always works, whatever state the layout is in (a layout that can't be used: start with --reset-layout).");
    add("config.restore_custom", "Restore my saved layout", "Preferences > Saving & Layouts", nullptr, [this] { queueLayoutOp(1); },
        ICON_LC_ARCHIVE_RESTORE, nullptr, nullptr, [this] { return storedLayout_.isObject(); },
        "Go back to the layout the last Save my layout kept (the layout in use saves itself, so this is the way back to it). "
        "The layout you have now is kept as a backup (Undo last reset).");
    add("config.back_to_layout", "Back to my layout", "Preferences > Interface", nullptr, [this] { backToMyLayout(); },
        ICON_LC_ARCHIVE_RESTORE, nullptr, nullptr, [this] { return uiPrefs_.preview2027; },
        "Turn 2027 off and put your layout back exactly as it was when you turned it on: shelves, trays, My Panel, panel "
        "sizes and window places, and your saved layout (2027 never touches it).");
    add("config.undo_reset", "Undo last reset", "Preferences > Saving & Layouts", nullptr, [this] { queueLayoutOp(5); },
        ICON_LC_UNDO_2, nullptr, nullptr, [this] { return resetBackup().isObject() && resetBackup()["preview2027"].asBool(false) == uiPrefs_.preview2027; },
        "Put back the layout, shortcuts, radial menus and panel windows you had before the last reset (or restore). Kept "
        "across a restart.");
    add("config.load", "Import layout file...", "Preferences > Saving & Layouts", "Ctrl+L", [this] { loadUiDialog(); },
        ICON_LC_FOLDER_INPUT, nullptr, nullptr, nullptr,
        "Load a layout and shortcuts file someone shared (or you saved with Export layout file).");
    add("config.save", "Export layout file...", "Preferences > Saving & Layouts", nullptr, [this] { saveUiDialog(); },
        ICON_LC_FOLDER_OUTPUT, nullptr, nullptr, nullptr,
        "Save the layout, shortcuts and interface preferences to a file you can share.");
    add("config.customize", "Customize Shelves", "Preferences > Saving & Layouts", nullptr,
        [this] {
            layout_.customize = !layout_.customize;
            status_ = layout_.customize ? "Customize: Ctrl+Alt+drag to move or remove items" : "Customize off";
        },
        ICON_LC_LAYOUT_TEMPLATE, nullptr, [this] { return layout_.customize; }, nullptr,
        "Rearrange the shelves: Ctrl+Alt+drag any button onto a shelf to add or move it, or off the shelves to remove it. (At any "
        "time, Customize off too, hold Alt and drag any button, checkbox, slider or choice from a palette onto a shelf.)");

    // The shell's actions (Shell.cpp: brushes, shelves, palettes, trays): they replace any of the above with
    // the same id and own P (Paint), the symmetry toggles and Tab.
    registerShellActions();
    registerTextureUiActions(); // Tool > Texture Image, the Vertex / Texture paint target (PanelTexture.cpp)
    registerLineGradientActions(); // Color > Line Gradient (LineGradient.cpp)
    registerStencilActions();   // Alpha > Stencil (StencilOverlay.cpp)
    registerReferenceActions(); // View > Reference images (ReferenceImages.cpp)
    registerPbrUiActions();     // material channels, solo view, map export (PanelPbr.cpp)
    registerGizmoActions();     // Q W E R: Draw, and the Transform gizmo's Move, Scale, Rotate; Shift+W All (Gizmo.cpp)
    registerBakeUiActions();    // Tool > Bake (PanelBake.cpp)
    registerUvEditorActions();  // UV Editor (PanelUvEditor.cpp)
    registerGarmentActions();   // Tool > Garments, the Pattern window (PanelGarments.cpp)
    registerRetopoUiActions(); // Remesh > QRemesh, Part > ProjectAll (PanelRetopo.cpp)
    registerEdgeUiActions();   // Geometry > Edges (PanelEdges.cpp)
    registerFaceGroupBrushActions(); // Tool > Face Groups: the brush (PanelFaceGroupBrush.cpp)
    registerInsertActions(); // Brush > Insert: the primitives as brushes (PanelInsert.cpp)
    registerPolygonUiActions(); // Tool > Polygon (PanelPolygon.cpp)
    registerForgeSphereUiActions(); // Tool > Forge Spheres (PanelForge Spheres.cpp)
    registerMannequinUiActions();   // Mannequins (PanelMannequins.cpp)
    registerParamHeadUiActions();   // Tool > Parametric Head (PanelParamHead.cpp)
    registerTubeUiActions();        // Tool > Tube (PanelTube.cpp)
    registerSplatTrainUi();    // Splats > Train from capture (PanelSplatTrain.cpp)
    registerRenderBridgeUi();  // File > Render with... (PanelRenderBridge.cpp)
    registerStillRenderUi();   // Material > Still Render (PanelStillRender.cpp)
    registerTurntableUi();     // File > Export > Turntable video (PanelTurntable.cpp)
    registerSculptableUiActions(); // Splats > Make sculptable (PanelSculptable.cpp)
    registerVdmActions();      // Brush > Vector Displacement (PanelVdm.cpp)
    registerKelvinletActions(); // Brush > Kelvinlet & Capture: Capture from view (PanelKelvinlet.cpp)
    registerFaceUiActions();   // Tool > Facial Shapes, face_take_play / face_take_stop (PanelFace.cpp)
    registerPerformanceUiActions(); // Preferences > Performance (PanelPerformance.cpp)
    registerInputActions();     // the Classic sculpting keys: U I O, Space, L, V, Ctrl+A / I / H / W..., the input style (Input.cpp)
    registerTimelineUiActions(); // Sculpt Timeline, timelapse, Help > Benchmark (PanelTimeline.cpp)
    registerBenchActions();      // Benches: switch, new, reset, share (PanelBenches.cpp)
    registerPanelActions();      // panels in windows of their own, Reset panel windows (PanelWindows.cpp)
    registerMyPanelActions();    // My Panel's key (PanelMyPanel.cpp)

    registerModifierBrushCommands(); // the Shift and Ctrl brushes (ModifierBrush.cpp)
    registerBrushSets(); // brush set commands and actions; the active set's shelf back (PanelBrushSets.cpp)
    // Every command, so the command palette finds anything scriptable.
    actions_.registerCommands(
        commands_, [this](const std::string& name) { runCommand(name); },
        [this](const std::string& name) { consolePrefill(name + " "); });
    registerHelpSearchCommand(); // help_search (HelpSearch.cpp)
    registerPackActions();   // Install Pack, New Pack, Record Macro, the editor, one action per macro (PanelPacks.cpp)
    registerRadialActions(); // last: a radial menu's items may be any of the above (RadialMenu.cpp)

    if (!uiConfigDeterministic_ && !configDir_.empty()) {
        console_.loadHistory(configDir_ + "console_history.txt");
        std::ifstream f(fsPath(configDir_ + "recent_actions.txt"));
        std::vector<std::string> recent;
        for (std::string line; std::getline(f, line);)
            if (!line.empty()) recent.push_back(line);
        actions_.setRecent(std::move(recent));
        loadCommandHistory();
    }
    layoutBaseline_ = layoutKey();
    actionsReady_ = true;
}

void App::saveRecentActions() {
    if (uiConfigDeterministic_ || configDir_.empty()) return;
    std::ofstream f(fsPath(configDir_ + "recent_actions.txt"), std::ios::binary | std::ios::trunc);
    for (const auto& id : actions_.recent()) f << id << "\n";
}

// ---------------------------------------------------------------------------
// Store / restore
// ---------------------------------------------------------------------------


namespace {
std::string windowStatePath() {
    const std::string dir = userDataDir();
    return dir.empty() ? std::string() : dir + "window.json";
}
} // namespace

App::WindowState App::loadWindowState() {
    WindowState st;
    const std::string path = windowStatePath();
    std::ifstream f(path);
    if (path.empty() || !f) return st;
    Json j;
    std::string err;
    if (!Json::parse(std::string(std::istreambuf_iterator<char>(f), {}), j, err)) return st;
    st.stored = true;
    st.scale = std::clamp(float(j["scale"].asNumber(0.0)), 0.0f, 4.0f);
    st.w = std::clamp(int(j["w"].asNumber(st.w)), 640, 16384);
    st.h = std::clamp(int(j["h"].asNumber(st.h)), 400, 16384);
    st.maximized = j["maximized"].asBool(false);
    st.fullscreen = j["fullscreen"].asBool(false);
    if (j["x"].isNumber() && j["y"].isNumber()) {
        const int x = int(j["x"].asNumber()), y = int(j["y"].asNumber());
        // Only where a display still shows at least a corner of the title bar (a monitor may have gone).
        int count = 0;
        if (SDL_DisplayID* displays = SDL_GetDisplays(&count)) {
            for (int i = 0; i < count && !st.placed; ++i) {
                SDL_Rect r;
                if (SDL_GetDisplayUsableBounds(displays[i], &r) && x + 100 > r.x && x < r.x + r.w - 100 && y >= r.y - 10 &&
                    y < r.y + r.h - 50) {
                    st.x = x;
                    st.y = y;
                    st.placed = true;
                }
            }
            SDL_free(displays);
        }
    }
    return st;
}

void App::saveWindowState() const {
    if (!rememberWindow_ || !window_) return;
    const std::string path = windowStatePath();
    if (path.empty()) return;
    const SDL_WindowFlags flags = SDL_GetWindowFlags(window_);
    const bool maximized = (flags & SDL_WINDOW_MAXIMIZED) != 0, fullscreen = (flags & SDL_WINDOW_FULLSCREEN) != 0;
    WindowState st = loadWindowState(); // keep the normal size while maximised or full screen
    if (!maximized && !fullscreen && !(flags & SDL_WINDOW_MINIMIZED)) {
        SDL_GetWindowSize(window_, &st.w, &st.h);
        SDL_GetWindowPosition(window_, &st.x, &st.y);
        st.placed = true;
        int pw = 0, ph = 0;
        SDL_GetWindowSizeInPixels(window_, &pw, &ph);
        st.scale = automaticUiScale(SDL_GetWindowDisplayScale(window_), SDL_GetWindowPixelDensity(window_), float(pw), float(ph));
    }
    Json j;
    j.set("w", double(st.w));
    j.set("h", double(st.h));
    if (st.scale > 0.0f) j.set("scale", double(st.scale));
    if (st.placed) {
        j.set("x", double(st.x));
        j.set("y", double(st.y));
    }
    j.set("maximized", maximized);
    j.set("fullscreen", fullscreen);
    std::string err; // (temp file, then rename: a quit that ends mid-write leaves the last one whole)
    if (!writeJsonAtomic(path, j, err)) SDL_Log("%s", err.c_str());
}

std::string App::uiConfigPath() const { return configDir_.empty() ? std::string() : configDir_ + "ui.json"; }

namespace {
// The layouts a ui.json holds (both of them), "" for a file that is missing or doesn't read.
std::string layoutsOf(const std::string& path) {
    std::ifstream f(fsPath(path), std::ios::binary);
    Json j;
    std::string err;
    if (!f || !Json::parse(std::string(std::istreambuf_iterator<char>(f), {}), j, err) || !j.isObject()) return {};
    return j["layout"].dump() + j["layoutSaved"].dump();
}
} // namespace

// The first write of a session keeps what ui.json held (a file that didn't read, --reset-layout's dropped layout) as
// ui.prev.json, the copy before that as ui.prev2.json: the layout autosaves, so one backup per session would be the
// session's own last layout by the next start. A file with the same layouts as ui.prev.json changes neither.
void App::backUpUiConfigOnce() {
    std::error_code ec;
    const std::string path = uiConfigPath();
    if (uiConfigBackedUp_ || path.empty() || !std::filesystem::is_regular_file(fsPath(path), ec)) return;
    uiConfigBackedUp_ = true;
    const std::string prev = configDir_ + "ui.prev.json";
    if (std::filesystem::is_regular_file(fsPath(prev), ec)) {
        if (!layoutsOf(path).empty() && layoutsOf(path) == layoutsOf(prev)) return;
        std::filesystem::copy_file(fsPath(prev), fsPath(configDir_ + "ui.prev2.json"),
                                   std::filesystem::copy_options::overwrite_existing, ec);
    }
    std::filesystem::copy_file(fsPath(path), fsPath(prev), std::filesystem::copy_options::overwrite_existing, ec);
}

bool App::writeUiConfig(const std::string& path, std::string& err) {
    Json j = Json::object();
    j.set("version", 1.0);
    j.set("layout", toJson(layout_));
    j.set("shortcuts", actions_.overridesToJson());
    j.set("prefs", toJson(uiPrefs_));
    j.set("radialMenus", toJson(radialMenus_));
    return writeJsonAtomic(path, j, err);
}

// Preferences save themselves (#117), and so does the layout: ui.json gets the shortcuts, the preferences, the radial
// menus and the layout in use a moment after they change, with the layout Save Layout last kept beside it (storedLayout_).
bool App::writeJsonAtomic(const std::string& path, const Json& j, std::string& err) {
    std::error_code ec;
    const std::string tmp = path + ".tmp";
    {
        std::ofstream f(fsPath(tmp), std::ios::binary | std::ios::trunc);
        f << j.dump(true) << "\n";
        if (!f) {
            err = "Could not write " + path;
            return false;
        }
    }
    return replaceFile(fsPath(tmp), fsPath(path), err);
}

std::string App::prefsKey() const {
    Json j = Json::object();
    j.set("shortcuts", actions_.overridesToJson());
    j.set("prefs", toJson(uiPrefs_));
    j.set("radialMenus", toJson(radialMenus_));
    return j.dump();
}

bool App::saveUiPrefs(std::string& err) {
    backUpUiConfigOnce();
    Json j = Json::object();
    j.set("version", 1.0);
    layoutsToUiJson(j, toAutosaveJson(layout_), storedLayout_);
    if (storedLayout_.isObject() && layoutSavedAt_ > 0.0) j.set("layoutSavedAt", layoutSavedAt_);
    j.set("benches", benchesJsonNow());
    j.set("shortcuts", actions_.overridesToJson());
    j.set("prefs", toJson(uiPrefs_));
    j.set("radialMenus", toJson(radialMenus_));
    if (!writeJsonAtomic(uiConfigPath(), j, err)) return false;
    keepLook2027Mark();
    prefsSavedKey_ = prefsKey();
    layoutSavedKey_ = layoutKey();
    prefsSaveAt_ = 0.0;
    return true;
}

void App::autosavePrefs(bool flush) {
    // Renders and recordings use the standard layout and the user's own settings folder: they never write it. UI
    // tests do (their folder is a fresh one).
    if (uiConfigPath().empty() || !actionsReady_ || (uiConfigDeterministic_ && options_.uiTest.empty())) return;
    const double now = double(SDL_GetTicksNS()) * 1e-9;
    if (!flush && prefsCheckedAt_ >= 0.0 && now - prefsCheckedAt_ < 0.25) return; // a few looks a second while the app draws
    prefsCheckedAt_ = now;
    std::string key = prefsKey(), lkey = layoutKey();
    if (!prefsKeyKnown_) { // the first look: what the start read (or the defaults) is already on disk
        prefsKeyKnown_ = true;
        prefsSavedKey_ = languageUnsaved_ ? std::string() : std::move(key); // (the first start's language still has to be written)
        layoutSavedKey_ = options_.resetLayout ? std::string() : std::move(lkey); // (--reset-layout: the reset one is written)
        languageUnsaved_ = false;
        return;
    }
    const bool prefsChanged = key != prefsSavedKey_;
    if (!prefsChanged && lkey == layoutSavedKey_) {
        prefsSaveAt_ = 0.0;
        return;
    }
    // Debounced: a slider being dragged is written once it settles (or every half second); a layout edit two seconds
    // after (a panel being dragged, a run of shelf edits: one write).
    const double wait = prefsChanged ? 0.5 : options_.uiTest.empty() ? 2.0 : 0.3; // (a UI test's frames run faster than the clock)
    if (prefsSaveAt_ == 0.0 || (prefsChanged && prefsSaveAt_ > now + wait)) {
        prefsSaveAt_ = now + wait;
        redrawIn(wait); // (a frame then, even if the app is idle by then)
    }
    if (!flush && now < prefsSaveAt_) return;
    std::string err;
    if (!saveUiPrefs(err)) {
        SDL_Log("%s", err.c_str());
        status_ = "Your settings and layout couldn't be saved. " + err; // never log-only: a save lands or the user is told
        prefsSavedKey_ = std::move(key); // (no retry every frame; the next change tries again)
        layoutSavedKey_ = std::move(lkey);
        prefsSaveAt_ = 0.0;
    }
}

void App::restartPrefsForTest(const std::string& uiJson) {
    autosavePrefs(true);
    uiConfigBackedUp_ = false; // (a start of its own)
    if (!uiJson.empty() && !uiConfigPath().empty()) {
        std::error_code ec;
        std::filesystem::copy_file(fsPath(uiJson), fsPath(uiConfigPath()), std::filesystem::copy_options::overwrite_existing, ec);
        if (ec) status_ = "restart: " + ec.message();
    }
    UiPrefs defaults;
    defaults.mayaFolder = uiPrefs_.mayaFolder; // (maya.json, not ui.json)
    defaults.mayaAutoReceive = uiPrefs_.mayaAutoReceive;
    defaults.mayaLive = uiPrefs_.mayaLive;
    defaults.maxFolder = uiPrefs_.maxFolder; // (max.json, not ui.json)
    defaults.maxAutoReceive = uiPrefs_.maxAutoReceive;
    defaults.artcraftFolder = uiPrefs_.artcraftFolder; // (artcraft.json, not ui.json)
    defaults.artcraftSendFolder = uiPrefs_.artcraftSendFolder;
    uiPrefs_ = defaults;
    actions_.clearOverrides();
    resetRadialMenus();
    const bool customize = layout_.customize;
    layout_ = standardLayout(uiPrefs_.shellLayout);
    layout_.customize = customize;
    storedLayout_ = Json();
    layoutSavedAt_ = 0.0;
    resetBackup_ = Json(); // (a start of its own: read again from the folder)
    resetBackupLoaded_ = false;
    std::string err;
    ownUiOk_ = false;
    if (fileExists(uiConfigPath()) && !readUiConfig(uiConfigPath(), err, true)) status_ = err;
    switch2027Pending_ = true; // (a start: the one switch to 2027 is looked at again)
    p27_.oldLookFrames = 0;
    switch2027Note_ = false;
    applyInputStyle();
    registerLibraryActions(); // as at a start: registered after the style is applied (#147)
    restoreBrushSet();
    rollBackPerfTrial(); // as a start does (PerfSettings.cpp)
    layoutBaseline_ = layoutKey();
    prefsSavedKey_ = prefsKey();
    layoutSavedKey_ = layoutKey();
    prefsSaveAt_ = 0.0;
    ImGui::ClearActiveID(); // a new start has no text field in use (the console's would take the next keys)
    ImGui::SetWindowFocus(nullptr);
}

void App::savePrefsNow() {
    std::string err;
    if (uiConfigPath().empty()) status_ = "Can't save the preferences: no settings folder";
    else if (!saveUiPrefs(err)) status_ = err;
    else status_ = "Preferences saved (they also save themselves)";
}

bool App::readUiConfig(const std::string& path, std::string& err, bool own) {
    std::ifstream f(fsPath(path), std::ios::binary);
    if (!f) {
        err = "Could not read " + path;
        return false;
    }
    Json j;
    if (!Json::parse(std::string(std::istreambuf_iterator<char>(f), {}), j, err)) {
        err = path + ": " + err;
        return false;
    }
    j = legacy::modernizeKeys(j); // keys an older version wrote
    // Our own ui.json may have no layout yet (a first start that changed only a preference).
    const UiLayoutPair layouts = layoutsFromUiJson(j);
    const bool hasLayout = layouts.current.isObject();
    if (!j.isObject() || (!hasLayout && !(own && j["prefs"].isObject()))) {
        err = path + " is not a SculptForge UI configuration";
        return false;
    }
    // The prefs first: they name the shell layout, whose standard shelves fill in what the file didn't store.
    UiPrefs prefs = uiPrefs_;
    // Orbit around the pointer is on for new installs; our own settings saved before it existed keep orbiting the
    // target, as those users know it.
    if (own && !j["prefs"]["orbitAtPointer"].isBool()) prefs.orbitAtPointer = false;
    // Benches: an install from before them keeps its window (no tab strip) until it turns them on.
    if (own && !j["prefs"]["benchTabs"].isBool()) prefs.benchTabs = false;
    fromJson(j["prefs"], prefs);
    UiLayout layout = standardLayout(prefs.shellLayout);
    if (hasLayout && !fromJson(layouts.current, layout, err, prefs.shellLayout)) return false;
    if (own) { // (Restore my saved layout returns to this; the layout in use is the one above)
        storedLayout_ = layouts.saved;
        layoutSavedAt_ = storedLayout_.isObject() ? j["layoutSavedAt"].asNumber(0.0) : 0.0;
    }
    uiPrefs_ = std::move(prefs);
    if (own) ownUiOk_ = j["version"].asNumber(1.0) <= 1.0; // (a newer version's file is never switched under it)
    lookDirty_ = true;
    requestUiScale(); // its UI scale
    const bool customize = layout_.customize;
    layout_ = std::move(layout);
    layout_.customize = customize;
    readBenches(j["benches"], own, hasLayout);
    actions_.overridesFromJson(j["shortcuts"]);
    if (j.has("radialMenus")) applyRadialMenusJson(j["radialMenus"]); // (an older file keeps the menus there are)
    setLanguage(languageFromCode(uiPrefs_.language)); // (the requestUiScale above adds the Chinese glyphs if needed)
    applyPerformancePrefs();
    applyInputStyle();
    doc_.sculptor.dyntopo.constantDetail = uiPrefs_.dyntopoConstantDetail;
    doc_.sculptor.dyntopo.smoothRemesh = uiPrefs_.dyntopoSmoothRemesh;
    renderSettings_.flatShading = uiPrefs_.flatShading;
    renderSettings_.backfaceCulling = uiPrefs_.backfaceCulling;
    renderSettings_.floorGrid = uiPrefs_.floorGrid;
    uvPackColumns_ = uiPrefs_.uvPackColumns, uvPackRows_ = uiPrefs_.uvPackRows;
    renderSettings_.maskDarkness = uiPrefs_.maskDarkness;
    setMaskColor(uiPrefs_.maskColorCustom, uiPrefs_.maskColor);
    renderSettings_.gradientBackground = uiPrefs_.gradientBackground;
    renderSettings_.backgroundColor = uiPrefs_.backgroundColor;
    return true;
}

void App::saveLayout() {
    std::string err;
    if (uiConfigPath().empty()) {
        status_ = "Layout NOT saved: no settings folder";
    } else {
        const Json before = storedLayout_;
        const double beforeAt = layoutSavedAt_;
        noteLayoutStored();
        if (saveUiPrefs(err)) {
            status_ = "Layout saved";
        } else {
            storedLayout_ = before;
            layoutSavedAt_ = beforeAt;
            status_ = "Layout NOT saved: " + err; // (Restore my saved layout stays greyed)
        }
    }
}

void App::noteLayoutStored() {
    storedLayout_ = toJson(layout_);
    layoutSavedAt_ = double(std::time(nullptr));
    layoutBaseline_ = layoutKey();
}

void App::restoreStandardUi() {
    const bool customize = layout_.customize;
    layout_ = standardLayout(uiPrefs_.shellLayout);
    layout_.customize = customize;
    actions_.clearOverrides();
    resetRadialMenus();
    resetPanels(); // every panel back in the main window (PanelWindows.cpp)
    layoutBaseline_ = layoutKey();
    status_ = "Standard layout and shortcuts restored - Undo last reset brings back the ones you had";
    noteResetDone();
}

void App::applyPendingLayoutOp() {
    const int op = std::exchange(pendingLayoutOp_, 0);
    if (op == 0) return;
    autosaveNow(); // unsaved work first: whatever happens next, it is on disk
    std::string err;
    // Whatever replaces the layout in use keeps it first; no backup, no reset.
    // (Import layout file replaces it too: the file dialog was its question.)
    const bool replaces = op == 2 || op == 3 || op == 4 || op == 6 || (op == 1 && storedLayout_.isObject());
    if (replaces && !backUpBeforeReset(op == 1 ? "Restore my saved layout" : op == 2 ? "Reset panels and shelves"
                                                : op == 3 ? "Reset layout and shortcuts" : op == 4 ? "Import layout file"
                                                                                                    : "Reset panel windows")) {
        return;
    }
    if (op == 1) restoreCustomUi();
    else if (op == 2) resetLayoutOnly();
    else if (op == 3) restoreStandardUi();
    else if (op == 5) undoLastReset();
    else if (op == 6) {
        resetPanels();
        status_ = "Every panel is back in the main window - Undo last reset brings the windows back";
        noteResetDone();
    } else if (op == 4) {
        status_ = readUiConfig(std::exchange(pendingImportPath_, std::string()), err)
                      ? std::string("Interface loaded - Undo last reset brings back the one you had") : err;
        noteResetDone();
    }
}

void App::resetLayoutOnly() {
    const bool customize = layout_.customize;
    layout_ = standardLayout(uiPrefs_.shellLayout);
    layout_.customize = customize;
    resetPanels();
    dropdown_.clear();
    layoutBaseline_ = layoutKey();
    status_ = "Standard layout restored - Undo last reset brings back the one you had";
    noteResetDone();
}

std::vector<std::string> App::missingShelfWidgets() const {
    std::vector<std::string> missing;
    const UiLayout standard = standardLayout(uiPrefs_.shellLayout);
    for (const auto* list : {&standard.topShelf, &standard.leftShelf, &standard.rightShelf, &standard.bottomShelf})
        for (const std::string& id : *list) {
            if (id.rfind("widget.", 0) != 0 || std::find(missing.begin(), missing.end(), id) != missing.end()) continue;
            bool held = false;
            for (const auto* now : {&layout_.topShelf, &layout_.leftShelf, &layout_.rightShelf, &layout_.bottomShelf})
                held = held || std::find(now->begin(), now->end(), id) != now->end();
            if (!held) missing.push_back(id);
        }
    return missing;
}

// Where the standard layout has it: on that shelf, after the nearest item before it that the shelf still holds.
void App::addShelfWidget(const std::string& id) {
    UiLayout standard = standardLayout(uiPrefs_.shellLayout);
    auto shelves = [](UiLayout& l) { return std::array<std::vector<std::string>*, 4>{&l.topShelf, &l.leftShelf, &l.rightShelf, &l.bottomShelf}; };
    auto from = shelves(standard);
    auto to = shelves(layout_);
    for (size_t s = 0; s < 4; ++s) {
        const auto at = std::find(from[s]->begin(), from[s]->end(), id);
        if (at == from[s]->end()) continue;
        size_t insert = 0;
        for (auto it = at; it != from[s]->begin();) {
            --it;
            const auto held = std::find(to[s]->begin(), to[s]->end(), *it);
            if (*it != "sep" && *it != "row" && held != to[s]->end()) {
                insert = size_t(held - to[s]->begin()) + 1;
                break;
            }
        }
        to[s]->insert(to[s]->begin() + std::ptrdiff_t(std::min(insert, to[s]->size())), id);
        noteLayoutChanged();
        status_ = "Put back on the shelf";
        return;
    }
}

void App::restoreCustomUi() {
    std::string err;
    UiLayout layout = standardLayout(uiPrefs_.shellLayout);
    if (!storedLayout_.isObject()) {
        status_ = "Nothing saved yet - Save my layout first";
    } else if (!fromJson(storedLayout_, layout, err, uiPrefs_.shellLayout)) {
        status_ = err;
    } else {
        layout.customize = layout_.customize;
        layout_ = std::move(layout); // (the autosave then writes it as the layout in use)
        dropdown_.clear();
        layoutBaseline_ = layoutKey();
        status_ = "Saved layout restored - Undo last reset brings back the one you had";
        noteResetDone();
    }
}

// ---------------------------------------------------------------------------
// The backup every Reset (and Restore) keeps: ui.reset-backup.json
// ---------------------------------------------------------------------------

std::string App::resetBackupPath() const { return configDir_.empty() ? std::string() : configDir_ + "ui.reset-backup.json"; }

const Json& App::resetBackup() {
    if (!resetBackupLoaded_) {
        resetBackupLoaded_ = true;
        resetBackup_ = Json();
        const std::string path = resetBackupPath();
        std::ifstream f(path.empty() ? std::filesystem::path() : fsPath(path), std::ios::binary);
        Json j;
        std::string err;
        if (f && Json::parse(std::string(std::istreambuf_iterator<char>(f), {}), j, err) && j["layout"].isObject()) resetBackup_ = std::move(j);
    }
    return resetBackup_;
}

// What a reset would replace, as one string: a Reset of exactly what the last one left has nothing to lose.
std::string App::uiStateKey() const {
    UiLayout l = layout_;
    l.openSubpalettes.clear(); // (which section of a palette is open: opening Preferences to reset again changes it, not the layout)
    l.consoleOpen = false;
    l.consoleHeight = 0;
    l.libraryOpen = false;
    l.libraryTab.clear();
    l.customize = false;
    std::string k = toJson(l).dump() + actions_.overridesToJson().dump() + toJson(radialMenus_).dump();
    for (const PanelWindow& p : panelWindows_) k += "|" + p.id;
    return k;
}

bool App::backUpBeforeReset(const char* what) {
    // Renders and recordings use the standard layout and never write the user's settings folder; UI tests do (a fresh one).
    if (configDir_.empty() || (uiConfigDeterministic_ && options_.uiTest.empty())) return true;
    const std::string key = uiStateKey();
    const Json& last = resetBackup();
    if (last.isObject() && last["after"].asString() == key) return true; // already what the last reset left: the backup holds the real layout
    for (const PanelWindow& p : panelWindows_) notePanelPlacement(p); // where the windows are now
    Json j = Json::object();
    j.set("version", 1.0);
    j.set("what", std::string(what));
    j.set("preview2027", uiPrefs_.preview2027); // (the layout of the preview and the layout of Classic are not each other's way back)
    j.set("at", double(std::time(nullptr)));
    j.set("layout", toJson(layout_)); // (all of it: the backup is exact)
    j.set("shortcuts", actions_.overridesToJson());
    j.set("radialMenus", toJson(radialMenus_));
    Json open = Json::array();
    for (const PanelWindow& p : panelWindows_) open.push(p.id);
    j.set("panelsOpen", std::move(open));
    j.set("panels", panelPlacementsToJson(panelPlacements_));
    j.set("after", std::string()); // (noteResetDone fills it in)
    std::string err;
    if (!writeJsonAtomic(resetBackupPath(), j, err)) {
        status_ = "Nothing was reset: your current layout couldn't be kept as a backup. " + err;
        return false;
    }
    resetBackup_ = std::move(j);
    resetBackupLoaded_ = true;
    return true;
}

void App::noteResetDone() {
    if (!resetBackup().isObject() || resetBackupPath().empty()) return;
    resetBackup_.set("after", uiStateKey());
    std::string err;
    if (!writeJsonAtomic(resetBackupPath(), resetBackup_, err)) SDL_Log("%s", err.c_str());
}

void App::undoLastReset() {
    const Json backup = resetBackup();
    if (!backup.isObject()) {
        status_ = "Nothing to undo yet";
        return;
    }
    if (backup["preview2027"].asBool(false) != uiPrefs_.preview2027) { // never one layout world's backup into the other
        status_ = uiPrefs_.preview2027 ? "That backup is from before 2027 - Back to my layout, then Undo last reset"
                                       : "That backup is from 2027 - turn 2027 on to undo it";
        return;
    }
    std::string err;
    UiLayout layout = standardLayout(uiPrefs_.shellLayout);
    if (!fromJson(backup["layout"], layout, err, uiPrefs_.shellLayout)) {
        status_ = err;
        return;
    }
    layout.customize = layout_.customize;
    layout_ = std::move(layout);
    actions_.overridesFromJson(backup["shortcuts"]);
    if (backup.has("radialMenus")) applyRadialMenusJson(backup["radialMenus"]);
    resetPanels(); // the windows the reset left, docked; then the ones there were, out again where they were
    panelPlacements_ = panelPlacementsFromJson(backup["panels"]);
    for (const Json& id : backup["panelsOpen"].items())
        if (id.isString()) detachPanel(id.asString(), true);
    dropdown_.clear();
    layoutBaseline_ = layoutKey();
    std::error_code ec;
    std::filesystem::remove(fsPath(resetBackupPath()), ec);
    resetBackup_ = Json();
    resetBackupLoaded_ = true;
    status_ = "Your layout from before the reset is back";
}

void App::drawResetConfirm() {
    const std::string title = std::string(tr("Replace your layout?")) + "##reset_confirm";
    const char* kPopup = title.c_str();
    if (openResetConfirm_) {
        openResetConfirm_ = false;
        if (!options_.renderPath.empty() || !options_.recordPath.empty()) queueLayoutOp(std::exchange(resetConfirmOp_, 0)); // renders and recordings: nobody to ask (UI tests ask, and click it)
        else ImGui::OpenPopup(kPopup);
    }
    ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
    if (!ImGui::BeginPopupModal(kPopup, nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings)) return;
    Demo::pushScope("Reset layout");
    ImGui::PushTextWrapPos(ImGui::GetFontSize() * 26.0f);
    ImGui::TextUnformatted(tr("This replaces your current layout. Your current one is kept as a backup."));
    if (resetConfirmOp_ == 3) ImGui::TextDisabled("%s", tr("Shortcuts and radial menus go back to the built-in ones too."));
    ImGui::TextDisabled("%s", tr("Undo last reset (Preferences > Saving & Layouts) puts it back, also after a restart."));
    ImGui::PopTextWrapPos();
    ImGui::Spacing();
    if (ImGui::Button(tr("Replace my layout##reset_confirm"))) {
        queueLayoutOp(std::exchange(resetConfirmOp_, 0));
        ImGui::CloseCurrentPopup();
    }
    ImGui::SameLine();
    if (ImGui::Button(tr("Cancel##reset_confirm")) || ImGui::IsKeyPressed(ImGuiKey_Escape)) {
        resetConfirmOp_ = 0;
        ImGui::CloseCurrentPopup();
    }
    Demo::popScope();
    ImGui::EndPopup();
}

void App::saveUiDialog() {
    sf::dialogs::saveFile(onUiFileChosen, &g_requests[kSaveUi], window_, kUiFilters, 1, nullptr);
}

void App::importBlenderKeymapDialog() {
    sf::dialogs::openFile(onUiFileChosen, &g_requests[kBlenderKeymap], window_, kBlenderKeymapFilters, 2, nullptr, false);
}

void App::importRadialMenuDialog() {
    sf::dialogs::openFile(onUiFileChosen, &g_requests[kRadialImport], window_, kRadialFilters, 1, nullptr, false);
}

void App::exportRadialMenuDialog(int menu) {
    radialEdit_.exportMenu = menu;
    sf::dialogs::saveFile(onUiFileChosen, &g_requests[kRadialExport], window_, kRadialFilters, 1, nullptr);
}

void App::addHdriDialog() { // Material > Viewport Shading > Add HDRI...: the file comes back through queueUiFile (kHdriFile)
    sf::dialogs::openFile(onUiFileChosen, &g_requests[kHdriFile], window_, kHdriFilters, 1, nullptr, false, "Add HDRI");
}

void App::chooseMayaFolder() { // the only way the Maya bridge gets a folder: the user picks it (PanelMaya.cpp)
    const std::string start = uiPrefs_.mayaFolder;
    sf::dialogs::openFolder(onUiFileChosen, &g_requests[kMayaFolder], window_, start.empty() ? nullptr : start.c_str(),
                             false);
}

void App::chooseMaxFolder() { // the only way the 3ds Max bridge gets a folder: the user picks it (PanelMax.cpp)
    const std::string start = uiPrefs_.maxFolder;
    sf::dialogs::openFolder(onUiFileChosen, &g_requests[kMaxFolder], window_, start.empty() ? nullptr : start.c_str(),
                             false);
}

void App::exportBenchDialog(const std::string& id) {
    benchExport_ = id;
    sf::dialogs::saveFile(onUiFileChosen, &g_requests[kBenchExport], window_, kBenchFilters, 1, nullptr);
}

void App::exportLightingDialog() { // Lighting presets > Export...: the member's own presets as a small text file
    sf::dialogs::saveFile(onUiFileChosen, &g_requests[kLightingExport], window_, kLightingFilters, 1, nullptr);
}

void App::importLightingDialog() {
    sf::dialogs::openFile(onUiFileChosen, &g_requests[kLightingImport], window_, kLightingFilters, 1, nullptr, false);
}

void App::importBenchDialog() {
    sf::dialogs::openFile(onUiFileChosen, &g_requests[kBenchImport], window_, kBenchFilters, 1, nullptr, false);
}

void App::chooseArtCraftFolder() { // the only way the models folder is set: the user picks it (PanelArtCraft.cpp)
    // (the suggestion is only where the dialog starts: nothing is read from it)
    const std::string start = !uiPrefs_.artcraftFolder.empty() ? uiPrefs_.artcraftFolder : ai::artcraft::suggestedFolder();
    sf::dialogs::openFolder(onUiFileChosen, &g_requests[kArtCraftFolder], window_, start.empty() ? nullptr : start.c_str(),
                             false);
}

void App::chooseArtCraftSendFolder() {
    const std::string start = uiPrefs_.artcraftSendFolder;
    sf::dialogs::openFolder(onUiFileChosen, &g_requests[kArtCraftSendFolder], window_, start.empty() ? nullptr : start.c_str(),
                             false);
}

void App::saveSkeletonPoseDialog() { // Parts > Skeleton > Save pose... (PanelSkeleton.cpp)
    sf::dialogs::saveFile(onUiFileChosen, &g_requests[kSkeletonPoseSave], window_, kPoseFilters, 1, nullptr);
}

void App::loadSkeletonPoseDialog() {
    sf::dialogs::openFile(onUiFileChosen, &g_requests[kSkeletonPoseLoad], window_, kPoseFilters, 1, nullptr, false);
}

void App::loadUiDialog() {
    sf::dialogs::openFile(onUiFileChosen, &g_requests[kLoadUi], window_, kUiFilters, 1, nullptr, false);
}

void App::queueUiFile(int kind, std::string path) {
    std::lock_guard<std::mutex> lock(uiFileMutex_);
    uiFiles_.emplace_back(kind, std::move(path));
}

std::string App::layoutKey() const {
    UiLayout l = layout_; // what a session changes on its own doesn't count as a layout edit
    l.consoleOpen = false;
    l.consoleHeight = 0;
    l.libraryOpen = false;
    l.libraryTab.clear();
    l.customize = false;
    return toJson(l).dump();
}

// ---------------------------------------------------------------------------
// Viewport hints (U11): every note shown over the 3D view goes through here, with its Don't show again
// ---------------------------------------------------------------------------

namespace {
struct HintInfo {
    const char* id;
    const char* name; // as Preferences > Hints lists it
};
constexpr HintInfo kHints[] = {
    {"air_strokes", "Strokes start off the model"},
    {"lod_preview", "Previewing an LOD"},
    {"face_landmarks", "Face landmark steps"},
    {"benches", "Bench tabs"},
    {"symmetry_off_plane", "A Part off the symmetry plane"},
    {"first_moves", "How to turn, zoom and undo"},
};
} // namespace

bool App::hintShown(const char* id) const {
    return uiPrefs_.showHints && !uiPrefs_.hiddenHints.count(id);
}

void App::drawViewportHint(const char* id, const char* text, ImU32 colour, float top, const char* actionLabel,
                           const std::function<void()>& action, bool anchorBottom) {
    if (!hintShown(id)) return;
    const CanvasRect c = wholeCanvasRect();
    const float s = uiScale_;
    ImGui::SetNextWindowPos(ImVec2(c.x + c.w * 0.5f, top), ImGuiCond_Always, ImVec2(0.5f, anchorBottom ? 1.0f : 0.0f));
    ImGui::SetNextWindowBgAlpha(0.72f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(8.0f * s, 4.0f * s));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, theme::rounding(4.0f * s));
    const ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings |
                                   ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoMove;
    const std::string window = std::string("##hint.") + id;
    // A narrow view (a phone held upright): the text wraps to the view and the button goes under it, never off the edge.
    const std::string button = std::string(tr("Don't show again")) + "##hint." + id;
    const float room = std::max(c.w - 32.0f * s, 120.0f * s) - 16.0f * s; // (the window's padding)
    const std::string act = actionLabel ? std::string(tr(actionLabel)) + "##hintact." + id : std::string();
    const float buttonW = ImGui::CalcTextSize(button.c_str(), nullptr, true).x + 2.0f * ImGui::GetStyle().FramePadding.x +
                          (act.empty() ? 0.0f : ImGui::CalcTextSize(act.c_str(), nullptr, true).x + 2.0f * ImGui::GetStyle().FramePadding.x + 12.0f * s);
    const bool oneLine = ImGui::CalcTextSize(text).x + 12.0f * s + buttonW <= room;
    if (ImGui::Begin(window.c_str(), nullptr, flags)) {
        ImGui::AlignTextToFramePadding();
        ImGui::PushStyleColor(ImGuiCol_Text, ImGui::ColorConvertU32ToFloat4(colour));
        if (!oneLine) ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + room);
        ImGui::TextUnformatted(text);
        if (!oneLine) ImGui::PopTextWrapPos();
        ImGui::PopStyleColor();
        if (oneLine) ImGui::SameLine(0.0f, 12.0f * s);
        if (!act.empty()) {
            bool pressed;
            if (touchLayout()) { // (a finger: the action is a button 44 px tall)
                ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(ImGui::GetStyle().FramePadding.x, std::max(ImGui::GetStyle().FramePadding.y, (ui::kMinTouchTarget - ImGui::GetFontSize()) * 0.5f)));
                pressed = ImGui::Button(act.c_str());
                ImGui::PopStyleVar();
            } else {
                pressed = ImGui::SmallButton(act.c_str());
            }
            if (pressed && action) action();
            if (buttonW <= room) ImGui::SameLine(0.0f, 12.0f * s); // (a narrow phone: Don't show again goes under)
        }
        if (ui::DismissButton(button.c_str(), {}, true)) {
            uiPrefs_.hiddenHints.insert(id);
            status_ = "Hint hidden (Preferences > Hints shows it again)";
        }
    }
    ImGui::End();
    ImGui::PopStyleVar(3);
}

// How to turn, zoom and move the view and undo, for a first session (a newcomer's first five minutes: a sculptor who cannot find
// the camera quits). The words follow the input in use. It waits for the first-load notes and every card, hides while a stroke is
// in hand, and hides for good (Preferences > Hints brings it back) once the view has been turned and zoomed by hand.
void App::drawFirstMovesHint() {
    if (!hintShown("first_moves") || cleanView_ || previewLod_ >= 0) return;
    if (!options_.demo.empty() || !options_.recordPath.empty() || options_.benchmark || !options_.benchmarkScript.empty()) return; // (videos, benches)
    if (!options_.uiTest.empty() && !std::getenv("SF_FIRST_MOVES")) return; // (a test shows it only when its script asks: `env SF_FIRST_MOVES 1`)
    if ((navLearned_ & 3) == 3) {
        uiPrefs_.hiddenHints.insert("first_moves"); // (learned: it has done its job)
        return;
    }
    if (startPickPending()) return; // the first start's interface choice takes its room; the line comes right after the answer
    // (a phone's first session keeps its room)
    if (quietStart() && phoneSizedWindow() && touchLayout()) return; // (from the next start)
    if (firstLoadState().blocked || firstLoadNotesPending()) return;
    const char* text = touchLayout() ? "Sculpt: drag on the model. Turn: drag beside it. Zoom: pinch. Move: two fingers. Undo: the Undo button."
                       : blenderStyle() ? "Sculpt: drag on the model. Turn: middle-drag. Zoom: wheel. Move: Shift+middle-drag. Undo: Ctrl+Z."
                       : mayaStyle()    ? "Sculpt: drag on the model. Turn: Alt+left-drag. Zoom: wheel. Move: Alt+middle-drag. Undo: Ctrl+Z."
                                        : "Sculpt: drag on the model. Turn: right-drag. Zoom: wheel. Move: Alt+drag. Undo: Ctrl+Z.";
    const CanvasRect c = wholeCanvasRect();
    // The quiet chip beside the line: the guide's first-sculpt lesson (the same page as Help > Your first sculpt).
    // (anchored by its bottom edge: on a narrow view the line wraps and grows upward, never over the brush shelf; the question bar sits above it)
    drawViewportHint("first_moves", tr(text), theme::u32(theme::textBright), c.y + c.h - 12.0f * uiScale_,
                     "New here? Your first sculpt (10 min)", [this] { guide_.open("first-sculpt.md"); }, true);
}

void App::toastInViewport(const std::string& text, double seconds) {
    status_ = text;
    if (text != viewportToast_) ++viewportToastTexts_;
    viewportToast_ = text;
    viewportToastUntil_ = ImGui::GetTime() + seconds;
    redrawIn(seconds + 0.1); // it goes by itself
}

void App::drawViewportToast() {
    // Clean view hides the status bar, the only place a background job's progress shows: a Quad Remesh started from the
    // Quick Menu there showed no % at all (a member, 0.14.5). The job's status gets a line of its own under the note
    // while it runs, then its result for a few seconds; a note of a key (C on nothing) still shows above it.
    const double now = ImGui::GetTime();
    const bool job = qremesh_ || voxelRemesh_ || autoUv_ || bakeBusy() || meshMapsBusy();
    if (cleanView_ && (job || cleanViewJob_) && !status_.empty()) {
        if (status_ != jobToast_) ++viewportToastTexts_;
        jobToast_ = status_;
        jobToastUntil_ = now + (job ? 1.0 : 4.0);
        if (!job) redrawIn(4.1); // (the result goes by itself)
    }
    cleanViewJob_ = cleanView_ && job;
    if (!viewportToast_.empty() && now >= viewportToastUntil_) viewportToast_.clear();
    if (!jobToast_.empty() && (now >= jobToastUntil_ || !cleanView_)) jobToast_.clear();
    const bool note = !viewportToast_.empty() && viewportToast_ != jobToast_; // (a job's own status: one line)
    if (!note && jobToast_.empty()) return;
    const CanvasRect c = wholeCanvasRect();
    const float s = uiScale_;
    ImGui::SetNextWindowPos(ImVec2(c.x + c.w * 0.5f, c.y + timelineTopInset_ + 8.0f * s), ImGuiCond_Always, ImVec2(0.5f, 0.0f));
    ImGui::SetNextWindowBgAlpha(0.85f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(10.0f * s, 6.0f * s));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, theme::rounding(4.0f * s));
    const ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings |
                                   ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoMove |
                                   ImGuiWindowFlags_NoInputs;
    if (ImGui::Begin("##viewport.toast", nullptr, flags)) {
        ImGui::PushTextWrapPos(c.w * 0.6f); // (a job's result line is long: wrapped, not off the side of a narrow view)
        if (note) {
            ImGui::PushStyleColor(ImGuiCol_Text, theme::textBright);
            ImGui::TextUnformatted(tr(viewportToast_.c_str()));
            ImGui::PopStyleColor();
        }
        if (!jobToast_.empty()) {
            ImGui::PushStyleColor(ImGuiCol_Text, note ? theme::text : theme::textBright);
            ImGui::TextUnformatted(tr(jobToast_.c_str()));
            ImGui::PopStyleColor();
        }
        ImGui::PopTextWrapPos();
    }
    ImGui::End();
    ImGui::PopStyleVar(3);
}

void App::showUndoNote(const std::string& text, std::function<void()> undo, double seconds) {
    undoNote_ = {text, ImGui::GetTime() + seconds, std::move(undo)};
    redrawIn(seconds + 0.1); // it goes by itself
}

void App::drawUndoNote() {
    if (!undoNote_.undo) return;
    if (ImGui::GetTime() >= undoNote_.until) {
        undoNote_ = {};
        return;
    }
    const CanvasRect c = wholeCanvasRect();
    const float s = uiScale_;
    ImGui::SetNextWindowPos(ImVec2(c.x + c.w * 0.5f, c.y + c.h - 16.0f * s), ImGuiCond_Always, ImVec2(0.5f, 1.0f));
    ImGui::SetNextWindowBgAlpha(0.9f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(10.0f * s, 6.0f * s));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, theme::rounding(4.0f * s));
    const ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings |
                                   ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoMove;
    bool undo = false;
    if (ImGui::Begin("##undo.note", nullptr, flags)) {
        ImGui::AlignTextToFramePadding();
        ImGui::PushStyleColor(ImGuiCol_Text, theme::textBright);
        ImGui::TextUnformatted(undoNote_.text.c_str());
        ImGui::PopStyleColor();
        ImGui::SameLine(0.0f, 14.0f * s);
        undo = ImGui::Button((std::string(tr("Undo")) + "##undo.note.button").c_str());
    }
    ImGui::End();
    ImGui::PopStyleVar(3);
    if (undo) {
        std::function<void()> run = std::move(undoNote_.undo);
        undoNote_ = {};
        run();
    }
}

void App::drawHintsSection() {
    ui::Checkbox("Show hints in the viewport##hints.show", &uiPrefs_.showHints);
    ui::HelpText("Show hints in the viewport", nullptr,
                 "The short notes SculptForge shows over the 3D view (a mode that is on, the next step of a tool). Off "
                 "hides them all; each also has its own Don't show again.",
                 "Preferences > Hints");
    ImGui::BeginDisabled(!uiPrefs_.showHints);
    for (const HintInfo& h : kHints) {
        bool on = !uiPrefs_.hiddenHints.count(h.id);
        const std::string label = std::string(tr(h.name)) + "##hints." + h.id;
        if (ui::Checkbox(label.c_str(), &on)) {
            if (on) uiPrefs_.hiddenHints.erase(h.id);
            else uiPrefs_.hiddenHints.insert(h.id);
        }
        ui::PinControl(h.name);
    }
    ImGui::EndDisabled();
    if (ImGui::Button(tr("Show all hints again##hints.reset"), ImVec2(-FLT_MIN, 0))) {
        uiPrefs_.showHints = true;
        uiPrefs_.hiddenHints.clear();
    }
    ui::PinControl("Show all hints again");
}

void App::watchLayoutChanges() {
    syncShelfBrushActions();
    autosavePrefs();
    if (layoutHintShown_ || uiConfigDeterministic_ || ++layoutCheckFrame_ % 20 != 0) return;
    if (layoutKey() == layoutBaseline_) return;
    layoutHintShown_ = true; // once per session
    status_ = "Layout changes save themselves - Preferences > Saving & Layouts > Save my layout sets what Restore my saved layout returns to";
}

// ---------------------------------------------------------------------------
// Console and command palette glue
// ---------------------------------------------------------------------------

void App::setConsoleOpen(bool open) {
    layout_.consoleOpen = open;
    if (open) console_.focusInput();
}

void App::consolePrefill(const std::string& text) {
    layout_.consoleOpen = true;
    console_.prefill(text);
}

void App::consoleEcho(const std::string& name, const Args& args, const CommandResult& r) {
    console_.echo(formatStatement(name, args), r, commandSource_);
    console_.seenStatus(status_);
}

CanvasRect App::paletteArea() const { return wholeCanvasRect(); } // top centre of the canvas

CanvasRect App::consoleRect() const {
    // The shell reserves this strip between the canvas and the bottom shelf (ShellGeometry::console);
    // with the UI hidden (demos), the bottom of the window.
    if (!hideUi_) return shellGeometry().console;
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    const float h = std::min(std::clamp(layout_.consoleHeight, 100.0f, 400.0f) * uiScale_, vp->WorkSize.y * 0.6f);
    return {vp->WorkPos.x, vp->WorkPos.y + vp->WorkSize.y - h, vp->WorkSize.x, h};
}

// ---------------------------------------------------------------------------
// Shortcut assignment (Ctrl+Alt+click a button, or Preferences > Hotkeys)
// ---------------------------------------------------------------------------

void App::beginShortcutCapture(const std::string& actionId, bool sequence) {
    const Action* a = actions_.find(actionId);
    if (!a) return;
    capturingShortcut_ = actionId;
    captureSequence_ = sequence;
    captureController_ = false; // (beginControllerCapture sets it after this)
    captureFirst_.clear();
    conflict_ = {};
    shortcutAnchor_ = {}; // the button (or tile) clicked just now, so the Replace / Cancel popup can stay clear of it
    if (ImGui::GetCurrentContext() && ImGui::GetCurrentWindowRead()) {
        const ImVec2 lo = ImGui::GetItemRectMin(), hi = ImGui::GetItemRectMax();
        if (hi.x > lo.x && hi.y > lo.y) shortcutAnchor_ = ImVec4(lo.x, lo.y, hi.x, hi.y);
    }
    status_ = sequence ? "Press two keys in a row for '" + a->label + "' (Esc cancels, Backspace removes them)"
                       : "Press a key for '" + a->label + "' (Esc cancels, Backspace clears)";
}

void App::resolveShortcutConflict(bool replace) {
    const ShortcutConflict c = conflict_;
    conflict_ = {};
    const Action* a = actions_.find(c.actionId);
    const std::string label = a ? a->label : c.actionId;
    if (!replace) {
        status_ = "Shortcut unchanged";
        return;
    }
    actions_.assignShortcut(c.actionId, c.chord, c.keepOthers);
    status_ = label + ": " + c.chord + " (was " + c.holders + ")";
}

static bool sameKeyTwice(const std::string& sequence) { // "A then A": a double tap, not two keys pressed together
    KeySequence ks;
    return parseSequence(sequence, ks) && ks.first == ks.second;
}

bool App::captureShortcutKey(SDL_Keycode key, SDL_Keymod mod) {
    if (shortcutConflictOpen()) { // Enter replaces, Esc cancels; the popup's buttons do the same
        if (key == SDLK_RETURN || key == SDLK_KP_ENTER) resolveShortcutConflict(true);
        else if (key == SDLK_ESCAPE) resolveShortcutConflict(false);
        return true;
    }
    if (capturingShortcut_.empty()) return false;
    if (isModifierKey(key)) return true;
    const Action* a = actions_.find(capturingShortcut_);
    const std::string label = a ? a->label : capturingShortcut_;
    if (captureController_) { // waiting for a controller button: Esc and Backspace only, any other key keeps waiting
        if (key == SDLK_ESCAPE) {
            status_ = "Controller button unchanged";
        } else if (key == SDLK_BACKSPACE || key == SDLK_DELETE) {
            uiPrefs_.controller.unbindAction(capturingShortcut_);
            status_ = label + ": no controller button";
        } else {
            return true;
        }
        captureController_ = false;
        capturingShortcut_.clear();
        return true;
    }
    if (key == SDLK_ESCAPE) {
        status_ = "Shortcut unchanged";
    } else if (key == SDLK_BACKSPACE || key == SDLK_DELETE) {
        if (captureSequence_) { // only the two-key shortcuts go; its single keys stay
            std::string keep;
            for (const std::string& alt : shortcutAlternatives(actions_.shortcutText(capturingShortcut_)))
                if (alt.find(kThen) == std::string::npos) keep += (keep.empty() ? "" : " / ") + alt;
            actions_.setShortcut(capturingShortcut_, keep);
            status_ = label + ": two-key shortcuts removed";
        } else {
            actions_.setShortcut(capturingShortcut_, "");
            status_ = label + ": no shortcut";
        }
    } else {
        const Chord pressed = chordFromEvent(key, mod);
        std::string chord = chordText(pressed);
        if (captureSequence_) {
            if (captureFirst_.empty()) { // the first key: wait for the second
                captureFirst_ = chord;
                status_ = "Now the second key for '" + label + "' (the same key again is a double tap)";
                return true;
            }
            Chord first;
            parseChord(captureFirst_, first);
            if (first.key == pressed.key && !(first == pressed)) { // the same key with other modifiers is neither a double tap nor two keys
                status_ = "The same key twice needs the same modifiers (A then A)";
                return true;
            }
            chord = captureFirst_ + std::string(kThen) + chord;
        }
        std::string holders;
        for (const Action* h : actions_.holdersOfShortcut(chord, capturingShortcut_)) holders += (holders.empty() ? "" : ", ") + h->label;
        if (!holders.empty()) { // taken: ask first (Artizmo on Discord)
            conflict_ = {capturingShortcut_, chord, holders, captureSequence_};
            capturingShortcut_.clear();
            captureFirst_.clear();
            return true;
        }
        actions_.assignShortcut(capturingShortcut_, chord, captureSequence_);
        status_ = label + ": " + chord + (chord.find(kThen) == std::string::npos ? "" : sameKeyTwice(chord) ? " (a double tap: release the key between)" : " (also works pressed together)");
    }
    captureFirst_.clear();
    capturingShortcut_.clear();
    return true;
}

// ---------------------------------------------------------------------------
// Per-frame UI
// ---------------------------------------------------------------------------

// The key is used already: say by what, Replace or Cancel. Beside the button that was clicked (below it, or above
// when there is no room), never over it, so the key and the action stay in view. It is an ImGui popup drawn from
// where the button is (Preferences > Hotkeys, so inside the Preferences menu's popup stack): Esc, a click elsewhere
// or Cancel close this box and nothing else, and the Preferences menu stays open behind it. Anywhere else (a shelf
// tile's Ctrl+Alt+click) drawHelpConsoleUi draws it at the end of the frame.
void App::drawShortcutConflict() {
    shortcutPopupRect_ = {};
    const char* const id = "##shortcut_conflict";
    conflictDrawnFrame_ = ImGui::GetFrameCount();
    if (shortcutConflictOpen() && !conflictPopupOpened_) {
        ImGui::OpenPopup(id);
        conflictPopupOpened_ = true;
        conflictOpenedFrame_ = ImGui::GetFrameCount();
    }
    if (!conflictPopupOpened_) return;
    const float s = uiScale_;
    const ImVec2 view = ImGui::GetMainViewport()->Size;
    const ImVec4 an = shortcutAnchor_;
    const bool known = an.z > an.x;
    const float w = 340.0f * s, gap = 6.0f * s;
    ImVec2 pos(view.x * 0.5f - w * 0.5f, 120.0f * s);
    ImVec2 pivot(0.0f, 0.0f);
    if (known) {
        const ImVec2 hp = ImGui::GetWindowPos(), hz = ImGui::GetWindowSize();
        const bool hosted = hz.x > 0.0f && an.x >= hp.x && an.z <= hp.x + hz.x; // drawn from inside the window the button is in
        if (hosted && hp.x + hz.x + gap + w <= view.x) { // beside the window, level with the button: the list stays in view
            pos = ImVec2(hp.x + hz.x + gap, an.y);
        } else if (hosted && hp.x - gap - w >= 0.0f) {
            pos = ImVec2(hp.x - gap - w, an.y);
        } else {
            pos.x = std::clamp(an.x, 8.0f * s, std::max(8.0f * s, view.x - w - 8.0f * s));
            const float below = an.w + gap;
            if (below + 130.0f * s < view.y) pos.y = below;
            else pos.y = an.y - gap, pivot.y = 1.0f;
        }
    }
    ImGui::SetNextWindowPos(pos, ImGuiCond_Always, pivot);
    ImGui::SetNextWindowSize(ImVec2(w, 0.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(14.0f * s, 12.0f * s));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 6.0f * s);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 1.0f);
    ImGui::PushStyleColor(ImGuiCol_WindowBg, col(IM_COL32(0x18, 0x18, 0x1a, 0xff)));
    ImGui::PushStyleColor(ImGuiCol_Border, col(theme::ink(IM_COL32(0xf0, 0x88, 0x2e, 0xa0))));
    const bool shown = ImGui::BeginPopup(id, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings);
    if (shown) {
        if (!shortcutConflictOpen()) { // answered (Enter or Esc went through captureShortcutKey): close just this box
            ImGui::CloseCurrentPopup();
        } else {
            const Action* a = actions_.find(conflict_.actionId);
            ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + w - 28.0f * s);
            ImGui::Text(tr("%s is already used by %s."), conflict_.chord.c_str(), conflict_.holders.c_str());
            if (conflict_.chord.find(kThen) != std::string::npos)
                ImGui::TextColored(col(ui::color::textDim), "%s", tr("It also works with both keys pressed together."));
            ImGui::TextColored(col(ui::color::textDim), tr("Replace gives it to '%s' and takes it from there."),
                               a ? trAction(a->id, a->label) : conflict_.actionId.c_str());
            ImGui::PopTextWrapPos();
            ImGui::Spacing();
            if (ImGui::Button((std::string(tr("Replace")) + "##shortcut_replace").c_str())) {
                resolveShortcutConflict(true);
                ImGui::CloseCurrentPopup();
            }
            ImGui::SameLine();
            if (ImGui::Button((std::string(tr("Cancel")) + "##shortcut_cancel").c_str())) {
                resolveShortcutConflict(false);
                ImGui::CloseCurrentPopup();
            }
            const ImVec2 p = ImGui::GetWindowPos(), z = ImGui::GetWindowSize();
            shortcutPopupRect_ = ImVec4(p.x, p.y, p.x + z.x, p.y + z.y);
        }
        ImGui::EndPopup();
    }
    ImGui::PopStyleColor(2);
    ImGui::PopStyleVar(3);
    if (!shown) { // closed by ImGui (a click elsewhere): that is Cancel; the popup gets a frame to open first
        if (shortcutConflictOpen() && ImGui::GetFrameCount() > conflictOpenedFrame_ + 1) resolveShortcutConflict(false);
        if (!shortcutConflictOpen() && ImGui::GetFrameCount() > conflictOpenedFrame_ + 1) conflictPopupOpened_ = false;
    }
}

void App::drawHelpConsoleUi() {
    {
        std::vector<std::pair<int, std::string>> files;
        {
            std::lock_guard<std::mutex> lock(uiFileMutex_);
            files.swap(uiFiles_);
        }
        for (auto& [kind, path] : files) {
            std::string err;
            if (kind == kSaveUi) {
                if (fsPath(path).extension().empty()) path += ".json";
                status_ = writeUiConfig(path, err) ? "Interface exported to " + path : err;
            } else if (kind == kLoadUi) {
                pendingImportPath_ = path; // applied at the top of the next frame (applyPendingLayoutOp)
                queueLayoutOp(4);
            } else if (kind == kBlenderKeymap) {
                importBlenderKeymap(path);
            } else if (kind == kSkeletonPoseSave) {
                if (fsPath(path).extension().empty()) path += ".json";
                runCommand("skeleton_pose_save", {{"path", path}});
            } else if (kind == kSkeletonPoseLoad) {
                runCommand("skeleton_pose_load", {{"path", path}});
            } else if (kind == kRadialImport) {
                importRadialMenu(path);
            } else if (kind == kRadialExport) {
                if (fsPath(path).extension().empty()) path += ".json";
                exportRadialMenu(radialEdit_.exportMenu, path);
            } else if (kind == kBenchExport) {
                if (fsPath(path).extension().empty()) path += ".sfbench";
                status_ = exportBench(benchExport_, path, err) ? "Bench saved to " + path : err;
            } else if (kind == kLightingExport) {
                if (fsPath(path).extension().empty()) path += ".json";
                runCommand("lighting_preset", {{"action", std::string("export")}, {"path", path}});
            } else if (kind == kLightingImport) {
                runCommand("lighting_preset", {{"action", std::string("import")}, {"path", path}});
            } else if (kind == kBenchImport) {
                if (!importBench(path, err)) status_ = err;
            } else if (kind == kMayaFolder) {
                setMayaFolder(path);
            } else if (kind == kMaxFolder) {
                setMaxFolder(path);
            } else if (kind == kArtCraftFolder) {
                setArtCraftFolder(path);
            } else if (kind == kArtCraftSendFolder) {
                setArtCraftSendFolder(path);
            } else if (kind == kHdriFile) {
                runCommand("add_hdri", {{"path", path}});
            } else if (kind == kRunScript) {
                setConsoleOpen(true);
                console_.queueScriptFile(path);
            } else if (kind == kLibraryFolder) {
                uiPrefs_.libraryFolder = path;
                std::string libErr;
                if (ensureUserLibrary(path, libErr)) { // the Library's User folder, from now on
                    library_.user = path;
                    libraryScanner_.invalidate();
                    status_ = "Library folder: " + path;
                } else {
                    status_ = libErr;
                }
            }
        }
    }
    console_.update(*this);
    console_.watchStatus(status_);
    if (layout_.consoleOpen) console_.draw(*this, consoleRect());
    palette_.draw(*this, paletteArea());
    if (showHelp_ && !panelDetached("controls")) drawControlsWindow();
    if (!capturingShortcut_.empty()) {
        const Action* a = actions_.find(capturingShortcut_);
        const CanvasRect area = paletteArea();
        const float s = uiScale_;
        ImGui::SetNextWindowPos(ImVec2(area.x + area.w * 0.5f, area.y + 60.0f * s), ImGuiCond_Always, ImVec2(0.5f, 0.0f));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(16.0f * s, 12.0f * s));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 6.0f * s);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 1.0f);
        ImGui::PushStyleColor(ImGuiCol_WindowBg, col(IM_COL32(0x18, 0x18, 0x1a, 0xff)));
        ImGui::PushStyleColor(ImGuiCol_Border, col(theme::ink(IM_COL32(0xf0, 0x88, 0x2e, 0xa0))));
        if (ImGui::Begin("##shortcut_capture", nullptr,
                         ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings |
                             ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoInputs)) {
            ImGui::PushFont(helpTitleFont());
            ImGui::Text(captureController_ ? tr(ICON_LC_GAMEPAD_2 "  Press a controller button for '%s'")
                        : captureSequence_ ? tr(ICON_LC_KEYBOARD "  Press two keys in a row for '%s'")
                                           : tr(ICON_LC_KEYBOARD "  Press a key for '%s'"),
                        a ? a->label.c_str() : capturingShortcut_.c_str());
            ImGui::PopFont();
            if (captureSequence_ && !captureFirst_.empty()) { // the first key is in: now the second
                ui::Keycaps(captureFirst_);
                ImGui::SameLine();
                ImGui::TextColored(col(ui::color::textDim), "%s", tr("then..."));
            }
            std::string now = actions_.shortcutText(capturingShortcut_);
            if (captureController_) {
                now.clear();
                for (const std::string& b : uiPrefs_.controller.buttonsOf(capturingShortcut_))
                    now += (now.empty() ? "" : ", ") + controllerButtonText(b);
            }
            ImGui::TextColored(col(ui::color::textDim), "%s", tr("Now:"));
            ImGui::SameLine();
            if (now.empty())
                ImGui::TextColored(col(ui::color::textDim), "%s", tr("none"));
            else if (captureController_) ImGui::TextUnformatted(now.c_str());
            else ui::Keycaps(now);
            ImGui::TextColored(col(ui::color::textDim), "%s",
                               captureController_ ? tr("Esc cancels, Backspace clears. A button that's bound already moves here.") :
                               captureSequence_ ? tr("Two keys, or one key twice. Esc cancels, Backspace removes the two-key shortcuts.")
                                                : tr("Esc cancels, Backspace clears. A key that's taken asks first."));
        }
        ImGui::End();
        ImGui::PopStyleColor(2);
        ImGui::PopStyleVar(3);
    }
    if (conflictDrawnFrame_ != ImGui::GetFrameCount()) drawShortcutConflict(); // (Hotkeys draws it where its button is)
    watchLayoutChanges();
    ui::DragScrollPanels(); // #100: pen and middle drags scroll panels (after every window)
    ui::DrawHover(*this); // the hover and keyboard-focus rings, over every window
    ui::DrawHelp(*this); // last: on top of everything
}

namespace {
char g_controlsFilter[96] = ""; // the Controls window's filter field
char g_hotkeysFilter[64] = "";  // Preferences > Hotkeys' filter field
} // namespace

void resetConfigGlobals() {
    g_controlsFilter[0] = g_hotkeysFilter[0] = 0;
    for (auto& r : g_requests) r = {};
}

void App::drawControlsWindow() {
    const float s = uiScale_;
    ImGui::SetNextWindowSize(ImVec2(560.0f * s, 640.0f * s), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_FirstUseEver, ImVec2(0.5f, 0.5f));
    ImGuiWindowFlags flags = ImGuiWindowFlags_NoCollapse;
    fillPanelHost(flags); // in a window of its own: fills it (PanelWindows.cpp)
    if (!ImGui::Begin(tr("Controls"), &showHelp_, flags)) {
        ImGui::End();
        return;
    }
    // The key style (Preferences > Input), and a keymap exported from Blender (#12).
    ImGui::TextDisabled("%s", tr("Style"));
    ImGui::SameLine();
    drawInputStyleRow(ImGui::GetContentRegionAvail().x * 0.6f);
    ImGui::SameLine();
    ui::ActionButton(*this, "input.import_blender", ImVec2(-FLT_MIN, 0), ui::Look::IconLabel);
    char (&filter)[96] = g_controlsFilter;
    const bool canDetach = !panelHost_ && !touchLayout(); // in the main window (a touch app has one window): a button that moves it to a window of its own
    const float detachW = ImGui::GetFrameHeight() * 1.2f;
    ImGui::SetNextItemWidth(canDetach ? -(detachW + ImGui::GetStyle().ItemSpacing.x) : -FLT_MIN);
    ImGui::InputTextWithHint("##controls_filter", tr(ICON_LC_SEARCH "  Filter shortcuts and gestures"), filter, sizeof filter);
    if (canDetach) {
        ImGui::SameLine();
        if (ImGui::Button(ICON_LC_SQUARE_ARROW_OUT_UP_RIGHT "##controls_detach", ImVec2(detachW, 0))) detachPanel("controls");
        ui::HelpText("Open in its own window", nullptr,
                     "Move Controls to a window of its own, to keep on another monitor. It opens there next time too.", "Help");
        ui::DelayedTooltip("Open in its own window");
    }
    const std::string f = lower(filter);
    auto matches = [&](const std::string& a, const std::string& b, const std::string& c) {
        return f.empty() || lower(a).find(f) != std::string::npos || lower(b).find(f) != std::string::npos ||
               lower(c).find(f) != std::string::npos;
    };
    ImGui::Spacing();
    if (ImGui::BeginTabBar("##controls_tabs")) {
        if (ImGui::BeginTabItem(tr("Keyboard"))) {
            ImGui::BeginChild("##controls_keys", ImVec2(0, -ImGui::GetTextLineHeightWithSpacing() * 1.6f));
            // Grouped by palette, alphabetically (as classic lists its palettes).
            std::map<std::string, std::vector<const Action*>> groups;
            for (const auto& a : actions_.all()) {
                const std::string chord = actions_.shortcutText(a.id);
                if (chord.empty() || !matches(a.label, a.palette, chord)) continue;
                const std::string top = a.palette.substr(0, a.palette.find(" > "));
                groups[top.empty() ? "General" : top].push_back(&a);
            }
            if (groups.empty()) ImGui::TextColored(col(ui::color::textDim), tr("No shortcut matches \"%s\"."), filter);
            for (auto& [group, list] : groups) {
                std::stable_sort(list.begin(), list.end(), [](const Action* x, const Action* y) { return x->label < y->label; });
                ImGui::SeparatorText(group.c_str());
                if (!ImGui::BeginTable(("##keys_" + group).c_str(), 2, ImGuiTableFlags_RowBg | ImGuiTableFlags_PadOuterX)) continue;
                ImGui::TableSetupColumn("action", ImGuiTableColumnFlags_WidthStretch);
                ImGui::TableSetupColumn("keys", ImGuiTableColumnFlags_WidthFixed, 190.0f * s);
                for (const Action* a : list) {
                    ImGui::TableNextRow();
                    ImGui::TableNextColumn();
                    const ImVec2 p = ImGui::GetCursorScreenPos();
                    const float iconW = ImGui::GetFontSize() + 8.0f * s;
                    if (a->icon) ImGui::GetWindowDrawList()->AddText(p, ui::color::textDim, a->icon);
                    ImGui::SetCursorScreenPos(ImVec2(p.x + iconW, p.y));
                    ImGui::Selectable((a->label + "##ctl." + a->id).c_str(), capturingShortcut_ == a->id,
                                      ImGuiSelectableFlags_SpanAllColumns | ImGuiSelectableFlags_AllowDoubleClick);
                    if (ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) beginShortcutCapture(a->id);
                    ui::HelpAction(*this, a->id.c_str());
                    ImGui::TableNextColumn();
                    ui::Keycaps(actions_.shortcutText(a->id));
                }
                ImGui::EndTable();
                ImGui::Spacing();
            }
            ImGui::EndChild();
            ImGui::TextColored(col(ui::color::textDim), "%s",
                               tr("Double-click a row, or Ctrl+Alt+click any button, to assign a key."));
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem(tr("Mouse & pen"))) {
            if (ImGui::BeginTable("##gestures", 2, ImGuiTableFlags_RowBg | ImGuiTableFlags_PadOuterX)) {
                ImGui::TableSetupColumn("what", ImGuiTableColumnFlags_WidthFixed, 180.0f * s);
                ImGui::TableSetupColumn("how", ImGuiTableColumnFlags_WidthStretch);
                const bool blender = blenderStyle();
                for (const auto& g : blender ? std::span<const Gesture>(kBlenderGestures) : std::span<const Gesture>(kGestures)) {
                    if (!matches(g.what, g.how, "")) continue;
                    ImGui::TableNextRow();
                    ImGui::TableNextColumn();
                    ImGui::TextUnformatted(g.what);
                    ImGui::TableNextColumn();
                    ImGui::PushTextWrapPos(0.0f);
                    ImGui::TextColored(col(IM_COL32(0xc8, 0xc8, 0xc8, 0xff)), "%s", g.how);
                    ImGui::PopTextWrapPos();
                }
                ImGui::EndTable();
            }
            ImGui::EndTabItem();
        }
        ImGui::EndTabBar();
    }
    ImGui::End();
}

// ---------------------------------------------------------------------------
// Preferences sections (drawn inside the shell's Preferences palette)
// ---------------------------------------------------------------------------

namespace config {

void drawConfigSection(App& app) {
    const ImVec2 full(-FLT_MIN, 0);
    bool customize = app.layout().customize;
    if (ImGui::Checkbox(tr("Customize Shelves"), &customize)) app.actions().find("config.customize")->run();
    ui::HelpAction(app, "config.customize");
    // Widgets (colour picker, brush tiles, sliders) dragged off a shelf can't be dragged back from a palette: put back here.
    for (const std::string& id : app.missingShelfWidgets()) {
        const std::string name = id.substr(7);
        const std::string label = std::string(tr("Put back on the shelf: ")) + name + "##putback." + id;
        if (ImGui::Button(label.c_str(), full)) app.addShelfWidget(id);
    }
    auto note = [](const std::string& text) {
        ImGui::PushStyleColor(ImGuiCol_Text, col(ui::color::textDim));
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextUnformatted(text.c_str());
        ImGui::PopTextWrapPos();
        ImGui::PopStyleColor();
    };
    auto when = [](double t) {
        const std::time_t at = std::time_t(t);
        char buf[48] = {};
        std::tm tm{};
#ifdef _WIN32
        localtime_s(&tm, &at);
#else
        localtime_r(&at, &tm);
#endif
        std::strftime(buf, sizeof buf, "%Y-%m-%d %H:%M", &tm);
        return std::string(buf);
    };
    // Three blocks: what you keep, what you share, and what throws the layout away (each of those keeps a backup first).
    ImGui::SeparatorText(tr("My layout"));
    ui::ActionButton(app, "config.save_layout", full, ui::Look::IconLabel);
    ui::ActionButton(app, "config.restore_custom", full, ui::Look::IconLabel);
    if (app.uiPrefs().preview2027 && !app.uiPrefs().look2027NoEarlier) { // its own slot: the member's saved layout waits, untouched
        ui::ActionButton(app, "config.back_to_layout", full, ui::Look::IconLabel);
        note(tr("2027 has a saved layout of its own. Yours is kept as it was and comes back with Back to my layout."));
    }
    if (!app.hasSavedLayout()) note(tr("Nothing saved yet"));
    else if (app.layoutSavedAt() > 0.0) note(std::string(tr("Saved ")) + when(app.layoutSavedAt()));
    ImGui::SeparatorText(tr("Share"));
    ui::ActionButton(app, "config.save", full, ui::Look::IconLabel); // (full width: the longer names need it)
    ui::ActionButton(app, "config.load", full, ui::Look::IconLabel);
    ImGui::SeparatorText(tr("Start over"));
    ui::ActionButton(app, "config.reset_layout", full, ui::Look::IconLabel);
    ui::ActionButton(app, "config.restore_standard", full, ui::Look::IconLabel);
    ui::ActionButton(app, "panel.reset", full, ui::Look::IconLabel); // panels in windows of their own (PanelWindows.cpp)
    ui::ActionButton(app, "config.undo_reset", full, ui::Look::IconLabel);
    if (const Json& b = app.resetBackup(); b.isObject()) {
        const std::string name = b["what"].asString();
        note(std::string(tr("Last backup")) + ": " + tr(name.c_str()) + ", " + when(b["at"].asNumber(0.0)));
    }
    note(tr("Each of these asks once and keeps your current layout as a backup first. Preferences, shortcuts and the layout save themselves."));
}

void drawInterfaceSection(App& app) {
    UiPrefs& p = app.uiPrefs();
    app.drawLookSection();
    // Starting point (the first start's one question, PanelStartBar.cpp): new to sculpting keeps the first-moves hint on, experienced
    // hides it. Neither locks anything.
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(tr("Starting point"));
    for (const int choice : {0, 1}) {
        ImGui::SameLine();
        const std::string label = std::string(tr(choice == 0 ? "New to sculpting" : "I've sculpted before")) + "##start.experience." + std::to_string(choice);
        if (ImGui::RadioButton(label.c_str(), p.startExperience == choice)) app.setStartExperience(choice, false);
    }
    ui::HelpText("Starting point", nullptr,
                 "New to sculpting keeps the short how-to line over the 3D view (how to turn, zoom and undo); I've sculpted before hides it. "
                 "Nothing is locked either way; Preferences > Hints and Preferences > Input change the rest.",
                 "Preferences > Interface");
    // Interface (the first start's choice, PanelStartPick.cpp): Classic or 2027. The one switch; 2027's own options follow it.
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(tr("Interface"));
    for (const int choice : {0, 1}) {
        ImGui::SameLine();
        const std::string label = std::string(choice == 0 ? tr("Classic") : "2027") + "##start.look." + std::to_string(choice);
        if (ImGui::RadioButton(label.c_str(), p.preview2027 == (choice == 1))) app.setStartLook(choice);
    }
    ui::HelpText("Interface", nullptr,
                 "Classic is the menu bar and shelves; 2027 puts Tools and one steady bar over the 3D view, in the Ember "
                 "look. Every brush and every key works in both, and switching back brings your Classic look back as it was.",
                 "Preferences > Interface");
    app.draw2027Options();
    // Language (#44): each name in its own language, never translated, so it can be found in either.
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(tr("Language"));
    for (int i = 0; i < kLanguageCount; ++i) {
        const Language lang = Language(i);
        ImGui::SameLine();
        // The names don't fit a narrow tray in one row: a button that would run past the edge starts the next one.
        const float width = ImGui::GetFrameHeight() + ImGui::GetStyle().ItemInnerSpacing.x +
                            ImGui::CalcTextSize(languageName(lang)).x;
        if (ImGui::GetContentRegionAvail().x < width) ImGui::NewLine();
        const std::string label = std::string(languageName(lang)) + "##language." + languageCode(lang);
        if (ImGui::RadioButton(label.c_str(), languageFromCode(p.language) == lang)) {
            app.setInterfaceLanguage(lang);
        }
        ui::HelpText("Language", nullptr,
                     "The language of menus, palettes, shelves and messages. Brush and tool names (Quad Remesh, Forge Spheres, "
                     "Clay Block...) stay as they are.",
                     "Preferences > Interface");
    }
    // Units (#148): sizes show in this unit; OBJ and PLY files are read in the second (core/Units.h).
    auto unitRow = [&](const char* label, std::string& value, const char* id, const char* help) {
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(tr(label));
        for (const LengthUnit& u : lengthUnits()) {
            ImGui::SameLine();
            if (ImGui::RadioButton((std::string(u.id) + "##" + id + "." + u.id).c_str(), value == u.id)) value = u.id;
            ui::HelpText(label, nullptr, help, "Preferences > Interface");
        }
    };
    unitRow("Units", p.lengthUnit, "units",
            "The unit sizes show in: the brush size, the Part size in Tool and the export size in File. "
            "SculptForge works in metres; this only changes how sizes read.");
    unitRow("OBJ/PLY in", p.fileUnit, "file_units",
            "OBJ and PLY files have no units. Their numbers are read in this unit (mm for most 3D printing files, m for "
            "Blender and game tools), and exporting OBJ or PLY writes them back in the unit they were opened with, so "
            "a part keeps its size. STL is always millimetres.");
    ImGui::Checkbox(tr("Show brush size in mm"), &p.showBrushMm);
    ui::HelpText("Show brush size in mm", nullptr,
                 "The Size sliders and the brush readout add the brush radius on the model next to the pixels (\"Size 60 px, 12 mm\", in the "
                 "unit above). Off: just the pixels. With World Size on the real size always shows, as the size is kept in it. Also in the "
                 "right-click menu of a Size slider.",
                 "Preferences > Interface");
    ImGui::Checkbox(tr("Fix triangle winding on import"), &p.fixImportWinding);
    ui::HelpText("Fix triangle winding on import", nullptr,
                 "Opening a model file turns triangles wound against their neighbours, and closed pieces wound inside out, the right way "
                 "(the status line says how many); otherwise such a file shows holes where back faces are hidden. Off: the "
                 "file's windings stay as they are. Nothing is merged or deleted either way.",
                 "Preferences > Interface");
    ImGui::Checkbox(tr("Show startup splash"), &p.startupSplash);
    ui::HelpText("Show startup splash", nullptr,
                 "Show the SculptForge logo for half a second or more at every start. Turn it off for an instant start. Applies at the next start.",
                 "Preferences > Interface");
    {
        // #173: Don't ask again in the pop-ups turns these off; this brings the asking back (or turns it off in one go).
        bool ask = p.confirmRemeshLevels || p.confirmSubdivide;
        if (ImGui::Checkbox(tr("Ask before dropping subdivision levels"), &ask)) p.confirmRemeshLevels = p.confirmSubdivide = ask;
        ui::HelpText("Ask before dropping subdivision levels", nullptr,
                     "Subdivide, Voxel and Quad Remesh, Decimate, Delete Masked or Hidden, Split, Mirror, Make Symmetric and "
                     "Merge by Distance remove the subdivision levels of a Part that has them. On: they ask first (Ctrl+Z "
                     "brings the levels back). Off: they go straight through.",
                     "Preferences > Interface");
    }
    {
        // "Don't ask again until I quit" in the Part pop-ups lasts one session; these switch the asking off or on for good.
        ImGui::Checkbox(tr("Ask before deleting Parts"), &p.confirmPartDelete);
        ui::HelpText("Ask before deleting Parts", nullptr,
                     "Delete Part and Cancel Pose ask first (Ctrl+Z brings the Part or the pose back). Off: they go straight "
                     "through. Tick Don't ask again until I quit in the pop-up to skip it for one session only.",
                     "Preferences > Interface");
        ImGui::Checkbox(tr("Ask before merging Parts"), &p.confirmPartMerge);
        ui::HelpText("Ask before merging Parts", nullptr,
                     "Merge Down and Merge Visible ask first. Off: they go straight through. Tick Don't ask again until I quit in the "
                     "pop-up to skip it for one session only.",
                     "Preferences > Interface");
    }
    ImGui::Checkbox(tr("Ctrl+hover help"), &p.popupInfo);
    ui::HelpText("Ctrl+hover help", nullptr,
                 "Hold Ctrl and point at any control to see what it does and its shortcut. Ctrl+Alt shows a command's "
                 "scripting parameters.",
                 "Preferences > Interface");
    ImGui::BeginDisabled(!p.popupInfo);
    ImGui::SetNextItemWidth(-FLT_MIN);
    ui::SliderInside("##help_opacity", &p.helpOpacity, 0.3f, 1.0f, "Help box opacity %.2f");
    ui::HelpText("Help box opacity", nullptr, "How solid the Ctrl-help box is.",
                 "Preferences > Interface");
    ImGui::EndDisabled();
    ImGui::SetNextItemWidth(-FLT_MIN);
    ui::SliderInside("##tooltip_delay", &p.tooltipDelay, 0.0f, 2.0f, "Tooltip delay %.1f s");
    ui::HelpText("Tooltip delay", nullptr,
                 "How long to point at an icon-only button (or a clipped label) before its name appears.",
                 "Preferences > Interface");
    ImGui::SetNextItemWidth(-FLT_MIN);
    if (ui::SliderInside("##mask_darkness", &p.maskDarkness, 0.0f, 1.0f, "Mask darkness %.2f"))
        app.setMaskDarkness(p.maskDarkness);
    ui::HelpText("Mask darkness", nullptr,
                 "How dark masked areas show: 0 = not at all, 1 = nearly black. The default keeps the form readable "
                 "under the mask.",
                 "Preferences > Interface");
    {
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(tr("Mask colour"));
        ImGui::SameLine();
        glm::vec3 c = p.maskColor;
        if (ImGui::ColorEdit3("##mask_colour", &c.x, ImGuiColorEditFlags_NoInputs))
            app.setMaskColor(true, c);
        ui::HelpText("Mask colour", nullptr,
                     "The colour masked areas show. Reset goes back to the default: the model's own colours, darkened.",
                     "Preferences > Interface");
        ImGui::SameLine();
        ImGui::BeginDisabled(!p.maskColorCustom);
        if (ImGui::Button(tr("Reset##mask_colour"))) app.setMaskColor(false, UiPrefs().maskColor);
        ui::PinControl("Reset mask colour");
        ImGui::EndDisabled();
    }
    ImGui::Checkbox(tr("Reduce motion"), &p.reduceMotion);
    ui::HelpText("Reduce motion", nullptr,
                 "Hover and focus highlights change colour only: no easing, and tiles don't lift or grow.",
                 "Preferences > Interface");
    ImGui::Checkbox(tr("One sub-palette open"), &p.oneSubpalette);
    ui::HelpText("One sub-palette open", nullptr,
                 "Opening a sub-palette closes the others in that palette. Shift+click opens more than one.",
                 "Preferences > Interface");
    ImGui::Checkbox(tr("Auto collapse left tray"), &p.autoCollapseLeft);
    ui::HelpText("Auto collapse left tray", nullptr,
                 "Opening a palette in the left tray collapses the others when they would not fit.", "Preferences > Interface");
    ImGui::Checkbox(tr("Auto collapse right tray"), &p.autoCollapseRight);
    ui::HelpText("Auto collapse right tray", nullptr,
                 "Opening a palette in the right tray collapses the others when they would not fit.", "Preferences > Interface");
    ImGui::Checkbox(tr("Palettes strictly A-Z"), &p.alphabeticalPalettes);
    ui::HelpText("Palettes strictly A-Z", nullptr,
                 "Off: File and Edit come first in the palette bar and Help last, the rest A to Z. On: every palette A to Z.",
                 "Preferences > Interface");
    {
        bool newer = app.newerMenuRows();
        if (ImGui::Checkbox(tr("Show newer menu rows"), &newer)) p.newerMenuRows = newer ? 1 : 0;
        ui::HelpText("Show newer menu rows", nullptr,
                     "File > Render with..., and Preferences > Scripts and > Render bridge, came after 0.13.0. Off by default in the "
                     "Classic layout, on in the SculptForge layout; a feature you already set up keeps its row either way.",
                     "Preferences > Interface");
    }
    ImGui::Checkbox(tr("Left-handed layout"), &app.layout().leftHanded);
    ui::HelpText("Left-handed layout", nullptr, "Mirror the shelves and trays: tools on the left, navigation on the right.",
                 "Preferences > Interface");
    {
        static const char* kTiles[] = {"Small", "Medium", "Large"};
        int& tiles = app.layout().shelfTiles;
        ImGui::SetNextItemWidth(-FLT_MIN);
        if (ImGui::BeginCombo("##shelf_tiles", (std::string(tr("Shelf tiles:")) + " " + tr(kTiles[std::clamp(tiles, 0, 2)])).c_str())) {
            for (int i = 0; i < 3; ++i)
                if (ImGui::Selectable(tr(kTiles[i]), tiles == i)) tiles = i;
            ImGui::EndCombo();
        }
        ui::HelpText("Shelf tiles", nullptr, "How big the brush tiles on the bottom shelf are. Small leaves the most room for the model.",
                     "Preferences > Interface");
    }
    // Timeline position (#63): the Sculpt Timeline strip at the top of the viewport (the default) or the bottom.
    ImGui::TextDisabled("%s", tr("Timeline position"));
    ui::Segmented(app, {"view.timeline_top", "view.timeline_bottom"});
    if (const Action* a = app.actions().find("view.timeline_compact"); a && a->checked) { // one thin row (@factoberplay)
        bool compact = a->checked();
        if (ui::Checkbox("Compact timeline##view.timeline_compact", &compact)) a->run();
        ui::HelpAction(app, "view.timeline_compact");
    }
    // 70 % (a 4K or 5K monitor at its native size, the system scaling the UI too large: Fenix 11-22) to 300 % (a 5K2K
    // monitor: fenix 11-08), a slider in 5 % steps, applied when it is let go or a typed value is entered: rebuilding the
    // fonts while it is dragged would move the slider under the pointer (the tray scales with the UI). The sample line
    // below shows the size while it is dragged. Automatic follows the monitor the window is on; a chosen size is
    // remembered for that monitor (App::setUiScalePreference, uiScaleByDisplay).
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(tr("Menu size:"));
    app.drawMenuSizeControls();
    {
        const float pref = app.uiScalePreference();
        const bool automatic = pref <= 0.0f;
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(tr("UI scale:"));
        ImGui::SameLine();
        bool autoTick = automatic;
        if (ImGui::Checkbox((std::string(tr("Automatic")) + "##ui_scale_auto").c_str(), &autoTick))
            app.setUiScalePreference(autoTick ? 0.0f : snapUiScale(app.uiScale()));
        ui::HelpText("Automatic", nullptr,
                     "Follow the display the window is on (Windows: Settings > Display > Scale, per monitor; macOS and Wayland: "
                     "the display's scaling; X11: the desktop's font DPI). Untick, or move the slider, to choose a size.",
                     "Preferences > Interface");
        // The value while the slider is held or typed into (pending), and the one let go of, applied a third of a second
        // later unless a second click follows: the first click of a double-click (which opens the typed field) must not
        // rebuild the UI under the second. A typed value applies the moment it is entered.
        static int pending = -1, letGo = -1;
        static double applyAt = 0.0;
        static bool wasTyping = false;
        const int currentPct = int(std::lround((automatic ? app.uiScale() : pref) * 100.0f));
        int pct = pending >= 0 ? pending : letGo >= 0 ? letGo : currentPct;
        ImGui::SetNextItemWidth(-FLT_MIN);
        const bool edited = ImGui::SliderInt("##ui_scale", &pct, int(std::lround(kMinUiScale * 100.0f)),
                                             int(std::lround(kMaxUiScale * 100.0f)), "%d%%", ImGuiSliderFlags_AlwaysClamp);
        const bool typing = ImGui::TempInputIsActive(ImGui::GetItemID());
        if (ImGui::IsItemActive()) {
            if (edited && !typing) pct = int(std::lround(snapUiScale(float(pct) / 100.0f) * 100.0f)); // dragged or arrow keys: 5 % steps
            pending = pct;
            letGo = -1; // (a second click: the first one's value is not applied)
        } else {
            if (ImGui::IsItemDeactivatedAfterEdit()) {
                letGo = pct;
                applyAt = wasTyping ? 0.0 : ImGui::GetTime() + 0.35;
                app.redrawIn(0.35);
            }
            pending = -1;
            if (letGo >= 0 && ImGui::GetTime() >= applyAt) {
                app.setUiScalePreference(float(letGo) / 100.0f);
                letGo = -1;
            }
        }
        wasTyping = typing;
        ui::HelpText("UI scale", nullptr,
                     "Size of text and controls, 70% to 300%, applied when you let the slider go (double-click it to type a "
                     "value). Below 100% the buttons keep a little more room around their text, so they stay easy to hit. "
                     "The size is remembered for the monitor the window is on, so a laptop screen and a 4K monitor can each "
                     "have their own.",
                     "Preferences > Interface");
        // The sample: the interface font and icons at the slider's size (stretched from the current atlas while it is
        // dragged; built crisp at that size the moment it is let go).
        const float sample = std::clamp(float(pct) / 100.0f / std::max(app.uiScale(), 0.01f), 0.2f, 5.0f);
        ImGui::SetWindowFontScale(sample);
        ImGui::TextUnformatted((std::string(ICON_LC_SEARCH "  ") + tr("Aa Bb 123") + "  " ICON_LC_BRUSH "  " ICON_LC_BOX).c_str());
        ImGui::SetWindowFontScale(1.0f);
    }
    static const char* kRotation[] = {"Free", "Turntable", "X axis", "Z axis"}; // UiPrefs::orbitLock
    p.orbitLock = std::clamp(p.orbitLock, 0, 3);
    ImGui::SetNextItemWidth(-FLT_MIN);
    if (ImGui::BeginCombo("##rotation", (std::string(tr("Rotation:")) + " " + tr(kRotation[p.orbitLock])).c_str())) {
        for (int i = 0; i < 4; ++i)
            if (ImGui::Selectable(tr(kRotation[i]), i == p.orbitLock)) p.orbitLock = i;
        ImGui::EndCombo();
    }
    ui::HelpText("Rotation", nullptr,
                 "Free: dragging turns the model about the screen's axes and can roll it over the top; press "
                 "Shift while rotating to snap to the nearest front, side, top or bottom view. Turntable: the model stays "
                 "upright and turns about its vertical axis, as in Blender or Maya. X axis, Z axis: it turns about that "
                 "world axis only (View > Orbit lock).",
                 "Preferences > Interface");
    static const char* kNotch[] = {"Automatic", "Always reserve", "Off"};
    ImGui::SetNextItemWidth(-FLT_MIN);
    if (ImGui::BeginCombo("##camera_notch", (std::string(tr("Camera notch:")) + " " + tr(kNotch[std::clamp(p.cameraNotch, 0, 2)])).c_str())) {
        for (int i = 0; i < 3; ++i)
            if (ImGui::Selectable(tr(kNotch[i]), i == p.cameraNotch)) p.cameraNotch = i;
        ImGui::EndCombo();
    }
    ui::HelpText("Camera notch", nullptr,
                 "Keeps the interface below the camera notch of MacBooks (and other laptops) when SculptForge fills the "
                 "screen. Automatic asks the system (macOS) or recognises a notched MacBook display (Linux).",
                 "Preferences > Interface");
}

void drawHotkeysSection(App& app) {
    const char* hotkeysPath = "Preferences > Hotkeys"; // (the help footer; its steps are translated)
    char (&filter)[64] = g_hotkeysFilter;
    ImGui::SetNextItemWidth(-FLT_MIN);
    ImGui::InputTextWithHint("##hotkeys_filter", tr(ICON_LC_SEARCH "  Filter"), filter, sizeof filter);
    const std::string f = lower(filter);
    ActionRegistry& reg = app.actions();
    const float s = ImGui::GetFontSize() / 15.0f;
    std::vector<const Action*> list;
    for (const auto& a : reg.all()) {
        if (!a.run || a.id.rfind("cmd.", 0) == 0) continue; // commands: through the command palette
        if (!f.empty() && lower(a.label).find(f) == std::string::npos && lower(a.palette).find(f) == std::string::npos &&
            lower(trAction(a.id, a.label)).find(f) == std::string::npos)
            continue;
        list.push_back(&a);
    }
    std::stable_sort(list.begin(), list.end(), [](const Action* x, const Action* y) {
        return x->palette != y->palette ? x->palette < y->palette : x->label < y->label;
    });
    const float listH = std::min(320.0f * s, float(list.size()) * ImGui::GetFrameHeightWithSpacing() + 8.0f * s);
    if (ImGui::BeginTable("##hotkeys", 2, ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY | ImGuiTableFlags_PadOuterX,
                          ImVec2(0, std::max(listH, 60.0f * s)))) {
        ImGui::TableSetupColumn("action", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableSetupColumn("key", ImGuiTableColumnFlags_WidthFixed, 165.0f * s);
        for (const Action* a : list) {
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted(trAction(a->id, a->label));
            ui::HelpAction(app, a->id.c_str());
            ImGui::TableNextColumn();
            drawShortcutCell(app, *a, s, hotkeysPath);
        }
        ImGui::EndTable();
    }
    if (ImGui::Button(tr(ICON_LC_ROTATE_CCW "  Default shortcuts"), ImVec2(-FLT_MIN, 0))) {
        reg.clearOverrides();
        app.status_ = "Default shortcuts restored";
    }
    ui::HelpText("Default shortcuts", nullptr, "Undo every shortcut change.", "Preferences > Hotkeys");
    app.drawShortcutConflict(); // inside the Preferences popup stack: Esc closes only the box
}

namespace {

// The labels of the other actions that share one of this action's keys, ", " separated ("" for none). Every action's
// answer is worked out once per registry revision (the Hotkeys list asks for hundreds of rows a frame: asking the
// registry per row would be quadratic).
std::string sharedKeyHolders(const ActionRegistry& reg, const Action& a) {
    static unsigned revision = ~0u;
    static Language language = Language::English; // (the names are translated: a language switch rebuilds)
    static std::unordered_map<std::string, std::string> byId;
    if (revision != reg.revision() || language != sf::language()) {
        revision = reg.revision();
        language = sf::language();
        byId.clear();
        std::unordered_map<std::string, std::vector<const Action*>> byKey; // one alternative -> the actions that have it
        for (const Action& x : reg.all()) {
            if (!x.run) continue;
            for (const std::string& alt : shortcutAlternatives(reg.shortcutText(x.id))) byKey[alt].push_back(&x);
        }
        // In the registry's order, each action's alternatives in their order: the same text every frame and run.
        for (const Action& mine : reg.all()) {
            if (!mine.run) continue;
            std::string out;
            std::vector<const Action*> named;
            for (const std::string& alt : shortcutAlternatives(reg.shortcutText(mine.id)))
                for (const Action* other : byKey[alt]) {
                    if (other == &mine || std::find(named.begin(), named.end(), other) != named.end()) continue;
                    named.push_back(other);
                    out += (out.empty() ? "" : ", ") + std::string(trAction(other->id, other->label));
                }
            if (!out.empty()) byId[mine.id] = std::move(out);
        }
    }
    const auto it = byId.find(a.id);
    return it == byId.end() ? std::string() : it->second;
}

} // namespace

// The key button (click, then press the new key), the two-keys button and, once changed, the reset arrow: one action's
// shortcut as the Hotkeys list shows it, in the table column it is called from. A key another action has as well
// (an imported keymap, a style's default meeting an override) shows in the warning colour, and the help names it.
void drawShortcutCell(App& app, const Action& a, float s, const char* path) {
    ActionRegistry& reg = app.actions();
    const std::string chord = reg.shortcutText(a.id);
    const bool capturing = app.capturingShortcut() == a.id;
    const bool sequencing = capturing && app.capturingSequence();
    const std::string text = sequencing ? (app.captureFirstKey().empty() ? std::string(tr("press 2 keys..."))
                                                                         : app.captureFirstKey() + " " + tr("then..."))
                             : capturing ? tr("press a key...") : chord.empty() ? "-" : chord;
    const std::string shared = sharedKeyHolders(reg, a); // the other actions that have one of these keys too
    const bool modified = reg.hasOverride(a.id); // the arrow beside it puts the default back
    if (!shared.empty()) ImGui::PushStyleColor(ImGuiCol_Text, col(ui::color::danger));
    else if (modified) ImGui::PushStyleColor(ImGuiCol_Text, col(ui::color::accent));
    const float tile = ImGui::GetFrameHeight() + 2.0f * s; // each small button beside the key (reset, two keys, controller)
    // The controller tile shows while a controller or the SpaceMouse is plugged in, or this action has a button of its own.
    const std::vector<std::string> padButtons = app.uiPrefs_.controller.buttonsOf(a.id);
    const bool padTile = app.controllerConnected() || !padButtons.empty();
    if (ImGui::Button((text + "##hk." + a.id).c_str(), ImVec2(-(tile * ((modified ? 2.0f : 1.0f) + (padTile ? 1.0f : 0.0f))), 0)))
        app.beginShortcutCapture(a.id);
    if (!shared.empty() || modified) ImGui::PopStyleColor();
    const std::string title = std::string(tr("Shortcut for")) + " " + trAction(a.id, a.label);
    std::string help = chord.find(kThen) != std::string::npos
                           ? "Click, then press the new key. Esc cancels, Backspace clears. Orange: changed from the default; "
                             "the arrow beside it puts the default back. A two-key shortcut (C then V) also works with "
                             "both keys pressed together."
                           : "Click, then press the new key. Esc cancels, Backspace clears. Orange: changed from the default; "
                             "the arrow beside it puts the default back.";
    for (const Chord& c : parseChords(chord))
        if (reg.waitsForSequence(c)) { // this key begins or ends a two-key shortcut: pressed alone it answers late
            help = std::string(tr(help.c_str())) + " " + tr("This key is also part of a two-key shortcut, so pressed alone it runs once the Two-key window is up.");
            break;
        }
    if (!shared.empty()) help = std::string(tr("Also bound to:")) + " " + shared + ". " + help;
    ui::HelpText(title.c_str(), chord.c_str(), help.c_str(), path);
    ImGui::SameLine(0.0f, 2.0f * s);
    const bool sequenceClicked = ImGui::SmallButton(("##hkseq." + a.id).c_str());
    {   // the chevrons drawn over the button, which keeps a plain id (scripts click it by "##hkseq.<action>")
        const ImVec2 lo = ImGui::GetItemRectMin(), hi = ImGui::GetItemRectMax();
        const ImVec2 sz = ImGui::CalcTextSize(ICON_LC_CHEVRONS_RIGHT);
        ImGui::GetWindowDrawList()->AddText(ImVec2((lo.x + hi.x - sz.x) * 0.5f, (lo.y + hi.y - sz.y) * 0.5f),
                                            ImGui::GetColorU32(ImGuiCol_Text), ICON_LC_CHEVRONS_RIGHT);
    }
    if (sequenceClicked) app.beginShortcutCapture(a.id, true);
    ui::HelpText("Two keys in a row", nullptr,
                 "Adds a second shortcut that takes two keys one after the other, like A then S (within the Two-key "
                 "window in Preferences > Input), or both pressed together; or one key twice, like A then A (release it "
                 "between). Each key still works alone if it is bound; it runs when the window is up and the other key "
                 "did not come.",
                 path);
    if (padTile) {
        ImGui::SameLine(0.0f, 2.0f * s);
        const bool capturingPad = capturing && app.capturingController();
        if (!padButtons.empty() || capturingPad) ImGui::PushStyleColor(ImGuiCol_Text, col(ui::color::accent));
        const bool padClicked = ImGui::Button(("##hkpad." + a.id).c_str(), ImVec2(tile - 2.0f * s, 0.0f)); // (wide enough for the icon)
        {   // the gamepad drawn over the button, which keeps a plain id (scripts click it by "##hkpad.<action>")
            const ImVec2 lo = ImGui::GetItemRectMin(), hi = ImGui::GetItemRectMax();
            const ImVec2 sz = ImGui::CalcTextSize(ICON_LC_GAMEPAD_2);
            ImGui::GetWindowDrawList()->AddText(ImVec2((lo.x + hi.x - sz.x) * 0.5f, (lo.y + hi.y - sz.y) * 0.5f),
                                                ImGui::GetColorU32(ImGuiCol_Text), ICON_LC_GAMEPAD_2);
        }
        if (!padButtons.empty() || capturingPad) ImGui::PopStyleColor();
        if (padClicked) app.beginControllerCapture(a.id);
        std::string bound;
        for (const std::string& b : padButtons) bound += (bound.empty() ? "" : ", ") + app.controllerButtonText(b);
        const std::string padTitle = std::string(tr("Controller button")) + (bound.empty() ? "" : ": " + bound);
        ui::HelpText(padTitle.c_str(), nullptr,
                     "Click, then press a button of a game controller (or the SpaceMouse) to run this action with it. Esc "
                     "cancels, Backspace clears. A pie menu on a button works in Clean view too.",
                     path);
    }
    if (modified) {
        ImGui::SameLine(0.0f, 2.0f * s);
        const bool resetClicked = ImGui::SmallButton(("##hkreset." + a.id).c_str());
        {   // the arrow drawn over the button, which keeps a plain id (scripts click it by "##hkreset.<action>")
            const ImVec2 lo = ImGui::GetItemRectMin(), hi = ImGui::GetItemRectMax();
            const ImVec2 sz = ImGui::CalcTextSize(ICON_LC_ROTATE_CCW);
            ImGui::GetWindowDrawList()->AddText(ImVec2((lo.x + hi.x - sz.x) * 0.5f, (lo.y + hi.y - sz.y) * 0.5f),
                                                ImGui::GetColorU32(ImGuiCol_Text), ICON_LC_ROTATE_CCW);
        }
        if (resetClicked) {
            const std::string lost = reg.resetShortcut(a.id);
            app.status_ = std::string(trAction(a.id, a.label)) + ": default " + reg.shortcutText(a.id) +
                          (lost.empty() ? "" : " (was " + lost + ")");
        }
        ui::HelpText("Reset to default", nullptr, "Puts this action's default shortcut back.", path);
    }
}

namespace {

// The drag gesture of one camera move (Preferences > Navigation): a mouse button, then Ctrl / Shift / Alt toggles. Items
// keep plain ids (scripts: "##navdrag.pan", "Ctrl##navmod.pan").
void drawNavDragPicker(App& app, int move, float s, const char* path) {
    NavDrag& d = app.uiPrefs().nav.drag[move];
    const std::string id = kNavMoveIds[move];
    // the combo takes what the three toggles leave (each a frame high plus padding), so the row fits a narrow panel
    const float toggle = ImGui::CalcTextSize(tr("Shift")).x + ImGui::GetStyle().FramePadding.x * 2.0f;
    ImGui::SetNextItemWidth(std::max(56.0f * s, ImGui::GetContentRegionAvail().x - 3.0f * (toggle + 2.0f * s)));
    if (ImGui::BeginCombo(("##navdrag." + id).c_str(), d.set() ? tr(navButtonName(d.button)) : tr("None"))) {
        for (int b = 0; b <= 3; ++b) {
            const char* name = b ? navButtonName(b) : "None";
            if (ImGui::Selectable((std::string(tr(name)) + "##navdrag." + id).c_str(), d.button == b)) d.button = b;
        }
        ImGui::EndCombo();
    }
    ui::HelpText("Drag gesture", nullptr,
                 "The mouse button that drags this camera move, with the keys beside it held: Left needs Ctrl, Shift or Alt "
                 "(a plain left drag sculpts). None: the key style's own gestures. A gesture set here comes first, before "
                 "what the key style does with that button; the warning under the list says what it takes over.",
                 path);
    struct Mod { const char* name; bool* on; } mods[] = {{"Ctrl", &d.ctrl}, {"Shift", &d.shift}, {"Alt", &d.alt}};
    for (const Mod& m : mods) {
        ImGui::SameLine(0.0f, 2.0f * s);
        const bool on = *m.on; // (read once: the click below flips it, and the push and pop must pair)
        if (on) ImGui::PushStyleColor(ImGuiCol_Button, col(ui::color::accent));
        if (ImGui::Button((std::string(tr(m.name)) + "##navmod." + id).c_str())) *m.on = !on;
        if (on) ImGui::PopStyleColor();
        ui::HelpText(m.name, nullptr, "Hold this key with the button for the gesture. Orange: part of the gesture.", path);
    }
}

// A row label in a narrow column: whole when it fits, otherwise ellipsized with the full name as a tooltip (the
// Preferences popup is narrow; "Frame last stroke" was cut at 1440 px, cto 11-24).
void cellLabel(const char* text) {
    const float avail = ImGui::GetContentRegionAvail().x;
    const ImVec2 size = ImGui::CalcTextSize(text);
    ImGui::AlignTextToFramePadding();
    if (size.x <= avail) {
        ImGui::TextUnformatted(text);
        return;
    }
    ImVec2 pos = ImGui::GetCursorScreenPos();
    pos.y += ImGui::GetStyle().FramePadding.y;
    ImGui::RenderTextEllipsis(ImGui::GetWindowDrawList(), pos, ImVec2(pos.x + avail, pos.y + size.y), pos.x + avail, pos.x + avail,
                              text, nullptr, &size);
    ImGui::Dummy(ImVec2(avail, ImGui::GetFrameHeight()));
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", text);
}

} // namespace

// Preferences > Navigation (members on Discord): the camera's bindings in one place. Per move a hold key (any
// key; held, every press on the canvas is that drag) and a drag gesture (button + modifiers), the view keys, the pen's
// side buttons (as Preferences > Tablet), and Navigation defaults. Nothing is set by default: every key style keeps
// its gestures, so this is a choice, never a change.
void drawNavigationSection(App& app) {
    const float s = ImGui::GetFontSize() / 15.0f;
    const char* path = "Preferences > Navigation";
    ActionRegistry& reg = app.actions();
    ImGui::PushStyleColor(ImGuiCol_Text, col(ui::color::textDim));
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextUnformatted(tr("Hold a key and drag with any button or the pen, or drag with a mouse button and Ctrl, Shift or Alt. "
                              "Nothing is set until you choose it: the key style's own gestures stay."));
    ImGui::PopTextWrapPos();
    ImGui::PopStyleColor();
    // Two short tables, one under the other (the Preferences popup is narrow): the hold keys as Hotkeys shows a key,
    // then the drag gestures.
    ImGui::Spacing();
    ImGui::TextDisabled("%s", tr("Hold key"));
    if (ImGui::BeginTable("##nav_moves", 2, ImGuiTableFlags_RowBg | ImGuiTableFlags_PadOuterX)) {
        ImGui::TableSetupColumn("move", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableSetupColumn("key", ImGuiTableColumnFlags_WidthFixed, 165.0f * s);
        for (int i = 0; i < kNavMoves; ++i) {
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            cellLabel(tr(kNavMoveLabels[i]));
            ui::HelpAction(app, kNavHoldActions[i]);
            ImGui::TableNextColumn();
            if (const Action* a = reg.find(kNavHoldActions[i])) drawShortcutCell(app, *a, s, path);
        }
        ImGui::EndTable();
    }
    ImGui::Spacing();
    ImGui::TextDisabled("%s", tr("Drag gesture"));
    if (ImGui::BeginTable("##nav_drags", 2, ImGuiTableFlags_RowBg | ImGuiTableFlags_PadOuterX)) {
        ImGui::TableSetupColumn("move", ImGuiTableColumnFlags_WidthFixed, 52.0f * s);
        ImGui::TableSetupColumn("drag", ImGuiTableColumnFlags_WidthStretch);
        for (int i = 0; i < kNavMoves; ++i) {
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted(tr(kNavMoveLabels[i]));
            ui::HelpAction(app, kNavHoldActions[i]);
            ImGui::TableNextColumn();
            drawNavDragPicker(app, i, s, path);
        }
        ImGui::EndTable();
    }
    for (const std::string& w : app.navWarningLines()) {
        ImGui::PushStyleColor(ImGuiCol_Text, col(ui::color::danger));
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextUnformatted((std::string(ICON_LC_TRIANGLE_ALERT) + "  " + w).c_str());
        ImGui::PopTextWrapPos();
        ImGui::PopStyleColor();
    }
    ImGui::Spacing();
    ImGui::TextDisabled("%s", tr("View keys"));
    static const char* const kViewKeys[] = {"view.frame", "view.frame_selected", "view.frame_last_stroke", "view.reset", "view.fly",
                                            "view.orbit_left", "view.orbit_right", "view.orbit_up", "view.orbit_down",
                                            "view.pan_left", "view.pan_right", "view.pan_up", "view.pan_down",
                                            "view.zoom_in", "view.zoom_out"};
    if (ImGui::BeginTable("##nav_keys", 2, ImGuiTableFlags_RowBg | ImGuiTableFlags_PadOuterX)) {
        ImGui::TableSetupColumn("action", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableSetupColumn("key", ImGuiTableColumnFlags_WidthFixed, 165.0f * s);
        for (const char* id : kViewKeys) {
            const Action* a = reg.find(id);
            if (!a) continue;
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            cellLabel(trAction(a->id, a->label));
            ui::HelpAction(app, a->id.c_str());
            ImGui::TableNextColumn();
            drawShortcutCell(app, *a, s, path);
        }
        ImGui::EndTable();
    }
    ImGui::Spacing();
    ImGui::TextDisabled("%s", tr("Pen buttons"));
    const float width = ImGui::GetContentRegionAvail().x;
    for (int b = 0; b < kPenButtons; ++b) app.drawPenButtonRow(b, path, width);
    ImGui::Spacing();
    if (ImGui::Button(tr("Navigation defaults##nav.defaults"), ImVec2(-FLT_MIN, 0))) app.resetNavigationBindings();
    ui::HelpText("Navigation defaults", nullptr,
                 "The hold keys unbound, no drag gestures, the view keys above back to the key style's defaults, and the "
                 "pen's side buttons as the Tablet defaults. Other shortcuts stay as they are.",
                 path);
    app.drawShortcutConflict(); // inside the Preferences popup stack: Esc closes only the box
}

void drawLibraryBrowserSection(App& app) {
    UiPrefs& p = app.uiPrefs();
    UiLayout& l = app.layout();
    ImGui::Checkbox(tr("Show at startup"), &p.libraryAtStartup);
    ui::HelpText("Show Library at startup", nullptr, "Open Library on the Project tab when SculptForge starts.",
                 "Preferences > Library");
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(tr("Rows"));
    for (int r = 1; r <= 4; ++r) {
        ImGui::SameLine();
        const bool on = l.libraryRows == r;
        if (on) ImGui::PushStyleColor(ImGuiCol_Button, col(ui::color::accent));
        if (ImGui::Button((std::to_string(r) + "##lbrows").c_str(), ImVec2(ImGui::GetFrameHeight() * 1.3f, 0))) l.libraryRows = r;
        if (on) ImGui::PopStyleColor();
        ui::HelpText("Library rows", nullptr, "How many rows of thumbnails the Library strip shows.", "Preferences > Library");
    }
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(tr("Placement"));
    ImGui::SameLine();
    if (ImGui::RadioButton(tr("Top"), !l.libraryBottom)) l.libraryBottom = false;
    ui::HelpText("Library at the top", nullptr, "Library opens along the top edge of the canvas.", "Preferences > Library");
    ImGui::SameLine();
    if (ImGui::RadioButton(tr("Bottom"), l.libraryBottom)) l.libraryBottom = true;
    ui::HelpText("Library at the bottom", nullptr, "Library opens above the bottom shelf.", "Preferences > Library");
    ImGui::TextColored(col(ui::color::textDim), "%s", tr("Library folder"));
    const std::string shown = p.libraryFolder.empty() ? std::string("Documents/SculptForge (default)") : p.libraryFolder;
    if (ImGui::Button((std::string(ICON_LC_FOLDER_OPEN "  ") + shown + "##libfolder").c_str(), ImVec2(-FLT_MIN, 0)))
        sf::dialogs::openFolder(onUiFileChosen, &g_requests[kLibraryFolder], app.window_, nullptr, false);
    ui::HelpText("Library folder", nullptr,
                 "Where your projects, tools, brushes, alphas, images, splats and Snapshots live. Library shows it as User.",
                 "Preferences > Library");
    if (!p.libraryFolder.empty() && ImGui::SmallButton(tr("Use the default folder"))) p.libraryFolder.clear();
}

} // namespace config

namespace config {

looks::Palette classicPalette() {
    return {0x121212, 0x1c1c1c, 0x232323, 0x2c2c2c, 0x393939, 0x505050, 0x8d8d8d, 0xb6b6b6, 0xd8d8d8, 0xf2f2f2, 0xf0882e,
            0xf0882e, 0xe5604a, 0x9ece6a, 0xe0af68, false};
}

void drawLookMiniature(ImDrawList* dl, ImVec2 a, ImVec2 b, const looks::Palette& pal, const char* name, ImFont* font,
                       float s, int layout) {
    auto col = [](unsigned hex) { return theme::u32(theme::rgb(hex)); };
    dl->AddRectFilled(a, b, col(pal.crust));
    const float g = 3.0f * s;
    float top = a.y + g;
    if (layout == 0) { // the palette bar: a row of short words
        for (float x = a.x + g + 2.0f * s; x < b.x - g - 14.0f * s; x += 13.0f * s)
            dl->AddRectFilled(ImVec2(x, top + 2.0f * s), ImVec2(x + 9.0f * s, top + 4.0f * s), col(pal.overlay));
        top += 7.0f * s;
    }
    // The bar (the status bar with its menus, or the top shelf), its accent marking the current tool.
    const float barH = (layout == 0 ? 14.0f : 8.0f) * s;
    dl->AddRectFilled(ImVec2(a.x + g, top), ImVec2(b.x - g, top + barH), col(pal.mantle));
    dl->AddRectFilled(ImVec2(a.x + g + 2.0f * s, top + 2.0f * s), ImVec2(a.x + g + 16.0f * s, top + 6.0f * s), col(pal.accent));
    if (layout >= 0) // the shelf's tiles: one row, or two in the Classic layout
        for (int row = 0; row < (layout == 0 ? 2 : 1); ++row)
            for (float x = a.x + g + 22.0f * s; x < b.x - g - 8.0f * s; x += 9.0f * s)
                dl->AddRectFilled(ImVec2(x, top + 2.0f * s + float(row) * 6.0f * s), ImVec2(x + 6.0f * s, top + 6.0f * s + float(row) * 6.0f * s),
                                  col(pal.surface1));
    top += barH + g;
    dl->AddRectFilled(ImVec2(a.x + g, top), ImVec2(b.x - g - 30.0f * s, b.y - g), col(pal.base));
    dl->AddRectFilled(ImVec2(b.x - g - 26.0f * s, top), ImVec2(b.x - g, b.y - g), col(pal.base));
    dl->AddRectFilled(ImVec2(b.x - g - 22.0f * s, b.y - g - 8.0f * s), ImVec2(b.x - g - 4.0f * s, b.y - g - 4.0f * s), col(pal.accent2));
    if (layout >= 0) { // a sphere in the view, so the colours read around a model
        const ImVec2 c((a.x + b.x - 30.0f * s) * 0.5f, (top + b.y) * 0.5f);
        const float r = std::min(b.x - a.x, b.y - top) * 0.2f;
        dl->AddCircleFilled(c, r, col(0x8a8a8e));
        dl->AddCircleFilled(ImVec2(c.x - r * 0.3f, c.y - r * 0.3f), r * 0.55f, col(0xb0b0b4));
    }
    if (!font) font = ImGui::GetFont();
    // The name fits the tile: smaller (to 60 %) when the tile is narrow (a phone's three across: "Forge Terminal" and "Classic layout" were cut
    // off); still wider than that counts as a clipped label (the UI tests' clipped_labels).
    const float room = (b.x - g - 4.0f * s) - (a.x + g + 6.0f * s);
    const float natural = font->CalcTextSizeA(font->FontSize, FLT_MAX, 0.0f, name).x;
    float px = font->FontSize;
    if (natural > room && natural > 0.0f) {
        px = std::max(font->FontSize * room / natural, font->FontSize * 0.6f);
        if (natural * px / font->FontSize > room + 0.5f) Demo::noteClippedLabel(name);
    }
    // (A name that reaches the accent bar in the corner sits above it instead of under it.)
    const bool overBar = a.x + g + 6.0f * s + natural * px / font->FontSize > b.x - g - 22.0f * s - 2.0f * s;
    dl->AddText(font, px, ImVec2(a.x + g + 6.0f * s, b.y - g - px - (overBar ? 9.0f : 3.0f) * s), col(pal.text), name);
}

} // namespace config

// Preferences > Interface > Look > Custom colours: an accent, a panel and a text colour of your own, in any look and
// either layout. The contrast check names what falls below WCAG AA (text 4.5:1, accent 3:1) and changes nothing.
void App::drawCustomColours() {
    theme::LookSettings& l = uiPrefs_.look;
    looks::CustomColours& c = l.customColours;
    if (ui::Checkbox("Custom colours##look.custom", &l.custom)) lookDirty_ = true;
    ui::HelpText("Custom colours", nullptr,
                 "Your own accent, panel and text colours in place of the look's scheme, in every look and both layouts. "
                 "The other colours (borders, buttons, hovers) are worked out from the panel and the text.",
                 "Preferences > Interface > Look");
    if (!l.custom) return;
    struct Row {
        const char* label;
        const char* id;
        unsigned* value;
    };
    const Row rows[] = {{"Accent", "##custom.accent", &c.accent}, {"Panel", "##custom.panel", &c.panel}, {"Text", "##custom.text", &c.text}};
    for (const Row& r : rows) {
        ImVec4 col = theme::rgb(*r.value);
        if (ImGui::ColorEdit3(r.id, &col.x, ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_NoLabel)) {
            auto byte = [](float v) { return unsigned(std::clamp(v, 0.0f, 1.0f) * 255.0f + 0.5f); };
            *r.value = (byte(col.x) << 16) | (byte(col.y) << 8) | byte(col.z);
            lookDirty_ = true;
        }
        // (An outline, so a swatch the colour of the panel behind it still shows.)
        ImGui::GetWindowDrawList()->AddRect(ImGui::GetItemRectMin(), ImGui::GetItemRectMax(), theme::u32(theme::textDim), 0.0f, 0,
                                            1.0f * uiScale_);
        ImGui::SameLine();
        ImGui::AlignTextToFramePadding();
        ImGui::Text("%s  %s", tr(r.label), looks::toHex(*r.value).c_str());
    }
    const looks::ContrastReport rep = looks::checkContrast(c);
    if (!rep.ok()) {
        ImGui::PushStyleColor(ImGuiCol_Text, theme::ink(theme::Role::Warning));
        if (!rep.textOk) ImGui::TextWrapped("%s", tr("Text on the panel is below WCAG AA (4.5:1): small labels will be hard to read."));
        if (!rep.accentOk) ImGui::TextWrapped("%s", tr("Accent on the panel is below WCAG AA (3:1): the current tool and focus will be hard to see."));
        ImGui::PopStyleColor();
    }
    if (ImGui::SmallButton(tr("Reset colours##look.custom_reset"))) {
        c = looks::CustomColours{};
        lookDirty_ = true;
    }
}

// Preferences > Interface > Look: four looks as swatch cards, the look's own options, and the layout.
void App::drawLookSection() {
    theme::LookSettings& l = uiPrefs_.look;
    const float s = uiScale_;
    tray::GroupLabel(*this, "Look");
    const float spacing = ImGui::GetStyle().ItemSpacing.x;
    const float cardW = std::floor((ImGui::GetContentRegionAvail().x - spacing) * 0.5f), cardH = 46.0f * s;
    for (int i = 0; i < int(looks::LookId::Count); ++i) {
        const looks::LookId id = looks::LookId(i);
        if (id == looks::LookId::Ember) continue; // the 2027 preview's look: Preferences > Experimental
        if (i % 2) ImGui::SameLine();
        looks::Palette pal;
        if (id == looks::LookId::ForgeTerminal) {
            const looks::SchemeInfo* sc = looks::findScheme(l.scheme);
            int n = 0;
            pal = (sc ? sc : looks::schemes(n))->palette;
        } else if (id == looks::LookId::Phosphor) {
            pal = looks::phosphorPalette(l.amber);
        } else if (id == looks::LookId::Blueprint) {
            pal = looks::blueprintPalette();
        } else {
            pal = config::classicPalette();
        }
        const std::string label = std::string(looks::lookName(id)) + "##look." + looks::lookKey(id);
        const bool clicked = ImGui::InvisibleButton(label.c_str(), ImVec2(cardW, cardH));
        const bool hovered = ImGui::IsItemHovered(), current = l.look == i;
        const ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
        ImDrawList* dl = ImGui::GetWindowDrawList();
        const ui::TileLift lift = ui::BeginTileLift(a, b, 0.0f);
        config::drawLookMiniature(dl, a, b, pal, looks::lookName(id), i == int(looks::LookId::Classic) ? fontInterSmall_ : fontMonoSmall_, s);
        dl->AddRect(a, b, theme::u32(current ? theme::accent : hovered ? theme::textDim : theme::tileBorder), 0.0f, 0,
                    current ? 2.0f * s : 1.0f * s);
        ui::EndTileLift(lift, 0.0f);
        ImGui::LogText("%s", looks::lookName(id));
        ui::HelpText(looks::lookName(id), nullptr,
                     i == 0   ? "The original dark grey look with the orange accent."
                     : i == 1 ? "Keyboard-first tiles with gaps and thin borders, monospace labels, a status bar, and the colours "
                                "of a well-known terminal theme (or your desktop theme)."
                     : i == 2 ? "A phosphor screen: green or amber on black, monospace, ASCII rules; optional scanlines on the interface."
                              : "Engineering paper: deep blue, cyan and white line work, grid headers, technical numbers.",
                     "Preferences > Interface > Look");
        if (clicked && !current) {
            l.look = i;
            if (i != 0) setShellLayout(1);
            lookDirty_ = true;
        }
    }
    if (l.look == int(looks::LookId::ForgeTerminal)) {
        int n = 0;
        const looks::SchemeInfo* list = looks::schemes(n);
        const looks::SchemeInfo* cur = looks::findScheme(l.scheme);
        ImGui::BeginDisabled(l.matchOmarchy || l.custom); // (Custom colours replace the scheme)
        ImGui::SetNextItemWidth(-FLT_MIN);
        if (ImGui::BeginCombo("##look_scheme", (std::string(tr("Colours:")) + " " + tr(cur ? cur->name : list[0].name)).c_str())) {
            for (int i = 0; i < n; ++i) {
                const std::string item = std::string(tr(list[i].name)) + "##scheme." + list[i].key;
                if (ImGui::Selectable(item.c_str(), cur == &list[i])) {
                    l.scheme = list[i].key;
                    lookDirty_ = true;
                }
                if (std::string_view(list[i].key) == "monochrome" && ImGui::IsItemHovered())
                    ImGui::SetTooltip("%s", tr("Grey only, no hue: the accent is white. Warnings and deletes keep their red."));
                // Its background and accent as two dots at the right.
                const ImVec2 b = ImGui::GetItemRectMax();
                const float r = 4.0f * s, cy = (ImGui::GetItemRectMin().y + b.y) * 0.5f;
                ImGui::GetWindowDrawList()->AddCircleFilled(ImVec2(b.x - 22.0f * s, cy), r, theme::u32(theme::rgb(list[i].palette.base)));
                ImGui::GetWindowDrawList()->AddCircleFilled(ImVec2(b.x - 10.0f * s, cy), r, theme::u32(theme::rgb(list[i].palette.accent)));
            }
            ImGui::EndCombo();
        }
        ImGui::EndDisabled();
        ui::HelpText("Colours", nullptr, "Forge Terminal's colour scheme, from well-known open-source terminal themes.",
                     "Preferences > Interface > Look");
        // Match my desktop theme: only where there is a theme to match (an Omarchy theme folder, Linux), or to
        // switch it off again once that theme is gone.
        const bool omarchy = !looks::omarchyThemeDir().empty();
        if (omarchy || l.matchOmarchy) {
            if (ui::Checkbox("Match my desktop theme##look.omarchy", &l.matchOmarchy)) lookDirty_ = true;
            if (!ImGui::GetIO().KeyCtrl) ImGui::SetItemTooltip("%s", tr("Uses your Omarchy theme's colours when Omarchy is installed"));
            ui::HelpText("Match my desktop theme", nullptr,
                         "Uses your Omarchy theme's colours when Omarchy is installed (read from its theme folder; SculptForge "
                         "never changes it). After switching themes, toggle this to pick up the new colours.",
                         "Preferences > Interface > Look");
        }
    } else if (l.look == int(looks::LookId::Phosphor)) {
        if (ImGui::RadioButton(tr("Green##phosphor.green"), !l.amber)) {
            l.amber = false;
            lookDirty_ = true;
        }
        ImGui::SameLine();
        if (ImGui::RadioButton(tr("Amber##phosphor.amber"), l.amber)) {
            l.amber = true;
            lookDirty_ = true;
        }
        ImGui::SameLine();
        if (ui::Checkbox("Scanlines & glow##look.effects", &l.effects)) lookDirty_ = true;
        ui::HelpText("Scanlines & glow", nullptr,
                     "Faint scanlines and a glow around the focused panel, on the interface only (never on the 3D view). Off by default.",
                     "Preferences > Interface > Look");
    }
    drawCustomColours();
    if (l.look != int(looks::LookId::Classic)) { // the tiled looks' panel borders (Classic has none to speak of)
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(tr("Outlines"));
        const char* const kOutlines[] = {"Off##look.outlines", "Subtle##look.outlines", "On##look.outlines"};
        for (int i = 0; i < 3; ++i) {
            ImGui::SameLine();
            if (ImGui::RadioButton(tr(kOutlines[i]), l.outlines == i)) {
                l.outlines = i;
                lookDirty_ = true;
            }
            ui::HelpText("Outlines", nullptr,
                         "The borders around the panels in Forge Terminal, Phosphor and Blueprint. Subtle (the default): "
                         "faint, and nothing lights up under the pointer. Off: no borders, the gaps alone separate the "
                         "panels. On: clear borders, the panel under the pointer a faint step lighter.",
                         "Preferences > Interface > Look");
        }
        ImGui::BeginDisabled(l.outlines == 0);
        float opacity = l.outlineOpacity * 100.0f;
        ImGui::SetNextItemWidth(-FLT_MIN);
        if (ui::SliderInside("##look.outline_opacity", &opacity, 0.0f, 100.0f, "Outline opacity %.0f%%")) {
            l.outlineOpacity = std::clamp(opacity / 100.0f, 0.0f, 1.0f);
            lookDirty_ = true;
        }
        ImGui::EndDisabled();
        ui::HelpText("Outline opacity", nullptr,
                     "How strong the panel borders are (0-100%), on top of Outlines: 100% draws them as Subtle or On "
                     "does, lower fades them into the panels (#98). Ctrl+click to type.",
                     "Preferences > Interface > Look");
    }
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(tr("Pop-up colours"));
    ImGui::SameLine();
    if (ImGui::RadioButton(tr("By role##look.popup_colors"), l.rolePopups)) {
        l.rolePopups = true;
        lookDirty_ = true;
    }
    ui::HelpText("Pop-up colours: by role", nullptr,
                 "Pop-ups show what they are with a strip, an edge and an icon in one colour: tips and help blue, the "
                 "welcome and the quick tour teal, What's New orange, warnings amber, deletes red. The default.",
                 "Preferences > Interface > Look");
    ImGui::SameLine();
    if (ImGui::RadioButton(tr("Plain##look.popup_colors"), !l.rolePopups)) {
        l.rolePopups = false;
        lookDirty_ = true;
    }
    ui::HelpText("Pop-up colours: plain", nullptr, "Pop-ups in the panels' own colours, as before 0.12.15.",
                 "Preferences > Interface > Look");
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(tr("Layout"));
    ImGui::SameLine();
    if (ImGui::RadioButton(tr("SculptForge##layout.sculptforge"), uiPrefs_.shellLayout == 1)) {
        setShellLayout(1);
        lookDirty_ = true;
    }
    ui::HelpText("SculptForge layout", nullptr,
                 "Menus by task (File, Edit, Sculpt, Paint, Mesh, View, Render, Help), a status bar and a one-row tool shelf. "
                 "Every palette is a section of one menu, and F3 finds them all.",
                 "Preferences > Interface > Look");
    ImGui::SameLine();
    if (ImGui::RadioButton(tr("Classic##layout.classic"), uiPrefs_.shellLayout == 0)) {
        setShellLayout(0);
        lookDirty_ = true;
    }
    ui::HelpText("Classic layout", nullptr, "The alphabetical palette bar and the two-row top shelf.",
                 "Preferences > Interface > Look");
    tray::GroupLabel(*this, "Interface");
}

} // namespace sf
