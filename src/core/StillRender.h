// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Still Render (Render bench): the CPU side of a progressive still, kept free of GL so it is tested on its own.
//
// A still is many ordinary frames of the scene added up:
//   - each frame's camera is moved by a sub-pixel jitter (clean anti-aliasing) and, with depth of field, to another
//     point on the lens disc while the focus point stays put;
//   - each frame's soft shadows come from K directions sampled from the active environment in proportion to the
//     light each one brings (importance sampling), so a bright window or a sun is sampled often and a dim floor
//     seldom, and the noise of the soft shadow falls quickly as frames are added.
// The frames are averaged in linear light (Accumulator). render/StillRender.h draws the frames; app/StillRenderJob.cpp
// runs them a few at a time so the interface stays alive, shows the running image and can stop.
#pragma once

#include "core/EnvironmentMath.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <string>
#include <vector>

namespace sf {

// What the person chose (Render > Still Render). Defaults are the quality a product shot wants on a mid PC.
struct StillSettings {
    int width = 1920, height = 1080;
    int samples = 64;          // frames added up (the preview shows the running image; Stop keeps what is there)
    int lights = 4;            // shadow-casting directions per frame (more is smoother per frame, slower)
    int shadowSize = 2048;     // texels across each shadow map (capped by the memory the lights take, stillShadowSize)
    float shadowStrength = 1.0f; // 0 = no cast shadows .. 1 = as the light says
    bool matchBrightness = true; // the shadows take light away: lift the picture so its average is the view's (measured on the first frame)
    bool depthOfField = false;
    float aperture = 0.35f;    // 0..1: the lens radius, as a share of the focus distance (0.1 = a small subject's shallow lens)
    float focus = 0.0f;        // -1..1: where the sharp plane sits, from the camera's side of the model (-1) to the far side (1)
    float softness = 0.35f;    // Lit Sphere shading only (no environment to sample): how wide the key light is, 0..1
};

constexpr int kStillMaxSamples = 1024;
constexpr int kStillMaxLights = 8;
constexpr int kStillMaxSamplesMobile = 64; // thermals: a phone or tablet stops here whatever was asked
constexpr int kStillMaxLightsMobile = 2;
constexpr int kStillMaxShadowSizeMobile = 1024;

// The light a shadowed picture needs back to average what the unshadowed one does: sum of the unshadowed frame's light over
// the shadowed one's, kept to 1 .. 1.6 (a picture nothing shades, or no light at all, stays as it is). Both are RGBA8, same size.
float stillBrightnessGain(const uint8_t* plain, const uint8_t* shadowed, size_t pixels);

// The settings kept in range, and capped for a phone or tablet. `maxTexture` is the GPU's largest texture side.
StillSettings stillClamp(StillSettings s, bool mobile, int maxTexture);
// The largest shadow map side (a power of two) whose `lights` maps stay under `budgetBytes` (4 bytes a texel).
int stillShadowSize(int wanted, int lights, size_t budgetBytes, int maxTexture);

// Radical inverse in `base` of `index` (Halton sequence), 0 <= result < 1.
float radicalInverse(int base, uint32_t index);
// Sub-pixel offset of frame `index`, each axis in [-0.5, 0.5): Halton 2 and 3, so any prefix of frames covers the pixel evenly.
glm::vec2 stillJitter(uint32_t index);
// A point on the unit disc for frame `index` (Halton 5 and 7 through the concentric map): the lens position.
glm::vec2 stillLensPoint(uint32_t index);

// A turntable: `frames` stills turning once round the model. Frame i looks from yaw 360 * i / frames degrees, so the last frame is
// one step short of a full turn and the loop (last -> first) is one step like every other: no frame is drawn twice.
constexpr int kTurntableMinFrames = 4, kTurntableMaxFrames = 360, kTurntableDefaultFrames = 120; // 120 = 3 degrees a frame
constexpr int kTurntableDefaultSamples = 16;
constexpr float kTurntableShutter = 0.5f; // the share of one frame's turn its samples are spread over: a 180 degree shutter
// The yaw (radians, added to the view's) of the middle of turntable frame `frame` of `frames`.
float turntableYaw(int frame, int frames);
// The yaw a frame's `sample`-th of `samples` is drawn at when the turn is blurred: the frame's own yaw plus an even spread of
// `kTurntableShutter` of one step centred on it (stratified, so every sample is its own slice of the shutter). `blur` off: 0.
// Depends on the sample only, never on the frame: every frame draws the same pattern of sub-pixel jitter and light directions
// (no new random seed per frame, so the grain doesn't crawl from one frame to the next).
float turntableBlurYaw(int frames, int sample, int samples, bool blur);

// What Stop says about a turntable: how far it got and what was kept ("" folder: PNG frames weren't asked for; `video`: an MP4 was
// being made, which is dropped when it stops).
std::string turntableStopMessage(int framesDone, int frames, bool video, const std::string& folder);

// One sampled direction of the environment.
struct EnvSample {
    glm::vec3 dir{0.0f, 1.0f, 0.0f}; // in the environment's own frame, towards the light
    glm::vec3 radiance{0.0f};        // linear RGB
    float pdf = 0.0f;                // per steradian
    // What one sample is worth to the light's total (luminance / pdf): equal for a perfect sampler, which is what the shadow
    // averaging relies on; a sample the sampler's grid blurred counts a little more or less.
    float weight = 0.0f;
};

// Samples an environment in proportion to its luminance times the solid angle each texel covers. Built from a copy
// shrunk to at most kSamplerWidth texels across (the sun stays a few texels wide, which only softens its shadow).
class EnvSampler {
public:
    static constexpr int kSamplerWidth = 256;
    bool build(const EnvImage& env);
    bool valid() const { return width_ > 0; }
    // u1, u2 in [0, 1): a point of a low-discrepancy sequence.
    EnvSample sample(float u1, float u2) const;
    // The sampler's pdf at a direction (per steradian), for the tests.
    float pdf(const glm::vec3& dir) const;
    float totalLuminance() const { return total_; } // the sum of luminance * solid angle over the sphere

private:
    int width_ = 0, height_ = 0;
    std::vector<glm::vec3> texels_;
    std::vector<float> rowCdf_;   // height + 1: probability of a row and everything above it
    std::vector<float> cellCdf_;  // per row, width + 1: the same along the row
    std::vector<float> rowSum_;
    float total_ = 0.0f;
    bool uniform_ = false; // black everywhere: even over the sphere
};

// The `count` directions of frame `frame`: samples number frame * count .. frame * count + count - 1 of one Halton
// sequence, so every prefix of frames is a good set for the environment.
std::vector<EnvSample> stillFrameLights(const EnvSampler& env, int frame, int count);
// The same for a single key light (Lit Sphere shading, no environment): `count` directions inside a cone of half-angle
// `softness * 12` degrees round `key` (unit, towards the light); weight 1 each.
std::vector<EnvSample> stillFrameConeLights(const glm::vec3& key, float softness, int frame, int count);

// Frames added up in linear light. Pixels come in as 8-bit display (sRGB) RGBA, top-down.
class Accumulator {
public:
    void reset(int width, int height);
    // `gain` scales the light (not the alpha) of this frame; a result over 1 is clipped when resolved.
    void add(const uint8_t* rgba, float gain = 1.0f);
    int count() const { return count_; }
    int width() const { return width_; }
    int height() const { return height_; }
    // The average as 8-bit sRGB RGBA (alpha the mean alpha).
    void resolve8(std::vector<uint8_t>& rgba) const;
    // The average as linear floats, RGBA, top-down (what an .exr holds).
    void resolveFloat(std::vector<float>& rgba) const;

private:
    int width_ = 0, height_ = 0, count_ = 0;
    std::vector<float> sum_; // RGBA, linear (alpha as it came)
};

float srgbToLinear(uint8_t v);
uint8_t linearToSrgb8(float v);

// Writes `rgba` (linear, top-down, width * height * 4 floats) as an OpenEXR file (half floats, RGBA). False with `error`.
bool saveStillExr(const std::string& path, int width, int height, const std::vector<float>& rgba, std::string& error);

} // namespace sf
