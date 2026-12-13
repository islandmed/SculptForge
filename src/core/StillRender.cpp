// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/StillRender.h"

#include "tinyexr.h"

#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>

namespace sf {

namespace {

constexpr float kPi = 3.14159265358979f;

float luminance(const glm::vec3& c) { return 0.2126f * c.x + 0.7152f * c.y + 0.0722f * c.z; }

const std::array<float, 256>& srgbTable() {
    static const std::array<float, 256> table = [] {
        std::array<float, 256> t{};
        for (int i = 0; i < 256; ++i) {
            const float c = float(i) / 255.0f;
            t[size_t(i)] = c <= 0.04045f ? c / 12.92f : std::pow((c + 0.055f) / 1.055f, 2.4f);
        }
        return t;
    }();
    return table;
}

} // namespace

float srgbToLinear(uint8_t v) { return srgbTable()[v]; }

uint8_t linearToSrgb8(float v) {
    // A table of 16384 steps (a step is a fifth of an 8-bit level where the curve is steepest): a preview of a 4K image
    // would otherwise spend most of its time in pow().
    static const std::array<uint8_t, 16385> table = [] {
        std::array<uint8_t, 16385> t{};
        for (size_t i = 0; i < t.size(); ++i) {
            const float l = float(i) / 16384.0f;
            const float c = l <= 0.0031308f ? l * 12.92f : 1.055f * std::pow(l, 1.0f / 2.4f) - 0.055f;
            t[i] = uint8_t(std::clamp(c * 255.0f + 0.5f, 0.0f, 255.0f));
        }
        return t;
    }();
    return table[size_t(std::clamp(v, 0.0f, 1.0f) * 16384.0f + 0.5f)];
}

float stillBrightnessGain(const uint8_t* plain, const uint8_t* shadowed, size_t pixels) {
    const auto& lut = srgbTable();
    double a = 0.0, b = 0.0;
    for (size_t i = 0; i < pixels; ++i, plain += 4, shadowed += 4) {
        a += 0.2126 * lut[plain[0]] + 0.7152 * lut[plain[1]] + 0.0722 * lut[plain[2]];
        b += 0.2126 * lut[shadowed[0]] + 0.7152 * lut[shadowed[1]] + 0.0722 * lut[shadowed[2]];
    }
    return b > 1e-6 ? float(std::clamp(a / b, 1.0, 1.6)) : 1.0f;
}

StillSettings stillClamp(StillSettings s, bool mobile, int maxTexture) {
    s.width = std::clamp(s.width, 16, 8192);
    s.height = std::clamp(s.height, 16, 8192);
    if (maxTexture > 0) {
        s.width = std::min(s.width, maxTexture);
        s.height = std::min(s.height, maxTexture);
    }
    s.samples = std::clamp(s.samples, 1, mobile ? kStillMaxSamplesMobile : kStillMaxSamples);
    s.lights = std::clamp(s.lights, 1, mobile ? kStillMaxLightsMobile : kStillMaxLights);
    s.shadowSize = std::clamp(s.shadowSize, 256, mobile ? kStillMaxShadowSizeMobile : 4096);
    s.shadowStrength = std::clamp(s.shadowStrength, 0.0f, 1.0f);
    s.aperture = std::clamp(s.aperture, 0.0f, 1.0f);
    s.focus = std::clamp(s.focus, -1.0f, 1.0f);
    s.softness = std::clamp(s.softness, 0.0f, 1.0f);
    return s;
}

int stillShadowSize(int wanted, int lights, size_t budgetBytes, int maxTexture) {
    int size = 256;
    while (size * 2 <= wanted) size *= 2;
    if (maxTexture > 0)
        while (size > 256 && size > maxTexture) size /= 2;
    while (size > 256 && size_t(size) * size_t(size) * 4u * size_t(std::max(lights, 1)) > budgetBytes) size /= 2;
    return size;
}

float radicalInverse(int base, uint32_t index) {
    const float inv = 1.0f / float(base);
    float f = inv, result = 0.0f;
    while (index > 0) {
        result += f * float(index % uint32_t(base));
        index /= uint32_t(base);
        f *= inv;
    }
    return std::min(result, 0.99999994f);
}

float turntableYaw(int frame, int frames) {
    frames = std::max(frames, 1);
    return glm::two_pi<float>() * float(frame) / float(frames);
}

std::string turntableStopMessage(int framesDone, int frames, bool video, const std::string& folder) {
    std::string m = "Turntable stopped after " + std::to_string(framesDone) + " of " + std::to_string(frames) + " frames";
    if (video) m += " - no video saved";
    if (!folder.empty()) m += std::string(video ? "; " : " - ") + std::to_string(framesDone) + " frames kept in " + folder;
    return m;
}

float turntableBlurYaw(int frames, int sample, int samples, bool blur) {
    if (!blur || samples < 2) return 0.0f;
    const float step = glm::two_pi<float>() / float(std::max(frames, 1));
    return step * kTurntableShutter * ((float(sample) + 0.5f) / float(samples) - 0.5f);
}

glm::vec2 stillJitter(uint32_t index) { return {radicalInverse(2, index + 1) - 0.5f, radicalInverse(3, index + 1) - 0.5f}; }

glm::vec2 stillLensPoint(uint32_t index) {
    // Shirley and Chiu's concentric map from the unit square to the disc keeps the sequence's even spread.
    const float a = 2.0f * radicalInverse(5, index + 1) - 1.0f, b = 2.0f * radicalInverse(7, index + 1) - 1.0f;
    if (a == 0.0f && b == 0.0f) return {0.0f, 0.0f};
    float r, phi;
    if (std::abs(a) > std::abs(b)) {
        r = a;
        phi = (kPi / 4.0f) * (b / a);
    } else {
        r = b;
        phi = kPi / 2.0f - (kPi / 4.0f) * (a / b);
    }
    return {r * std::cos(phi), r * std::sin(phi)};
}

// ---------------------------------------------------------------------------
// Environment sampler
// ---------------------------------------------------------------------------

bool EnvSampler::build(const EnvImage& env) {
    width_ = height_ = 0;
    if (!env.valid()) return false;
    EnvImage small = env;
    while (small.width > kSamplerWidth && small.width > 2 && small.height > 1) small = downsample(small);
    width_ = small.width;
    height_ = small.height;
    texels_ = std::move(small.texels);
    rowCdf_.assign(size_t(height_) + 1, 0.0f);
    cellCdf_.assign(size_t(height_) * size_t(width_ + 1), 0.0f);
    rowSum_.assign(size_t(height_), 0.0f);
    const float dTheta = kPi / float(height_), dPhi = 2.0f * kPi / float(width_);
    double total = 0.0;
    for (int y = 0; y < height_; ++y) {
        const float sinT = std::sin((float(y) + 0.5f) * dTheta);
        float* cdf = &cellCdf_[size_t(y) * size_t(width_ + 1)];
        double row = 0.0;
        for (int x = 0; x < width_; ++x) {
            const float l = std::max(luminance(texels_[size_t(y) * size_t(width_) + size_t(x)]), 0.0f);
            row += double(l) * double(sinT) * double(dTheta) * double(dPhi);
            cdf[x + 1] = float(row);
        }
        rowSum_[size_t(y)] = float(row);
        total += row;
    }
    total_ = float(total);
    uniform_ = !(total_ > 1e-9f);
    if (uniform_) { // an all-black environment: sample the sphere evenly
        for (int y = 0; y < height_; ++y) {
            const float sinT = std::sin((float(y) + 0.5f) * dTheta);
            float* cdf = &cellCdf_[size_t(y) * size_t(width_ + 1)];
            for (int x = 0; x < width_; ++x) cdf[x + 1] = float(x + 1) * sinT * dTheta * dPhi;
            rowSum_[size_t(y)] = cdf[width_];
            total += double(cdf[width_]);
        }
        total_ = float(total);
    }
    double run = 0.0;
    for (int y = 0; y < height_; ++y) {
        run += double(rowSum_[size_t(y)]);
        rowCdf_[size_t(y) + 1] = float(run / double(total_));
    }
    rowCdf_.back() = 1.0f;
    return true;
}

EnvSample EnvSampler::sample(float u1, float u2) const {
    EnvSample out;
    if (!valid()) return out;
    // Row by u2, then the cell along it by u1; the position inside the cell by the remainder of each.
    const auto rowIt = std::upper_bound(rowCdf_.begin() + 1, rowCdf_.end(), u2);
    const int y = std::clamp(int(rowIt - rowCdf_.begin()) - 1, 0, height_ - 1);
    const float rowLo = rowCdf_[size_t(y)], rowHi = rowCdf_[size_t(y) + 1];
    const float fy = rowHi > rowLo ? std::clamp((u2 - rowLo) / (rowHi - rowLo), 0.0f, 0.9999999f) : 0.5f;
    const float* cdf = &cellCdf_[size_t(y) * size_t(width_ + 1)];
    const float target = u1 * cdf[width_];
    const float* cellIt = std::upper_bound(cdf + 1, cdf + width_ + 1, target);
    const int x = std::clamp(int(cellIt - cdf) - 1, 0, width_ - 1);
    const float lo = cdf[x], hi = cdf[x + 1];
    const float fx = hi > lo ? std::clamp((target - lo) / (hi - lo), 0.0f, 0.9999999f) : 0.5f;
    const float u = (float(x) + fx) / float(width_), v = (float(y) + fy) / float(height_);
    out.dir = equirectDirection(u, v);
    out.radiance = texels_[size_t(y) * size_t(width_) + size_t(x)];
    out.pdf = pdf(out.dir);
    out.weight = uniform_ ? 1.0f : (out.pdf > 0.0f ? luminance(out.radiance) / out.pdf : 0.0f);
    return out;
}

float EnvSampler::pdf(const glm::vec3& dir) const {
    if (!valid() || !(total_ > 0.0f)) return 0.0f;
    const glm::vec2 uv = equirectCoords(glm::normalize(dir));
    const int x = std::clamp(int(uv.x * float(width_)), 0, width_ - 1), y = std::clamp(int(uv.y * float(height_)), 0, height_ - 1);
    const float l = luminance(texels_[size_t(y) * size_t(width_) + size_t(x)]);
    return uniform_ ? 1.0f / (4.0f * kPi) : std::max(l, 0.0f) / total_;
}

std::vector<EnvSample> stillFrameLights(const EnvSampler& env, int frame, int count) {
    std::vector<EnvSample> out;
    if (!env.valid() || count <= 0) return out;
    out.reserve(size_t(count));
    for (int k = 0; k < count; ++k) {
        const uint32_t n = uint32_t(frame) * uint32_t(count) + uint32_t(k);
        out.push_back(env.sample(radicalInverse(2, n + 1), radicalInverse(3, n + 1)));
    }
    return out;
}

std::vector<EnvSample> stillFrameConeLights(const glm::vec3& keyIn, float softness, int frame, int count) {
    std::vector<EnvSample> out;
    if (count <= 0) return out;
    const glm::vec3 key = glm::length(keyIn) > 1e-6f ? glm::normalize(keyIn) : glm::vec3(0.0f, 1.0f, 0.0f);
    const glm::vec3 helper = std::abs(key.y) < 0.9f ? glm::vec3(0.0f, 1.0f, 0.0f) : glm::vec3(1.0f, 0.0f, 0.0f);
    const glm::vec3 t = glm::normalize(glm::cross(helper, key)), b = glm::cross(key, t);
    const float radius = std::tan(glm::radians(12.0f * std::clamp(softness, 0.0f, 1.0f)));
    out.reserve(size_t(count));
    for (int k = 0; k < count; ++k) {
        const uint32_t n = uint32_t(frame) * uint32_t(count) + uint32_t(k);
        // (the disc a unit away from the key: its points are as many degrees off as their distance from the centre)
        const glm::vec2 d = stillLensPoint(n) * radius;
        EnvSample s;
        s.dir = glm::normalize(key + t * d.x + b * d.y);
        s.radiance = glm::vec3(1.0f);
        s.pdf = 1.0f;
        s.weight = 1.0f;
        out.push_back(s);
    }
    return out;
}

// ---------------------------------------------------------------------------
// Accumulator
// ---------------------------------------------------------------------------

void Accumulator::reset(int width, int height) {
    width_ = std::max(width, 0);
    height_ = std::max(height, 0);
    count_ = 0;
    sum_.assign(size_t(width_) * size_t(height_) * 4u, 0.0f);
}

void Accumulator::add(const uint8_t* rgba, float gain) {
    const auto& lut = srgbTable();
    float* s = sum_.data();
    const size_t n = size_t(width_) * size_t(height_);
    for (size_t i = 0; i < n; ++i, rgba += 4, s += 4) {
        s[0] += lut[rgba[0]] * gain;
        s[1] += lut[rgba[1]] * gain;
        s[2] += lut[rgba[2]] * gain;
        s[3] += float(rgba[3]) * (1.0f / 255.0f);
    }
    ++count_;
}

void Accumulator::resolve8(std::vector<uint8_t>& rgba) const {
    rgba.resize(sum_.size());
    const float k = count_ > 0 ? 1.0f / float(count_) : 0.0f;
    for (size_t i = 0; i < sum_.size(); i += 4) {
        rgba[i] = linearToSrgb8(sum_[i] * k);
        rgba[i + 1] = linearToSrgb8(sum_[i + 1] * k);
        rgba[i + 2] = linearToSrgb8(sum_[i + 2] * k);
        rgba[i + 3] = uint8_t(std::clamp(sum_[i + 3] * k * 255.0f + 0.5f, 0.0f, 255.0f));
    }
}

void Accumulator::resolveFloat(std::vector<float>& rgba) const {
    rgba.resize(sum_.size());
    const float k = count_ > 0 ? 1.0f / float(count_) : 0.0f;
    for (size_t i = 0; i < sum_.size(); ++i) rgba[i] = sum_[i] * k;
}

bool saveStillExr(const std::string& path, int width, int height, const std::vector<float>& rgba, std::string& error) {
    if (width <= 0 || height <= 0 || rgba.size() != size_t(width) * size_t(height) * 4u) {
        error = "Nothing to save yet";
        return false;
    }
    unsigned char* buffer = nullptr;
    const char* err = nullptr;
    const int n = SaveEXRToMemory(rgba.data(), width, height, 4, 1, &buffer, &err); // (half floats: half the file)
    if (n <= 0 || !buffer) {
        error = std::string("Can't encode the EXR: ") + (err ? err : "unknown error");
        if (err) FreeEXRErrorMessage(err);
        std::free(buffer);
        return false;
    }
    std::ofstream out(std::filesystem::path(std::u8string(path.begin(), path.end())), std::ios::binary);
    out.write(reinterpret_cast<const char*>(buffer), n);
    const bool ok = bool(out);
    std::free(buffer);
    if (!ok) error = "Can't write " + path;
    return ok;
}

} // namespace sf
