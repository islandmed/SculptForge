// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// View controls (#80, #91): X-Ray (the other Parts see-through, next to Solo), the 3D view's resolution scale
// (Preferences > Performance, Render), the light (Material > Light: a direction pad, intensity and ambient) and
// Save Render's size, shape and format. Each change runs a command (light, xray, view_resolution, save_render),
// so scripts and the console see the same thing.
#include "app/App.h"
#include "app/I18n.h"
#include "app/ItemInfo.h"
#include "app/Ui.h"
#include "core/Mesh.h"
#include "core/PathStroke.h"
#include "core/Texture.h"
#include "core/TierConfig.h"
#include "core/VertexPaint.h"
#include "render/CameraViews.h"

#include <IconsLucide.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <iterator>
#include <string>

namespace sf {

namespace {

constexpr const char* kLightPath = "Material > Light";

struct RenderAspect {
    const char* id; // the save_render argument and the action's suffix
    const char* label;
    float ratio; // width / height; 0 = the view's own
};
constexpr RenderAspect kAspects[] = {
    {"view", "View", 0.0f}, {"1:1", "1:1", 1.0f}, {"16:9", "16:9", 16.0f / 9.0f}, {"9:16", "9:16", 9.0f / 16.0f}, {"4:3", "4:3", 4.0f / 3.0f}};
constexpr int kAspectCount = int(sizeof kAspects / sizeof kAspects[0]);
// The longer side in pixels; 0 = twice the view's size (at most 4096), as Save Render always did.
constexpr int kRenderSizes[] = {0, 1080, 1920, 2048, 4096};

std::string aspectActionId(int i) {
    std::string id = kAspects[i].id;
    std::replace(id.begin(), id.end(), ':', 'x');
    return "render.aspect_" + id;
}

} // namespace

void App::registerViewUiCommands() {
    using T = ParamSpec::Type;
    commands_.add({"view_shadows",
                   "Shadows and ambient occlusion in the view (Preferences > Display, Material > Viewport Shading): the key "
                   "light's cast shadows and the darkening of creases and hollows, worked out from the drawn view. "
                   "In the PBR view, and in the Lit Sphere shading with lit_sphere on. Saved with the preferences.",
                   {{"ao", T::String, "on, off or auto (by the hardware tier; the default).", false},
                    {"shadows", T::String, "on, off or auto (by the hardware tier; the default).", false},
                    {"ao_strength", T::Number, "How dark the occlusion gets, 0 to 1 (default 0.8).", false},
                    {"ao_softness", T::Number, "How soft it is, 0 to 1 (default 0.4).", false},
                    {"shadow_softness", T::Number, "How soft the shadows' edges are, 0 to 1 (default 0.35).", false},
                    {"shadow_strength", T::Number, "How dark the shadows get, 0 to 2: 1 (the default) is the light's own share, 2 is black.", false},
                    {"lit_sphere", T::Bool, "Also with Lit Sphere shading (default off).", false}},
                   [this](Document&, const Args& a) -> CommandResult {
                       auto parseMode = [&](const char* key, int& out) {
                           if (!a.contains(key)) return true;
                           const std::string m = argString(a, key);
                           if (m == "on" || m == "true" || m == "1") out = 1;
                           else if (m == "off" || m == "false" || m == "0") out = 0;
                           else if (m == "auto") out = -1;
                           else return false;
                           return true;
                       };
                       UiPrefs& p = uiPrefs_;
                       if (!parseMode("ao", p.viewAo) || !parseMode("shadows", p.viewShadows)) return {false, "ao and shadows are on, off or auto"};
                       p.aoStrength = std::clamp(float(argNumber(a, "ao_strength", p.aoStrength)), 0.0f, 1.0f);
                       p.aoSoftness = std::clamp(float(argNumber(a, "ao_softness", p.aoSoftness)), 0.0f, 1.0f);
                       p.shadowSoftness = std::clamp(float(argNumber(a, "shadow_softness", p.shadowSoftness)), 0.0f, 1.0f);
                       p.shadowStrength = std::clamp(float(argNumber(a, "shadow_strength", p.shadowStrength)), 0.0f, 2.0f);
                       p.viewOcclusionLitSphere = argBool(a, "lit_sphere", p.viewOcclusionLitSphere);
                       applyViewEffects();
                       const RenderSettings& v = renderSettings_;
                       char buf[160];
                       std::snprintf(buf, sizeof buf, "View AO %s, shadows %s%s", v.ambientOcclusion ? "on" : "off",
                                     v.shadows ? "on" : "off", p.viewOcclusionLitSphere ? " (PBR and Lit Sphere)" : " (PBR)");
                       return {true, buf};
                   }});
    commands_.add({"light",
                   "The light of the Lit Sphere and studio shading (#80): turn it from where the material has it, set its "
                   "intensity, and lift the shadows with ambient light. Only changes what the view (and Save Render) "
                   "shows; saved in the project. (The PBR view has its own environment rotation and exposure.)",
                   {{"yaw", T::Number, "Degrees about the view's up axis, + to the right (-180 to 180; default 0).", false},
                    {"pitch", T::Number, "Degrees up (+) or down (-) (-90 to 90; default 0).", false},
                    {"intensity", T::Number, "Brightness, 0 to 3 (default 1).", false},
                    {"ambient", T::Number, "Ambient light that lifts the shadows, 0 to 1 (default 0).", false},
                    {"reset", T::Bool, "Back to the material's own light first.", false}},
                   [this](Document&, const Args& a) -> CommandResult {
                       RenderSettings& v = renderSettings_;
                       if (argBool(a, "reset", false)) {
                           const RenderSettings defaults;
                           v.lightYaw = defaults.lightYaw;
                           v.lightPitch = defaults.lightPitch;
                           v.lightIntensity = defaults.lightIntensity;
                           v.lightAmbient = defaults.lightAmbient;
                       }
                       double yaw = std::fmod(argNumber(a, "yaw", v.lightYaw), 360.0);
                       if (yaw > 180.0) yaw -= 360.0;
                       if (yaw < -180.0) yaw += 360.0;
                       v.lightYaw = float(yaw);
                       v.lightPitch = std::clamp(float(argNumber(a, "pitch", v.lightPitch)), -90.0f, 90.0f);
                       v.lightIntensity = std::clamp(float(argNumber(a, "intensity", v.lightIntensity)), 0.0f, 3.0f);
                       v.lightAmbient = std::clamp(float(argNumber(a, "ambient", v.lightAmbient)), 0.0f, 1.0f);
                       char buf[160];
                       std::snprintf(buf, sizeof buf, "Light: %.0f deg right, %.0f deg up, intensity %.2f, ambient %.2f",
                                     double(v.lightYaw), double(v.lightPitch), double(v.lightIntensity), double(v.lightAmbient));
                       return {true, buf};
                   }});
    commands_.add({"lights",
                   "Added lights (Material > Light > Lights): up to four lights on top of the material's light "
                   "or the PBR environment. A Key, Fill or Rim is a direction (as `light`: it turns with the view); a Point "
                   "or Spot light sits in the scene, at a position the Transform gizmo moves, and reaches as far as its range. "
                   "Each has a colour and intensity. The one with `shadows` on (a Key starts so) casts the "
                   "view's shadows (Shadows & AO). With no light named, the settings go to the last one. Saved in the project.",
                   {{"add", T::String, "key, fill or rim: add a light with that role's starting direction, colour and intensity; "
                                       "point or spot: a light placed up and to the left of the shown model (a spot aimed at it).", false},
                    {"remove", T::String, "The light to remove, 1 to 4 (as listed), or all.", false},
                    {"light", T::Number, "Which light the other arguments set, 1 to 4 (default: the last one).", false},
                    {"yaw", T::Number, "Degrees about the view's up axis, + to the right (-180 to 180).", false},
                    {"pitch", T::Number, "Degrees up (+) or down (-) (-90 to 90).", false},
                    {"color", T::String, "Its colour: a name, #rrggbb or r,g,b (0 to 1).", false},
                    {"intensity", T::Number, "Brightness, 0 to 3.", false},
                    {"shadows", T::Bool, "This light casts the view's shadows (it takes them over from the others).", false},
                    {"position", T::String, "Point or Spot: where it is, x,y,z in scene units.", false},
                    {"range", T::Number, "Point or Spot: how far it reaches, in scene units (no light past it).", false},
                    {"falloff", T::Number, "Point or Spot: 0 even up to its range .. 1 bright near it, fading as a real light does.", false},
                    {"cone", T::Number, "Spot: the cone's full angle, 5 to 170 degrees.", false},
                    {"softness", T::Number, "Spot: how much of the cone its edge fades over, 0 (hard) to 1.", false},
                    {"aim", T::String, "Spot: model (point it at the shown model's centre) or x,y,z (a point to point it at). "
                                       "Its yaw and pitch are then the way back towards it, in scene axes.", false}},
                   [this](Document&, const Args& a) -> CommandResult {
                       std::vector<ViewLight>& lights = renderSettings_.lights;
                       if (a.contains("remove")) {
                           std::string which = argString(a, "remove"); // ("4" typed in a script arrives as a number)
                           if (which.empty() && argNumber(a, "remove", 0.0) > 0.0) which = std::to_string(int(std::lround(argNumber(a, "remove", 0.0))));
                           if (which == "all") lights.clear();
                           else {
                               char* end = nullptr;
                               const long n = std::strtol(which.c_str(), &end, 10);
                               if (end == which.c_str() || *end || n < 1 || size_t(n) > lights.size())
                                   return {false, lights.empty() ? "lights: no light to remove" : "lights: remove is 1 to " + std::to_string(lights.size()) + " or all"};
                               lights.erase(lights.begin() + (n - 1));
                           }
                           lightGizmo_ = -1; // (the indices moved: the gizmo goes back to the Part)
                       }
                       // The shown model's centre and size (a placed light starts around it, a spot aims at it).
                       const auto shown = [this](glm::vec3& centre, float& size) {
                           const AABB b = sceneBounds();
                           centre = b.valid() ? b.center() : camera_.target;
                           size = b.valid() ? std::max(glm::length(b.extent()), 1e-3f) : 2.0f;
                       };
                       if (a.contains("add")) {
                           std::string what = argString(a, "add");
                           for (char& c : what) c = char(std::tolower(static_cast<unsigned char>(c)));
                           ViewLight::Role role = ViewLight::Role::Key;
                           const bool point = what == "point", spot = what == "spot";
                           if (!point && !spot && !parseViewLightRole(what, role))
                               return {false, "lights: add is key, fill, rim, point or spot"};
                           if (int(lights.size()) >= kMaxViewLights) return {false, "lights: four lights at most (remove one first)"};
                           ViewLight l = viewLightPreset(role);
                           if (point || spot) {
                               glm::vec3 centre;
                               float size;
                               shown(centre, size);
                               const glm::mat4 toWorld = glm::inverse(camera_.view());
                               l = placedLightPreset(point ? ViewLight::Kind::Point : ViewLight::Kind::Spot, centre, size,
                                                     glm::vec3(toWorld[0]), glm::vec3(toWorld[1]), glm::vec3(toWorld[2]));
                           }
                           for (const ViewLight& other : lights)
                               if (other.shadows) l.shadows = false; // (the light already casting them keeps them)
                           lights.push_back(l);
                       }
                       const bool sets = a.contains("yaw") || a.contains("pitch") || a.contains("color") || a.contains("intensity") ||
                                         a.contains("shadows") || a.contains("position") || a.contains("range") || a.contains("falloff") ||
                                         a.contains("cone") || a.contains("softness") || a.contains("aim");
                       for (const char* key : {"yaw", "pitch", "intensity", "falloff", "cone", "softness"})
                           if (a.contains(key) && !std::isfinite(argNumber(a, key, 0.0))) return {false, std::string("lights: ") + key + " is a number"};
                       if (sets || a.contains("light")) {
                           if (lights.empty()) return {false, "lights: no light yet (add=key, fill or rim)"};
                           const int n = int(std::lround(argNumber(a, "light", double(lights.size()))));
                           if (n < 1 || size_t(n) > lights.size()) return {false, "lights: light is 1 to " + std::to_string(lights.size())};
                           ViewLight& l = lights[size_t(n - 1)];
                           double yaw = std::fmod(argNumber(a, "yaw", l.yaw), 360.0);
                           if (yaw > 180.0) yaw -= 360.0;
                           if (yaw < -180.0) yaw += 360.0;
                           l.yaw = float(yaw);
                           l.pitch = std::clamp(float(argNumber(a, "pitch", l.pitch)), -90.0f, 90.0f);
                           l.intensity = std::clamp(float(argNumber(a, "intensity", l.intensity)), 0.0f, 3.0f);
                           if (a.contains("color") && !parseColor(argString(a, "color"), l.color))
                               return {false, "lights: unknown colour '" + argString(a, "color") + "' (a name, #rrggbb or r,g,b)"};
                           if (a.contains("shadows")) {
                               l.shadows = argBool(a, "shadows", l.shadows);
                               if (l.shadows)
                                   for (ViewLight& other : lights) other.shadows = &other == &l;
                           }
                           const bool placedArgs = a.contains("position") || a.contains("range") || a.contains("falloff") ||
                                                   a.contains("cone") || a.contains("softness") || a.contains("aim");
                           if (placedArgs && !l.placed())
                               return {false, "lights: position, range, falloff, cone, softness and aim are for a point or spot light"};
                           if ((a.contains("cone") || a.contains("softness") || a.contains("aim")) && l.kind != ViewLight::Kind::Spot)
                               return {false, "lights: cone, softness and aim are for a spot light"};
                           if (a.contains("position")) {
                               glm::vec3 p;
                               if (!parseVec3(argString(a, "position"), p) || !std::isfinite(p.x + p.y + p.z))
                                   return {false, "lights: position is x,y,z"};
                               l.position = p;
                           }
                           if (a.contains("range")) {
                               const double r = argNumber(a, "range", l.range);
                               if (!(r > 0.0) || !std::isfinite(r)) return {false, "lights: range is above 0"};
                               l.range = float(r);
                           }
                           l.falloff = std::clamp(float(argNumber(a, "falloff", l.falloff)), 0.0f, 1.0f);
                           l.cone = std::clamp(float(argNumber(a, "cone", l.cone)), kSpotConeMin, kSpotConeMax);
                           l.softness = std::clamp(float(argNumber(a, "softness", l.softness)), 0.0f, 1.0f);
                           if (a.contains("aim")) {
                               glm::vec3 at;
                               float size;
                               if (argString(a, "aim") == "model") shown(at, size);
                               else if (!parseVec3(argString(a, "aim"), at)) return {false, "lights: aim is model or x,y,z"};
                               if (glm::length(l.position - at) < 1e-6f) return {false, "lights: the spot is at that point already"};
                               const glm::vec2 yp = yawPitchOf(l.position - at);
                               l.yaw = yp.x, l.pitch = yp.y;
                           }
                       }
                       if (lights.empty()) return {true, "Lights: none added"};
                       std::string said = "Lights:";
                       for (size_t i = 0; i < lights.size(); ++i) {
                           const ViewLight& l = lights[i];
                           char buf[192];
                           if (l.placed())
                               std::snprintf(buf, sizeof buf, "%s %zu %s at (%.3g, %.3g, %.3g) range %.3g x%.2f%s", i ? "," : "", i + 1,
                                             viewLightKindName(l.kind), double(l.position.x), double(l.position.y), double(l.position.z),
                                             double(l.range), double(l.intensity), l.shadows ? " shadows" : "");
                           else
                               std::snprintf(buf, sizeof buf, "%s %zu %s (%.0f, %.0f) x%.2f%s", i ? "," : "", i + 1, viewLightRoleName(l.role),
                                             double(l.yaw), double(l.pitch), double(l.intensity), l.shadows ? " shadows" : "");
                           said += buf;
                       }
                       return {true, said};
                   }});
    commands_.add({"lens",
                   "The viewport's lens in millimetres, as on a full-frame camera (24 mm tall frame): 15 to 300, "
                   "short exaggerates perspective, long flattens it. Presets: 24, 35, 50, 85, 135. Saved with the "
                   "project; orthographic views ignore it.",
                   {{"mm", T::Number, "The focal length, 15 to 300 (omit to read the current one).", false}},
                   [this](Document&, const Args& a) -> CommandResult {
                       if (a.contains("mm")) {
                           const double mm = argNumber(a, "mm", 0.0);
                           if (!(mm >= double(kMinFocalMm) && mm <= double(kMaxFocalMm)))
                               return {false, "Lens: 15 to 300 mm"};
                           camera_.fovY = focalToFov(float(mm));
                       }
                       char buf[96];
                       std::snprintf(buf, sizeof buf, "Lens %.0f mm (%.1f deg)", double(fovToFocal(camera_.fovY)),
                                     double(glm::degrees(camera_.fovY)));
                       return {true, buf};
                   }});
    commands_.add({"saved_view",
                   "Saved views (View > Views): remember the current camera under a name, go to a saved view, rename, "
                   "update (to the current camera) or delete one. Saved with the project. Keys 1-9 go to the 1st to 9th "
                   "saved view where the key style leaves them free.",
                   {{"action", T::String, "save (default), go, rename, update or delete.", false},
                    {"name", T::String, "The view's name (save: optional, a free name when empty).", false},
                    {"to", T::String, "rename: the new name.", false}},
                   [this](Document&, const Args& a) -> CommandResult {
                       const std::string action = argString(a, "action", "save"), name = argString(a, "name");
                       if (action == "save") {
                           saveView(name);
                           return {true, status_};
                       }
                       const auto it = std::find_if(savedViews_.begin(), savedViews_.end(),
                                                    [&](const SavedView& v) { return v.name == name; });
                       if (it == savedViews_.end()) return {false, "No saved view named '" + name + "'"};
                       const int index = int(it - savedViews_.begin());
                       if (action == "go") restoreView(index);
                       else if (action == "update") updateView(index);
                       else if (action == "delete") deleteView(index);
                       else if (action == "rename") {
                           if (argString(a, "to").empty()) return {false, "Rename to what? (to=...)"};
                           renameView(index, argString(a, "to"));
                       } else {
                           return {false, "action is save, go, rename, update or delete"};
                       }
                       return {true, status_};
                   }});
    commands_.add({"silhouette",
                   "Silhouette view (View > Silhouette view): a small window with the model as a dark outline on a light "
                   "ground, from the view you work in or from a saved view. Costs nothing while closed.",
                   {{"on", T::Bool, "On or off (default: toggle).", false},
                    {"from", T::String, "A saved view's name to look from, or 'view' (default) to follow the view you work in.", false}},
                   [this](Document&, const Args& a) -> CommandResult {
                       if (a.contains("from")) {
                           const std::string from = argString(a, "from", "view");
                           silhouetteSource_ = -1;
                           if (from != "view") {
                               const auto it = std::find_if(savedViews_.begin(), savedViews_.end(),
                                                            [&](const SavedView& v) { return v.name == from; });
                               if (it == savedViews_.end()) return {false, "No saved view named '" + from + "'"};
                               silhouetteSource_ = int(it - savedViews_.begin());
                           }
                       }
                       showSilhouette_ = argBool(a, "on", a.contains("from") ? true : !showSilhouette_);
                       return {true, showSilhouette_ ? "Silhouette view on" : "Silhouette view off"};
                   }});
    commands_.add({"xray",
                   "X-Ray (#80, #91): draw the other visible Parts see-through so the active Part shows through them "
                   "(with only the active Part shown, it is see-through itself). Only changes the view.",
                   {{"on", T::Bool, "On or off (default: toggle).", false},
                    {"opacity", T::Number, "How solid the see-through Parts look, 0.03 to 1 (default 0.3).", false},
                    {"strength", T::Number, "See-through strength in percent, 0 (solid) to 100 (a faint ghost); default 70. "
                                            "Instead of opacity.", false}},
                   [this](Document&, const Args& a) -> CommandResult {
                       RenderSettings& v = renderSettings_;
                       const bool sets = a.contains("opacity") || a.contains("strength");
                       v.xray = argBool(a, "on", sets ? v.xray : !v.xray);
                       if (a.contains("strength")) v.xrayOpacity = 1.0f - float(argNumber(a, "strength", 70.0)) / 100.0f;
                       else v.xrayOpacity = float(argNumber(a, "opacity", v.xrayOpacity));
                       v.xrayOpacity = std::clamp(v.xrayOpacity, kXrayMinOpacity, 1.0f);
                       return {true, v.xray ? "X-Ray on" : "X-Ray off"};
                   }});
    commands_.add({"view_resolution",
                   "The 3D view's resolution as a share of the window's (#80): 100 (full), 75 or 50. Lower draws a "
                   "quarter to half the pixels and scales the picture up: faster on slow or integrated GPUs. Saved "
                   "with the preferences. Save Render always renders at full resolution.",
                   {{"percent", T::Number, "100, 75 or 50.", true}},
                   [this](Document&, const Args& a) -> CommandResult {
                       const int p = int(std::lround(argNumber(a, "percent", 100.0)));
                       if (p != 100 && p != 75 && p != 50) return {false, "View resolution is 100, 75 or 50 (percent)"};
                       uiPrefs_.viewResolution = p;
                       return {true, "View resolution " + std::to_string(p) + "%"};
                   }});
    commands_.add({"save_render",
                   "Save Render: render the view without the interface to an image in your library (Library > Image), "
                   "or to `path`. Choose the size and the shape: the shape's picture shows at least what the view shows.",
                   {{"size", T::Number, "The longer side in pixels, 256 to 8192 (default: twice the view, at most 4096).", false},
                    {"aspect", T::String, "view (default), 1:1, 16:9, 9:16 or 4:3, or a width / height ratio such as 2.35.", false},
                    {"format", T::String, "png (default) or jpg.", false},
                    {"path", T::String, "Where to write it (default: a new file in <library>/Images).", false}},
                   [this](Document&, const Args& a) -> CommandResult {
                       RenderRequest r;
                       r.size = int(std::lround(argNumber(a, "size", 0.0)));
                       if (r.size != 0 && (r.size < 256 || r.size > 8192)) return {false, "Save Render: size is 256 to 8192 pixels"};
                       const std::string aspect = argString(a, "aspect", "view");
                       bool known = false;
                       for (const RenderAspect& k : kAspects)
                           if (aspect == k.id) {
                               r.aspect = k.ratio;
                               known = true;
                           }
                       if (!known) {
                           char* end = nullptr;
                           const double ratio = std::strtod(aspect.c_str(), &end);
                           if (end == aspect.c_str() || *end || !(ratio >= 0.1 && ratio <= 10.0))
                               return {false, "Save Render: aspect is view, 1:1, 16:9, 9:16, 4:3 or a ratio (0.1 to 10)"};
                           r.aspect = float(ratio);
                       }
                       const std::string format = argString(a, "format", "png");
                       if (format != "png" && format != "jpg" && format != "jpeg") return {false, "Save Render: format is png or jpg"};
                       r.jpg = format != "png";
                       r.path = argString(a, "path");
                       std::string message;
                       const bool ok = saveRender(r, message);
                       return {ok, message};
                   }});

    // View > Show symmetry line (a member's request): the mirror planes drawn on the active Part.
    commands_.add({"symmetry_line",
                   "Show or hide the symmetry line (View > Show symmetry line): a thin line where each Symmetry plane "
                   "(X, Y or Z) cuts the active Part. Off by default; saved with the preferences.",
                   {{"on", T::Bool, "true to show it, false to hide it (default: toggle).", false}},
                   [this](Document&, const Args& a) -> CommandResult {
                       uiPrefs_.showSymmetryLine = argBool(a, "on", !uiPrefs_.showSymmetryLine);
                       return {true, uiPrefs_.showSymmetryLine ? "Symmetry line: shown" : "Symmetry line: hidden"};
                   }});

    // View > Orbit lock (a request from foirgairwolf on Discord): which way a rotation drag turns the view.
    commands_.add({"orbit_lock",
                   "Orbit lock (View > Orbit lock): how a rotation drag turns the view. free: about the screen's axes "
                   "(it can roll over the top); y: a turntable, upright, about the vertical axis; x or z: about that "
                   "world axis only. The axis gizmo shows the lock; saved with the preferences.",
                   {{"axis", T::String, "free, x, y or z.", true}},
                   [this](Document&, const Args& a) -> CommandResult {
                       const int lock = parseOrbitLock(argString(a, "axis"));
                       if (lock < 0) return {false, "orbit_lock: axis is free, x, y or z"};
                       uiPrefs_.orbitLock = lock;
                       static constexpr const char* said[4] = {"Orbit lock: free", "Orbit lock: Y (turntable)",
                                                               "Orbit lock: X axis", "Orbit lock: Z axis"};
                       return {true, said[lock]};
                   }});

    auto add = [this](std::string id, std::string label, const char* icon, std::string description, std::string palette,
                      std::function<void()> run, std::function<bool()> checked, std::string shortcut = "") {
        actions_.add({std::move(id), std::move(label), icon, std::move(description), std::move(palette),
                      std::move(shortcut), "", std::move(run), std::move(checked), nullptr});
    };
    auto lockRun = [this](int lock) { return [this, lock] { runCommand("orbit_lock", {{"axis", std::string(orbitLockName(lock))}}); }; };
    auto lockOn = [this](int lock) { return [this, lock] { return uiPrefs_.orbitLock == lock; }; };
    add("view.orbit_lock_free", "Free", nullptr,
        "Rotation drags turn the view about the screen's axes and can roll it over the top (the "
        "default). Saved with the preferences.",
        "View > Orbit lock", lockRun(0), lockOn(0), "Alt+Shift+F");
    add("view.orbit_lock_y", "Y (turntable)", nullptr,
        "Rotation drags turn the view like a turntable: the model stays upright and turns about its "
        "vertical (Y) axis. Saved with the preferences.",
        "View > Orbit lock", lockRun(1), lockOn(1), "Alt+Shift+Y");
    add("view.orbit_lock_x", "X", nullptr,
        "Rotation drags turn the view about the world X axis only (red): from the front, an up or down drag tips "
        "the model towards you or away. Shift still snaps to a side view; the axis gizmo shows the lock. Saved with "
        "the preferences.",
        "View > Orbit lock", lockRun(2), lockOn(2), "Alt+Shift+X");
    add("view.orbit_lock_z", "Z", nullptr,
        "Rotation drags turn the view about the world Z axis only (blue): from the front, a drag around the middle "
        "turns the model like a wheel. Shift still snaps to a side view; the axis gizmo shows the lock. Saved with "
        "the preferences.",
        "View > Orbit lock", lockRun(3), lockOn(3), "Alt+Shift+Z");
    add("view.xray", "X-Ray", ICON_LC_SCAN, "See through the other Parts to the active one (again: solid). With only the "
        "active Part shown, it is see-through itself (#80, #91).", "Tool > Parts",
        [this] { runCommand("xray"); }, [this] { return renderSettings_.xray; });
    for (int p : {100, 75, 50})
        add("perf.res_" + std::to_string(p), std::to_string(p) + "%", nullptr,
            p == 100 ? "Draw the 3D view at the window's full resolution."
                     : "Draw the 3D view at " + std::to_string(p) + "% of the window's resolution and scale it up: " +
                           (p == 75 ? "about half the pixels" : "a quarter of the pixels") +
                           ", faster on slow GPUs, a little softer. Save Render stays at full resolution.",
            "Preferences > Performance", [this, p] { runCommand("view_resolution", {{"percent", double(p)}}); },
            [this, p] { return uiPrefs_.viewResolution == p; });
    for (int i = 0; i < kAspectCount; ++i)
        add(aspectActionId(i), kAspects[i].label, nullptr,
            i == 0 ? std::string("Save Render keeps the view's own shape.")
                   : std::string("Save Render makes a ") + kAspects[i].label + " picture.",
            "Material", [this, i] { renderAspect_ = i; }, [this, i] { return renderAspect_ == i; });
    add("render.format_png", "PNG", nullptr, "Save Render writes a PNG (lossless).", "Material", [this] { renderJpg_ = false; },
        [this] { return !renderJpg_; });
    add("render.format_jpg", "JPG", nullptr, "Save Render writes a JPG (smaller files, for sharing).", "Material",
        [this] { renderJpg_ = true; }, [this] { return renderJpg_; });
}

void App::saveRenderChoice(int& size, float& aspect) const {
    size = kRenderSizes[std::clamp(renderSize_, 0, int(std::size(kRenderSizes)) - 1)];
    aspect = kAspects[std::clamp(renderAspect_, 0, kAspectCount - 1)].ratio;
}

void App::runSaveRender() {
    Args a{{"aspect", std::string(kAspects[std::clamp(renderAspect_, 0, kAspectCount - 1)].id)},
           {"format", std::string(renderJpg_ ? "jpg" : "png")}};
    const int size = kRenderSizes[std::clamp(renderSize_, 0, int(std::size(kRenderSizes)) - 1)];
    if (size) a["size"] = double(size);
    runCommand("save_render", a);
}

// Material: Save Render with its size, shape and format.
void App::applyViewEffects() {
    // A Lighting presets preview shows only while its list is drawn: when the panel stops being drawn with the list open
    // (Escape closed the palette, a window changed) the look it replaced comes back here (PanelLighting.cpp).
    if (lightingPreview_ && ImGui::GetFrameCount() > lightingPreviewSeen_) {
        const LightingPreset back = *lightingPreview_;
        lightingPreview_.reset();
        lightingPreviewName_.clear();
        applyLighting(back); // (its own applyViewEffects finds no preview)
        return;
    }
    const TierConfig tier = currentTierConfig();
    if (!perTriangleNoted_ && !Renderer::perTriangleViews() &&
        (renderSettings_.showFaceGroups || (renderSettings_.showTexture && hasTexture(doc_.mesh)))) {
        perTriangleNoted_ = true;
        status_ = tr("Face group colours and textures are not shown with this device's graphics (OpenGL ES 3.0) yet.");
    }
#ifdef SF_GLES
    const bool headroom = false; // (phones and tablets: off unless chosen)
#else
    const bool headroom = tier.hwTier >= HwTier::Standard;
#endif
    RenderSettings& v = renderSettings_;
    v.ambientOcclusion = uiPrefs_.viewAo < 0 ? headroom : uiPrefs_.viewAo == 1;
    v.shadows = uiPrefs_.viewShadows < 0 ? headroom : uiPrefs_.viewShadows == 1;
    v.aoStrength = uiPrefs_.aoStrength;
    v.aoSoftness = uiPrefs_.aoSoftness;
    v.shadowSoftness = uiPrefs_.shadowSoftness;
    v.shadowStrength = uiPrefs_.shadowStrength;
    v.occlusionInLitSphere = uiPrefs_.viewOcclusionLitSphere;
    // While the view moves or a stroke runs: off where they would cost the frame, back when it is still.
    const bool busy = perf_.movingNow || doc_.sculptor.strokeActive() || strokeFinishing_;
    const double now = ImGui::GetTime();
    if (!busy) {
        viewEffectsDropped_ = false;
        viewEffectsBusyFrames_ = 0;
    } else {
        const double ms = (now - viewEffectsBusyAt_) * 1000.0;
        if (viewEffectsBusyFrames_ > 0) viewEffectsBusyMs_ = viewEffectsBusyFrames_ == 1 ? ms : 0.7 * viewEffectsBusyMs_ + 0.3 * ms;
        viewEffectsBusyAt_ = now;
        ++viewEffectsBusyFrames_;
        const double budgetMs = 1250.0 / double(std::clamp(tier.targetHz, 30, 60));
        if (tier.hwTier == HwTier::Floor || turbo_ || (viewEffectsBusyFrames_ > 4 && viewEffectsBusyMs_ > budgetMs))
            viewEffectsDropped_ = true;
    }
    if (viewEffectsDropped_) v.ambientOcclusion = v.shadows = false;
}

void App::drawViewEffectsControls(const char* idSuffix) {
    const char* path = "Preferences > Display";
    UiPrefs& p = uiPrefs_;
    auto mode = [&](const char* label, const char* key, int value, const char* help) {
        ImGui::SetNextItemWidth(-1);
        const char* names[] = {tr("Auto"), tr("Off"), tr("On")};
        const std::string preview = std::string(tr(label)) + ": " + names[value + 1];
        if (ImGui::BeginCombo(("##" + std::string(key) + idSuffix).c_str(), preview.c_str())) {
            for (int i = -1; i <= 1; ++i)
                if (ImGui::Selectable(names[i + 1], value == i))
                    runCommand("view_shadows", {{key, std::string(i < 0 ? "auto" : i ? "on" : "off")}});
            ImGui::EndCombo();
        }
        ui::HelpText(label, nullptr, help, path);
    };
    auto slider = [&](const char* label, const char* key, float* value, const char* fmt, const char* help, float hi = 1.0f) {
        ImGui::SetNextItemWidth(-1);
        ImGui::SliderFloat((std::string("##") + key + idSuffix).c_str(), value, 0.0f, hi, tr(fmt));
        if (ImGui::IsItemDeactivatedAfterEdit()) runCommand("view_shadows", {{key, double(*value)}});
        else if (ImGui::IsItemActive()) applyViewEffects(); // (live while dragging)
        ui::HelpText(label, nullptr, help, path);
    };
    ImGui::TextDisabled("%s", tr("Shadows & AO"));
    mode("Shadows", "shadows", p.viewShadows,
         "Shadows cast by the key light: the nose on the cheek, the brow over the eyes. Auto: on when the graphics card "
         "has room for them (Standard tier and up). They step aside while you orbit or sculpt if the frame needs it.");
    if (renderSettings_.shadows || p.viewShadows == 1) {
        slider("Shadow strength", "shadow_strength", &p.shadowStrength, "Shadow strength %.2f",
               "How dark the shadows get: 1 is the light's own share, towards 2 they deepen to black.", 2.0f);
        slider("Shadow softness", "shadow_softness", &p.shadowSoftness, "Shadow softness %.2f", "How soft the shadows' edges are.");
    }
    mode("Ambient occlusion", "ao", p.viewAo,
         "Creases and hollows darken where the light around the model can't reach. Auto: on when the graphics card has "
         "room for it (Standard tier and up).");
    if (renderSettings_.ambientOcclusion || p.viewAo == 1) {
        slider("AO strength", "ao_strength", &p.aoStrength, "AO strength %.2f", "How dark the occlusion gets.");
        slider("AO softness", "ao_softness", &p.aoSoftness, "AO softness %.2f", "How soft and wide the occlusion looks.");
    }
    bool lit = p.viewOcclusionLitSphere;
    if (ui::Checkbox((std::string(tr("With Lit Sphere shading")) + "##occlit" + idSuffix).c_str(), &lit))
        runCommand("view_shadows", {{"lit_sphere", lit}});
    ui::HelpText("With Lit Sphere shading", nullptr,
                 "Shadows and ambient occlusion with the Lit Sphere and studio shading too, not only in the PBR view.", path);
}

void App::drawSaveRenderControls() {
    ui::ActionButton(*this, "render.save_image", ImVec2(-1, 0), ui::Look::IconLabel);
    const int count = int(std::size(kRenderSizes));
    renderSize_ = std::clamp(renderSize_, 0, count - 1);
    auto sizeLabel = [](int s) { return s == 0 ? std::string("View x2") : std::to_string(s) + " px"; };
    ImGui::SetNextItemWidth(-1);
    if (ImGui::BeginCombo("##rendersize", (std::string(tr("Size")) + ": " + sizeLabel(kRenderSizes[renderSize_])).c_str())) {
        for (int i = 0; i < count; ++i)
            if (ImGui::Selectable(sizeLabel(kRenderSizes[i]).c_str(), i == renderSize_)) renderSize_ = i;
        ImGui::EndCombo();
    }
    ui::HelpText("Size", nullptr,
                 "Save Render's longer side: twice the view (at most 4096 pixels), or 1080, 1920, 2048 or 4096 pixels.",
                 "Material");
    ui::Segmented(*this, {"render.aspect_view", "render.aspect_1x1", "render.aspect_16x9"});
    ui::Segmented(*this, {"render.aspect_9x16", "render.aspect_4x3", "render.format_png", "render.format_jpg"});
}

namespace {

// The light pad: a ball lit from the light's direction, the light as a dot on it; dragging on it turns the light.
// `enabled` false draws it only. Returns true on the frame the drag ends (the caller runs its command then);
// `reset` is set on a double-click.
bool lightPad(const char* id, float side, float scale, bool enabled, float& yaw, float& pitch, bool& reset) {
    const ImVec2 p0 = ImGui::GetCursorScreenPos();
    ImGui::InvisibleButton(id, ImVec2(side, side));
    ui::MarkDragWidget(); // (a drag: never a long press)
    const bool held = ImGui::IsItemActive() && enabled;
    const ImVec2 c(p0.x + side * 0.5f, p0.y + side * 0.5f);
    const float r = side * 0.5f - 2.0f * scale;
    if (held) {
        const ImVec2 m = ImGui::GetIO().MousePos;
        float x = (m.x - c.x) / r, y = (c.y - m.y) / r;
        const float len = std::sqrt(x * x + y * y);
        float z = 1.0f;
        if (len <= 1.0f) { // on the ball: the front half
            z = std::sqrt(std::max(0.0f, 1.0f - x * x - y * y));
        } else { // past the edge: round the back (a rim light), back towards the far pole as the pointer goes on
            const float t = std::clamp(2.0f - len, 0.0f, 1.0f) / len;
            x *= t;
            y *= t;
            z = -std::sqrt(std::max(0.0f, 1.0f - x * x - y * y));
        }
        yaw = glm::degrees(std::atan2(x, z));
        pitch = glm::degrees(std::asin(std::clamp(y, -1.0f, 1.0f)));
    }
    const bool done = ImGui::IsItemDeactivated() && enabled;
    reset = enabled && ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left);
    // The ball lit from the light's direction (a few soft discs towards the light), and the light's dot.
    const glm::vec3 dir = viewLightDirection(yaw, pitch);
    const ImVec2 dot(c.x + dir.x * r, c.y - dir.y * r);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddCircleFilled(c, r, IM_COL32(38, 38, 42, 255), 48);
    constexpr int kSteps = 10;
    for (int i = 1; i <= kSteps; ++i) {
        const float t = float(i) / float(kSteps);
        const float lift = dir.z < 0.0f ? 0.4f : 1.0f; // a light behind the model leaves it mostly dark
        const ImVec2 ci(c.x + (dot.x - c.x) * t * 0.7f, c.y + (dot.y - c.y) * t * 0.7f);
        const int g = int(44.0f + (205.0f - 44.0f) * t * t * lift);
        dl->AddCircleFilled(ci, r * (1.0f - 0.9f * t), IM_COL32(g, g, g + 4, 255), 40);
    }
    dl->AddCircle(c, r, IM_COL32(90, 90, 96, 255), 48, 1.0f * scale);
    const ImU32 sun = held || ImGui::IsItemHovered() ? ui::color::accentHover : ui::color::accent;
    if (dir.z < 0.0f) { // behind the model: a ring, not a disc
        dl->AddCircle(dot, 4.0f * scale, sun, 16, 1.5f * scale);
    } else {
        dl->AddCircleFilled(dot, 4.0f * scale, sun, 16);
        dl->AddCircle(dot, 4.0f * scale, IM_COL32(20, 20, 20, 255), 16, 1.0f * scale);
    }
    return done;
}

} // namespace

