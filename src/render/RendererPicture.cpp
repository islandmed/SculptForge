// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The material the held picture is shaded anew with (render/PictureShade.h): what drawSlot gave the mesh shader for the Part under the brush.
#include "render/Renderer.h"

#include <algorithm>
#include <tuple>

namespace sf {

// (Not ambientOcclusion and shadows: the app turns them off by itself while a stroke runs. Nor floorHeight: it follows the model.)
bool Renderer::sameLook(const RenderSettings& a, const RenderSettings& b) {
    const auto of = [](const RenderSettings& s) {
        return std::tie(s.baseColor, s.showVertexPaint, s.colorTintsMaterial, s.materialTint, s.showTexture, s.showMask, s.maskDarkness, s.maskColorCustom, s.maskColor, s.showFaceGroups,
                        s.litsphere, s.unlit, s.flatShading, s.shading, s.environment, s.environmentRotation, s.environmentFixedToView, s.exposure, s.toneMap, s.pbrRoughness, s.pbrMetallic, s.pbrCavity,
                        s.lightYaw, s.lightPitch, s.lightIntensity, s.lightAmbient, s.xray, s.wireframe, s.backfaceCulling, s.floorGrid, s.gradientBackground, s.backgroundColor,
                        s.gradientCentre, s.gradientEdge, s.environmentBackground, s.backgroundBlur, s.occlusionInLitSphere, s.aoStrength, s.aoSoftness, s.shadowSoftness, s.shadowStrength);
    };
    const auto light = [](const ViewLight& l) { return std::tie(l.yaw, l.pitch, l.color, l.intensity); };
    return of(a) == of(b) && std::equal(a.lights.begin(), a.lights.end(), b.lights.begin(), b.lights.end(), [&](const ViewLight& x, const ViewLight& y) { return light(x) == light(y); });
}

PictureSurface::Look Renderer::pictureLook(const RenderSettings& settings) const {
    using Kind = PictureMaterial::Kind;
    PictureSurface::Look look;
    PictureMaterial& m = look.material;
    const MeshSlot* s = nullptr;
    for (const DrawItem& i : drawList_)
        for (const MeshSlot& slot : slots_)
            if (i.active && slot.id == i.id) s = &slot;
    const int litsphere = litsphereOf(activeLitSphere_, settings);
    m.kind = settings.pbr() && envTexture_ ? Kind::Pbr : litsphereTexture(litsphere) ? Kind::LitSphere : Kind::Studio;
    m.litsphere = m.kind == Kind::LitSphere ? litsphereTexture(litsphere) : 0;
    m.lightRot = lightRotation(settings.lightYaw, settings.lightPitch);
    m.lightLevels = {std::max(settings.lightIntensity, 0.0f), std::max(settings.lightAmbient, 0.0f)};
    m.lights = std::min(int(settings.lights.size()), int(m.lightDirs.size()));
    const float balance = viewLightsBalance(settings.lights);
    for (int i = 0; i < m.lights; ++i) {
        const ViewLight& l = settings.lights[size_t(i)];
        m.lightDirs[size_t(i)] = viewLightDirection(l.yaw, l.pitch);
        m.lightColours[size_t(i)] = glm::max(l.color, glm::vec3(0.0f)) * (std::max(l.intensity, 0.0f) * balance);
    }
    m.environment = envTexture_, m.brdf = brdfTexture_;
    m.rough = std::clamp(settings.pbrRoughness, 0.0f, 1.0f), m.metal = std::clamp(settings.pbrMetallic, 0.0f, 1.0f);
    m.cavity = std::clamp(settings.pbrCavity, 0.0f, 1.0f);
    m.environmentLevels = float(kEnvLevels - 1), m.exposure = settings.exposure, m.toneMap = int(settings.toneMap);
    for (size_t i = 0; i < m.sh.size(); ++i) m.sh[i] = envSh_.c[i];
    m.viewToEnvironment = frameViewToEnv_;
    // The colour: one for the whole Part, or paint's, a texture's, face groups'. (A Lit Sphere without them leaves the base colour out.)
    const bool colours = s && s->hasColors && !s->micro, textured = s && perTriangleViews() && s->hasUvs && !s->texturedFailed && s->paintTexture;
    const glm::vec3 tint = settings.colorTintsMaterial && !settings.pbr() && !(s && s->hasColors) ? settings.materialTint : glm::vec3(1.0f);
    m.colour = m.kind == Kind::LitSphere ? tint : settings.baseColor * tint;
    look.pixelColour = (settings.showVertexPaint && (colours || (textured && settings.showTexture))) || settings.showFaceGroups || (s && (s->overlayColors || (s->overlay && s->overlay->checker)));
    look.pixelSurface = textured && settings.showVertexPaint && settings.showTexture && s->ormTexture;
    return look;
}

} // namespace sf
