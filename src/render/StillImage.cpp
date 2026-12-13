// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "render/StillImage.h"

#include <glm/gtc/quaternion.hpp>

#include <algorithm>
#include <cmath>

namespace sf {

namespace {
// The shadow maps of a still may take this much video memory together (4 bytes a texel): a mid iGPU shares it with the system.
constexpr size_t kShadowBudget = size_t(192) << 20;
constexpr float kLensAngle = 0.06f; // radians of lens radius at aperture 1, seen from the focus point
} // namespace

bool StillImage::begin(const Camera& view, const RenderSettings& settings, const StillSettings& wanted, const AABB& bounds,
                       bool keepShift, bool mobile, std::string& error) {
    if (!bounds.valid()) {
        error = "There is nothing to render";
        return false;
    }
    run_ = stillClamp(wanted, mobile, 0);
    run_.shadowSize = stillShadowSize(run_.shadowSize, run_.lights, kShadowBudget, 0);
    camera_ = view;
    camera_.aspect = float(run_.width) / float(std::max(run_.height, 1));
    keepShift_ = keepShift;
    if (!keepShift_) camera_.shift = glm::vec2(0.0f);
    render_ = settings;
    render_.dimInactive = false; // a beauty shot: every Part at full brightness
    render_.fullDetail = true;   // (never the view's coarse levels)
    render_.showMask = false;
    render_.motionProxy = false;
    render_.stroking = false;
    centre_ = 0.5f * (bounds.min + bounds.max);
    radius_ = std::max(0.5f * glm::length(bounds.max - bounds.min), 1e-5f);
    // Depth of field: the sharp plane sits between the orbit target (focus 0) and where the line of sight enters (-1) or leaves
    // (+1) the model's bounds, by moving the target along the view axis (the view itself doesn't change). (Not the bounds'
    // radius: a model that fills a corner of its bounds would be out of focus all over at the ends of the range.)
    if (run_.depthOfField && run_.focus != 0.0f) {
        const glm::vec3 eye = camera_.position(), dir = camera_.forward();
        float t0 = -1e30f, t1 = 1e30f; // slab test of the line of sight against the box
        bool hit = true;
        for (int a = 0; a < 3; ++a) {
            if (std::abs(dir[a]) < 1e-6f) {
                if (eye[a] < bounds.min[a] || eye[a] > bounds.max[a]) hit = false;
                continue;
            }
            float u = (bounds.min[a] - eye[a]) / dir[a], v = (bounds.max[a] - eye[a]) / dir[a];
            if (u > v) std::swap(u, v);
            t0 = std::max(t0, u);
            t1 = std::min(t1, v);
        }
        const float d0 = camera_.distance;
        const float lo = std::max(0.05f * d0, 1e-5f);
        if (!hit || t1 <= t0) { // the line of sight misses the model: its radius stands in
            t0 = d0 - radius_;
            t1 = d0 + radius_;
        }
        t0 = std::max(t0, lo);
        t1 = std::max(t1, t0);
        const float depth = run_.focus < 0.0f ? d0 + (t0 - d0) * -run_.focus : d0 + (t1 - d0) * run_.focus;
        camera_.target += dir * (depth - d0);
        camera_.distance = depth;
    }
    focusDistance_ = camera_.distance;
    sampler_ = EnvSampler();
    if (render_.pbr()) {
        EnvImage env;
        std::string why;
        int index = render_.environment;
        if (index < 0 || index >= environmentCount() || !loadEnvironment(index, env, why)) loadEnvironment(0, env, why);
        sampler_.build(env);
    }
    if (!sampler_.valid()) {
        // The studio's key (what Renderer::prepareOcclusion shadows from): up and to the left of the view.
        const glm::vec3 keyView = lightRotation(render_.lightYaw, render_.lightPitch) * glm::normalize(glm::vec3(0.45f, 0.65f, 0.6f));
        coneKey_ = glm::transpose(glm::mat3(view.view())) * keyView;
    }
    gain_ = 1.0f;
    blurFrames_ = 0;
    acc_.reset(run_.width, run_.height);
    return true;
}

bool StillImage::pass(Renderer& renderer, std::string& error) {
    if (finished()) return true;
    const uint32_t n = uint32_t(acc_.count());
    Camera c = camera_;
    if (blurFrames_ > 0) c.yaw += turntableBlurYaw(blurFrames_, int(n), run_.samples, true);
    const glm::vec2 j = stillJitter(n);
    c.shift += glm::vec2(j.x * 2.0f / float(run_.width), j.y * 2.0f / float(run_.height)); // (NDC: two units across)
    if (run_.depthOfField && run_.aperture > 0.0f) {
        const glm::vec2 lens = stillLensPoint(n) * (run_.aperture * kLensAngle);
        // The eye moves on the lens about the focus point: turn the view about its own axes by the angles.
        c.setOrientation(c.orientation() * glm::angleAxis(lens.x, glm::vec3(0.0f, 1.0f, 0.0f)) * glm::angleAxis(lens.y, glm::vec3(1.0f, 0.0f, 0.0f)));
    }
    StillFrame frame;
    frame.centre = centre_;
    frame.radius = radius_;
    frame.shadowSize = run_.shadowSize;
    frame.strength = run_.shadowStrength;
    if (sampler_.valid()) {
        for (const EnvSample& s : stillFrameLights(sampler_, int(n), run_.lights)) frame.lights.push_back({s.dir, s.weight});
        frame.inEnvironmentFrame = true;
    } else {
        for (const EnvSample& s : stillFrameConeLights(coneKey_, run_.softness, int(n), run_.lights)) frame.lights.push_back({s.dir, s.weight});
        frame.inEnvironmentFrame = false;
        frame.strength *= coneShare_;
    }
    std::vector<uint8_t> rgba;
    if (n == 0 && run_.matchBrightness && frame.strength > 0.0f && !frame.lights.empty()) {
        // The shadows take light away: measure how much on this frame, drawn with and without them on black (every pixel
        // that isn't the model is 0 in both), and put it back in every frame so the still isn't a dimmed view.
        RenderSettings probe = render_;
        probe.gradientBackground = false;
        probe.backgroundColor = glm::vec3(0.0f);
        probe.environmentBackground = false;
        probe.floorGrid = false;
        StillFrame plainFrame = frame;
        plainFrame.lights.clear();
        std::vector<uint8_t> plain, shaded;
        if (!renderer.stillFrame(c, run_.width, run_.height, probe, plainFrame, plain, error) ||
            !renderer.stillFrame(c, run_.width, run_.height, probe, frame, shaded, error))
            return false;
        gain_ = stillBrightnessGain(plain.data(), shaded.data(), size_t(run_.width) * size_t(run_.height));
    }
    if (!renderer.stillFrame(c, run_.width, run_.height, render_, frame, rgba, error)) return false;
    acc_.add(rgba.data(), gain_);
    return true;
}

} // namespace sf