// Material > Light: a pad to drag the light around the model, its intensity and ambient light; under it the added
// lights (up to four: Key, Fill, Rim), each with its own pad, colour and intensity, in every shading.
void App::drawLightControls() {
    RenderSettings& v = renderSettings_;
    ImGui::Spacing();
    ImGui::TextDisabled("%s", tr("Light"));
    ImGui::BeginDisabled(v.pbr());
    const float s = uiScale_;
    const float side = std::floor(std::min(ImGui::GetFrameHeightWithSpacing() * 3.0f - ImGui::GetStyle().ItemSpacing.y,
                                           ImGui::GetContentRegionAvail().x * 0.4f));
    bool reset = false;
    if (lightPad("##lightpad", side, s, !v.pbr(), v.lightYaw, v.lightPitch, reset))
        runCommand("light", {{"yaw", double(v.lightYaw)}, {"pitch", double(v.lightPitch)}});
    if (reset) runCommand("light", {{"yaw", 0.0}, {"pitch", 0.0}});
    ui::HelpText("Light direction", nullptr,
                 "Drag on the ball to move the light around the model (the dot is the light; past the edge it goes round "
                 "the back and shows as a ring); double-click puts it back where the material has it. Lit Sphere and "
                 "studio shading.",
                 kLightPath);
    ImGui::SameLine();
    ImGui::BeginGroup();
    auto slider = [&](const char* id, const char* key, float* value, float lo, float hi, const char* fmt, const char* title,
                      const char* help) {
        ImGui::SetNextItemWidth(-1);
        ui::SliderInside(id, value, lo, hi, fmt);
        if (ImGui::IsItemDeactivatedAfterEdit()) runCommand("light", {{key, double(*value)}});
        ui::HelpText(title, nullptr, help, kLightPath);
    };
    slider("##lightintensity", "intensity", &v.lightIntensity, 0.0f, 2.0f, tr("Intensity %.2f"), "Intensity",
           "How bright the light is: 1 is the material as made.");
    slider("##lightambient", "ambient", &v.lightAmbient, 0.0f, 1.0f, tr("Ambient %.2f"), "Ambient",
           "Even light from everywhere that lifts the shadows, so the dark side still reads.");
    if (ImGui::Button(tr("Reset##light"), ImVec2(-1, 0))) runCommand("light", {{"reset", true}});
    ui::HelpText("Reset", nullptr, "The material's own light again: direction, intensity and no ambient.", kLightPath);
    ImGui::EndGroup();
    ImGui::EndDisabled();
    if (v.pbr()) ImGui::TextDisabled("%s", tr("PBR: Viewport Shading's rotation and exposure"));
    drawAddedLightControls();
}

