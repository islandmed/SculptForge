// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/LitMaterial.h"

#include "core/Json.h"
#include "core/Mesh.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace sf {

namespace {

const glm::vec3 kKey = glm::normalize(glm::vec3(-0.45f, 0.6f, 0.65f));
const glm::vec3 kFill = glm::normalize(glm::vec3(0.75f, -0.15f, 0.45f));

float luma(const glm::vec3& c) { return 0.2126f * c.x + 0.7152f * c.y + 0.0722f * c.z; }
float smooth(float a, float b, float x) {
    const float t = std::clamp((x - a) / (b - a), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

// Studio environment radiance in direction `r` (y up, z towards the viewer).
glm::vec3 environment(const glm::vec3& r, float roughness, LitMaterial::Env style) {
    glm::vec3 skyTop(0.22f, 0.26f, 0.32f), skyHorizon(0.75f, 0.8f, 0.85f), groundTop(0.12f, 0.11f, 0.1f), groundBottom(0.03f);
    float boxStrength = 3.0f, stripStrength = 1.0f;
    glm::vec3 boxColor(1.0f), stripColor(0.6f, 0.65f, 0.7f);
    switch (style) {
    case LitMaterial::Env::Studio: break;
    case LitMaterial::Env::Warm:
        skyTop = {0.28f, 0.2f, 0.17f}; skyHorizon = {1.0f, 0.62f, 0.34f}; groundTop = {0.16f, 0.1f, 0.06f};
        groundBottom = {0.04f, 0.025f, 0.015f}; boxColor = {1.0f, 0.85f, 0.65f}; stripColor = {0.45f, 0.5f, 0.7f};
        break;
    case LitMaterial::Env::Dark: // a black room with two strip lights: high contrast, the metal's edges read
        skyTop = {0.012f, 0.014f, 0.02f}; skyHorizon = {0.1f, 0.11f, 0.13f}; groundTop = {0.03f, 0.03f, 0.03f};
        groundBottom = {0.004f, 0.004f, 0.004f}; boxStrength = 6.0f; stripStrength = 2.5f; stripColor = {0.7f, 0.8f, 1.0f};
        break;
    case LitMaterial::Env::Outdoor:
        skyTop = {0.16f, 0.32f, 0.78f}; skyHorizon = {0.85f, 0.9f, 0.95f}; groundTop = {0.3f, 0.24f, 0.15f};
        groundBottom = {0.08f, 0.065f, 0.04f}; boxColor = {1.0f, 0.96f, 0.88f}; boxStrength = 4.0f; stripStrength = 0.3f;
        break;
    case LitMaterial::Env::Soft: // an overcast room: no hard light, only broad gradients
        skyTop = {0.5f, 0.52f, 0.56f}; skyHorizon = {0.8f, 0.8f, 0.8f}; groundTop = {0.3f, 0.29f, 0.28f};
        groundBottom = {0.12f, 0.12f, 0.12f}; boxStrength = 0.5f; stripStrength = 0.2f;
        break;
    }
    const float soft = 0.04f + roughness * 0.5f;
    const float up = r.y;
    const glm::vec3 sky = glm::mix(skyHorizon, skyTop, std::sqrt(std::max(up, 0.0f)));
    const glm::vec3 ground = glm::mix(groundTop, groundBottom, std::sqrt(std::max(-up, 0.0f)));
    const float t = std::clamp(up / soft * 0.5f + 0.5f, 0.0f, 1.0f);
    glm::vec3 c = glm::mix(ground, sky, t * t * (3.0f - 2.0f * t));
    const float box = std::pow(std::max(glm::dot(r, kKey), 0.0f), 30.0f / (1.0f + 20.0f * roughness));
    const float strip = std::pow(std::max(glm::dot(r, kFill), 0.0f), 60.0f / (1.0f + 20.0f * roughness));
    c += boxColor * boxStrength * box + stripColor * stripStrength * strip;
    return c;
}

// Built for reading the surface while sculpting: a strong key from the upper left, little ambient so forms don't
// flatten, a crisp highlight that catches every undulation, only a hint of rim and no fresnel glow.
glm::vec3 shadeSculpt(const LitMaterial& m, const glm::vec3& n) {
    const glm::vec3 v(0.0f, 0.0f, 1.0f);
    const glm::vec3 key = glm::normalize(glm::vec3(-0.4f, 0.65f, 0.65f));
    const glm::vec3 fill = glm::normalize(glm::vec3(0.75f, -0.3f, 0.6f));
    const float diff = std::max((glm::dot(n, key) + 0.1f) / 1.1f, 0.0f);
    const float fd = std::max(glm::dot(n, fill), 0.0f);
    const float hemi = 0.04f + 0.04f * (0.5f + 0.5f * n.y);
    const glm::vec3 light = 1.6f * std::pow(diff, 2.5f) + 0.5f * fd * fd * glm::vec3(0.85f, 0.9f, 1.0f) + glm::vec3(hemi);
    const float nh = std::max(glm::dot(n, glm::normalize(key + v)), 0.0f);
    const float spec = (0.3f * std::pow(nh, 80.0f) + 0.25f * std::pow(nh, 12.0f)) * std::min(1.0f, diff * 4.0f);
    const float fillSpec = 0.07f * std::pow(std::max(glm::dot(n, glm::normalize(fill + v)), 0.0f), 40.0f);
    const float rim = std::pow(1.0f - std::max(n.z, 0.0f), 4.0f) * 0.1f;
    return m.albedo * light + glm::vec3(spec) + glm::vec3(0.8f, 0.85f, 0.95f) * (fillSpec + rim);
}

// The default: matte studio clay, built so a sculpted stroke reads at once (see the notes in git history).
glm::vec3 shadeSoftClay(const LitMaterial& m, const glm::vec3& n) {
    const glm::vec3 v(0.0f, 0.0f, 1.0f);
    const glm::vec3 key = glm::normalize(glm::vec3(-0.55f, 0.68f, 0.55f));
    const glm::vec3 fill = glm::normalize(glm::vec3(0.85f, -0.2f, 0.35f));
    const float k = std::max(glm::dot(n, key) * 0.92f + 0.08f, 0.0f);
    const float diff = std::pow(k, 2.4f);
    const float fd = std::max((glm::dot(n, fill) + 0.25f) / 1.25f, 0.0f);
    const float up = 0.5f + 0.5f * n.y;
    const glm::vec3 ambient = glm::mix(glm::vec3(0.13f, 0.115f, 0.1f), glm::vec3(0.07f, 0.075f, 0.085f), std::sqrt(up));
    const glm::vec3 light = 1.3f * diff * glm::vec3(1.0f, 0.97f, 0.93f) + 0.3f * fd * fd * glm::vec3(0.9f, 0.93f, 1.0f) + ambient;
    const float nh = std::max(glm::dot(n, glm::normalize(key + v)), 0.0f);
    const float sheen = (0.03f * std::pow(nh, 8.0f) + 0.09f * std::pow(nh, 30.0f)) * std::min(1.0f, k * 3.0f);
    const float grazing = std::pow(1.0f - std::max(n.z, 0.0f), 3.0f);
    const float len = std::sqrt(n.x * n.x + n.y * n.y);
    const float side = len > 1e-4f ? std::clamp((n.x * 0.8f - n.y * 0.6f) / len, 0.0f, 1.0f) : 0.0f;
    const glm::vec3 rim = (0.05f + 0.2f * side) * grazing * glm::vec3(0.82f, 0.88f, 1.0f);
    return m.albedo * light + glm::vec3(sheen) + rim;
}

// The dielectric part of the shared model (also the non-metal part of a partly metal look).
glm::vec3 shadeDielectric(const LitMaterial& m, const glm::vec3& n) {
    const glm::vec3 v(0.0f, 0.0f, 1.0f);
    const float nv = std::max(n.z, 0.0f);
    const glm::vec3 keyDir = glm::normalize(m.keyDir);
    const float ndl = glm::dot(n, keyDir);
    const float diff = std::max((ndl + m.wrap) / (1.0f + m.wrap), 0.0f);
    const float terminator = std::max(0.0f, 1.0f - std::abs(ndl - 0.05f) * 2.5f);
    const float fill = std::max(glm::dot(n, kFill), 0.0f) * m.fillStrength;
    const glm::vec3 hemi = m.sky * (0.5f + 0.5f * n.y) + m.ground * (0.5f - 0.5f * n.y);
    const glm::vec3 h = glm::normalize(keyDir + v);
    const float nh = std::max(glm::dot(n, h), 0.0f);
    const float rim = std::pow(1.0f - nv, m.rimPower);

    glm::vec3 c;
    float spec = m.specular * std::pow(nh, std::max(m.shininess, 0.0f));
    float sheen = m.spec2 * std::pow(nh, std::max(m.shin2, 0.0f));
    if (m.toonSteps >= 2) {
        // Hard bands: each boundary is a smoothstep of the light, so the bands share one edge softness.
        const int steps = std::min(m.toonSteps, 8);
        float t = 0.0f;
        for (int i = 1; i < steps; ++i) {
            const float edge = float(i) / float(steps);
            t += smooth(edge - m.toonSoftness, edge + m.toonSoftness, std::clamp(diff, 0.0f, 1.0f));
        }
        t /= float(steps - 1);
        c = m.albedo * glm::mix(m.shadow, m.keyColor, t);
        spec = m.specular * smooth(0.5f - m.toonSoftness, 0.5f + m.toonSoftness, std::pow(nh, std::max(m.shininess, 0.0f)));
        sheen = 0.0f;
    } else {
        const float lit = std::clamp(diff, 0.0f, 1.0f);
        const float shaped = m.diffuseExp == 2.0f ? diff * diff : std::pow(diff, m.diffuseExp);
        c = m.albedo * (shaped * 1.05f * m.keyColor + fill * m.fillColor + hemi);
        c += m.albedo * m.shadow * (1.0f - lit) * (1.0f - lit);
    }
    c += m.subsurface * terminator * 0.35f;
    if (m.translucency > 0.0f) // light passing through the body: a glow on the dark side, strongest where it is thin
        c += m.subsurface * m.translucency * (1.0f - std::clamp(diff, 0.0f, 1.0f)) * (0.35f + 0.65f * (1.0f - nv));
    c += m.highlight * (spec + sheen) + m.rim * rim;
    return c;
}

glm::vec3 shadeMetal(const LitMaterial& m, const glm::vec3& n) {
    const glm::vec3 v(0.0f, 0.0f, 1.0f);
    const float nv = std::max(n.z, 0.0f);
    const glm::vec3 r = 2.0f * n.z * n - v; // reflect(-v, n)
    const float fresnel = std::pow(1.0f - nv, 5.0f);
    const glm::vec3 f0 = m.albedo;
    const glm::vec3 e = environment(r, m.roughness, m.env);
    return e * m.metalTint * (f0 + (glm::vec3(1.0f) - f0) * fresnel);
}

} // namespace

glm::vec3 linearFromHex(unsigned hex) {
    return srgbToLinear({float((hex >> 16) & 255u) / 255.0f, float((hex >> 8) & 255u) / 255.0f, float(hex & 255u) / 255.0f});
}

glm::vec3 shadeLitMaterial(const LitMaterial& m, const glm::vec3& n) {
    if (m.mode == LitMaterial::Mode::NormalColor) {
        const glm::vec3 c = srgbToLinear(glm::clamp(n * 0.5f + 0.5f, 0.0f, 1.0f));
        return c * m.exposure;
    }
    glm::vec3 c;
    if (m.light == LitMaterial::Light::Sculpt) c = shadeSculpt(m, n);
    else if (m.light == LitMaterial::Light::SoftClay) c = shadeSoftClay(m, n);
    else {
        c = m.metal < 1.0f ? shadeDielectric(m, n) : glm::vec3(0.0f);
        if (m.metal > 0.0f) c = glm::mix(c, shadeMetal(m, n), m.metal);
    }
    const float nv = std::max(n.z, 0.0f);
    if (m.iridescence > 0.0f) {
        // Thin film: teal where the surface faces you, through violet, to gold at the edge.
        const float t = std::pow(1.0f - nv, 0.85f);
        const glm::vec3 teal(0.03f, 0.3f, 0.42f), violet(0.4f, 0.1f, 0.62f), gold(0.95f, 0.62f, 0.14f);
        const glm::vec3 film = t < 0.5f ? glm::mix(teal, violet, t * 2.0f) : glm::mix(violet, gold, t * 2.0f - 1.0f);
        const float body = 0.5f + luma(c) * 1.5f;
        c = glm::mix(c, film * body, m.iridescence);
    }
    if (m.fogAmount > 0.0f) c = glm::mix(c, m.fog, std::clamp(m.fogAmount * std::pow(1.0f - nv, 1.5f), 0.0f, 1.0f));
    if (m.outline > 0.0f) c = glm::mix(m.outlineColor, c, smooth(m.outline * 0.8f, m.outline, nv));
    if (m.saturation != 1.0f) c = glm::mix(glm::vec3(luma(c)), c, m.saturation);
    return c * m.exposure;
}

std::vector<uint8_t> generateLitMaterial(const LitMaterial& m, int size) {
    if (size <= 0) return {};
    std::vector<uint8_t> rgba(size_t(size) * size_t(size) * 4);
    for (int j = 0; j < size; ++j)
        for (int i = 0; i < size; ++i) {
            float x = (float(i) + 0.5f) / float(size) * 2.0f - 1.0f;
            float y = (float(j) + 0.5f) / float(size) * 2.0f - 1.0f;
            float r2 = x * x + y * y;
            if (r2 > 0.998f) { // outside the disk: repeat the rim so filtering at the edge stays clean
                const float k = std::sqrt(0.998f / r2);
                x *= k;
                y *= k;
                r2 = 0.998f;
            }
            const glm::vec3 n(x, y, std::sqrt(1.0f - r2));
            const glm::vec3 c = glm::clamp(linearToSrgb(glm::max(shadeLitMaterial(m, n), glm::vec3(0.0f))), 0.0f, 1.0f);
            uint8_t* px = rgba.data() + (size_t(j) * size_t(size) + size_t(i)) * 4;
            for (int k = 0; k < 3; ++k) px[k] = uint8_t(std::lround(c[k] * 255.0f));
            px[3] = 255;
        }
    return rgba;
}

// ---------------------------------------------------------------------------------------------------------------------
// Parameters: one table drives the editor, the JSON and the tests.

namespace {

struct ParamDef {
    LitParamInfo info;
    float LitMaterial::*f = nullptr;
    glm::vec3 LitMaterial::*v = nullptr;
};

#define F_(key, label, group, lo, hi, member) ParamDef{{key, label, group, lo, hi, 1}, &LitMaterial::member, nullptr}
#define C_(key, label, group, member) ParamDef{{key, label, group, 0.0f, 1.0f, 3}, nullptr, &LitMaterial::member}
#define CH_(key, label, group, hi, member) ParamDef{{key, label, group, 0.0f, hi, 3}, nullptr, &LitMaterial::member}
#define H_(key, lo, hi, member) ParamDef{{key, key, "Lighting", lo, hi, 3, false}, nullptr, &LitMaterial::member}

const std::vector<ParamDef>& paramDefs() {
    static const std::vector<ParamDef> defs = {
        C_("albedo", "Base colour", "Colour", albedo),
        C_("shadow", "Shadow colour", "Colour", shadow),
        CH_("subsurface", "Subsurface glow", "Colour", 2.0f, subsurface),
        F_("wrap", "Light wrap", "Colour", 0.0f, 1.5f, wrap),
        F_("translucency", "Glow through", "Colour", 0.0f, 2.0f, translucency),
        CH_("keyColor", "Key light colour", "Colour", 2.0f, keyColor),
        F_("exposure", "Brightness", "Colour", 0.2f, 3.0f, exposure),
        F_("saturation", "Colour strength", "Colour", 0.0f, 2.0f, saturation),
        F_("specular", "Highlight strength", "Highlight", 0.0f, 2.0f, specular),
        F_("shininess", "Highlight tightness", "Highlight", 1.0f, 400.0f, shininess),
        F_("spec2", "Sheen strength", "Highlight", 0.0f, 1.0f, spec2),
        F_("shin2", "Sheen spread", "Highlight", 1.0f, 60.0f, shin2),
        C_("highlight", "Highlight colour", "Highlight", highlight),
        C_("rim", "Rim colour", "Edge", rim),
        F_("rimPower", "Rim width", "Edge", 0.5f, 8.0f, rimPower),
        F_("outline", "Ink outline", "Edge", 0.0f, 0.6f, outline),
        F_("fogAmount", "Fade at the edge", "Edge", 0.0f, 1.0f, fogAmount),
        C_("fog", "Fade colour", "Edge", fog),
        F_("metal", "Metal", "Metal", 0.0f, 1.0f, metal),
        F_("roughness", "Reflection blur", "Metal", 0.0f, 1.0f, roughness),
        C_("metalTint", "Reflection tint", "Metal", metalTint),
        F_("iridescence", "Colour shift", "Style", 0.0f, 1.0f, iridescence),
        F_("toonSoftness", "Band softness", "Style", 0.002f, 0.2f, toonSoftness),
        F_("fillStrength", "Fill light", "Style", 0.0f, 1.0f, fillStrength),
        F_("diffuseExp", "Light falloff", "Style", 1.0f, 5.0f, diffuseExp),
        H_("fillColor", 0.0f, 2.0f, fillColor),
        H_("sky", 0.0f, 2.0f, sky),
        H_("ground", 0.0f, 2.0f, ground),
        H_("keyDir", -1.0f, 1.0f, keyDir),
        H_("outlineColor", 0.0f, 1.0f, outlineColor),
    };
    return defs;
}
#undef F_
#undef C_
#undef CH_
#undef H_

const char* const kEnvNames[] = {"studio", "warm", "dark", "outdoor", "soft"};
const char* const kLightNames[] = {"shared", "sculpt", "softclay"};

} // namespace

const std::vector<LitParamInfo>& litMaterialParams() {
    static const std::vector<LitParamInfo> list = [] {
        std::vector<LitParamInfo> l;
        for (const ParamDef& d : paramDefs())
            if (d.info.editor) l.push_back(d.info);
        return l;
    }();
    return list;
}

bool litMaterialGet(const LitMaterial& m, const std::string& key, int component, float& out) {
    for (const ParamDef& d : paramDefs()) {
        if (key != d.info.key) continue;
        if (d.f) out = m.*(d.f);
        else out = (m.*(d.v))[std::clamp(component, 0, 2)];
        return true;
    }
    return false;
}

bool litMaterialSet(LitMaterial& m, const std::string& key, int component, float value) {
    for (const ParamDef& d : paramDefs()) {
        if (key != d.info.key) continue;
        if (!std::isfinite(value)) return true; // ignored, but a known key
        value = std::clamp(value, d.info.lo, d.info.hi);
        if (d.f) m.*(d.f) = value;
        else (m.*(d.v))[std::clamp(component, 0, 2)] = value;
        return true;
    }
    return false;
}

std::string litMaterialToJson(const LitMaterial& m) {
    Json j = Json::object();
    j.set("name", std::string(m.name ? m.name : ""));
    j.set("family", std::string(m.family ? m.family : ""));
    for (const ParamDef& d : paramDefs()) {
        if (d.f) j.set(d.info.key, double(m.*(d.f)));
        else {
            Json a = Json::array();
            for (int k = 0; k < 3; ++k) a.push(double((m.*(d.v))[k]));
            j.set(d.info.key, a);
        }
    }
    j.set("toonSteps", m.toonSteps);
    j.set("env", std::string(kEnvNames[int(m.env)]));
    j.set("light", std::string(kLightNames[int(m.light)]));
    j.set("normalColor", m.mode == LitMaterial::Mode::NormalColor);
    j.set("cavityCrease", double(m.cavity.crease));
    j.set("cavityRidge", double(m.cavity.ridge));
    return j.dump();
}

bool litMaterialFromJson(const std::string& json, LitMaterial& out, std::string& error) {
    Json j;
    if (!Json::parse(json, j, error)) return false;
    if (!j.isObject()) {
        error = "A material is a JSON object";
        return false;
    }
    LitMaterial m;
    for (const ParamDef& d : paramDefs()) {
        const Json& v = j[d.info.key];
        if (d.f) {
            if (v.isNumber()) litMaterialSet(m, d.info.key, 0, float(v.asNumber()));
        } else if (v.isArray()) {
            for (size_t k = 0; k < 3 && k < v.size(); ++k)
                if (v[k].isNumber()) litMaterialSet(m, d.info.key, int(k), float(v[k].asNumber()));
        }
    }
    if (j["toonSteps"].isNumber()) m.toonSteps = std::clamp(int(j["toonSteps"].asNumber()), 0, 8);
    if (j["env"].isString())
        for (int e = 0; e < 5; ++e)
            if (j["env"].asString() == kEnvNames[e]) m.env = LitMaterial::Env(e);
    if (j["light"].isString())
        for (int e = 0; e < 3; ++e)
            if (j["light"].asString() == kLightNames[e]) m.light = LitMaterial::Light(e);
    m.mode = j["normalColor"].asBool() ? LitMaterial::Mode::NormalColor : LitMaterial::Mode::Shaded;
    if (j["cavityCrease"].isNumber()) m.cavity.crease = std::clamp(float(j["cavityCrease"].asNumber()), 0.0f, 1.0f);
    if (j["cavityRidge"].isNumber()) m.cavity.ridge = std::clamp(float(j["cavityRidge"].asNumber()), 0.0f, 1.0f);
    out = m;
    return true;
}

} // namespace sf
