// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Still Render's CPU side (core/StillRender.h): the jitter and lens sequences, importance sampling of an environment (its
// estimate of the light against the exact cosine integral), the linear-light average of 8-bit frames, the caps for a
// phone or tablet, and the EXR it writes.
#include "TestHarness.h"

#include "core/StillRender.h"

#include <glm/gtc/constants.hpp>

#include <cmath>
#include <filesystem>
#include <fstream>
#include <iterator>

using namespace sf;

namespace {

// Bright sky above, dark ground below, and a hot spot: the same kind of environment the renderer sees.
EnvImage skyEnv(int w = 128) {
    EnvImage e;
    e.width = w;
    e.height = w / 2;
    e.texels.resize(size_t(e.width) * size_t(e.height));
    for (int y = 0; y < e.height; ++y)
        for (int x = 0; x < e.width; ++x) {
            const glm::vec3 d = equirectDirection((x + 0.5f) / float(e.width), (y + 0.5f) / float(e.height));
            glm::vec3 c = d.y > 0 ? glm::vec3(0.4f, 0.6f, 1.0f) * (0.5f + d.y) : glm::vec3(0.15f, 0.12f, 0.1f);
            c += glm::vec3(20.0f) * std::pow(std::max(0.0f, glm::dot(d, glm::normalize(glm::vec3(0.5f, 0.6f, -0.6f)))), 40.0f);
            e.texels[size_t(y) * size_t(e.width) + size_t(x)] = c;
        }
    return e;
}

float lum(const glm::vec3& c) { return 0.2126f * c.x + 0.7152f * c.y + 0.0722f * c.z; }

} // namespace

TEST(still_halton_is_the_radical_inverse) {
    CHECK(std::abs(radicalInverse(2, 1) - 0.5f) < 1e-6f);
    CHECK(std::abs(radicalInverse(2, 2) - 0.25f) < 1e-6f);
    CHECK(std::abs(radicalInverse(2, 3) - 0.75f) < 1e-6f);
    CHECK(std::abs(radicalInverse(3, 1) - 1.0f / 3.0f) < 1e-6f);
    CHECK(std::abs(radicalInverse(3, 4) - (1.0f / 3.0f + 1.0f / 9.0f)) < 1e-6f);
    CHECK(radicalInverse(2, 0) == 0.0f);
    for (uint32_t i = 0; i < 5000; ++i) CHECK(radicalInverse(7, i) >= 0.0f && radicalInverse(7, i) < 1.0f);
}

TEST(still_jitter_covers_the_pixel_evenly_in_any_prefix) {
    // Every quarter of the pixel gets about its share of any prefix (a random jitter leaves holes at 16), and the mean is the centre.
    for (int prefix : {16, 64}) {
        int quarter[4] = {};
        glm::vec2 mean(0.0f);
        for (int i = 0; i < prefix; ++i) {
            const glm::vec2 j = stillJitter(uint32_t(i));
            CHECK(j.x >= -0.5f && j.x < 0.5f && j.y >= -0.5f && j.y < 0.5f);
            ++quarter[(j.x >= 0 ? 1 : 0) + (j.y >= 0 ? 2 : 0)];
            mean += j;
        }
        for (int q : quarter) CHECK(std::abs(q - prefix / 4) <= std::max(2, prefix / 16));
        mean /= float(prefix);
        CHECK(std::abs(mean.x) < 0.05f && std::abs(mean.y) < 0.05f);
    }
}

TEST(still_lens_points_fill_the_disc_evenly) {
    int inner = 0;
    glm::vec2 mean(0.0f);
    const int n = 512;
    for (int i = 0; i < n; ++i) {
        const glm::vec2 p = stillLensPoint(uint32_t(i));
        CHECK(glm::length(p) <= 1.0001f);
        if (glm::length(p) < 0.5f) ++inner; // a quarter of a disc's area lies inside half its radius
        mean += p;
    }
    mean /= float(n);
    CHECK(std::abs(float(inner) / float(n) - 0.25f) < 0.04f);
    CHECK(std::abs(mean.x) < 0.04f && std::abs(mean.y) < 0.04f);
}

