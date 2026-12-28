// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The colour of a place on the held picture when its normal turns: every lit material of the view (Renderer.cpp, kMeshFS), for the strokes that
// move the picture and not the mesh. addedLights .. pbrShade are the mesh shader's own, word for word (tools/dev/check_gles_shaders.py compares
// them); studio lighting and the Lit Sphere are its main().
//
//   vec3 reshaded(vec3 held, ivec2 pixel, vec3 n0, vec3 v0, vec3 n1, vec3 v1)
//
// held: what the picture shows (display values), pixel: where it was taken from; n0, v0: the normal (view space, unit) and viewRay() there at
// the press, n1, v1: now. What the shader can't work out from the normal (shadows, the mask's tint, a glow) stays in as the share of
// the light it was at the press. With the turned normal the same as the first the picture stays as it is.
//
// The surface's colour, roughness and metal are one for the whole Part, unless the shader is built with PICTURE_VALUES defined and, before this block,
//   void pictureValues(ivec2 pixel, inout vec3 colour, inout float rough, inout float metal, inout float curvature);
#pragma once

#include "render/GL.h"

#include <glm/glm.hpp>

#include <array>

namespace sf {

struct PictureMaterial {
    enum class Kind : uint8_t { LitSphere, Studio, Pbr };
    Kind kind = Kind::LitSphere;
    GLuint litsphere = 0;
    glm::mat3 lightRot{1.0f};            // lightRotation()
    glm::vec2 lightLevels{1.0f, 0.0f};   // intensity, ambient
    glm::vec3 colour{1.0f};              // Lit Sphere: what tints it; else the base colour (linear)
    int lights = 0;                      // the added ones, as the mesh shader has them
    std::array<glm::vec3, 4> lightDirs{}, lightColours{};
    // PBR
    GLuint environment = 0, brdf = 0;
    float cavity = 0.0f; // RenderSettings::pbrCavity; felt where the shader knows the curvature
    float rough = 0.45f, metal = 0.0f, environmentLevels = 0.0f, exposure = 0.0f;
    int toneMap = 0;
    std::array<glm::vec3, 9> sh{};
    glm::mat3 viewToEnvironment{1.0f};
    bool operator==(const PictureMaterial&) const = default;
    bool drawable() const { return kind == Kind::Studio || (kind == Kind::Pbr ? environment && brdf : litsphere != 0); } // its textures are there
};
struct PictureShadeUnits { int litsphere = 0, environment = 0, brdf = 0; }; // texture units of the caller's that are free: three different ones
// Sets the block's uniforms in `prog`, which is the one in use, and binds its textures. False: the material can't be drawn (its texture is missing).
bool setPictureShade(GLuint prog, const PictureMaterial& m, const PictureShadeUnits& units);

inline const char* kPictureShadeSH = R"(
uniform int uShadeKind;        // PictureMaterial::Kind
uniform sampler2D uLitSphereTex;
uniform mat3 uLightRot;
uniform vec2 uLightLevels;
uniform vec3 uShadeColour;
uniform int uLightCount;
uniform vec3 uLightDir[4];
uniform vec3 uLightCol[4];
uniform sampler2D uEnvTex;
uniform sampler2D uBrdfLut;
uniform vec3 uSH[9];
uniform mat3 uViewToEnv;
uniform float uEnvLevels;
uniform float uExposure;
uniform int uToneMap;
uniform vec2 uMaterial;
uniform float uPbrCavity;
vec3 addedLights(vec3 n, vec3 v, vec3 albedo, float shine) {
    vec3 sum = vec3(0.0);
    for (int i = 0; i < uLightCount; ++i) {
        vec3 L = uLightDir[i];
        float ndl = max(dot(n, L), 0.0);
        // (the highlight fades out as the surface turns away from the light: no glint from a light behind it)
        float sp = pow(max(dot(n, normalize(L + v)), 0.0), shine) * 0.18 * smoothstep(0.0, 0.08, dot(n, L));
        sum += uLightCol[i] * (albedo * ndl * 0.55 + sp);
    }
    return sum;
}
vec3 envSample(vec3 dirView, float lod) {
    vec3 d = uViewToEnv * dirView;
    vec2 uv = vec2(atan(d.x, -d.z) / 6.2831853 + 0.5, acos(clamp(d.y, -1.0, 1.0)) / 3.14159265);
    return textureLod(uEnvTex, uv, lod).rgb;
}
vec3 shIrradiance(vec3 dirView) {
    vec3 d = uViewToEnv * dirView;
    vec3 r = uSH[0] * 0.282095 + uSH[1] * (0.488603 * d.y) + uSH[2] * (0.488603 * d.z) + uSH[3] * (0.488603 * d.x) +
             uSH[4] * (1.092548 * d.x * d.y) + uSH[5] * (1.092548 * d.y * d.z) + uSH[6] * (0.315392 * (3.0 * d.z * d.z - 1.0)) +
             uSH[7] * (1.092548 * d.x * d.z) + uSH[8] * (0.546274 * (d.x * d.x - d.y * d.y));
    return max(r, vec3(0.0));
}
vec3 toneMapped(vec3 c) {
    c = max(c, vec3(0.0));
    if (uToneMap == 0) return clamp((c * (2.51 * c + 0.03)) / (c * (2.43 * c + 0.59) + 0.14), 0.0, 1.0);
    if (uToneMap == 1) {
        mat3 inset = mat3(0.842479, 0.0423282, 0.0423756, 0.0784336, 0.878468, 0.0784336, 0.0792237, 0.0791661, 0.879142);
        mat3 outset = mat3(1.19688, -0.0528968, -0.0529716, -0.0980209, 1.15190, -0.0980435, -0.0990297, -0.0989612, 1.15107);
        vec3 x = inset * c;
        x = clamp((log2(max(x, vec3(1e-10))) + 12.47393) / 16.5, 0.0, 1.0);
        const float p = 0.6060606;
        vec3 lo = 0.5 * pow(x / p, vec3(2.2)), hi = 1.0 - 0.5 * pow((1.0 - x) / (1.0 - p), vec3(1.6));
        x = mix(lo, hi, step(vec3(p), x));
        return clamp(pow(max(outset * x, vec3(0.0)), vec3(2.2)), 0.0, 1.0);
    }
    if (uToneMap == 2) {
        float l = dot(c, vec3(0.2126, 0.7152, 0.0722));
        return l > 0.0 ? clamp(c * (l * (1.0 + l / 36.0) / (1.0 + l) / l), 0.0, 1.0) : vec3(0.0);
    }
    return clamp(c, 0.0, 1.0);
}
vec3 directLights(vec3 albedo, vec3 n, vec3 v, float rough, float metal, vec3 F0, float NdotV) {
    vec3 sum = vec3(0.0);
    float a = max(rough * rough, 0.002), a2 = a * a;
    for (int i = 0; i < uLightCount; ++i) {
        vec3 L = uLightDir[i];
        float NdotL = dot(n, L);
        if (NdotL <= 0.0) continue;
        vec3 H = normalize(L + v);
        float NdotH = max(dot(n, H), 0.0), VdotH = max(dot(v, H), 0.0);
        float d = NdotH * NdotH * (a2 - 1.0) + 1.0;
        float D = a2 / (3.14159265 * d * d);
        float Vis = 0.5 / (NdotL * sqrt(NdotV * NdotV * (1.0 - a2) + a2) + NdotV * sqrt(NdotL * NdotL * (1.0 - a2) + a2) + 1e-5);
        vec3 F = F0 + (1.0 - F0) * pow(clamp(1.0 - VdotH, 0.0, 1.0), 5.0);
        vec3 kd = (1.0 - F) * (1.0 - metal);
        sum += (kd * albedo + D * Vis * F * 3.14159265) * uLightCol[i] * NdotL;
    }
    return sum;
}
vec3 pbrShade(vec3 albedo, vec3 n, vec3 v, float rough, float metal, float ao, float curvature, vec3 emissive) {
    rough = clamp(rough, 0.03, 1.0);
    metal = clamp(metal, 0.0, 1.0);
    float NdotV = clamp(dot(n, v), 1e-4, 1.0); // (a hair over 1 where the surface faces the eye: pow(negative) there is no number)
    vec3 F0 = mix(vec3(0.04), albedo, metal);
    vec3 F = F0 + (max(vec3(1.0 - rough), F0) - F0) * pow(1.0 - NdotV, 5.0);
    vec2 ab = texture(uBrdfLut, vec2(NdotV, rough)).rg;
    vec3 irr = shIrradiance(n);
    vec3 spec = envSample(reflect(-v, n), rough * uEnvLevels) * (F0 * ab.x + ab.y);
    // Multiple scattering (Fdez-Aguera 2019): rough metals keep the energy single scattering loses.
    float ess = ab.x + ab.y;
    spec += (F0 * ab.x + ab.y) * (1.0 - ess) / max(ess, 1e-3) * F0 * irr;
    vec3 diffuse = (1.0 - F) * (1.0 - metal) * albedo * irr;
    float specOcc = clamp(pow(NdotV + ao, exp2(-16.0 * rough - 1.0)) - 1.0 + ao, 0.0, 1.0); // Lagarde & de Rousiers
    float cavity = 1.0 - uPbrCavity * 0.6 * smoothstep(0.0, 0.16, curvature);
    vec3 direct = uLightCount > 0 ? directLights(albedo, n, v, rough, metal, F0, NdotV) : vec3(0.0);
    return ((diffuse * ao + spec * specOcc + direct) * cavity + emissive) * exp2(uExposure);
}
vec3 litSphere(vec3 n, vec3 v) {
    vec3 bx = normalize(vec3(v.z, 0.0, -v.x));
    vec3 by = cross(v, bx);
    vec3 ln = transpose(uLightRot) * n;
    vec2 uv = vec2(dot(bx, ln), dot(by, ln)) * 0.495 + 0.5;
    return pow(texture(uLitSphereTex, uv).rgb, vec3(2.2));
}
vec3 studio(vec3 albedo, vec3 n, vec3 v, float curvature) {
    vec3 key = uLightRot * normalize(vec3(0.45, 0.65, 0.6));
    vec3 fill = uLightRot * normalize(vec3(-0.7, -0.1, 0.4));
    float diff = max((dot(n, key) + 0.25) / 1.25, 0.0);
    float fillL = max(dot(n, fill), 0.0) * 0.25;
    float hemi = 0.5 + 0.5 * n.y;
    float spec = pow(max(dot(n, normalize(key + v)), 0.0), 40.0) * 0.18;
    float rim = pow(1.0 - max(dot(n, v), 0.0), 3.0) * 0.3;
    float facing = smoothstep(-0.2, 0.6, dot(n, v));
    float crease = smoothstep(0.0, 0.16, curvature);
    float ridge = smoothstep(0.0, 0.2, -curvature);
    float cavity = 1.0 - 0.62 * crease;
    vec3 c = albedo * (0.12 * hemi + 0.95 * diff * diff + fillL * vec3(0.7, 0.8, 1.0)) * mix(0.7, 1.0, facing) * cavity;
    c *= mix(vec3(1.0), vec3(0.72, 0.55, 0.5), crease * 0.7);
    c += albedo * ridge * 0.3 * diff;
    c += vec3(spec) * (1.0 - crease) + rim * vec3(0.8, 0.85, 1.0);
    c = c * uLightLevels.x + albedo * uLightLevels.y * 0.6;
    if (uLightCount > 0) c += addedLights(n, v, albedo, 40.0) * cavity;
    return c;
}
vec3 shaded(vec3 colour, float rough, float metal, float curvature, vec3 n, vec3 v) { // linear, as the frame's buffer cuts it off
    if (uShadeKind == 1) return clamp(studio(colour, n, v, curvature), 0.0, 1.0);
    if (uShadeKind == 2) return toneMapped(pbrShade(colour, n, v, rough, metal, 1.0, curvature, vec3(0.0)));
    vec3 c = (litSphere(n, v) * uLightLevels.x + uLightLevels.y * 0.6) * colour;
    if (uLightCount > 0) c += addedLights(n, v, colour, 40.0);
    return clamp(c, 0.0, 1.0);
}
vec3 reshaded(vec3 held, ivec2 pixel, vec3 n0, vec3 v0, vec3 n1, vec3 v1) {
    vec3 ratio;
    if (uShadeKind == 0 && uLightCount == 0 && uLightLevels.y == 0.0) ratio = litSphere(n1, v1) / max(litSphere(n0, v0), vec3(1e-3)); // (whatever its colour is)
    else {
        vec3 colour = uShadeColour;
        float rough = uMaterial.x, metal = uMaterial.y, curvature = 0.0;
#ifdef PICTURE_VALUES
        pictureValues(pixel, colour, rough, metal, curvature);
#endif
        ratio = shaded(colour, rough, metal, curvature, n1, v1) / max(shaded(colour, rough, metal, curvature, n0, v0), vec3(1e-3));
    }
    return pow(pow(held, vec3(2.2)) * ratio, vec3(1.0 / 2.2));
}
)";

} // namespace sf
