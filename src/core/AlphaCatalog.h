// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The alpha catalogue (briefs: alpha library): a couple of hundred built-in alphas in families, every one drawn by code
// from a generator "kind" with a few named numbers and a seed (no image files, no scans). BrushAlpha::builtin() and
// friends find them by name; they are made only when a brush or a thumbnail needs one.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace sf {

constexpr int kCatalogSize = 1024;  // a picked alpha
constexpr int kCatalogPreview = 128; // the pickers' tiles
constexpr int kAlphaParams = 6;

struct AlphaParamInfo {
    const char* label = nullptr; // nullptr: the kind has no such number
    float min = 0.0f, max = 1.0f;
};

// A generator: height at (x, y) of the unit square (x right, y down as in the image), about 0..1.
struct AlphaKind {
    const char* id;
    float (*height)(float x, float y, const float* p, uint32_t seed);
    AlphaParamInfo params[kAlphaParams];
    bool stretch; // the result is stretched to the full 0..1 range (noise-like fields; stamps keep their own levels)
};

enum class AlphaTiling : uint8_t {
    Stamp,    // one shape, 0 at its edges
    Seamless, // repeats on every side
    Strip,    // repeats from top to bottom (for Roll stroke), 0 at its sides
};

struct CatalogAlpha {
    const char* name;
    const char* family;
    AlphaTiling tiling;
    const AlphaKind* kind;
    float p[kAlphaParams];
    uint32_t seed;
    const char* help;
};

const std::vector<CatalogAlpha>& alphaCatalog();
// The families in their list order ("Basics", "Skin", ...).
const std::vector<const char*>& alphaFamilies();

// Rows y0..y1 of an n x n image of `a` into out (n * n floats, row 0 at the top). Small images are supersampled.
// Thread-safe: rows may be split over threads. Call stretchAlpha once all rows are in.
void renderAlphaRows(const CatalogAlpha& a, int n, int y0, int y1, float* out);
// Clamps to 0..1, after stretching a `stretch` kind between its 0.05% and 99.95% levels.
void stretchAlpha(const CatalogAlpha& a, std::vector<float>& values);

} // namespace sf