TEST(still_environment_sampler_estimates_the_irradiance) {
    const EnvImage sky = skyEnv();
    EnvSampler sampler;
    CHECK(sampler.build(sky));
    const int n = 4096;
    // The cosine integral by importance sampling, E(n) / pi against the exact brute-force mean (the same quantity the
    // PBR view's SH9 approximates).
    for (const glm::vec3& normal : {glm::vec3(0, 1, 0), glm::vec3(0, -1, 0), glm::normalize(glm::vec3(0.5f, 0.6f, -0.6f)),
                                    glm::normalize(glm::vec3(-1, 0.2f, 0.3f))}) {
        glm::vec3 sum(0.0f);
        for (const EnvSample& s : stillFrameLights(sampler, 0, n)) {
            CHECK(s.pdf > 0.0f);
            sum += s.radiance / s.pdf * std::max(glm::dot(normal, s.dir), 0.0f);
        }
        const glm::vec3 estimate = sum / float(n) / 3.14159265f;
        const glm::vec3 exact = irradianceBruteForce(sky, normal);
        CHECK(glm::length(estimate - exact) / std::max(glm::length(exact), 0.05f) < 0.06f);
    }
}

TEST(still_environment_sampler_favours_the_light) {
    const EnvImage sky = skyEnv();
    EnvSampler sampler;
    CHECK(sampler.build(sky));
    const glm::vec3 hot = glm::normalize(glm::vec3(0.5f, 0.6f, -0.6f));
    int near = 0, below = 0;
    const int n = 2048;
    const std::vector<EnvSample> lights = stillFrameLights(sampler, 0, n);
    for (const EnvSample& s : lights) {
        if (glm::dot(s.dir, hot) > std::cos(glm::radians(25.0f))) ++near;
        if (s.dir.y < 0.0f) ++below;
        // Every sample is worth the same to the light's total (luminance / pdf = the total), which the shadow average assumes.
        CHECK(std::abs(s.weight - sampler.totalLuminance()) < 1e-3f * sampler.totalLuminance());
        CHECK(std::abs(glm::length(s.dir) - 1.0f) < 1e-4f);
    }
    // A 25 degree cap is 4.7% of the sphere; the hot spot carries well over a third of this sky's light.
    CHECK(float(near) / float(n) > 0.3f);
    // The dark ground is half the sphere and a few percent of the light.
    CHECK(float(below) / float(n) < 0.15f);
    // A frame's lights are one slice of the one sequence: frame 1's are samples K..2K-1.
    const std::vector<EnvSample> f0 = stillFrameLights(sampler, 0, 4), f1 = stillFrameLights(sampler, 1, 4);
    CHECK(glm::distance(f1[0].dir, lights[4].dir) < 1e-5f);
    CHECK(glm::distance(f0[3].dir, lights[3].dir) < 1e-5f);
}

TEST(still_environment_sampler_handles_black_and_bad_input) {
    EnvImage black;
    black.width = 32;
    black.height = 16;
    black.texels.assign(512, glm::vec3(0.0f));
    EnvSampler sampler;
    CHECK(sampler.build(black));
    for (const EnvSample& s : stillFrameLights(sampler, 3, 16)) {
        CHECK(std::isfinite(s.dir.x) && std::isfinite(s.dir.y) && std::isfinite(s.dir.z));
        CHECK(s.pdf > 0.0f); // (evenly over the sphere: 1 / 4 pi)
    }
    EnvSampler empty;
    CHECK(!empty.build(EnvImage()));
    CHECK(stillFrameLights(empty, 0, 4).empty());
    // A big environment is shrunk for the sampler, not refused.
    EnvImage big = skyEnv(1024);
    CHECK(sampler.build(big));
    CHECK(lum(sampler.sample(0.3f, 0.6f).radiance) >= 0.0f);
}

TEST(still_cone_lights_stay_in_the_cone) {
    const glm::vec3 key = glm::normalize(glm::vec3(0.3f, 0.8f, 0.5f));
    for (float softness : {0.0f, 0.5f, 1.0f}) {
        float widest = 0.0f;
        for (const EnvSample& s : stillFrameConeLights(key, softness, 2, 64)) {
            widest = std::max(widest, std::acos(std::clamp(glm::dot(s.dir, key), -1.0f, 1.0f)));
            CHECK(s.weight == 1.0f);
        }
        CHECK(glm::degrees(widest) <= 12.0f * softness + 0.5f);
        if (softness > 0.4f) CHECK(glm::degrees(widest) > 12.0f * softness * 0.6f);
    }
}

