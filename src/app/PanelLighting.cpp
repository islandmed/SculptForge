// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Lighting presets (Material > Viewport Shading > Lighting presets): the viewport's whole lit look (shading, environment,
// exposure, tone map, material values, shadows, AO, the Lit Sphere and every light) as one value, core/LightingPreset.h.
// Ours ship built in (Studio clay); a member saves their own under a name (kept in the preferences), exports them as a small
// text file and shares them. One command, `lighting_preset`, does all of it for scripts and the assistant; the panel only
// runs it. Hovering or arrowing through the list shows a preset before it is picked; Reset goes back to the look you had.
#include "app/App.h"
#include "app/I18n.h"
#include "app/Ui.h"
#include "core/LightingPreset.h"
#include "core/LitSphere.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <sstream>

namespace sf {

namespace {

constexpr size_t kLightingTextMax = size_t(1) << 20; // the inline json argument, as the file (core/LightingPreset.cpp)

std::string lowerCase(std::string s) {
    for (char& c : s) c = char(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

bool hasJsonExtension(const std::string& path) {
    return path.size() > 5 && lowerCase(path.substr(path.size() - 5)) == ".json";
}

std::string lowerRole(ViewLight::Role r) { return lowerCase(viewLightRoleName(r)); }

} // namespace

LightingPreset App::currentLighting() const {
    const RenderSettings& v = renderSettings_;
    const UiPrefs& p = uiPrefs_;
    LightingPreset c;
    c.pbr = v.pbr();
    c.environment = environments()[size_t(std::clamp(v.environment, 0, environmentCount() - 1))].id;
    c.rotation = v.environmentRotation;
    c.exposure = v.exposure;
    c.environmentFixedToView = v.environmentFixedToView;
    c.toneMap = v.toneMap;
    c.background = v.environmentBackground;
    c.backgroundBlur = v.backgroundBlur;
    c.roughness = v.pbrRoughness;
    c.metallic = v.pbrMetallic;
    c.cavity = v.pbrCavity;
    c.shadows = p.viewShadows;
    c.ao = p.viewAo;
    c.shadowStrength = p.shadowStrength;
    c.shadowSoftness = p.shadowSoftness;
    c.aoStrength = p.aoStrength;
    c.aoSoftness = p.aoSoftness;
    c.occlusionInLitSphere = p.viewOcclusionLitSphere;
    c.litsphere = v.litsphere < 0 ? std::string() : std::string(litsphereName(v.litsphere));
    c.lightYaw = v.lightYaw;
    c.lightPitch = v.lightPitch;
    c.lightIntensity = v.lightIntensity;
    c.lightAmbient = v.lightAmbient;
    for (const ViewLight& l : v.lights) {
        LightingLight o;
        o.role = lowerRole(l.role);
        o.yaw = l.yaw;
        o.pitch = l.pitch;
        const glm::vec3 srgb = linearToSrgb(l.color);
        o.color[0] = srgb.x;
        o.color[1] = srgb.y;
        o.color[2] = srgb.z;
        o.intensity = l.intensity;
        o.shadows = l.shadows;
        c.lights.push_back(o);
    }
    return c;
}

std::string App::applyLighting(const LightingPreset& p) {
    RenderSettings& v = renderSettings_;
    UiPrefs& prefs = uiPrefs_;
    std::string problem;
    v.shading = p.pbr ? RenderSettings::Shading::Pbr : RenderSettings::Shading::LitSphere;
    if (const int e = findEnvironment(p.environment); e < 0) {
        problem = "the environment '" + p.environment + "' is not in this list (kept the current one)";
    } else if (std::string why; !environmentUsable(e, why)) {
        problem = "the environment '" + p.environment + "' can't be used: " + why + " (kept the current one)";
    } else {
        v.environment = e;
    }
    v.environmentRotation = p.rotation;
    v.exposure = p.exposure;
    v.environmentFixedToView = p.environmentFixedToView;
    v.toneMap = p.toneMap;
    v.environmentBackground = p.background;
    v.backgroundBlur = p.backgroundBlur;
    v.pbrRoughness = p.roughness;
    v.pbrMetallic = p.metallic;
    v.pbrCavity = p.cavity;
    prefs.viewShadows = p.shadows;
    prefs.viewAo = p.ao;
    prefs.shadowStrength = p.shadowStrength;
    prefs.shadowSoftness = p.shadowSoftness;
    prefs.aoStrength = p.aoStrength;
    prefs.aoSoftness = p.aoSoftness;
    prefs.viewOcclusionLitSphere = p.occlusionInLitSphere;
    if (!p.litsphere.empty()) {
        if (const int i = findLitSphere(p.litsphere); i >= 0) v.litsphere = i;
        else problem += (problem.empty() ? "" : "; ") + std::string("the Lit Sphere '") + p.litsphere + "' is not here (kept yours)";
    }
    v.lightYaw = p.lightYaw;
    v.lightPitch = p.lightPitch;
    v.lightIntensity = p.lightIntensity;
    v.lightAmbient = p.lightAmbient;
    v.lights.clear();
    for (const LightingLight& l : p.lights) {
        if (int(v.lights.size()) >= kMaxViewLights) break;
        ViewLight o = viewLightPreset(ViewLight::Role::Key);
        parseViewLightRole(l.role, o.role);
        o.yaw = l.yaw;
        o.pitch = l.pitch;
        o.color = srgbToLinear(glm::vec3(l.color[0], l.color[1], l.color[2]));
        o.intensity = l.intensity;
        o.shadows = l.shadows;
        v.lights.push_back(o);
    }
    applyViewEffects();
    return problem;
}

const LightingPreset* App::findLightingPreset(const std::string& name) const {
    const std::string want = lowerCase(name);
    for (const LightingPreset& p : uiPrefs_.lightingPresets)
        if (lowerCase(p.name) == want) return &p;
    return findBuiltinLightingPreset(name);
}

std::vector<std::string> App::lightingPresetNames() const {
    std::vector<std::string> names;
    for (const LightingPreset& p : builtinLightingPresets()) names.push_back(p.name);
    for (const LightingPreset& p : uiPrefs_.lightingPresets) names.push_back(p.name);
    return names;
}

void App::registerLightingCommands() {
    using T = ParamSpec::Type;
    commands_.add(
        {"lighting_preset",
         "Lighting presets (Material > Viewport Shading): the viewport's whole lit look as one value: shading, environment, "
         "rotation, exposure, tone map, roughness / metallic / cavity, shadows, ambient occlusion, the Lit Sphere and every added "
         "light. Apply one of ours (Studio clay) or your own, save the current look under a name, rename, delete, go back to the "
         "look before the last preset, list them, or export / import your own as a small JSON file. `json` takes the keys "
         "directly (shading, environment, rotation, environment_fixed, exposure, tone_map, background, background_blur, roughness, "
         "metallic, cavity, shadows, shadow_strength, shadow_softness, ao, ao_strength, ao_softness, lit_sphere_occlusion, "
         "litsphere, light {yaw, pitch, intensity, ambient}, lights [{role, yaw, pitch, color [r,g,b], intensity, shadows}]; a "
         "missing key keeps the current value). Only changes what the view shows.",
         {{"action", T::String, "apply (default when a name or json is given), save, rename, delete, reset, get, list, export, import.", false},
          {"name", T::String, "The preset's name.", false},
          {"to", T::String, "rename: the new name.", false},
          {"json", T::String, "apply: the keys as a JSON object (instead of a name). get returns the same.", false},
          {"path", T::String, "export / import: the .json file.", false}},
         [this](Document&, const Args& a) -> CommandResult {
             std::string action = argString(a, "action");
             const std::string name = argString(a, "name");
             if (action.empty()) action = a.contains("json") || !name.empty() ? "apply" : "list";
             std::vector<LightingPreset>& mine = uiPrefs_.lightingPresets;
             auto mineIndex = [&](const std::string& n) {
                 const std::string want = lowerCase(n);
                 for (size_t i = 0; i < mine.size(); ++i)
                     if (lowerCase(mine[i].name) == want) return int(i);
                 return -1;
             };
             if (action == "apply") {
                 LightingPreset p;
                 if (a.contains("json")) {
                     Json j;
                     std::string err;
                     if (argString(a, "json").size() > kLightingTextMax) return {false, "lighting_preset: json is over 1 MiB"};
                     if (!Json::parse(argString(a, "json"), j, err)) return {false, "lighting_preset: json is not valid: " + err};
                     if (!lightingPresetFromJson(j, currentLighting(), p, err)) return {false, "lighting_preset: " + err};
                     if (p.name.empty()) p.name = "Custom lighting";
                 } else {
                     const LightingPreset* found = findLightingPreset(name);
                     if (!found) {
                         std::string names;
                         for (const std::string& n : lightingPresetNames()) names += (names.empty() ? "" : ", ") + n;
                         return {false, "lighting_preset: no preset named '" + name + "' (" + names + ")"};
                     }
                     p = *found;
                 }
                 lightingBefore_ = currentLighting();
                 const std::string problem = applyLighting(p);
                 return {true, "Lighting: " + p.name + (problem.empty() ? "" : " (" + problem + ")")};
             }
             if (action == "reset") {
                 if (!lightingBefore_) return {false, "lighting_preset: no earlier look to go back to"};
                 const LightingPreset before = *lightingBefore_;
                 lightingBefore_.reset();
                 const std::string problem = applyLighting(before);
                 return {true, "Lighting: back to the look before the preset" + (problem.empty() ? "" : " (" + problem + ")")};
             }
             if (action == "list") {
                 std::string said = "Lighting presets:";
                 for (const LightingPreset& p : builtinLightingPresets()) said += " " + p.name + " (built in),";
                 for (const LightingPreset& p : mine) said += " " + p.name + ",";
                 if (said.back() == ',') said.pop_back();
                 return {true, said};
             }
             if (action == "get") {
                 LightingPreset p = currentLighting();
                 if (!name.empty()) {
                     const LightingPreset* found = findLightingPreset(name);
                     if (!found) return {false, "lighting_preset: no preset named '" + name + "'"};
                     p = *found;
                 }
                 return {true, lightingPresetToJson(p).dump(false)};
             }
             if (action == "save") {
                 if (name.empty()) return {false, "lighting_preset: save needs a name"};
                 if (name.size() > 60) return {false, "lighting_preset: a name is at most 60 characters"};
                 if (findBuiltinLightingPreset(name)) return {false, "lighting_preset: '" + name + "' is one of ours: pick another name"};
                 LightingPreset p = currentLighting();
                 p.name = name;
                 if (const int i = mineIndex(name); i >= 0) {
                     p.name = mine[size_t(i)].name; // (saving over it keeps its spelling)
                     mine[size_t(i)] = p;
                 } else {
                     if (mine.size() >= 64) return {false, "lighting_preset: 64 presets at most: delete one first"};
                     mine.push_back(p);
                 }
                 return {true, "Saved lighting preset " + p.name};
             }
             if (action == "rename") {
                 const std::string to = argString(a, "to");
                 const int i = mineIndex(name);
                 if (i < 0) return {false, findBuiltinLightingPreset(name) ? "lighting_preset: our presets can't be renamed (save yours under a new name)"
                                                                          : "lighting_preset: no preset of yours named '" + name + "'"};
                 if (to.empty() || to.size() > 60) return {false, "lighting_preset: rename to a name of 1 to 60 characters (to=...)"};
                 if (findBuiltinLightingPreset(to) || (mineIndex(to) >= 0 && mineIndex(to) != i))
                     return {false, "lighting_preset: '" + to + "' is taken"};
                 mine[size_t(i)].name = to;
                 return {true, "Renamed to " + to};
             }
             if (action == "delete") {
                 const int i = mineIndex(name);
                 if (i < 0) return {false, findBuiltinLightingPreset(name) ? "lighting_preset: our presets can't be deleted"
                                                                          : "lighting_preset: no preset of yours named '" + name + "'"};
                 mine.erase(mine.begin() + i);
                 return {true, "Deleted lighting preset " + name};
             }
             if (action == "export") {
                 std::string path = argString(a, "path");
                 if (path.empty()) return {false, "lighting_preset: export needs path=..."};
                 if (!hasJsonExtension(path)) path += ".json"; // always a .json file: no call can overwrite another kind of file
                 std::vector<LightingPreset> out = mine;
                 if (!name.empty()) {
                     const LightingPreset* found = findLightingPreset(name);
                     if (!found) return {false, "lighting_preset: no preset named '" + name + "'"};
                     out = {*found};
                 }
                 if (out.empty()) return {false, "Nothing to export yet: save a preset of your own first (Save as...)"};
                 std::ofstream f(std::filesystem::path(std::u8string(path.begin(), path.end())), std::ios::binary);
                 if (!f) return {false, "Couldn't write " + path};
                 f << lightingPresetsToText(out);
                 return {bool(f), bool(f) ? "Exported " + std::to_string(out.size()) + " lighting preset(s) to " + path : "Couldn't write " + path};
             }
             if (action == "import") {
                 const std::string path = argString(a, "path");
                 if (path.empty()) return {false, "lighting_preset: import needs path=..."};
                 if (!hasJsonExtension(path)) return {false, "lighting_preset: import reads only a .json file"};
                 std::ifstream f(std::filesystem::path(std::u8string(path.begin(), path.end())), std::ios::binary);
                 if (!f) return {false, "Couldn't read " + path};
                 std::stringstream text;
                 text << f.rdbuf();
                 std::vector<LightingPreset> got;
                 std::string err;
                 if (!lightingPresetsFromText(text.str(), got, err)) return {false, "Lighting presets: " + err};
                 int added = 0;
                 for (LightingPreset& p : got) {
                     if (mine.size() >= 64) break;
                     p.name = uniqueLightingPresetName(p.name, lightingPresetNames());
                     mine.push_back(std::move(p));
                     ++added;
                 }
                 return {true, "Imported " + std::to_string(added) + " lighting preset(s)"};
             }
             return {false, "lighting_preset: action is apply, save, rename, delete, reset, get, list, export or import"};
         }});
}

// Material > Viewport Shading > Lighting presets: the list (hover or arrow through it to see a look before it is picked),
// Save as... / Rename / Delete for your own, Reset back to the look you had, and Import / Export of your own as a file.
void App::drawLightingPresetControls() {
    constexpr const char* kPath = "Material > Viewport Shading > Lighting presets";
    ImGui::Spacing();
    ImGui::TextDisabled("%s", tr("Lighting presets"));
    ui::HelpText("Lighting presets", nullptr,
                 "The whole lit look in one pick: shading, environment, exposure, tone map, material values, shadows, ambient "
                 "occlusion and every light. Studio clay is ours; Save as... keeps your own. Move over the list (or use the arrow "
                 "keys) to see each look before you pick it; Reset goes back to the look you had.",
                 kPath);
    const LightingPreset now = currentLighting();
    // The name of the preset the view shows right now, if one does.
    std::string shown;
    bool shownMine = false;
    for (const LightingPreset& p : uiPrefs_.lightingPresets)
        if (shown.empty() && p.sameLook(now)) shown = p.name, shownMine = true;
    for (const LightingPreset& p : builtinLightingPresets())
        if (shown.empty() && p.sameLook(now)) shown = p.name;
    const std::string preview = shown.empty() ? std::string(tr("Your own lighting")) : shown;
    ImGui::SetNextItemWidth(-1);
    const bool open = ImGui::BeginCombo("##lightingpresets", preview.c_str());
    if (open) {
        lightingPreviewSeen_ = ImGui::GetFrameCount();
        std::string hovered, navigated; // (the pointer's item wins over the keyboard's)
        auto item = [&](const LightingPreset& p, bool isMine) {
            if (ImGui::Selectable((p.name + "##lp" + (isMine ? "m" : "b")).c_str(), p.name == shown && isMine == shownMine)) {
                if (lightingPreview_) { // (give back the look under the preview: "before" is what the member had)
                    applyLighting(*lightingPreview_);
                    lightingPreview_.reset();
                }
                lightingPreviewName_.clear();
                runCommand("lighting_preset", {{"action", std::string("apply")}, {"name", p.name}});
            }
            if (ImGui::IsItemHovered()) hovered = p.name;
            else if (ImGui::IsItemFocused()) navigated = p.name;
        };
        ImGui::TextDisabled("%s", tr("Ours"));
        for (const LightingPreset& p : builtinLightingPresets()) item(p, false);
        if (!uiPrefs_.lightingPresets.empty()) {
            ImGui::TextDisabled("%s", tr("Yours"));
            for (const LightingPreset& p : uiPrefs_.lightingPresets) item(p, true);
        }
        ImGui::Separator();
        if (ImGui::Selectable((std::string(tr("Import presets...")) + "##lpimport").c_str())) importLightingDialog();
        if (ImGui::Selectable((std::string(tr("Export yours...")) + "##lpexport").c_str(), false,
                              uiPrefs_.lightingPresets.empty() ? ImGuiSelectableFlags_Disabled : ImGuiSelectableFlags_None))
            exportLightingDialog();
        if (hovered.empty()) hovered = navigated;
        // Preview what is hovered; the look is given back when the list closes without a pick.
        if (!hovered.empty() && hovered != lightingPreviewName_ && lightingPreview_ == std::nullopt) lightingPreview_ = now;
        if (!hovered.empty() && hovered != lightingPreviewName_) {
            if (const LightingPreset* p = findLightingPreset(hovered)) applyLighting(*p);
            lightingPreviewName_ = hovered;
        }
        ImGui::EndCombo();
    } else if (lightingPreview_) { // closed without a pick (Escape, a click elsewhere): back to what it was
        applyLighting(*lightingPreview_);
        lightingPreview_.reset();
        lightingPreviewName_.clear();
    }
    ui::HelpText("Lighting presets list", nullptr,
                 "Pick a look. Your own are listed after ours; Import presets... adds a file a friend sent you, Export yours... "
                 "writes yours to one.",
                 kPath);

    const bool isMine = shownMine;
    const bool hasName = !shown.empty();
    const float w = (ImGui::GetContentRegionAvail().x - 2.0f * ImGui::GetStyle().ItemSpacing.x) / 3.0f;
    if (ImGui::Button((std::string(tr("Save as...")) + "##lpsave").c_str(), ImVec2(w, 0))) {
        const std::string suggestion = uniqueLightingPresetName(isMine ? shown : "My lighting", lightingPresetNames());
        std::snprintf(lightingNameBuf_, sizeof lightingNameBuf_, "%s", suggestion.c_str());
        lightingPopup_ = 1;
        ImGui::OpenPopup("##lpname");
    }
    ui::HelpText("Save as...", nullptr, "Keep the look you have now under a name of your own, in the list.", kPath);
    ImGui::SameLine();
    ImGui::BeginDisabled(!isMine);
    if (ImGui::Button((std::string(tr("Rename")) + "##lprename").c_str(), ImVec2(w, 0))) {
        std::snprintf(lightingNameBuf_, sizeof lightingNameBuf_, "%s", shown.c_str());
        lightingPopup_ = 2;
        ImGui::OpenPopup("##lpname");
    }
    ImGui::EndDisabled();
    ui::HelpText("Rename", nullptr, "Give one of your own presets another name (pick it in the list first; ours keep theirs).", kPath);
    ImGui::SameLine();
    ImGui::BeginDisabled(!isMine);
    if (ImGui::Button((std::string(tr("Delete")) + "##lpdelete").c_str(), ImVec2(w, 0))) {
        lightingPopup_ = 3;
        ImGui::OpenPopup("##lpname");
    }
    ImGui::EndDisabled();
    ui::HelpText("Delete", nullptr, "Take one of your own presets out of the list (pick it first; the look in the view stays).", kPath);
    ImGui::BeginDisabled(!lightingBefore_);
    if (ImGui::Button((std::string(tr("Reset to the look before")) + "##lpreset").c_str(), ImVec2(-1, 0)))
        runCommand("lighting_preset", {{"action", std::string("reset")}});
    ImGui::EndDisabled();
    ui::HelpText("Reset to the look before", nullptr,
                 "Back to the lighting you had before you picked the last preset. It is there until you pick another.", kPath);
    (void)hasName;

    if (ImGui::BeginPopup("##lpname")) {
        if (lightingPopup_ == 3) {
            ImGui::Text("%s", (std::string(tr("Delete")) + " \"" + shown + "\"?").c_str());
            if (ImGui::Button((std::string(tr("Delete")) + "##lpdelok").c_str())) {
                runCommand("lighting_preset", {{"action", std::string("delete")}, {"name", shown}});
                ImGui::CloseCurrentPopup();
            }
        } else {
            if (ImGui::IsWindowAppearing() && !touchLayout()) ImGui::SetKeyboardFocusHere();
            ImGui::SetNextItemWidth(220.0f * uiScale_);
            const bool enter = ImGui::InputText("##lpnameedit", lightingNameBuf_, sizeof lightingNameBuf_, ImGuiInputTextFlags_EnterReturnsTrue);
            const bool ok = ImGui::Button((std::string(tr(lightingPopup_ == 1 ? "Save" : "Rename")) + "##lpnameok").c_str());
            if ((enter || ok) && lightingNameBuf_[0]) {
                if (lightingPopup_ == 1) runCommand("lighting_preset", {{"action", std::string("save")}, {"name", std::string(lightingNameBuf_)}});
                else runCommand("lighting_preset", {{"action", std::string("rename")}, {"name", shown}, {"to", std::string(lightingNameBuf_)}});
                ImGui::CloseCurrentPopup();
            }
        }
        ImGui::SameLine();
        if (ImGui::Button((std::string(tr("Cancel")) + "##lpnamecancel").c_str())) ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }
}

} // namespace sf
