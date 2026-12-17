// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai/EeveeLighting.h"

#include "ai/RenderBlender.h"
#include "core/Document.h"
#include "core/LightingPreset.h"
#include "core/EnvironmentMath.h"
#include "core/LitSphere.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <mutex>

namespace sf::renderbridge::blender {

namespace {

constexpr float kPi = 3.14159265358979f;

const char* const kWorlds[] = {"colour", "sky", "sunset", "overcast", "softboxes", "hdri"};
const char* const kWorldLabels[] = {"Flat colour", "Sky", "Sunset", "Overcast", "Softboxes", "HDRI"};
const char* const kViews[] = {"standard", "filmic", "agx"};
const char* const kViewLabels[] = {"Standard", "Filmic", "AgX"};

bool oneOf(const std::string& v, const char* const* list, int n) {
    for (int i = 0; i < n; ++i)
        if (v == list[i]) return true;
    return false;
}

bool isWorldType(const std::string& v) { return oneOf(v, kWorlds, int(sizeof kWorlds / sizeof *kWorlds)); }
bool isViewTransform(const std::string& v) { return oneOf(v, kViews, int(sizeof kViews / sizeof *kViews)); }

float clampf(float v, float lo, float hi) { return std::isfinite(v) ? std::clamp(v, lo, hi) : lo; }

// A light by the direction it comes from, in the camera's frame (+X right, +Y up, +Z toward the viewer).
EeveeLight lightFrom(const char* kind, glm::vec3 dir, float power, float size, glm::vec3 colour) {
    dir = glm::normalize(dir);
    EeveeLight l;
    l.kind = kind;
    l.azimuth = std::atan2(dir.x, dir.z) * 180.0f / kPi;
    l.elevation = std::asin(std::clamp(dir.y, -1.0f, 1.0f)) * 180.0f / kPi;
    l.power = power;
    l.size = size;
    l.colour = colour;
    return l;
}

std::string num(double v) {
    char b[48];
    std::snprintf(b, sizeof b, "%.6g", std::isfinite(v) ? v : 0.0);
    return b;
}

std::string vec3Json(glm::vec3 v) { return "[" + num(v.x) + ", " + num(v.y) + ", " + num(v.z) + "]"; }

Json vec3ToJson(glm::vec3 v) {
    Json a = Json::array();
    for (int i = 0; i < 3; ++i) a.push(Json(double(v[i])));
    return a;
}

glm::vec3 vec3From(const Json& j, glm::vec3 fallback) {
    if (!j.isArray() || j.items().size() != 3) return fallback;
    glm::vec3 v = fallback;
    for (int i = 0; i < 3; ++i) v[i] = float(j[size_t(i)].asNumber(fallback[i]));
    return v;
}

EeveeLight lightFromJson(const Json& j, const EeveeLight& base) {
    EeveeLight l = base;
    if (j["kind"].isString()) l.kind = j["kind"].asString();
    l.on = j["on"].asBool(l.on);
    l.azimuth = float(j["azimuth"].asNumber(l.azimuth));
    l.elevation = float(j["elevation"].asNumber(l.elevation));
    l.distance = float(j["distance"].asNumber(l.distance));
    l.power = float(j["power"].asNumber(l.power));
    l.size = float(j["size"].asNumber(l.size));
    l.colour = vec3From(j["colour"], l.colour);
    l.shadow = j["shadow"].asBool(l.shadow);
    return l;
}

Json lightToJson(const EeveeLight& l) {
    Json j = Json::object();
    j.set("kind", l.kind);
    j.set("on", l.on);
    j.set("azimuth", double(l.azimuth));
    j.set("elevation", double(l.elevation));
    j.set("distance", double(l.distance));
    j.set("power", double(l.power));
    j.set("size", double(l.size));
    j.set("colour", vec3ToJson(l.colour));
    j.set("shadow", l.shadow);
    return j;
}

// "#rrggbb" or "r,g,b" (0-1 numbers).
bool parseColour(const std::string& text, glm::vec3& out) {
    if (text.size() == 7 && text[0] == '#') {
        unsigned v = 0;
        for (size_t i = 1; i < 7; ++i) {
            const char c = text[i];
            const int d = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
            if (d < 0) return false;
            v = v * 16 + unsigned(d);
        }
        // (typed as sRGB, like a colour picker; the render takes linear)
        auto lin = [](unsigned c8) {
            const float c = float(c8) / 255.0f;
            return c <= 0.04045f ? c / 12.92f : std::pow((c + 0.055f) / 1.055f, 2.4f);
        };
        out = {lin((v >> 16) & 255), lin((v >> 8) & 255), lin(v & 255)};
        return true;
    }
    float r, g, b;
    char tail;
    if (std::sscanf(text.c_str(), "%f , %f , %f %c", &r, &g, &b, &tail) == 3 || std::sscanf(text.c_str(), "%f %f %f %c", &r, &g, &b, &tail) == 3) {
        out = {r, g, b};
        return true;
    }
    return false;
}

} // namespace

const char* const* eeveeWorldTypes(int& count) {
    count = int(sizeof kWorlds / sizeof *kWorlds);
    return kWorlds;
}
const char* eeveeWorldLabel(const std::string& type) {
    for (size_t i = 0; i < sizeof kWorlds / sizeof *kWorlds; ++i)
        if (type == kWorlds[i]) return kWorldLabels[i];
    return kWorldLabels[0];
}
const char* const* eeveeViewTransforms(int& count) {
    count = int(sizeof kViews / sizeof *kViews);
    return kViews;
}
const char* eeveeViewTransformLabel(const std::string& id) {
    for (size_t i = 0; i < sizeof kViews / sizeof *kViews; ++i)
        if (id == kViews[i]) return kViewLabels[i];
    return kViewLabels[0];
}
const char* eeveeKindLabel(const std::string& kind) { return kind == "sun" ? "Sun" : kind == "point" ? "Point light" : "Area"; }

bool EeveeLighting::operator==(const EeveeLighting& o) const {
    return lightingToJson(*this).dump() == lightingToJson(o).dump();
}

namespace {
float wrapDegrees(float d) {
    d = std::fmod(d, 360.0f);
    return d > 180.0f ? d - 360.0f : d < -180.0f ? d + 360.0f : d;
}
} // namespace

EeveeLighting lightingFromViewport(const ViewportLighting& v, const EeveeLighting& current) {
    EeveeLighting l = current;
    l.viewTransform = v.toneMap == "aces" ? "filmic" : v.toneMap == "agx" ? "agx" : "standard";
    l.exposure = v.exposure + (l.viewTransform == "filmic" ? kFilmicForAces : 0.0f);
    l.worldRotation = wrapDegrees(v.environmentRotation);
    l.lightStrength = 1.0f;
    l.lightAngle = 0.0f;
    l.lights.clear();
    if (!v.environment.empty()) { // PBR: the environment lights the view, the added lights on top
        l.worldType = "hdri";
        l.environment = v.environment;
        l.worldColour = glm::vec3(1.0f);
        l.worldStrength = 1.0f;
    }
    auto add = [&](float yaw, float pitch, glm::vec3 colour, float intensity, bool shadows) {
        EeveeLight x = lightFrom("area", {0, 0, 1}, intensity * v.balance * kWattsPerViewIntensity, 1.6f, colour);
        x.azimuth = wrapDegrees(yaw);
        x.elevation = pitch;
        x.shadow = shadows;
        l.lights.push_back(x);
    };
    const bool litSphere = v.environment.empty() && v.litSphere >= 0;
    if (litSphere) litSphereLighting(v, l); // (its key first: Light 1)
    for (const ViewportLight& x : v.lights) add(x.yaw, x.pitch, x.colour, x.intensity, x.shadows);
    if (v.lights.empty() && v.environment.empty() && !litSphere) add(v.mainYaw, v.mainPitch, glm::vec3(1.0f), v.mainIntensity, true);
    clampLighting(l);
    return l;
}

EeveeLighting presetLighting(Look look) {
    // Calibrated in Blender on a mid-grey (sRGB 128), a skin-tone and a dark Part: a mid-grey reads mid-grey under Studio,
    // the lit side is clearly brighter than the shadow side, nothing is blown out. Keep in step with sf_render.py's
    // preset_lights()/world_for(), which light a job that carries no lights of its own.
    EeveeLighting l;
    l.look = lookId(look);
    switch (look) {
    case Look::Rim:
        l.worldType = "colour";
        l.worldColour = {0.01f, 0.01f, 0.012f};
        l.worldStrength = 1.0f;
        l.lights = {lightFrom("area", {-0.9f, 0.5f, -1.0f}, 1000.0f, 1.2f, {1.0f, 1.0f, 1.0f}),
                    lightFrom("area", {0.9f, 0.4f, -1.0f}, 800.0f, 1.2f, {0.85f, 0.92f, 1.0f}),
                    lightFrom("area", {0.0f, 0.1f, 1.0f}, 45.0f, 2.0f, {1.0f, 1.0f, 1.0f})};
        break;
    case Look::Outdoor:
        l.worldType = "sky";
        l.worldColour = {1.0f, 1.0f, 1.0f};
        l.worldStrength = 0.7f;
        l.lights = {lightFrom("sun", {-0.5f, 0.8f, 0.6f}, 2.6f, 2.5f, {1.0f, 0.96f, 0.88f})};
        break;
    case Look::StudioClay: {
        // The viewport's built-in Studio clay itself (core/LightingPreset.cpp: a member's setup on the bundled Photo Studio
        // environment turned to 180 degrees, key 0.45 / blue rim 2.16 / pale-blue fill 0.06, ACES, -0.3 EV): one set of numbers
        // for the view and the render, read here and never copied, as "Use viewport lighting" turns that view into Eevee
        // options: the same environment light, lights (key, fill, rim; its sRGB colours here linear) and exposure. The
        // environment's big soft box is the warm key the look reads by; the rim gives the blue edge.
        ViewportLighting v;
        if (const LightingPreset* clay = findBuiltinLightingPreset("Studio clay")) {
            auto linear = [](float c) { return c <= 0.04045f ? c / 12.92f : std::pow((c + 0.055f) / 1.055f, 2.4f); };
            for (const char* role : {"key", "fill", "rim"})
                for (const LightingLight& x : clay->lights)
                    if (x.role == role)
                        v.lights.push_back({x.yaw, x.pitch, {linear(x.color[0]), linear(x.color[1]), linear(x.color[2])},
                                            x.intensity, x.shadows});
            v.environment = clay->environment;
            v.toneMap = toneMapId(clay->toneMap);
            v.exposure = clay->exposure;
            v.environmentRotation = clay->rotation;
        }
        { // the view scales its lights by this (render/Renderer.cpp viewLightsBalance: keep in step)
            float total = 0.0f, strongest = 0.0f;
            for (const ViewportLight& x : v.lights) {
                const float k = x.intensity * glm::dot(glm::clamp(x.colour, 0.0f, 1.0f), glm::vec3(0.2126f, 0.7152f, 0.0722f));
                total += k, strongest = std::max(strongest, k);
            }
            const float cap = std::max(strongest, 1.0f);
            v.balance = total > cap ? cap / total : 1.0f;
        }
        l = lightingFromViewport(v, l);
        l.look = lookId(look);
        return l;
    }
    case Look::Studio:
    default:
        l.worldType = "colour";
        l.worldColour = {0.62f, 0.62f, 0.62f};
        l.worldStrength = 0.25f;
        l.lights = {lightFrom("area", {-0.8f, 0.9f, 1.0f}, 155.0f, 1.6f, {1.0f, 0.98f, 0.95f}),
                    lightFrom("area", {1.0f, 0.1f, 0.8f}, 35.0f, 1.6f, {0.95f, 0.97f, 1.0f}),
                    lightFrom("area", {0.3f, 0.8f, -1.0f}, 120.0f, 1.2f, {1.0f, 1.0f, 1.0f})};
        break;
    }
    return l;
}

EeveeLighting presetLighting(const std::string& id) {
    Look look = Look::Studio;
    parseLook(id, look);
    return presetLighting(look);
}

void clampLighting(EeveeLighting& l) {
    if (Look ignored; !parseLook(l.look, ignored)) l.look = "studio";
    if (!isViewTransform(l.viewTransform)) l.viewTransform = "standard";
    if (!isWorldType(l.worldType)) l.worldType = "colour";
    if (l.environment.empty() || l.environment.size() > 256) l.environment = "studio";
    l.exposure = clampf(l.exposure, -10.0f, 10.0f);
    for (int i = 0; i < 3; ++i) l.worldColour[i] = clampf(l.worldColour[i], 0.0f, 100.0f);
    l.worldStrength = clampf(l.worldStrength, 0.0f, 100.0f);
    l.worldRotation = clampf(l.worldRotation, -360.0f, 360.0f);
    l.lightStrength = clampf(l.lightStrength, 0.0f, 20.0f);
    l.lightAngle = clampf(l.lightAngle, -360.0f, 360.0f);
    if (l.lights.size() > size_t(kMaxEeveeLights)) l.lights.resize(size_t(kMaxEeveeLights));
    for (EeveeLight& x : l.lights) {
        if (x.kind != "area" && x.kind != "sun" && x.kind != "point") x.kind = "area";
        x.azimuth = clampf(x.azimuth, -360.0f, 360.0f);
        x.elevation = clampf(x.elevation, -90.0f, 90.0f);
        x.distance = clampf(x.distance, 1.0f, 20.0f);
        x.power = clampf(x.power, 0.0f, x.kind == "sun" ? 100.0f : 100000.0f);
        x.size = clampf(x.size, 0.0f, x.kind == "sun" ? 30.0f : 10.0f);
        for (int i = 0; i < 3; ++i) x.colour[i] = clampf(x.colour[i], 0.0f, 1.0f);
    }
}

Json lightingToJson(const EeveeLighting& l) {
    Json j = Json::object();
    j.set("look", l.look);
    j.set("exposure", double(l.exposure));
    j.set("view_transform", l.viewTransform);
    j.set("light_strength", double(l.lightStrength));
    j.set("light_angle", double(l.lightAngle));
    Json w = Json::object();
    w.set("type", l.worldType);
    w.set("environment", l.environment);
    w.set("colour", vec3ToJson(l.worldColour));
    w.set("strength", double(l.worldStrength));
    w.set("rotation", double(l.worldRotation));
    j.set("world", w);
    Json lights = Json::array();
    for (const EeveeLight& x : l.lights) lights.push(lightToJson(x));
    j.set("lights", lights);
    return j;
}

EeveeLighting lightingFromJson(const Json& j, const EeveeLighting& base) {
    EeveeLighting l = base;
    if (!j.isObject()) return l;
    if (j["look"].isString()) l.look = j["look"].asString();
    l.exposure = float(j["exposure"].asNumber(l.exposure));
    if (j["view_transform"].isString()) l.viewTransform = j["view_transform"].asString();
    l.lightStrength = float(j["light_strength"].asNumber(l.lightStrength));
    l.lightAngle = float(j["light_angle"].asNumber(l.lightAngle));
    const Json& w = j["world"];
    if (w.isObject()) {
        if (w["type"].isString()) l.worldType = w["type"].asString();
        if (w["environment"].isString()) l.environment = w["environment"].asString();
        l.worldColour = vec3From(w["colour"], l.worldColour);
        l.worldStrength = float(w["strength"].asNumber(l.worldStrength));
        l.worldRotation = float(w["rotation"].asNumber(l.worldRotation));
    }
    if (j["lights"].isArray()) {
        l.lights.clear();
        for (const Json& x : j["lights"].items()) {
            if (l.lights.size() >= size_t(kMaxEeveeLights)) break;
            if (x.isObject()) l.lights.push_back(lightFromJson(x, EeveeLight{}));
        }
    }
    clampLighting(l);
    return l;
}

EeveeLighting documentLighting(const Document& doc, const std::string& lookId) {
    const EeveeLighting base = presetLighting(lookId);
    const Json& saved = doc.projectSettings["render_eevee"];
    return saved.isObject() ? lightingFromJson(saved, base) : base;
}

void storeDocumentLighting(Document& doc, const EeveeLighting& l) {
    if (!doc.projectSettings.isObject()) doc.projectSettings = Json::object();
    const Json j = lightingToJson(l);
    if (doc.projectSettings.has("render_eevee") && doc.projectSettings["render_eevee"].dump() == j.dump()) return;
    doc.projectSettings.set("render_eevee", j);
    doc.modified = true;
}

std::vector<ParamSpec> eeveeParams() {
    using T = ParamSpec::Type;
    return {
        {"exposure", T::Number, "Eevee exposure in EV (-10 to 10). Default 0.", false},
        {"view_transform", T::String, "Eevee colour management: standard (default), filmic or agx.", false},
        {"light_strength", T::Number, "Eevee: a multiplier over every light's power (0-20). Default 1.", false},
        {"light_angle", T::Number, "Eevee: turn every light this many degrees around the model (+ to the right).", false},
        {"world", T::String,
         "Eevee world: colour (a flat colour), sky, sunset, overcast, softboxes (built-in environments) or hdri (the light of a "
         "viewport environment, see hdri).",
         false},
        {"hdri", T::String,
         "Eevee: the viewport environment an hdri world takes its light from (its id or name, e.g. studio or photo_studio; "
         "sets world=hdri). Its light goes to Blender smoothed, without sharp reflections.",
         false},
        {"world_strength", T::Number, "Eevee world strength (0-100).", false},
        {"world_colour", T::String, "Eevee world colour (a flat world's colour, else the environment's tint): #rrggbb or r,g,b.", false},
        {"hdri_rotation", T::Number, "Eevee environment rotation in degrees (sunset and softboxes have a bright side).", false},
        {"lights", T::String,
         "Eevee lights as a JSON array (at most 8, replaces the project's): [{\"kind\":\"area|sun|point\",\"on\":true,"
         "\"azimuth\":-40,\"elevation\":35,\"distance\":4,\"power\":190,\"size\":1.6,\"colour\":[1,1,1],\"shadow\":true}]. Azimuth 0 is in front "
         "of the model, + to the right; power is watts for a model of radius 1 (the sun: strength); size is in model radii "
         "(the sun: degrees).",
         false}};
}

std::string applyEeveeArgs(EeveeLighting& l, const Args& a) {
    if (a.count("look")) {
        Look look;
        if (!parseLook(argString(a, "look"), look)) return "look must be studio, rim, outdoor or studio_clay";
        l = presetLighting(look);
    }
    if (a.count("exposure")) l.exposure = float(argNumber(a, "exposure", 0.0));
    if (a.count("view_transform")) {
        l.viewTransform = argString(a, "view_transform");
        if (!isViewTransform(l.viewTransform)) return "view_transform must be standard, filmic or agx";
    }
    if (a.count("light_strength")) l.lightStrength = float(argNumber(a, "light_strength", 1.0));
    if (a.count("light_angle")) l.lightAngle = float(argNumber(a, "light_angle", 0.0));
    if (a.count("world")) {
        l.worldType = argString(a, "world");
        if (!isWorldType(l.worldType)) return "world must be colour, sky, sunset, overcast, softboxes or hdri";
    }
    if (a.count("hdri")) {
        const int e = findEnvironment(argString(a, "hdri"));
        if (e < 0) return "hdri must be one of the viewport's environments (Material > Viewport Shading)";
        l.environment = environments()[size_t(e)].id;
        l.worldType = "hdri";
    }
    if (a.count("world_strength")) l.worldStrength = float(argNumber(a, "world_strength", l.worldStrength));
    if (a.count("world_colour") && !parseColour(argString(a, "world_colour"), l.worldColour)) return "world_colour must be #rrggbb or r,g,b";
    if (a.count("hdri_rotation")) l.worldRotation = float(argNumber(a, "hdri_rotation", 0.0));
    if (a.count("lights")) {
        Json j;
        std::string err;
        if (!Json::parseStrict(argString(a, "lights"), j, err) || !j.isArray()) return "lights must be a JSON array of lights";
        if (j.items().size() > size_t(kMaxEeveeLights)) return "at most " + std::to_string(kMaxEeveeLights) + " lights";
        l.lights.clear();
        for (const Json& x : j.items()) {
            if (!x.isObject()) return "each light must be a JSON object";
            if (x["kind"].isString() && x["kind"].asString() != "area" && x["kind"].asString() != "sun" && x["kind"].asString() != "point")
                return "a light's kind must be area, sun or point";
            l.lights.push_back(lightFromJson(x, EeveeLight{}));
        }
    }
    clampLighting(l);
    return {};
}

namespace {
const glm::vec3 kClay(0.72f, 0.68f, 0.62f); // the clay a Part without paint goes to Blender as (io/UsdIO.cpp)
} // namespace

void litSphereLighting(const ViewportLighting& v, EeveeLighting& l) {
    constexpr int kSize = 64;
    const std::vector<uint8_t> px = generateLitSphere(v.litSphere, kSize);
    if (px.size() < size_t(kSize) * kSize * 4) return;
    // The view's turn of the Lit Sphere (render/Renderer.cpp lightRotation): yaw about up, then pitch about the side axis.
    const float y = v.mainYaw * kPi / 180.0f, p = v.mainPitch * kPi / 180.0f;
    const glm::mat3 yaw(glm::vec3(std::cos(y), 0.0f, -std::sin(y)), glm::vec3(0.0f, 1.0f, 0.0f), glm::vec3(std::sin(y), 0.0f, std::cos(y)));
    const glm::mat3 pitch(glm::vec3(1.0f, 0.0f, 0.0f), glm::vec3(0.0f, std::cos(p), -std::sin(p)), glm::vec3(0.0f, std::sin(p), std::cos(p)));
    const glm::mat3 turn = yaw * pitch;
    // What the image shows per normal facing the camera (the only ones on screen), as light on our clay: the view shows the
    // image's colour as the clay's (x intensity + ambient, its shader), Blender's clay is kClay.
    std::vector<glm::vec3> normals, light;
    for (int j = 0; j < kSize; ++j)
        for (int i = 0; i < kSize; ++i) {
            const float x = (float(i) + 0.5f) / kSize * 2.0f - 1.0f, yy = (float(j) + 0.5f) / kSize * 2.0f - 1.0f;
            const float r2 = x * x + yy * yy;
            if (r2 > 0.96f) continue;
            const uint8_t* c = &px[(size_t(j) * kSize + size_t(i)) * 4];
            glm::vec3 mc;
            for (int k = 0; k < 3; ++k) mc[k] = std::pow(float(c[k]) / 255.0f, 2.2f) * v.mainIntensity + v.mainAmbient * 0.6f;
            normals.push_back(turn * glm::vec3(x / 0.99f, yy / 0.99f, std::sqrt(std::max(0.0f, 1.0f - r2 / 0.98f))));
            light.push_back(mc / kClay);
        }
    if (normals.empty()) return;
    // The flat world (radiance A) and one light (irradiance E from d) that come closest: Lambert gives A + E max(0, n.d) / pi.
    // Each direction on a 5 degree grid, A and E by least squares per channel (never below 0).
    const double count = double(normals.size());
    glm::dvec3 sumI(0.0), sumII(0.0);
    for (const glm::vec3& c : light) sumI += glm::dvec3(c), sumII += glm::dvec3(c) * glm::dvec3(c);
    double best = 1e300;
    glm::vec3 bestD(0.0f, 0.0f, 1.0f), bestA(0.0f), bestE(0.0f);
    for (int az = -180; az < 180; az += 5)
        for (int el = -40; el <= 85; el += 5) {
            const float a = float(az) * kPi / 180.0f, e = float(el) * kPi / 180.0f;
            const glm::vec3 d(std::sin(a) * std::cos(e), std::sin(e), std::cos(a) * std::cos(e));
            double sf = 0.0, sff = 0.0;
            glm::dvec3 sfi(0.0);
            for (size_t i = 0; i < normals.size(); ++i) {
                const double f = std::max(0.0f, glm::dot(normals[i], d)) / kPi;
                sf += f, sff += f * f, sfi += f * glm::dvec3(light[i]);
            }
            double err = 0.0;
            glm::vec3 A, E;
            for (int k = 0; k < 3; ++k) {
                const double det = count * sff - sf * sf;
                double ek = det > 1e-12 ? (count * sfi[k] - sf * sumI[k]) / det : 0.0, ak = (sumI[k] - ek * sf) / count;
                if (ek < 0.0) ek = 0.0, ak = sumI[k] / count;
                if (ak < 0.0) ak = 0.0, ek = sff > 1e-12 ? std::max(0.0, sfi[k] / sff) : 0.0;
                // sum of (a + e f - I)^2, expanded over the sums
                err += sumII[k] + count * ak * ak + ek * ek * sff - 2.0 * ak * sumI[k] - 2.0 * ek * sfi[k] + 2.0 * ak * ek * sf;
                A[k] = float(ak), E[k] = float(ek);
            }
            if (err < best) best = err, bestD = d, bestA = A, bestE = E;
        }
    // Eevee's ambient occlusion and the soft key's fall-off over the model take about this much that the image does not
    // (Blender 5.2, Soft Clay on a head: the face 9% darker without it).
    constexpr float kGain = 1.22f;
    bestA *= kGain, bestE *= kGain;
    l.worldType = "colour";
    l.worldStrength = 1.0f;
    l.worldColour = bestA;
    l.exposure = 0.0f;
    l.viewTransform = "standard";
    const float top = std::max({bestE.x, bestE.y, bestE.z});
    if (top < 1e-4f) return;
    EeveeLight x = lightFrom("area", bestD, top * kWattsPerViewIntensity / kPi, 2.0f, bestE / top);
    x.shadow = true;
    l.lights.insert(l.lights.begin(), x);
}

std::array<glm::vec3, 9> environmentRadiance(const std::string& id, std::string* used) {
    // (the main thread builds render jobs; the lock only keeps the cache whole)
    static std::mutex lock;
    static std::map<std::string, std::array<glm::vec3, 9>> cache;
    static uint32_t revision = 0;
    std::lock_guard<std::mutex> hold(lock);
    if (revision != environmentsRevision()) cache.clear(), revision = environmentsRevision();
    int index = findEnvironment(id);
    for (int attempt = 0; attempt < 2; ++attempt) {
        if (index < 0) index = findEnvironment("studio"); // (the generated one: it always loads)
        const std::string key = index >= 0 ? environments()[size_t(index)].id : std::string("studio");
        if (auto it = cache.find(key); it != cache.end()) {
            if (used) *used = key;
            return it->second;
        }
        EnvImage env;
        std::string error;
        if (index >= 0 ? loadEnvironment(index, env, error) : (env = studioEnvironment(), true)) {
            while (env.width > 128) env = downsample(env); // (the low bands don't need the detail, as the view's own SH)
            // irradianceSH9 is the radiance's SH with the cosine lobe over pi applied per band (1, 2/3, 1/4): undone here.
            const SH9 irr = irradianceSH9(env);
            const float band[9] = {1.0f, 1.5f, 1.5f, 1.5f, 4.0f, 4.0f, 4.0f, 4.0f, 4.0f};
            std::array<glm::vec3, 9> out{};
            for (int i = 0; i < 9; ++i) out[size_t(i)] = irr.c[size_t(i)] * band[i];
            cache[key] = out;
            if (used) *used = key;
            return out;
        }
        index = -1;
    }
    if (used) *used = "studio";
    return {};
}

std::string lightingJobFields(const EeveeLighting& in, const std::array<glm::vec3, 9>* sh) {
    EeveeLighting l = in;
    clampLighting(l);
    std::string s;
    s += "  \"exposure\": " + num(l.exposure) + ",\n";
    s += "  \"view_transform\": \"" + l.viewTransform + "\",\n";
    const bool hdri = l.worldType == "hdri" && sh;
    s += "  \"world\": {\"type\": \"" + (hdri || l.worldType != "hdri" ? l.worldType : std::string("colour")) + "\", \"colour\": " +
         vec3Json(l.worldColour) + ", \"strength\": " + num(l.worldStrength) + ", \"rotation\": " + num(l.worldRotation);
    if (hdri) {
        s += ", \"sh\": [";
        for (size_t i = 0; i < 9; ++i) s += (i ? ", " : "") + vec3Json((*sh)[i]);
        s += "]";
    }
    s += "},\n";
    s += "  \"lights\": [";
    for (size_t i = 0; i < l.lights.size(); ++i) {
        const EeveeLight& x = l.lights[i];
        float az = x.azimuth + l.lightAngle;
        az = std::fmod(az, 360.0f);
        s += std::string(i ? ",\n    " : "\n    ") + "{\"kind\": \"" + x.kind + "\", \"on\": " + (x.on ? "true" : "false") +
             ", \"azimuth\": " + num(az) + ", \"elevation\": " + num(x.elevation) + ", \"distance\": " + num(x.distance) +
             ", \"power\": " + num(std::min(double(x.power) * l.lightStrength, 1e6)) + ", \"size\": " + num(x.size) +
             ", \"colour\": " + vec3Json(x.colour) + ", \"shadow\": " + (x.shadow ? "true" : "false") + "}";
    }
    s += l.lights.empty() ? "],\n" : "\n  ],\n";
    return s;
}

} // namespace sf::renderbridge::blender