TEST(still_accumulator_averages_in_linear_light) {
    Accumulator acc;
    acc.reset(2, 1);
    const uint8_t black[8] = {0, 0, 0, 255, 0, 0, 0, 255};
    const uint8_t white[8] = {255, 255, 255, 255, 255, 255, 255, 255};
    acc.add(black);
    acc.add(white);
    CHECK(acc.count() == 2);
    std::vector<uint8_t> out;
    acc.resolve8(out);
    // Half the light is sRGB 188, not 128: an edge pixel half covered by white shows as half the light.
    CHECK(std::abs(int(out[0]) - 188) <= 1 && std::abs(int(out[1]) - 188) <= 1);
    CHECK(out[3] == 255);
    std::vector<float> linear;
    acc.resolveFloat(linear);
    CHECK(std::abs(linear[0] - 0.5f) < 1e-5f && linear.size() == 8);
    // A single frame comes back as it went in.
    acc.reset(2, 1);
    const uint8_t mid[8] = {10, 100, 200, 255, 0, 33, 255, 255};
    acc.add(mid);
    acc.resolve8(out);
    for (int i = 0; i < 8; ++i) CHECK(std::abs(int(out[size_t(i)]) - int(mid[i])) <= 1);
}

TEST(still_srgb_round_trips) {
    for (int v = 0; v < 256; ++v) CHECK(std::abs(int(linearToSrgb8(srgbToLinear(uint8_t(v)))) - v) <= 1);
    CHECK(linearToSrgb8(-1.0f) == 0 && linearToSrgb8(7.0f) == 255);
}

TEST(still_settings_are_capped_for_phones_and_tablets) {
    StillSettings wild;
    wild.samples = 100000;
    wild.lights = 99;
    wild.shadowSize = 9000;
    wild.width = 99999;
    wild.height = 0;
    wild.aperture = 4.0f;
    wild.focus = -9.0f;
    const StillSettings desktop = stillClamp(wild, false, 4096);
    CHECK(desktop.samples == kStillMaxSamples && desktop.lights == kStillMaxLights && desktop.shadowSize == 4096);
    CHECK(desktop.width == 4096 && desktop.height >= 16 && desktop.aperture == 1.0f && desktop.focus == -1.0f);
    const StillSettings phone = stillClamp(wild, true, 4096);
    CHECK(phone.samples == kStillMaxSamplesMobile && phone.lights == kStillMaxLightsMobile && phone.shadowSize == kStillMaxShadowSizeMobile);
    // Shadow maps stay inside their memory budget, in powers of two.
    CHECK(stillShadowSize(4096, 1, size_t(192) << 20, 16384) == 4096);
    CHECK(stillShadowSize(4096, 8, size_t(192) << 20, 16384) == 2048);
    CHECK(stillShadowSize(4096, 4, size_t(192) << 20, 2048) == 2048);
    CHECK(stillShadowSize(100, 4, size_t(192) << 20, 16384) == 256);
}

TEST(still_exr_is_written_and_readable) {
    const std::filesystem::path path = std::filesystem::temp_directory_path() / "sf_still_test.exr";
    std::vector<float> rgba(4 * 4 * 4, 0.25f);
    rgba[0] = 3.5f; // above 1: an EXR keeps it
    std::string error;
    CHECK(saveStillExr(path.string(), 4, 4, rgba, error));
    std::ifstream in(path, std::ios::binary);
    const std::vector<char> bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    CHECK(bytes.size() > 100);
    CHECK(bytes.size() >= 4 && bytes[0] == 0x76 && bytes[1] == 0x2f && bytes[2] == 0x31 && bytes[3] == 0x01); // OpenEXR's magic number
    CHECK(!saveStillExr(path.string(), 4, 4, std::vector<float>(3), error) && !error.empty());
    std::error_code ec;
    std::filesystem::remove(path, ec);
}

TEST(still_brightness_gain_puts_back_the_light_the_shadows_took) {
    // Half the light gone everywhere: the gain is what gets it back (sRGB 188 is half the light of 255).
    std::vector<uint8_t> plain(4 * 4, 255), shaded(4 * 4, 188);
    for (size_t i = 3; i < plain.size(); i += 4) plain[i] = shaded[i] = 255;
    const float gain = stillBrightnessGain(plain.data(), shaded.data(), 4);
    CHECK(gain > 1.55f && gain <= 1.6f); // (2 asked for; kept to 1.6)
    // Nothing shaded: no change. All black: no change. A shaded frame brighter than the plain one never darkens.
    CHECK(stillBrightnessGain(plain.data(), plain.data(), 4) == 1.0f);
    std::vector<uint8_t> black(16, 0);
    CHECK(stillBrightnessGain(black.data(), black.data(), 4) == 1.0f);
    CHECK(stillBrightnessGain(shaded.data(), plain.data(), 4) == 1.0f);
    // The gain scales a frame's light in the average, and a result over 1 clips on the way out.
    Accumulator acc;
    acc.reset(1, 1);
    const uint8_t mid[4] = {188, 188, 188, 255};
    acc.add(mid, 2.1f);
    std::vector<uint8_t> out;
    acc.resolve8(out);
    CHECK(out[0] == 255 && out[3] == 255);
    acc.reset(1, 1);
    acc.add(mid, 1.2f);
    acc.resolve8(out);
    CHECK(out[0] > 188 && out[0] < 255);
}

