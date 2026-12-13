// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Still Render: one image built up frame by frame (core/StillRender.h has the maths, Renderer::stillFrame draws a frame).
// The Still Render window, a headless --still render and the turntable all drive this one class: begin(), then pass() as
// often as there are samples and time, reading image() whenever a preview is wanted.
#pragma once

#include "core/StillRender.h"
#include "render/Renderer.h"

namespace sf {

class StillImage {
public:
    // `view` is the camera as the person sees it, `settings` the viewport's look; `keepShift` keeps the camera's lens shift
    // (the view's free area), which only fits a render of the view's own shape. `bounds` is every shown Part.
    bool begin(const Camera& view, const RenderSettings& settings, const StillSettings& wanted, const AABB& bounds, bool keepShift,
               bool mobile, std::string& error);
    // A turntable frame's motion blur: each sample is drawn at its own yaw within the shutter (turntableBlurYaw), so the added-up
    // frames smear the turn. `frames` is the turntable's frame count. Call after begin(); off (the default) = a still.
    void setTurntableBlur(int frames) { blurFrames_ = frames; }
    // One more frame added in. False with `error` when the GPU couldn't draw it (the image keeps what it has).
    bool pass(Renderer& renderer, std::string& error);
    int done() const { return acc_.count(); }
    int total() const { return run_.samples; }
    bool finished() const { return acc_.count() >= run_.samples; }
    const StillSettings& settings() const { return run_; }
    const Accumulator& accumulator() const { return acc_; }
    // The average so far: 8-bit sRGB RGBA, top-down.
    void image(std::vector<uint8_t>& rgba) const { acc_.resolve8(rgba); }
    // True when the shading has an environment to take the shadows' directions from (PBR), else one key light's cone.
    bool environmentLit() const { return sampler_.valid(); }
    float brightnessGain() const { return gain_; }

private:
    StillSettings run_;
    Camera camera_;
    RenderSettings render_;
    glm::vec3 centre_{0.0f};
    float radius_ = 1.0f;
    float focusDistance_ = 1.0f;
    bool keepShift_ = false;
    EnvSampler sampler_;
    glm::vec3 coneKey_{0.0f, 1.0f, 0.0f}; // world space, towards the key (Lit Sphere shading)
    float coneShare_ = 0.6f;               // the key's share of the light: how dark its shadow can get
    int blurFrames_ = 0; // > 0: the turntable's frame count, samples spread over the shutter
    float gain_ = 1.0f; // the brightness match (settings().matchBrightness), measured on the first pass
    Accumulator acc_;
};

} // namespace sf
