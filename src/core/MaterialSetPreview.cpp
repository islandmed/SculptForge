// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/MaterialSetPreview.h"

#include "core/TextureProjection.h"

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>

namespace sf {

namespace {

constexpr int kPhotoStudio = 1;          // environments(): the bundled Photo Studio
constexpr float kEnvYaw = 1.6f;          // radians: its key light up and to the left, no soft box mirrored on glossy sets
constexpr float kPitch = -0.35f;         // the ball turned to show a little of its top...
constexpr float kYaw = 0.55f;            // ...and two of its sides, so the three planes' blend shows
constexpr int kSamples = 2;              // per pixel and axis (4 samples: a smooth rim; the planes are prefiltered)

// Halves every plane (2 x 2 box) while it stays above `maxSide` texels across: finer texels than the picture's pixels
// per tile (times the samples) would only alias.
MaterialSetPlanes reduced(const MaterialSetPlanes& in, int maxSide) {
    MaterialSetPlanes out = in;
    while (out.width > maxSide && out.height > maxSide && out.width % 2 == 0 && out.height % 2 == 0) {
        const int w = out.width / 2, h = out.height / 2;
        const auto half = [&](const std::vector<uint8_t>& src) {
            std::vector<uint8_t> dst;
            if (src.empty()) return dst;
            dst.resize(size_t(w) * h * 4);
            for (int y = 0; y < h; ++y)
                for (int x = 0; x < w; ++x)
                    for (int c = 0; c < 4; ++c) {
                        const auto at = [&](int sx, int sy) { return int(src[(size_t(sy) * out.width + sx) * 4 + c]); };
                        const int s = at(2 * x, 2 * y) + at(2 * x + 1, 2 * y) + at(2 * x, 2 * y + 1) + at(2 * x + 1, 2 * y + 1);
                        dst[(size_t(y) * w + x) * 4 + c] = uint8_t((s + 2) / 4);
                    }
            return dst;
        };
        out.color = half(out.color);
        out.orm = half(out.orm);
        out.normal = half(out.normal);
        out.emissive = half(out.emissive);
        out.width = w;
        out.height = h;
    }
    return out;
}

glm::vec3 envAt(const MaterialPreviewLight& light, const glm::vec3& dir, float roughness) {
    const float lod = std::clamp(roughness, 0.0f, 1.0f) * float(kEnvLevels - 1);
    const int lo = std::min(int(lod), kEnvLevels - 2);
    const float t = lod - float(lo);
    return glm::mix(light.env.levels[size_t(lo)].sample(dir), light.env.levels[size_t(lo) + 1].sample(dir), t);
}

glm::vec2 brdfAt(const MaterialPreviewLight& light, float NdotV, float roughness) {
    const int n = int(std::lround(std::sqrt(double(light.brdf.size()))));
    const float x = std::clamp(NdotV * float(n) - 0.5f, 0.0f, float(n - 1)), y = std::clamp(roughness * float(n) - 0.5f, 0.0f, float(n - 1));
    const int x0 = std::min(int(x), n - 2), y0 = std::min(int(y), n - 2);
    const float fx = x - float(x0), fy = y - float(y0);
    const auto at = [&](int i, int j) { return light.brdf[size_t(j) * n + i]; };
    return glm::mix(glm::mix(at(x0, y0), at(x0 + 1, y0), fx), glm::mix(at(x0, y0 + 1), at(x0 + 1, y0 + 1), fx), fy);
}

float srgbEncode(float c) {
    c = std::clamp(c, 0.0f, 1.0f);
    return c <= 0.0031308f ? c * 12.92f : 1.055f * std::pow(c, 1.0f / 2.4f) - 0.055f;
}

// render/Renderer.cpp pbrShade without added lights or cavity, exposure 0.
glm::vec3 shade(const MaterialPreviewLight& light, const ProjectedMaterial& m, const glm::vec3& n, const glm::vec3& v,
                const glm::mat3& viewToEnv) {
    const float rough = std::clamp(m.roughness, 0.03f, 1.0f), metal = std::clamp(m.metallic, 0.0f, 1.0f);
    const float NdotV = std::max(glm::dot(n, v), 1e-4f);
    const glm::vec3 F0 = glm::mix(glm::vec3(0.04f), m.color, metal);
    const glm::vec3 F = F0 + (glm::max(glm::vec3(1.0f - rough), F0) - F0) * std::pow(1.0f - NdotV, 5.0f);
    const glm::vec2 ab = brdfAt(light, NdotV, rough);
    const glm::vec3 irr = glm::max(light.env.sh.eval(viewToEnv * n), glm::vec3(0.0f));
    glm::vec3 spec = envAt(light, viewToEnv * glm::reflect(-v, n), rough) * (F0 * ab.x + ab.y);
    const float ess = ab.x + ab.y;
    spec += (F0 * ab.x + ab.y) * (1.0f - ess) / std::max(ess, 1e-3f) * F0 * irr;
    const glm::vec3 diffuse = (1.0f - F) * (1.0f - metal) * m.color * irr;
    const float specOcc = std::clamp(std::pow(NdotV + m.ao, std::exp2(-16.0f * rough - 1.0f)) - 1.0f + m.ao, 0.0f, 1.0f);
    return diffuse * m.ao + spec * specOcc + m.emissive;
}

} // namespace

float patternSizeFor(const MaterialSet& set, float partSize) {
    const float own = std::max(set.params.tileScale, 1e-4f);
    return partSize > 0.0f && std::isfinite(partSize) ? own * partSize / kReferencePartSize : own;
}

bool buildMaterialPreviewLight(MaterialPreviewLight& out, std::string& error) {
    if (!buildEnvironmentLighting(kPhotoStudio, out.env, error)) return false;
    out.brdf = brdfLut();
    return out.valid();
}

void renderMaterialSetSphere(const MaterialSetPlanes& source, const TriplanarParams& params,
                             const MaterialPreviewLight& light, int size, std::vector<uint8_t>& rgba) {
    rgba.assign(size_t(size) * size * 4, 0);
    if (size <= 0 || !light.valid() || source.width <= 0) return;
    // A ball of kReferencePartSize (its bounding box diagonal), the pattern at the set's own size.
    const float radius = kReferencePartSize / (2.0f * std::sqrt(3.0f));
    const float margin = 0.94f; // the ball's share of the picture
    const float tile = std::max(params.tileScale, 1e-4f);
    const float pixelsPerTile = float(size) * margin * tile / (2.0f * radius);
    const MaterialSetPlanes planes = reduced(source, std::max(16, int(std::ceil(pixelsPerTile * kSamples))));
    // View space: x right, y up, the camera on +z. Object = the ball turned by kPitch, kYaw.
    const glm::mat3 toObject = glm::mat3(glm::rotate(glm::mat4(1.0f), kYaw, glm::vec3(0, 1, 0)) *
                                         glm::rotate(glm::mat4(1.0f), kPitch, glm::vec3(1, 0, 0)));
    const glm::mat3 toView = glm::transpose(toObject);
    const glm::mat3 viewToEnv = glm::mat3(glm::rotate(glm::mat4(1.0f), kEnvYaw, glm::vec3(0, 1, 0)));
    const glm::vec3 v(0.0f, 0.0f, 1.0f);
    for (int py = 0; py < size; ++py)
        for (int px = 0; px < size; ++px) {
            glm::vec3 sum(0.0f);
            int covered = 0;
            for (int sy = 0; sy < kSamples; ++sy)
                for (int sx = 0; sx < kSamples; ++sx) {
                    const float x = ((float(px) + (float(sx) + 0.5f) / kSamples) / float(size) * 2.0f - 1.0f) / margin;
                    const float y = (1.0f - (float(py) + (float(sy) + 0.5f) / kSamples) / float(size) * 2.0f) / margin;
                    const float r2 = x * x + y * y;
                    if (r2 >= 1.0f) continue;
                    const glm::vec3 nView(x, y, std::sqrt(1.0f - r2));
                    const glm::vec3 nObj = glm::normalize(toObject * nView);
                    const ProjectedMaterial m = sampleTriplanar(planes, params, nObj * radius, nObj);
                    const glm::vec3 n = glm::normalize(toView * m.normal);
                    sum += toneMap(ToneMap::Aces, shade(light, m, n, v, viewToEnv));
                    ++covered;
                }
            if (!covered) continue;
            uint8_t* p = &rgba[(size_t(py) * size + px) * 4];
            const glm::vec3 c = sum / float(covered);
            for (int k = 0; k < 3; ++k) p[k] = uint8_t(std::lround(srgbEncode(c[k]) * 255.0f));
            p[3] = uint8_t(std::lround(255.0f * float(covered) / float(kSamples * kSamples)));
        }
}

} // namespace sf