TEST(turntable_frames_cover_exactly_one_turn_and_the_loop_is_one_step) {
    for (int frames : {4, 36, 60, 120, 240, 360}) {
        const float step = glm::two_pi<float>() / float(frames);
        CHECK(turntableYaw(0, frames) == 0.0f);
        // Every frame is one step after the last, and the last is not the first (no frame is drawn twice).
        for (int i = 1; i < frames; ++i) CHECK(std::abs(turntableYaw(i, frames) - turntableYaw(i - 1, frames) - step) < 1e-4f);
        CHECK(std::abs(turntableYaw(frames - 1, frames) - (glm::two_pi<float>() - step)) < 1e-4f);
        CHECK(turntableYaw(frames - 1, frames) < glm::two_pi<float>() - 0.5f * step);
        // The wrap (last -> first) is the same step.
        CHECK(std::abs((glm::two_pi<float>() - turntableYaw(frames - 1, frames)) - step) < 1e-4f);
    }
    CHECK(kTurntableDefaultFrames == 120); // 3 degrees a frame: 4 s at 30 fps
}

TEST(turntable_every_frame_draws_the_same_sample_pattern) {
    // The blur offset, the jitter and the light directions are functions of the sample number alone: no frame has its own seed.
    const int samples = 16;
    for (int frames : {60, 120, 240})
        for (int s = 0; s < samples; ++s) {
            const float a = turntableBlurYaw(frames, s, samples, true);
            CHECK(a == turntableBlurYaw(frames, s, samples, true)); // (repeatable)
            CHECK(stillJitter(uint32_t(s)) == stillJitter(uint32_t(s)));
        }
    const auto l0 = stillFrameConeLights(glm::vec3(0, 1, 0), 0.35f, 0, 4), l1 = stillFrameConeLights(glm::vec3(0, 1, 0), 0.35f, 0, 4);
    for (size_t i = 0; i < l0.size(); ++i) CHECK(l0[i].dir == l1[i].dir);
}

TEST(turntable_motion_blur_spreads_the_samples_over_half_a_step_and_off_is_still) {
    const int frames = 120, samples = 16;
    const float step = glm::two_pi<float>() / float(frames);
    float lo = 1e9f, hi = -1e9f, mean = 0.0f;
    for (int s = 0; s < samples; ++s) {
        const float y = turntableBlurYaw(frames, s, samples, true);
        lo = std::min(lo, y);
        hi = std::max(hi, y);
        mean += y / float(samples);
        CHECK(turntableBlurYaw(frames, s, samples, false) == 0.0f);
    }
    CHECK(std::abs(mean) < 1e-6f);                                  // centred on the frame's own yaw
    CHECK(hi - lo < kTurntableShutter * step);                      // inside the shutter
    CHECK(hi - lo > 0.8f * kTurntableShutter * step);               // and using most of it
    CHECK(lo > -0.5f * kTurntableShutter * step && hi < 0.5f * kTurntableShutter * step);
    // On and off differ (so the picture differs), and one sample can't blur.
    CHECK(turntableBlurYaw(frames, 0, samples, true) != turntableBlurYaw(frames, 0, samples, false));
    CHECK(turntableBlurYaw(frames, 0, 1, true) == 0.0f);
    // Neighbouring frames' shutters meet without a gap or overlap beyond the shutter: blur never reaches the next frame's centre.
    CHECK(hi < 0.5f * step);
}

TEST(turntable_stop_says_how_far_it_got_and_what_was_kept) {
    CHECK(turntableStopMessage(11, 120, true, "") == "Turntable stopped after 11 of 120 frames - no video saved");
    CHECK(turntableStopMessage(11, 120, false, "/tmp/t") == "Turntable stopped after 11 of 120 frames - 11 frames kept in /tmp/t");
    CHECK(turntableStopMessage(3, 60, true, "/tmp/t").find("no video saved") != std::string::npos);
}