// Material > Light > Lights: the added lights. Each row: its pad (a placed light: its Move button), its role,
// colour and intensity, and a remove button; a placed light's range and falloff (a Spot's cone, softness and aim)
// under it; then Add Key / Fill / Rim and Point / Spot (gone at four). Every change runs `lights`.
void App::drawAddedLightControls() {
    constexpr const char* kPath = "Material > Light > Lights";
    std::vector<ViewLight>& lights = renderSettings_.lights;
    lightsUiFrame_ = ImGui::GetFrameCount(); // (the placed lights' markers show while these do)
    const float s = uiScale_;
    const float side = std::floor(std::min(ImGui::GetFrameHeightWithSpacing() * 2.0f - ImGui::GetStyle().ItemSpacing.y,
                                           ImGui::GetContentRegionAvail().x * 0.3f));
    ImGui::Spacing();
    ImGui::TextDisabled("%s", tr("Lights"));
    ui::HelpText("Lights", nullptr,
                 "Up to four lights of your own on top of the material's light or the PBR environment: a Key (the main "
                 "light; it starts with the view's shadows), a Fill (soft, from the other side) and a Rim (from behind, "
                 "along the edges) turn with the view; a Point (a bulb) and a Spot (a cone) sit in the scene where you "
                 "place them with the Transform gizmo and reach as far as their range. Each has a colour, an intensity "
                 "and a Shadows tick (one light casts them). Together they add one light's worth of exposure: a second "
                 "light shares it with the first instead of piling on, up to the strongest light's own intensity. Saved "
                 "in the project.",
                 kPath);
    int removeAt = -1;
    for (size_t i = 0; i < lights.size(); ++i) {
        ViewLight& l = lights[i];
        ImGui::PushID(int(i));
        if (l.placed()) { // its Move button: the Transform gizmo on it (again: back to the Part)
            const bool on = lightGizmoOn() && lightGizmo_ == int(i);
            if (on) ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_ButtonActive));
            if (ui::GlyphButton("##place", ICON_LC_MOVE_3D, ImVec2(side, side))) putGizmoOnLight(on ? -1 : int(i));
            if (on) ImGui::PopStyleColor();
            ui::HelpText("Move light", nullptr,
                         "Put the Transform gizmo on this light: drag its arrows to move it in the scene (a Spot's rings aim "
                         "it, its balls scale its range). With the gizmo on, a click on a light's dot picks that light. "
                         "Click again, or Q, to go back to the Part.",
                         kPath);
        } else {
            bool reset = false;
            if (lightPad("##pad", side, s, true, l.yaw, l.pitch, reset))
                runCommand("lights", {{"light", double(i + 1)}, {"yaw", double(l.yaw)}, {"pitch", double(l.pitch)}});
            if (reset) {
                const ViewLight preset = viewLightPreset(l.role);
                runCommand("lights", {{"light", double(i + 1)}, {"yaw", double(preset.yaw)}, {"pitch", double(preset.pitch)}});
            }
            ui::HelpText("Light direction", nullptr,
                         "Drag on the ball to move this light around the model (the dot is the light; past the edge it goes round "
                         "the back and shows as a ring); double-click puts it back where its role starts.",
                         kPath);
        }
        ImGui::SameLine();
        ImGui::BeginGroup();
        glm::vec3 srgb = linearToSrgb(l.color);
        if (ImGui::ColorEdit3("##colour", &srgb.x, ImGuiColorEditFlags_NoInputs)) l.color = srgbToLinear(glm::clamp(srgb, 0.0f, 1.0f));
        if (ImGui::IsItemDeactivatedAfterEdit()) {
            char buf[48];
            std::snprintf(buf, sizeof buf, "%.4f,%.4f,%.4f", double(srgb.x), double(srgb.y), double(srgb.z));
            runCommand("lights", {{"light", double(i + 1)}, {"color", std::string(buf)}});
        }
        ui::HelpText("Colour", nullptr, "The light's colour: warm for a key, cool for a fill, white for a rim.", kPath);
        ImGui::SameLine();
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(tr(l.kind == ViewLight::Kind::Point ? "Point light"
                                  : l.kind == ViewLight::Kind::Spot ? "Spot light"
                                  : l.role == ViewLight::Role::Fill ? "Fill light"
                                  : l.role == ViewLight::Role::Rim  ? "Rim light"
                                                                    : "Key light"));
        ImGui::SameLine();
        bool shadows = l.shadows;
        if (ui::Checkbox((std::string(tr("Shadows")) + "##castshadows").c_str(), &shadows))
            runCommand("lights", {{"light", double(i + 1)}, {"shadows", shadows}});
        ui::HelpText("Shadows", nullptr,
                     "The view's cast shadows come from this light (Shadows & AO on). One light at most casts them: ticking it "
                     "here takes them over; with none ticked they come from the material's light or the environment, as before.",
                     kPath);
        ImGui::SameLine();
        if (ui::GlyphButton("##remove", ICON_LC_X, ImVec2(ImGui::GetFrameHeight(), 0))) removeAt = int(i);
        ui::HelpText("Remove", nullptr, "Take this light away.", kPath);
        ImGui::SetNextItemWidth(-1);
        ui::SliderInside("##intensity", &l.intensity, 0.0f, 3.0f, tr("Intensity %.2f"));
        if (ImGui::IsItemDeactivatedAfterEdit()) runCommand("lights", {{"light", double(i + 1)}, {"intensity", double(l.intensity)}});
        ui::HelpText("Intensity", nullptr,
                     "How bright this light is. With several lights, the brightest one's intensity is the total they share.", kPath);
        ImGui::EndGroup();
        if (l.placed()) drawPlacedLightControls(int(i));
        ImGui::PopID();
    }
    if (removeAt >= 0) runCommand("lights", {{"remove", std::to_string(removeAt + 1)}});
    const bool full = int(lights.size()) >= kMaxViewLights;
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(tr("Add"));
    ImGui::SameLine();
    const float w = (ImGui::GetContentRegionAvail().x - 2.0f * ImGui::GetStyle().ItemSpacing.x) / 3.0f;
    struct Add { const char* label; const char* title; const char* role; const char* help; };
    static constexpr Add kAdds[] = {
        {"Key light##lights.add_key", "Key light", "key", "Add a key light: warm, from the upper left in front; it casts the view's shadows."},
        {"Fill light##lights.add_fill", "Fill light", "fill", "Add a fill light: cool and soft, from the right, to lift the dark side."},
        {"Rim light##lights.add_rim", "Rim light", "rim", "Add a rim light: from behind and above, along the silhouette."}};
    ImGui::BeginDisabled(full);
    for (int k = 0; k < 3; ++k) {
        if (k) ImGui::SameLine();
        if (ImGui::Button(tr(kAdds[k].label), ImVec2(w, 0))) runCommand("lights", {{"add", std::string(kAdds[k].role)}});
        ui::HelpText(kAdds[k].title, nullptr, full ? "Four lights at most: remove one to add another." : kAdds[k].help, kPath);
    }
    // The placed ones, under the Key and Fill buttons.
    static constexpr Add kPlaced[] = {
        {"Point light##lights.add_point", "Point light", "point",
         "Add a point light: a warm bulb up and to the left of the model that shines every way and fades with distance. "
         "Move it with the Transform gizmo; inside a hollow or see-through Part it lights the inside."},
        {"Spot light##lights.add_spot", "Spot light", "spot",
         "Add a spot light: a cone of light from up and to the left, aimed at the model. Move it with the Transform gizmo, "
         "aim it with its rings or Aim at the model."}};
    ImGui::Dummy(ImVec2(ImGui::CalcTextSize(tr("Add")).x, 0.0f));
    for (int k = 0; k < 2; ++k) {
        ImGui::SameLine();
        if (ImGui::Button(tr(kPlaced[k].label), ImVec2(w, 0))) runCommand("lights", {{"add", std::string(kPlaced[k].role)}});
        ui::HelpText(kPlaced[k].title, nullptr, full ? "Four lights at most: remove one to add another." : kPlaced[k].help, kPath);
    }
    ImGui::EndDisabled();
}

