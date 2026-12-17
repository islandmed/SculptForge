// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/LightingPreset.h"

#include <algorithm>
#include <cctype>
#include <cmath>

namespace sf {

namespace {

std::string lower(std::string s) {
    for (char& c : s) c = char(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

float clampNum(const Json& j, float def, float lo, float hi) {
    return j.isNumber() ? std::clamp(float(j.asNumber()), lo, hi) : def;
}

bool near(float a, float b) { return std::fabs(a - b) < 0.0051f; }

const char* modeName(int m) { return m < 0 ? "auto" : m ? "on" : "off"; }

bool parseMode(const Json& j, int& out, std::string& error, const char* key) {
    if (j.isBool()) {
        out = j.asBool() ? 1 : 0;
        return true;
    }
    if (!j.isString()) return true;
    const std::string m = lower(j.asString());
    if (m == "on" || m == "true" || m == "1") out = 1;
    else if (m == "off" || m == "false" || m == "0") out = 0;
    else if (m == "auto") out = -1;
    else {
        error = std::string(key) + " is on, off or auto";
        return false;
    }
    return true;
}

LightingLight light(const char* role, float yaw, float pitch, int r, int g, int b, float intensity, bool shadows) {
    LightingLight l;
    l.role = role;
    l.yaw = yaw;
    l.pitch = pitch;
    l.color[0] = float(r) / 255.0f;
    l.color[1] = float(g) / 255.0f;
    l.color[2] = float(b) / 255.0f;
    l.intensity = intensity;
    l.shadows = shadows;
    return l;
}

std::vector<LightingPreset> makeBuiltins() {
    std::vector<LightingPreset> list;
    // Studio clay: soft plasticine clay under a warm key, a strong blue rim and a faint cool fill. The look fxrtst shared on
    // Discord (an almost plasticine clay look on a white material), rebuilt with the environments we ship.
    LightingPreset clay;
    clay.name = "Studio clay";
    clay.builtin = true;
    clay.pbr = true;
    // (Their setup used a studio HDRI of their own at 106 degrees and 0 EV: not ours to ship. Photo Studio, the bundled softbox
    // studio, turned to 180 degrees puts its big soft light up on the left and a cool kick on the right, and a touch under
    // 0 EV keeps the white from clipping: the closest of the four we ship, judged on a bust and a grey Part.)
    clay.environment = "photo_studio";
    clay.rotation = 180.0f;
    clay.exposure = -0.3f;
    clay.toneMap = ToneMap::Aces;
    clay.roughness = 0.49f;
    clay.metallic = 0.03f;
    clay.cavity = 0.42f;
    clay.shadows = 1;
    clay.shadowStrength = 2.0f;
    clay.shadowSoftness = 0.46f;
    clay.ao = 1;
    clay.aoStrength = 1.0f;
    clay.aoSoftness = 0.0f;
    clay.occlusionInLitSphere = true;
    clay.lightIntensity = 0.48f;
    clay.lightAmbient = 0.0f;
    clay.lights = {light("key", -41.0f, 35.0f, 255, 249, 241, 0.45f, true), light("rim", 141.0f, 43.0f, 88, 194, 255, 2.16f, false),
                   light("fill", 59.0f, 0.0f, 229, 239, 255, 0.06f, false)};
    list.push_back(clay);
    return list;
}

Json colorJson(const float c[3]) {
    Json a = Json::array();
    for (int i = 0; i < 3; ++i) a.push(std::round(double(c[i]) * 1000.0) / 1000.0);
    return a;
}

double r3(float v) { return std::round(double(v) * 1000.0) / 1000.0; }

} // namespace

const std::vector<LightingPreset>& builtinLightingPresets() {
    static const std::vector<LightingPreset> list = makeBuiltins();
    return list;
}

const LightingPreset* findBuiltinLightingPreset(const std::string& name) {
    const std::string want = lower(name);
    for (const LightingPreset& p : builtinLightingPresets())
        if (lower(p.name) == want) return &p;
    return nullptr;
}

bool LightingPreset::sameLook(const LightingPreset& o) const {
    if (pbr != o.pbr || environment != o.environment || environmentFixedToView != o.environmentFixedToView ||
        toneMap != o.toneMap || background != o.background || shadows != o.shadows || ao != o.ao ||
        occlusionInLitSphere != o.occlusionInLitSphere || lights.size() != o.lights.size())
        return false;
    if (!near(rotation, o.rotation) || !near(exposure, o.exposure) || !near(backgroundBlur, o.backgroundBlur) ||
        !near(roughness, o.roughness) || !near(metallic, o.metallic) || !near(cavity, o.cavity) ||
        !near(shadowStrength, o.shadowStrength) || !near(shadowSoftness, o.shadowSoftness) || !near(aoStrength, o.aoStrength) ||
        !near(aoSoftness, o.aoSoftness) || !near(lightYaw, o.lightYaw) || !near(lightPitch, o.lightPitch) ||
        !near(lightIntensity, o.lightIntensity) || !near(lightAmbient, o.lightAmbient))
        return false;
    // (a preset with no Lit Sphere material leaves the Part's own: it matches whatever is there)
    if (!litsphere.empty() && !o.litsphere.empty() && litsphere != o.litsphere) return false;
    for (size_t i = 0; i < lights.size(); ++i) {
        const LightingLight &a = lights[i], &b = o.lights[i];
        if (a.role != b.role || a.shadows != b.shadows || !near(a.yaw, b.yaw) || !near(a.pitch, b.pitch) ||
            !near(a.intensity, b.intensity) || !near(a.color[0], b.color[0]) || !near(a.color[1], b.color[1]) ||
            !near(a.color[2], b.color[2]))
            return false;
    }
    return true;
}

Json lightingPresetToJson(const LightingPreset& p) {
    Json j = Json::object();
    if (!p.name.empty()) j.set("name", p.name);
    j.set("shading", std::string(p.pbr ? "pbr" : "lit_sphere"));
    j.set("environment", p.environment);
    j.set("rotation", r3(p.rotation));
    j.set("environment_fixed", std::string(p.environmentFixedToView ? "view" : "world"));
    j.set("exposure", r3(p.exposure));
    j.set("tone_map", std::string(toneMapId(p.toneMap)));
    j.set("background", p.background);
    j.set("background_blur", r3(p.backgroundBlur));
    j.set("roughness", r3(p.roughness));
    j.set("metallic", r3(p.metallic));
    j.set("cavity", r3(p.cavity));
    j.set("shadows", std::string(modeName(p.shadows)));
    j.set("shadow_strength", r3(p.shadowStrength));
    j.set("shadow_softness", r3(p.shadowSoftness));
    j.set("ao", std::string(modeName(p.ao)));
    j.set("ao_strength", r3(p.aoStrength));
    j.set("ao_softness", r3(p.aoSoftness));
    j.set("lit_sphere_occlusion", p.occlusionInLitSphere);
    j.set("litsphere", p.litsphere);
    Json light = Json::object();
    light.set("yaw", r3(p.lightYaw));
    light.set("pitch", r3(p.lightPitch));
    light.set("intensity", r3(p.lightIntensity));
    light.set("ambient", r3(p.lightAmbient));
    j.set("light", std::move(light));
    Json lights = Json::array();
    for (const LightingLight& l : p.lights) {
        Json o = Json::object();
        o.set("role", l.role);
        o.set("yaw", r3(l.yaw));
        o.set("pitch", r3(l.pitch));
        o.set("color", colorJson(l.color));
        o.set("intensity", r3(l.intensity));
        o.set("shadows", l.shadows);
        lights.push(std::move(o));
    }
    j.set("lights", std::move(lights));
    return j;
}

bool lightingPresetFromJson(const Json& j, const LightingPreset& base, LightingPreset& out, std::string& error) {
    if (!j.isObject()) {
        error = "A lighting preset is an object of keys and values";
        return false;
    }
    LightingPreset p = base;
    if (j["name"].isString()) p.name = j["name"].asString();
    if (j["shading"].isString()) {
        const std::string s = lower(j["shading"].asString());
        if (s == "pbr") p.pbr = true;
        else if (s == "lit_sphere" || s == "litsphere" || s == "lit") p.pbr = false;
        else {
            error = "shading is lit_sphere or pbr";
            return false;
        }
    }
    if (j["environment"].isString()) p.environment = j["environment"].asString();
    p.rotation = clampNum(j["rotation"], p.rotation, -360.0f, 360.0f);
    if (j["environment_fixed"].isString()) {
        const std::string f = lower(j["environment_fixed"].asString());
        if (f != "world" && f != "view") {
            error = "environment_fixed is world or view";
            return false;
        }
        p.environmentFixedToView = f == "view";
    }
    p.exposure = clampNum(j["exposure"], p.exposure, -6.0f, 6.0f);
    if (j["tone_map"].isString() && !parseToneMap(j["tone_map"].asString(), p.toneMap)) {
        error = "tone_map is aces, agx, reinhard or none";
        return false;
    }
    p.background = j["background"].asBool(p.background);
    p.backgroundBlur = clampNum(j["background_blur"], p.backgroundBlur, 0.0f, 1.0f);
    p.roughness = clampNum(j["roughness"], p.roughness, 0.0f, 1.0f);
    p.metallic = clampNum(j["metallic"], p.metallic, 0.0f, 1.0f);
    p.cavity = clampNum(j["cavity"], p.cavity, 0.0f, 1.0f);
    if (!parseMode(j["shadows"], p.shadows, error, "shadows") || !parseMode(j["ao"], p.ao, error, "ao")) return false;
    p.shadowStrength = clampNum(j["shadow_strength"], p.shadowStrength, 0.0f, 2.0f);
    p.shadowSoftness = clampNum(j["shadow_softness"], p.shadowSoftness, 0.0f, 1.0f);
    p.aoStrength = clampNum(j["ao_strength"], p.aoStrength, 0.0f, 1.0f);
    p.aoSoftness = clampNum(j["ao_softness"], p.aoSoftness, 0.0f, 1.0f);
    p.occlusionInLitSphere = j["lit_sphere_occlusion"].asBool(p.occlusionInLitSphere);
    if (j["litsphere"].isString()) p.litsphere = j["litsphere"].asString();
    if (const Json& light = j["light"]; light.isObject()) {
        p.lightYaw = clampNum(light["yaw"], p.lightYaw, -180.0f, 180.0f);
        p.lightPitch = clampNum(light["pitch"], p.lightPitch, -90.0f, 90.0f);
        p.lightIntensity = clampNum(light["intensity"], p.lightIntensity, 0.0f, 3.0f);
        p.lightAmbient = clampNum(light["ambient"], p.lightAmbient, 0.0f, 1.0f);
    }
    if (const Json& lights = j["lights"]; lights.isArray()) {
        p.lights.clear();
        bool shadowsTaken = false;
        for (size_t i = 0; i < lights.size() && int(p.lights.size()) < kMaxPresetLights; ++i) {
            const Json& o = lights[i];
            if (!o.isObject()) continue;
            LightingLight l;
            const std::string role = lower((o["role"].isString() ? o["role"].asString() : std::string("key")));
            if (role != "key" && role != "fill" && role != "rim") {
                error = "A light's role is key, fill or rim";
                return false;
            }
            l.role = role;
            l.yaw = clampNum(o["yaw"], 0.0f, -180.0f, 180.0f);
            l.pitch = clampNum(o["pitch"], 0.0f, -90.0f, 90.0f);
            l.intensity = clampNum(o["intensity"], 1.0f, 0.0f, 3.0f);
            if (const Json& c = o["color"]; c.isArray() && c.size() == 3)
                for (size_t k = 0; k < 3; ++k) l.color[k] = clampNum(c[k], 1.0f, 0.0f, 1.0f);
            l.shadows = o["shadows"].asBool(false) && !shadowsTaken; // (one light casts the shadows)
            shadowsTaken = shadowsTaken || l.shadows;
            p.lights.push_back(l);
        }
    }
    out = std::move(p);
    return true;
}

std::string lightingPresetsToText(const std::vector<LightingPreset>& list) {
    Json root = Json::object();
    root.set("sculptforge_lighting_presets", 1);
    Json arr = Json::array();
    for (const LightingPreset& p : list) arr.push(lightingPresetToJson(p));
    root.set("presets", std::move(arr));
    return root.dump(true) + "\n";
}

bool lightingPresetsFromText(const std::string& text, std::vector<LightingPreset>& out, std::string& error) {
    if (text.size() > (1u << 20)) {
        error = "That file is too big for lighting presets";
        return false;
    }
    Json root;
    if (!Json::parseStrict(text, root, error)) return false;
    std::vector<LightingPreset> got;
    const LightingPreset base; // (a missing key: the plain default)
    auto read = [&](const Json& o) {
        LightingPreset p;
        if (!lightingPresetFromJson(o, base, p, error)) return false;
        if (p.name.empty()) p.name = "Imported look";
        p.name = p.name.substr(0, 60);
        p.builtin = false;
        got.push_back(std::move(p));
        return true;
    };
    if (root["presets"].isArray()) {
        for (size_t i = 0; i < root["presets"].size() && got.size() < 64; ++i)
            if (!read(root["presets"][i])) return false;
    } else if (root.isObject() && (root.has("name") || root.has("shading"))) {
        if (!read(root)) return false;
    } else {
        error = "Not a lighting presets file";
        return false;
    }
    if (got.empty()) {
        error = "No presets in that file";
        return false;
    }
    out = std::move(got);
    return true;
}

std::string uniqueLightingPresetName(const std::string& wanted, const std::vector<std::string>& names) {
    auto taken = [&](const std::string& n) {
        const std::string l = lower(n);
        return std::any_of(names.begin(), names.end(), [&](const std::string& o) { return lower(o) == l; });
    };
    std::string base = wanted.empty() ? "My lighting" : wanted;
    if (!taken(base)) return base;
    for (int i = 2; i < 1000; ++i) {
        const std::string n = base + " " + std::to_string(i);
        if (!taken(n)) return n;
    }
    return base;
}

} // namespace sf