// A placed light's own controls, under its row: Range and Falloff; a Spot's Cone, Softness and Aim at the model.
void App::drawPlacedLightControls(int index) {
    constexpr const char* kPath = "Material > Light > Lights";
    ViewLight& l = renderSettings_.lights[size_t(index)];
    const double n = double(index + 1);
    // Range in scene units, on a scale that goes with the shown model's size (a slider's ends; typed values can be past them).
    const AABB shown = sceneBounds();
    const float size = shown.valid() ? std::max(glm::length(shown.extent()), 1e-3f) : 2.0f;
    ImGui::SetNextItemWidth(-1);
    ui::SliderInside("##range", &l.range, size * 0.05f, size * 8.0f, tr("Range %.3g"), ImGuiSliderFlags_Logarithmic);
    l.range = std::max(l.range, 1e-4f);
    if (ImGui::IsItemDeactivatedAfterEdit()) runCommand("lights", {{"light", n}, {"range", double(l.range)}});
    ui::HelpText("Range", nullptr,
                 "How far this light reaches, in scene units: nothing past it is lit. The gizmo's balls scale it too.", kPath);
    ImGui::SetNextItemWidth(-1);
    ui::SliderInside("##falloff", &l.falloff, 0.0f, 1.0f, tr("Falloff %.2f"));
    if (ImGui::IsItemDeactivatedAfterEdit()) runCommand("lights", {{"light", n}, {"falloff", double(l.falloff)}});
    ui::HelpText("Falloff", nullptr,
                 "How the light fades on its way out: 0 stays even almost to the edge of its range, 1 is bright close to it "
                 "and fades as a real bulb does.",
                 kPath);
    if (l.kind != ViewLight::Kind::Spot) return;
    ImGui::SetNextItemWidth(-1);
    ui::SliderInside("##cone", &l.cone, kSpotConeMin, kSpotConeMax, tr("Cone %.0f deg"));
    if (ImGui::IsItemDeactivatedAfterEdit()) runCommand("lights", {{"light", n}, {"cone", double(l.cone)}});
    ui::HelpText("Cone", nullptr, "How wide the spot's cone of light is, edge to edge, in degrees.", kPath);
    ImGui::SetNextItemWidth(-1);
    ui::SliderInside("##softness", &l.softness, 0.0f, 1.0f, tr("Softness %.2f"));
    if (ImGui::IsItemDeactivatedAfterEdit()) runCommand("lights", {{"light", n}, {"softness", double(l.softness)}});
    ui::HelpText("Softness", nullptr, "How soft the cone's edge is: 0 a hard circle of light, 1 fading all the way from its centre.",
                 kPath);
    if (ImGui::Button(tr("Aim at the model##lights.aim"), ImVec2(-1, 0))) runCommand("lights", {{"light", n}, {"aim", std::string("model")}});
    ui::HelpText("Aim at the model", nullptr, "Point this spot at the middle of the shown model.", kPath);
}

// Ctrl+Z / Ctrl+Y on a light's removal (App::runCommand asks first): the lights go back (or away again) as they were, with every
// setting. Only while the Part's history is where the removal left it, so a stroke made after it is undone before it (same order as the steps).
bool App::lightsUndoAvailable(bool redo) const {
    const auto& from = redo ? lightRedo_ : lightUndo_;
    return !from.empty() && from.back().top == doc_.undo.topSeq() && from.back().part == doc_.activePartInfo().id;
}

bool App::lightsUndoRedo(bool redo) {
    auto& from = redo ? lightRedo_ : lightUndo_;
    auto& to = redo ? lightUndo_ : lightRedo_;
    if (!lightsUndoAvailable(redo)) return false;
    const LightRemoval st = from.back();
    from.pop_back();
    to.push_back(st);
    renderSettings_.lights = redo ? st.after : st.before;
    lightGizmo_ = -1; // (the indices moved)
    status_ = redo ? "Redone: light removed" : "Undone: light put back";
    lastCommandOk_ = true;
    return true;
}

} // namespace sf
